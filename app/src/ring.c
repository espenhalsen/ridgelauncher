/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The ring through which the phone program hands the video on: reading along.
 *
 * What the ring is (stated by a source; the sizes verified by us in the car's memory maps of
 * test T-0016; the layout to be verified on the copies the first visit brings): memory that the
 * phone program and the car's own player share. Six words, then 0x70800 bytes of data. The
 * phone program writes records into the data, round and round: a length in four bytes, the data,
 * and noughts up to the next multiple of four; a record that reaches the end of the data goes on
 * at its beginning. It moves its place forward once when the length is written and once more when
 * the data is, so a length can stand there before its data does. Each picture is two records:
 * eight bytes of time, then the picture.
 *
 * This part takes nothing: the player's place and count are the player's. It keeps a place of
 * its own, reads only what lay before the writer's place at the look BEFORE this one (two
 * processors need not see a store in the order it was made, and what was there a look ago has
 * arrived), and knows that the writer has gone round it by this: the writer only ever moves away
 * from the reader, so when it has moved further since the last look than it was away from coming
 * round, what the reader had not read is written over. Then, and when what stands at its place
 * is no record, it begins anew at the writer's place and says so, for a decoder has to wait for a
 * picture that needs nothing before it.
 *
 * Nothing here writes to the ring, and nothing here calls the system: the memory is handed in. */
#include "phone.h"

static u32 word_at(const volatile u8 *p)
{
    return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

/* How far `to` lies ahead of `from`, going round. */
static u32 ahead(u32 from, u32 to)
{
    return to >= from ? to - from : to + RING_DATA - from;
}

static u32 forward(u32 at, u32 by)
{
    at += by;
    return at >= RING_DATA ? at - RING_DATA : at;
}

/* The writer's place, or RING_DATA when what stands there cannot be one. */
static u32 writer(const volatile u8 *ring)
{
    u32 put = word_at(ring + RING_PUT);
    if (word_at(ring) != RING_MARK || put > RING_DATA) return RING_DATA;
    return put == RING_DATA ? 0 : put;
}

static void copy_out(u8 *out, const volatile u8 *ring, u32 at, u32 n)
{
    const u8 *data = (const u8 *)ring + RING_HEAD;
    u32 first = RING_DATA - at < n ? RING_DATA - at : n;
    /* A word at a time (rt/mem.c): a picture is tens of thousands of bytes, and this is the thread that must not fall behind. */
    mem_copy_words(out, data + at, first);
    if (first < n) mem_copy_words(out + first, data, n - first);
}

int ring_begin(RingPlace *place, const volatile u8 *ring)
{
    u32 put = writer(ring);
    memset(place, 0, sizeof *place);
    if (put == RING_DATA) return 0;
    place->at = place->seen = put;
    return 1;
}

static int begun_anew(RingPlace *place, u32 put, int was_no_record)
{
    if (was_no_record) place->bad++;
    else place->lost++;
    place->at = place->seen = put;
    place->timed = 0;
    return RING_LOST;
}

int ring_next(RingPlace *place, const volatile u8 *ring, u8 *out, u32 cap, u32 *length)
{
    u32 put, arrived, have, n, need, after;

    *length = 0;
    put = writer(ring);
    if (put == RING_DATA) return RING_NOT_A_RING;
    __sync_synchronize();
    /* Has the writer moved further since the last look than it was away from coming round to us? */
    if (ahead(place->seen, put) >= RING_DATA - ahead(place->at, place->seen)) return begun_anew(place, put, 0);
    arrived = place->seen;
    place->seen = put;

    for (;;) {
        have = ahead(place->at, arrived);
        if (have < 4) return RING_WAIT;
        n = word_at(ring + RING_HEAD + place->at);
        if (!n || n > RING_DATA - 8) return begun_anew(place, put, 1);
        need = 4 + ((n + 3) & ~3u);
        if (need > have) return RING_WAIT; /* its length stands there; its data has not all arrived */
        if (n == 8) {
            u8 time[8];
            copy_out(time, ring, forward(place->at, 4), 8);
            place->time_low = word_at(time);
            place->time_high = word_at(time + 4);
            place->timed = 1;
            place->at = forward(place->at, need);
            continue;
        }
        if (n > cap) {
            place->large++;
            place->timed = 0;
            place->at = forward(place->at, need);
            continue;
        }
        copy_out(out, ring, forward(place->at, 4), n);
        /* Once more, now that it is copied: the writer may have come over it meanwhile. */
        after = writer(ring);
        if (after == RING_DATA) return RING_NOT_A_RING;
        if (ahead(put, after) >= RING_DATA - ahead(place->at, put)) return begun_anew(place, after, 0);
        if (!place->timed) place->time_low = place->time_high = 0;
        place->timed = 0;
        place->at = forward(place->at, need);
        place->pictures++;
        *length = n;
        return RING_PICTURE;
    }
}

#if RIDGE_HOSTED
/* ---- for the tests and the desk: the reading run over copies of a ring that lie as files ---- */

static u32 sum_of(const u8 *data, u32 n)
{
    u32 sum = 0x811C9DC5u, i;
    for (i = 0; i < n; i++) sum = (sum ^ data[i]) * 0x01000193u;
    return sum;
}

static void picture_said(const RingPlace *place, u8 *picture, u32 length, u32 was_at)
{
    H264Seen seen;
    H264Size size;
    char kinds[160];
    i32 n = 0;
    u32 k;
    u32 before = sum_of(picture, length);
    int whole = h264_units(picture, length, &seen);
    kinds[0] = 0;
    for (k = 0; k < 32; k++)
        if (seen.kinds >> k & 1) n += fmt(kinds + n, (i32)sizeof kinds - n, "%s%u", n ? " " : "", k);
    log_line("ring: a picture of %u bytes at %x, time %u %u, sum %08x: %s, %u units (%u bad), kinds [%s]%s%s, first part of a picture at %u, sum now %08x",
             length, was_at, place->time_low, place->time_high, before,
             !whole ? "NOT a run of whole units" : seen.had_lengths ? "lengths made start codes" : "start codes already",
             seen.units, seen.bad, kinds, seen.kinds >> H264_KEY & 1 ? ", needs nothing before it" : "",
             seen.kinds >> H264_SET & 1 ? ", with a parameter set" : "", seen.picture_at, sum_of(picture, length));
    if (whole && seen.set_length) {
        if (h264_size(picture + seen.set_at, seen.set_length, &size))
            log_line("ring:    its parameter set: %u by %u, coded %u by %u, shown from %u,%u; profile %u, level %u, %u pictures kept, %s",
                     size.width, size.height, size.coded_width, size.coded_height, size.left, size.top, size.profile, size.level,
                     size.references, size.frames_only ? "whole pictures" : "half pictures");
        else
            log_line("ring:    its parameter set of %u bytes could not be read", seen.set_length);
    }
}

i32 ring_files(const wch *folder, u32 ring_at, i32 from, u32 takes)
{
    enum { FILE_MOST = 0x100000 };
    u8 *file = mem_get(FILE_MOST + 16), *ring = mem_get(RING_WHOLE), *picture = mem_get(RING_DATA);
    RingPlace place;
    wch name[16], path[PATH_CAP];
    i32 number, got, looks, result = -1;
    u32 taken;
    int begun = 0;

    memset(&place, 0, sizeof place);
    if (!file || !ring || !picture) {
        log_line("ring: no memory for the copies");
        goto out;
    }
    for (number = 0; number < 100; number++) {
        name[0] = (wch)('0' + number / 10);
        name[1] = (wch)('0' + number % 10);
        name[2] = '.';
        name[3] = 'b';
        name[4] = 'i';
        name[5] = 'n';
        name[6] = 0;
        path_join(path, PATH_CAP, folder, name);
        if (!path_exists(path)) break;
        got = file_load(path, (char *)file, FILE_MOST + 1);
        if (got < 0 || (u32)got < ring_at + RING_WHOLE || got > FILE_MOST) {
            log_line("ring: file %d holds %d bytes: no whole ring at %x", number, got, ring_at);
            goto out;
        }
        memcpy(ring, file + ring_at, RING_WHOLE);
        log_line("ring: file %d: mark %08x, put %x, got %x, used %x, readers %u, stop %u", number, word_at(ring),
                 word_at(ring + RING_PUT), word_at(ring + RING_GOT), word_at(ring + RING_USED), word_at(ring + 16),
                 word_at(ring + RING_STOP));
        if (!begun) {
            if (!ring_begin(&place, ring)) {
                log_line("ring: no ring: nothing begun");
                goto out;
            }
            if (from >= 0) place.at = (u32)from < RING_DATA ? (u32)from & ~3u : 0;
            log_line("ring: begun at %x, the writer at %x", place.at, place.seen);
            begun = 1;
        }
        /* Two rounds of looks at each copy: what a copy holds counts as arrived at the look after the one that first saw it. */
        taken = 0;
        for (looks = 0; looks < 2; looks++) {
            for (;;) {
                u32 length, was_at = place.at;
                int found = ring_next(&place, ring, picture, RING_DATA, &length);
                if (found == RING_PICTURE) {
                    picture_said(&place, picture, length, was_at);
                    if (takes && ++taken >= takes) {
                        log_line("ring: kept from reading on, at %x, the writer at %x", place.at, place.seen);
                        looks = 2;
                        break;
                    }
                    continue;
                }
                if (found == RING_LOST) {
                    log_line("ring: begun anew at %x (was at %x): %u times gone round, %u times no record", place.at, was_at, place.lost, place.bad);
                    continue;
                }
                if (found == RING_NOT_A_RING) {
                    log_line("ring: no ring any more");
                    goto out;
                }
                if (looks) log_line("ring: waiting at %x, the writer at %x", place.at, place.seen);
                break;
            }
        }
    }
    if (!begun) {
        log_line("ring: no file 00.bin in %w", folder);
        goto out;
    }
    log_line("ring: %u pictures, %u times gone round, %u times no record, %u too large, from %d files", place.pictures, place.lost,
             place.bad, place.large, number);
    result = (i32)place.pictures;
out:
    mem_drop(picture);
    mem_drop(ring);
    mem_drop(file);
    return result;
}
#endif

#if RIDGE_CE
/* ---- the unit's side: the ring opened, read along, and guarded ----
 *
 * Opened by its name, and only when that name was there already (phone.c, rule 4: the keeper has
 * found the ring in the phone program's memory before this is asked for).
 *
 * The reader counts what comes and says how large it is; from a later stage it hands the pictures
 * to the decoder. It takes nothing.
 *
 * The guard is the one thing here that writes to the ring. The car's own player is the ring's
 * reader that takes: it waits on the ring's event. Of several that wait on an event the system
 * lets the most urgent one through, and only that one; so a thread of this program that waits
 * more urgently than the player is let through in its place, every time the phone program has
 * written something. When the pictures are larger than the car's own player is made for, the
 * guard declares the ring empty under the ring's lock: the player's place is made the writer's,
 * and the count of what waits is made nought. Those two words and nothing else. The player then
 * finds nothing, and this program reads the pictures with its own place. When the pictures are
 * the car's own size the guard sets the event again and stands back, so that the player has them. */

#define RING_NAME L"DIPOQUEUEMEM"
#define RING_LOCK L"DIPOQUEUELOCK"
#define RING_EVENT L"DIPOQUEUEEVENT"
#define URGENCY_OF_THE_GUARD 100 /* the car's own programs wait at 251; a smaller number is more urgent */
#define URGENCY_OF_THE_READER 249
#define PLAYER_WIDTH 748u
#define PLAYER_HEIGHT 480u

static struct {
    HANDLE memory, lock, event;
    volatile u8 *view;
    int to_write;
    volatile int reading, read_stop, guard_stop;
    volatile int guard_alive[2]; /* the guard is two threads, so that one of them waits on the event while the other is at work */
    volatile int guard_ready[2]; /* each has made itself more urgent than the car's player, and waits */
    volatile int stop_handed[2]; /* each guard has set the event once for the stop word that stands: that is enough */
    volatile int anew;  /* count from nought at the next look */
    volatile int large; /* the pictures of this connection are larger than the car's player is made for: 1 yes, 0 no */
    u8 *picture;
    volatile u32 pictures, keys, lost, width, height, last_at, hidden;
    volatile u32 bytes, behind_most; /* what the pictures read came to; and the furthest the reader has lain behind the writer since it was last asked */
    void (*take)(u8 *picture, u32 length, const H264Seen *seen, u32 time_low, u32 time_high); /* whoever wants the pictures themselves; NULL: they are only counted */
} live;

static HANDLE there_already(HANDLE made, const char *what)
{
    u32 error = os.GetLastError ? os.GetLastError() : 0;
    if (made && error == ERROR_WAS_THERE) return made;
    if (made && os.CloseHandle) os.CloseHandle(made);
    log_line("ring: %s was not there (error %u): it is not used", what, error);
    return NULL;
}

void ring_close(void)
{
    if (live.reading || live.guard_alive[0] || live.guard_alive[1]) return; /* never while a thread still looks at it */
    if (live.view && os.UnmapViewOfFile) os.UnmapViewOfFile((const void *)live.view);
    if (live.memory && os.CloseHandle) os.CloseHandle(live.memory);
    if (live.lock && os.CloseHandle) os.CloseHandle(live.lock);
    if (live.event && os.CloseHandle) os.CloseHandle(live.event);
    live.view = NULL;
    live.memory = live.lock = live.event = NULL;
}

int ring_is_open(void)
{
    return live.view != NULL;
}

/* 1 while the reader's thread lives. */
int ring_is_reading(void)
{
    return live.reading;
}

int ring_open(int to_write)
{
    if (live.view) return 1;
    if (!os.CreateFileMappingW || !os.MapViewOfFile) return 0;
    live.to_write = to_write;
    live.memory = there_already(os.CreateFileMappingW(BAD_HANDLE, NULL, PAGE_READWRITE, 0, PAGE_READWRITE * 1024u, RING_NAME), "the video ring");
    if (live.memory) live.view = (volatile u8 *)os.MapViewOfFile(live.memory, to_write ? SHARED_TO_WRITE : SHARED_TO_READ, 0, 0, 0);
    if (to_write && live.view && os.CreateMutexW && os.CreateEventW) {
        live.lock = there_already(os.CreateMutexW(NULL, 0, RING_LOCK), "the lock of the video ring");
        live.event = there_already(os.CreateEventW(NULL, 0, 0, RING_EVENT), "the event of the video ring");
    }
    if (!live.view || word_at(live.view) != RING_MARK || (to_write && (!live.lock || !live.event))) {
        log_line("ring: the video ring could not be opened as it was found (view %P, mark %08x)", (uptr)live.view, live.view ? word_at(live.view) : 0);
        ring_close();
        return 0;
    }
    log_line("ring: the video ring is open %s; the writer is at %x", to_write ? "for the guard as well" : "for reading only",
             word_at(live.view + RING_PUT));
    return 1;
}

void ring_counts(u32 *pictures, u32 *keys, u32 *lost, u32 *width, u32 *height, u32 *last_picture_at, u32 *hidden)
{
    if (pictures) *pictures = live.pictures;
    if (keys) *keys = live.keys;
    if (lost) *lost = live.lost;
    if (width) *width = live.width;
    if (height) *height = live.height;
    if (last_picture_at) *last_picture_at = live.last_at;
    if (hidden) *hidden = live.hidden;
}

/* For the log's account of where the pictures go (picture.c): how many bytes the pictures read have come to, and the furthest
 * the reader has lain behind the writer since this was last asked. Asked on the reader's own thread. */
void ring_reader_counts(u32 *bytes, u32 *behind_most)
{
    *bytes = live.bytes;
    *behind_most = live.behind_most;
    live.behind_most = 0;
}

void ring_counts_anew(void)
{
    /* The size is nought at once, for whoever asks before the reader has come round: what the pictures of a session say of
     * themselves is taken for what its phone was told (phone.c), and must never be the session's before it. */
    live.width = live.height = 0;
    live.anew = 1;
}

/* Each picture the reader finds is handed on, on the reader's thread: its bytes with a start code in front of each unit, what
 * it holds, and the eight bytes that stand in front of it in the ring, as two words. (They are not a time that goes up: in a
 * real session they were nought for the first thirty pictures and not in order after, test T-0017. They are handed on as they
 * are.) With a length of nought: the reader has begun anew, and what comes next follows on nothing. */
void ring_hand_to(void (*take)(u8 *picture, u32 length, const H264Seen *seen, u32 time_low, u32 time_high))
{
    live.take = take;
}

static u32 reader_run(void *unused)
{
    static RingPlace place;
    static H264Seen seen;
    static H264Size size;
    u32 length, idle_said = 0;
    int begun = 0, found;
    void (*take)(u8 *picture, u32 length, const H264Seen *seen, u32 time_low, u32 time_high);
    (void)unused;
    if (os.CeSetThreadPriority) os.CeSetThreadPriority(OWN_THREAD, URGENCY_OF_THE_READER);
    while (!live.read_stop) {
        if (live.anew || !begun) {
            live.anew = 0;
            live.pictures = live.keys = live.lost = live.width = live.height = live.hidden = 0;
            live.bytes = live.behind_most = 0;
            begun = ring_begin(&place, live.view);
            if (!begun) {
                take = live.take; /* nothing can come: whoever takes the pictures is told so here too (see below) */
                if (take) take(NULL, 0, NULL, 0, 0);
                os_sleep(250);
                continue;
            }
        }
        found = ring_next(&place, live.view, live.picture, RING_DATA, &length);
        {
            /* How far the writer is ahead of what has been read: what the phone has sent and nothing has been done with yet. */
            u32 behind = ahead(place.at, place.seen);
            if (behind > live.behind_most) live.behind_most = behind;
        }
        if (found == RING_PICTURE) {
            live.pictures++;
            live.bytes += length;
            live.last_at = os_ticks();
            if (h264_units(live.picture, length, &seen)) {
                take = live.take; /* read once: the face may take its function away at any moment (ring_hand_to) */
                if (take) take(live.picture, length, &seen, place.time_low, place.time_high);
                if (seen.kinds >> H264_KEY & 1) live.keys++;
                if (seen.set_length && h264_size(live.picture + seen.set_at, seen.set_length, &size) &&
                    (size.width != live.width || size.height != live.height)) {
                    live.width = size.width;
                    live.height = size.height;
                    log_line("ring: the pictures are %u by %u (coded %u by %u, profile %u, level %u)", size.width, size.height, size.coded_width,
                             size.coded_height, size.profile, size.level);
                }
            }
            continue; /* more may have come meanwhile */
        }
        if (found == RING_LOST) {
            live.lost++;
            take = live.take;
            if (take) take(live.picture, 0, NULL, 0, 0);
            continue;
        }
        if (found == RING_NOT_A_RING) begun = 0;
        /* Nothing has come. Whoever takes the pictures is told so four times a second, with no picture at all (not the call with
         * a length of nought, which says that the reader began anew): what it does by the clock, it does on this thread. */
        if (os_ticks() - idle_said >= 250) {
            idle_said = os_ticks();
            take = live.take;
            if (take) take(NULL, 0, NULL, 0, 0);
        }
        os_sleep(found == RING_NOT_A_RING ? 250 : 4);
    }
    live.reading = 0;
    return 0;
}

int ring_read_start(void)
{
    static ThreadStart start = {reader_run, NULL};
    if (live.reading || !live.view) return live.reading;
    if (!live.picture) live.picture = mem_get(RING_DATA);
    if (!live.picture) return 0;
    live.read_stop = 0;
    live.reading = 1;
    if (!os_thread(&start)) live.reading = 0;
    return live.reading;
}

void ring_read_stop(void)
{
    u32 waited;
    live.read_stop = 1;
    for (waited = 0; live.reading && waited < 2000; waited += 10) os_sleep(10);
}

void ring_guard_expect(int large)
{
    live.large = large;
}

/* Under the ring's lock: is what waits for the player a picture stream larger than it is made for? What the phone was told says so
 * before any picture has come; the first parameter set that can be read says it for certain. */
static int waits_large(void)
{
    static u8 head[64];
    H264Size size;
    u32 got = word_at(live.view + RING_GOT), used = word_at(live.view + RING_USED), at, n, unit;
    if (got >= RING_DATA || used < 16 || used > RING_DATA) return live.large;
    at = got;
    n = word_at(live.view + RING_HEAD + at);
    if (n == 8 && used >= 12 + 16) { /* the time of a picture: the picture follows */
        at = forward(at, 12);
        n = word_at(live.view + RING_HEAD + at);
    }
    if (n < 8 || n > RING_DATA - 8) return live.large;
    copy_out(head, live.view, forward(at, 4), n < sizeof head ? n : (u32)sizeof head);
    unit = (u32)head[0] << 24 | (u32)head[1] << 16 | (u32)head[2] << 8 | head[3];
    if (unit < 5 || unit > sizeof head - 4 || unit > n - 4 || !h264_size(head + 4, unit, &size)) return live.large;
    live.large = size.width > PLAYER_WIDTH || size.height > PLAYER_HEIGHT;
    return live.large;
}

/* Two threads run this. Between letting go of the ring's lock and waiting on the event again a guard is not waiting; an event
 * set in that moment would let the player through, which waits all the time. The phone program sets the event at least once for
 * a picture, and may set it once for each of a picture's two records with only its own writing between them: then the second
 * finds the other guard waiting.
 *
 * What a guard does when it has been let through, under the ring's lock:
 *   - something waits, and it is large: the ring is declared empty (the player's place made the writer's, the count nought);
 *   - the stop word is set: the event is set again for the player, which ends when it finds the ring empty and stopped;
 *   - something waits that is not large: it is the player's, and the event is set again for it;
 *   - nothing waits: nothing. The event is NOT set again: with both guards stepping back for a set that carries nothing, a large
 *     picture written in that moment would be the player's.
 * A guard that sets the event again steps out of the way for a moment, so that the player is the one that waits. */
enum { GUARD_NOTHING, GUARD_HIDDEN, GUARD_FOR_THE_PLAYER };

static u32 guard_run(void *which)
{
    int me = which ? 1 : 0;
    u32 got;
    /* More urgent than the car's player, or no guard: of several that wait on an event the most urgent is let through. */
    if (!os.CeSetThreadPriority || !os.CeSetThreadPriority(OWN_THREAD, URGENCY_OF_THE_GUARD)) {
        live.guard_alive[me] = 0;
        return 0;
    }
    live.guard_ready[me] = 1;
    while (!live.guard_stop) {
        int what = GUARD_NOTHING;
        got = os.WaitForSingleObject(live.event, 100);
        if (got != WAIT_GOT) {
            if (got != WAIT_TIMED_OUT) os_sleep(20);
            continue;
        }
        /* Let through in the player's place. */
        got = os.WaitForSingleObject(live.lock, 1000);
        if (got == WAIT_GOT || got == WAIT_GOT_FROM_THE_DEAD) {
            u32 put = word_at(live.view + RING_PUT), used = word_at(live.view + RING_USED);
            if (word_at(live.view) == RING_MARK && put <= RING_DATA) { /* still the ring it was opened as: else nothing of it is touched */
                if (used && waits_large()) {
                    u8 *head = (u8 *)live.view;
                    /* The two words, and nothing else: the player's place is the writer's, and nothing waits. */
                    head[RING_GOT] = (u8)put;
                    head[RING_GOT + 1] = (u8)(put >> 8);
                    head[RING_GOT + 2] = (u8)(put >> 16);
                    head[RING_GOT + 3] = (u8)(put >> 24);
                    head[RING_USED] = head[RING_USED + 1] = head[RING_USED + 2] = head[RING_USED + 3] = 0;
                    live.hidden++;
                    what = GUARD_HIDDEN;
                    used = 0;
                }
                if (!word_at(live.view + RING_STOP)) {
                    live.stop_handed[0] = live.stop_handed[1] = 0;
                    if (used) what = GUARD_FOR_THE_PLAYER;
                } else if (used || !live.stop_handed[me]) {
                    /* For the stop word each guard sets the event once (the first one's goes to the other guard, which is the more
                     * urgent waiter; the second one's finds both stepped back, and is the player's). Not more than once each: with
                     * no player waiting, the event would go from the one guard to the other for as long as the word stands. */
                    live.stop_handed[me] = 1;
                    what = GUARD_FOR_THE_PLAYER;
                }
            }
            os.ReleaseMutex(live.lock);
        } else if (!live.large) {
            what = GUARD_FOR_THE_PLAYER; /* the lock was not had: a stream that is not large is handed on all the same; a large one is not */
        }
        if (what == GUARD_FOR_THE_PLAYER) {
            os.EventModify(live.event, EVENT_SET);
            os_sleep(10);
        }
    }
    live.guard_ready[me] = 0;
    live.guard_alive[me] = 0;
    return 0;
}

int ring_guard_start(void)
{
    static ThreadStart first = {guard_run, NULL}, second = {guard_run, (void *)1};
    u32 waited;
    if (live.guard_alive[0] || live.guard_alive[1]) return ring_guarded();
    if (!live.view || !live.to_write || !live.lock || !live.event || !os.WaitForSingleObject || !os.ReleaseMutex || !os.EventModify) return 0;
    live.guard_stop = 0;
    live.guard_ready[0] = live.guard_ready[1] = 0;
    live.guard_alive[0] = live.guard_alive[1] = 1;
    if (!os_thread(&first)) live.guard_alive[0] = 0;
    if (!os_thread(&second)) live.guard_alive[1] = 0;
    /* Until both have made themselves urgent, or one could not. */
    for (waited = 0; waited < 500 && live.guard_alive[0] && live.guard_alive[1] && !(live.guard_ready[0] && live.guard_ready[1]); waited += 5)
        os_sleep(5);
    if (!ring_guarded()) { /* both, or none: with one alone a picture could slip by */
        ring_guard_stop();
        log_line("ring: the guard is NOT in place (its two threads could not both be started and made more urgent than the car's player): "
                 "the ring is not guarded");
        return 0;
    }
    log_line("ring: the guard waits on the ring's event, more urgently than the car's player, with two threads");
    return 1;
}

void ring_guard_stop(void)
{
    u32 waited;
    live.guard_stop = 1;
    for (waited = 0; (live.guard_alive[0] || live.guard_alive[1]) && waited < 2000; waited += 10) os_sleep(10);
}

/* 1 while both of the guard's threads are at work, each more urgent than the car's player: a large picture is then hidden from it. */
int ring_guarded(void)
{
    return live.guard_ready[0] && live.guard_ready[1] && live.guard_alive[0] && live.guard_alive[1] && !live.guard_stop;
}
#endif
