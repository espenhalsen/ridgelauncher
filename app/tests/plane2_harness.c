/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* A PC program in which the part of the program that leads the driver display's plane to a picture of our own
 * (src/plane2.inc) meets a made-up display driver. tests/test_plane2.py reads what is printed. One thread; the clock is
 * this program's own and goes on only when a word says so.
 *
 * WHAT THE MADE-UP DRIVER HOLDS THE PART TO (a line that begins with VIOLATION): a call before the driver was asked which
 * version it speaks; a register read that is not one of plane 2's twelve or one of the two that say which plane goes to
 * which output; a write that is not one of the two forms of the part's rule A (both address registers in one call to one
 * picture, or one of them in a call of its own), with a mask of all ones; a write of an address that the record in the
 * program's data folder does not name, at that moment, as the car's own for that register or as one of this program's; a
 * write over a register that holds neither the car's own nor an address the record names as this program's; and any write
 * while no whole record says that the plane may be led away from the car's own two.
 *
 *     plane2-test.exe [word ...]      the words are carried out in order
 *
 * lead=HEX  back  shown  onrecord     the part's four functions
 * car             the car itself sets plane 2's two addresses to its own again
 * plane=HEX,HEX   plane 2's two addresses stand so (what a start before this one, or someone else, left there)
 * other=HEX       someone else writes that address into both      first=HEX   into the first of the two only
 * size=other  place=other  line=other  same  close  nought    plane 2 is not as the car sets it up
 * reads=refused  reads=taken  writes=refused  writes=taken  noversion  opens=refused  opens=taken
 * twos=refused    the driver refuses two registers in one call     halfwrites   it takes the first of the two and not the second
 * deaf            the driver says yes to every write and writes nothing
 * record=fails  record=works          the record cannot be written, or can again
 * record=TEXT  record2=TEXT           what an earlier start left in the first and in the second file of the record (with _ for a
 *                                     line's end and ~ for a space); record=empty and record2=empty: the file is there and holds nothing
 * tick=MS         the clock goes on
 * anew            the program starts anew: everything it holds in memory is forgotten */
#include "jobs.h"
#include "phone.h"
#include "second.h"

__declspec(dllimport) void *GetStdHandle(u32 which);
__declspec(dllimport) int WriteFile(void *file, const void *bytes, u32 count, u32 *written, void *overlapped);
__declspec(dllimport) void ExitProcess(u32 code);
__declspec(dllimport) wch *GetCommandLineW(void);

static char line[65536];
static u32 line_n, violations, clock = 1000;

static void flush(void)
{
    u32 written = 0;
    if (line_n) WriteFile(GetStdHandle((u32)-11), line, line_n, &written, 0);
    line_n = 0;
}

static void put(const char *text)
{
    while (*text) {
        if (line_n >= sizeof line - 1) flush();
        line[line_n++] = *text++;
    }
}

static void say(const char *format, ...)
{
    static char text[1200];
    __builtin_va_list args;
    __builtin_va_start(args, format);
    fmt_v(text, (i32)sizeof text, format, args);
    __builtin_va_end(args);
    put(text);
    put("\n");
}

static void violation(const char *what, u32 number)
{
    violations++;
    say("VIOLATION: %s (%x)", what, number);
}

void log_line(const char *format, ...)
{
    static char text[1200];
    __builtin_va_list args;
    __builtin_va_start(args, format);
    fmt_v(text, (i32)sizeof text, format, args);
    __builtin_va_end(args);
    put("log: ");
    put(text);
    put("\n");
}

u32 os_ticks(void)
{
    return clock;
}

/* ---- the record's two files ---- */

static char file_text[2][400];
static i32 file_bytes[2];
static u32 file_there[2], record_fails, record_writes;

static int file_of(int which)
{
    if (which != 8 && which != 9) {
        violation("another record than the plane's own two was asked for", (u32)which);
        return 0;
    }
    return which - 8;
}

int changes_there(int which)
{
    return (int)file_there[file_of(which)];
}

HANDLE changes_create(int which)
{
    int at = file_of(which);
    if (record_fails) return BAD_HANDLE;
    file_there[at] = 1;
    file_bytes[at] = 0;
    record_writes++;
    return (HANDLE)(uptr)(0x108 + at);
}

int file_write(HANDLE file, const void *buffer, u32 n)
{
    int at = (int)((uptr)file - 0x108);
    if (at < 0 || at > 1 || n >= sizeof file_text[0]) return 0;
    memcpy(file_text[at], buffer, n);
    file_text[at][n] = 0;
    file_bytes[at] = (i32)n;
    return 1;
}

void file_close(HANDLE file)
{
    (void)file;
}

i32 changes_load(int which, char *buffer, i32 cap)
{
    int at = file_of(which);
    if (!file_there[at] || file_bytes[at] >= cap) return -1;
    memcpy(buffer, file_text[at], (uptr)file_bytes[at]);
    buffer[file_bytes[at]] = 0;
    return file_bytes[at];
}

/* What one file of the record says, read by this program itself: 1 when it is a whole record (its sum holds). */
typedef struct {
    u32 turn, there, car[2], ours[4];
} Said;

static int file_says(int at, Said *said)
{
    const char *p = file_text[at];
    u32 values[9], count = 0, i;
    i32 n = file_bytes[at], sum_at = -1;
    memset(said, 0, sizeof *said);
    if (!file_there[at] || n < 18 || memcmp(p, "ridge plane two 1\n", 18) != 0) return 0;
    for (i = 18; (i32)i < n && count < 9; i++) {
        u32 value = 0, digits = 0;
        if (p[i] != ' ') continue;
        if (count == 8) sum_at = (i32)i - 3; /* "sum" stands in front of the ninth */
        for (i++; (i32)i < n && ((p[i] >= '0' && p[i] <= '9') || (p[i] >= 'a' && p[i] <= 'f')); i++, digits++)
            value = value * 16 + (u32)(p[i] <= '9' ? p[i] - '0' : p[i] - 'a' + 10);
        if (!digits) return 0;
        values[count++] = value;
        i--;
    }
    if (count != 9 || sum_at < 0 || crc32_update(0, p, (uptr)sum_at) != values[8]) return 0;
    said->turn = values[0], said->there = values[1], said->car[0] = values[2], said->car[1] = values[3];
    memcpy(said->ours, values + 4, sizeof said->ours);
    return 1;
}

/* What the record says now: its newest whole file. 0 when neither is whole. */
static int record_says(Said *said)
{
    Said one, other;
    int has_one = file_says(0, &one), has_other = file_says(1, &other);
    memset(said, 0, sizeof *said);
    if (!has_one && !has_other) return 0;
    *said = has_other && (!has_one || other.turn > one.turn) ? other : one;
    return 1;
}

static int names_as_ours(const Said *said, u32 value)
{
    u32 i;
    for (i = 0; i < 4; i++)
        if (value && said->ours[i] == value) return 1;
    return 0;
}

/* ---- the display driver, made up ---- */

#define CAR_FIRST 0x80700000u
#define CAR_SECOND 0x8082C000u
struct os_api os;
static u32 reg[12] = {0x5001, 640, 0xFF, 640, 480, 0, 0, CAR_FIRST, CAR_SECOND, 0, 0, 0};
static u32 asked, opened, closed, reads, writes, reads_refused, writes_refused, noversion, half_writes, twos_refused, opens_refused, deaf, last_error;

static HANDLE s_CreateFileW(const wch *path, u32 access, u32 share, void *security, u32 disposition, u32 flags, HANDLE template_)
{
    static const wch name[] = L"DTD1:";
    u32 i;
    (void)access, (void)share, (void)security, (void)disposition, (void)flags, (void)template_;
    for (i = 0; name[i] && path[i] == name[i]; i++) {
    }
    if (name[i] || path[i]) violation("another device than the display driver was opened", path[0]);
    if (opens_refused) {
        last_error = 55;
        return BAD_HANDLE;
    }
    opened++;
    asked = 0;
    return (HANDLE)(uptr)0x7200;
}

static i32 s_CloseHandle(HANDLE handle)
{
    if ((uptr)handle == 0x7200) closed++;
    return 1;
}

static u32 s_GetLastError(void)
{
    return last_error;
}

static i32 s_DeviceIoControl(HANDLE device, u32 code, const void *in, u32 in_bytes, void *out, u32 out_bytes, u32 *returned, void *overlapped)
{
    const u32 *words = (const u32 *)in;
    Said said;
    u32 groups, g, which, value;
    (void)overlapped;
    if ((uptr)device != 0x7200) return 0;
    if (code == 0x12090003u) {
        static const wch version[] = L"11.103";
        asked = in && in_bytes == sizeof version && memcmp(in, version, sizeof version) == 0 && !noversion;
        return (i32)asked;
    }
    if (!asked) {
        violation("the display driver was asked for something before it had said which version it speaks", code);
        return 0;
    }
    if (code == 0x8000000Cu) {
        if (!in || !out || in_bytes != 4 || out_bytes != 4 || !returned) {
            violation("a read of a register in another form than one number in and four bytes back", in_bytes);
            return 0;
        }
        reads++;
        if (reads_refused) {
            last_error = 31;
            return 0;
        }
        if (words[0] >= 0x1AFu && words[0] < 0x1AFu + 12) *(u32 *)out = reg[words[0] - 0x1AFu];
        else if (words[0] == 0x27Cu) *(u32 *)out = 0x00004310u;
        else if (words[0] == 0x27Du) *(u32 *)out = 0x00000020u;
        else {
            violation("a register was read that is neither one of plane 2's twelve nor one of the two for the outputs", words[0]);
            return 0;
        }
        *returned = 4;
        return 1;
    }
    if (code == 0x80000008u) {
        groups = in && in_bytes >= 4 ? words[0] : 0;
        if ((groups != 1 && groups != 2) || in_bytes != 4 + 12 * groups ||
            (groups == 2 && (words[1] != 0x1B6u || words[4] != 0x1B7u || words[2] != words[5])) || (groups == 1 && words[1] != 0x1B6u && words[1] != 0x1B7u)) {
            violation("a write that is neither plane 2's two address registers in one call to one picture nor one of the two in a call of its own",
                      in && in_bytes >= 8 ? words[1] : 0);
            return 0;
        }
        if (!record_says(&said) || !said.there) {
            violation("plane 2's addresses were written while no whole record says that the plane may be led away", words[2]);
            return 0;
        }
        if (said.car[0] != CAR_FIRST || said.car[1] != CAR_SECOND) violation("the record does not hold the car's own two addresses", said.car[0]);
        for (g = 0; g < groups; g++) {
            which = words[1 + 3 * g] - 0x1B6u;
            value = words[2 + 3 * g];
            if (words[3 + 3 * g] != 0xFFFFFFFFu) {
                violation("an address register of plane 2 was written with another mask than all ones", words[3 + 3 * g]);
                return 0;
            }
            if (value == said.car[which]) {
                /* the way back, for this register */
            } else if (names_as_ours(&said, value)) {
                if (value < 0x40000000u || value >= 0xC0000000u || (value & 0xFFFu) || value == said.car[0] || value == said.car[1]) {
                    violation("plane 2 was led to an address that is no picture of the unit's memory this part may use", value);
                    return 0;
                }
            } else {
                violation("an address was written into plane 2 that the record names neither as the car's own for that register nor as this program's", value);
                return 0;
            }
            if (value != reg[7 + which] && reg[7 + which] != said.car[which] && !names_as_ours(&said, reg[7 + which])) {
                violation("a register of plane 2 that holds neither the car's own nor an address on record as this program's was written over", reg[7 + which]);
                return 0;
            }
        }
        writes++;
        if (writes_refused || (groups == 2 && twos_refused)) {
            last_error = 87;
            return 0;
        }
        for (g = 0; g < groups && !deaf; g++) {
            if (g == 1 && half_writes) break; /* (a driver that takes the first of two registers handed over in one call, and not the second) */
            reg[7 + words[1 + 3 * g] - 0x1B6u] = words[2 + 3 * g];
        }
        if (groups == 2) say("driver: plane 2's two addresses are written in one call: now %x and %x", reg[7], reg[8]);
        else say("driver: one address of plane 2 is written in a call of its own (the %s): now %x and %x", words[1] == 0x1B6u ? "first" : "second", reg[7], reg[8]);
        if (returned) *returned = 16;
        return 1;
    }
    violation("a call into the display driver that this part has no business making", code);
    return 0;
}

/* ---- what src/planes.inc has, and src/plane2.inc stands on: written out here a second time, as it stands there ---- */

#define DISPLAY_SPEAKS 0x12090003u
#define DISPLAY_READ 0x8000000Cu
#define DISPLAY_WRITE 0x80000008u
#define PLANE_FIRST 0x197u
#define PLANE_STEP 24u
#define PLANE_READ 12u
enum { PR_MODE, PR_LINE, PR_ALPHA, PR_SIZE_X, PR_SIZE_Y, PR_PLACE_X, PR_PLACE_Y, PR_PICTURE_0, PR_PICTURE_1, PR_PICTURE_2, PR_START_X, PR_START_Y };
#define REGISTER_SHOWN_FIRST 0x27Cu
#define REGISTER_SHOWN_SECOND 0x27Du
static const wch display_name[] = {'D', 'T', 'D', '1', ':', 0};
static const wch display_version[] = {'1', '1', '.', '1', '0', '3', 0};

static u32 plane_register(u32 plane, u32 which)
{
    return PLANE_FIRST + (plane - 1) * PLANE_STEP + which;
}

static i32 register_ask(HANDLE display, u32 number, u32 *out, u32 *returned)
{
    u32 in = number;
    *out = 0;
    *returned = 0;
    return os.DeviceIoControl(display, DISPLAY_READ, &in, (u32)sizeof in, out, (u32)sizeof *out, returned, NULL);
}

#include "../src/plane2.inc"

/* ---- the run ---- */

static u32 hex_from(const wch **p)
{
    u32 n = 0;
    for (;; (*p)++) {
        u32 d = **p >= '0' && **p <= '9' ? (u32)(**p - '0') : **p >= 'a' && **p <= 'f' ? (u32)(**p - 'a' + 10) : 99;
        if (d > 15) break;
        n = n * 16 + d;
    }
    return n;
}

static u32 number_from(const wch **p)
{
    u32 n = 0;
    while (**p >= '0' && **p <= '9') n = n * 10 + (u32)(*(*p)++ - '0');
    return n;
}

static int word_is(const wch *p, const char *word, const wch **after)
{
    while (*word)
        if (*p++ != (wch)*word++) return 0;
    if (*p && *p != ' ' && word[-1] != '=') return 0;
    *after = p;
    return 1;
}

static void state(void)
{
    Said said;
    int at;
    i32 i;
    say("plane 2: %x %x", reg[7], reg[8]);
    for (at = 0; at < 2; at++) {
        put(at ? "file 2:" : "file 1:");
        if (!file_there[at]) put(" none");
        for (i = 0; i < file_bytes[at]; i++) {
            char one[2] = {file_text[at][i] == '\n' ? ' ' : file_text[at][i], 0};
            if (i == 0 || file_text[at][i - 1] == '\n') put(" ");
            if (file_text[at][i] != '\n') put(one);
        }
        put("\n");
    }
    if (record_says(&said)) say("record: turn %x there %x car %x %x ours %x %x %x %x", said.turn, said.there, said.car[0], said.car[1], said.ours[0], said.ours[1], said.ours[2], said.ours[3]);
    else say("record: none that is whole");
    say("record written %u times", record_writes);
}

void plane2_test_start(void)
{
    const wch *p = GetCommandLineW(), *q;
    u32 a = 0, b = 0;
    os.CreateFileW = s_CreateFileW;
    os.CloseHandle = s_CloseHandle;
    os.DeviceIoControl = s_DeviceIoControl;
    os.GetLastError = s_GetLastError;
    if (*p == '"') {
        for (p++; *p && *p != '"'; p++) {
        }
        if (*p) p++;
    } else {
        while (*p && *p != ' ') p++;
    }
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        q = p;
        if (word_is(p, "lead=", &q)) {
            a = hex_from(&q);
            say("lead %x answers: %d", a, plane2_lead(a));
        } else if (word_is(p, "back", &q)) say("back answers: %d", plane2_back());
        else if (word_is(p, "onrecord", &q)) say("on record: %d", plane2_on_record());
        else if (word_is(p, "shown", &q)) {
            int gave = plane2_shown(&a, &b);
            say("shown answers: %d, %x and %x", gave, a, b);
        } else if (word_is(p, "car", &q)) reg[7] = CAR_FIRST, reg[8] = CAR_SECOND, put("car: the car sets plane 2's two addresses to its own\n");
        else if (word_is(p, "plane=", &q)) {
            reg[7] = hex_from(&q);
            if (*q == ',') q++;
            reg[8] = hex_from(&q);
        } else if (word_is(p, "other=", &q)) reg[7] = reg[8] = hex_from(&q);
        else if (word_is(p, "first=", &q)) reg[7] = hex_from(&q);
        else if (word_is(p, "halfwrites", &q)) half_writes = 1;
        else if (word_is(p, "twos=refused", &q)) twos_refused = 1;
        else if (word_is(p, "deaf", &q)) deaf = 1;
        else if (word_is(p, "opens=refused", &q)) opens_refused = 1;
        else if (word_is(p, "opens=taken", &q)) opens_refused = 0;
        else if (word_is(p, "size=other", &q)) reg[3] = 800;
        else if (word_is(p, "size=car", &q)) reg[3] = 640;
        else if (word_is(p, "place=other", &q)) reg[6] = 8;
        else if (word_is(p, "line=other", &q)) reg[1] = 1024;
        else if (word_is(p, "same", &q)) reg[8] = reg[7];
        else if (word_is(p, "close", &q)) reg[8] = reg[7] + 0x1000;
        else if (word_is(p, "nought", &q)) reg[7] = 0;
        else if (word_is(p, "reads=refused", &q)) reads_refused = 1;
        else if (word_is(p, "reads=taken", &q)) reads_refused = 0;
        else if (word_is(p, "writes=refused", &q)) writes_refused = 1;
        else if (word_is(p, "writes=taken", &q)) writes_refused = 0;
        else if (word_is(p, "record=fails", &q)) record_fails = 1;
        else if (word_is(p, "record=works", &q)) record_fails = 0;
        else if (word_is(p, "noversion", &q)) noversion = 1;
        else if (word_is(p, "record=", &q) || word_is(p, "record2=", &q)) {
            int at = p[6] == '2';
            file_there[at] = 1;
            file_bytes[at] = 0;
            if (!(q[0] == 'e' && q[1] == 'm' && q[2] == 'p' && q[3] == 't' && q[4] == 'y'))
                for (; *q && *q != ' ' && file_bytes[at] < 380; q++) file_text[at][file_bytes[at]++] = *q == '_' ? '\n' : *q == '~' ? ' ' : (char)*q;
            file_text[at][file_bytes[at]] = 0;
            while (*q && *q != ' ') q++;
        } else if (word_is(p, "tick=", &q)) clock += number_from(&q);
        else if (word_is(p, "anew", &q)) {
            /* a new start of the program: what it held in memory is gone; the driver's handle with it */
            if (led2_display != BAD_HANDLE) closed++;
            led2_display = BAD_HANDLE;
            memset(&led2, 0, sizeof led2);
            memset(&led2_saved, 0, sizeof led2_saved);
            led2_state = 0;
            led2_in = -1;
            led2_turn = led2_taken_back = led2_minute_from = led2_refused = led2_wait_from = led2_calls = led2_error = 0;
            led2_given_up = led2_said = led2_stands = led2_first_said = led2_one_a_call = led2_kind = led2_refusal_said = led2_back_said = 0;
            put("anew: the program has started anew\n");
        } else {
            for (q = p; *q && *q != ' '; q++) {
            }
            violation("a word this program does not know", (u32)*p);
        }
        p = q;
    }
    state();
    say("driver: opened %u times, closed %u times; %u reads, %u writes", opened, closed, reads, writes);
    say("violations: %u", violations);
    flush();
    ExitProcess(violations ? 1 : 0);
}
