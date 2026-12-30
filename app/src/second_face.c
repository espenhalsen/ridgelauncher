/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The face's part of the phone's own view for the driver display (from version 0.9, steps E and F of the design,
 * docs/plans/2026-12-29-version-0.9-design.md).
 *
 * The second keeper (second.c), in the copy of the program that carries out the plan, reads the clear messages of the
 * phone's second stream out of the phone program and puts them into a ring in shared memory of this program's own. This
 * file, in the face, takes them from there: the stream's settings record gives the size and the parameter sets; each
 * picture is given to a second instance of the unit's decoder (decode2.c); the newest decoded picture is drawn into one of
 * two pictures of memory that the car's own graphics library gave this program; and the second keeper is told which of the
 * two holds the newest whole picture. Leading the driver display's plane there is the second keeper's (planes.inc).
 *
 * The method is the published one for this head unit (two pictures of memory from the graphics library's function for a
 * surface that is not on the screen; each picture drawn whole into the one that is not shown); the code is ours.
 *
 * THE RULES OF THIS FILE
 *
 *  1. NOTHING OF THE CAR'S IS WRITTEN HERE. It reads this program's own shared memory, gives pictures to a decoder instance
 *     of its own, and writes into memory that is its own: its copies, and the two pictures the graphics library gave it.
 *     And it does nothing at all until a second keeper has made the meeting place: a face of a plan without the line
 *     "second" makes no shared memory, sets nothing aside and starts no thread for it.
 *
 *  2. THE FIRST PICTURE COMES FIRST. The second instance of the decoder is opened only when the stick allows step 4, and only
 *     while a second stream is up; it is let go a few seconds after the stream has gone. It is let go at once, and left by
 *     this face, when the unit does not give one, when it refuses pictures, when the first picture's decoder cannot be opened
 *     while the second is open (picture.c asks, and tries once more), and when pictures come for the first picture and its
 *     decoder hands none of ninety back after the second was opened.
 *
 *  3. THE GRAPHICS LIBRARY IS ASKED FOR THREE THINGS AND NO MORE: a picture of memory of 640 by 480, twice, when the stick
 *     allows step 5 and a second stream is there; where each lies as the display unit counts; and, at the face's end, to
 *     take both back. It is asked on Qt's own thread, at a look, and not in the face's first two seconds. Nothing is drawn
 *     with the library, and no window or plane is made, shown or hidden. What it answers is used only if it is two
 *     pictures of the size asked for that lie a whole picture or more apart, both as they are written and as the display
 *     unit counts.
 *
 *  4. EACH PART HAS ITS MARK (os.c, parts.c): the second decoder, the asking for memory and the writing into it. A fault in
 *     any of them ends this face, and the next face leaves the whole of this file out until a plan begins the second keeper
 *     anew; the first picture's parts are not marked for it.
 *
 *  5. WHAT IS SHOWN WHEN NOTHING IS DECODED. Until the first picture of a stream has been decoded a card of this program's
 *     own is drawn, for a minute at most, and for a quarter of a minute at least (in this version, which is for
 *     measuring): a border, a grid of 32 points, and a square in each corner, red at the upper left, green at the upper
 *     right, blue at the lower left, white at the lower right. A photograph of the driver display then says which part of
 *     the picture shows there and in which order the colours lie. After that minute the plane is the car's again.
 *
 *  6. NOTHING OLD IS LEFT SHOWING. The second keeper leads the driver display's plane to what this file says is its newest
 *     picture, so what it says is taken away as soon as it is no longer true: when the stream has gone, when the decoder is
 *     let go, when the second keeper is gone, and when pictures go on coming for five seconds and none of them is drawn.
 *     Only one thread says it while the part runs (the one that draws); and nothing a face said is left standing when it
 *     begins or when it ends. */
#include "jobs.h"
#include "phone.h"
#include "second.h"
#include "inside/piece.h"

#if RIDGE_CE

#define SHOW_LIBRARY L"GraphicsLib.dll"
enum { W_MAKE, W_UNMAKE, W_WHERE, W_COUNT };
static const char *const show_wanted[W_COUNT] = {"NGFX_CreatePixmapSurface", "NGFX_DeletePixmapSurface", "?GetCurrent3DRenderAddress@NSurface@@QAAKXZ"};
static void *show_found[W_COUNT];
typedef void *(*Make)(u32 width, u32 height, u32 *record);
typedef u32 (*Unmake)(void *surface);
typedef u32 (*Where)(void *surface);

#define ACROSS 640u
#define DOWN 480u
#define TOP 32u            /* where a picture lower than the plane begins: the design, section 13 (own inference from the two published ways) */
#define DRAW_EVERY_MS 60u  /* the newest picture is drawn no more often than this: a map needs no more, and the first picture comes first */
#define SETS_MOST 1024u
#define MESSAGE_MOST 0x80000u
#define KEEPER_GONE_MS 3000u
#define STREAM_GONE_MS 3000u  /* rule 2: the decoder is let go so long after the second stream has gone */
#define STALE_MS 5000u        /* rule 6: so long with pictures coming and none drawn, */
#define STALE_PICTURES 60u    /* and so many of them, and the last one drawn is taken away */
#define FIRST_STALLS 90u      /* rule 2: so many pictures come for the first picture with none handed back */
#define RING_IN_FLIGHT (MESSAGE_MOST + PIECE_RING_HEAD + 8u) /* what the second keeper may be writing beyond the count it last said */

u32 second_face_card_ms = 60000u;       /* rule 5: how long the card stands at most (a test on a PC makes it shorter) */
u32 second_face_card_least_ms = 15000u; /* and at least, when a picture is decoded sooner: long enough to be photographed */
u32 second_face_show_after_ms = 2000u;  /* rule 3: the graphics library is not asked in the face's first moments */

static struct {
    volatile int running, stop, reading, copying;
    int left_out;            /* rule 4: the mark stands */
    SecondMeeting *m;
    u32 asked_meeting_at, began_at;
    /* the reader of the meeting place's ring (the reader's thread) */
    u32 at, row, total, lost;
    int begun;
    u32 keeper_count, settings_seen;
    volatile u32 keeper_at;  /* when the second keeper's count last moved */
    /* the stream (the reader's thread) */
    u8 *one, *joined, sets[SETS_MOST];
    u32 sets_length;
    H264Size size;
    volatile int open;       /* the second instance of the decoder is open */
    volatile int hide;       /* the decoder was let go: the last picture drawn is not to stay (rule 6) */
    volatile int yield;      /* the first picture asks for the second's decoder to be let go (rule 2) */
    int wants_a_key, decoder_off;
    int size_known;          /* a settings record of the present stream was read: the decoder may be opened for it */
    int passed_over;         /* pictures came while the decoder was wanted and not yet open */
    u32 given, refused_in_a_row, asked_at, opened_at, stream_gone_at;
    /* the first picture, as the face says it at every look (rule 2) */
    volatile u32 first_wanted, first_came, first_decoded;
    u32 watch_came, watch_decoded;
    int watching;
    /* the pictures of memory: made and given back on Qt's thread, written by the copying thread */
    volatile int surfaces;   /* 0: not asked for; 1: there; -1: the library gave none that can be used */
    void *surface[2];
    u32 *pixels[2];
    u32 where[2];
    /* what is shown (the copying thread) */
    u32 front, number, drawn, drawn_at, card_at, cleared_then;
    int card;                /* 0: not shown for this stream; 1: showing; 2: over */
    int stream_seen, pictures_drawn, shown, stale_said, cleared[2];
} two;

/* ---- the pictures of memory (rule 3) ---- */

static void surfaces_unmake(void);

static int surfaces_make(void)
{
    void *library;
    u32 record[2][6], i, apart_written, apart_shown;
    if (two.surfaces) return two.surfaces == 1;
    library = rt_library(SHOW_LIBRARY);
    for (i = 0; library && i < W_COUNT; i++) show_found[i] = rt_symbol(library, show_wanted[i]);
    if (!library || !show_found[W_MAKE] || !show_found[W_UNMAKE] || !show_found[W_WHERE]) {
        log_line("second: the car's graphics library, or one of the three functions asked of it, is not there: nothing is shown in the driver display");
        two.surfaces = -1;
        return 0;
    }
    memset(record, 0, sizeof record);
    part_enter(PART_SECOND_SHOW); /* calls into the car's graphics library that this program has never made in a car (os.c, the marks) */
    for (i = 0; i < 2; i++) {
        two.surface[i] = ((Make)show_found[W_MAKE])(ACROSS, DOWN, record[i]);
        two.where[i] = two.surface[i] ? ((Where)show_found[W_WHERE])(two.surface[i]) : 0;
        two.pixels[i] = (u32 *)(uptr)record[i][3];
    }
    part_opened(PART_SECOND_SHOW, 1);
    part_leave(PART_SECOND_SHOW);
    log_line("second: the car's graphics library was asked for two pictures of memory of %u by %u: it answered %P and %P; they lie at %x and %x as "
             "the display unit counts, and are written through %P and %P", ACROSS, DOWN, (uptr)two.surface[0], (uptr)two.surface[1], two.where[0],
             two.where[1], (uptr)two.pixels[0], (uptr)two.pixels[1]);
    for (i = 0; i < 2; i++)
        log_line("second: the record of picture %u of memory, word for word: %x %x %x %x %x %x", i, record[i][0], record[i][1], record[i][2],
                 record[i][3], record[i][4], record[i][5]);
    apart_written = record[1][3] > record[0][3] ? record[1][3] - record[0][3] : record[0][3] - record[1][3];
    apart_shown = two.where[1] > two.where[0] ? two.where[1] - two.where[0] : two.where[0] - two.where[1];
    if (!two.surface[0] || !two.surface[1] || !two.pixels[0] || !two.pixels[1] || !two.where[0] || !two.where[1] || record[0][0] != ACROSS ||
        record[0][1] != DOWN || record[1][0] != ACROSS || record[1][1] != DOWN || apart_written < ACROSS * DOWN * 4u || apart_shown < ACROSS * DOWN * 4u) {
        /* (Four bytes a point and a line of 640 are own inference: two pictures that lie closer than that would be written into each
         * other, or beyond their own memory.) */
        log_line("second: that is not two pictures of memory of the size asked for, a whole picture or more apart: nothing is shown in the driver display");
        surfaces_unmake(); /* what was given is given back */
        two.surfaces = -1;
        return 0;
    }
    __sync_synchronize();
    two.surfaces = 1;
    return 1;
}

static void surfaces_unmake(void)
{
    u32 i;
    two.surfaces = 0;
    __sync_synchronize();
    if (!show_found[W_UNMAKE]) return;
    part_enter(PART_SECOND_SHOW);
    for (i = 0; i < 2; i++) {
        if (two.surface[i]) ((Unmake)show_found[W_UNMAKE])(two.surface[i]);
        two.surface[i] = NULL;
        two.pixels[i] = NULL;
        two.where[i] = 0;
    }
    part_opened(PART_SECOND_SHOW, 0);
    part_leave(PART_SECOND_SHOW);
}

static void fill(u32 *pixels, u32 x, u32 y, u32 wide, u32 high, u32 colour)
{
    u32 i, k;
    for (k = y; k < y + high && k < DOWN; k++)
        for (i = x; i < x + wide && i < ACROSS; i++) pixels[k * ACROSS + i] = colour;
}

/* Rule 5: the card. */
static void card_draw(u32 *pixels)
{
    u32 i;
    fill(pixels, 0, 0, ACROSS, DOWN, 0xFF000000u);
    for (i = 0; i < ACROSS; i += 32) fill(pixels, i, 0, i % 160 ? 1 : 3, DOWN, 0xFF606060u);
    for (i = 0; i < DOWN; i += 32) fill(pixels, 0, i, ACROSS, i % 160 ? 1 : 3, 0xFF606060u);
    fill(pixels, 0, 0, ACROSS, 2, 0xFFFFFFFFu);
    fill(pixels, 0, DOWN - 2, ACROSS, 2, 0xFFFFFFFFu);
    fill(pixels, 0, 0, 2, DOWN, 0xFFFFFFFFu);
    fill(pixels, ACROSS - 2, 0, 2, DOWN, 0xFFFFFFFFu);
    fill(pixels, ACROSS / 2 - 24, DOWN / 2 - 1, 48, 3, 0xFFFFFFFFu); /* the middle */
    fill(pixels, ACROSS / 2 - 1, DOWN / 2 - 24, 3, 48, 0xFFFFFFFFu);
    fill(pixels, 2, 2, 30, 30, 0xFFFF0000u);                 /* red: the upper left */
    fill(pixels, ACROSS - 32, 2, 30, 30, 0xFF00FF00u);       /* green: the upper right */
    fill(pixels, 2, DOWN - 32, 30, 30, 0xFF0000FFu);         /* blue: the lower left */
    fill(pixels, ACROSS - 32, DOWN - 32, 30, 30, 0xFFFFFFFFu); /* white: the lower right */
}

/* A decoded picture, brightness and then pairs of colour, drawn into that picture of memory: each point's colour by the
 * published numbers for such pictures, in whole numbers. A picture lower than the plane begins TOP rows down. */
static void picture_draw_into(u32 *pixels, const u8 *picture, u32 width, u32 height, int clear)
{
    u32 wide = width < ACROSS ? width : ACROSS, high = height < DOWN ? height : DOWN, top = high + TOP <= DOWN ? TOP : 0, x, y;
    if (clear) fill(pixels, 0, 0, ACROSS, DOWN, 0xFF000000u);
    for (y = 0; y < high; y++) {
        const u8 *light = picture + y * width, *pair = picture + width * height + (y >> 1) * width;
        u32 *out = pixels + (top + y) * ACROSS;
        for (x = 0; x < wide; x++) {
            i32 c = 298 * ((i32)light[x] - 16) + 128, d = (i32)pair[x & ~1u] - 128, e = (i32)pair[x | 1u] - 128;
            i32 r = (c + 409 * e) >> 8, g = (c - 100 * d - 208 * e) >> 8, b = (c + 516 * d) >> 8;
            if (r < 0) r = 0;
            if (r > 255) r = 255;
            if (g < 0) g = 0;
            if (g > 255) g = 255;
            if (b < 0) b = 0;
            if (b > 255) b = 255;
            out[x] = 0xFF000000u | (u32)r << 16 | (u32)g << 8 | (u32)b;
        }
    }
}

/* The second keeper is told: that picture of the two holds the newest whole one. (The copying thread only.) */
static void shown_is(u32 which)
{
    SecondMeeting *m = two.m;
    m->surface[0] = two.where[0];
    m->surface[1] = two.where[1];
    m->front = which;
    two.front = which;
    two.drawn++;
    m->face_drawn = two.drawn;
    __sync_synchronize();
    m->turn++;
    two.shown = 1;
}

/* Rule 6: what was said is no longer true. (The copying thread; and Qt's thread before the two threads are begun and after
 * they have ended.) */
static void taken_away(void)
{
    SecondMeeting *m = two.m;
    if (m && (m->surface[0] || m->surface[1])) m->surface[0] = m->surface[1] = 0;
    two.shown = 0;
}

/* ---- the stream (rule 2) ---- */

static void ask_whole(u32 now)
{
    if (two.asked_at && now - two.asked_at < 2000) return;
    two.asked_at = now ? now : 1;
    __sync_fetch_and_add(&two.m->face_whole, 1);
}

/* The second instance is let go (the reader's thread, which is the one that opens it). */
static void decoder_let_go(void)
{
    if (two.open) decode2_close();
    two.open = 0;
    two.hide = 1; /* rule 6 */
    two.watching = 0;
    two.wants_a_key = 1;
}

/* The stream's settings record: a version of one, three bytes of the profile and level, two of counts, and then each parameter
 * set with its length in two bytes in front. Its sets are kept with a start code in front of each, as the decoder takes them. */
static void settings_in(const u8 *data, u32 length)
{
    u32 at = 5, sets, kind, n = 0, each;
    H264Size size;
    int sized = 0;
    if (length < 8 || data[0] != 1) return;
    for (kind = 0; kind < 2 && at < length; kind++) {
        sets = kind ? data[at] : data[at] & 0x1Fu;
        at++;
        for (; sets && at + 2 <= length; sets--) {
            each = (u32)data[at] << 8 | data[at + 1];
            at += 2;
            if (!each || at + each > length || n + 4 + each > SETS_MOST) return;
            if (!kind && !sized) sized = h264_size(data + at, each, &size);
            two.sets[n] = two.sets[n + 1] = two.sets[n + 2] = 0;
            two.sets[n + 3] = 1;
            memcpy(two.sets + n + 4, data + at, each);
            n += 4 + each;
            at += each;
        }
    }
    if (!sized || !n) return;
    two.sets_length = n;
    /* Every record that can be read: what comes next begins anew, with these sets in front of the first picture that needs
     * nothing before it. */
    two.wants_a_key = 1;
    if (two.open && (size.width != two.size.width || size.height != two.size.height || size.coded_width != two.size.coded_width ||
                     size.coded_height != two.size.coded_height))
        decoder_let_go(); /* another size: opened anew */
    two.size = size;
    two.size_known = 1; /* the opening itself is the reader's own step (decoder_wanted): the stream may be a moment from being said up */
}

/* Rule 2: the second instance is opened when a settings record of the present stream has been read, the stick allows step 4,
 * and a second stream is up. Asked once in a face: a unit that gives none is not asked again. (The reader's thread.) */
static void decoder_wanted(void)
{
    if (two.open || !two.size_known || two.decoder_off || two.m->status.allowed < SECOND_DECODES || !two.m->status.stream) return;
    if (!decode2_there()) {
        two.decoder_off = 1;
        return;
    }
    two.open = decode2_open(&two.size);
    two.opened_at = os_ticks() | 1u;
    two.stream_gone_at = 0;
    two.watching = 0;
    two.wants_a_key = 1;
    if (two.open) {
        two.hide = 0;
        log_line("second: STEP E: the unit gave a second instance of its decoder, for the second picture of %u by %u", two.size.width, two.size.height);
        if (two.passed_over) ask_whole(two.opened_at); /* pictures came before it was open: what follows builds on them */
        two.passed_over = 0;
    } else {
        two.decoder_off = 1; /* rule 2 */
        log_line("second: step E did NOT hold: the unit gave no second instance of its decoder for %u by %u. The second stream is counted and not "
                 "decoded by this face", two.size.width, two.size.height);
    }
}

static void picture_in(u8 *data, u32 length, u32 now)
{
    H264Seen seen;
    const u8 *give = data;
    u32 n = length;
    if (!two.open && two.size_known && !two.decoder_off) two.passed_over = 1;
    if (!two.open || two.decoder_off) return;
    memset(&seen, 0, sizeof seen);
    if (!h264_units(data, length, &seen) || seen.picture_at >= length) return; /* no run of whole units, or parameter sets alone */
    if (two.wants_a_key && !(seen.kinds >> H264_KEY & 1)) {
        ask_whole(now); /* pictures go by that build on one the decoder does not have */
        return;
    }
    if (two.wants_a_key && two.sets_length && !(seen.kinds >> H264_SET & 1) && two.joined) {
        /* The sets in front of the first picture that needs nothing before it, as one. */
        memcpy(two.joined, two.sets, two.sets_length);
        memcpy(two.joined + two.sets_length, data, length);
        give = two.joined;
        n = length + two.sets_length;
    }
    if (decode2_give(give, n, 0, 0)) {
        two.wants_a_key = 0;
        two.given++;
        two.m->face_given = two.given;
        two.refused_in_a_row = 0;
        return;
    }
    two.wants_a_key = 1;
    if (++two.refused_in_a_row >= 4) {
        two.decoder_off = 1; /* rule 2 */
        decoder_let_go();
        log_line("second: the second instance of the decoder has refused four pictures in a row: it is let go, and the second stream is counted and "
                 "not decoded by this face");
        return;
    }
    ask_whole(now);
}

/* The reader of the ring has lost its place: counted, and made good. What comes next builds on pictures that were not read. */
static void ring_lost(u32 now)
{
    two.lost++;
    two.begun = 0;
    two.wants_a_key = 1;
    ask_whole(now);
}

/* Every message the second keeper has put into the meeting place's ring since the last look, in its row. */
static void ring_read(u32 now)
{
    SecondMeeting *m = two.m;
    u32 head[3], put, need, guard = 0, count, bytes;
    __sync_synchronize();
    put = m->ring_put;
    if (two.begun && (m->ring_total - two.total > SECOND_RING_ROOM - RING_IN_FLIGHT || put > SECOND_RING_ROOM)) ring_lost(now); /* the writer went round */
    if (!two.begun) {
        two.begun = 1;
        two.at = put <= SECOND_RING_ROOM ? put : 0;
        two.row = m->ring_count;
        two.total = m->ring_total;
        /* A stream that began before this face did: its settings record was kept in the meeting place. Read as it was written:
         * its count before the bytes and once more after them, and its length once. */
        count = m->settings_count;
        bytes = m->settings_bytes;
        if (count && !(count & 1u) && count != two.settings_seen && bytes && bytes <= SECOND_SETTINGS_ROOM) {
            memcpy(two.one, m->settings, bytes);
            __sync_synchronize();
            if (m->settings_count == count) {
                two.settings_seen = count;
                settings_in(two.one, bytes);
                decoder_wanted();
            }
        }
        return;
    }
    while (two.at != put && guard++ < 4096) {
        if (two.at + 4 > SECOND_RING_ROOM) {
            two.total += SECOND_RING_ROOM - two.at;
            two.at = 0;
            continue;
        }
        memcpy(head, m->ring + two.at, 4);
        if (head[0] == PIECE_RING_TURN || two.at + PIECE_RING_HEAD > SECOND_RING_ROOM) {
            two.total += SECOND_RING_ROOM - two.at;
            two.at = 0;
            continue;
        }
        memcpy(head, m->ring + two.at, sizeof head);
        need = PIECE_RING_HEAD + ((head[0] + 3u) & ~3u);
        if (head[0] > MESSAGE_MOST || two.at + need > SECOND_RING_ROOM || head[2] != two.row || head[1] > 1) {
            ring_lost(now); /* not a message in its row: found again at the next look */
            break;
        }
        memcpy(two.one, m->ring + two.at + PIECE_RING_HEAD, head[0]);
        __sync_synchronize();
        if (m->ring_total - two.total > SECOND_RING_ROOM - RING_IN_FLIGHT) { /* the writer came round while this was copied: it is not whole */
            ring_lost(now);
            break;
        }
        two.at += need;
        two.total += need;
        two.row++;
        if (head[1] == 1) {
            settings_in(two.one, head[0]);
            decoder_wanted(); /* at once where the stream is up: the picture behind the record is the one that needs nothing before it */
        } else {
            picture_in(two.one, head[0], now);
        }
    }
}

static u32 reader_run(void *unused)
{
    SecondMeeting *m = two.m;
    u32 now, came, decoded;
    (void)unused;
    while (!two.stop) {
        now = os_ticks();
        if (m->keeper_count != two.keeper_count || !two.keeper_at) {
            two.keeper_count = m->keeper_count;
            two.keeper_at = now ? now : 1;
        }
        if (now - two.keeper_at >= KEEPER_GONE_MS || m->status.allowed < SECOND_DECODES) {
            /* No second keeper is at work, or it may not hand anything on: nothing to do here, and nothing is shown. What is
             * handed on when one is there again begins anew, its settings record with it. */
            decoder_let_go();
            two.begun = 0;
            two.settings_seen = 0;
            two.size_known = 0;
            os_sleep(200);
            continue;
        }
        m->face_count++;
        /* Rule 2: the first picture asks for the decoder. */
        if (two.yield && !two.decoder_off) {
            two.decoder_off = 1;
            decoder_let_go();
            log_line("second: the first picture's decoder could not be opened while the second instance was open: the second is let go, and left "
                     "by this face");
        }
        ring_read(now);
        decoder_wanted();
        /* Rule 2: the stream has gone. What a stream after it needs is its own settings record. */
        if (!m->status.stream && (two.open || two.size_known)) {
            if (!two.stream_gone_at) two.stream_gone_at = now ? now : 1;
            else if (now - two.stream_gone_at >= STREAM_GONE_MS) {
                if (two.open) log_line("second: the second stream has been gone for %u s: the second instance of the decoder is let go", STREAM_GONE_MS / 1000);
                decoder_let_go();
                two.size_known = 0;
                two.settings_seen = 0;
                two.stream_gone_at = 0;
            }
        } else {
            two.stream_gone_at = 0;
        }
        /* Rule 2: the first picture's decoder, since the second was opened. Pictures that come for it, by the keeper's own
         * count, and none handed back. */
        if (two.open && two.first_wanted && now - two.opened_at >= 3000) {
            came = two.first_came;
            decoded = two.first_decoded;
            if (!two.watching || decoded != two.watch_decoded || came < two.watch_came) {
                two.watching = 1;
                two.watch_came = came;
                two.watch_decoded = decoded;
            } else if (came - two.watch_came >= FIRST_STALLS) {
                two.decoder_off = 1;
                decoder_let_go();
                log_line("second: %u pictures have come for the first picture since the second instance was opened and its decoder has handed "
                         "back none of them: the second is let go, and left by this face", FIRST_STALLS);
            }
        } else if (!two.first_wanted) {
            two.watching = 0;
        }
        os_sleep(4);
    }
    two.reading = 0;
    return 0;
}

/* The copying thread: the second decoder's buffers back to it, its newest picture copied out (decode.c says why only the newest)
 * and drawn into the picture of memory that is not shown. It is the one thread that says what is shown (rule 6). */
static u32 copier_run(void *unused)
{
    SecondMeeting *m = two.m;
    u32 width = 0, height = 0, number = 0, now, to;
    const u8 *picture;
    int stream;
    (void)unused;
    while (!two.stop) {
        int worked = two.open ? decode2_copy_out() : 0, kept;
        now = os_ticks();
        kept = two.keeper_at && now - two.keeper_at < KEEPER_GONE_MS; /* a second keeper is at work */
        if (kept && m->status.allowed >= SECOND_DECODES) m->face_count++; /* (counted on both threads: one of the two may be held in the decoder) */
        stream = kept && m->status.stream && m->status.allowed >= SECOND_SHOWS;
        if (!stream) {
            /* Rule 6: no stream, or no second keeper that may show it: nothing is shown, and the next stream begins with the card. */
            if (two.stream_seen || two.shown) taken_away();
            two.stream_seen = two.card = two.pictures_drawn = two.stale_said = 0;
            two.number = 0;
        } else if (two.surfaces == 1) {
            two.stream_seen = 1;
            if (two.hide && two.number) two.number = 0; /* a decoder opened anew numbers its pictures anew */
            picture = two.open && !two.hide ? decode2_newest(&width, &height, &number) : NULL;
            to = two.front ^ 1u;
            if (picture && width && height && number != two.number && now - two.drawn_at >= DRAW_EVERY_MS &&
                (two.card != 1 || now - two.card_at >= second_face_card_least_ms)) {
                if (!two.pictures_drawn) log_line("second: the first picture of the second stream is decoded, %u by %u, and drawn for the driver display", width, height);
                part_enter(PART_SECOND_SHOW); /* rule 4: the writing into the graphics library's memory has its mark too */
                picture_draw_into(two.pixels[to], picture, width, height, !two.cleared[to]);
                part_leave(PART_SECOND_SHOW);
                two.cleared[to] = 1;
                two.number = number;
                two.drawn_at = now ? now : 1;
                two.cleared_then = m->status.cleared;
                two.pictures_drawn++;
                two.card = 2;
                two.stale_said = 0;
                m->face_decoded = number;
                shown_is(to);
            } else if (!two.pictures_drawn && !two.card) {
                /* Rule 5: a phone's second stream is there and nothing is decoded yet. */
                part_enter(PART_SECOND_SHOW);
                card_draw(two.pixels[to]);
                part_leave(PART_SECOND_SHOW);
                two.cleared[to] = 0;
                two.card = 1;
                two.card_at = now ? now : 1;
                shown_is(to);
                log_line("second: nothing of the second stream is decoded yet: this program's own card is shown in the driver display, for a minute at most");
            } else if (!two.pictures_drawn && two.card == 1 && now - two.card_at >= second_face_card_ms) {
                two.card = 2;
                taken_away(); /* the plane is the car's again: the second keeper sees to it */
                log_line("second: a minute has passed and nothing of the second stream is decoded: the card is taken away");
            } else if (two.pictures_drawn && two.shown && two.hide) {
                taken_away(); /* rule 6: the decoder was let go */
                log_line("second: the second decoder was let go: its last picture is taken away from the driver display");
            } else if (two.pictures_drawn && two.shown && now - two.drawn_at >= STALE_MS && m->status.cleared - two.cleared_then >= STALE_PICTURES) {
                taken_away(); /* rule 6: pictures come, and none is drawn */
                if (!two.stale_said)
                    log_line("second: %u pictures of the second stream have come in %u s and none of them was decoded and drawn: the last one drawn "
                             "is taken away from the driver display", m->status.cleared - two.cleared_then, (now - two.drawn_at) / 1000);
                two.stale_said = 1;
                __sync_fetch_and_add(&m->face_whole, 1);
            }
        }
        if (!worked) os_sleep(2);
    }
    two.copying = 0;
    return 0;
}

/* Rule 2: what the face says of the first picture at every look (face.c, on Qt's thread): whether the phone draws for the
 * program and its pictures are read, how many have come for it by the keeper's own count, and how many its decoder has
 * handed back. */
void second_face_first(int wanted, u32 came, u32 decoded)
{
    two.first_came = came;
    two.first_decoded = decoded;
    two.first_wanted = wanted != 0;
}

/* Rule 2: the first picture's decoder could not be opened (picture.c, on the first picture's reader thread). If the second
 * instance is open it is let go, by this file's own reader, and left by this face. 1 when it was open and is let go: the
 * first then asks once more. */
int second_face_yield(void)
{
    u32 waited;
    if (!two.running || !two.open) return 0;
    two.yield = 1;
    for (waited = 0; two.open && waited < 3000; waited += 5) os_sleep(5);
    return !two.open;
}

/* Called at every look of the face, on Qt's thread. It begins the part once a second keeper's meeting place is there (looked
 * for once a second), and asks the graphics library for the two pictures of memory when they are wanted (rule 3). 1 when the
 * part runs. */
int second_face_start(void)
{
    static ThreadStart reader = {reader_run, NULL}, copier = {copier_run, NULL};
    u32 now = os_ticks();
    if (two.running) {
        if (!two.surfaces && two.m->status.allowed >= SECOND_SHOWS && two.m->status.stream && two.keeper_at && now - two.keeper_at < KEEPER_GONE_MS &&
            now - two.began_at >= second_face_show_after_ms)
            surfaces_make();
        return 1;
    }
    if (two.left_out || two.reading || two.copying) return 0; /* (threads of a start that failed are still ending) */
    if (two.asked_meeting_at && now - two.asked_meeting_at < 1000) return 0;
    two.asked_meeting_at = now ? now : 1;
    if (!two.m) two.m = second_meeting(0); /* rule 1: only one that a second keeper has made */
    if (!two.m) return 0;
    if (part_marked("second")) {
        two.left_out = 1;
        log_line("second: the second picture's part ended this program the last time (its mark stands): it is left out until a plan begins the "
                 "second keeper anew");
        return 0;
    }
    if (!two.one) two.one = mem_get(MESSAGE_MOST + 16);
    if (!two.joined) two.joined = mem_get(MESSAGE_MOST + SETS_MOST + 16);
    if (!two.one || !two.joined) return 0;
    two.m->surface[0] = two.m->surface[1] = 0; /* rule 6: nothing that a face before this one said is left standing */
    two.stop = 0;
    two.wants_a_key = 1;
    two.began_at = now ? now : 1;
    two.reading = two.copying = two.running = 1;
    log_line("second: a second keeper's meeting place is there: the second picture's part of the face begins");
    if (!os_thread(&reader)) two.reading = 0;
    if (!os_thread(&copier)) two.copying = 0;
    if (!two.reading || !two.copying) {
        two.stop = 1; /* whichever of the two did begin ends; a new start waits for it */
        two.running = 0;
        return 0;
    }
    return 1;
}

/* At the face's end, in this order: the second keeper told that there is nothing to show and given a moment to lead the plane
 * back; then the decoder let go; then the two pictures of memory given back. */
void second_face_stop(void)
{
    u32 waited;
    if (!two.running) return;
    taken_away();
    two.stop = 1;
    for (waited = 0; (two.reading || two.copying) && waited < 3000; waited += 10) os_sleep(10);
    taken_away(); /* once more: a drawing that was under way when the first was written has ended by now, or will say nothing */
    for (waited = 0; two.m && two.m->status.plane == 1 && waited < 1500; waited += 10) os_sleep(10);
    if (two.reading || two.copying) {
        /* A thread is caught, in the decoder or in the graphics library's memory. The first picture's end does not tell the
         * decoder library the end under it (decode.c). */
        decode_second_stays = 1;
        log_line("second: the second picture's threads have not ended: its decoder and its memory are not let go by this program, and the decoder "
                 "library is not told the end");
        return;
    }
    decode2_end();
    two.open = 0;
    if (two.surfaces == 1 && two.m && two.m->status.plane == 1) {
        /* The second keeper has not led the plane back (it may be gone): the library is not asked to take back memory the
         * display unit still reads. The system takes it when this program has ended, and the next start puts the plane back. */
        log_line("second: the driver display's plane is still led to this program's memory: the memory is not given back by this program");
        part_opened(PART_SECOND_SHOW, 0);
    } else if (two.surfaces == 1) {
        surfaces_unmake();
    }
    two.running = 0;
}
#endif
