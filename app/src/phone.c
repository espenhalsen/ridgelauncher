/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The keeper of the phone picture: what the program does to the car's phone program so that the
 * phone goes on drawing while this program's large view is in front (from version 0.8).
 *
 * What the whole part does is in docs/plans/2026-12-28-version-0.8-design.md. This file is the
 * one that writes, so the rules it writes under stand here. They are of the same kind as the
 * rules of change.inc, which are for lines of a plan carried out once; this part writes by
 * itself, many times a second, at places that are fixed in the source.
 *
 * THE RULES
 *
 *  1. THE STICK'S WORD. The keeper is begun by a line of a plan on the stick, "keep N", and by
 *     nothing else; the line is carried out only when the stick holds RIDGE\write.txt, as every
 *     line that changes something (copy.c). N is the highest stage allowed, from 1 to 7: a stage
 *     is everything of the stages before it and one thing more (the design's section 6). "keep
 *     off", "restore" and the end of the plan end it, with the way back.
 *
 *  2. ONLY THE ONE BUILD OF THE PHONE PROGRAM. Before anything is written, the code of the phone
 *     program as it runs (the words from PHONE_CODE_FROM up to PHONE_CODE_TO) has the checksum
 *     PHONE_BUILD, and each fixed address this file uses stands as a whole word somewhere in that
 *     code. The checksum says it is the build the places are known for; the addresses say that
 *     the code itself uses those places. Otherwise nothing is written, ever, and the picture
 *     says which checksum was found.
 *
 *  3. ONLY NAMED PLACES, AND ONLY OVER KNOWN VALUES. Every place is in the one table below: a
 *     fixed address in the phone program's own data, or a fixed way from one (a pointer, then an
 *     offset). Each has the set of values it may hold before it is written; found holding
 *     anything else it is left alone. For the size, whose numbers stay written, the part then
 *     stands down: it makes its way back at every place that still holds exactly what this
 *     program wrote, and writes nothing into the phone program after that. For a single word or
 *     byte of the course the step is not made, and is asked for again later. THE AREAS FOR
 *     TOUCHES are the one place whose value is not the phone program's own but the home screen's
 *     to say (where its video panel lies), and it has said more than one (test T-0019): there,
 *     any four numbers that can be an area of this screen are the car's own. They are noted in
 *     the record before this program's are written over them, and they are what the way back
 *     puts there again. Four numbers that can be no area are left alone, and then no press is
 *     handed on; the picture stays. A pointer is followed only into the phone program's own
 *     working memory, in use and writable. Each write is one byte, or one whole word at a
 *     multiple of four.
 *
 *  4. SHARED MEMORY: TWO THINGS, EACH PROVEN FIRST. The video ring is used only when its first
 *     word is its mark; the queue of calls only when its room word is the known one and the
 *     phone program is in the table of servers. Neither is ever made by this program: each is
 *     found in the phone program's memory before it is opened by its name, and an opening that
 *     turns out to have made the thing is closed at once and never used. The large size is told
 *     only while the ring is guarded, and the guard stays for as long as the keeper lives, also
 *     after standing down: a phone that was told the large size is not to draw for the car's
 *     own player.
 *
 *  5. A CALL INTO THE CAR'S CALL SYSTEM only when the phone program's queue is free and has
 *     stood still; under its lock, with everything looked at again under the lock; the function
 *     called is number nought and no other; and the phone program is never left waiting: once it
 *     has answered, the state is made nought and its event set again, in that order, whatever
 *     became of the call, and only a state that this program made is ever made nought.
 *
 *  6. A RECORD OF WHAT DOES NOT HEAL BY ITSELF, written to the program's data folder before the
 *     first write and taken off when the thing is put back: the size a phone is told (the six
 *     numbers and the first record of the library's list), the two areas for touches, a call
 *     that is open, that the phone has the screen for this program, and (stage 7) that the phone
 *     program is told it noted "the phone" while the car has borrowed the screen, with the home
 *     screen's own word that stood there. It is kept in two files
 *     written in turn and read back, so that a write that fails leaves the record before it.
 *
 *  7. THE WAY BACK IS ALWAYS MADE, BY WHOEVER IS LEFT. The keeper lives in the program that
 *     carries out the plan, which the car does not end, and not in the face, which it does (the
 *     design's section 14): a face that is gone is a large view that is left, and the screen is
 *     given back. At its own end the keeper puts everything back, with a phone there or not: a
 *     phone that was told the large size keeps it until it is plugged in anew, and the next one
 *     is told the car's own. What an earlier life left on record is put back by the next keeper
 *     that begins, in its own course, and by the plan's line "restore" when no keeper runs. A
 *     screen that could not be given back is given back by whoever looks next, until it is.
 *
 *  8. ONE AT A TIME. A lock of this program's own, taken by the keeper for as long as it lives,
 *     keeps two copies of this part apart: a keeper that does not get it ends at once.
 *
 * What the rules do not give: the call of rule 5 is made beside the car's home screen, which
 * fills the same queue in three steps with the lock let go between them. The looks narrow the
 * moment in which the two can meet; they do not close it (the design, section 13).
 *
 * This file is built up stage by stage. */
#include "jobs.h"
#include "phone.h"

/* ---- rule 2: the build ---- */

/* The checksum the build of the phone program is known by: over the words of its code, each
 * taken into the sum and the sum multiplied on. */
u32 phone_code_sum(const u8 *code, u32 bytes)
{
    u32 sum = 0x811C9DC5u, i;
    for (i = 0; i + 4 <= bytes; i += 4)
        sum = (sum ^ ((u32)code[i] | (u32)code[i + 1] << 8 | (u32)code[i + 2] << 16 | (u32)code[i + 3] << 24)) * 0x01000193u;
    return sum;
}

/* How often that address stands as a whole word in the code. */
u32 phone_code_names(const u8 *code, u32 bytes, u32 address)
{
    u32 count = 0, i;
    for (i = 0; i + 4 <= bytes; i += 4)
        if (((u32)code[i] | (u32)code[i + 1] << 8 | (u32)code[i + 2] << 16 | (u32)code[i + 3] << 24) == address) count++;
    return count;
}

const u32 phone_fixed[PHONE_FIXED] = {
    PHONE_WORD_OF_THE_HOME_SCREEN, PHONE_CLIENT, PHONE_SESSION, PHONE_WHAT_TO_OPEN, PHONE_SCREEN, PHONE_INPUT,
    PHONE_ASK_THE_PHONE, PHONE_BUT_DO_NOT, PHONE_PLAYER_HAS_LOADED, PHONE_LIBRARY_SLOT,
};

/* The code as it was read from the running program: 1 when it is the build, with every fixed
 * address in it. `sum` gets the checksum found, `lacks` the first fixed address that is not
 * there (nought when none lacks). */
int phone_code_is_the_build(const u8 *code, u32 bytes, u32 *sum, u32 *lacks)
{
    i32 i;
    *sum = phone_code_sum(code, bytes);
    *lacks = 0;
    for (i = 0; i < PHONE_FIXED; i++)
        if (!phone_code_names(code, bytes, phone_fixed[i])) {
            *lacks = phone_fixed[i];
            break;
        }
    return bytes == PHONE_CODE_TO - PHONE_CODE_FROM && *sum == PHONE_BUILD && !*lacks;
}

#if RIDGE_HOSTED
/* For the tests and the desk: rule 2 held against a copy of the phone program as it lay in memory,
 * a file that begins where the program does (PHONE_BASE). */
i32 phone_code_file(const wch *path)
{
    enum { FILE_MOST = 0x100000 };
    u8 *file = mem_get(FILE_MOST + 16);
    u32 sum, lacks, from = PHONE_CODE_FROM - PHONE_BASE, bytes = PHONE_CODE_TO - PHONE_CODE_FROM;
    i32 got, i, result = 1;
    if (!file) return 1;
    got = file_load(path, (char *)file, FILE_MOST + 1);
    if (got < 0 || (u32)got < from + bytes) {
        log_line("phone: the file holds %d bytes: the code from %x up to %x is not all in it", got, PHONE_CODE_FROM, PHONE_CODE_TO);
    } else {
        int is = phone_code_is_the_build(file + from, bytes, &sum, &lacks);
        log_line("phone: the code from %x up to %x has the checksum %08x: %s", PHONE_CODE_FROM, PHONE_CODE_TO, sum,
                 sum == PHONE_BUILD ? "the build the places are known for" : "ANOTHER BUILD: nothing would be written");
        for (i = 0; i < PHONE_FIXED; i++)
            log_line("phone:    the address %x stands %u times as a whole word in it", phone_fixed[i],
                     phone_code_names(file + from, bytes, phone_fixed[i]));
        if (lacks) log_line("phone: the address %x is not used by this code: nothing would be written", lacks);
        log_line("phone: rule 2 %s", is ? "holds" : "does NOT hold");
        result = is ? 0 : 1;
    }
    mem_drop(file);
    return result;
}
#endif

#if RIDGE_CE
/* =============================================================================================
 * From here on: the unit's program only. What reads and writes the car's phone program as it runs.
 * ============================================================================================= */

#define PAGE 4096u
#define ACCESS_TO_KEEP 0x0438u    /* ask, read, write: what the system is asked for when the phone program is opened */
#define FOLLOWED_FROM 0x00100000u /* a pointer of the phone program's is followed only to above this (its own file ends below it) */
#define FOLLOWED_TO 0x40000000u   /* and to below this, where libraries begin */
#define SHARED_FROM 0x60000000u   /* where programs have the memory they share with each other */
#define SHARED_TO 0x70000000u

/* The phone link's library, as the phone program has it loaded (the design, section 13). */
#define LIBRARY_SIZE 0xAD000u
#define LIBRARY_SLOT_LEADS 0x730E8u    /* how far into it the function lies whose address PHONE_LIBRARY_SLOT holds */
#define LIBRARY_TELLS 0x576B4u         /* the function that tells a phone its size, from the first record of the list */
#define LIBRARY_LIST 0xA24FCu          /* the library's word that holds the list of records of the told size */
#define LIBRARY_MARK_WORDS 32u         /* so many words at the start of each of the two functions are instructions that do not move with the library */
#define LIBRARY_MARK_SLOT 0x2288DDC4u  /* their checksums: the same in our copies of two starts of the unit, where the library lay at two places */
#define LIBRARY_MARK_TELLS 0x7FEEDC57u
#define LIST_MARK 0x156u    /* the list's first word */
#define LIST_COUNT 0x1Cu    /* how many records it has */
#define LIST_RECORDS 0x20u  /* a pointer to their addresses, the first first */
#define RECORD_MARK 0xD56u  /* a record's first word */
#define RECORD_SIZE 0x18u   /* in a record: width, height, and the two sizes in millimetres */

#define CLIENT_TOLD 0x2Cu     /* in the client object: the record made for the connected phone, or nought */
#define CLIENT_SETTINGS 0x3Cu /* a pointer; SETTINGS_SIX behind what it points at stand the six numbers */
#define SETTINGS_SIX 0x60u
#define INPUT_THREAD 0x08u /* in the input object: the touch thread object, or nought */
#define INPUT_AREA 0x0Cu   /* the area for touches: left, top, width, height */
#define INPUT_WANTED 0x38u /* touches are wanted */
#define INPUT_SPOKE 0x40u  /* written anew at every report of the phone about its modes, and by nothing else */
#define THREAD_AREA 0xF0u  /* in the touch thread object: its own copy of the area */
#define THREAD_KEPT 0x100u /* four words: the finger being sent on (nought: none), a word of the list's own, where the kept touches begin, where they end */
#define TOUCH_BYTES 20u    /* a kept touch: the finger, the time of the touch panel's frame, whether it touches, x, y */
#define TOUCHES_MOST 64u   /* the phone program keeps sixty */

/* Width, height, the two sizes in millimetres, features, pictures a second. */
static const u32 six_car[6] = {748, 480, 134, 86, 8, 60};
static const u32 six_ours[6] = {748, 856, 134, 153, 8, 60};
/* The area for touches. The phone program takes it from the car's home screen (a function of its own stores the four numbers),
 * and what the car has there is not one set of numbers: 10, 424, 748, 480 in every reading up to test T-0018, and 10, 414,
 * 748, 480 in test T-0019, for the same panel. (10, 64, 748, 848 in the copies of T-0016 and T-0017 was this project's own
 * write, not the car's.) So the car's own area is whatever stands there and can be an area of this screen (areas_set). The
 * numbers below are what the phone program begins with: put back only when nothing was noted. */
static const u32 area_car[4] = {10, 424, 748, 480};
static const u32 area_ours[4] = {10, 56, 748, 856};
#define SCREEN_WIDE 768u
#define SCREEN_HIGH 1024u
#define AREA_LEAST 100u /* a panel for a phone's picture is not narrower or lower than this (the ninth reading, 9-N2) */

/* ---- the hand on the phone program ---- */

static struct {
    HANDLE handle;
    u32 id;
    int proven;   /* 0: not looked at yet; 1: rule 2 holds; -1: it does not, and nothing is ever written to this program */
    u32 sum;
    uptr library; /* where the phone link's library lies in it, once that is proven as well */
    int library_said;
} hand;

/* The piece of shared memory in which the keeper and the face meet. Made by whichever of the two comes first. */
#define MEETING_NAME L"RIDGE_PHONE_1"
#define ONE_KEEPER L"RIDGE_KEEPER_1" /* rule 8: the lock the one keeper has */
#define KEEPER_STAGES 7u /* the highest stage a plan may allow (the design's sections 6 and 26) */
#define MEETING_MARK 0x52494447u
#define FACE_GONE_MS 2000u /* a face whose count has stood still this long is gone */
typedef struct {
    volatile u32 mark;
    volatile u32 face_count;   /* goes up at every word of the face while it lives */
    volatile u32 face_large;   /* its large view is up */
    volatile u32 face_presses; /* goes up at every press that begins in its picture */
    volatile u32 face_decoded, face_drawn; /* how many pictures the face has decoded and drawn */
    volatile u32 keeper_count; /* goes up at every look of the keeper */
    PhoneStatus status;        /* where the keeper stands */
    /* A press, from the keeper to the face: the finger and the time under which the phone program kept its beginning. The count
     * goes up last. And back: how many of them the face has given the car's library the notice of, and what it answered last. */
    volatile u32 notice_count, notice_finger, notice_time;
    volatile u32 noticed_count, noticed_answer;
    volatile u32 face_anew;    /* goes up when the face asks for the stream begun anew (its decoder cannot go on from what comes) */
    /* For the face's reading of the ring, which must not go by a word that is half a second old: the stream's first picture is
     * the only one with its parameter sets. `ours_count` goes up each time the keeper asks the phone for its screen, before the
     * call: what the face decoded before that is an old picture. `ours_now` is 1 from that moment until the phone is seen not to
     * draw for the program: what comes in the ring meanwhile is the program's to decode. */
    volatile u32 ours_count, ours_now;
} Meeting;
static Meeting *meeting;
static HANDLE meeting_memory;

static int meeting_open(void)
{
    if (meeting) return 1;
    if (!os.CreateFileMappingW || !os.MapViewOfFile) return 0;
    meeting_memory = os.CreateFileMappingW(BAD_HANDLE, NULL, PAGE_READWRITE, 0, (u32)sizeof(Meeting), MEETING_NAME);
    if (meeting_memory) meeting = (Meeting *)os.MapViewOfFile(meeting_memory, SHARED_TO_WRITE, 0, 0, 0);
    if (!meeting) {
        if (meeting_memory && os.CloseHandle) os.CloseHandle(meeting_memory);
        meeting_memory = NULL;
        return 0;
    }
    meeting->mark = MEETING_MARK;
    return 1;
}

void phone_face_says(int large, u32 decoded, u32 drawn)
{
    if (!meeting_open()) return;
    meeting->face_large = large ? 1u : 0u;
    meeting->face_decoded = decoded;
    meeting->face_drawn = drawn;
    meeting->face_count++;
}

void phone_face_pressed(void)
{
    if (meeting_open()) meeting->face_presses++;
}

/* The face asks: is there a press of which the notice has not been given yet? 1 with its finger and time. The newest only: a
 * press the face did not come to in time is past. */
int phone_face_notice(u32 *finger, u32 *time)
{
    static u32 seen;
    static int begun;
    u32 count;
    if (!meeting_open()) return 0;
    __sync_synchronize();
    count = meeting->notice_count;
    if (!begun) { /* what was found before this face began is past: a face that gave its notice would send the phone an old touch */
        begun = 1;
        seen = count;
        return 0;
    }
    if (count == seen) return 0;
    __sync_synchronize();
    *finger = meeting->notice_finger;
    *time = meeting->notice_time;
    __sync_synchronize();
    if (meeting->notice_count != count) return 0; /* the keeper wrote meanwhile: asked again in a moment, and read whole then */
    seen = count;
    return 1;
}

/* For the face: how often the keeper has asked the phone to draw for the program. A picture decoded before the newest of
 * those askings is an old one (decode.c forgets it). */
u32 phone_face_ours_count(void)
{
    return meeting ? meeting->ours_count : 0;
}

/* For the ring's reader in the face, on its own thread and no other: does the phone draw for the program at this moment, by
 * the keeper's own word as it stands in the meeting place now? A keeper whose count has stood still for ten seconds is gone.
 * (Ten and not two: inside a call and its waits the keeper's count stands still for several seconds.) */
int phone_face_draws_for_us(void)
{
    static u32 count, moved_at;
    u32 now = os_ticks(), stands;
    if (!meeting) return 0; /* opened by the face's own look */
    stands = meeting->keeper_count;
    if (stands != count || !moved_at) {
        count = stands;
        moved_at = now ? now : 1;
    }
    if (now - moved_at >= 10000) return 0;
    return meeting->ours_now == 1 && meeting->status.stage >= 4;
}

/* The face asks for the stream begun anew. */
void phone_face_wants_anew(void)
{
    if (meeting_open()) meeting->face_anew++;
}

/* The face says that it lives, between its words: while it draws without pause its other words may come late, and a face whose
 * count stands still for two seconds is taken to be gone. */
void phone_face_alive(void)
{
    if (meeting) meeting->face_count++;
}

/* The face says: the notice was given, and this is what the car's library answered. */
void phone_face_noticed(u32 answer)
{
    if (!meeting_open()) return;
    meeting->noticed_answer = answer;
    meeting->noticed_count = meeting->notice_count;
}

int phone_face_hears(PhoneStatus *out)
{
    static u32 seen, seen_at;
    u32 now = os_ticks();
    memset(out, 0, sizeof *out);
    if (!meeting_open()) return 0;
    if (meeting->keeper_count != seen || !seen_at) {
        seen = meeting->keeper_count;
        seen_at = now ? now : 1;
    }
    *out = meeting->status;
    return seen != 0 && now - seen_at < FACE_GONE_MS;
}

static struct {
    u32 stage;
    volatile int stop, running, large;
    int ending; /* the end has come: what gives back and puts back is carried through, though `stop` is set */
    int stood_down; /* a place held something this file does not know, or writes were refused: nothing more is written by this start of the
                     * program but the way back */
    int back;       /* the way back is being made: the one writing that goes on after standing down */
    int withdrawn;  /* stood down, and the way back for it has been made */
    uptr refused_at; /* where the write stood that made the part stand down for refusals, and the system's error for it */
    u32 refused_error;
    int refused_said;
    u32 areas_put; /* how many times this life of the keeper has made the areas for touches its own */
    u32 lent_said; /* how many times the line of a borrowing's beginning has been written (stage 7): forty and no more */
    u32 not_the_page_said; /* the same for the line of a "the phone" that was not the car's own page (stage 7) */
    volatile int began; /* the keeper's thread has the lock of rule 8 and is at work */
    u32 started_at;     /* when it began: for the first seconds it cannot know whether a face is alive */
    PhoneStatus status;
} keeper;

static int get(uptr at, void *out, u32 n)
{
    uptr done = 0;
    return hand.handle && os.ReadProcessMemory && os.ReadProcessMemory(hand.handle, (const void *)at, out, n, &done) && done == n;
}

static int get_word(uptr at, u32 *out)
{
    return get(at, out, 4);
}

static int get_byte(uptr at, u8 *out)
{
    return get(at, out, 1);
}

static const wch *last_part(const wch *path)
{
    const wch *part = path;
    for (; *path; path++)
        if (*path == '\\' || *path == '/') part = path + 1;
    return part;
}

static void hand_close(const char *why)
{
    if (hand.handle && os.CloseHandle) os.CloseHandle(hand.handle);
    if (hand.handle) log_line("phone: the phone program is let go: %s", why);
    memset(&hand, 0, sizeof hand);
}

/* The phone program as it runs now: found by its name in the list of programs, and opened. A
 * program with another number than the one held is another program: everything known of the
 * old one is dropped. Three answers: it is open; the list of programs was read and holds no phone
 * program; or it could not be told (the list could not be read, or the program not opened). The
 * last is no ground for taking anything to be gone. */
enum { HAND_UNKNOWN = -1, HAND_NONE, HAND_OPEN };

static int hand_open(void)
{
    static ProcessInfo list[160];
    i32 count = process_list(list, countof(list)), i;
    u32 id = 0;
    if (count <= 0) return hand.handle ? HAND_OPEN : HAND_UNKNOWN; /* the list could not be read: what is held is kept */
    for (i = 0; i < count; i++)
        if (wstr_eq_nocase(last_part(list[i].exe), L"DiPO.exe")) id = list[i].process_id;
    if (hand.handle && hand.id == id) return HAND_OPEN;
    if (hand.handle) hand_close("it is not in the list of programs with its number any more");
    if (!id) return HAND_NONE;
    if (!os.OpenProcess) return HAND_UNKNOWN;
    hand.handle = os.OpenProcess(ACCESS_TO_KEEP, 0, id);
    if (!hand.handle) hand.handle = os.OpenProcess(0, 0, id); /* as the unit's documentation asks for */
    if (!hand.handle) {
        log_line("phone: the phone program (%08x) could not be opened: error %u", id, os.GetLastError ? os.GetLastError() : 0);
        return HAND_UNKNOWN;
    }
    hand.id = id;
    log_line("phone: the phone program is %08x", id);
    return HAND_OPEN;
}

/* Rule 2: the code as it runs. Read once for each phone program met. */
static void hand_prove(void)
{
    u32 bytes = PHONE_CODE_TO - PHONE_CODE_FROM, at, lacks = 0;
    u8 *code = mem_get(bytes);
    if (!code) return;
    for (at = 0; at < bytes; at += PAGE)
        if (!get(PHONE_CODE_FROM + at, code + at, PAGE)) break;
    if (at < bytes) {
        log_line("phone: its code could not be read at %x: nothing is known of it, and nothing is written", PHONE_CODE_FROM + at);
    } else if (phone_code_is_the_build(code, bytes, &hand.sum, &lacks)) {
        hand.proven = 1;
        log_line("phone: its code has the checksum %08x and uses every place this program knows: the build the places are known for", hand.sum);
    } else {
        hand.proven = -1;
        if (lacks)
            log_line("phone: its code has the checksum %08x and does not use the address %x: NOTHING IS WRITTEN to this program", hand.sum, lacks);
        else
            log_line("phone: its code has the checksum %08x: ANOTHER BUILD than the one the places are known for (%08x): NOTHING IS WRITTEN to this program",
                     hand.sum, PHONE_BUILD);
    }
    mem_drop(code);
}

/* Rule 3, the pointer: the phone program's own working memory, in use, and writable by it. */
static int own_memory(uptr at, u32 bytes)
{
    MEMORY_INFO info;
    uptr page, end = at + bytes;
    u32 kind;
    if (!bytes || (at & 3) || at < FOLLOWED_FROM || end > FOLLOWED_TO || end < at || !os.VirtualQueryEx) return 0;
    for (page = at & ~(uptr)(PAGE - 1); page < end; page += PAGE) {
        memset(&info, 0, sizeof info);
        if (os.VirtualQueryEx(hand.handle, (const void *)page, &info, sizeof info) < sizeof info) return 0;
        kind = info.protection & 0xFFu;
        if (info.state != 0x1000u || (info.protection & ~0xFFu) || (kind != 0x04 && kind != 0x08 && kind != 0x40 && kind != 0x80)) return 0;
    }
    return 1;
}

typedef struct {
    uptr base;
    u32 size;
} Library;

static int library_each(const MODULE_ENTRY *m, void *argument)
{
    Library *found = (Library *)argument;
    if (!wstr_eq_nocase(last_part(m->name), L"DipoClient.dll")) return 1;
    found->base = (uptr)m->base;
    found->size = m->base_size;
    return 0;
}

/* The phone link's library in the phone program: where the list of its own names puts it, of the
 * size it has, with the phone program's own word leading to the one function in it, and with the
 * instructions at the start of two of its functions as they are in our copies. */
static int library_found(void)
{
    static u8 words[LIBRARY_MARK_WORDS * 4];
    Library found;
    u32 slot = 0, a = 0, b = 0;
    if (hand.library) return 1;
    memset(&found, 0, sizeof found);
    module_list(hand.id, library_each, &found);
    if (!get_word(PHONE_LIBRARY_SLOT, &slot)) return 0;
    if (found.base && found.size == LIBRARY_SIZE && slot == (u32)found.base + LIBRARY_SLOT_LEADS) {
        if (get(found.base + LIBRARY_SLOT_LEADS, words, sizeof words)) a = phone_code_sum(words, sizeof words);
        if (get(found.base + LIBRARY_TELLS, words, sizeof words)) b = phone_code_sum(words, sizeof words);
    }
    if (a == LIBRARY_MARK_SLOT && b == LIBRARY_MARK_TELLS) {
        hand.library = found.base;
        log_line("phone: the phone link's library lies at %P and is the one this program knows", found.base);
        return 1;
    }
    if (!hand.library_said) {
        hand.library_said = 1;
        log_line("phone: the phone link's library is NOT the one this program knows (at %P, %x bytes, the phone program's word leads to %x, marks "
                 "%08x %08x): the size a phone is told is left alone", found.base, found.size, slot, a, b);
    }
    return 0;
}

/* ---- one look at everything ---- */

typedef struct {
    u32 word, session, open;   /* the home screen's last word; the session; what the phone is to open */
    u32 client, screen, input; /* the three objects, or nought */
    u32 owner;
    u32 six_at, six[6];
    u32 told;                      /* the record the client holds for the connected phone, or nought */
    int library;                   /* the phone link's library is the one this program knows, and its word for the list was read */
    u32 count, first, first_is[4]; /* the library's list: how many records; the first, and the size it holds */
    u32 area[4], thread, thread_area[4], wanted, spoke;
    u8 ask, do_not, loaded;
} Seen;

/* 1 when everything that is there was read; a thing that is not there yet is nought. */
static int look(Seen *s)
{
    u32 settings = 0, list = 0, records = 0, mark = 0;
    memset(s, 0, sizeof *s);
    if (!get_word(PHONE_WORD_OF_THE_HOME_SCREEN, &s->word) || !get_word(PHONE_SESSION, &s->session) || !get_word(PHONE_WHAT_TO_OPEN, &s->open) ||
        !get_word(PHONE_CLIENT, &s->client) || !get_word(PHONE_SCREEN, &s->screen) || !get_word(PHONE_INPUT, &s->input) ||
        !get_byte(PHONE_ASK_THE_PHONE, &s->ask) || !get_byte(PHONE_BUT_DO_NOT, &s->do_not) || !get_byte(PHONE_PLAYER_HAS_LOADED, &s->loaded))
        return 0;
    if (s->client) {
        if (!own_memory(s->client, CLIENT_SETTINGS + 4) || !get_word(s->client + CLIENT_TOLD, &s->told) ||
            !get_word(s->client + CLIENT_SETTINGS, &settings))
            return 0;
        if (settings) {
            if (!own_memory(settings + SETTINGS_SIX, sizeof s->six) || !get(settings + SETTINGS_SIX, s->six, sizeof s->six)) return 0;
            s->six_at = settings + SETTINGS_SIX;
        }
    }
    if (s->screen && (!own_memory(s->screen, PHONE_SCREEN_OWNER + 4) || !get_word(s->screen + PHONE_SCREEN_OWNER, &s->owner))) return 0;
    if (s->input) {
        if (!own_memory(s->input, INPUT_SPOKE + 4) || !get_word(s->input + INPUT_THREAD, &s->thread) ||
            !get(s->input + INPUT_AREA, s->area, sizeof s->area) || !get_word(s->input + INPUT_WANTED, &s->wanted) ||
            !get_word(s->input + INPUT_SPOKE, &s->spoke))
            return 0;
        if (s->thread && (!own_memory(s->thread + THREAD_AREA, sizeof s->thread_area) ||
                          !get(s->thread + THREAD_AREA, s->thread_area, sizeof s->thread_area)))
            return 0;
    }
    if (library_found()) {
        if (!get_word(hand.library + LIBRARY_LIST, &list)) return 0;
        s->library = 1;
        if (list) {
            if (!own_memory(list, LIST_RECORDS + 4) || !get_word(list, &mark) || mark != LIST_MARK || !get_word(list + LIST_COUNT, &s->count) ||
                !get_word(list + LIST_RECORDS, &records))
                return 0;
            if (s->count && records) {
                if (!own_memory(records, 4) || !get_word(records, &s->first) || !s->first || !own_memory(s->first, RECORD_SIZE + 16) ||
                    !get_word(s->first, &mark) || mark != RECORD_MARK || !get(s->first + RECORD_SIZE, s->first_is, sizeof s->first_is))
                    return 0;
            }
        }
    }
    return 1;
}

/* ---- rule 3: writing ---- */

enum { PUT_FAILED = -1, PUT_UNKNOWN, PUT_HELD, PUT_WRITTEN };

#define REFUSALS_MOST 3u /* so many writes refused in a row, and the part stands down */

/* Every write into the phone program goes through here: one byte, or one whole word at a multiple of four. After standing down
 * only the way back writes. A write the system refuses is counted: the same refusal is not asked for many times a second. */
static int write(uptr at, const void *values, u32 n)
{
    static u32 refused;
    uptr done = 0;
    if (hand.proven != 1 || (keeper.stood_down && !keeper.back) || !os.WriteProcessMemory) return 0;
    if (n != 1 && (n != 4 || (at & 3))) return 0;
    if (os.WriteProcessMemory(hand.handle, (void *)at, values, n, &done) && done == n) {
        refused = 0;
        return 1;
    }
    if (++refused >= REFUSALS_MOST && !keeper.stood_down) {
        /* Said by the keeper's loop (refusals_said): this may be under a lock of the car's, where nothing is logged. */
        keeper.stood_down = 1;
        keeper.refused_at = at;
        keeper.refused_error = os.GetLastError ? os.GetLastError() : 0;
    }
    return 0;
}

static void refusals_said(void)
{
    if (!keeper.refused_at || keeper.refused_said) return;
    keeper.refused_said = 1;
    log_line("phone: a write at %P was refused, the last of %u in a row (error %u): NOTHING MORE IS WRITTEN by this start but the way back",
             keeper.refused_at, REFUSALS_MOST, keeper.refused_error);
}

/* One word, which may hold anything from `low` to `high` before. */
static int put_word(uptr at, u32 value, u32 low, u32 high)
{
    u32 now = 0;
    if (!get_word(at, &now)) return PUT_FAILED;
    if (now == value) return PUT_HELD;
    if (now < low || now > high) return PUT_UNKNOWN;
    if (!write(at, &value, 4)) return PUT_FAILED;
    return get_word(at, &now) && now == value ? PUT_WRITTEN : PUT_FAILED;
}

/* One word, written only where it holds exactly `held` now: for a word of the phone program's own that this program wrote over
 * and puts back, and that the phone program may have written anew meanwhile. */
static int put_word_over(uptr at, u32 value, u32 held)
{
    u32 now = 0;
    if (!get_word(at, &now)) return PUT_FAILED;
    if (now == value) return PUT_HELD;
    if (now != held) return PUT_UNKNOWN;
    if (!write(at, &value, 4)) return PUT_FAILED;
    return get_word(at, &now) && now == value ? PUT_WRITTEN : PUT_FAILED;
}

/* One byte that is nought or one. */
static int put_byte(uptr at, u8 value)
{
    u8 now = 0;
    if (!get_byte(at, &now)) return PUT_FAILED;
    if (now == value) return PUT_HELD;
    if (now > 1) return PUT_UNKNOWN;
    if (!write(at, &value, 1)) return PUT_FAILED;
    return get_byte(at, &now) && now == value ? PUT_WRITTEN : PUT_FAILED;
}

/* A run of words, each of which holds before what `values` or what `other` has at its place: all of the one, all of the other,
 * or the mix that a write of this function leaves when it was broken off half way. Written word by word, each a whole word at a
 * multiple of four, and only the words that differ. */
static int put_run(uptr at, const u32 *values, u32 count, const u32 *other)
{
    u32 now[6], i;
    int wrote = 0;
    if (count > 6 || (at & 3) || !get(at, now, count * 4)) return PUT_FAILED;
    for (i = 0; i < count; i++)
        if (now[i] != values[i] && now[i] != other[i]) return PUT_UNKNOWN;
    for (i = 0; i < count; i++) {
        if (now[i] == values[i]) continue;
        if (!write(at + 4 * i, &values[i], 4)) return PUT_FAILED;
        wrote = 1;
    }
    if (!wrote) return PUT_HELD;
    return get(at, now, count * 4) && memcmp(now, values, count * 4) == 0 ? PUT_WRITTEN : PUT_FAILED;
}

/* What a run of words holds: at every place what `a` has there, at every place what `b` has, at each place one of the two (what
 * a write of put_run leaves when it was broken off half way), or something else. */
enum { RUN_UNREAD = -1, RUN_UNKNOWN, RUN_A, RUN_B, RUN_BETWEEN };

static int run_holds(uptr at, const u32 *a, const u32 *b, u32 count)
{
    u32 now[6], i;
    int all_a = 1, all_b = 1;
    if (count > 6 || (at & 3) || !get(at, now, count * 4)) return RUN_UNREAD;
    for (i = 0; i < count; i++) {
        if (now[i] != a[i] && now[i] != b[i]) return RUN_UNKNOWN;
        if (now[i] != a[i]) all_a = 0;
        if (now[i] != b[i]) all_b = 0;
    }
    return all_a ? RUN_A : all_b ? RUN_B : RUN_BETWEEN;
}

/* A place held something this file does not know (rule 3): the part stands down. */
static void stand_down(const char *what, uptr at)
{
    if (keeper.stood_down) return;
    keeper.stood_down = 1;
    log_line("phone: %s (at %P) holds something this program does not know: it is left alone, and NOTHING MORE IS WRITTEN by this start but the "
             "way back", what, at);
}

/* On the way back: a place that holds neither what the car has there nor what this program writes there holds nothing of this
 * program's. There is nothing to put back at it. */
static void not_ours(const char *what, uptr at)
{
    log_line("phone: %s (at %P) holds something this program did not write: it is left as it is", what, at);
}

/* ---- rule 6: the record of what does not heal by itself ---- */

static struct {
    u32 program;           /* the phone program it is about: another one has none of it */
    int size, areas, call; /* the next phone is told our size; the areas for touches are ours; a call is open */
    int screen;            /* the phone was asked for its screen for this program, and has not been seen without it since */
    u32 told;              /* the phone of this session was told the large size: the session is named by the record the client holds
                            * for it, which the phone link's library makes anew for every phone and never gives back; nought: not */
    u32 area_then[4];      /* with `areas`: the area for touches as the car had it when this program wrote its own over it, and */
    u32 thread_then[4];    /* the touch thread's own copy of it; all nought: not noted (then the other's, or what the phone program begins with) */
    u32 lent;              /* "the phone" stands noted for a borrowing (stage 7): the home screen's own word that stood there, and one; nought: not */
} record, record_saved;
static int record_known;
static u32 record_turn; /* how many times the record was written: the newest of its two files has the higher number */
static int nothing_on_record(void);

static int record_field(const char *text, const char *name, u32 *out)
{
    i32 length = str_len(name), i;
    u32 value = 0;
    for (; *text; text++) {
        if (memcmp(text, name, (uptr)length) != 0 || text[length] != ' ') {
            while (*text && *text != '\n') text++;
            if (!*text) break;
            continue;
        }
        for (i = length + 1; text[i] && text[i] != '\n'; i++) {
            char c = text[i];
            if (c >= '0' && c <= '9') value = value * 16 + (u32)(c - '0');
            else if (c >= 'a' && c <= 'f') value = value * 16 + (u32)(c - 'a' + 10);
            else return 0;
        }
        *out = value;
        return 1;
    }
    return 0;
}

static i32 record_text(char *text, i32 cap, u32 turn)
{
    i32 n = fmt(text, cap, "ridge phone 4\nturn %x\nprogram %x\nsize %x\nareas %x\ncall %x\nscreen %x\ntold %x\nlent %x\n", turn, record.program,
                (u32)record.size, (u32)record.areas, (u32)record.call, (u32)record.screen, (u32)record.told, record.lent);
    n += fmt(text + n, cap - n, "a0 %x\na1 %x\na2 %x\na3 %x\nt0 %x\nt1 %x\nt2 %x\nt3 %x\n", record.area_then[0], record.area_then[1],
             record.area_then[2], record.area_then[3], record.thread_then[0], record.thread_then[1], record.thread_then[2], record.thread_then[3]);
    return n + fmt(text + n, cap - n, "sum %x\n", crc32_update(0, text, (uptr)n));
}

/* The record is kept in two files written in turn (phone.txt and phone.2.txt), as the record of changed words is: a write that
 * fails or is cut short spoils one file and leaves the other, with the record as it was. Each write is read back.
 *
 * 1 when the newest file says what `record` says. Nothing that the record is to hold may be written to the phone program before
 * this has answered 1. */
static int record_save(void)
{
    static char text[400], back[400];
    HANDLE file;
    i32 n, m;
    int ok, which;
    record.program = hand.id;
    if (record_known && memcmp(&record, &record_saved, sizeof record) == 0) return 1;
    if (!record_known && nothing_on_record() && !record.told) return 1; /* no file yet, and nothing to say: none is made */
    n = record_text(text, (i32)sizeof text, record_turn + 1);
    which = (record_turn + 1) & 1 ? 3 : 4;
    file = changes_create(which);
    if (file == BAD_HANDLE) {
        log_line("phone: the record of what is changed cannot be written: nothing that it would hold is changed");
        return 0;
    }
    ok = file_write(file, text, (u32)n);
    if (os.FlushFileBuffers) os.FlushFileBuffers(file);
    file_close(file);
    if (ok) {
        m = changes_load(which, back, (i32)sizeof back);
        ok = m == n && memcmp(text, back, (uptr)n) == 0;
    }
    if (!ok) {
        log_line("phone: the record of what is changed was not written whole: nothing that it would hold is changed (the record before it stands)");
        return 0;
    }
    record_turn++;
    record_saved = record;
    record_known = 1;
    return 1;
}

/* One of the record's two files: 1 when it is whole, with its turn. */
static int record_read(int which, u32 *turn)
{
    static char text[420], again[400];
    static const char *const then_names[8] = {"a0", "a1", "a2", "a3", "t0", "t1", "t2", "t3"};
    u32 program = 0, size = 0, areas = 0, call = 0, screen = 0, told = 0, lent = 0, sum = 0, then[8], i;
    i32 n = changes_load(which, text, (i32)sizeof text), m;
    if (n <= 0) return 0;
    if (!record_field(text, "turn", turn) || !record_field(text, "program", &program) || !record_field(text, "size", &size) ||
        !record_field(text, "areas", &areas) || !record_field(text, "call", &call) || !record_field(text, "screen", &screen) ||
        !record_field(text, "told", &told) || !record_field(text, "lent", &lent) || !record_field(text, "sum", &sum))
        return 0;
    for (i = 0; i < 8; i++)
        if (!record_field(text, then_names[i], &then[i])) return 0;
    record.program = program;
    record.size = (int)size;
    record.areas = (int)areas;
    record.call = (int)call;
    record.screen = (int)screen;
    record.told = told;
    record.lent = lent;
    memcpy(record.area_then, then, sizeof record.area_then);
    memcpy(record.thread_then, then + 4, sizeof record.thread_then);
    m = record_text(again, (i32)sizeof again, *turn);
    return m == n && memcmp(text, again, (uptr)n) == 0;
}

/* What an earlier life of this program left on record: 1 when a whole record was read. The newest whole file of the two counts. */
static int record_load(void)
{
    u32 first = 0, second = 0;
    int has_first = record_read(3, &first), has_second = record_read(4, &second);
    memset(&record, 0, sizeof record);
    if (!has_first && !has_second) return 0;
    if (has_first && (!has_second || first > second)) record_read(3, &first); /* read again: the last reading left the other in `record` */
    else record_read(4, &second);
    record_turn = has_first && (!has_second || first > second) ? first : second;
    record_saved = record;
    record_known = 1;
    return 1;
}

static int nothing_on_record(void)
{
    return !record.size && !record.areas && !record.call && !record.screen && !record.lent;
}

/* ---- the size the next phone is told ---- */

/* Two places decide it: the six numbers, from which each phone's own record is made when it comes, and the first record of the
 * library's list, from which every phone is told (the design, section 13).
 *
 * OURS is written only between phones. A phone that is connected was told from these places, and its session may read them
 * again: nothing is changed under it. It keeps the car's own size until it is plugged in anew.
 * THE CAR'S OWN, the way back, is written at once, whatever the session: a phone that was told the large size keeps it until it
 * is plugged in anew whatever is written now, and the next phone is to be told the car's own size, with nobody left to wait for
 * the cable.
 *
 * 1: both places hold the size wanted. 0: not now (a phone is there). -1: stood down, a place holds something unknown, or a
 * write failed. */
static int size_set(const Seen *s, int ours)
{
    const u32 *want = ours ? six_ours : six_car, *other = ours ? six_car : six_ours;
    int six = PUT_HELD, first = PUT_HELD, six_holds, first_holds = RUN_A;
    u32 session = 0;
    if ((keeper.stood_down && ours) || hand.proven != 1) return -1;
    if (!s->six_at) return 0;
    if (ours && s->session > 1) return 0;
    /* Without the phone link's library known, the list's first record cannot be reached: the large size is then not told at all,
     * because what a phone that comes makes of the six numbers could not be put back. (library_found says so once.) */
    if (ours && !s->library) return -1;
    /* Both places are looked at before either is written. */
    six_holds = run_holds(s->six_at, want, other, 6);
    if (s->first) first_holds = run_holds(s->first + RECORD_SIZE, want, other, 4);
    if (six_holds == RUN_UNREAD || first_holds == RUN_UNREAD) return -1;
    if (ours) {
        if (six_holds == RUN_UNKNOWN || first_holds == RUN_UNKNOWN) {
            if (six_holds == RUN_UNKNOWN) stand_down("the six numbers a phone is told", s->six_at);
            else stand_down("the first record of what a phone is told", s->first + RECORD_SIZE);
            return -1;
        }
        if (!record.size) {
            record.size = 1;
            if (!record_save()) {
                record.size = 0;
                return -1;
            }
        }
        /* Looked at once more, right before the write: a phone that began to come in this moment is left to the car's size. */
        if (!get_word(PHONE_SESSION, &session) || session > 1) return 0;
    }
    if (six_holds == RUN_UNKNOWN) not_ours("the six numbers a phone is told", s->six_at);
    else six = put_run(s->six_at, want, 6, other);
    if (first_holds == RUN_UNKNOWN) not_ours("the first record of what a phone is told", s->first + RECORD_SIZE);
    else if (s->first) first = put_run(s->first + RECORD_SIZE, want, 4, other);
    if (six == PUT_WRITTEN || first == PUT_WRITTEN)
        log_line("phone: the next phone is told %u by %u (%u by %u mm)%s%s", want[0], want[1], want[2], want[3],
                 six == PUT_WRITTEN ? "; the six numbers written" : "", first == PUT_WRITTEN ? "; the first record of the list written" : "");
    if (six < PUT_HELD || first < PUT_HELD) return -1; /* a write failed, or a place changed between the look and the write */
    if (!ours && !s->library) {
        /* The six numbers are back; whether the list's first record holds ours could not be looked at. It stays on record. */
        static u32 said_for;
        if (said_for != hand.id) {
            said_for = hand.id;
            log_line("phone: the phone link's library could not be looked into: whether the first record of the list holds the large size is not "
                     "known, and the size stays on record");
        }
        return -1;
    }
    if (!ours && record.size) {
        record.size = 0;
        record_save();
    }
    return 1;
}

/* ---- rule 5: a call into the car's call system ----
 *
 * How the car's programs call each other (read in the car's own shared library, the design's
 * section 13): each program that can be called has a queue in shared memory, a lock for it, an
 * event of its own and the event that wakes its one event thread; a table says which row is whose.
 * The caller writes, under the lock, the number of the function and its arguments, and makes the
 * state 1. The called program's event thread runs the function, makes the state 4 and then WAITS,
 * with no time limit, on its own event: it goes on only when the caller has made the state nought
 * and set that event. So a caller that stops half way leaves the called program standing.
 *
 * The function this program calls is number nought of the phone program, with one argument: what
 * the home screen would say is in front. It only puts the word in line; the phone program acts on
 * it after it has been let go, and what it did shows in its own places, not in the queue. */

#define TABLE_BYTES 0x5000u /* the table of servers, as a program has it mapped */
#define TABLE_COUNT 0x84u   /* how many rows it has */
#define TABLE_WAKE 0x148Cu  /* the names of the events that wake each row's event thread: 128 bytes a row, wide text */
#define TABLE_IDS 0x288Cu   /* the process number of each row */
#define TABLE_ROWS 40u
#define QUEUE_BYTES 0x11000u
#define QUEUE_ROOM 0x10400u
enum { Q_OWN, Q_ROOM, Q_PUT, Q_GOT, Q_STATE, Q_DATA }; /* the words of a queue as it lies in memory */
enum { STATE_FREE, STATE_CALLED, STATE_RUNNING, STATE_DID_NOT_FIT, STATE_DONE };
/* SAY_AGAIN and SAY_BUSY: nothing was written into the queue. SAY_CROSSED: the home screen wrote an entry of its own over this
 * program's before or after the phone program took it in: which of the two words it acted on is not known from the queue. */
enum { SAY_FAILED, SAY_DONE, SAY_AGAIN, SAY_BUSY, SAY_CROSSED };

static struct {
    int open;       /* 1: usable. -1: could not be opened for this phone program (said once) */
    u32 program;    /* the phone program it was opened for */
    HANDLE memory, lock, serving, wake;
    volatile u32 *queue;
    u32 row;
    u32 said;       /* the last word this program said itself */
    u32 passed;     /* a word found in the queue that the phone program never took in: not waited for again */
    u32 unheard, unheard_since, unheard_word;
    int owed;       /* a call of ours has been written and the phone program has not been let go yet */
    u32 tried_at;   /* when the opening was last tried and did not come off: tried again ten seconds later */
    int found_standing; /* at this opening a call of an earlier life's stood in the queue (the way back wants to know: phone_way_back) */
} calls;

/* A piece of the memory programs share, as the phone program has it mapped: of that size from its
 * first page to its last, and one that `is` says yes to. Nought when there is none. Rule 4: this
 * is how a thing is found before it is opened by its name. */
static uptr shared_piece(u32 bytes, int (*is)(uptr at))
{
    MEMORY_INFO info;
    uptr at = SHARED_FROM, piece = 0;
    u32 size = 0, rounds;
    for (rounds = 0; at < SHARED_TO && rounds < 40000; rounds++) {
        memset(&info, 0, sizeof info);
        if (!os.VirtualQueryEx || os.VirtualQueryEx(hand.handle, (const void *)at, &info, sizeof info) < sizeof info || !info.size ||
            (uptr)info.base != at) {
            if (piece && size == bytes && is(piece)) return piece;
            piece = 0;
            at = (at + 0x10000u) & ~(uptr)0xFFFFu;
            continue;
        }
        if (info.state == 0x10000u || (uptr)info.allocation_base != piece) { /* free, or another piece begins */
            if (piece && size == bytes && is(piece)) return piece;
            piece = info.state == 0x10000u ? 0 : (uptr)info.allocation_base;
            size = 0;
        }
        if (piece) size += (u32)info.size;
        at += info.size;
    }
    return piece && size == bytes && is(piece) ? piece : 0;
}

static int is_the_table(uptr at)
{
    u32 count = 0, id = 0, row;
    if (!get_word(at + TABLE_COUNT, &count) || !count || count > TABLE_ROWS) return 0;
    for (row = 0; row < count; row++)
        if (get_word(at + TABLE_IDS + 4 * row, &id) && id == hand.id) {
            calls.row = row;
            return 1;
        }
    return 0;
}

static int is_the_ring(uptr at)
{
    u32 mark = 0;
    return get_word(at, &mark) && mark == RING_MARK;
}

static int is_a_queue(uptr at)
{
    u32 room = 0;
    return get_word(at + 4 * Q_ROOM, &room) && room == QUEUE_ROOM;
}

static void calls_close(void)
{
    if (calls.queue && os.UnmapViewOfFile) os.UnmapViewOfFile((const void *)calls.queue);
    if (calls.memory && os.CloseHandle) os.CloseHandle(calls.memory);
    if (calls.lock && os.CloseHandle) os.CloseHandle(calls.lock);
    if (calls.serving && os.CloseHandle) os.CloseHandle(calls.serving);
    if (calls.wake && os.CloseHandle) os.CloseHandle(calls.wake);
    memset(&calls, 0, sizeof calls);
    /* No word said and none passed over yet: not nought, which is the home screen's word for the rear camera. (With nought here
     * a camera's word that stood in line at a keeper's first take was taken for one passed over, and not waited for.) */
    calls.said = calls.passed = 0xFFFFFFFFu;
}

/* A thing of the car's by its name: only when it was there already. One that this call turned out to have made is closed at once. */
static HANDLE was_there(HANDLE made, const char *what)
{
    u32 error = os.GetLastError ? os.GetLastError() : 0;
    if (made && error == ERROR_WAS_THERE) return made;
    if (made && os.CloseHandle) os.CloseHandle(made);
    log_line("phone: %s was not there (error %u): it is not used", what, error);
    return NULL;
}

static void close_what_an_earlier_life_left(void);

static int calls_open(void)
{
    static wch name[96], wake[64];
    uptr table, queue;
    u32 seen[Q_DATA];
    if (calls.open == 1 && calls.program == hand.id) return 1;
    if (calls.open == -1 && calls.program == hand.id && os_ticks() - calls.tried_at < 10000) return 0;
    calls_close();
    calls.tried_at = os_ticks();
    calls.program = hand.id;
    calls.open = -1;
    calls.found_standing = 0;
    if (!os.CreateFileMappingW || !os.MapViewOfFile || !os.CreateMutexW || !os.CreateEventW || !os.EventModify || !os.ReleaseMutex ||
        !os.WaitForSingleObject) {
        log_line("phone: the system lacks a function the call needs: no call is made");
        return 0;
    }
    table = shared_piece(TABLE_BYTES, is_the_table);
    queue = shared_piece(QUEUE_BYTES, is_a_queue);
    memset(wake, 0, sizeof wake);
    if (!table || !queue || !get(table + TABLE_WAKE + 128 * calls.row, wake, sizeof wake - sizeof wake[0]) || !wake[0]) {
        log_line("phone: the table of servers (%P) or the phone program's queue of calls (%P) was not found in its memory: no call is made", table, queue);
        return 0;
    }
    wfmt(name, countof(name), "UI_FUNCDB_QUEUE_FUNCTION_%02u", calls.row);
    calls.memory = was_there(os.CreateFileMappingW(BAD_HANDLE, NULL, PAGE_READWRITE, 0, 256, name), "the queue of calls");
    wfmt(name, countof(name), "UI_FUNCDB_QUEUE_SYNC_FUNCTION_%02u", calls.row);
    calls.lock = was_there(os.CreateMutexW(NULL, 0, name), "the lock of the queue of calls");
    wfmt(name, countof(name), "UI_FUNCDB_SERVER_FUNCWAIT_%02u", calls.row);
    calls.serving = was_there(os.CreateEventW(NULL, 0, 0, name), "the phone program's event for calls");
    calls.wake = was_there(os.CreateEventW(NULL, 0, 0, wake), "the event that wakes the phone program");
    if (calls.memory) calls.queue = (volatile u32 *)os.MapViewOfFile(calls.memory, SHARED_TO_WRITE, 0, 0, 0);
    /* What was opened by the name has to be the piece that was found in the phone program. */
    if (!calls.memory || !calls.lock || !calls.serving || !calls.wake || !calls.queue || calls.queue[Q_ROOM] != QUEUE_ROOM ||
        !get(queue, seen, sizeof seen) || seen[Q_ROOM] != QUEUE_ROOM || seen[Q_OWN] != calls.queue[Q_OWN]) {
        log_line("phone: the queue of calls could not be opened as it was found: no call is made");
        calls_close();
        calls.program = hand.id;
        calls.open = -1;
        return 0;
    }
    calls.open = 1;
    log_line("phone: the phone program is row %u of the table of servers; its queue of calls is open", calls.row);
    close_what_an_earlier_life_left(); /* at every opening, whoever asked for it: the phone program acts on nothing while it waits for it */
    return 1;
}

/* What the caller's last part found of this program's own call. */
enum { SETTLED_NOTHING, SETTLED_DONE, SETTLED_UNSERVED, SETTLED_REFUSED, SETTLED_CROSSED };

/* The caller's last part. Once the phone program has answered, its event thread stands and waits until the state is nought and
 * its event is set, in that order: so that is done, whatever became of the call. Only a state that is OURS is made nought: the
 * entry still holds the number as this program writes it, plain nought, where the home screen's carries its own mark in the upper
 * half.
 *
 * Everything is looked at and done under the queue's lock, in one holding of it: the home screen needs that lock for the first
 * and the last step of a call of its own, so between this look and the state made nought nothing of the home screen's can come.
 * `served` is asked in that holding when the call is found answered as done and the entry is still ours: the phone program then
 * stands in its wait, has the word in line and has acted on nothing yet. (It writes into the phone program; it logs nothing.)
 *
 * 1 when nothing is owed any more, with what was found in `was`; 0 when the phone program is still at the function, or the lock
 * could not be had, and this has to be asked again. */
static int settle(void (*served)(void), int *was)
{
    u32 state, got;
    int ours;
    if (was) *was = SETTLED_NOTHING;
    if (!calls.owed) return 1;
    if (calls.queue[Q_STATE] == STATE_RUNNING) return 0;
    got = os.WaitForSingleObject(calls.lock, 1000);
    if (got != WAIT_GOT && got != WAIT_GOT_FROM_THE_DEAD) return 0;
    state = calls.queue[Q_STATE];
    ours = calls.queue[Q_DATA] == 0;
    if (state == STATE_RUNNING) {
        os.ReleaseMutex(calls.lock);
        return 0;
    }
    if (!ours) {
        if (was) *was = SETTLED_CROSSED; /* the home screen has written an entry of its own since: the state is its own to make nought */
    } else if (state != STATE_FREE) {
        if (state == STATE_DONE) {
            if (served) served();
            if (was) *was = SETTLED_DONE;
        } else if (was) {
            *was = state == STATE_CALLED ? SETTLED_UNSERVED : SETTLED_REFUSED;
        }
        calls.queue[Q_STATE] = STATE_FREE;
    }
    os.ReleaseMutex(calls.lock);
    if (ours && state != STATE_FREE) os.EventModify(calls.serving, EVENT_SET);
    calls.owed = 0;
    return 1;
}

/* The queue at rest: free, and nothing pushed that has not been fetched. While the home screen builds an entry (its number under
 * the lock, its arguments without it, its call under the lock again) the place it writes at is ahead of the place read from. */
static int queue_at_rest(void)
{
    /* Or the entry that stands there is this program's own, taken back unserved (its number is plain nought, which no entry of
     * the home screen's has): that is no entry in the making, and this program may write over its own. */
    return calls.queue[Q_STATE] == STATE_FREE && (calls.queue[Q_PUT] == calls.queue[Q_GOT] || calls.queue[Q_DATA] == 0);
}

/* Say one word to the phone program, as the home screen would. `check` is asked under the queue's lock, right before the entry is
 * written, and may do what has to be done in that very moment; it answers SAY_DONE to go on, and with anything else nothing is
 * written. `served` is asked under the lock again when the phone program has taken this program's own entry in (settle).
 * Nothing is logged and no file is touched while the lock is held. */
static int say(u32 word, int (*check)(void), void (*served)(void))
{
    u32 began = os_ticks(), put, state = 0, waited, got;
    int verdict, was = SETTLED_NOTHING;
    if (calls.open != 1 || (calls.owed && !settle(NULL, NULL))) return SAY_BUSY;
    /* For half a second at most: a queue that is in use for longer, or whose lock is held for longer, is asked again at a later look. */
    while (os_ticks() - began < 500 && (!keeper.stop || keeper.ending)) {
        put = calls.queue[Q_PUT];
        os_sleep(5);
        if (!queue_at_rest() || calls.queue[Q_PUT] != put) continue; /* in use, or being filled */
        got = os.WaitForSingleObject(calls.lock, 50);
        if (got != WAIT_GOT && got != WAIT_GOT_FROM_THE_DEAD) continue;
        if (!queue_at_rest() || calls.queue[Q_PUT] != put) {
            os.ReleaseMutex(calls.lock);
            continue;
        }
        verdict = check ? check() : SAY_DONE;
        if (verdict == SAY_DONE) {
            calls.queue[Q_GOT] = 0;
            calls.queue[Q_DATA] = 0; /* the function's number: nought, and no other is ever sent */
            calls.queue[Q_DATA + 1] = word;
            calls.queue[Q_PUT] = 8;
            __sync_synchronize();
            calls.queue[Q_STATE] = STATE_CALLED;
            os.EventModify(calls.serving, EVENT_SET);
            os.EventModify(calls.wake, EVENT_SET);
        }
        os.ReleaseMutex(calls.lock);
        if (verdict != SAY_DONE) return verdict;
        calls.said = word;
        calls.passed = 0xFFFFFFFFu; /* this program's own entry stands in the queue now: a word passed over before is a new word from here */
        calls.owed = 1;
        /* The phone program's turn. Its answer is the state word, watched closely: while it stands at "done" a call of the home screen fails. */
        for (waited = 0; waited < 2000; waited++) {
            state = calls.queue[Q_STATE];
            if (state == STATE_FREE || state >= STATE_DID_NOT_FIT) break;
            os_sleep(1);
        }
        if (!settle(served, &was)) return SAY_FAILED; /* still at the function, or the lock not had: owed, and asked again at the next look */
        return was == SETTLED_DONE ? SAY_DONE : was == SETTLED_CROSSED ? SAY_CROSSED : SAY_FAILED;
    }
    return SAY_BUSY; /* the queue was in use, being filled, or its lock held, for the whole of half a second */
}

/* A call of this program's shape that stands answered though this life of the program has made none: an earlier life ended
 * between the answer and the caller's last part, and the phone program has stood in its wait since. The last part is done for it. */
static void close_what_an_earlier_life_left(void)
{
    int was = SETTLED_NOTHING;
    if (calls.open != 1 || calls.owed) return;
    if (calls.queue[Q_STATE] == STATE_FREE || calls.queue[Q_DATA] != 0) return;
    calls.found_standing = 1;
    calls.owed = 1; /* still being served: owed, and closed by the keeper's loop when it has been answered */
    if (settle(NULL, &was) && (was == SETTLED_DONE || was == SETTLED_REFUSED || was == SETTLED_UNSERVED))
        log_line("phone: a call of this program's from an earlier life stood in the queue: it is closed, and the phone program is let go");
}

/* ---- the course ---- */

#define NO_WORD 0xFFFFFFFFu

static struct {
    int phase;
    u32 session, word, word_since, owner;
    int seen_idle;      /* this life of the keeper has seen the phone program without a phone */
    u32 connected_at;   /* when the session became 4 */
    u32 large_since;    /* since when the face's large view is up; nought when it is not */
    u32 noted;          /* the home screen's own last word, as far as this program knows it: put back where a call of this program's left another */
    u32 screen, owner_then; /* what the check under the lock holds the phone program to */
    u32 open_then;      /* what the phone was to open, and whether it was not to be asked, as they stood before the take wrote over them */
    u8 do_not_then;
    u32 spoke_then;     /* what stood where the phone's first report is written, before this program's mark */
    u32 tries, tried_at;
    u32 pictures, pictures_at; /* the count of pictures at the last look that saw it grow, and when */
    u32 gave_at;        /* when "other" was last said for a giving back, or seen acted on: no take for a second and a half from then */
    u32 owner_since;    /* since when the owner word has stood as it stands */
    u32 pictures_then;  /* how many pictures had come when the phone began to draw for this program */
    u32 pre_noted;      /* "the phone" was noted for a giving back whose word has not been seen acted on: since when; nought when not */
    int marked;         /* our 3 stands where the phone's next report is written: it has not spoken since */
    int ask_is_ours;    /* this program has set the byte that has the phone asked */
    int size_said;
    int not_asked_said; /* why the screen is not asked for has been said for this phone */
    int fresh;          /* the first look since the phone began to draw for this program: what it has kept of touches is from before */
    u32 small_since;    /* since when the large view has not been up (nought while it is) */
    u32 took_at;        /* when the phone program was last seen to have acted on a take of this program's: no giving back for a second and a half from then */
    int own_word_said;  /* the line about this program's own noted word being taken off has been said for this giving back */
    int areas_said;     /* an area for touches that can be no area has been said, and has not been seen right since */
    u32 thread_said;    /* the touch thread the log last told of (nought: none) */
    int lent_ours;      /* stage 7: this program's "the phone" stands noted for a borrowing */
    u32 lent_word;      /* with it: the home screen's own word that stood there */
    u32 lent_marked;    /* with it: since when the mark "touches are wanted" has stood, which the home screen's "the phone" sets; nought: it does not */
    u32 lent_tried_at;  /* when a word was last tried for the end of a borrowing: not more often than four times a second */
    u32 phone_said;     /* stage 7: since when the home screen's "the phone" has stood noted while the phone draws for this program
                         * and its large view is up; nought: it does not */
} course;

/* The face's count of askings for the stream begun anew, as the keeper last saw it, and when an asking was last acted on. Kept
 * apart from the course, which is begun anew for every phone program: the count in the meeting place goes on through all of that,
 * and a count from before is no asking. */
static u32 anew_seen, anew_at;

/* (No text of this program may hold the name of a function that reaches a network, one of which is the word for what a phone
 * does when it is plugged in: a test looks through the whole program for those names.) */
static const char *const phase_name[] = {"idle", "a phone is coming", "waiting", "ours", "lent"};

static void phase_is(int phase, const char *why)
{
    if (course.phase == phase) return;
    log_line("phone: %s -> %s: %s", phase_name[course.phase], phase_name[phase], why);
    if (phase == PHONE_OURS) course.fresh = 1;
    /* What was noted of the home screen's "the phone" belongs to the stretch that ends here: left standing on a way out that
     * does not pass the look that clears it, it took the word off at once at the next coming back (the second reader of
     * 2026-12-31, finding D5). */
    course.phone_said = 0;
    course.phase = phase;
}

/* The screen object, asked about anew before it is written into after a wait: it was the phone program's own memory at the look. */
static int screen_there(void)
{
    return course.screen && own_memory(course.screen, PHONE_SCREEN_OWNER + 4);
}

/* Does the phone have the screen for this program? When the phone has it and the home screen's last word is not "the phone":
 * yes, that is how this program leaves it and never the car. With "the phone" noted, the car's own phone page is in front and
 * the screen is the car's to give; unless this program noted "the phone" itself, for a giving back that has not been acted on. */
static int held_for_us(const Seen *s)
{
    return s->session == 4 && s->owner == 3 && (s->word != PHONE_SAYS_THE_PHONE || course.pre_noted);
}

/* A word in the queue that the phone program does not act on within a second is an old one: passed over from then on. */
static void unheard_looked_after(u32 now)
{
    if (calls.unheard > PHONE_SAYS_OTHER) {
        calls.unheard_since = 0; /* this asking found no word in line: none is waited for */
        return;
    }
    if (!calls.unheard_since || calls.unheard_word != calls.unheard || now - calls.unheard_since > 8000) {
        /* Another word than the one asked about before, or an asking of long ago that was never repeated: counted from now.
         * (Eight seconds: the slowest of those who ask, the face's asking for a new stream, asks every five.) */
        calls.unheard_since = now ? now : 1;
        calls.unheard_word = calls.unheard;
    } else if (now - calls.unheard_since >= 1000) {
        log_line("phone: the queue holds the word %u, which the phone program has not acted on in a second: taken to be an old one", calls.unheard);
        calls.passed = calls.unheard;
        calls.unheard_since = 0;
    }
}

/* Under the queue's lock, right before the word is written. */
static int take_check(void)
{
    u32 word = 0, owner = 0, number = calls.queue[Q_DATA], last = calls.queue[Q_DATA + 1];
    if (!screen_there() || !get_word(PHONE_WORD_OF_THE_HOME_SCREEN, &word) || !get_word(course.screen + PHONE_SCREEN_OWNER, &owner) ||
        !get_word(PHONE_WHAT_TO_OPEN, &course.open_then) || !get_byte(PHONE_BUT_DO_NOT, &course.do_not_then))
        return SAY_FAILED;
    if (word != course.noted || owner != course.owner_then) return SAY_AGAIN;
    /* A word that was passed over is passed over only as the entry that stands there: after any other entry it is a new word. */
    if (number == 0 || (number & 0xFFFFu) || last != calls.passed) calls.passed = NO_WORD;
    /* The queue still holds the last entry made in it. Whose it is, its number says: plain nought is this program's own, of
     * this life or an earlier one (no entry of the home screen's has it); the home screen's word carries its mark above a
     * function number of nought; its round ends with another function. A word of the home screen's that is not what the phone
     * program has noted has not been acted on yet: it comes first. */
    if (number != 0 && !(number & 0xFFFFu) && last <= PHONE_SAYS_OTHER && last != course.noted && last != calls.passed) {
        calls.unheard = last;
        return SAY_AGAIN;
    }
    /* With the owner word at "the phone" the phone program, when it comes to the word, takes it for nothing new to its screen
     * object, and takes the phone's "I have the screen" for nothing new too: it does not ask the home screen for the car's own
     * phone page. The byte that has the phone asked is NOT written here (ask_now): it would have any word asked for, and until
     * this program's own entry has been taken in, the next word may be the home screen's. */
    if (put_word(course.screen + PHONE_SCREEN_OWNER, 3, 0, 4) < PUT_HELD || put_word(PHONE_WHAT_TO_OPEN, 0, 0, 2) < PUT_HELD ||
        put_byte(PHONE_BUT_DO_NOT, 0) < PUT_HELD)
        return SAY_FAILED;
    return SAY_DONE;
}

/* Under the queue's lock again, when the phone program has taken this program's own entry in and stands in its wait: the word is
 * in line and nothing has acted on it. Now the byte that has the phone asked: the word it is consumed by is this program's.
 * Ours only when this wrote it: a byte that stood already was set by the car's own code, and is the car's to clear. */
static void ask_now(void)
{
    if (put_byte(PHONE_ASK_THE_PHONE, 1) == PUT_WRITTEN) course.ask_is_ours = 1;
}

/* One call, with the record of rule 6 around it. */
static int call(u32 word, int (*check)(void), void (*served)(void))
{
    int answer;
    record.call = 1;
    if (!record_save() && check == take_check) {
        /* A take is not made without its record. A giving back is the way back, and is made all the same; so is the home
         * screen's "the phone" said again for it at a borrowing's end, which is the same word and no take (the tenth
         * reading, 10-U3). */
        record.call = 0;
        return SAY_BUSY; /* nothing was written anywhere */
    }
    answer = say(word, check, served);
    if (!calls.owed) {
        record.call = 0;
        record_save();
    }
    if (answer != SAY_AGAIN && answer != SAY_BUSY) {
        keeper.status.calls++;
        if (answer != SAY_DONE) keeper.status.calls_failed++;
    }
    return answer;
}

/* Wait until the phone program has noted `word` as the home screen's, or the car has borrowed the screen. 1 when noted. The wait
 * is not cut short by the keeper being told to end: what stands written for a word in line has to stand until the word has been
 * acted on, and the wait has its own limit. */
static int noted_within(u32 word, u32 ms, u32 *owner)
{
    u32 waited, step, now = 0;
    /* Every millisecond for the first tenth of a second, every ten after that: a word of this program's that is acted on and
     * followed at once by a word of the home screen's stands noted only for as long as the home screen's call takes. */
    for (waited = 0; waited < ms; waited += step) {
        if (get_word(PHONE_WORD_OF_THE_HOME_SCREEN, &now) && now == word) return 1;
        if (owner && screen_there() && get_word(course.screen + PHONE_SCREEN_OWNER, owner) && (*owner == 1 || *owner == 2)) return 0;
        step = waited < 100 ? 1 : 10;
        os_sleep(step);
    }
    return 0;
}

/* What the take wrote over beside the owner word: what the phone was to open, and the byte that says not to ask it. */
static void small_things_back(int *open, int *do_not)
{
    *open = course.open_then ? put_word_over(PHONE_WHAT_TO_OPEN, course.open_then, 0) : PUT_HELD;
    *do_not = course.do_not_then == 1 ? put_byte(PHONE_BUT_DO_NOT, 1) : PUT_HELD;
    course.open_then = 0;
    course.do_not_then = 0;
}

/* A take that did not come to its end: what was written for it is taken back, each thing only where it still holds what this
 * program wrote. `in_line`: this program's word may be in line with the phone program all the same (the entry was taken in and
 * the answer wiped, or the two callers' entries crossed). Then the owner word stays "the phone" for a while longer: with it back
 * at "the car", the word would make the phone program ask the phone itself and then ask the home screen for the car's own phone
 * page. With the owner at "the phone" and the byte cleared the word is acted on as nothing at all. */
static void take_back(int answer, int in_line)
{
    u32 waited, word = 0, owner = 0;
    int a = PUT_HELD, b = PUT_HELD, c, d = PUT_HELD, e;
    if (course.ask_is_ours) a = put_byte(PHONE_ASK_THE_PHONE, 0);
    course.ask_is_ours = 0;
    /* Until the phone program has noted a word since (this program's, or the home screen's that crossed it), a second at most. */
    for (waited = 0; in_line && waited < 1000; waited += 10) {
        if (get_word(PHONE_WORD_OF_THE_HOME_SCREEN, &word) && word != course.noted) break;
        os_sleep(10);
    }
    if (screen_there() && get_word(course.screen + PHONE_SCREEN_OWNER, &owner) && owner == 3 && course.owner_then != 3)
        b = put_word(course.screen + PHONE_SCREEN_OWNER, course.owner_then, 0, 4);
    small_things_back(&c, &e);
    /* "The phone", noted from this program's own word: the home screen's own word back. */
    if (in_line && course.noted != PHONE_SAYS_THE_PHONE) d = put_word_over(PHONE_WORD_OF_THE_HOME_SCREEN, course.noted, PHONE_SAYS_THE_PHONE);
    log_line("phone: the take did not come to its end (try %u, the call answered %d%s): what was written for it is taken back (%d, %d, %d, %d, %d)",
             course.tries, answer, in_line ? ", the word may have been in line" : "", a, b, c, e, d);
}

static void take(const Seen *s)
{
    u32 owner = 0, now;
    u8 ask = 0;
    int answer, was_on_record = record.screen;
    course.noted = s->word;
    course.screen = s->screen;
    course.owner_then = s->owner;
    course.open_then = 0;
    course.do_not_then = 0;
    course.ask_is_ours = 0;
    calls.unheard = PHONE_SAYS_OTHER + 1;
    /* On record before the call (it is saved with the call's own word): from the moment the entry is written the phone may come
     * to have the screen for this program. */
    record.screen = 1;
    if (meeting) { /* for the face's reader: from here what comes in the ring is the program's, and what it decoded before is old */
        meeting->ours_count++;
        meeting->ours_now = 1;
    }
    answer = call(PHONE_SAYS_THE_PHONE, take_check, ask_now);
    now = os_ticks();
    if (answer == SAY_AGAIN || answer == SAY_BUSY) {
        record.screen = was_on_record; /* nothing was written into the queue */
        record_save();
    }
    if (answer == SAY_AGAIN) {
        unheard_looked_after(now);
        return;
    }
    calls.unheard_since = 0;
    course.tries++;
    course.tried_at = now;
    if (answer == SAY_BUSY) {
        log_line("phone: the phone program's queue of calls was not free for half a second: no call was made (try %u)", course.tries);
        return;
    }
    if (answer != SAY_DONE) {
        /* Crossed by the home screen, or not settled yet: the word may be in line. Taken back unserved, or refused: it is not. */
        take_back(answer, answer == SAY_CROSSED || calls.owed);
        course.tried_at = os_ticks();
        return;
    }
    /* The phone program took this program's entry in, the byte that has the phone asked was set while it stood in its wait, and
     * it has been let go: it acts on the word next. */
    if (noted_within(PHONE_SAYS_THE_PHONE, 5000, &owner)) {
        /* Was the phone asked? The phone program clears the byte when it asks. A byte that still stands a moment after the word
         * was noted was set too late for it: it is cleared at once, before another word can have the phone asked. */
        os_sleep(20);
        if (course.ask_is_ours && get_byte(PHONE_ASK_THE_PHONE, &ask) && ask == 1) {
            take_back(answer, 1);
            course.tried_at = os_ticks();
            return;
        }
        course.ask_is_ours = 0; /* consumed */
        {
            /* The home screen's own word back: a word it only repeats is then nothing new, and its next real word is. Only over
             * the "phone" that this program's call left: a word the home screen has said since is its own and stands. */
            int back = put_word_over(PHONE_WORD_OF_THE_HOME_SCREEN, course.noted, PHONE_SAYS_THE_PHONE);
            log_line("phone: the phone is asked for its screen (try %u); the home screen's word is %u again (%d)", course.tries, course.noted, back);
        }
        course.open_then = 0; /* acted on: what to open and the byte that says not to ask are the phone program's own again */
        course.do_not_then = 0;
        course.pictures_at = os_ticks();
        course.tried_at = course.pictures_at;
        ring_counts(&course.pictures_then, NULL, NULL, NULL, NULL, NULL, NULL);
        course.took_at = course.pictures_at | 1u;
        if (meeting) anew_seen = meeting->face_anew; /* what the face asked before the stream that begins now is past */
        phase_is(PHONE_OURS, "the phone program took the word");
    } else if (owner == 1 || owner == 2) {
        int c, e;
        if (course.ask_is_ours) put_byte(PHONE_ASK_THE_PHONE, 0);
        course.ask_is_ours = 0;
        small_things_back(&c, &e);
        course.tried_at = os_ticks();
        phase_is(PHONE_LENT, "the car borrowed the screen in the same moment");
    } else {
        take_back(answer, 1);
        course.tried_at = os_ticks();
    }
}

/* Under the queue's lock, right before "other" is written. Everything is looked at again first (rule 5): between the keeper's
 * look and this moment the home screen may have said "the phone" (the car's own phone page is coming in front: the screen is the
 * car's from there on, and "other" would take it from that page), or the car may have borrowed the screen or taken it. Then
 * nothing is said. Else: "other" has to be something new to the phone program for it to act, so the phone program is told it
 * noted "the phone" last; under the lock, so that no word of the home screen's falls between. */
enum { GIVE_SAID, GIVE_NOT_HELD, GIVE_THE_CARS_PAGE, GIVE_NOT_LOOKED, GIVE_A_WORD_IN_LINE, GIVE_NOT_WRITTEN, GIVE_WRITTEN_UNSEEN };
static int give_found;

static int give_check(void)
{
    u32 word = 0, owner = 0, number = calls.queue[Q_DATA], last = calls.queue[Q_DATA + 1];
    give_found = GIVE_SAID;
    if (!screen_there() || !get_word(course.screen + PHONE_SCREEN_OWNER, &owner) || !get_word(PHONE_WORD_OF_THE_HOME_SCREEN, &word)) {
        give_found = GIVE_NOT_LOOKED;
        return SAY_AGAIN; /* nothing is written and nothing said */
    }
    if (owner != 3) {
        give_found = GIVE_NOT_HELD;
        return SAY_AGAIN;
    }
    if (word == PHONE_SAYS_THE_PHONE && !course.pre_noted) {
        give_found = GIVE_THE_CARS_PAGE;
        return SAY_AGAIN;
    }
    if (number == 0 || (number & 0xFFFFu) || last != calls.passed) calls.passed = NO_WORD; /* as in the take */
    /* As in the take: the queue still holds the last entry made in it, and its number says whose it is (plain nought: this
     * program's own). A word of the home screen's that the phone program has not noted has not been acted on yet. It comes first:
     * it may be its word for the car's own phone page, which "other" would take the screen from. */
    if (number != 0 && !(number & 0xFFFFu) && last <= PHONE_SAYS_OTHER && last != word && last != course.noted && last != calls.passed) {
        calls.unheard = last;
        give_found = GIVE_A_WORD_IN_LINE;
        return SAY_AGAIN;
    }
    if (put_word(PHONE_WORD_OF_THE_HOME_SCREEN, PHONE_SAYS_THE_PHONE, 0, PHONE_SAYS_OTHER) < PUT_HELD) {
        /* The "phone" could not be noted, as far as can be told: nothing is said. A write can have gone through and only its
         * reading back have failed: a "phone" that stands now where another word stood at the look above, or a word that
         * cannot be read, is this program's own to look after (give_back). */
        u32 after = 0;
        give_found = !get_word(PHONE_WORD_OF_THE_HOME_SCREEN, &after) || (after == PHONE_SAYS_THE_PHONE && word != PHONE_SAYS_THE_PHONE)
                         ? GIVE_WRITTEN_UNSEEN : GIVE_NOT_WRITTEN;
        return SAY_AGAIN;
    }
    return SAY_DONE;
}

/* The large view is left, or the end has come: the phone is told that the car has the screen again. 1 when the phone does not
 * have the screen for this program after it. A giving back that does not come off is tried again by whoever looks next (the
 * course, the keeper's end, a later way back): the record says that the screen is out. */
static int give_back(const Seen *s)
{
    u32 owner = 3;
    int answer;
    if (course.ask_is_ours) put_byte(PHONE_ASK_THE_PHONE, 0);
    course.ask_is_ours = 0;
    if (s->owner != 3) return 1;
    /* Not within a second and a half of a take, whoever asks (the large view left at once, pictures of another size, the face's
     * asking): the phone's own report that it has the screen comes a moment after the take, and when that report finds the car
     * the owner again, it brings the car's own phone page up. The same crossing as before a take, the other way round. Nothing
     * is said; the screen stays on record as out, and whoever looks next gives it back (an end waits the time out itself). */
    if (course.took_at && os_ticks() - course.took_at < 1500) return 0;
    if (calls.open != 1 && !calls_open()) return 0;
    course.screen = s->screen;
    if (!course.pre_noted && s->word != PHONE_SAYS_THE_PHONE) course.noted = s->word; /* the home screen's own word, to put back after */
    give_found = GIVE_SAID;
    calls.unheard = PHONE_SAYS_OTHER + 1;
    answer = call(PHONE_SAYS_OTHER, give_check, NULL);
    if (answer == SAY_AGAIN && give_found == GIVE_NOT_HELD) {
        log_line("phone: the phone does not have the screen any more: nothing is given back");
        return 1;
    }
    if (answer == SAY_AGAIN && give_found == GIVE_THE_CARS_PAGE) {
        log_line("phone: the home screen has said that the car's own phone page is in front: the screen is the car's, and nothing is given back");
        return 1;
    }
    if (answer == SAY_AGAIN && give_found == GIVE_A_WORD_IN_LINE) {
        unheard_looked_after(os_ticks());
        log_line("phone: a word of the home screen's (%u) is in line that the phone program has not acted on: the screen is not given back before it has", calls.unheard);
        return 0;
    }
    if (answer == SAY_AGAIN && give_found == GIVE_WRITTEN_UNSEEN) {
        course.pre_noted = os_ticks() | 1u;
        course.own_word_said = 0;
        log_line("phone: the screen could not be given back now (this program's own \"phone\" may stand noted, its write was not seen, "
                 "and nothing was said): the word is looked after, and it is tried again");
        return 0;
    }
    if (answer == SAY_BUSY || answer == SAY_AGAIN) {
        log_line("phone: the screen could not be given back now (%s): it is tried again",
                 give_found == GIVE_NOT_LOOKED ? "the phone program's places could not be read under the lock"
                 : give_found == GIVE_NOT_WRITTEN ? "the home screen's word could not be written under the lock" : "the queue of calls was not free");
        return 0;
    }
    calls.unheard_since = 0;
    /* A word was said. No take is made for a second and a half from when it is seen acted on (follow, and the lines below): the
     * phone's own report that the car has the screen comes a moment after the phone program has acted, and a take that it crossed
     * would bring the car's own phone page up. Until it is seen acted on, the time it was said stands in. */
    course.gave_at = os_ticks() | 1u;
    if (noted_within(PHONE_SAYS_OTHER, answer == SAY_DONE ? 3000 : 500, NULL)) {
        /* The home screen's own word back over the "other" this call left, where it had said something else. (Never "the
         * phone": this program does not take under that word and never knows it as the home screen's own.) */
        if (course.noted != PHONE_SAYS_OTHER && course.noted != PHONE_SAYS_THE_PHONE && course.noted <= PHONE_SAYS_OTHER)
            put_word_over(PHONE_WORD_OF_THE_HOME_SCREEN, course.noted, PHONE_SAYS_OTHER);
        course.pre_noted = 0;
        course.gave_at = os_ticks() | 1u; /* acted on now */
        log_line("phone: the screen is given back to the car");
    } else {
        /* The word may be in line still: "the phone" stays noted for it for a while, and the course looks after it (follow). */
        course.pre_noted = os_ticks() | 1u;
        course.own_word_said = 0;
        log_line("phone: the giving back of the screen has not been acted on yet (the call answered %d): it is looked after", answer);
    }
    return screen_there() && get_word(course.screen + PHONE_SCREEN_OWNER, &owner) && owner != 3;
}

/* This program's own "phone", noted for a giving back that had not been acted on when give_back came back (course.pre_noted).
 * Acted on since (the car has the screen, or "other" stands noted): the home screen's own word goes back over the "other".
 * Not acted on in three seconds: the "phone" is taken off again, the home screen's own word back in its place; the screen is
 * still out, and on record as that. 1 when the word in the phone program was changed, or the waiting is over. */
static int own_word_looked_after(const Seen *s, u32 now)
{
    u32 word = 0;
    int acted, put = PUT_FAILED - 1 /* not tried: no word of the home screen's is known to put back */, was_back = keeper.back;
    if (!course.pre_noted) return 0;
    acted = s->owner != 3 || s->word == PHONE_SAYS_OTHER;
    if (!acted && now - course.pre_noted < 3000) return 0;
    /* Putting the home screen's own word back is a part of the way back: it is made also by a part that has stood down. */
    keeper.back = 1;
    if (course.noted != s->word && course.noted != PHONE_SAYS_THE_PHONE && course.noted <= PHONE_SAYS_OTHER) {
        /* Over the "other" that was acted on; or over this program's own "phone": when it was not acted on in three seconds,
         * and when the car has the screen without it (the phone gave the screen up by itself, and the "other" was lost). */
        if (s->word == PHONE_SAYS_OTHER) put_word_over(PHONE_WORD_OF_THE_HOME_SCREEN, course.noted, PHONE_SAYS_OTHER);
        else if (s->word == PHONE_SAYS_THE_PHONE) put = put_word_over(PHONE_WORD_OF_THE_HOME_SCREEN, course.noted, PHONE_SAYS_THE_PHONE);
    }
    keeper.back = was_back;
    if (!acted && s->word == PHONE_SAYS_THE_PHONE) { /* said once for each giving back, and once more if the first try failed */
        if (put == PUT_WRITTEN && course.own_word_said < 2) {
            course.own_word_said = 2;
            log_line("phone: the giving back was not acted on in three seconds: this program's own \"phone\" is taken off the home screen's word "
                     "again (%u put back); the screen stays on record as out", course.noted);
        } else if (put <= PUT_FAILED && !course.own_word_said) { /* (a word that changed by itself meanwhile is no failure) */
            course.own_word_said = 1;
            log_line("phone: the giving back was not acted on in three seconds, and this program's own \"phone\" could not be taken off the home "
                     "screen's word (%d): it is tried again at every look; the screen stays on record as out", put);
        }
    }
    /* The word is this program's own no more only when it is seen to be: a write that failed leaves it noted, and it is tried
     * again at the next look. (With it forgotten and still standing, the phone would be taken to have the screen for the car's
     * own page, and the screen struck off the record.) */
    if (get_word(PHONE_WORD_OF_THE_HOME_SCREEN, &word) && word != PHONE_SAYS_THE_PHONE) {
        course.pre_noted = 0;
        if (acted) course.gave_at = now ? now : 1; /* acted on, as far as this look can tell: no take for a second and a half from here */
    }
    return 1;
}

/* At an end (the keeper's, the way back's): this program's own "phone" is not left standing as the home screen's word. It is
 * waited for, for three seconds at most from when it was noted, and then taken off; the record says whether the screen is out. */
static void own_word_not_left(void)
{
    Seen s;
    u32 began = os_ticks(), word = 0;
    while (course.pre_noted && os_ticks() - began < 3600) {
        /* A call that is still owed is closed first: until it is, the phone program stands in its wait and acts on nothing. */
        if (calls.owed && settle(NULL, NULL)) record.call = 0;
        if (look(&s) && own_word_looked_after(&s, os_ticks()) && !course.pre_noted) {
            if (look(&s) && !held_for_us(&s)) record.screen = 0; /* the phone is seen without the screen */
            break;
        }
        os_sleep(50);
    }
    if (course.pre_noted) {
        /* The phone program's places could not be read as a whole, or the word could not be written: the word is tried by itself,
         * once, and only over this program's own "phone". It is this program's own no more only when it is seen to be gone. */
        int was_back = keeper.back;
        keeper.back = 1;
        if (course.noted != PHONE_SAYS_THE_PHONE && course.noted <= PHONE_SAYS_OTHER)
            put_word_over(PHONE_WORD_OF_THE_HOME_SCREEN, course.noted, PHONE_SAYS_THE_PHONE);
        keeper.back = was_back;
        if (get_word(PHONE_WORD_OF_THE_HOME_SCREEN, &word) && word != PHONE_SAYS_THE_PHONE) course.pre_noted = 0;
    }
    /* Still noted: it stays on the keeper's record that the screen is out, which is what has the next way back look at it again. */
    record_save();
}

/* Four numbers that can be an area of this screen: a left, a top, a width and a height that lie within it, and no smaller than
 * a panel for a phone's picture can be. */
static int area_like(const u32 *a)
{
    return a[2] >= AREA_LEAST && a[2] <= SCREEN_WIDE && a[0] <= SCREEN_WIDE - a[2] && a[3] >= AREA_LEAST && a[3] <= SCREEN_HIGH &&
           a[1] <= SCREEN_HIGH - a[3];
}

static int area_nought(const u32 *a)
{
    return !(a[0] | a[1] | a[2] | a[3]);
}

/* One of the two places, for `ours`: 1 when it holds this program's own area or may be written (with what the car had there
 * noted in `then`, and `*noted` made 1 if that changed); 0 when it holds four numbers that can be no area, and is left alone. */
static int area_seen(uptr at, const u32 *now, u32 *then, int *noted)
{
    u32 i;
    int between = !area_nought(then);
    if (memcmp(now, area_ours, sizeof area_ours) == 0) return 1;
    /* A mix of this program's numbers and the ones noted is a write of this program's that was broken off half way: nothing new. */
    for (i = 0; i < 4 && between; i++)
        if (now[i] != area_ours[i] && now[i] != then[i]) between = 0;
    if (between) return 1;
    if (!area_like(now)) {
        if (!course.areas_said) {
            course.areas_said = 1;
            log_line("phone: an area for touches (at %P) holds %u, %u, %u, %u, which can be no area of this screen: the areas are left alone, and no "
                     "press is handed on while it stands so", at, now[0], now[1], now[2], now[3]);
        }
        return 0;
    }
    memcpy(then, now, sizeof area_ours); /* what the car has there now: its home screen has told it (anew) */
    *noted = 1;
    return 1;
}

/* The two areas the phone program counts touches from (from stage 6): the input object's, and the touch thread's own copy.
 *
 * `ours`: both are made this program's own. What the car has there is noted in the record first (rule 6), whatever it is, as
 * long as it can be an area of this screen; version 0.8.1 knew one set of numbers for it, found another, and stood down at its
 * first take (test T-0019). A place that holds four numbers that can be no area is left alone, and then neither place is
 * written: the picture stays, without touches.
 * Not `ours`: each place that still holds this program's own area gets back what the car had there; a place that holds
 * anything else is the car's already (its home screen has told the area anew) and is left as it is.
 *
 * Both are looked at before either is written. 1 when both hold what was wanted. */
static int areas_set(const Seen *s, int ours)
{
    u32 a_now[4], b_now[4], was_then[8];
    const u32 *a_back, *b_back;
    int a = PUT_HELD, b = PUT_HELD, noted = 0, was_areas = record.areas;
    if (!s->input || (keeper.stood_down && ours)) return 0;
    if (!get(s->input + INPUT_AREA, a_now, sizeof a_now) || (s->thread && !get(s->thread + THREAD_AREA, b_now, sizeof b_now))) return 0;
    if (ours) {
        /* The look read both places a moment ago. Where this reading and that one differ, something is being written there at
         * this very moment (the home screen's telling comes as four stores, one after the other): nothing is noted from what
         * may be a half, and the next look sees it whole (the ninth reading, 9-N3). */
        if (memcmp(a_now, s->area, sizeof a_now) != 0 || (s->thread && memcmp(b_now, s->thread_area, sizeof b_now) != 0)) return 0;
        memcpy(was_then, record.area_then, sizeof record.area_then);
        memcpy(was_then + 4, record.thread_then, sizeof record.thread_then);
        if (!area_seen(s->input + INPUT_AREA, a_now, record.area_then, &noted) ||
            (s->thread && !area_seen(s->thread + THREAD_AREA, b_now, record.thread_then, &noted))) {
            memcpy(record.area_then, was_then, sizeof record.area_then); /* nothing is written: nothing new is on record */
            memcpy(record.thread_then, was_then + 4, sizeof record.thread_then);
            return 0;
        }
        course.areas_said = 0;
        if (!record.areas || noted) {
            record.areas = 1;
            if (!record_save()) {
                record.areas = was_areas;
                memcpy(record.area_then, was_then, sizeof record.area_then);
                memcpy(record.thread_then, was_then + 4, sizeof record.thread_then);
                return 0;
            }
        }
        if (memcmp(a_now, area_ours, sizeof area_ours) != 0) a = put_run(s->input + INPUT_AREA, area_ours, 4, record.area_then);
        if (s->thread && memcmp(b_now, area_ours, sizeof area_ours) != 0) b = put_run(s->thread + THREAD_AREA, area_ours, 4, record.thread_then);
        if (a == PUT_WRITTEN || b == PUT_WRITTEN) {
            /* Said the first sixty times in a life of the keeper, whenever the car's numbers are new, and at every hundredth
             * time after that: a home screen that told its area over and over would otherwise fill the log of a long drive. */
            keeper.areas_put++;
            if (keeper.areas_put <= 60 || noted || keeper.areas_put % 100 == 0) {
                log_line("phone: the areas for touches are ours (%d, %d); the car had %u, %u, %u, %u there%s", a, b, record.area_then[0],
                         record.area_then[1], record.area_then[2], record.area_then[3],
                         keeper.areas_put == 60 ? " (the sixtieth time: said at every hundredth from here, and when the car's numbers are new)" : "");
                /* Where the touch thread's own copy held other numbers, they are said too (the ninth reading, 9-N4): a visit is
                 * read from these lines. */
                if (s->thread && !area_nought(record.thread_then) && memcmp(record.thread_then, record.area_then, sizeof record.area_then) != 0)
                    log_line("phone:    and in the touch thread's own copy the car had %u, %u, %u, %u", record.thread_then[0], record.thread_then[1],
                             record.thread_then[2], record.thread_then[3]);
            }
        }
        return a >= PUT_HELD && b >= PUT_HELD;
    }
    /* What goes back: what was noted for the place; for the thread's own copy, failing that, what was noted for the other (a
     * thread made while this program's area stood in the input object began with a copy of that); failing both, what the phone
     * program begins with. */
    a_back = area_nought(record.area_then) ? area_car : record.area_then;
    b_back = area_nought(record.thread_then) ? a_back : record.thread_then;
    if (run_holds(s->input + INPUT_AREA, area_ours, a_back, 4) == RUN_UNKNOWN) not_ours("the area for touches", s->input + INPUT_AREA);
    else a = put_run(s->input + INPUT_AREA, a_back, 4, area_ours);
    if (s->thread) {
        if (run_holds(s->thread + THREAD_AREA, area_ours, b_back, 4) == RUN_UNKNOWN) not_ours("the touch thread's own area", s->thread + THREAD_AREA);
        else b = put_run(s->thread + THREAD_AREA, b_back, 4, area_ours);
    }
    if (a == PUT_WRITTEN || b == PUT_WRITTEN) {
        log_line("phone: the areas for touches are the car's own (%d, %d): %u, %u, %u, %u", a, b, a_back[0], a_back[1], a_back[2], a_back[3]);
        if (b == PUT_WRITTEN && memcmp(b_back, a_back, sizeof area_ours) != 0)
            log_line("phone:    and the touch thread's own copy: %u, %u, %u, %u", b_back[0], b_back[1], b_back[2], b_back[3]);
    }
    if (a >= PUT_HELD && b >= PUT_HELD && record.areas) {
        record.areas = 0;
        memset(record.area_then, 0, sizeof record.area_then);
        memset(record.thread_then, 0, sizeof record.thread_then);
        record_save();
    }
    return a >= PUT_HELD && b >= PUT_HELD;
}

/* ---- presses (from stage 6; touch.c says how touches reach the phone) ----
 *
 * The keeper finds which touch a press is, and the face gives the car's library the notice of it. The keeper has the hand on the
 * phone program that the finding needs. The notice is a call into a library of the car's whose needs are known only as far as
 * they were read: if it faults, the program it faults in is ended by its own fault handler. In the face that is a large view
 * that is left, which the keeper takes care of; in the keeper it would be the end of the one that makes the way back. */

#define PRESS_NEW_MS 1500u /* a press is the one the face tells of only if this program first saw it no longer ago than this */

static struct {
    u32 presses;      /* the face's count of presses, as last seen */
    u32 owed, owed_since; /* presses the face told of that have not been handed on yet, and since when the oldest waits */
    int run_any;      /* the newest press among the kept touches: its finger, its time, and when this program first saw it */
    u32 run_finger, run_time, run_seen_at;
    u32 handed_time;  /* the time of the last kept touch a notice was asked for */
    int handed_any;
    u32 handed_at;
    u32 given, missed;
} presses;

/* The beginning of the newest press among the touches the phone program has kept: the first "touches" of the last run of them,
 * of the finger of the newest kept touch. 1 when there is one. */
static int newest_press(const Seen *s, u32 *finger, u32 *time)
{
    static u32 kept[TOUCHES_MOST * 5];
    u32 four[4], count, i, of = 0, start = 0;
    int have = 0, in_run = 0;
    if (!s->thread || !own_memory(s->thread + THREAD_KEPT, sizeof four) || !get(s->thread + THREAD_KEPT, four, sizeof four)) return 0;
    if (four[0] || four[3] <= four[2]) return 0; /* a finger is being sent on now, or nothing is kept */
    count = (four[3] - four[2]) / TOUCH_BYTES;
    if (!count || count > TOUCHES_MOST || (four[3] - four[2]) != count * TOUCH_BYTES) return 0;
    if (!own_memory(four[2], count * TOUCH_BYTES) || !get(four[2], kept, count * TOUCH_BYTES)) return 0;
    of = kept[(count - 1) * 5];
    /* From the newest back: while this finger touches, the press reaches further back; its first "does not touch" ends the look. */
    for (i = count; i-- > 0;) {
        const u32 *touch = kept + i * 5;
        if (touch[0] != of) continue;
        if (touch[2] & 0xFF) {
            start = i;
            have = in_run = 1;
        } else if (in_run) {
            break;
        }
    }
    if (!have) return 0;
    *finger = of;
    *time = kept[start * 5 + 1];
    return 1;
}

static void presses_looked_after(const Seen *s, u32 now)
{
    u32 told, finger = 0, time = 0;
    int have;
    if (!meeting) return;
    /* What the phone program has kept is looked at at every look, so that each press has a time of this program's own: when it
     * was first seen here. (The time a touch is kept with is the panel's own, which this program has no clock for.) What stands
     * there at the first look since the phone began to draw for the program is from before: it is old. */
    have = newest_press(s, &finger, &time);
    if (have && (!presses.run_any || finger != presses.run_finger || time != presses.run_time)) {
        presses.run_any = 1;
        presses.run_finger = finger;
        presses.run_time = time;
        presses.run_seen_at = course.fresh ? now - 60000u : now;
    }
    told = meeting->face_presses;
    if (course.fresh) presses.presses = told; /* what the face counted before is not owed */
    course.fresh = 0;
    if (told != presses.presses) {
        if (!presses.owed) presses.owed_since = now;
        presses.owed += told - presses.presses;
        presses.presses = told;
    }
    if (!presses.owed) return;
    if (now - presses.owed_since > PRESS_NEW_MS) { /* the phone program never kept a touch for it: let go */
        presses.missed += presses.owed;
        presses.owed = 0;
        return;
    }
    if (presses.handed_any && now - presses.handed_at < 100) return;
    /* Only a press that is new, and that no notice was asked for: an older one is not the press the face tells of. */
    if (!have || now - presses.run_seen_at > PRESS_NEW_MS || (presses.handed_any && time == presses.handed_time)) return;
    /* To the face: the finger and the time first, the count last. */
    meeting->notice_finger = finger;
    meeting->notice_time = time;
    __sync_synchronize();
    meeting->notice_count++;
    presses.handed_time = time;
    presses.handed_any = 1;
    presses.handed_at = now;
    presses.owed = 0;
    presses.given++;
    if (presses.given <= 4) log_line("phone: a press is handed to the face: finger %u, kept with the time %u", finger, time);
}

/* What the phone that is there was told. A phone this life of the keeper saw come was told what the two places held then. One
 * that was there before was told the large size if the record says a keeper of this program told it so, and the car's own size
 * otherwise. And whenever the reader has seen what the pictures of this session say of themselves, that is what it was told. */
static void told_is(const Seen *s, u32 width, u32 height, const char *why)
{
    int ours = width == six_ours[0] && height == six_ours[1];
    record.told = ours && s->session >= 2 ? s->told : 0; /* at every asking: the session's own record may have come since */
    if (width == keeper.status.told_width && height == keeper.status.told_height) return;
    keeper.status.told_width = width;
    keeper.status.told_height = height;
    course.not_asked_said = 0;
    ring_guard_expect(width > six_car[0] || height > six_car[1]);
    if (width) log_line("phone: the phone that is there was told %u by %u (%s)", width, height, why);
}

/* What one look means for the course. */
/* ---- while the car has borrowed the screen (stage 7; the design's section 26) ----
 *
 * The car borrows the screen on a word of the home screen's (the camera, the car's own telephone view, the display off, a
 * message), and the phone program remembers who had it. When the borrowing is over, the home screen's next word can be "the
 * phone" though this program's view is what is in front (test T-0020: three cameras, three times). Taken as something new, that
 * word has the phone program give back what was borrowed; the phone reports that it has the screen; the report finds the car the
 * owner; and the phone program asks the home screen for the car's own phone page, which ends this program's view.
 *
 * So, while the screen is lent, the phone program is told that it noted "the phone" last. The home screen's "the phone" is then
 * nothing new to it: nothing is given back and nobody is asked. One thing is still done for it: the mark "touches are wanted"
 * is set. That mark is how the keeper sees the word. It then says "other" itself, which is something new: the phone program
 * tells the phone that the car takes the screen, and the keeper asks for it again as after every giving back, with the owner
 * word written first.
 *
 * Whatever else ends the keeper's part in a borrowing (the large view left, the phone gone, the keeper's own end, standing down)
 * puts right what stands: where the home screen has not said "the phone" since, its own word goes back; where it has, that word
 * is said again for it as something new, so that the phone program does with it what it would have done. */

#define LENT_SETTLE_MS 300u /* how long the mark has to have stood: a view that is being left says so first (follow, PHONE_OURS) */

enum { LENT_SAID, LENT_NOT_LOOKED, LENT_OVER, LENT_A_WORD_IN_LINE, LENT_NOT_WRITTEN };
static int lent_found;
static u32 lent_word_back; /* for the check under the lock: the home screen's own word for the borrowing */

/* The home screen's words on which the car borrows the screen. */
static int lending_word(u32 word)
{
    return word == PHONE_SAYS_CAMERA || word == PHONE_SAYS_TELEMATICS || word == PHONE_SAYS_DISPLAY_OFF || word == PHONE_SAYS_POP_UP;
}

static void lent_off_record(void)
{
    course.lent_ours = 0;
    course.lent_marked = 0;
    if (record.lent) {
        record.lent = 0;
        record_save();
    }
}

/* "The phone" is noted over the home screen's word for the borrowing; the record first (rule 6). The mark is cleared before: it
 * may stand from this program's own last look while the phone drew for it, and from here on it is what tells of the home
 * screen's word. What stands afterwards is looked at again, since the borrowing may have ended in that very moment: with the
 * owner word still at "lent", no "the phone" of the home screen's has been taken as something new, and the word is ours. */
static void lent_begin(const Seen *s)
{
    u32 owner = 0, word = 0;
    int mark;
    if (!s->input || !s->screen || !lending_word(s->word)) return;
    record.lent = s->word + 1;
    if (!record_save()) {
        record.lent = 0;
        return;
    }
    mark = put_word(s->input + INPUT_WANTED, 0, 0, 1);
    if (mark >= PUT_HELD) put_word_over(PHONE_WORD_OF_THE_HOME_SCREEN, PHONE_SAYS_THE_PHONE, s->word);
    if (!get_word(PHONE_WORD_OF_THE_HOME_SCREEN, &word) || !own_memory(s->screen, PHONE_SCREEN_OWNER + 4) ||
        !get_word(s->screen + PHONE_SCREEN_OWNER, &owner))
        return; /* not known: it stays on record, and the next look says what stands (lent_looked_after, lent_put_right) */
    if (word == PHONE_SAYS_THE_PHONE && (owner == 1 || owner == 2)) {
        course.lent_ours = 1;
        course.lent_word = s->word;
        course.lent_marked = 0;
        /* Said forty times in a keeper's life and no more: a home screen that says its word for a borrowing over and over would
         * have this written many times a second (the tenth reading, 10-N7). */
        if (keeper.lent_said < 40) {
            keeper.lent_said++;
            log_line("phone: while the car has borrowed the screen, the phone program is told that it noted \"the phone\" last (the home "
                     "screen's word was %u; the mark for touches %s)%s", s->word, mark == PUT_WRITTEN ? "stood, and was cleared" : "did not stand",
                     keeper.lent_said == 40 ? "; this line is not written again by this keeper" : "");
        }
        return;
    }
    /* The borrowing ended in that moment, on a word of the home screen's own. If that word was "the phone", the mark this
     * program cleared was that word's: it is set again. Nothing of this program's stands. */
    if (mark == PUT_WRITTEN && word == PHONE_SAYS_THE_PHONE) put_word(s->input + INPUT_WANTED, 1, 0, 1);
    record.lent = 0;
    record_save();
}

/* Under the queue's lock, right before a word is written for the end of a borrowing: everything is looked at again (rule 5).
 * This program's "the phone" still noted, the screen still lent, and no word of the home screen's in line that the phone
 * program has not acted on (as in the take). `lent_word_back` set: the home screen's own word for the borrowing goes back over
 * this program's first, so that the "the phone" that follows is something new. */
static int lent_check(void)
{
    u32 word = 0, owner = 0, number = calls.queue[Q_DATA], last = calls.queue[Q_DATA + 1];
    lent_found = LENT_SAID;
    if (!screen_there() || !get_word(course.screen + PHONE_SCREEN_OWNER, &owner) || !get_word(PHONE_WORD_OF_THE_HOME_SCREEN, &word)) {
        lent_found = LENT_NOT_LOOKED;
        return SAY_AGAIN;
    }
    if ((owner != 1 && owner != 2) || word != PHONE_SAYS_THE_PHONE) {
        lent_found = LENT_OVER; /* the borrowing is over, or another word is noted: the next look says which */
        return SAY_AGAIN;
    }
    if (number == 0 || (number & 0xFFFFu) || last != calls.passed) calls.passed = NO_WORD; /* as in the take */
    if (number != 0 && !(number & 0xFFFFu) && last <= PHONE_SAYS_OTHER && last != word && last != calls.passed) {
        calls.unheard = last;
        lent_found = LENT_A_WORD_IN_LINE;
        return SAY_AGAIN;
    }
    if (lent_word_back != NO_WORD && put_word_over(PHONE_WORD_OF_THE_HOME_SCREEN, lent_word_back, PHONE_SAYS_THE_PHONE) != PUT_WRITTEN) {
        lent_found = LENT_NOT_WRITTEN;
        return SAY_AGAIN;
    }
    return SAY_DONE;
}

/* The home screen has said "the phone" while this program's view is still up: "other" is said, which ends the borrowing with the
 * car as the owner and nothing asked of the home screen. */
static void lent_end(const Seen *s, u32 now)
{
    int answer;
    if (course.lent_tried_at && now - course.lent_tried_at < 250) return;
    course.lent_tried_at = now ? now : 1;
    if (calls.open != 1 && !calls_open()) return;
    course.screen = s->screen;
    lent_word_back = NO_WORD;
    calls.unheard = PHONE_SAYS_OTHER + 1;
    answer = call(PHONE_SAYS_OTHER, lent_check, NULL);
    if (answer == SAY_AGAIN && lent_found == LENT_A_WORD_IN_LINE) {
        unheard_looked_after(os_ticks());
        return;
    }
    if (answer == SAY_AGAIN || answer == SAY_BUSY) return; /* nothing was said: asked again at a later look */
    calls.unheard_since = 0;
    /* A word was said. No take for a second and a half from when it is seen acted on, as after every "other" of this program's. */
    course.gave_at = os_ticks() | 1u;
    if (noted_within(PHONE_SAYS_OTHER, answer == SAY_DONE ? 3000 : 500, NULL)) {
        course.gave_at = os_ticks() | 1u;
        lent_off_record();
        log_line("phone: the home screen said \"the phone\" at the end of a borrowing, and the phone program took it for nothing new: \"other\" "
                 "is said, the car has the screen, and the phone is asked again");
    } else {
        /* It may be in line still. When it has been acted on, another word stands noted and the owner word is the car's: the
         * looks that follow see that (lent_looked_after, lent_put_right). */
        log_line("phone: \"other\" for the end of a borrowing has not been acted on yet (the call answered %d): it is looked after", answer);
    }
}

/* What stands for a borrowing is put right when this program does not go on with it. 1 when nothing of it is left, standing or
 * on record. What could not be done is asked for again by whoever looks next. */
static int lent_put_right(const Seen *s)
{
    u32 was, now = os_ticks(), mark = 0;
    int answer, put;
    if (!course.lent_ours && !record.lent) return 1;
    was = course.lent_ours ? course.lent_word : record.lent - 1;
    if (s->word != PHONE_SAYS_THE_PHONE || !lending_word(was)) {
        /* Another word stands noted: the phone program's own noting of something the home screen said. Nothing of this program's is there. */
        lent_off_record();
        return 1;
    }
    if (s->wanted && s->owner != 1 && s->owner != 2) {
        /* The home screen has said "the phone" since, and the screen is not lent any more: the word that stands is what it said last. */
        lent_off_record();
        return 1;
    }
    if (s->wanted) {
        /* The home screen's "the phone" was taken for nothing new, and the screen is still lent: the word is said again for it,
         * as something new. The phone program then gives back what was borrowed, as it would have. */
        if (course.lent_tried_at && now - course.lent_tried_at < 250) return 0;
        course.lent_tried_at = now ? now : 1;
        if (calls.open != 1 && !calls_open()) return 0;
        course.screen = s->screen;
        lent_word_back = was;
        calls.unheard = PHONE_SAYS_OTHER + 1;
        answer = call(PHONE_SAYS_THE_PHONE, lent_check, NULL);
        if (answer == SAY_AGAIN && lent_found == LENT_OVER) {
            lent_off_record(); /* over, or another word noted, since the look */
            return 1;
        }
        if (answer == SAY_AGAIN && lent_found == LENT_A_WORD_IN_LINE) {
            unheard_looked_after(os_ticks());
            return 0;
        }
        if (answer == SAY_AGAIN || answer == SAY_BUSY) return 0;
        calls.unheard_since = 0;
        log_line("phone: the home screen's \"the phone\" at the end of a borrowing is said again for it (this program's view is not up; the "
                 "call answered %d): its own word %u stands noted before it", answer, was);
        lent_off_record(); /* this program's word stands there no more: the home screen's own does, and the rest is the phone program's */
        return 1;
    }
    /* The home screen has not said "the phone" since: its own word goes back over this program's. The mark is read once more
     * right before: the look's reading is a millisecond or two old, and a "the phone" handled since would be written over
     * (the tenth reading, 10-U1). Where it stands now, the next look says the word again for the home screen. */
    if (s->input && (!get_word(s->input + INPUT_WANTED, &mark) || mark)) return 0;
    put = put_word_over(PHONE_WORD_OF_THE_HOME_SCREEN, was, PHONE_SAYS_THE_PHONE);
    if (put == PUT_FAILED) return 0;
    if (put == PUT_WRITTEN) log_line("phone: the home screen's own word %u is noted again where this program's \"the phone\" stood for a borrowing", was);
    lent_off_record();
    return 1;
}

/* One look while the screen is lent and this program's view is up (stage 7). */
static void lent_looked_after(const Seen *s, u32 now)
{
    if (course.lent_ours && s->word != PHONE_SAYS_THE_PHONE) {
        /* Another word stands noted: the home screen has said something new during the borrowing (a call's view after the
         * camera), or this program's own "other" has been acted on and the look came between. That word is not ours. */
        course.lent_ours = 0;
        course.lent_marked = 0;
    }
    if (!course.lent_ours) {
        if (record.lent && s->word == PHONE_SAYS_THE_PHONE && lending_word(record.lent - 1)) {
            /* On record, and it stands (a write whose reading back failed): with the screen still lent it is this program's. */
            course.lent_ours = 1;
            course.lent_word = record.lent - 1;
            course.lent_marked = 0;
        } else if (lending_word(s->word)) {
            lent_begin(s);
            return;
        } else {
            /* "The phone" that this program did not write for a borrowing (a take's own word that crossed it), or a word on
             * which nothing is borrowed: nothing is written. */
            if (record.lent) lent_off_record();
            return;
        }
    }
    if (!s->wanted) {
        course.lent_marked = 0;
        return;
    }
    if (!course.lent_marked) {
        course.lent_marked = now | 1u;
        return;
    }
    if (now - course.lent_marked < LENT_SETTLE_MS) return;
    lent_end(s, now);
}

/* ---- "the phone" said by the home screen while this program's view is in front (stage 7; the design's section 27) ----
 *
 * The home screen says what it takes to be in front, and it says it again when something of its own that lay over the screen
 * goes away (the chooser of the drive modes, a message). After a camera at stage 7 its own last word is "the phone" (that word
 * was taken for nothing new, and this program's view stayed where it was), so from then on "the phone" is what it says again
 * each time, with this program's view in front and the phone drawing for it (test T-0021, the first drive: the picture was
 * gone after the chooser of the drive modes, with the phone still drawing). The car's own phone page and this program's large
 * view are never in front together: a "the phone" under which the large view still stands after three seconds is not the
 * car's own page. The published method has the same rule in its own form (it asks again when the home screen says "the
 * phone" while its view has been in front for three seconds). Here the phone has the screen already, so nothing is asked: the
 * home screen's word before it is noted again, as after a take, and everything is as it was. Three seconds, and not less: a
 * face that the car has ended without a word counts as in its large view for two (FACE_GONE_MS). */
#define NOT_THE_PAGE_MS 3000u

static void not_the_cars_page(void)
{
    u32 back = course.noted == PHONE_SAYS_MEDIA || course.noted == PHONE_SAYS_OTHER ? course.noted : PHONE_SAYS_OTHER;
    int put = put_word_over(PHONE_WORD_OF_THE_HOME_SCREEN, back, PHONE_SAYS_THE_PHONE);
    course.phone_said = 0;
    if (keeper.not_the_page_said < 40) {
        keeper.not_the_page_said++;
        log_line("phone: the home screen said \"the phone\" and this program's large view has stood for %u s since: that is not the car's own "
                 "phone page; its word %u is noted again (%d)%s", NOT_THE_PAGE_MS / 1000, back, put,
                 keeper.not_the_page_said == 40 ? "; this line is not written again by this keeper" : "");
    }
}

static void follow(const Seen *s, u32 now)
{
    u32 pictures = 0, width = 0, height = 0;
    int told_ours;
    if (s->session != course.session) {
        log_line("phone: the session is %u (was %u); the home screen's word %u, the owner %u", s->session, course.session, s->word, s->owner);
        if (s->session >= 2 && course.session <= 1) {
            ring_counts_anew();
            if (course.seen_idle || !record.told || record.told != s->told)
                told_is(s, s->first ? s->first_is[0] : s->six[0], s->first ? s->first_is[1] : s->six[1],
                        course.seen_idle ? "the places as they stood when it came" : "the places as they stand; it was there before this keeper");
            else
                told_is(s, six_ours[0], six_ours[1], "it was there before this keeper, and the record says a keeper told it so");
            course.tries = 0;
            course.marked = 0;
        }
        if (s->session <= 1) told_is(s, 0, 0, "");
        course.connected_at = s->session == 4 ? (now ? now : 1) : 0;
        course.session = s->session;
    }
    if (s->session <= 1) course.seen_idle = 1;
    if (keeper.stage >= 6 && s->thread != course.thread_said) {
        /* Said whenever the phone program has another touch thread than at the last look, with what both places hold then (the
         * ninth reading, 9-N4): the log of a visit tells when the thread is made, and with which numbers. */
        course.thread_said = s->thread;
        if (s->thread)
            log_line("phone: the phone program has a touch thread (at %P); its own area for touches holds %u, %u, %u, %u, the input object's %u, %u, "
                     "%u, %u", (uptr)s->thread, s->thread_area[0], s->thread_area[1], s->thread_area[2], s->thread_area[3], s->area[0], s->area[1],
                     s->area[2], s->area[3]);
        else
            log_line("phone: the phone program's touch thread is gone");
    }
    if (s->word != course.word) {
        course.word = s->word;
        course.word_since = now;
        calls.unheard_since = 0; /* whatever stood in line has been acted on, or is another word now */
    }
    if (s->owner != course.owner || !course.owner_since) {
        course.owner = s->owner;
        course.owner_since = now ? now : 1;
    }
    if (keeper.large && !course.large_since) course.large_since = now ? now : 1;
    if (!keeper.large) course.large_since = 0;
    if (keeper.large) course.small_since = 0;
    else if (!course.small_since) course.small_since = now ? now : 1;
    /* What the pictures of this session say of themselves is what the phone was told, whatever was taken for it before. */
    ring_counts(&pictures, NULL, NULL, &width, &height, NULL, NULL);
    if (s->session >= 2 && width && height) told_is(s, width, height, "its pictures say so");
    else if (s->session >= 2) told_is(s, keeper.status.told_width, keeper.status.told_height, ""); /* the record keeps the session's name */
    if (s->session <= 1) record.told = 0;
    told_ours = keeper.status.told_width == six_ours[0] && keeper.status.told_height == six_ours[1];

    /* What the next phone would be told, as the places stand at this look: the first record of the list if there is one, else the
     * six numbers. Said at every stage, and after standing down too. */
    keeper.status.size_ours = s->first ? memcmp(s->first_is, six_ours, sizeof s->first_is) == 0
                                       : s->six_at && memcmp(s->six, six_ours, sizeof s->six) == 0;
    /* The size, from stage 2, and only with the guard in place: a phone that is told the large size without it draws for the car's
     * own player. At a stage that tells no size, what an earlier life left on record is put back. */
    if (keeper.stage >= 2 && !keeper.stood_down && ring_guarded()) {
        int is = size_set(s, 1);
        if (is == 1) keeper.status.size_ours = 1; /* written since the look */
        if (is == 1 && !course.size_said) {
            course.size_said = 1;
            log_line("phone: the next phone is told the large size");
        }
    } else if (record.size && !keeper.stood_down && (keeper.stage < 2 || now - keeper.started_at >= 3000)) {
        /* Also at a stage that tells a size, when the guard has not come into place in the keeper's first three seconds: the large
         * size is not left told without it (rule 4), whoever told it. */
        size_set(s, 0);
    }
    /* The areas for touches are ours only while the phone draws for this program: whatever way that ended (the phone gone, the
     * car's own word, a keeper that was ended from outside), they are the car's own again before the car's own view can want them. */
    if (course.phase != PHONE_OURS && record.areas && !keeper.stood_down) areas_set(s, 0);
    /* What stands for a borrowing that this keeper is not in the middle of (an earlier life's, or one whose view was left and
     * whose word could not be put right at once). Below stage 7 no borrowing is looked after, so there it is put right
     * while the screen is lent as well (the tenth reading, 10-N4). */
    if (record.lent && (course.phase != PHONE_LENT || keeper.stage < 7) && !keeper.stood_down) lent_put_right(s);
    /* A giving back whose word had not been acted on: when it has been, the home screen's own word goes back over the "other"
     * it left; when it has not been after three more seconds, the "phone" noted for it is taken off, and it is tried again.
     * The look in which the word is changed knows the word no more: it ends here, and the next one reads it as it stands. (It
     * had gone on with the word as read before, taken the screen for the car's, and struck it off the record.) */
    if (own_word_looked_after(s, now)) {
        record_save();
        return;
    }
    /* The screen. It is on record from the take on; it is off the record when the phone is seen without it. */
    if (record.screen && !held_for_us(s) && course.phase != PHONE_OURS && !course.pre_noted) record.screen = 0;

    if (s->session <= 1) {
        if ((course.lent_ours || record.lent) && !keeper.stood_down) lent_put_right(s);
        if (course.phase != PHONE_IDLE) phase_is(PHONE_IDLE, "no phone");
        course.ask_is_ours = 0;
        record_save();
        return;
    }
    if (keeper.stood_down) {
        record_save();
        return;
    }
    /* The phone has the screen for this program from before (a keeper that was ended from outside, a giving back that did not
     * come off): with the large view up and everything else as a take wants it, that is where the course stands; else it is
     * given back, once a second until it has been. At every stage: the way back is not a matter of the stage. */
    if (course.phase != PHONE_OURS && record.screen && held_for_us(s) && !course.pre_noted) {
        if (keeper.stage >= 3 && keeper.large && told_ours && ring_guarded()) {
            course.noted = s->word;
            course.screen = s->screen;
            course.pictures_at = now;
            course.pictures_then = pictures;
            if (meeting) meeting->ours_count++; /* what the face decoded before is an old picture (and it has missed pictures since: it asks for a new stream) */
            phase_is(PHONE_OURS, "the phone has the screen for this program already");
        } else if (now - course.gave_at >= 1000 && now - keeper.started_at >= FACE_GONE_MS + 500) {
            /* (Not in a keeper's first seconds: until a face's count has had the time to go on, it is not known that no large
             * view is up, and a screen given back then would be asked for again a moment later.) */
            course.gave_at = now ? now : 1;
            if (give_back(s)) record.screen = 0;
        }
    } else if (course.phase == PHONE_WAITING && !record.screen && held_for_us(s) && !course.pre_noted && keeper.stage >= 3 && keeper.large &&
               told_ours && ring_guarded() && now - course.owner_since >= 1000 && now - course.word_since >= 1000) {
        /* The phone has the screen while the home screen's word is not "the phone", and it has stood so for a second, with no take
         * of this program's behind it (the phone took the screen by itself, and the car did not bring its own page up): that is
         * what a take would make. It is taken up, on record, so that it is given back like any other. */
        record.screen = 1;
        course.noted = s->word;
        course.screen = s->screen;
        course.pictures_at = now;
        course.pictures_then = pictures;
        if (meeting) meeting->ours_count++;
        phase_is(PHONE_OURS, "the phone has the screen though the car's own phone page is not in front: taken up");
    }
    record_save();
    if (keeper.stage < 3) return;

    if (s->session != 4) {
        /* While the phone connects: a mark of ours where its first report is written. When it is gone, the phone has spoken. */
        if (s->input && s->spoke != 3 && !course.marked) {
            course.spoke_then = s->spoke;
            if (put_word(s->input + INPUT_SPOKE, 3, 0, 3) >= PUT_HELD) course.marked = 1;
        }
        if (keeper.large && course.phase == PHONE_IDLE) phase_is(PHONE_CONNECTING, "the large view is up and a phone is coming");
        return;
    }

    if (pictures != course.pictures) {
        course.pictures = pictures;
        course.pictures_at = now;
    }
    /* An asking of the face's for the stream begun anew counts only when it was made while the phone drew for the program: a take
     * begins the stream anew by itself, and what was asked before it is past. */
    if (course.phase != PHONE_OURS && meeting) anew_seen = meeting->face_anew;

    switch (course.phase) {
    case PHONE_IDLE:
    case PHONE_CONNECTING:
        if (keeper.large) {
            course.tries = 0;
            phase_is(PHONE_WAITING, "the large view is up and a phone is there");
        }
        break;
    case PHONE_WAITING:
        if (!keeper.large) {
            phase_is(PHONE_IDLE, "the large view is left");
            break;
        }
        if (s->owner == 1 || s->owner == 2) {
            /* The car has borrowed the screen: its turn. From stage 7 the borrowing is looked after as one that began while the
             * phone drew for this program: its end can bring the car's own phone page up all the same. Only for a phone this
             * keeper would ask: for one that was told the car's own size, or without the guard, the car's own phone page is
             * the one place where its picture shows, and the car is left to bring it up (the tenth reading, 10-N3). */
            if (keeper.stage >= 7 && !course.pre_noted && told_ours && ring_guarded()) phase_is(PHONE_LENT, "the car has borrowed the screen");
            break;
        }
        if (keeper.stage >= 7 && s->owner == 3 && s->word == PHONE_SAYS_THE_PHONE && !course.pre_noted && told_ours && ring_guarded() &&
            course.large_since && now - course.large_since >= NOT_THE_PAGE_MS && now - course.word_since >= NOT_THE_PAGE_MS) {
            /* The phone has the screen under the home screen's "the phone", and this program's large view has stood for three
             * seconds: not the car's own page (above). With the word taken off, the phone is seen to have the screen for this
             * program, and the course takes it up (the top of this function). */
            not_the_cars_page();
            break;
        }
        if (course.pre_noted || held_for_us(s)) break; /* a giving back is not through yet */
        if (now - course.connected_at < 1000) break;
        if (course.marked && s->spoke == 3 && now - course.connected_at < 5000) break; /* the phone has not spoken yet */
        if (course.tries >= 3) {
            if (now - course.tried_at >= 20000) course.tries = 0;
            break;
        }
        if (course.tries && now - course.tried_at < 1000) break;
        /* Not within a second and a half of a giving back, whoever asked for it (the large view left and come again, the face's
         * asking for a new stream, a screen given back for want of pictures): the phone's own report of "the car has the screen"
         * comes after the phone program has acted on "other". A take that wrote "the phone has the screen" before that report
         * would have the report undo it, and the phone's next report would then bring the car's own phone page up. */
        if (course.gave_at && now - course.gave_at < 1500) break;
        /* The same after the car has taken the screen by itself, or a borrowing has ended (the camera, a pop-up): the owner word
         * has to have stood for a second and a half. It is the same report of the phone's that could cross the take. */
        if (now - course.owner_since < 1500) break;
        /* Only a phone that was told the large size, and only with the guard in place. A phone that was told the car's own size
         * draws pictures the car's player takes: the phone program then asks the home screen to set the car's own view up for
         * them, whatever is in front. And without the guard a large picture would reach that player. */
        if (!told_ours || !ring_guarded()) {
            if (!course.not_asked_said) {
                course.not_asked_said = 1;
                if (!ring_guarded())
                    log_line("phone: the video ring is not guarded: the screen is not asked for");
                else
                    log_line("phone: the phone that is there was told %u by %u, not the large size: the screen is not asked for until it has "
                             "been plugged in anew", keeper.status.told_width, keeper.status.told_height);
            }
            break;
        }
        if (calls.open != 1 && !calls_open()) break;
        /* Only under a word of the home screen's that is not "the phone". With "the phone" noted the car's own phone page is in
         * front as far as the car knows, and the screen is the car's own business. It is also what tells a screen that is out
         * for this program from the car's own (held_for_us): this program never takes under that word and never leaves it noted. */
        if ((s->word == PHONE_SAYS_MEDIA || s->word == PHONE_SAYS_OTHER) && now - course.word_since >= 500) take(s);
        break;
    case PHONE_OURS:
        if (keeper.stage >= 7 && s->owner == 3 && s->word == PHONE_SAYS_THE_PHONE && !course.pre_noted) {
            /* From stage 7 the home screen's "the phone" is not taken for the car's own page while this program's large view
             * stands (not_the_cars_page, above). A view that is left is seen to below, as for the car's own page: nothing is
             * given back under that word. While the view stands the phone goes on drawing for it, and after three seconds the
             * word is taken off. */
            if (!keeper.large) course.phone_said = 0;
            else if (!course.phone_said) course.phone_said = now | 1u;
            else if (now - course.phone_said >= NOT_THE_PAGE_MS) not_the_cars_page();
        } else if (s->word == PHONE_SAYS_THE_PHONE && !course.pre_noted) {
            /* The home screen has said "the phone": the car's own phone page is in front. The phone has the screen, and from here
             * on it has it for the car: nothing is given back, or that page would stand without its picture. */
            record.screen = 0;
            record_save();
            if (keeper.stage >= 6 && record.areas) areas_set(s, 0); /* only what is on record is put back (the ninth reading, 9-N5) */
            phase_is(PHONE_IDLE, "the home screen says the car's own phone page is in front: the screen is the car's");
            break;
        }
        if (!keeper.large) {
            /* Not in the first third of a second: when the driver goes from the large view to the car's own phone page, the
             * face's word comes at once and the home screen's "phone" a moment later, and that word is to be seen first (above). */
            if (course.small_since && now - course.small_since < 300) break;
            /* Nor within a second and a half of the take (give_back says why): waited out here, where the phase says what is true. */
            if (s->owner == 3 && course.took_at && now - course.took_at < 1500) break;
            if (give_back(s)) record.screen = 0;
            if (keeper.stage >= 6 && record.areas) areas_set(s, 0); /* only what is on record is put back (the ninth reading, 9-N5) */
            phase_is(PHONE_IDLE, "the large view is left");
            break;
        }
        if (s->owner == 1 || s->owner == 2) {
            /* The car has borrowed the screen (the camera, a call's own view): the phone program did that on the home screen's
             * word, and ends it on the home screen's next. Up to stage 6 nothing is written for it, and the keeper waits; from
             * stage 7 the borrowing is looked after (lent_looked_after). */
            phase_is(PHONE_LENT, "the car has borrowed the screen");
            break;
        }
        if (s->owner != 3) {
            course.tries = 0;
            phase_is(PHONE_WAITING, "the car has taken the screen");
            break;
        }
        /* The home screen said a word that left the phone its screen: its own, and kept. (Not this program's own "phone", noted
         * for a giving back that has not been acted on.) */
        if (s->word != course.noted && !course.pre_noted && s->word != PHONE_SAYS_THE_PHONE) course.noted = s->word;
        if (s->word != PHONE_SAYS_THE_PHONE) course.phone_said = 0;
        if (!told_ours) {
            /* The pictures are not of the large size after all: the car's own player takes them. The screen is the car's to ask for. */
            if (give_back(s)) record.screen = 0;
            phase_is(PHONE_WAITING, "the phone's pictures are not of the large size");
            break;
        }
        if (pictures == course.pictures_then && now - course.pictures_at >= 12000) {
            /* Not one picture since the phone was asked: the take did not bring a stream. (A stream that has begun and then stands
             * still is a screen on which nothing moves: that is no ground to give it back.) */
            if (give_back(s)) record.screen = 0;
            course.tried_at = now;
            phase_is(PHONE_WAITING, "not one picture has come in twelve seconds since the phone was asked");
            break;
        }
        if (course.tries && now - course.tried_at >= 20000 && now - course.pictures_at < 1000) course.tries = 0; /* it holds: the tries are given anew */
        if (meeting && meeting->face_anew != anew_seen && (!anew_at || now - anew_at >= 5000) &&
            !(course.took_at && now - course.took_at < 1500)) { /* (not within a second and a half of a take: it waits that out) */
            /* The face cannot go on from what comes (its decoder was let go, did not take a picture, or lost one): the screen is
             * given back and, a second and a half later, asked for again, after which the phone begins with its parameter sets
             * and a picture that stands alone. Tried not more often than every five seconds; the asking counts as answered only
             * when the screen was given back for it, and stands until then. */
            anew_at = now ? now : 1;
            if (give_back(s)) {
                record.screen = 0;
                anew_seen = meeting->face_anew;
            }
            if (!record.screen || course.pre_noted) {
                /* Given back, or "other" said and not acted on yet (looked after at the head of every look: the screen stays on
                 * record meanwhile, and is given back again if the word never comes). Either way this phase is over, as after
                 * every other giving back. */
                course.tries = 0;
                course.tried_at = now;
                phase_is(PHONE_WAITING, "the face asked for the stream to be begun anew");
                break;
            }
            /* Nothing was said (the queue was not free, or a word of the home screen's stood in line): the phone draws for the
             * program as before, and the asking stands for the next try, five seconds on. */
        }
        if (keeper.stage >= 6 && areas_set(s, 1)) {
            /* Only while both areas are this program's own: with the car's own area standing, a touch would reach the phone some
             * hundreds of rows from where the finger is. */
            if (s->input) put_word(s->input + INPUT_WANTED, 1, 0, 1);
            presses_looked_after(s, now);
        } else if (keeper.stage >= 6) {
            /* No press is handed on at this look. What the phone program keeps and the face counts meanwhile is old when the
             * handing on begins again: without this, the first look after such a stretch took a press that was made in it for
             * a new one, and the phone acted on an old tap (the ninth reading, 9-U1). */
            course.fresh = 1;
        }
        break;
    case PHONE_LENT:
        if (!keeper.large) {
            lent_put_right(s);
            phase_is(PHONE_IDLE, "the large view is left");
            break;
        }
        if (s->owner != 1 && s->owner != 2) {
            lent_put_right(s); /* (ended by a word of the home screen's own, or by this program's "other": then nothing stands) */
            course.tries = 0;
            phase_is(PHONE_WAITING, "the car is done with the screen");
            break;
        }
        if (keeper.stage >= 7) lent_looked_after(s, now);
        break;
    }
}

/* ---- the keeper's thread, and what the face is given ---- */

static void status_from(const Seen *s)
{
    PhoneStatus *out = &keeper.status;
    out->stage = keeper.stage;
    out->build = hand.proven;
    out->sum = hand.sum;
    out->stood_down = keeper.stood_down;
    out->phase = course.phase;
    if (s) {
        out->session = s->session;
        out->word = s->word;
        out->owner = s->owner;
    }
    ring_counts(&out->pictures, &out->keys, &out->lost, &out->width, &out->height, NULL, &out->hidden);
    /* 0: the ring is not open. 1: it is open, for reading. 2: it is open and guarded (from stage 2; the picture says when it is not). */
    out->ring = !ring_is_open() ? 0u : keeper.stage >= 2 && ring_guarded() ? 2u : 1u;
    if (meeting_open()) {
        meeting->status = *out;
        meeting->ours_now = course.phase == PHONE_OURS ? 1u : 0u; /* (a take in the making has it at 1 already: take) */
        meeting->keeper_count++;
    }
}

/* Everything back, as far as it can be put back now. 1 when nothing is left on record. */
static int everything_back(void)
{
    Seen s;
    u32 tries, since = os_ticks() - course.took_at;
    /* The phone program may have been let go of (its places could not be read for a while): asked for once more. */
    if (!hand.handle && hand_open() == HAND_OPEN && !hand.proven) hand_prove();
    /* Not within a second and a half of a take (give_back says why): a way back that comes right behind one waits that time out,
     * and looks after the wait. (The clock is read once: of two readings the later can lie past the time, and what is left of
     * the wait would be a number below nought, which is a wait of weeks.) */
    if (course.took_at && since < 1500 && hand.proven == 1) os_sleep(1500 - since);
    if (hand.proven != 1 || !look(&s)) return nothing_on_record();
    keeper.back = 1;
    if (course.ask_is_ours) put_byte(PHONE_ASK_THE_PHONE, 0);
    course.ask_is_ours = 0;
    if (course.lent_ours || record.lent) {
        /* What stands for a borrowing, first: asked up to five times, half a second apart, when a word that has to be said for
         * it could not be said. What is left then stays on record for the next way back. */
        for (tries = 0; tries < 5 && !lent_put_right(&s); tries++) {
            os_sleep(500);
            if (!look(&s)) break;
        }
        if (!look(&s)) {
            record_save();
            keeper.back = 0;
            course.phase = PHONE_IDLE;
            return nothing_on_record();
        }
    }
    if (held_for_us(&s) && (record.screen || course.phase == PHONE_OURS)) {
        int seen = 1;
        /* Asked up to five times, half a second apart, when nothing could be said (the queue not free, a word of the home
         * screen's in line, the places not read under the lock): at an end nobody looks again. Every asking after the first
         * looks anew before it. A word that was said is not said twice here, and an own word that stands noted from before
         * ends the asking after its first try (it is waited out by own_word_not_left, and the screen stays on record). */
        for (tries = 0; tries < 5; tries++) {
            int given;
            if (tries) {
                os_sleep(500);
                seen = look(&s);
                if (!seen) break;              /* its places cannot be read: the record stands as it is */
                if (!held_for_us(&s)) {        /* the phone is seen without the screen */
                    record.screen = 0;
                    break;
                }
            }
            given = give_back(&s);
            record.screen = given ? 0 : 1;
            if (given || course.pre_noted) break;
        }
        /* What follows goes by a look made after the giving back. Nothing of a look that failed is used (it holds a part of what
         * it read and nought for the rest): what is on record then stays there for the next way back. */
        if (!seen || !look(&s)) {
            record_save();
            keeper.back = 0;
            course.phase = PHONE_IDLE;
            return nothing_on_record();
        }
    } else if (!held_for_us(&s) && !course.pre_noted) {
        record.screen = 0;
    }
    /* The mark where the phone's first report is written, if the phone has not spoken since it was put there. */
    if (course.marked && s.input && s.spoke == 3 && course.spoke_then != 3) put_word_over(s.input + INPUT_SPOKE, course.spoke_then, 3);
    course.marked = 0;
    if (record.areas) areas_set(&s, 0);
    if (record.size) size_set(&s, 0);
    record_save();
    keeper.back = 0;
    course.phase = PHONE_IDLE;
    return nothing_on_record();
}

static u32 keeper_run(void *unused)
{
    static Seen s;
    u32 now, opened_at = 0, ring_at = 0, missed = 0, known = 0, face_count = 0, face_at = 0, rest_ms = 0, rest_from = 0, waited;
    HANDLE alone = NULL;
    (void)unused;
    log_line("phone: the keeper begins; the stick allows stage %u", keeper.stage);
    /* Rule 8. The lock is this thread's from here to its end; one that a copy of the program left when it died is taken over. */
    if (os.CreateMutexW && os.WaitForSingleObject && os.ReleaseMutex) {
        u32 got = WAIT_TIMED_OUT;
        alone = os.CreateMutexW(NULL, 0, ONE_KEEPER);
        if (alone) got = os.WaitForSingleObject(alone, 0);
        if (got != WAIT_GOT && got != WAIT_GOT_FROM_THE_DEAD) {
            log_line("phone: another copy of this program keeps the phone picture already: this one does not, and ends");
            if (alone && os.CloseHandle) os.CloseHandle(alone);
            keeper.running = 0;
            return 0;
        }
    }
    /* A face that is no more may have left its last word in the meeting place: its count is taken as it stands, and the large
     * view counts as up only once the count has gone on since. */
    if (meeting_open()) {
        face_count = meeting->face_count;
        anew_seen = meeting->face_anew; /* what a face asked of a keeper before this one is past */
    }
    keeper.large = 0;
    keeper.started_at = os_ticks();
    keeper.began = 1;
    while (!keeper.stop) {
        int opened;
        now = os_ticks();
        refusals_said();
        if (rest_ms && now - rest_from < rest_ms) { /* its places could not be read: left alone for a while */
            status_from(NULL);
            os_sleep(250);
            continue;
        }
        if (!hand.handle || now - opened_at >= 2000) {
            opened_at = now;
            opened = hand_open();
            if (opened != HAND_OPEN) {
                if (opened == HAND_NONE && known) {
                    /* The phone program is gone: nothing of it is held on to, so that a new one meets nothing of the old. */
                    ring_guard_stop();
                    ring_read_stop();
                    ring_close();
                    calls_close();
                    memset(&course, 0, sizeof course);
                    known = 0;
                }
                status_from(NULL);
                os_sleep(250);
                continue;
            }
        }
        if (hand.id != known) {
            /* Another phone program than the one before (it started anew): nothing of the old one holds for it. */
            ring_guard_stop();
            ring_read_stop();
            ring_close();
            calls_close();
            memset(&course, 0, sizeof course);
            if (record_known && record.program != hand.id) memset(&record, 0, sizeof record);
            known = hand.id;
        }
        if (!hand.proven) hand_prove();
        if (hand.proven != 1) {
            status_from(NULL);
            os_sleep(1000);
            continue;
        }
        if (calls.owed && settle(NULL, NULL)) {
            record.call = 0;
            record_save();
        }
        /* The queue is opened as soon as the phone program is known when anything may need a call: from stage 3, or when the
         * record of an earlier life says a call was open or the phone had the screen. A call that an earlier life left standing
         * is closed: the phone program acts on nothing while it waits for that. */
        if ((keeper.stage >= 3 || record.call || record.screen) && !keeper.stood_down && calls.open != 1 && calls_open()) {
            if (record.call && !calls.owed) {
                record.call = 0;
                record_save();
            }
        }
        if (!look(&s)) {
            if (++missed >= 50) {
                /* Not what this file knows of the program, or the program is going: let go, and looked at again after a rest that
                 * grows from four seconds to a minute. */
                rest_ms = rest_ms ? (rest_ms < 32000 ? rest_ms * 2 : 60000) : 4000;
                rest_from = now;
                log_line("phone: its places could not be read for two seconds: looked at again in %u s", rest_ms / 1000);
                hand_close("its places could not be read");
                missed = 0;
            }
            os_sleep(40);
            continue;
        }
        missed = 0;
        rest_ms = 0;
        if (now - ring_at >= 2000 && (!ring_is_open() || (keeper.stage >= 2 && !ring_guarded()))) {
            ring_at = now ? now : 1;
            /* Rule 4: found in the phone program's memory first, by its size and its mark; only then opened by its name. The guard
             * goes on after standing down: it keeps a phone that was told the large size from the car's player, and what it writes
             * is in the ring, which nothing that made the part stand down says anything about. */
            if (ring_is_open() || (shared_piece((RING_WHOLE + PAGE - 1) & ~(PAGE - 1), is_the_ring) && ring_open(keeper.stage >= 2))) {
                ring_read_start();
                if (keeper.stage >= 2) ring_guard_start();
            }
        }
        /* The face: its large view is up as long as it says so and its count goes on. */
        if (meeting_open()) {
            if (meeting->face_count != face_count) {
                face_count = meeting->face_count;
                face_at = now ? now : 1;
            }
            keeper.large = meeting->face_large && face_at && now - face_at < FACE_GONE_MS;
        }
        follow(&s, now);
        if (keeper.stood_down && !keeper.withdrawn) {
            /* Rule 3: stood down. What this program has written into the phone program is put back wherever the place still holds
             * exactly that, and nothing more is written into it by this start. The reading and the guard go on. */
            keeper.withdrawn = 1;
            refusals_said();
            log_line("phone: stood down: the way back is made now, %s",
                     everything_back() ? "and everything is put back" : "and something is left on record that could not be put back");
        }
        status_from(&s);
        os_sleep(course.phase >= PHONE_WAITING || (s.session >= 2 && s.session <= 3) ? 40 : 250);
    }
    keeper.ending = 1;
    /* A call that is owed is closed before anything else, for three seconds at most; one that is still open then stays on record. */
    for (waited = os_ticks(); calls.owed && os_ticks() - waited < 3000;) { /* by the clock: settle can wait a second for the queue's lock */
        if (settle(NULL, NULL)) break;
        os_sleep(10);
    }
    /* (Only with the queue open: a call that an earlier life left, in a queue this keeper could never open, has not been closed.) */
    if (!calls.owed && record.call && calls.open == 1) {
        record.call = 0;
        record_save();
    }
    {
        /* The way back first, with the guard still in place: until the screen has been given back the phone draws large pictures.
         * Then the guard stays until the stream has stood still for a moment (the last pictures of a stream that is taken down are
         * large too), a second and a half at most. Then what was counted, with the way back's own call in it; then the last word. */
        u32 pictures = 0, keys = 0, lost = 0, width = 0, height = 0, hidden = 0, last_at = 0;
        int back = everything_back();
        if (course.pre_noted) {
            /* The giving back's "other" had not been acted on: this program's own "phone" is not left noted behind the keeper. */
            own_word_not_left();
            back = nothing_on_record();
        }
        for (waited = 0; waited < 1500; waited += 50) {
            ring_counts(NULL, NULL, NULL, NULL, NULL, &last_at, NULL);
            if (!last_at || os_ticks() - last_at >= 300) break;
            os_sleep(50);
        }
        ring_guard_stop();
        ring_read_stop();
        ring_counts(&pictures, &keys, &lost, &width, &height, NULL, &hidden);
        log_line("phone: counted since the last phone came: %u pictures read, %u by %u (%u that need none before them; begun anew %u times); the "
                 "ring declared empty %u times", pictures, width, height, keys, lost, hidden);
        log_line("phone: counted since the keeper began: %u calls made, %u of them not answered as done; %u presses handed to the face, %u let go; "
                 "the face gave the notice of %u, and the car's library answered the last with %u", keeper.status.calls, keeper.status.calls_failed,
                 presses.given, presses.missed, meeting ? meeting->noticed_count : 0, meeting ? meeting->noticed_answer : 0);
        /* (Said quietly: the made-up car's player says LARGE when it is handed a large picture, and the tests look for that word.) */
        if (keeper.stage >= 2 && keeper.status.session >= 2 && keeper.status.told_width == six_ours[0] && keeper.status.told_height == six_ours[1])
            log_line("phone: a phone that was told the large size is still there: nothing keeps its pictures from the car's own player from "
                     "here on, until its cable has been out or a keeper begins");
        log_line("phone: the keeper ends: %s", back ? "everything is put back" : "something is left on record for the next way back");
    }
    ring_close();
    calls_close();
    status_from(NULL);
    /* A face goes on hearing this keeper's last word for a moment: it says that no keeper is at work (the stage nought), not
     * that a keeper at its stage has lost the ring. */
    keeper.status.stage = 0;
    if (meeting) meeting->status.stage = 0;
    if (alone) {
        os.ReleaseMutex(alone);
        if (os.CloseHandle) os.CloseHandle(alone);
    }
    keeper.running = 0;
    return 0;
}

int phone_start(u32 stage)
{
    static ThreadStart start = {keeper_run, NULL};
    if (keeper.running || !stage) return keeper.running;
    memset(&course, 0, sizeof course);
    memset(&presses, 0, sizeof presses);
    memset(&keeper.status, 0, sizeof keeper.status); /* a keeper that begins knows nothing of what the one before it took for true */
    keeper.stage = stage;
    keeper.stop = 0;
    keeper.ending = 0;
    keeper.began = 0;
    keeper.running = 1;
    record_load();
    if (!os_thread(&start)) {
        keeper.running = 0;
        log_line("phone: the keeper's thread could not be started");
    } else {
        /* Until it has the lock of rule 8, or has ended for want of it. */
        u32 waited;
        for (waited = 0; keeper.running && !keeper.began && waited < 2000; waited += 10) os_sleep(10);
    }
    return keeper.running;
}

int phone_running(void)
{
    return keeper.running;
}

int phone_on_record(void)
{
    return (record.size != 0) + (record.areas != 0) + (record.call != 0) + (record.screen != 0) + (record.lent != 0);
}

/* The keeper is told to end, and waited for: its end gives the screen back and puts everything back, which can take the time of
 * a call that is in flight and of the giving back after it. 1 when it has ended. A keeper that has not ended in that time is
 * still at work: nothing else of this file may be run beside it. */
#define END_WAIT_MS 25000u
int phone_end(void)
{
    u32 waited;
    if (!keeper.running) return 1;
    keeper.stop = 1;
    for (waited = 0; keeper.running && waited < END_WAIT_MS; waited += 20) os_sleep(20);
    if (keeper.running) log_line("phone: the keeper's thread did not end within %u s", END_WAIT_MS / 1000);
    return !keeper.running;
}

/* What the plan's line "restore" does when no keeper runs: what an earlier life of the program, or a keeper that could not put
 * everything back at its end, left on record is put back. (A keeper that begins does the same in its own course: follow.)
 * 1 when nothing is left on record. Never beside a keeper: it takes the lock of rule 8 for as long as it works. */
int phone_way_back(void)
{
    Seen s;
    HANDLE alone = NULL;
    int standing = 0, opened, done = 0;
    if (keeper.running) return 0;
    if (!record_load() || nothing_on_record()) return 1;
    if (os.CreateMutexW && os.WaitForSingleObject && os.ReleaseMutex) {
        u32 got = WAIT_TIMED_OUT;
        alone = os.CreateMutexW(NULL, 0, ONE_KEEPER);
        if (alone) got = os.WaitForSingleObject(alone, 0);
        if (got != WAIT_GOT && got != WAIT_GOT_FROM_THE_DEAD) {
            log_line("phone: something is on record, and another copy of this program keeps the phone picture: the way back is that copy's to make");
            if (alone && os.CloseHandle) os.CloseHandle(alone);
            return 0;
        }
    }
    log_line("phone: on record from before: the size %d, the areas for touches %d, a call open %d, the screen %d, a borrowing %u, for the phone "
             "program %08x", record.size, record.areas, record.call, record.screen, record.lent, record.program);
    opened = hand_open();
    if (opened == HAND_UNKNOWN) {
        log_line("phone: whether that phone program still runs could not be told: the record stands, and the way back is asked for again");
    } else if (opened == HAND_NONE || hand.id != record.program) {
        /* Another phone program than the one written into: it started anew, and with it everything is as the car made it. */
        log_line("phone: that phone program is gone: what was changed in it went with it");
        memset(&record, 0, sizeof record);
        record_save();
        done = 1;
    } else {
        if (!hand.proven) hand_prove();
        if (hand.proven == 1 && (!(record.call || record.screen) || calls_open() || !record.call)) {
            if (record.call && calls.open == 1) {
                /* A call was open when the program ended: the phone program may be standing and waiting. The caller's last part is done for it. */
                u32 waited;
                /* An entry of this program's shape stood in the queue: found, and closed, by the opening itself (calls_open), or still there. */
                standing = calls.found_standing || (calls.queue[Q_STATE] != STATE_FREE && calls.queue[Q_DATA] == 0);
                calls.owed = 1;
                for (waited = os_ticks(); os_ticks() - waited < 3000 && !settle(NULL, NULL);) os_sleep(5); /* by the clock */
                if (calls.owed) {
                    log_line("phone: the open call could not be closed yet: the phone program is still at it");
                } else {
                    record.call = 0;
                    record_save();
                    log_line("phone: the open call is closed: the phone program is not left waiting%s", standing ? " (it stood in the queue)" : "");
                }
            }
            if (!calls.owed && look(&s)) {
                keeper.ending = 1;
                keeper.stage = KEEPER_STAGES; /* the way back may do whatever a stage did */
                course.ask_is_ours = 0;
                if (course.pre_noted && s.word == PHONE_SAYS_THE_PHONE) {
                    /* A keeper of this life ended with its own "phone" noted and could not take it off (the word could be
                     * neither read nor written through its whole end): it is this program's own still, and the home screen's
                     * own word is the one that keeper knew. Nothing is noted anew. */
                } else {
                    course.pre_noted = 0;
                    course.noted = s.word;
                    /* A call of this program's that still stood in the queue with "the phone" noted: the word is this program's
                     * own, and what the home screen said last is not known. */
                    if (standing && s.word == PHONE_SAYS_THE_PHONE) {
                        course.pre_noted = os_ticks() | 1u;
                        course.noted = PHONE_SAYS_OTHER;
                    }
                }
                done = everything_back();
                if (course.pre_noted) {
                    own_word_not_left();
                    done = nothing_on_record();
                }
            }
        }
        calls_close();
    }
    if (alone) {
        os.ReleaseMutex(alone);
        if (os.CloseHandle) os.CloseHandle(alone);
    }
    return done;
}
#endif
