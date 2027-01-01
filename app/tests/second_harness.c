/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* A PC program in which the second keeper (src/second.c, as it is built for the unit) meets a made-up phone program: its
 * code with the build's checksum, its own words, the phone link's library with every stretch, table and name the keeper
 * proves, memory that can be set aside in it, and inside it the piece's own logic (src/inside/piece.c), running against the
 * made-up library of tests/piece_world.inc. A made-up phone connects, asks, sets up and sends; tests/test_second.py reads
 * what is printed.
 *
 * Threads and the clock are this PC's own: the keeper's thread, the piece's reader, and the thread of this file that plays
 * the phone and the phone program. The keeper's times are made short (second_times).
 *
 * WHAT IT HOLDS THE KEEPER TO (a line that begins with VIOLATION): a write into the phone program that is not inside the
 * block it set aside, not one of the three pointers and not the switch of an older piece that the record names; a pointer
 * written with anything but the piece's entry or the library's own address, or over anything but the other of the two (or,
 * on the way back, an older piece's entry that the record names); a pointer led while the record does not say so; a read
 * where the phone program has nothing; the piece written otherwise than the build made it, moved to where the block lies;
 * the piece not handed the phone program's own word about the session; the driver display's plane led to a picture of a
 * face that is gone, to one the living face has not drawn, or to one drawn before the phone was plugged in.
 *
 *     second-test.exe [word ...]      the words are carried out in order
 *
 * The made-up car, before anything runs:
 *   build=other  noprogram  nolibrary  size=other  slot=other  stretch=K  table=K  name=K  net=outside  system=other
 *   noaside  writes=refused  readback=other  record=fails  record=<text of an earlier record, with _ for a line's end and ~
 *   for a space>  keyfails (the library does not make a stream's key)
 *   foreign=property|session  (another program has that pointer of the phone link)
 *   older          an earlier build's piece lies in the phone program, in a block of its own, its switch at step 2
 *   older=led      the same, and the phone link's two pointers and its session's one hold that piece's entries when they are made
 *   older=noswitch the same as older, and what stands at the place a record names as its switch is no step
 *   older=nomark   the same as older, and no piece's table stands around that switch: its mark is not in front of it
 *   leave=MS       how long the plane stays led after the phone has gone (here nought unless this says otherwise)
 *   plane=left     a start of the program before this one left the driver display's plane led, and on record
 *   nomeeting      the meeting place with the face cannot be had
 *   alone=MS       how long the piece goes on without a look of the keeper's (here three seconds unless this says otherwise)
 *   drift=N  (at the keeper's N-th reading of the phone link's pointer for a new session, someone else has just written it)
 * What happens, in order:
 *   start=N        the plan's line "second N"
 *   end            "second off", or the plan's end
 *   wayback        the plan's line "restore", with no second keeper running
 *   forgiven       the driver's word to try anew (version 0.10), with no second keeper running
 *   link           the phone link's object is made (a phone is plugged in)
 *   link=slow      the same, its two pointers filled 40 ms after the object is there
 *   session        the phone's first set-up: the session is made (after the pointers are led, or after 300 ms)
 *   session=early  the same, at once
 *   info           the phone asks about the unit: the answer is built
 *   streams        the phone's set-up with streams: with the second screen's if it was told of one (streams=never: not;
 *                  streams=always: also untold)
 *   phone          link, session, info, streams, and the phone connecting to the port it was told
 *   pictures=N     the phone sends its settings and N pictures on the second stream (every=MS apart)
 *   bad=K          picture K of the next ones is spoilt
 *   unplug         the phone goes: its stream closed, its session and its link gone
 *   sessiongone    the phone's session ends and the phone link's object stays
 *   down / up      the phone program's own word about the session leaves 4 / is 4 again
 *   programgone    the phone program ends (it is not in the list of programs any more)   programback   it is there again
 *   streams=always / streams=never / streams=told   whether the phone's next set-up with streams asks for the second screen's
 *   wait=MS        nothing for so long
 *   ready          until the second keeper has placed the piece and switched it on (three seconds at most)
 *   writes=refused / writes=taken   from now on
 *   blockreads=refused / blockreads=taken   memory that was set aside cannot be read / can again
 *   show           the table and the pointers as they stand
 *   face           the face's part for the second picture begins: its count goes on, it reads the meeting place's ring, and
 *                  for every picture it says that one of its two pictures of memory holds a new one
 *   face=gone      it is ended     face=asks   it asks for a whole picture     face=takes   its decoder has taken a picture
 *   plane=refuses  the driver display's plane is not as the car sets it up: it may not be led
 *   plane=givesup  from now on the plane's part gives the plane up, with this program's address still standing in it
 *   planeback=refused / planeback=taken   the plane cannot be put back / can again */
#include "jobs.h"
#include "phone.h"
#include "second.h"
#include "inside/piece.h"
#include "piece.image.inc"

__declspec(dllimport) void *CreateThread(void *security, u64 stack, u32 (*entry)(void *), void *argument, u32 flags, u32 *id);
__declspec(dllimport) void Sleep(u32 ms);
__declspec(dllimport) u32 GetTickCount(void);
__declspec(dllimport) void InitializeCriticalSection(void *section);
__declspec(dllimport) void EnterCriticalSection(void *section);
__declspec(dllimport) void LeaveCriticalSection(void *section);

static u64 section[8]; /* room for the system's lock */
#define WORLD_LOCK() EnterCriticalSection(section)
#define WORLD_UNLOCK() LeaveCriticalSection(section)
#include "piece_world.inc"

extern char __ImageBase;

/* ---- the made-up phone program ---- */

#define PROGRAM_ID 0x0D000001u
#define LIBRARY_AT 0x47250000u
#define LIBRARY_BYTES 0xAD000u
#define NETWORK_AT 0x41C00000u
#define NETWORK_BYTES 0x40000u
#define DATA_FROM 0xBF000u /* the phone program's own data, as far as the keeper reads it */
#define DATA_TO 0xD1000u
#define ASIDE_AT (BLOCK + 0x00400000u) /* where memory that is set aside lies: in the stretch, so that the piece's logic can run on it */
#define ASIDE_BYTES 0x1A0000u
enum { NET_ACCEPT = NETWORK_AT + 0x1000u, NET_RECV = NETWORK_AT + 0x1100u, NET_SELECT = NETWORK_AT + 0x1200u, NET_CLOSE = NETWORK_AT + 0x1300u };

static u8 library_bytes[LIBRARY_BYTES], code_bytes[PHONE_CODE_TO - PHONE_CODE_FROM], data_bytes[DATA_TO - DATA_FROM];

static struct {
    u32 build_other, noprogram, nolibrary, size_other, slot_other, stretch, table, name, net_outside, system_other, noaside, refused, readback,
        record_fails, foreign, older, older_led, nomeeting, block_reads_refused, program_gone;
    u32 every, bad, streams_never, streams_always, drift;
} told;

/* An earlier build's piece (the word "older"): a block of its own where memory is set aside first, with its switch and its
 * three entries at places of its own. Nothing here knows more of it than a record names. */
#define OLD_BLOCK ASIDE_AT
#define OLD_SWITCH (OLD_BLOCK + 0x2008u)
#define OLD_PROPERTY (OLD_BLOCK + 0x40u)
#define OLD_MADE (OLD_BLOCK + 0x80u)
#define OLD_SETUP (OLD_BLOCK + 0xC0u)
static u32 old_switch_writes;
static u32 drift_reads;

static u32 aside_count, flushes, writes_block, writes_pointer, block; /* block: where the keeper's piece lies, once set aside */
static u32 declared; /* the phone was told of the second screen in its last answer */

static u32 inverse(u32 x)
{
    u32 inv = x, i;
    for (i = 0; i < 5; i++) inv *= 2u - x * inv;
    return inv;
}

/* The last of a run of words chosen so that the whole run has that checksum (phone_code_sum). */
static void sum_made(u8 *words, u32 count, u32 wanted)
{
    u32 last = phone_code_sum(words, (count - 1) * 4) ^ (wanted * inverse(0x01000193u));
    memcpy(words + (count - 1) * 4, &last, 4);
}

static void library_word(u32 place, u32 value)
{
    memcpy(library_bytes + place, &value, 4);
}

/* The same lists as src/second.c proves the library by, written out a second time here: the two have to agree. */
static const struct { u32 at, words, sum; } stretches[] = {
    {0x730E8u, 32, 0x2288DDC4u}, {0x576B4u, 32, 0x7FEEDC57u}, {0x010D4u, 4, 0xE2858F60u}, {0x016F4u, 11, 0xD4DCBEB2u},
    {0x07588u, 4, 0x12006723u},  {0x105F4u, 7, 0x9B797671u},  {0x15C8Cu, 3, 0x9102AB97u}, {0x15E84u, 7, 0x6089C130u},
    {0x16044u, 1, 0x293E0263u},  {0x1604Cu, 1, 0x2A1B3D1Fu},  {0x16220u, 3, 0x18AC8BB9u}, {0x08070u, 5, 0x9534A164u},
    {0x132D8u, 1, 0xCCC1ADE3u},  {0x7962Cu, 1, 0x1611A6D3u},  {0x1C5BCu, 9, 0x7F3E68C8u}, {0x1D2B4u, 16, 0x3CC74501u},
    {0x1D748u, 3, 0x47B3537Au},  {0x1D640u, 16, 0x5918A361u},
    {0x1CA60u, 16, 0x7E2D1F7Bu}, {0x1CAF8u, 16, 0x67FADA59u}, {0x2762Cu, 16, 0x425FF41Eu}, {0x26160u, 16, 0x5DC45CC0u},
    {0x26118u, 16, 0x1E7FA898u}, {0x1C6D0u, 16, 0xBE22557Eu}, {0x1C768u, 16, 0x87E5A490u}, {0x1C720u, 16, 0x911C2C12u},
    {0x25D54u, 16, 0xF34E4FD2u}, {0x1CA5Cu, 1, 0x2E042AB0u},  {0x1DFB8u, 2, 0xA3A839CAu},  {0x1C614u, 1, 0x190D7BA1u},
    {0x1D514u, 2, 0x23B1FDA6u},  {0x1C5E4u, 1, 0x380DAC6Eu},
    {0x1D368u, 16, 0xBB1F1682u}, {0x0BEF0u, 16, 0xCBFB1038u}, {0x543E4u, 16, 0xA9DE487Fu}, {0x0C248u, 16, 0xED22190Du},
    {0x2C264u, 16, 0xCE0709D9u}, {0x2C878u, 16, 0x13559F82u}, {0x2C920u, 16, 0x7B6AC673u}, {0x2CAF0u, 16, 0x5D4E8343u},
    {0x0E470u, 16, 0x156EF690u},
};
static const u32 key_places[17] = {N_DISPLAYS, N_UUID, N_FEATURES, N_FPS, N_WIDE, N_HIGH, N_MM_WIDE, N_MM_HIGH, N_MORE_FEATURES, N_STREAMS, N_TYPE,
                                   N_PORT, N_STREAM_NUMBER, N_PARAMS, N_WHOLE_PICTURE, N_INPUT_DEVICE, N_URL};

static void program_made(void)
{
    u32 i, k, value = 12345;
    /* Its code: words of no meaning, the ten fixed addresses among them, and the build's checksum (as tests/support.py makes it). */
    for (i = 0; i + 4 <= sizeof code_bytes; i += 4) {
        value = value * 1103515245u + 12345u;
        k = value | 0x80000000u;
        memcpy(code_bytes + i, &k, 4);
    }
    for (i = 0; i < PHONE_FIXED; i++) memcpy(code_bytes + 4 * (100 + 977 * i), &phone_fixed[i], 4);
    sum_made(code_bytes, sizeof code_bytes / 4, told.build_other ? 0x12345678u : PHONE_BUILD);
    /* Its own words. */
    k = CLIENT_AT;
    memcpy(data_bytes + (PHONE_CLIENT - DATA_FROM), &k, 4);
    k = 1;
    memcpy(data_bytes + (PHONE_SESSION - DATA_FROM), &k, 4);
    k = LIBRARY_AT + 0x730E8u + (told.slot_other ? 4 : 0);
    memcpy(data_bytes + (PHONE_LIBRARY_SLOT - DATA_FROM), &k, 4);
    /* The library: each stretch of instructions the keeper proves, with words of no meaning that have its checksum. */
    for (i = 0; i < sizeof stretches / sizeof stretches[0]; i++) {
        u8 *at = library_bytes + stretches[i].at;
        for (k = 0; k < stretches[i].words; k++) {
            value = value * 1103515245u + 12345u;
            memcpy(at + 4 * k, &value, 4);
        }
        sum_made(at, stretches[i].words, stretches[i].sum);
        if (told.stretch == i + 1) at[0] ^= 1;
    }
    /* Its three tables. */
    for (i = 0; i < 3; i++) {
        u32 at = i == 0 ? O_DICT_KEYS : i == 1 ? O_DICT_VALUES : O_LIST_TABLE;
        library_word(at + 4, LIBRARY_AT + 0x1D500u);
        library_word(at + 8, LIBRARY_AT + 0x1D508u);
        library_word(at + 16, LIBRARY_AT + 0x1C5E8u);
        if (i == 0) library_word(at + 20, LIBRARY_AT + 0x1D510u);
        if (told.table == i + 1) library_word(at + 8, LIBRARY_AT + 0x1D50Cu);
    }
    /* Its names. */
    for (i = 0; i < 17; i++) {
        const char *text = 0;
        for (k = 0; k < sizeof names / sizeof names[0]; k++)
            if (names[k].place == key_places[i]) text = names[k].text;
        library_word(key_places[i], 0x00010756u);
        library_word(key_places[i] + 4, 0x7FFFFFFFu);
        for (k = 0; text[k]; k++) library_bytes[key_places[i] + 8 + k] = (u8)text[k];
        if (told.name == i + 1) library_bytes[key_places[i] + 8] ^= 0x20;
    }
    /* The slots through which it calls the network. */
    library_word(0xA12B4u, NET_ACCEPT);
    library_word(0xA12D4u, NET_RECV);
    library_word(0xA12DCu, told.net_outside ? 0x02000000u : NET_SELECT);
    library_word(0xA130Cu, NET_CLOSE);
}

/* ---- the files of the record ---- */

static char files[8][440];
static i32 file_bytes[8];

HANDLE changes_create(int which)
{
    if (told.record_fails || which < 0 || which > 7) return BAD_HANDLE;
    file_bytes[which] = 0;
    return (HANDLE)(uptr)(0x100 + which);
}

int file_write(HANDLE file, const void *buffer, u32 n)
{
    u32 which = (u32)(uptr)file - 0x100;
    if (which > 7 || n >= sizeof files[0]) return 0;
    memcpy(files[which], buffer, n);
    file_bytes[which] = (i32)n;
    return 1;
}

void file_close(HANDLE file)
{
    (void)file;
}

i32 changes_load(int which, char *buffer, i32 cap)
{
    if (which < 0 || which > 7 || !file_bytes[which] || file_bytes[which] >= cap) return -1;
    memcpy(buffer, files[which], (uptr)file_bytes[which]);
    buffer[file_bytes[which]] = 0;
    return file_bytes[which];
}

i32 file_load(const wch *path, char *buffer, i32 cap)
{
    (void)path, (void)buffer, (void)cap;
    return -1;
}

/* ---- what the program stands on, here ---- */

struct os_api os;

void log_line(const char *format, ...)
{
    static char text[1200];
    __builtin_va_list args;
    WORLD_LOCK();
    __builtin_va_start(args, format);
    fmt_v(text, (i32)sizeof text, format, args);
    __builtin_va_end(args);
    put("log: ");
    put(text);
    put("\n");
    WORLD_UNLOCK();
}

void *mem_get(uptr size)
{
    return VirtualAlloc(0, size ? size : 1, 0x3000, 4);
}

void mem_drop(void *memory)
{
    (void)memory; /* left: the run is short */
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
    return CreateThread(0, 0, thread_begins, start, 0, 0) != 0;
}

i32 process_list(ProcessInfo *out, i32 cap)
{
    static const wch name[] = L"\\Windows\\DiPO.exe", other[] = L"\\Windows\\other.exe";
    const wch *exe = told.noprogram ? other : name; /* (the word "programgone" sets noprogram while the run goes on) */
    i32 i;
    if (cap < 1) return 0;
    memset(out, 0, sizeof *out);
    out->process_id = PROGRAM_ID;
    for (i = 0; exe[i]; i++) out->exe[i] = exe[i];
    return 1;
}

i32 module_list(u32 process_id, int (*each)(const MODULE_ENTRY *module, void *argument), void *argument)
{
    static const wch a[] = L"coredll.dll", b[] = L"ws2.dll", c[] = L"DipoClient.dll";
    static MODULE_ENTRY entry;
    const wch *name;
    i32 i, k;
    if (process_id != PROGRAM_ID) return 0;
    for (i = 0; i < 3; i++) {
        if (i == 2 && told.nolibrary) break;
        memset(&entry, 0, sizeof entry);
        name = i == 0 ? a : i == 1 ? b : c;
        for (k = 0; name[k]; k++) entry.name[k] = name[k];
        entry.base = i == 0 ? (u8 *)&__ImageBase : i == 1 ? (u8 *)(uptr)NETWORK_AT : (u8 *)(uptr)LIBRARY_AT;
        entry.base_size = i == 0 ? 0x04000000u : i == 1 ? NETWORK_BYTES : told.size_other ? LIBRARY_BYTES + 0x1000u : LIBRARY_BYTES;
        if (!each(&entry, argument)) break;
    }
    return i;
}

static int in_image(uptr at, uptr n)
{
    uptr base = (uptr)&__ImageBase;
    return at >= base && at + n <= base + 0x04000000u;
}

static HANDLE s_OpenProcess(u32 access, i32 inherit, u32 id)
{
    (void)access, (void)inherit;
    return id == PROGRAM_ID && !told.noprogram ? (HANDLE)(uptr)0x7001 : NULL;
}

static i32 s_ReadProcessMemory(HANDLE process, const void *address, void *buffer, uptr n, uptr *done)
{
    uptr at = (uptr)address;
    if (done) *done = 0;
    if ((uptr)process != 0x7001 || !n || told.program_gone) return 0; /* (a program that has ended cannot be read) */
    if (told.block_reads_refused && at >= ASIDE_AT && at < (uptr)ASIDE_AT + 0x400000u) return 0; /* memory set aside cannot be read just now */
    if (told.drift && at == SERVER_AT + 0x24 && n == 4 && *(u32 *)at == L(O_ORIGINAL_SESSION) && ++drift_reads == told.drift) {
        /* Between the keeper's look and its write the word is given another value by someone else. */
        *(u32 *)at = 0x00123458u;
        put("phone: someone else writes the phone link's pointer for a new session\n");
    }
    if (at >= BLOCK && at + n <= (uptr)BLOCK + BLOCK_SIZE) {
        uptr up_at = block ? (uptr)block + PIECE_IMAGE_TABLE + __builtin_offsetof(PieceTable, up_word_at) : 0;
        u32 keepers = PHONE_SESSION;
        memcpy(buffer, (const void *)at, n);
        if (up_at && at <= up_at && at + n >= up_at + 4 && *(u32 *)up_at == UP_WORD_AT) memcpy((u8 *)buffer + (up_at - at), &keepers, 4); /* as the keeper wrote it */
    } else if (at >= LIBRARY_AT && at + n <= (uptr)LIBRARY_AT + LIBRARY_BYTES) memcpy(buffer, library_bytes + (at - LIBRARY_AT), n);
    else if (at >= PHONE_CODE_FROM && at + n <= PHONE_CODE_TO) memcpy(buffer, code_bytes + (at - PHONE_CODE_FROM), n);
    else if (at >= DATA_FROM && at + n <= DATA_TO) memcpy(buffer, data_bytes + (at - DATA_FROM), n);
    else if (in_image(at, n)) {
        memcpy(buffer, (const void *)at, n); /* the system library: the same memory in every program */
        if (told.system_other) ((u8 *)buffer)[0] ^= 0xFF;
    } else {
        violation("the phone program was read where it has nothing", at);
        return 0;
    }
    if (done) *done = n;
    return 1;
}

static uptr s_VirtualQueryEx(HANDLE process, const void *address, MEMORY_INFO *info, uptr size)
{
    uptr at = (uptr)address;
    if ((uptr)process != 0x7001 || size < sizeof *info) return 0;
    memset(info, 0, sizeof *info);
    if (at < BLOCK || at >= (uptr)BLOCK + BLOCK_SIZE) return sizeof *info; /* nothing in use there: the state says so */
    info->state = 0x1000u;
    info->protection = at >= ASIDE_AT ? 0x40u : 0x04u;
    return sizeof *info;
}

static void *s_VirtualAllocEx(HANDLE process, void *address, uptr size, u32 kind, u32 protection)
{
    u32 at = ASIDE_AT + 0x200000u * (aside_count + (told.older ? 1 : 0)); /* (an older piece's block lies where the first would) */
    if ((uptr)process != 0x7001 || address || size != ASIDE_BYTES || kind != 0x3000u || protection != 0x40u)
        violation("memory was asked for in the phone program otherwise than the design says", size);
    if (told.noaside || aside_count + (told.older ? 1 : 0) >= 2) return NULL;
    aside_count++;
    block = at;
    world.table = (PieceTable *)(uptr)(at + PIECE_IMAGE_TABLE);
    say("the phone program: memory is set aside, bytes: ", size);
    return (void *)(uptr)at;
}

/* Rule 7 of the keeper, held from this side: what the newest of the record's two files says of the pointers. */
static int record_says_led(void)
{
    u32 turn[2] = {0, 0}, led[2] = {0, 0}, i, k;
    for (i = 0; i < 2; i++) {
        const char *text = files[6 + i];
        for (k = 0; k + 6 < (u32)file_bytes[6 + i]; k++) {
            if (memcmp(text + k, "\nturn ", 6) == 0) {
                const char *p = text + k + 6;
                for (; (*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f'); p++) turn[i] = turn[i] * 16 + (u32)(*p <= '9' ? *p - '0' : *p - 'a' + 10);
            }
            if (memcmp(text + k, "\nled ", 5) == 0) led[i] = text[k + 5] == '1';
        }
    }
    return turn[0] > turn[1] ? (int)led[0] : (int)led[1];
}

/* Rule 4 of the keeper, held from this side: which word is a pointer of the phone link or of its session, and what may
 * stand in it. */
static int pointer_rule(uptr at, u32 value)
{
    u32 own, ours, now = *(u32 *)at;
    if (at == SERVER_AT + 0x1C) own = L(O_ORIGINAL_PROPERTY), ours = block + PIECE_IMAGE_ENTRY_PROPERTY;
    else if (at == SERVER_AT + 0x24) own = L(O_ORIGINAL_SESSION), ours = block + PIECE_IMAGE_ENTRY_SESSION;
    else if (at == SESSION_AT + 0x48) own = L(O_ORIGINAL_SETUP), ours = block + PIECE_IMAGE_ENTRY_SETUP;
    else return 0;
    if (value == own && told.older && now == (at == SERVER_AT + 0x1C ? OLD_PROPERTY : at == SERVER_AT + 0x24 ? OLD_MADE : OLD_SETUP)) return 1; /* the way back from an older piece */
    if (!block || (value != own && value != ours)) violation("a pointer was written with something that is neither the piece's entry nor the library's own", value);
    else if (now != (value == own ? ours : own)) violation("a pointer was written over something that is neither the library's own nor the piece's entry", now);
    if (value == ours && at != SESSION_AT + 0x48 && !record_says_led()) violation("a pointer was led to the piece while the record does not say so", (u32)at);
    return 1;
}

static i32 s_WriteProcessMemory(HANDLE process, void *address, const void *buffer, uptr n, uptr *done)
{
    uptr at = (uptr)address;
    u32 value = 0;
    if (done) *done = 0;
    if ((uptr)process != 0x7001 || told.refused) return 0;
    if (block && at >= block && at + n <= (uptr)block + ASIDE_BYTES) {
        uptr up_at = (uptr)block + PIECE_IMAGE_TABLE + __builtin_offsetof(PieceTable, up_word_at);
        memcpy(address, buffer, n);
        if (told.readback && at == block) ((u8 *)address)[40] ^= 4; /* what was written does not stand there */
        if (at <= up_at && at + n >= up_at + 4) {
            /* The piece is handed the address of the phone program's own word about the session. Its logic runs in this
             * program, where that word lies in the stretch: the address is put there in its place (and read back by the
             * keeper as the keeper wrote it). */
            if (*(u32 *)up_at != PHONE_SESSION) violation("the piece was not handed the phone program's own word about the session", *(u32 *)up_at);
            *(u32 *)up_at = UP_WORD_AT;
        }
        writes_block++;
    } else if (told.older && at == OLD_SWITCH && n == 4 && (memcpy(&value, buffer, 4), !value)) {
        memcpy(address, buffer, 4); /* nought to the switch of the older piece, at the place a record names */
        old_switch_writes++;
    } else if (n == 4 && !(at & 3) && (memcpy(&value, buffer, 4), pointer_rule(at, value))) {
        memcpy(address, buffer, 4);
        writes_pointer++;
    } else {
        violation("the phone program was written outside the block and outside the three pointers", at);
        return 0;
    }
    if (done) *done = n;
    return 1;
}

/* The unit is told that instructions changed: here the piece as it lies is compared with the build's own, moved to its place. */
static i32 s_FlushInstructionCache(HANDLE process, const void *address, uptr n)
{
    static u8 image[PIECE_IMAGE_BYTES];
    u32 i, word, differ = 0;
    PieceTable *t = world.table;
    (void)process;
    if ((uptr)address != block || n != PIECE_IMAGE_BYTES) violation("the unit was told of changed instructions elsewhere than the piece", (uptr)address);
    memset(image, 0, sizeof image);
    memcpy(image, piece_image, PIECE_IMAGE_HELD);
    for (i = 0; i < PIECE_IMAGE_MOVES; i++) {
        memcpy(&word, image + piece_image_moves[i], 4);
        word += block - PIECE_IMAGE_LINKED_AT;
        memcpy(image + piece_image_moves[i], &word, 4);
    }
    for (i = 0; i < PIECE_IMAGE_BYTES; i++)
        if ((i < PIECE_IMAGE_TABLE || i >= PIECE_IMAGE_TABLE + sizeof(PieceTable)) && image[i] != *(u8 *)(uptr)(block + i)) differ++;
    if (differ) violation("the piece does not lie in the phone program as the build made it, bytes that differ", differ);
    if (t->mark != PIECE_MARK || t->level || t->entry_setup != block + PIECE_IMAGE_ENTRY_SETUP || t->entry_thread != block + PIECE_IMAGE_ENTRY_THREAD ||
        t->message_at < block || t->message_at + t->message_room > block + ASIDE_BYTES || t->ring_at < t->message_at + t->message_room ||
        t->ring_at + t->ring_room > block + ASIDE_BYTES || t->settings_at < block + PIECE_IMAGE_BYTES || t->settings_at + t->settings_room > t->message_at)
        violation("the piece's table does not say what it should when the piece is placed", t->level);
    world.entry_setup = t->entry_setup;
    world.entry_thread = t->entry_thread;
    flushes++;
    say("the phone program: the piece lies as the build made it, moved to its place; words moved: ", PIECE_IMAGE_MOVES);
    return 1;
}

static i32 s_CloseHandle(HANDLE handle)
{
    (void)handle;
    return 1;
}

static void s_Sleep(u32 ms)
{
    Sleep(ms);
}

static u32 s_GetTickCount(void)
{
    return GetTickCount();
}

static HANDLE s_CreateThread(void *security, uptr stack, u32 (*entry)(void *), void *argument, u32 flags, u32 *id)
{
    (void)security, (void)stack, (void)entry, (void)argument, (void)flags, (void)id;
    return NULL; /* never called as a function here: the piece calls it by its number (harness_call) */
}

/* ---- the meeting place, the face and the driver display's plane, made up ---- */

static u64 meeting_room[(sizeof(SecondMeeting) + 7) / 8];

static u32 last_error;

static u32 s_GetLastError(void)
{
    return last_error;
}

static void s_SetLastError(u32 code)
{
    last_error = code;
}

static HANDLE s_CreateFileMappingW(HANDLE file, void *security, u32 protection, u32 size_high, u32 size_low, const wch *name)
{
    static const wch wanted[] = SECOND_MEETING_NAME;
    u32 i;
    (void)file, (void)security, (void)protection, (void)size_high;
    if (size_low != sizeof(SecondMeeting)) violation("shared memory of another size than the meeting place was asked for", size_low);
    for (i = 0; wanted[i] && name[i] == wanted[i]; i++) {
    }
    if (wanted[i] || name[i]) violation("shared memory was asked for under another name than the meeting place's", name[0]);
    if (told.nomeeting) {
        last_error = 8;
        return NULL;
    }
    return (HANDLE)(uptr)0x7100;
}

static void *s_MapViewOfFile(HANDLE shared, u32 access, u32 offset_high, u32 offset_low, uptr bytes)
{
    (void)access, (void)offset_high, (void)offset_low, (void)bytes;
    return (uptr)shared == 0x7100 ? meeting_room : NULL;
}

/* The face: its count goes on, it reads the ring as the real one will, and for every picture it says that the other of its
 * two pictures holds a new one. As the real one, it says where its pictures lie when it has drawn one, and what it said
 * stays in the meeting place when it is ended from outside. */
#define FACE_FIRST 0x90000000u
#define FACE_SECOND 0x9012C000u
static volatile u32 face_on, face_ended, face_pictures, face_settings, face_out_of_row, face_begun;
static volatile u32 turn_at_face, turn_at_link; /* the face's count of pictures when it began, and when the phone link's object was made */

static u32 face_thread(void *unused)
{
    SecondMeeting *m = (SecondMeeting *)meeting_room;
    u32 at = m->ring_put, row = m->ring_count, head[3], need;
    (void)unused;
    turn_at_face = m->turn;
    face_begun = 1;
    while (face_on) {
        m->face_count++;
        while (at != m->ring_put) {
            memcpy(head, m->ring + at, 4);
            if (at + 4 > SECOND_RING_ROOM || head[0] == PIECE_RING_TURN) {
                at = 0;
                continue;
            }
            memcpy(head, m->ring + at, sizeof head);
            need = PIECE_RING_HEAD + ((head[0] + 3u) & ~3u);
            if (head[2] != row) face_out_of_row++;
            row = head[2] + 1;
            at += need;
            if (head[1] == 1) {
                face_settings++;
            } else {
                face_pictures++;
                m->surface[0] = FACE_FIRST;
                m->surface[1] = FACE_SECOND;
                m->front ^= 1u;
                m->face_drawn++;
                m->turn++;
            }
        }
        Sleep(1);
    }
    face_ended = 1;
    return 0;
}

/* The driver display's plane (plane2.inc in the program; here its other side, with the record that part keeps). */
#define CAR_FIRST 0x80700000u
#define CAR_SECOND 0x8082C000u
static u32 plane_now[2] = {CAR_FIRST, CAR_SECOND}, plane_leads, plane_backs, plane_backs_asked, plane_refuses, plane_gives_up, plane_back_refused;
static u32 plane_record; /* something of this program's may stand in the plane */

int plane2_lead(u32 address)
{
    SecondMeeting *m = (SecondMeeting *)meeting_room;
    if (address != FACE_FIRST && address != FACE_SECOND) violation("the driver display's plane was led to an address the face never gave", address);
    if (!face_on) violation("the driver display's plane was led to a picture of a face that is gone", address);
    if (m->turn == turn_at_face) violation("the driver display's plane was led to a picture that the face now living has not drawn", address);
    if (m->turn == turn_at_link) violation("the driver display's plane was led to a picture drawn before this phone was plugged in", address);
    if (plane_refuses || plane_gives_up) return -1; /* (given up: what stands in the plane stays, and stays on record) */
    plane_now[0] = plane_now[1] = address;
    plane_record = 1;
    plane_leads++;
    return 1;
}

int plane2_back(void)
{
    plane_backs_asked++;
    if (plane_back_refused) return 0;
    if (plane_record) plane_backs++;
    plane_now[0] = CAR_FIRST;
    plane_now[1] = CAR_SECOND;
    plane_record = 0;
    return 1;
}

int plane2_on_record(void)
{
    return (int)plane_record;
}

int plane2_shown(u32 *first, u32 *second)
{
    *first = 0x00004310u;
    *second = 0x00000020u;
    return 1;
}

/* ---- the system and the network as the piece calls them, by their numbers ---- */

static struct {
    u32 listener;                  /* the socket the reader listens on */
    volatile u32 wants, connected; /* the phone has asked to connect; the reader has taken it */
    volatile u32 closed;           /* the phone has closed its end */
    u8 bytes[0x200000];
    volatile u32 put, got;
} net;
static volatile u32 threads_made, threads_ended, sockets_closed;

static u32 reader_thread(void *argument)
{
    piece_reader((PieceTable *)argument);
    threads_ended++;
    return 0;
}

static u32 harness_call(u32 routine, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, int *known)
{
    u32 found, n, began;
    uptr own;
    *known = 1;
    memcpy(&own, &os.CreateThread, sizeof own);
    if (routine == (u32)own) {
        if (a || b || c != world.entry_thread || d != (u32)(uptr)world.table || e)
            violation("the reader thread was asked for with other things than the piece's own", c);
        *word_at(f) = 4711 + threads_made;
        threads_made++;
        WORLD_LOCK();
        net.listener = world.listener;
        net.wants = net.connected = net.closed = net.put = net.got = 0;
        WORLD_UNLOCK();
        return CreateThread(0, 0, reader_thread, world.table, 0, 0) ? 0x900 + threads_made : 0;
    }
    memcpy(&own, &os.Sleep, sizeof own);
    if (routine == (u32)own) {
        Sleep(a);
        return 0;
    }
    memcpy(&own, &os.GetTickCount, sizeof own);
    if (routine == (u32)own) return GetTickCount();
    memcpy(&own, &os.CloseHandle, sizeof own);
    if (routine == (u32)own) return 1;
    switch (routine) {
    case NET_SELECT:
        if (a || c || d) violation("the network was looked at in another form than the piece's own", a);
        if (*word_at(b) != 1 || *word_at(e) != 0 || *word_at(e + 4) != 250000u) violation("the set of sockets or the time of a look is not the piece's own", *word_at(e + 4));
        found = *word_at(b + 4);
        for (began = GetTickCount(); GetTickCount() - began < 250;) { /* by the clock: a short wait of this PC is a long one */
            if (found == net.listener && net.wants && !net.connected) return 1;
            if (found == net.listener + 1 && (net.put != net.got || net.closed)) return 1;
            if (found != net.listener && found != net.listener + 1) return 0; /* a socket of a reader before this one */
            Sleep(1);
        }
        return 0;
    case NET_ACCEPT:
        if (a != net.listener || b || c) violation("a connection was taken from another socket than the listener", a);
        net.connected = 1;
        return net.listener + 1;
    case NET_RECV:
        if (a != net.listener + 1 || d) violation("bytes were read from another socket than the connection", a);
        WORLD_LOCK();
        n = net.put - net.got;
        if (n > c) n = c;
        if (n) memcpy(at(b, n), net.bytes + net.got, n);
        net.got += n;
        WORLD_UNLOCK();
        return n; /* nought: the phone has closed */
    case NET_CLOSE:
        if ((a & ~0xF1u) != 0x700) violation("a socket was closed that is not the piece's own", a);
        sockets_closed++;
        return 0;
    default:
        (void)g;
        *known = 0;
        return 0;
    }
}

/* ---- the made-up phone, and the library's calls into what its pointers hold ---- */

static u32 words(u32 address)
{
    return *word_at(address);
}

static void data_word(u32 address, u32 value)
{
    memcpy(data_bytes + (address - DATA_FROM), &value, 4);
}

/* The phone program's own word about the phone's session: in its data, where the keeper reads it, and in the stretch, where
 * the piece's logic, which runs in this program, reads it (s_WriteProcessMemory says how the piece comes to look there). */
static void session_word(u32 value)
{
    data_word(PHONE_SESSION, value);
    *word_at(UP_WORD_AT) = value;
}

static int until(volatile u32 *what, u32 ms)
{
    u32 began = GetTickCount();
    while (!*what && GetTickCount() - began < ms) Sleep(1);
    return *what != 0;
}

static int led(void)
{
    return block && words(SERVER_AT + 0x1C) == block + PIECE_IMAGE_ENTRY_PROPERTY && words(SERVER_AT + 0x24) == block + PIECE_IMAGE_ENTRY_SESSION;
}

/* What a pointer holds is called: the piece's entry, or the library's own function, and nothing else. 1: the piece's. */
static int calls(u32 at, u32 own, u32 entry, const char *what)
{
    u32 holds = words(at);
    if (block && holds == block + entry) return 1;
    if (holds != own) violation(what, holds);
    return 0;
}

static void a_link(int slow)
{
    WORLD_LOCK();
    memset(at(SERVER_AT, 0x100), 0, 0x100);
    *word_at(SERVER_AT + 0x10) = CLIENT_AT;
    if (!slow) {
        *word_at(SERVER_AT + 0x1C) = told.foreign == 1 ? 0x00123454u : told.older_led ? OLD_PROPERTY : L(O_ORIGINAL_PROPERTY);
        *word_at(SERVER_AT + 0x24) = told.foreign == 2 ? 0x00123458u : told.older_led ? OLD_MADE : L(O_ORIGINAL_SESSION);
    }
    *word_at(CLIENT_AT + 4) = 0;
    *word_at(CLIENT_AT) = SERVER_AT;
    turn_at_link = ((SecondMeeting *)meeting_room)->turn;
    WORLD_UNLOCK();
    put("phone: the phone link's object is made\n");
    if (slow) {
        Sleep(40);
        *word_at(SERVER_AT + 0x1C) = L(O_ORIGINAL_PROPERTY);
        *word_at(SERVER_AT + 0x24) = L(O_ORIGINAL_SESSION);
        put("phone: its two pointers are filled\n");
    }
}

static void a_question(u32 answer, u32 key, u32 returns_to_builder)
{
    u32 sp = STACK_AT + 0x1000u;
    frame_of_a_question(sp, CLIENT_AT, answer, returns_to_builder); /* as the library's own instructions leave it (piece_world.inc) */
    if (calls(SERVER_AT + 0x1C, L(O_ORIGINAL_PROPERTY), PIECE_IMAGE_ENTRY_PROPERTY, "the library would have called a single value's function that is neither its own nor the piece's"))
        piece_on_property(world.table, sp, key, L(O_RETURN_PROPERTY));
}

static void a_session(int early)
{
    u32 began = GetTickCount();
    if (!early)
        while (!led() && GetTickCount() - began < 300) Sleep(1);
    WORLD_LOCK();
    memset(at(SESSION_AT, 0x400), 0, 0x400);
    *word_at(SESSION_AT + PIECE_SESSION_SETUP) = told.older_led ? OLD_SETUP : L(O_ORIGINAL_SETUP);
    *(u16 *)at(SESSION_AT + PIECE_SESSION_FAMILY, 2) = 23;
    *word_at(SESSION_AT + PIECE_SESSION_PAIRED) = 0x00812340u;
    WORLD_UNLOCK();
    /* The library calls what the phone link's pointer holds: the car's own function notes the session; the piece's entry
     * lets it run first. */
    if (told.older_led && words(SERVER_AT + 0x24) == OLD_MADE) {
        *word_at(CLIENT_AT + 4) = SESSION_AT; /* (the older piece's entry: nothing of it runs here) */
    } else if (calls(SERVER_AT + 0x24, L(O_ORIGINAL_SESSION), PIECE_IMAGE_ENTRY_SESSION, "the library would have called a new session's function that is neither its own nor the piece's")) {
        *word_at(CLIENT_AT + 4) = SESSION_AT;
        piece_on_session(world.table, SERVER_AT, SESSION_AT);
    } else {
        *word_at(CLIENT_AT + 4) = SESSION_AT;
    }
    session_word(2);
    say("phone: the session is made; its pointer for a set-up is the piece's own: ", block && words(SESSION_AT + PIECE_SESSION_SETUP) == block + PIECE_IMAGE_ENTRY_SETUP);
}

static u32 a_setup(u32 request, u32 reply)
{
    u32 sp = STACK_AT + 0x2000u;
    frame_of_a_setup(sp, L(N_DEVICE), reply, L(O_RETURN_SETUP_CALLER)); /* the request's name where the library keeps it, the reply in its caller's variable */
    if (told.older_led && words(SESSION_AT + PIECE_SESSION_SETUP) == OLD_SETUP) return reply;
    if (calls(SESSION_AT + PIECE_SESSION_SETUP, L(O_ORIGINAL_SETUP), PIECE_IMAGE_ENTRY_SETUP, "the library would have called a set-up's function that is neither its own nor the piece's"))
        piece_on_setup(world.table, sp, request, L(O_RETURN_SETUP), SESSION_AT);
    return reply;
}

static void a_first_setup(void)
{
    u32 request, reply;
    WORLD_LOCK();
    request = make(K_DICT);
    set(request, L(N_DEVICE), number_object(1));
    reply = make(K_DICT);
    WORLD_UNLOCK();
    show_as("phone: reply to the first set-up", a_setup(request, reply));
}

static void an_info(void)
{
    u32 answer, screens, first, found;
    WORLD_LOCK();
    answer = make(K_DICT);
    set(answer, L(N_DEVICE), number_object(0xD15B));
    if (words(CLIENT_AT + 4)) {
        screens = make(K_LIST);
        first = make(K_DICT);
        set(first, L(N_FEATURES), number_object(8));
        set(first, L(N_WIDE), number_object(748));
        set(first, L(N_HIGH), number_object(856));
        append(screens, first);
        set(answer, L(N_DISPLAYS), screens);
    }
    WORLD_UNLOCK();
    if (told.older_led && words(SERVER_AT + 0x1C) == OLD_PROPERTY) {
        show_as("phone: answer", answer);
        return;
    }
    a_question(answer, L(N_AUDIO_FORMATS), L(0x06C00));
    a_question(answer, L(N_MORE_FEATURES), L(0x06D20));
    a_question(answer, L(N_VEHICLE), L(O_RETURN_LAST));
    WORLD_LOCK();
    found = get(answer, L(N_DISPLAYS));
    declared = found && object(found)->count == 2;
    WORLD_UNLOCK();
    show_as("phone: answer", answer);
}

static void some_streams(void)
{
    u32 request, streams, entry, reply, found, i, second_asked = (declared && !told.streams_never) || told.streams_always;
    WORLD_LOCK();
    request = make(K_DICT);
    streams = make(K_LIST);
    for (i = 0; i < 1 + second_asked; i++) {
        entry = make(K_DICT);
        set(entry, L(N_TYPE), number_object(i ? PIECE_KIND_SECOND : 110));
        set(entry, L(N_STREAM_NUMBER), number_object(i ? world.stream_number : 0x99));
        append(streams, entry);
    }
    set(request, L(N_STREAMS), streams);
    reply = make(K_DICT);
    WORLD_UNLOCK();
    show_as("phone: reply to the set-up with streams", a_setup(request, reply));
    session_word(4);
    WORLD_LOCK();
    found = get(reply, L(N_STREAMS));
    WORLD_UNLOCK();
    if (found && second_asked) {
        /* The phone connects to the port it was told. */
        Sleep(10);
        net.wants = 1;
        say("phone: connects to the second stream's port; the reader took the connection: ", until(&net.connected, 1500));
    }
}

static u32 pictures_sent; /* on this stream: a picture's place in the row is the secrecy's counter */

static void some_pictures(u32 count)
{
    static u8 one[0x10000];
    u32 i, n;
    if (!net.connected) {
        put("phone: no second stream to send on\n");
        return;
    }
    if (!pictures_sent) {
        n = phone_message(one, 1, 40, 0, 0, 0, 0);
        WORLD_LOCK();
        memcpy(net.bytes + net.put, one, n);
        net.put += n;
        WORLD_UNLOCK();
    }
    for (i = 0; i < count; i++) {
        n = phone_message(one, 0, 300 + 97 * (pictures_sent % 40), 1, pictures_sent, told.bad && i + 1 == told.bad, 0);
        WORLD_LOCK();
        if (net.put + n <= sizeof net.bytes) {
            memcpy(net.bytes + net.put, one, n);
            net.put += n;
        }
        WORLD_UNLOCK();
        pictures_sent++;
        Sleep(told.every ? told.every : 3);
    }
    told.bad = 0;
    say("phone: pictures sent on the second stream so far: ", pictures_sent);
}

static void an_unplug(void)
{
    net.closed = 1;
    net.wants = 0;
    Sleep(5);
    WORLD_LOCK();
    session_word(1);
    *word_at(CLIENT_AT + 4) = 0;
    *word_at(CLIENT_AT) = 0;
    WORLD_UNLOCK();
    declared = 0;
    pictures_sent = 0;
    put("phone: the phone is gone: its session and its link with it\n");
}

static void show_state(void)
{
    PieceTable *table = world.table;
    u32 a = words(SERVER_AT + 0x1C), b = words(SERVER_AT + 0x24), c = words(SESSION_AT + PIECE_SESSION_SETUP), i;
    WORLD_LOCK();
    put("pointers:");
    put(" property="), put(!words(CLIENT_AT) ? "none" : a == L(O_ORIGINAL_PROPERTY) ? "library" : block && a == block + PIECE_IMAGE_ENTRY_PROPERTY ? "piece" : a == OLD_PROPERTY ? "older" : "other");
    put(" session="), put(!words(CLIENT_AT) ? "none" : b == L(O_ORIGINAL_SESSION) ? "library" : block && b == block + PIECE_IMAGE_ENTRY_SESSION ? "piece" : b == OLD_MADE ? "older" : "other");
    put(" setup="), put(!words(CLIENT_AT + 4) ? "none" : c == L(O_ORIGINAL_SETUP) ? "library" : block && c == block + PIECE_IMAGE_ENTRY_SETUP ? "piece" : c == OLD_SETUP ? "older" : "other");
    put("\n");
    if (told.older) say("the older piece's switch: ", words(OLD_SWITCH));
    put(plane_now[0] == CAR_FIRST && plane_now[1] == CAR_SECOND ? "plane now: the car's own\n" : "plane now: led\n");
    {
        SecondStatus now;
        second_status(&now);
        say("held against the second screen now: ", now.ended);
        say("stood down now: ", (u32)now.stood_down);
    }
    if (table) {
        put("table:");
#define SHOW(field) put(" " #field "="), put_number(table->field, 10)
        SHOW(level), SHOW(stop), SHOW(end_generation), SHOW(tripped), SHOW(count_property), SHOW(count_last), SHOW(count_declared), SHOW(count_not_led);
        SHOW(count_session), SHOW(count_session_led), SHOW(count_setup), SHOW(count_setup_first), SHOW(count_setup_streams), SHOW(count_second);
        SHOW(stream_up), SHOW(port), SHOW(count_accepted), SHOW(count_messages), SHOW(count_pictures), SHOW(count_settings), SHOW(count_cleared);
        SHOW(count_bad), SHOW(clear_off), SHOW(count_asked), SHOW(shown), SHOW(ring_count), SHOW(ring_turns), SHOW(readers), SHOW(generation);
        SHOW(declare_high), SHOW(declare_kind), SHOW(count_setup_none), SHOW(count_setup_other), SHOW(count_alone), SHOW(count_unsent), SHOW(ask_whole);
        SHOW(count_short), SHOW(settings_bytes);
        put(" alive_age="), put_number(GetTickCount() - table->alive_at, 10);
        put("\n");
    }
    for (i = 6; i < 8; i++) {
        char *text = files[i];
        u32 k;
        put(i == 6 ? "record second.txt:" : "record second.2.txt:");
        for (k = 0; k < (u32)file_bytes[i]; k++) {
            char one[2] = {text[k] == '\n' ? ' ' : text[k], 0};
            if (k == 0 || text[k - 1] == '\n') put(" ");
            if (text[k] != '\n') put(one);
        }
        put("\n");
    }
    WORLD_UNLOCK();
}

/* ---- the run ---- */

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
    if (*p && *p != ' ' && word[-1] != '=') return 0; /* a whole word, or one that ends in "=" */
    *after = p;
    return 1;
}

void second_test_start(void)
{
    const wch *p = GetCommandLineW(), *q;
    SecondStatus status;
    int made = 0;
    u32 i;
    InitializeCriticalSection(section);
    world_begin();
    world.library = LIBRARY_AT;
    world.stream_number = 0x1122334455667788ull;
    os.OpenProcess = s_OpenProcess;
    os.ReadProcessMemory = s_ReadProcessMemory;
    os.WriteProcessMemory = s_WriteProcessMemory;
    os.VirtualQueryEx = s_VirtualQueryEx;
    os.VirtualAllocEx = s_VirtualAllocEx;
    os.FlushInstructionCache = s_FlushInstructionCache;
    os.CloseHandle = s_CloseHandle;
    os.Sleep = s_Sleep;
    os.GetTickCount = s_GetTickCount;
    os.CreateThread = s_CreateThread;
    os.CreateFileMappingW = s_CreateFileMappingW;
    os.MapViewOfFile = s_MapViewOfFile;
    os.GetLastError = s_GetLastError;
    os.SetLastError = s_SetLastError;
    *word_at(UP_WORD_AT) = 1;
    second_times.look = 2, second_times.idle = 3, second_times.hold = 80, second_times.came_up = 400, second_times.report = 150;
    second_times.alone = 3000, second_times.face_gone = 300, second_times.back_again = 100;
    second_times.ask_first = 100, second_times.ask_again = 300; /* (the piece serves an asking at its next look: a quarter of a second at most) */
    second_times.leave = 0; /* unless a word says otherwise: the plane goes back the moment the phone is gone, as most tests take it */
    second_times.asked_out = 300; /* "askedfor=" says otherwise */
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
        /* the made-up car */
        if (word_is(p, "build=other", &q)) told.build_other = 1;
        else if (word_is(p, "noprogram", &q)) told.noprogram = 1;
        else if (word_is(p, "nolibrary", &q)) told.nolibrary = 1;
        else if (word_is(p, "size=other", &q)) told.size_other = 1;
        else if (word_is(p, "slot=other", &q)) told.slot_other = 1;
        else if (word_is(p, "stretch=", &q)) told.stretch = number_from(&q);
        else if (word_is(p, "table=", &q)) told.table = number_from(&q);
        else if (word_is(p, "name=", &q)) told.name = number_from(&q);
        else if (word_is(p, "net=outside", &q)) told.net_outside = 1;
        else if (word_is(p, "system=other", &q)) told.system_other = 1;
        else if (word_is(p, "noaside", &q)) told.noaside = 1;
        else if (word_is(p, "readback=other", &q)) told.readback = 1;
        else if (word_is(p, "record=fails", &q)) told.record_fails = 1;
        else if (word_is(p, "record=works", &q)) told.record_fails = 0;
        else if (word_is(p, "keyfails", &q)) world.keyfails = 1;
        else if (word_is(p, "record=", &q)) {
            /* The record an earlier start of the program left: the text of its newest file, with _ for the end of a line. */
            for (file_bytes[6] = 0; *q && *q != ' ' && file_bytes[6] < 390; q++) files[6][file_bytes[6]++] = *q == '_' ? '\n' : *q == '~' ? ' ' : (char)*q;
        }
        else if (word_is(p, "older=led", &q)) told.older = told.older_led = 1;
        else if (word_is(p, "older=noswitch", &q)) told.older = 2;
        else if (word_is(p, "older=nomark", &q)) told.older = 3;
        else if (word_is(p, "plane=left", &q)) plane_record = 1, plane_now[0] = plane_now[1] = FACE_FIRST;
        else if (word_is(p, "older", &q)) told.older = 1;
        else if (word_is(p, "nomeeting", &q)) told.nomeeting = 1;
        else if (word_is(p, "alone=", &q)) second_times.alone = number_from(&q);
        else if (word_is(p, "leave=", &q)) second_times.leave = number_from(&q);
        else if (word_is(p, "askedfor=", &q)) second_times.asked_out = number_from(&q);
        else if (word_is(p, "plane=givesup", &q)) plane_gives_up = 1;
        else if (word_is(p, "planeback=refused", &q)) plane_back_refused = 1;
        else if (word_is(p, "planeback=taken", &q)) plane_back_refused = 0;
        else if (word_is(p, "foreign=property", &q)) told.foreign = 1;
        else if (word_is(p, "foreign=session", &q)) told.foreign = 2;
        else if (word_is(p, "drift=", &q)) told.drift = number_from(&q);
        else if (word_is(p, "every=", &q)) told.every = number_from(&q);
        else if (word_is(p, "bad=", &q)) told.bad = number_from(&q);
        else if (word_is(p, "streams=never", &q)) told.streams_never = 1, told.streams_always = 0;
        else if (word_is(p, "streams=always", &q)) told.streams_always = 1, told.streams_never = 0;
        else if (word_is(p, "streams=told", &q)) told.streams_always = told.streams_never = 0;
        else if (word_is(p, "plane=refuses", &q)) plane_refuses = 1;
        else if (word_is(p, "writes=refused", &q)) told.refused = 1;
        else if (word_is(p, "writes=taken", &q)) told.refused = 0;
        else if (word_is(p, "blockreads=refused", &q)) told.block_reads_refused = 1;
        else if (word_is(p, "blockreads=taken", &q)) told.block_reads_refused = 0;
        else {
            /* what happens: the car is made at the first of these */
            if (!made) {
                made = 1;
                program_made();
                if (told.older) *word_at(OLD_SWITCH) = told.older == 2 ? 0x00012345u : 2;
                /* A piece's table stands around its switch: its mark two words in front of it (inside/piece.h). "older=nomark":
                 * what the record names as a switch holds a step, and no piece's table stands around it. */
                if (told.older) *word_at(OLD_SWITCH - 8) = told.older == 3 ? 0x00000007u : PIECE_MARK;
            }
            if (word_is(p, "start=", &q)) say("second_start answers: ", (u32)second_start(number_from(&q)));
            else if (word_is(p, "end", &q)) say("second_end answers: ", (u32)second_end());
            else if (word_is(p, "wayback", &q)) say("second_way_back answers: ", (u32)second_way_back());
            else if (word_is(p, "forgiven", &q)) say("second_forgiven answers: ", (u32)second_forgiven());
            else if (word_is(p, "askedout", &q)) second_asked_out(); /* the driver is asked to take the phone out and put it in again */
            else if (word_is(p, "link=slow", &q)) a_link(1);
            else if (word_is(p, "link", &q)) a_link(0);
            else if (word_is(p, "session=early", &q)) a_session(1), a_first_setup();
            else if (word_is(p, "session", &q)) a_session(0), a_first_setup();
            else if (word_is(p, "info", &q)) an_info();
            else if (word_is(p, "streams", &q)) some_streams();
            else if (word_is(p, "phone", &q)) a_link(0), a_session(0), a_first_setup(), an_info(), some_streams();
            else if (word_is(p, "pictures=", &q)) some_pictures(number_from(&q));
            else if (word_is(p, "unplug", &q)) an_unplug();
            else if (word_is(p, "sessiongone", &q)) {
                WORLD_LOCK();
                session_word(1);
                *word_at(CLIENT_AT + 4) = 0;
                WORLD_UNLOCK();
                put("phone: the phone's session is gone; the phone link's object stays\n");
            } else if (word_is(p, "down", &q)) session_word(3);
            else if (word_is(p, "up", &q)) session_word(4);
            else if (word_is(p, "programgone", &q)) told.noprogram = told.program_gone = 1, put("phone program: it has ended\n");
            else if (word_is(p, "programback", &q)) told.noprogram = told.program_gone = 0, put("phone program: it is there again\n");
            else if (word_is(p, "face=gone", &q)) {
                face_on = 0;
                until(&face_ended, 1000);
                put("face: gone\n");
            } else if (word_is(p, "face=takes", &q)) {
                ((SecondMeeting *)meeting_room)->face_given++; /* its decoder has taken a picture */
            } else if (word_is(p, "face=asks", &q)) {
                ((SecondMeeting *)meeting_room)->face_whole++;
            } else if (word_is(p, "face", &q)) {
                face_on = 1, face_ended = 0;
                CreateThread(0, 0, face_thread, 0, 0, 0);
                until(&face_begun, 1000);
                put("face: there\n");
            } else if (word_is(p, "wait=", &q)) Sleep(number_from(&q));
            else if (word_is(p, "ready", &q)) {
                /* until the keeper has placed the piece and said how far it may go, or has given up; three seconds at most */
                u32 began = GetTickCount();
                for (;;) {
                    second_status(&status);
                    if ((status.placed == 1 && status.level) || status.placed < 0 || status.stood_down || GetTickCount() - began >= 3000) break;
                    Sleep(1);
                }
            }
            else if (word_is(p, "show", &q)) show_state();
            else {
                for (q = p; *q && *q != ' '; q++) {
                }
                violation("a word this program does not know", (u64)*p);
            }
        }
        p = q;
    }
    second_status(&status);
    WORLD_LOCK();
    put("status:");
#define STATUS(field) put(" " #field "="), put_number((u32)status.field, 10)
    STATUS(allowed), STATUS(level), STATUS(reached), STATUS(placed), STATUS(led), STATUS(stood_down), STATUS(tripped), STATUS(way), STATUS(stream);
    STATUS(messages), STATUS(pictures), STATUS(cleared), STATUS(bad), STATUS(lost), STATUS(width), STATUS(height), STATUS(plane), STATUS(ended);
    put("\n");
    WORLD_UNLOCK();
    show_state();
    for (i = 0; i < 100 && threads_ended < threads_made; i++) Sleep(5); /* a reader that was told to end has a moment for it */
    WORLD_LOCK();
    put("plane: ");
    put(plane_now[0] == CAR_FIRST && plane_now[1] == CAR_SECOND ? "the car's own" : plane_now[0] == plane_now[1] && (plane_now[0] == FACE_FIRST || plane_now[0] == FACE_SECOND) ? "the face's picture" : "something else");
    put("\n");
    WORLD_UNLOCK();
    say("plane led, times: ", plane_leads);
    say("plane put back, times: ", plane_backs);
    say("plane asked back, times: ", plane_backs_asked);
    say("the keeper's count for the face: ", ((SecondMeeting *)meeting_room)->keeper_count);
    say("the face read pictures: ", face_pictures);
    say("the face read settings: ", face_settings);
    say("the face read out of row: ", face_out_of_row);
    say("on record: ", (u32)second_on_record());
    say("writes of the older piece's switch: ", old_switch_writes);
    say("memory set aside, times: ", aside_count);
    say("the unit told of changed instructions, times: ", flushes);
    say("writes into the block: ", writes_block);
    say("writes of a pointer: ", writes_pointer);
    say("reader threads made: ", threads_made);
    say("reader threads ended: ", threads_ended);
    say("sockets closed: ", sockets_closed);
    say("commands for a whole picture: ", world.commands_whole);
    say("commands to show: ", world.commands_show);
    say("objects the piece made and did not let go of: ", objects_kept());
    say("violations: ", violations);
    flush();
    ExitProcess(violations ? 1 : 0);
}
