/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* A PC program in which the face's part of the second picture (src/second_face.c, as it is built for the unit) runs with
 * everything around it made up: the meeting place with the second keeper, whose part this program plays; a decoder that
 * "decodes" a picture into one whose every point follows from the bytes it was given; the car's graphics library's function
 * for a picture of memory; and the first picture, by what the face says of it at every look. tests/test_second_face.py reads
 * what is printed. The marks of the parts are the program's own (src/parts.c).
 *
 * WHAT IT HOLDS THE FILE TO (a line that begins with VIOLATION): the meeting place made by the face; the second decoder opened
 * while it is open, or for a picture larger than the plane; a picture given to a decoder that is not open, without a start
 * code, or, the first one, without its parameter sets; the graphics library asked for memory outside its mark, on another
 * thread than the one the face looks on, or of another size; a picture of memory given back that was never given, or while
 * the keeper says the plane may still hold it.
 *
 *     face2-test.exe [word ...]      the words are carried out in order
 *
 * allowed=N      the second keeper allows step N, and its count goes on (allowed=0: it is gone)
 * stream=N       the second stream as the keeper says it: 0 not up, 1 a port was told, 2 the phone has come
 * settings=HEX   the keeper puts a settings record into the ring      picture=HEX   and a picture
 * kept=HEX       the keeper has kept a settings record in the meeting place, and puts none into the ring
 * cleared=N      the keeper's count of clear pictures goes on by N    tear   it puts a message that is out of its row
 * face / stop    the face begins to look (every 10 ms, as on Qt's thread), and ends      running   what the last look answered
 * nomeeting      no second keeper has made the meeting place          meeting   one has, from now on
 * old=HEX        what a face before this one left in the meeting place as the place of its pictures
 * nodecoder      the unit gives no second instance of the decoder     refuses   the decoder takes no picture
 * hangs          the decoder does not come back from a picture it is given, for six seconds
 * marked         the mark of the second picture's part stands         nomemory  the graphics library gives none
 * memory=close   the graphics library's two pictures lie less than a whole picture apart
 * showafter=MS   how long after its beginning the face first asks the graphics library (nought here)
 * first=stalls   pictures come for the first picture and its decoder hands none back      first=idle   the phone does not draw for the program
 * yield          the first picture's decoder could not be opened: picture.c asks the second to let its own go
 * threadfails    the next thread but one cannot be started
 * card=MS        how long the card stands at most (in place of a minute)     cardleast=MS   and at least (nought here)
 * plane=N        what the keeper says of the driver display's plane   lap  the keeper's ring goes round the face
 * blame=A,B,C    (by itself) which parts a fault is laid to: this thread inside the parts A, another thread inside B, C at work
 * wait=MS  show  nothing for so long; what the face has said and what its two pictures of memory hold */
#include "jobs.h"
#include "phone.h"
#include "second.h"
#include "inside/piece.h"

__declspec(dllimport) void *GetStdHandle(u32 which);
__declspec(dllimport) int WriteFile(void *file, const void *bytes, u32 count, u32 *written, void *overlapped);
__declspec(dllimport) void *VirtualAlloc(void *address, u64 size, u32 kind, u32 protection);
__declspec(dllimport) void ExitProcess(u32 code);
__declspec(dllimport) wch *GetCommandLineW(void);
__declspec(dllimport) void *CreateThread(void *security, u64 stack, u32 (*entry)(void *), void *argument, u32 flags, u32 *id);
__declspec(dllimport) void Sleep(u32 ms);
__declspec(dllimport) u32 GetTickCount(void);
__declspec(dllimport) u32 GetCurrentThreadId(void);
__declspec(dllimport) u64 VirtualQuery(const void *address, void *info, u64 size);
__declspec(dllimport) void InitializeCriticalSection(void *section);
__declspec(dllimport) void EnterCriticalSection(void *section);
__declspec(dllimport) void LeaveCriticalSection(void *section);

static u64 section[8];
static char line[65536];
static u32 line_n, violations;

static void flush(void)
{
    u32 written = 0;
    EnterCriticalSection(section);
    if (line_n) WriteFile(GetStdHandle((u32)-11), line, line_n, &written, 0);
    line_n = 0;
    LeaveCriticalSection(section);
}

static void put(const char *text)
{
    EnterCriticalSection(section);
    while (*text) {
        if (line_n >= sizeof line - 1) flush();
        line[line_n++] = *text++;
    }
    LeaveCriticalSection(section);
}

static void say(const char *format, ...)
{
    static char text[2400];
    __builtin_va_list args;
    EnterCriticalSection(section);
    __builtin_va_start(args, format);
    fmt_v(text, (i32)sizeof text, format, args);
    __builtin_va_end(args);
    put(text);
    put("\n");
    LeaveCriticalSection(section);
}

static void violation(const char *what, u32 number)
{
    violations++;
    say("VIOLATION: %s (%x)", what, number);
}

/* ---- what the program stands on, here ---- */

struct os_api os;
static struct { u32 nodecoder, refuses, marked, nomemory, first_stalls, first_idle, nomeeting, memory_close, hangs, thread_fails; } told;
extern volatile u32 part_inside, part_open; /* src/parts.c */
volatile int decode_second_stays;           /* src/decode.c in the program */

void log_line(const char *format, ...)
{
    static char text[2400];
    __builtin_va_list args;
    EnterCriticalSection(section);
    __builtin_va_start(args, format);
    fmt_v(text, (i32)sizeof text, format, args);
    __builtin_va_end(args);
    put("log: ");
    put(text);
    put("\n");
    LeaveCriticalSection(section);
}

void *mem_get(uptr size)
{
    return VirtualAlloc(0, size ? size : 1, 0x3000, 4);
}

void mem_drop(void *memory)
{
    (void)memory;
}

u32 os_ticks(void)
{
    return GetTickCount();
}

void os_sleep(u32 ms)
{
    Sleep(ms);
}

static u32 thread_begins(void *argument)
{
    ThreadStart *start = (ThreadStart *)argument;
    return start->run(start->argument);
}

int os_thread(ThreadStart *start)
{
    if (told.thread_fails && !--told.thread_fails) return 0; /* (counted down: the one that reaches nought cannot be started) */
    return CreateThread(0, 0, thread_begins, start, 0, 0) != 0;
}

/* What the system says about a stretch of this program's own memory (src/parts.c asks it which stack an address lies on). */
static uptr s_VirtualQueryEx(HANDLE process, const void *address, MEMORY_INFO *info, uptr size)
{
    (void)process;
    return (uptr)VirtualQuery(address, info, size);
}

int part_marked(const char *part)
{
    return told.marked && part[0] == 's';
}

/* ---- the meeting place ---- */

static u64 meeting_room[(sizeof(SecondMeeting) + 7) / 8];
#define M ((SecondMeeting *)meeting_room)

SecondMeeting *second_meeting(int make)
{
    if (make) violation("the face made the meeting place: only a second keeper does", (u32)make);
    if (told.nomeeting) return NULL;
    M->mark = SECOND_MEETING_MARK;
    return M;
}

/* The second keeper's part: a message into the ring, as src/second.c puts one. */
static void keeper_puts(u32 kind, const u8 *data, u32 length)
{
    u32 need = PIECE_RING_HEAD + ((length + 3u) & ~3u), at = M->ring_put, head[3];
    if (at + need + 4u > SECOND_RING_ROOM) {
        head[0] = PIECE_RING_TURN;
        if (at + 4u <= SECOND_RING_ROOM) memcpy(M->ring + at, head, 4);
        M->ring_total += SECOND_RING_ROOM - at;
        at = 0;
        M->ring_turns++;
    }
    memcpy(M->ring + at + PIECE_RING_HEAD, data, length);
    head[0] = length, head[1] = kind, head[2] = M->ring_count;
    memcpy(M->ring + at, head, sizeof head);
    M->ring_count++;
    M->ring_total += need;
    M->ring_put = at + need;
}

static volatile u32 keeper_lives;

static u32 keeper_thread(void *unused)
{
    (void)unused;
    for (;;) {
        if (keeper_lives) M->keeper_count++;
        Sleep(2);
    }
}

/* ---- the face's looks, as on Qt's own thread: the part is begun from them, and the first picture is said at each ---- */

static volatile u32 looks_on, looks_idle = 1, looked, last_answer, looks_thread_id, first_came, first_decoded;

static u32 looks_thread(void *unused)
{
    (void)unused;
    looks_thread_id = GetCurrentThreadId();
    for (;;) {
        if (looks_on) {
            looks_idle = 0;
            last_answer = (u32)second_face_start();
            /* The first picture: pictures come for it, thirty a look, and its decoder hands them back unless a word says otherwise. */
            first_came += 30;
            if (!told.first_stalls) first_decoded = first_came;
            second_face_first(!told.first_idle, first_came, first_decoded);
            looked++;
        }
        looks_idle = !looks_on;
        Sleep(10);
    }
}

/* ---- the second instance of the decoder, made up: a picture's every point follows from the bytes it was given ---- */

static struct {
    int open;
    u32 width, height, given, number, pending, mark, opens, closes, ends;
    u8 picture[640 * 480 * 3 / 2];
} dec;

static u32 sum_of(const u8 *data, u32 n)
{
    u32 value = 0x811C9DC5u, i;
    for (i = 0; i < n; i++) value = (value ^ data[i]) * 0x01000193u;
    return value;
}

int decode2_there(void)
{
    return 1;
}

int decode2_open(const H264Size *size)
{
    if (told.nodecoder) return 0;
    if (dec.open) violation("the second decoder was opened while it was open", dec.opens);
    if (size->width > 640 || size->height > 480) violation("the second decoder was opened for a picture larger than the plane", size->width);
    dec.open = 1;
    dec.width = size->width;
    dec.height = size->height;
    dec.opens++;
    dec.given = 0;
    say("decoder: opened for %u by %u", size->width, size->height);
    return 1;
}

void decode2_close(void)
{
    if (dec.open) dec.closes++;
    dec.open = 0;
}

void decode2_end(void)
{
    decode2_close();
    dec.ends++;
}

/* A picture as the unit's decoder takes one: a start code in front of every unit, and the first one given with its parameter
 * sets and needing nothing before it. */
int decode2_give(const u8 *data, u32 length, u32 time_low, u32 time_high)
{
    u32 at, kinds = 0;
    (void)time_low, (void)time_high;
    if (!dec.open) {
        violation("a picture was given to a decoder that is not open", length);
        return 0;
    }
    if (length < 5 || data[0] || data[1] || data[2] || data[3] != 1) violation("a picture was given without a start code in front", length);
    for (at = 0; at + 4 < length; at++)
        if (!data[at] && !data[at + 1] && !data[at + 2] && data[at + 3] == 1) kinds |= 1u << (data[at + 4] & 0x1F);
    if (!dec.given && (kinds & 0x1A0u) != 0x1A0u) violation("the first picture given has not its two parameter sets and a picture that needs none before it", kinds);
    if (told.refuses) return 0;
    if (told.hangs) Sleep(6000);
    dec.given++;
    dec.mark = sum_of(data, length);
    dec.pending = 1;
    say("decoder: given %u bytes, kinds %x, sum %08x", length, kinds, dec.mark);
    return 1;
}

int decode2_copy_out(void)
{
    u32 x, y, w = dec.width, h = dec.height, mark = dec.mark;
    if (!dec.open || !dec.pending) return 0;
    dec.pending = 0;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) dec.picture[y * w + x] = (u8)(mark + 3 * x + 5 * y);
    for (y = 0; y < h / 2; y++)
        for (x = 0; x < w / 2; x++) {
            dec.picture[w * h + y * w + 2 * x] = (u8)((mark >> 8) + x);
            dec.picture[w * h + y * w + 2 * x + 1] = (u8)((mark >> 16) + y);
        }
    dec.number++;
    return 1;
}

const u8 *decode2_newest(u32 *width, u32 *height, u32 *number)
{
    *width = dec.width;
    *height = dec.height;
    *number = dec.number;
    return dec.number ? dec.picture : NULL;
}

/* ---- the car's graphics library, made up: a picture of memory, where it lies, and taking it back ---- */

#define MEMORY_AT 0x31000000u /* below four gigabytes: the record holds the address in a word */
static u32 made, unmade;

static void *g_make(u32 width, u32 height, u32 *record)
{
    if (!(part_inside & PART_SECOND_SHOW)) violation("the graphics library was asked for memory outside its mark", part_inside);
    if (GetCurrentThreadId() != looks_thread_id) violation("the graphics library was asked for memory on another thread than the one the face looks on", GetCurrentThreadId());
    if (width != 640 || height != 480) violation("a picture of memory of another size than the plane was asked for", width);
    if (told.nomemory || made >= 2) return NULL;
    record[0] = width;
    record[1] = height;
    record[2] = 0x20u;
    record[3] = record[4] = MEMORY_AT + made * (told.memory_close ? 0x100000u : 0x200000u);
    record[5] = 640u * 4u;
    return (void *)(uptr)(0x5000 + made++);
}

static u32 g_where(void *surface)
{
    return 0x90000000u + ((u32)(uptr)surface - 0x5000) * 0x12C000u;
}

static u32 g_unmake(void *surface)
{
    if (!(part_inside & PART_SECOND_SHOW)) violation("the graphics library was asked to take memory back outside its mark", part_inside);
    if ((u32)(uptr)surface < 0x5000 || (u32)(uptr)surface > 0x5001) violation("a picture of memory was given back that was never given", (u32)(uptr)surface);
    if (M->status.plane == 1) violation("a picture of memory was given back while the driver display's plane was led to it", (u32)(uptr)surface);
    unmade++;
    return 1;
}

void *rt_library(const wch *name)
{
    static const wch wanted[] = L"GraphicsLib.dll";
    u32 i;
    for (i = 0; wanted[i] && name[i] == wanted[i]; i++) {
    }
    if (wanted[i] || name[i]) violation("another library than the car's graphics library was asked for", name[0]);
    return (void *)(uptr)0x6000;
}

void *rt_symbol(void *library, const char *name)
{
    (void)library;
    if (name[0] == 'N' && name[5] == 'C') return (void *)(uptr)g_make;
    if (name[0] == 'N' && name[5] == 'D') return (void *)(uptr)g_unmake;
    if (name[0] == '?') return (void *)(uptr)g_where;
    violation("a function of the graphics library was asked for that is none of the three", (u32)name[0]);
    return NULL;
}

/* ---- the run ---- */

static u32 hex_into(const wch **p, u8 *out, u32 cap)
{
    u32 n = 0;
    for (;; n++) {
        u32 a = **p, b;
        a = a >= '0' && a <= '9' ? a - '0' : a >= 'a' && a <= 'f' ? a - 'a' + 10 : 99;
        if (a > 15 || n >= cap) break;
        b = (*p)[1];
        b = b >= '0' && b <= '9' ? b - '0' : b >= 'a' && b <= 'f' ? b - 'a' + 10 : 0;
        out[n] = (u8)(a << 4 | b);
        *p += 2;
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

static void show(void)
{
    u32 k, i;
    say("face: count %s; decoded %u, drawn %u; asked for a whole picture %u times; its two pictures at %x and %x; front %u, turn %u",
        M->face_count ? "goes" : "nought", M->face_decoded, M->face_drawn, M->face_whole, M->surface[0], M->surface[1], M->front, M->turn);
    for (k = 0; k < made; k++) {
        const u32 *pixels = (const u32 *)(uptr)(MEMORY_AT + k * 0x200000u);
        u32 sum = 0x811C9DC5u;
        for (i = 0; i < 640 * 480; i++) sum = (sum ^ pixels[i]) * 0x01000193u;
        /* (The last two lie in the mark of version 0.10: in its upper arm and in its left arm.) */
        say("memory %u: sum %08x; points %08x %08x %08x %08x %08x %08x %08x %08x %08x", k, sum, pixels[0], pixels[16 * 640 + 16], pixels[16 * 640 + 624],
            pixels[464 * 640 + 16], pixels[464 * 640 + 624], pixels[240 * 640 + 320], pixels[100 * 640 + 100], pixels[160 * 640 + 320],
            pixels[228 * 640 + 230]);
    }
}

extern u32 second_face_mark_in_ms, second_face_mark_hold_ms, second_face_mark_out_ms, second_face_mark_leave_ms, second_face_mark_wait_ms,
    second_face_show_after_ms;

/* ---- src/parts.c by itself: which parts a fault is laid to, asked on this thread while another thread is inside a part ---- */

static volatile u32 helper_part, helper_state, helper_leave;

static u32 helper_thread(void *unused)
{
    (void)unused;
    part_enter(helper_part);
    helper_state = 1;
    while (!helper_leave) Sleep(1);
    part_leave(helper_part);
    helper_state = 2;
    return 0;
}

static void blame(u32 mine, u32 others, u32 open)
{
    u32 blamed;
    helper_part = others;
    helper_state = helper_leave = 0;
    if (others) {
        CreateThread(0, 0, helper_thread, 0, 0, 0);
        while (!helper_state) Sleep(1);
    }
    if (open) part_opened(open, 1);
    if (mine) part_enter(mine);
    blamed = part_blamed();
    if (mine) part_leave(mine);
    if (open) part_opened(open, 0);
    helper_leave = 1;
    while (others && helper_state != 2) Sleep(1);
    say("blamed: %x", blamed);
}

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

void face2_test_start(void)
{
    static u8 bytes[0x8000];
    const wch *p = GetCommandLineW(), *q;
    u32 n, i;
    InitializeCriticalSection(section);
    os.VirtualQueryEx = s_VirtualQueryEx;
    /* Unless a word says otherwise the mark comes, stands and gives way in no time, and what is shown goes out in none: most
     * tests are not about the mark. One that waits for a picture that never comes waits as long as the program does. */
    second_face_mark_in_ms = second_face_mark_hold_ms = second_face_mark_out_ms = second_face_mark_leave_ms = 0;
    second_face_show_after_ms = 0; /* nor about the face's first moments */
    if ((u64)VirtualAlloc((void *)(u64)MEMORY_AT, 0x400000, 0x3000, 4) != MEMORY_AT) {
        put("the memory could not be had below four gigabytes\n");
        flush();
        ExitProcess(2);
    }
    CreateThread(0, 0, keeper_thread, 0, 0, 0);
    CreateThread(0, 0, looks_thread, 0, 0, 0);
    while (!looks_thread_id) Sleep(1);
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
        if (word_is(p, "allowed=", &q)) {
            M->status.allowed = number_from(&q);
            keeper_lives = M->status.allowed != 0;
        } else if (word_is(p, "keeper=gone", &q)) keeper_lives = 0; /* its count stands still, and what it last said stays: as when the working copy is gone */
        else if (word_is(p, "stream=", &q)) M->status.stream = number_from(&q);
        else if (word_is(p, "plane=", &q)) M->status.plane = number_from(&q);
        else if (word_is(p, "settings=", &q)) n = hex_into(&q, bytes, sizeof bytes), keeper_puts(1, bytes, n);
        else if (word_is(p, "picture=", &q)) n = hex_into(&q, bytes, sizeof bytes), keeper_puts(0, bytes, n);
        else if (word_is(p, "kept=", &q)) {
            n = hex_into(&q, bytes, sizeof bytes);
            M->settings_count++;
            memcpy(M->settings, bytes, n);
            M->settings_bytes = n;
            M->settings_count++;
        } else if (word_is(p, "lap", &q)) {
            /* more than the whole ring, in messages nobody will read whole */
            memset(bytes, 0x41, sizeof bytes);
            for (i = 0; i < 40; i++) keeper_puts(0, bytes, sizeof bytes);
        } else if (word_is(p, "face", &q)) {
            n = looked;
            looks_on = 1;
            while (looked == n) Sleep(1);
            say("second_face_start answers: %d", (int)last_answer); /* at the first look */
        } else if (word_is(p, "running", &q)) say("second_face_start now answers: %d", (int)last_answer);
        else if (word_is(p, "stop", &q)) {
            looks_on = 0;
            while (!looks_idle) Sleep(1);
            second_face_stop(); /* (in the program on Qt's thread, as the looks: one after the other) */
            put("second_face_stop has come back\n");
        } else if (word_is(p, "nomeeting", &q)) told.nomeeting = 1;
        else if (word_is(p, "meeting", &q)) told.nomeeting = 0;
        else if (word_is(p, "old=", &q)) M->surface[0] = M->surface[1] = hex_from(&q), M->turn = 7, M->front = 1;
        else if (word_is(p, "cleared=", &q)) M->status.cleared += number_from(&q);
        else if (word_is(p, "tear", &q)) {
            M->ring_count += 5; /* (the message that follows is not the next of its row) */
            bytes[0] = 0;
            keeper_puts(0, bytes, 8);
        } else if (word_is(p, "memory=close", &q)) told.memory_close = 1;
        else if (word_is(p, "hangs", &q)) told.hangs = 1;
        else if (word_is(p, "showafter=", &q)) second_face_show_after_ms = number_from(&q);
        else if (word_is(p, "first=idle", &q)) told.first_idle = 1;
        else if (word_is(p, "yield", &q)) say("second_face_yield answers: %d", second_face_yield());
        else if (word_is(p, "threadfails", &q)) told.thread_fails = 2;
        else if (word_is(p, "blame=", &q)) {
            u32 mine = hex_from(&q), others, open;
            if (*q == ',') q++;
            others = hex_from(&q);
            if (*q == ',') q++;
            open = hex_from(&q);
            blame(mine, others, open);
        }
        else if (word_is(p, "nodecoder", &q)) told.nodecoder = 1;
        else if (word_is(p, "refuses", &q)) told.refuses = 1;
        else if (word_is(p, "marked", &q)) told.marked = 1;
        else if (word_is(p, "nomemory", &q)) told.nomemory = 1;
        else if (word_is(p, "first=stalls", &q)) told.first_stalls = 1;
        else if (word_is(p, "markin=", &q)) second_face_mark_in_ms = number_from(&q);
        else if (word_is(p, "markhold=", &q)) second_face_mark_hold_ms = number_from(&q);
        else if (word_is(p, "markout=", &q)) second_face_mark_out_ms = number_from(&q);
        else if (word_is(p, "markleave=", &q)) second_face_mark_leave_ms = number_from(&q);
        else if (word_is(p, "markwait=", &q)) second_face_mark_wait_ms = number_from(&q);
        else if (word_is(p, "wait=", &q)) Sleep(number_from(&q));
        else if (word_is(p, "show", &q)) show();
        else {
            for (q = p; *q && *q != ' '; q++) {
            }
            violation("a word this program does not know", (u32)*p);
        }
        p = q;
    }
    show();
    say("decoder: opened %u times, let go %u times, told the end %u times; %u pictures given in its last opening", dec.opens, dec.closes, dec.ends, dec.given);
    say("memory: asked for %u times with an answer, given back %u times", made, unmade);
    say("marks: inside %x, open %x", part_inside, part_open);
    say("the decoder library may be told the end: %d", !decode_second_stays);
    say("violations: %u", violations);
    flush();
    ExitProcess(violations ? 1 : 0);
}
