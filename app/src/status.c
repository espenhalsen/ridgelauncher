/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Where the work stands, for whoever shows it.
 *
 * The work is done by one program (app.c: the second copy), and the picture on the car's screen
 * belongs to another (the one the car started; face.c). The two share one small file in the
 * program's data folder. The work writes it anew, whole, when something in it has changed (at
 * most four times a second) and every five seconds when nothing has, so that the reader can tell
 * work that waits from work that is gone; the other reads it when it wants to. A record that was caught half written does not
 * pass the check at its end and is left unread: the reader keeps what it had.
 *
 * The record, as text:
 *
 *     ridge status 1
 *     phase 2
 *     files 31
 *     failed 0
 *     kilobytes 61204
 *     seconds 74
 *     wait 1140
 *     held 0
 *     ticks 523112
 *     current Navi_Main.dll
 *     end 5E01A2C7
 *
 * The last line carries the CRC-32 of everything before it.
 *
 * The file is the one thing besides the hold that the program makes in the unit, and it is made
 * only when the stick asks for the face (RIDGE\face.txt, decision D-067): without that, the work
 * writes to the stick and nowhere else, as before. */
#include "jobs.h"

#define STATUS_CAP 768

u32 status_held;
u32 status_session;
u32 status_home;
int status_wanted;
static u32 began_at, told_at, told_sum;
static int told_once;

/* What the visit has brought before the piece of work in hand. A visit reads in parts: first what
 * goes straight to the stick, then what is read during a phone session. Each part counts from
 * nought (jobs.c), and in test T-0011 so did the record: the picture said 0 files while the
 * program waited for the phone, after 1,418 had been written. The record now carries the sum.
 * The bringing out moves what was read and adds nothing to it; in a start that only brings out,
 * no part has been counted and its own numbers stand. */
static u32 before_files, before_failed, before_kilobytes;
static int counting = 1; /* the numbers of the piece of work in hand are added to what came before */

void status_begin(void)
{
    began_at = os_ticks();
    told_once = 0;
    before_files = before_failed = before_kilobytes = 0;
    counting = 1;
}

/* A part of the reading has ended: its numbers are kept, and nothing more is added until the
 * next part says that it has begun. Called from the thread that writes the record. */
void status_part_done(void)
{
    if (!counting) return;
    before_files += job.files;
    before_failed += job.failed;
    before_kilobytes += job.kilobytes;
    counting = 0;
}

/* The next part of the reading has been started (job_start has set its numbers to nought). */
void status_part_begins(void)
{
    counting = 1;
}

i32 status_text(char *out, i32 cap, const Status *s)
{
    i32 n = fmt(out, cap - 16,
                "ridge status 1\nphase %d\nfiles %u\nfailed %u\nkilobytes %u\nseconds %u\nwait %u\nheld %u\nsession %u\nhome %u\nticks %u\ncurrent %s\n",
                s->phase, s->files, s->failed, s->kilobytes, s->seconds, s->wait_left, s->held, s->session, s->home, s->ticks, s->current);
    n += fmt(out + n, cap - n, "end %08x\n", crc32_update(0, out, (uptr)n));
    return n;
}

static const char *line_value(const char *text, i32 n, const char *key, i32 *length)
{
    i32 k = str_len(key), at = 0;
    while (at < n) {
        i32 end = at;
        while (end < n && text[end] != '\n') end++;
        if (end - at > k && memcmp(text + at, key, (uptr)k) == 0 && text[at + k] == ' ') {
            *length = end - at - k - 1;
            return text + at + k + 1;
        }
        at = end + 1;
    }
    *length = 0;
    return NULL;
}

static int number_of(const char *text, i32 n, const char *key, u32 *out)
{
    i32 length, i;
    const char *value = line_value(text, n, key, &length);
    u32 v = 0;
    if (!value || length <= 0 || length > 10) return 0;
    for (i = 0; i < length; i++) {
        if (value[i] < '0' || value[i] > '9') return 0;
        v = v * 10 + (u32)(value[i] - '0');
    }
    *out = v;
    return 1;
}

int status_parse(const char *text, i32 n, Status *out)
{
    static const char first[] = "ridge status 1\n";
    Status s;
    u32 sum = 0, phase = 0;
    i32 at, i, length;
    const char *value;
    if (n < (i32)sizeof first + 13 || memcmp(text, first, sizeof first - 1) != 0) return 0;
    /* The last line: "end" and eight hex digits. */
    at = n - 13;
    if (text[n - 1] != '\n' || text[at - 1] != '\n' || memcmp(text + at, "end ", 4) != 0) return 0;
    for (i = 0; i < 8; i++) {
        char c = text[at + 4 + i];
        u32 d = c >= '0' && c <= '9' ? (u32)(c - '0') : c >= 'a' && c <= 'f' ? (u32)(c - 'a' + 10) : 99;
        if (d > 15) return 0;
        sum = sum << 4 | d;
    }
    if (crc32_update(0, text, (uptr)at) != sum) return 0;
    memset(&s, 0, sizeof s);
    if (!number_of(text, at, "phase", &phase) || phase >= PHASE_COUNT) return 0;
    s.phase = (i32)phase;
    if (!number_of(text, at, "files", &s.files) || !number_of(text, at, "failed", &s.failed) ||
        !number_of(text, at, "kilobytes", &s.kilobytes) || !number_of(text, at, "seconds", &s.seconds) ||
        !number_of(text, at, "wait", &s.wait_left) || !number_of(text, at, "held", &s.held) ||
        !number_of(text, at, "ticks", &s.ticks))
        return 0;
    if (!number_of(text, at, "session", &s.session)) s.session = 0; /* a record without the line allows nothing */
    if (!number_of(text, at, "home", &s.home)) s.home = 0;          /* and one without this line is not of a program without a stick */
    value = line_value(text, at, "current", &length);
    if (value) {
        if (length > (i32)sizeof s.current - 1) length = (i32)sizeof s.current - 1;
        memcpy(s.current, value, (uptr)length);
    }
    *out = s;
    return 1;
}

int status_read(Status *out)
{
    static char text[STATUS_CAP];
    i32 n = status_load(text, (i32)sizeof text);
    if (n <= 0) return 0;
    return status_parse(text, n, out);
}

/* The end of what is being worked on, as plain text: the last part of a path, without anything
 * that would break a line of the record. */
static void current_tail(char *out, i32 cap)
{
    static wch name[PATH_CAP];
    char utf8[PATH_CAP * 3];
    i32 i, n, from = 0;
    wstr_copy(name, PATH_CAP, job.current); /* the work may be writing it this moment: a copy that ends is enough */
    name[PATH_CAP - 1] = 0;
    n = utf8_from_wide(utf8, (i32)sizeof utf8, name);
    for (i = 0; i < n; i++)
        if (utf8[i] == '\\' && utf8[i + 1]) from = i + 1;
    n -= from;
    if (n > cap - 1) {
        from += n - (cap - 1);
        n = cap - 1;
        while (n > 0 && ((u8)utf8[from] & 0xC0) == 0x80) { /* not into the middle of a letter */
            from++;
            n--;
        }
    }
    for (i = 0; i < n; i++) out[i] = (u8)utf8[from + i] < ' ' ? ' ' : utf8[from + i];
    out[n] = 0;
}

static void tell(i32 phase, int whatever)
{
    static char text[STATUS_CAP];
    Status s;
    HANDLE file;
    u32 now = os_ticks(), sum;
    i32 n;
    if (!status_wanted) return;
    memset(&s, 0, sizeof s);
    s.phase = phase;
    s.files = before_files + (counting ? job.files : 0);
    s.failed = before_failed + (counting ? job.failed : 0);
    s.kilobytes = before_kilobytes + (counting ? job.kilobytes : 0);
    s.wait_left = phase == PHASE_WAIT_PHONE ? job.waiting : 0;
    s.held = status_held;
    s.session = status_session;
    s.home = status_home;
    /* While files are being brought out, what is still held goes down as they go. */
    if (phase == PHASE_BRING && job.kind == JOB_BRING) s.held = status_held > job.files ? status_held - job.files : 0;
    current_tail(s.current, (i32)sizeof s.current);
    /* Has anything changed that a person would see? If not, the record is written every five
     * seconds all the same: its clock is how the reader knows the work is still there. */
    sum = crc32_update((u32)phase, &s, sizeof s);
    if (!whatever && told_once && sum == told_sum && now - told_at < STATUS_BEAT_MS) return;
    if (!whatever && told_once && now - told_at < 250) return; /* never more than four times a second */
    s.seconds = (now - began_at) / 1000;
    s.ticks = now;
    n = status_text(text, (i32)sizeof text, &s);
    file = status_create();
    if (file == BAD_HANDLE) return; /* the reader has it open this moment, or there is no data folder: the next one will do */
    file_write(file, text, (u32)n);
    file_close(file);
    told_once = 1;
    told_at = now;
    told_sum = sum;
}

void status_tell(i32 phase)
{
    tell(phase, 0);
}

/* ---- the word a face leaves for the work (jobs.h, Front) ----
 *
 *     ridge front 1
 *     state 5
 *     hole 0
 *     count 3
 *     ticks 523112
 *     end 5E01A2C7
 */
i32 front_text(char *out, i32 cap, const Front *f)
{
    i32 n = fmt(out, cap - 16, "ridge front 1\nstate %d\nhole %d\ncount %u\nticks %u\n", f->state, f->hole ? 1 : 0, f->count, f->ticks);
    n += fmt(out + n, cap - n, "end %08x\n", crc32_update(0, out, (uptr)n));
    return n;
}

int front_parse(const char *text, i32 n, Front *out)
{
    static const char first[] = "ridge front 1\n";
    u32 sum = 0, state = 0, hole = 0, count = 0, ticks = 0;
    i32 at, i;
    if (n < (i32)sizeof first + 13 || memcmp(text, first, sizeof first - 1) != 0) return 0;
    at = n - 13;
    if (text[n - 1] != '\n' || text[at - 1] != '\n' || memcmp(text + at, "end ", 4) != 0) return 0;
    for (i = 0; i < 8; i++) {
        char c = text[at + 4 + i];
        u32 d = c >= '0' && c <= '9' ? (u32)(c - '0') : c >= 'a' && c <= 'f' ? (u32)(c - 'a' + 10) : 99;
        if (d > 15) return 0;
        sum = sum << 4 | d;
    }
    if (crc32_update(0, text, (uptr)at) != sum) return 0;
    if (!number_of(text, at, "state", &state) || !number_of(text, at, "hole", &hole) || !number_of(text, at, "count", &count) ||
        !number_of(text, at, "ticks", &ticks) || state > 7 || hole > 1)
        return 0;
    out->state = (i32)state;
    out->hole = (int)hole;
    out->count = count;
    out->ticks = ticks;
    return 1;
}

void status_tell_now(i32 phase)
{
    tell(phase, 1);
}
