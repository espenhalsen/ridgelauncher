/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The second keeper: what the program does to the car's phone program so that the phone is told of a second screen, the one
 * for the driver display, and its picture for that screen is taken in (from version 0.9).
 *
 * The design is docs/plans/2026-12-29-version-0.9-design.md. The method is the published one for this head unit: instructions
 * of our own run inside the phone program, entered through three pointers of the phone link's library (the design says what
 * is taken from there; the code here is ours). The instructions themselves are src/inside ("the piece"); this file is the
 * part outside, which places the piece, leads the pointers to it, says how far it may go, reads what it leaves, and makes
 * the way back. It writes, so the rules it writes under stand here. They were lifted for this by the owner's decision D-105.
 *
 * THE RULES
 *
 *  1. THE STICK'S WORD. The second keeper is begun by a line of a plan on the stick, "second N", and by nothing else; the
 *     line is carried out only when the stick holds RIDGE\write.txt, as every line that changes something (copy.c). N is the
 *     highest step allowed, from 1 to 5 (second.h). "second off", "restore" and the end of the plan end it, with the way back.
 *
 *  2. ONLY THE ONE BUILD OF THE PHONE PROGRAM AND THE ONE LIBRARY. Before anything is written: the code of the phone program
 *     has the checksum the places are known for (phone.c, rule 2); the phone link's library has the size known, the phone
 *     program's own word leads into it where it should, and EVERY STRETCH OF IT THE PIECE RESTS ON stands as it was read: how
 *     the two functions open whose stack the piece reads from, the three places it is called from and the two it compares
 *     return addresses with, the start of every routine it calls, the three tables it makes objects with, and every name of
 *     the library it uses as a key. Each has a checksum in the table below, made at the desk from our own copy. The functions
 *     of the network are the ones the library itself imports, read from its own slots, and each has to lie in the system's
 *     network library; the system's own four have to lie in the system library and hold the same instructions in the phone
 *     program as in this one. One thing that differs: nothing is written, and the log says which.
 *
 *  3. MEMORY IS SET ASIDE IN THE PHONE PROGRAM ONCE, AND NEVER GIVEN BACK. One block for the piece, its table, the room for
 *     one message and the ring. A thread of the phone program may be inside it at any moment, so it stays until the unit
 *     starts anew; with the switch at nought it passes everything on. Its place goes on record before a byte is written into
 *     it, and a later start of this program uses the same block again if it holds this program's piece, byte for byte.
 *     The piece is written whole, read back and compared, and the unit told that instructions changed, before any pointer
 *     leads to it. Nothing but this file's own block is ever written in this way.
 *
 *  4. THREE POINTERS, EACH A SINGLE WORD IN THE PHONE PROGRAM'S OWN WORKING MEMORY. Two in the object the library makes for
 *     a phone link (led by this file), one in each session (led by the piece itself, from inside). Each is written only over
 *     the library's own address and put back only over ours. They are led anew for every phone, as soon as the object is
 *     there. A pointer found holding anything else is left alone, and the part stands down.
 *
 *  5. THE SWITCH. One word of the piece's table says how far it may go; only this file raises it, a step at a time, and only
 *     when the step before has held (the design, section 5). What has held is remembered in the record, for this build of
 *     the phone program and this piece. A phone that was told of the second screen has to stay: one whose phone link ends,
 *     whose picture comes up and goes again, or whose picture is not up, within twenty seconds of the telling, counts
 *     against the step, and so does a phone program that ends, or a start of this program that ends out of order, in that
 *     time (the telling is on record while it is not known to have gone well). Two in a row, and the second screen is
 *     declared no more. A piece that switched itself off is on record too: no phone is told of a second screen by that piece
 *     again, in this start or a later one. ONE PHONE THAT DOES NOT STAY IS NOT COUNTED (from version 1.0): the one the driver
 *     was asked to take out. A phone that is in the cable when the car starts can be told the car's own size before the
 *     keeper of the full height is ready, and of the second screen all the same; the page then asks the driver to take it
 *     out and put it in again, and it is gone within seconds of the telling. Counted, as it was once in test T-0023, two
 *     drives in a row that begin so would end the second screen by this program's own hand. Not counted is only a phone
 *     whose link ends (or whose picture goes a moment before it), within a while of an asking that was said during that
 *     same link; a phone program that ends, and a picture that is not up with the cable still in, count as they did.
 *
 *  6. NOTHING OF THE CAR'S INSTRUCTIONS IS CHANGED, no lock of the car's is taken, and nothing of the car's is waited for.
 *
 *  7. THE RECORD (the program's data folder, two files written in turn and read back, like the keeper's): which phone program,
 *     where the block lies, that the pointers are led, WHAT WAS WRITTEN INTO EACH OF THE THREE, AND WHERE THE PIECE'S SWITCH
 *     LIES. Written before each of those writes. A block's place is never written over one whose pointers are still on
 *     record as led.
 *
 *  8. THE WAY BACK IS MADE BY WHOEVER IS LEFT, FROM THE RECORD ALONE: nought written to the switch at the place on record
 *     (in every piece of this program's, of this build or another, that makes it pass everything on), then the two pointers
 *     of the phone link and the one of its session put back, each only where it holds exactly what the record says was
 *     written. A pointer that holds neither that nor the library's own is someone else's: it is left, it is said, and the
 *     record goes on saying that pointers may be led. By this file at its end and when it stands down, by a second keeper
 *     that finds the record of another piece, and by the plan's line "restore". The full screen of version 0.8 depends on
 *     none of it.
 *
 *  9. ONE AT A TIME: a lock of this program's own, as the keeper's rule 8. */
#include "jobs.h"
#include "phone.h"
#include "second.h"
#include "inside/piece.h"

#if RIDGE_CE
#include "piece.image.inc"

#define PAGE 4096u
#define ACCESS_TO_KEEP 0x0438u    /* ask, read, write, and set memory aside */
#define FOLLOWED_FROM 0x00100000u /* a pointer of the phone program's is followed only to above this */
#define FOLLOWED_TO 0x40000000u   /* and to below this, where libraries begin */
#define ONE_SECOND L"RIDGE_SECOND_LOCK_1" /* rule 9. A name of its own: there are systems that keep one list of names for locks and shared memory */
#define ASIDE_TO_RUN 0x40u        /* memory that may be read, written and run */

/* ---- rule 3: the block ---- */
#define BLOCK_SETTINGS 0x010000u /* behind the piece and its table: the stream's last settings record */
#define BLOCK_SETTINGS_ROOM 0x010000u
#define BLOCK_MESSAGE 0x020000u  /* the room for one message */
#define BLOCK_MESSAGE_ROOM 0x080000u
#define BLOCK_RING 0x0A0000u     /* the ring of clear messages */
#define BLOCK_RING_ROOM 0x100000u
#define BLOCK_BYTES 0x1A0000u
_Static_assert(PIECE_IMAGE_BYTES <= BLOCK_SETTINGS, "the piece and its table fit in front of the settings");
_Static_assert(PIECE_IMAGE_TABLE + sizeof(PieceTable) <= PIECE_IMAGE_BYTES, "the table lies inside the piece");

/* ---- rule 2: the library, by its places (each less the library's base) ---- */
#define LIBRARY_SIZE 0xAD000u
#define LIBRARY_SLOT_LEADS 0x730E8u /* how far into it the function lies whose address PHONE_LIBRARY_SLOT holds */
enum {
    AT_ORIGINAL_PROPERTY = 0x74540, AT_ORIGINAL_SESSION = 0x7956C, AT_ORIGINAL_SETUP = 0x74E2C,
    AT_RETURN_PROPERTY = 0x01720, AT_RETURN_LAST = 0x07594, AT_RETURN_SETUP = 0x1622C, AT_RETURN_SETUP_CALLER = 0x08080,
    AT_DICT_NEW = 0x1CA60, AT_DICT_SET = 0x1CAF8, AT_DICT_SET_NUMBER = 0x2762C, AT_DICT_GET = 0x26160, AT_DICT_GET_NUMBER = 0x26118,
    AT_LIST_NEW = 0x1C6D0, AT_LIST_APPEND = 0x1C768, AT_LIST_COUNT = 0x1C720, AT_LIST_AT = 0x25D54,
    AT_KIND_DICT = 0x1CA5C, AT_KIND_LIST = 0x1C614, AT_KIND_OF = 0x1C5BC, AT_RELEASE = 0x1C5E4,
    AT_REPLY_ADD = 0x0BEF0, AT_SOCKET_LISTEN = 0x543E4, AT_STREAM_KEY = 0x0C248,
    AT_SECRET_BEGIN = 0x2C264, AT_SECRET_HEAD = 0x2C878, AT_SECRET_BODY = 0x2C920, AT_SECRET_CHECK = 0x2CAF0, AT_COMMAND_SEND = 0x0E470,
    AT_DICT_KEYS = 0x82E90, AT_DICT_VALUES = 0x82EA8, AT_LIST_TABLE = 0x82E68,
    AT_NET_ACCEPT = 0xA12B4, AT_NET_RECV = 0xA12D4, AT_NET_SELECT = 0xA12DC, AT_NET_CLOSE = 0xA130C, /* the library's own slots for them */
    AT_HOLD = 0x1D500, AT_LET_GO = 0x1D508, AT_EQUAL = 0x1C5E8, AT_HASH = 0x1D510 /* what the three tables hold */
};

/* Every stretch of instructions the piece rests on: where it begins, how many words of it do not move with the library (up to
 * the first word that holds an address), and their checksum (phone_code_sum). Made at the desk from our own copy of the
 * library, the file of version 280.33.12.2; the same words lay in the unit's memory in every copy of ours. */
static const struct { u32 at, words, sum; } stretches[] = {
    {0x730E8u, 32, 0x2288DDC4u}, /* the function the phone program's own word leads to (the keeper's mark) */
    {0x576B4u, 32, 0x7FEEDC57u}, /* the function that tells a phone its size (the keeper's other mark) */
    {0x010D4u, 4, 0xE2858F60u},  /* the property function: how it opens */
    {0x016F4u, 11, 0xD4DCBEB2u}, /* the call through the phone link's pointer for a single value */
    {0x07588u, 4, 0x12006723u},  /* the builder's last question */
    {0x105F4u, 7, 0x9B797671u},  /* the call through the phone link's pointer for a new session */
    {0x15C8Cu, 3, 0x9102AB97u},  /* the set-up function: how it opens */
    {0x15E84u, 7, 0x6089C130u},  /* the set-up: the request's list of streams fetched */
    {0x16044u, 1, 0x293E0263u},  /* the set-up: the reply written to the caller's variable */
    {0x1604Cu, 1, 0x2A1B3D1Fu},
    {0x16220u, 3, 0x18AC8BB9u},  /* the call through the session's pointer at a set-up's end */
    {0x08070u, 5, 0x9534A164u},  /* the set-up's one caller, and where it hands over its own variable for the reply */
    {0x132D8u, 1, 0xCCC1ADE3u},  /* where the library itself reads a session's address family */
    {0x7962Cu, 1, 0x1611A6D3u},  /* where the car's own function notes the session in the host's object for the phone link */
    {0x1C5BCu, 9, 0x7F3E68C8u},  /* the kind of an object */
    {0x1D2B4u, 16, 0x3CC74501u}, /* the kind of an object: what it reads of the thing it is handed */
    {0x1CA60u, 16, 0x7E2D1F7Bu}, /* a new dictionary */
    {0x1CAF8u, 16, 0x67FADA59u}, /* a value into a dictionary */
    {0x2762Cu, 16, 0x425FF41Eu}, /* a whole number into a dictionary */
    {0x26160u, 16, 0x5DC45CC0u}, /* what stands under a key, by kind */
    {0x26118u, 16, 0x1E7FA898u}, /* the whole number under a key */
    {0x1C6D0u, 16, 0xBE22557Eu}, /* a new list */
    {0x1C768u, 16, 0x87E5A490u}, /* appended to a list (the jump, and what lies behind it) */
    {0x1D748u, 3, 0x47B3537Au},  /* appended to a list: what the jump leads to */
    {0x1D640u, 16, 0x5918A361u}, /* appended to a list: the body */
    {0x1C720u, 16, 0x911C2C12u}, /* a list's count */
    {0x25D54u, 16, 0xF34E4FD2u}, /* the entry at a place of a list, by kind */
    {0x1CA5Cu, 1, 0x2E042AB0u},  /* the kind of a dictionary (the jump) */
    {0x1DFB8u, 2, 0xA3A839CAu},  /* the kind of a dictionary: it answers 5 */
    {0x1C614u, 1, 0x190D7BA1u},  /* the kind of a list (the jump) */
    {0x1D514u, 2, 0x23B1FDA6u},  /* the kind of a list: it answers 1 */
    {0x1C5E4u, 1, 0x380DAC6Eu},  /* let go (the jump) */
    {0x1D368u, 16, 0xBB1F1682u}, /* let go */
    {0x0BEF0u, 16, 0xCBFB1038u}, /* an entry added to a reply's streams */
    {0x543E4u, 16, 0xA9DE487Fu}, /* a listening socket */
    {0x0C248u, 16, 0xED22190Du}, /* a stream's key */
    {0x2C264u, 16, 0xCE0709D9u}, /* the secrecy: begin */
    {0x2C878u, 16, 0x13559F82u}, /* the secrecy: the head */
    {0x2C920u, 16, 0x7B6AC673u}, /* the secrecy: the body */
    {0x2CAF0u, 16, 0x5D4E8343u}, /* the secrecy: the check */
    {0x0E470u, 16, 0x156EF690u}, /* a command sent */
};

/* The library's own names the piece uses as keys: a constant text is the two words below and the text with a nought at its
 * end (the design, section 8). */
#define NAME_FIRST 0x00010756u
#define NAME_SECOND 0x7FFFFFFFu
enum {
    KEY_DISPLAYS, KEY_UUID, KEY_FEATURES, KEY_FPS, KEY_WIDE, KEY_HIGH, KEY_MM_WIDE, KEY_MM_HIGH, KEY_MORE_FEATURES, KEY_STREAMS, KEY_TYPE,
    KEY_PORT, KEY_STREAM_NUMBER, KEY_PARAMS, KEY_WHOLE_PICTURE, KEY_INPUT_DEVICE, KEY_URL, KEYS
};
static const struct { u32 at; const char *text; } keys[KEYS] = {
    {0x7E460u, "displays"},       {0x7E39Cu, "uuid"},           {0x7EC34u, "features"},           {0x82050u, "maxFPS"},
    {0x8200Cu, "widthPixels"},    {0x81FF4u, "heightPixels"},   {0x82038u, "widthPhysical"},      {0x82020u, "heightPhysical"},
    {0x7F5CCu, "extendedFeatures"}, {0x7E8F8u, "streams"},      {0x7E14Cu, "type"},               {0x81A98u, "dataPort"},
    {0x7FC48u, "streamConnectionID"}, {0x7F38Cu, "params"},     {0x811ACu, "forceKeyFrame"},      {0x82060u, "primaryInputDevice"},
    {0x80BFCu, "url"},
};

/* ---- what is declared (the design, section 10): two published ways, which differ in six things ---- */
#define SCREEN_NUMBER "52494447-4500-4000-8000-00000000d15b" /* the second screen's own number: made up, in the form such numbers have */
static const struct {
    u32 wide, high, fps, mm_wide, mm_high, features, kind, input_device, safe_x, safe_y, safe_wide, safe_high, names_in_answer;
    const char *address;
} ways[2] = {
    {640, 384, 30, 115, 69, 0, 0, 0, 96, 16, 448, 352, 1, "maps:/car/instrumentcluster?showETA=yes&maneuverLayout=topAligned"},
    {640, 480, 30, 110, 83, 10, 1, 1, 88, 42, 464, 370, 0, "maps:/car/instrumentcluster?showCompass=no&showETA=yes&showSpeedLimit=user"},
};

struct second_times second_times = {10, 20, 3000, 20000, 5000, 1000, 2000, 5000, 2000, 1000, 600, 15000};

/* ---- the hand on the phone program (this file's own: the keeper's is the keeper's thread's) ---- */

static struct {
    HANDLE handle;
    u32 id;
    int proven;   /* 0: not looked at; 1: rule 2 holds for the program's own code; -1: it does not */
    u32 sum;
    int library;  /* 0: not looked at; 1: rule 2 holds for the library and everything the piece is handed; -1: it does not */
    u32 base;     /* where the library lies */
    u32 net[4], sys[4]; /* accept, recv, select, close; thread, sleep, ticks, close: as they are called inside the phone program */
} prog;

static struct {
    u32 allowed;
    volatile int stop, running, began;
    int stood_down;  /* something was not as this file knows it, or writes were refused: nothing more is written but the way back */
    int back;        /* the way back is being made */
    u32 refused;     /* writes refused in a row */
    int down_by_refusals; /* it stood down for refused writes and nothing else: a phone program that has ended refuses every write */
    u32 block;       /* where the piece lies in the phone program; nought: not placed */
    int placed;      /* 1 placed; -1 it could not be */
    u32 level;       /* what the switch was last written to */
    int tripped_said, older_said, switch_said;
    u32 unknown_said[3]; /* what each of the three pointers held when the way back last said that it is someone else's */
    SecondStatus status;
} second;

static struct {
    u32 program;  /* the phone program the block and the pointers are in: another one has none of it */
    u32 block;    /* where the block lies in it */
    u32 piece;    /* the sum of the piece that was written there */
    u32 led;      /* the pointers may lead to the piece */
    u32 property, made, setup; /* what was written into the three, so that whoever is left can tell it from anything else */
    u32 switch_at; /* where that piece's switch lies: nought written there makes it pass everything on */
    u32 reached;  /* the highest step that has held, for the piece with the sum `held_for` */
    u32 held_for;
    u32 fails;    /* phones in a row that were told of the second screen and did not stay */
    u32 way;      /* 1 or 2: the way of declaring in use; 3: neither brought the stream */
    u32 telling;  /* a phone has been told of the second screen and is not yet known to have stayed (rule 5) */
    u32 tripped;  /* why this piece switched itself off, in this start or one before it; nought: it did not */
} record, record_saved;
static int record_known;
static u32 record_turn;

static int get(uptr at, void *out, u32 n)
{
    uptr done = 0;
    return prog.handle && os.ReadProcessMemory && os.ReadProcessMemory(prog.handle, (const void *)at, out, n, &done) && done == n;
}

static int get_word(uptr at, u32 *out)
{
    return get(at, out, 4);
}

static const wch *last_part(const wch *path)
{
    const wch *part = path;
    for (; *path; path++)
        if (*path == '\\' || *path == '/') part = path + 1;
    return part;
}

static void told_is_lost(const char *why);

static void prog_close(const char *why)
{
    told_is_lost("the phone program ended, or could not be read any more, before the phone had stayed");
    if (prog.handle && os.CloseHandle) os.CloseHandle(prog.handle);
    if (prog.handle) log_line("second: the phone program is let go: %s", why);
    memset(&prog, 0, sizeof prog);
    second.block = 0;
    second.placed = 0;
    second.level = 0;
}

enum { PROG_UNKNOWN = -1, PROG_NONE, PROG_OPEN };

static int prog_open(void)
{
    static ProcessInfo list[160];
    i32 count = process_list(list, countof(list)), i;
    u32 id = 0;
    if (count <= 0) return prog.handle ? PROG_OPEN : PROG_UNKNOWN;
    for (i = 0; i < count; i++)
        if (wstr_eq_nocase(last_part(list[i].exe), L"DiPO.exe")) id = list[i].process_id;
    if (prog.handle && prog.id == id) return PROG_OPEN;
    if (prog.handle) prog_close("it is not in the list of programs with its number any more");
    if (!id) return PROG_NONE;
    if (!os.OpenProcess) return PROG_UNKNOWN;
    prog.handle = os.OpenProcess(ACCESS_TO_KEEP, 0, id);
    if (!prog.handle) prog.handle = os.OpenProcess(0, 0, id);
    if (!prog.handle) {
        log_line("second: the phone program (%08x) could not be opened: error %u", id, os.GetLastError ? os.GetLastError() : 0);
        return PROG_UNKNOWN;
    }
    prog.id = id;
    return PROG_OPEN;
}

/* Rule 2, the phone program's own code: read once for each phone program met. */
static void prog_prove(void)
{
    u32 bytes = PHONE_CODE_TO - PHONE_CODE_FROM, at, lacks = 0;
    u8 *code = mem_get(bytes);
    if (!code) return;
    for (at = 0; at < bytes; at += PAGE)
        if (!get(PHONE_CODE_FROM + at, code + at, PAGE)) break;
    if (at < bytes) {
        log_line("second: the phone program's code could not be read at %x: nothing is written", PHONE_CODE_FROM + at);
    } else if (phone_code_is_the_build(code, bytes, &prog.sum, &lacks)) {
        prog.proven = 1;
    } else {
        prog.proven = -1;
        second.placed = -1;
        log_line("second: the phone program (%08x) is ANOTHER BUILD than the one the places are known for (checksum %08x): NOTHING IS WRITTEN to it",
                 prog.id, prog.sum);
    }
    mem_drop(code);
}

/* Memory of the phone program's own, in use and writable by it, below `to`. 1: it is. 0: the system says something else lies
 * there. -1: the system could not be asked. */
static int memory_is(uptr at, u32 bytes, uptr to)
{
    MEMORY_INFO info;
    uptr page, end = at + bytes;
    u32 kind;
    if (!bytes || (at & 3) || at < FOLLOWED_FROM || end > to || end < at) return 0;
    if (!os.VirtualQueryEx) return -1;
    for (page = at & ~(uptr)(PAGE - 1); page < end; page += PAGE) {
        memset(&info, 0, sizeof info);
        if (os.VirtualQueryEx(prog.handle, (const void *)page, &info, sizeof info) < sizeof info) return -1;
        kind = info.protection & 0xFFu;
        if (info.state != 0x1000u || (info.protection & ~0xFFu) || (kind != 0x04 && kind != 0x08 && kind != 0x40 && kind != 0x80)) return 0;
    }
    return 1;
}

/* Rule 4, the pointer: the phone program's own working memory, in use, and writable by it. */
static int own_memory(uptr at, u32 bytes)
{
    return memory_is(at, bytes, FOLLOWED_TO) == 1;
}

#define BLOCK_BELOW 0x80000000u /* a block is taken only below this (block_ready), and looked for only there */

/* ---- rule 2: the library ---- */

typedef struct {
    uptr library, network, system;
    u32 library_size, network_size, system_size;
} Libraries;

static int libraries_each(const MODULE_ENTRY *m, void *argument)
{
    Libraries *found = (Libraries *)argument;
    const wch *name = last_part(m->name);
    if (wstr_eq_nocase(name, L"DipoClient.dll")) found->library = (uptr)m->base, found->library_size = m->base_size;
    else if (wstr_eq_nocase(name, L"ws2.dll")) found->network = (uptr)m->base, found->network_size = m->base_size;
    else if (wstr_eq_nocase(name, L"coredll.dll")) found->system = (uptr)m->base, found->system_size = m->base_size;
    return 1;
}

static int library_not(const char *what, u32 at, u32 found)
{
    prog.library = -1;
    second.placed = -1;
    log_line("second: the phone link's library is NOT as this program knows it: %s (at %x: %x): NOTHING IS WRITTEN, and the second screen is "
             "left alone", what, at, found);
    return 0;
}

/* 1 when everything of rule 2 holds. Looked at once for each phone program. */
static int library_prove(void)
{
    static u8 words[32 * 4 + 8];
    Libraries found;
    u32 slot = 0, i, sum, table[6], base;
    uptr own[4];
    if (prog.library) return prog.library == 1;
    memset(&found, 0, sizeof found);
    module_list(prog.id, libraries_each, &found);
    if (!found.library) return 0; /* not loaded yet: looked for again */
    base = (u32)found.library;
    if (found.library_size != LIBRARY_SIZE) return library_not("its size", base, found.library_size);
    if (!get_word(PHONE_LIBRARY_SLOT, &slot)) return 0;
    if (slot != base + LIBRARY_SLOT_LEADS) return library_not("the phone program's own word does not lead into it where it should", PHONE_LIBRARY_SLOT, slot);
    for (i = 0; i < (u32)countof(stretches); i++) {
        if (!get(base + stretches[i].at, words, stretches[i].words * 4)) return 0;
        sum = phone_code_sum(words, stretches[i].words * 4);
        if (sum != stretches[i].sum) return library_not("a stretch of its instructions has another checksum", stretches[i].at, sum);
    }
    /* The three tables objects are made with: what each holds, counted from the library's own place. */
    if (!get(base + AT_DICT_KEYS, table, sizeof table)) return 0;
    if (table[0] || table[1] != base + AT_HOLD || table[2] != base + AT_LET_GO || table[3] || table[4] != base + AT_EQUAL || table[5] != base + AT_HASH)
        return library_not("the table for a dictionary's keys", AT_DICT_KEYS, table[5]);
    for (i = 0; i < 2; i++) {
        u32 at = i ? AT_LIST_TABLE : AT_DICT_VALUES;
        if (!get(base + at, table, sizeof table)) return 0;
        if (table[0] || table[1] != base + AT_HOLD || table[2] != base + AT_LET_GO || table[3] || table[4] != base + AT_EQUAL || table[5])
            return library_not("the table for a dictionary's values or for a list", at, table[1]);
    }
    for (i = 0; i < KEYS; i++) {
        u32 length = (u32)str_len(keys[i].text) + 1, head[2];
        if (!get(base + keys[i].at, words, 8 + length)) return 0;
        memcpy(head, words, 8);
        if (head[0] != NAME_FIRST || head[1] != NAME_SECOND || memcmp(words + 8, keys[i].text, length) != 0)
            return library_not("one of its own names does not stand where it should", keys[i].at, head[0]);
    }
    /* The network's four functions, from the library's own slots: each has to lie in the system's network library. */
    {
        static const u32 slots[4] = {AT_NET_ACCEPT, AT_NET_RECV, AT_NET_SELECT, AT_NET_CLOSE};
        for (i = 0; i < 4; i++) {
            if (!get_word(base + slots[i], &prog.net[i])) return 0;
            if (!found.network || prog.net[i] < (u32)found.network || prog.net[i] - (u32)found.network >= found.network_size)
                return library_not("a function of the network that it imports does not lie in the system's network library", slots[i], prog.net[i]);
        }
    }
    /* The system's four: where this program has them, the phone program has to have the system library too, with the same
     * instructions there. */
    memcpy(&own[0], &os.CreateThread, sizeof own[0]);
    memcpy(&own[1], &os.Sleep, sizeof own[1]);
    memcpy(&own[2], &os.GetTickCount, sizeof own[2]);
    memcpy(&own[3], &os.CloseHandle, sizeof own[3]);
    for (i = 0; i < 4; i++) {
        uptr at = own[i] & ~(uptr)1;
        if (!own[i] || !found.system || at < found.system || at - found.system >= found.system_size)
            return library_not("a function of the system does not lie in the system library as the phone program has it", i, (u32)own[i]);
        if (!get(at, words, 16)) return 0;
        if (memcmp(words, (const void *)at, 16) != 0) return library_not("a function of the system holds other instructions in the phone program", i, (u32)own[i]);
        prog.sys[i] = (u32)own[i];
    }
    prog.base = base;
    prog.library = 1;
    log_line("second: the phone link's library lies at %x and stands as this program knows it: %u stretches of instructions, 3 tables, %u names, "
             "the network's four functions and the system's four", base, (u32)countof(stretches), (u32)KEYS);
    return 1;
}

/* ---- rule 7: the record ---- */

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
    i32 n = fmt(text, cap, "ridge second 1\nturn %x\nprogram %x\nblock %x\npiece %x\nled %x\nproperty %x\nmade %x\nsetup %x\nswitch %x\n", turn,
                record.program, record.block, record.piece, record.led, record.property, record.made, record.setup, record.switch_at);
    n += fmt(text + n, cap - n, "reached %x\nfor %x\nfails %x\nway %x\ntelling %x\ntripped %x\n", record.reached, record.held_for, record.fails,
             record.way, record.telling, record.tripped);
    return n + fmt(text + n, cap - n, "sum %x\n", crc32_update(0, text, (uptr)n));
}

#define RECORD_FIRST 6 /* second.txt and second.2.txt in the program's data folder (os.c) */

/* 1 when the newest of the two files says what `record` says. Nothing that the record is to hold may be written to the phone
 * program before this has answered 1. */
static int record_save(void)
{
    static char text[440], back[440];
    HANDLE file;
    i32 n, m;
    int ok, which;
    if (record_known && memcmp(&record, &record_saved, sizeof record) == 0) return 1;
    n = record_text(text, (i32)sizeof text, record_turn + 1);
    which = RECORD_FIRST + (int)((record_turn + 1) & 1);
    file = changes_create(which);
    if (file == BAD_HANDLE) {
        log_line("second: the record cannot be written: nothing that it would hold is done");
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
        log_line("second: the record was not written whole: nothing that it would hold is done (the record before it stands)");
        return 0;
    }
    record_turn++;
    record_saved = record;
    record_known = 1;
    return 1;
}

static int record_read(int which, u32 *turn)
{
    static char text[460], again[440];
    u32 sum = 0;
    i32 n = changes_load(which, text, (i32)sizeof text), m;
    if (n <= 0 || n >= (i32)sizeof again) return 0;
    if (!record_field(text, "turn", turn) || !record_field(text, "program", &record.program) || !record_field(text, "block", &record.block) ||
        !record_field(text, "piece", &record.piece) || !record_field(text, "led", &record.led) || !record_field(text, "property", &record.property) ||
        !record_field(text, "made", &record.made) || !record_field(text, "setup", &record.setup) || !record_field(text, "switch", &record.switch_at) ||
        !record_field(text, "reached", &record.reached) || !record_field(text, "for", &record.held_for) || !record_field(text, "fails", &record.fails) ||
        !record_field(text, "way", &record.way) || !record_field(text, "telling", &record.telling) || !record_field(text, "tripped", &record.tripped) ||
        !record_field(text, "sum", &sum))
        return 0;
    m = record_text(again, (i32)sizeof again, *turn);
    return m == n && memcmp(text, again, (uptr)n) == 0;
}

static int record_load(void)
{
    u32 first = 0, second_turn = 0;
    int has_first = record_read(RECORD_FIRST + 1, &first), has_second = record_read(RECORD_FIRST, &second_turn);
    memset(&record, 0, sizeof record);
    if (has_first || has_second) {
        if (has_first && (!has_second || first > second_turn)) record_read(RECORD_FIRST + 1, &first);
        else record_read(RECORD_FIRST, &second_turn);
        record_turn = has_first && (!has_second || first > second_turn) ? first : second_turn;
        record_saved = record;
        record_known = 1;
    }
    /* What has held, held for one piece (rule 5): for another, nothing has. */
    if (record.held_for != PIECE_IMAGE_SUM || record.reached > SECOND_STEPS || record.way < 1 || record.way > 3) {
        record.reached = 0;
        record.fails = 0;
        record.way = 1;
        record.telling = 0;
        record.tripped = 0;
        record.held_for = PIECE_IMAGE_SUM;
    }
    return has_first || has_second;
}

/* ---- writing ---- */

#define REFUSALS_MOST 3u

/* Every write into the phone program goes through here. Two kinds, and no other: bytes inside this file's own block (rule 3),
 * and one whole word at a multiple of four (rule 4, checked by its caller). After standing down only the way back writes. */
static int write(uptr at, const void *values, u32 n)
{
    uptr done = 0;
    int in_block = second.block && at >= second.block && at + n <= (uptr)second.block + BLOCK_BYTES && at + n > at;
    if (prog.proven != 1 || prog.library != 1 || (second.stood_down && !second.back) || !os.WriteProcessMemory) return 0;
    if (!in_block && (n != 4 || (at & 3))) return 0;
    if (os.WriteProcessMemory(prog.handle, (void *)at, values, n, &done) && done == n) {
        second.refused = 0;
        return 1;
    }
    if (++second.refused >= REFUSALS_MOST && !second.stood_down) {
        second.stood_down = 1;
        second.down_by_refusals = 1;
        log_line("second: a write at %P was refused, the last of %u in a row (error %u): NOTHING MORE IS WRITTEN into this phone program by this "
                 "start but the way back", at, REFUSALS_MOST, os.GetLastError ? os.GetLastError() : 0);
    }
    return 0;
}

enum { PUT_FAILED = -1, PUT_UNKNOWN, PUT_HELD, PUT_WRITTEN };

/* One pointer of rule 4: written only where it holds exactly `held` now. */
static int pointer_put(uptr at, u32 value, u32 held)
{
    u32 now = 0;
    if (!own_memory(at, 4) || !get_word(at, &now)) return PUT_FAILED;
    if (now == value) return PUT_HELD;
    if (now != held) return PUT_UNKNOWN;
    if (!write(at, &value, 4)) return PUT_FAILED;
    return get_word(at, &now) && now == value ? PUT_WRITTEN : PUT_FAILED;
}

/* A word of the piece's table (in this file's own block). */
#define TABLE_AT(field) ((uptr)second.block + PIECE_IMAGE_TABLE + __builtin_offsetof(PieceTable, field))

static int table_put_at(uptr at, u32 value)
{
    return second.block && write(at, &value, 4);
}
#define table_put(field, value) table_put_at(TABLE_AT(field), (value))

static void level_is(u32 level, const char *why)
{
    if (!second.block || second.level == level) return;
    if (!table_put(level, level)) return;
    log_line("second: the piece may go to step %u from now on: %s", level, why);
    second.level = level;
}

static void stand_down(const char *what, uptr at, u32 found)
{
    if (second.stood_down) return;
    second.stood_down = 1;
    log_line("second: %s (at %P) holds %x, which this program does not know: it is left alone, and NOTHING MORE IS WRITTEN by this start but the "
             "way back", what, at, found);
}

/* ---- rule 3: the piece ---- */

static void name_is(PieceName *into, const char *text)
{
    i32 n = str_len(text);
    into->mark = PIECE_NAME_MARK;
    into->count = PIECE_NAME_COUNT;
    if (n > (i32)PIECE_TEXT - 1) n = (i32)PIECE_TEXT - 1;
    memcpy(into->text, text, (uptr)n);
    into->text[n] = 0;
}

/* The words of the declaration, by the way in use. */
static void declaration_into(PieceTable *t, u32 way)
{
    const __typeof__(ways[0]) *w = &ways[way == 2 ? 1 : 0];
    t->declare_wide = w->wide, t->declare_high = w->high, t->declare_fps = w->fps, t->declare_mm_wide = w->mm_wide, t->declare_mm_high = w->mm_high;
    t->declare_features = w->features, t->declare_kind = w->kind, t->declare_input_device = w->input_device;
    t->declare_safe_x = w->safe_x, t->declare_safe_y = w->safe_y, t->declare_safe_wide = w->safe_wide, t->declare_safe_high = w->safe_high;
    t->declare_names_in_answer = w->names_in_answer;
    name_is(&t->text_address, w->address);
}

/* The table as the piece is to find it, for a block at that place. The switch is at nought. */
static void table_fill(PieceTable *t, u32 block)
{
    u32 base = prog.base;
    memset(t, 0, sizeof *t);
    t->mark = PIECE_MARK;
    t->version = PIECE_VERSION;
    t->library = base;
    t->original_property = base + AT_ORIGINAL_PROPERTY, t->original_session = base + AT_ORIGINAL_SESSION, t->original_setup = base + AT_ORIGINAL_SETUP;
    t->return_property = base + AT_RETURN_PROPERTY, t->return_last = base + AT_RETURN_LAST, t->return_setup = base + AT_RETURN_SETUP;
    t->return_setup_caller = base + AT_RETURN_SETUP_CALLER;
    t->entry_setup = block + PIECE_IMAGE_ENTRY_SETUP, t->entry_thread = block + PIECE_IMAGE_ENTRY_THREAD;
    t->dict_new = base + AT_DICT_NEW, t->dict_keys = base + AT_DICT_KEYS, t->dict_values = base + AT_DICT_VALUES;
    t->dict_set = base + AT_DICT_SET, t->dict_set_number = base + AT_DICT_SET_NUMBER, t->dict_get = base + AT_DICT_GET;
    t->dict_get_number = base + AT_DICT_GET_NUMBER;
    t->list_new = base + AT_LIST_NEW, t->list_table = base + AT_LIST_TABLE, t->list_append = base + AT_LIST_APPEND;
    t->list_count = base + AT_LIST_COUNT, t->list_at = base + AT_LIST_AT;
    t->kind_dict = base + AT_KIND_DICT, t->kind_list = base + AT_KIND_LIST, t->kind_of = base + AT_KIND_OF, t->release = base + AT_RELEASE;
    t->reply_add = base + AT_REPLY_ADD, t->socket_listen = base + AT_SOCKET_LISTEN, t->stream_key = base + AT_STREAM_KEY;
    t->secret_begin = base + AT_SECRET_BEGIN, t->secret_head = base + AT_SECRET_HEAD, t->secret_body = base + AT_SECRET_BODY;
    t->secret_check = base + AT_SECRET_CHECK, t->command_send = base + AT_COMMAND_SEND;
    t->key_displays = base + keys[KEY_DISPLAYS].at, t->key_uuid = base + keys[KEY_UUID].at, t->key_features = base + keys[KEY_FEATURES].at;
    t->key_fps = base + keys[KEY_FPS].at, t->key_wide = base + keys[KEY_WIDE].at, t->key_high = base + keys[KEY_HIGH].at;
    t->key_mm_wide = base + keys[KEY_MM_WIDE].at, t->key_mm_high = base + keys[KEY_MM_HIGH].at;
    t->key_more_features = base + keys[KEY_MORE_FEATURES].at, t->key_streams = base + keys[KEY_STREAMS].at, t->key_type = base + keys[KEY_TYPE].at;
    t->key_port = base + keys[KEY_PORT].at, t->key_stream_number = base + keys[KEY_STREAM_NUMBER].at, t->key_params = base + keys[KEY_PARAMS].at;
    t->key_whole_picture = base + keys[KEY_WHOLE_PICTURE].at, t->key_input_device = base + keys[KEY_INPUT_DEVICE].at;
    t->key_url = base + keys[KEY_URL].at;
    t->net_accept = prog.net[0], t->net_recv = prog.net[1], t->net_select = prog.net[2], t->net_close = prog.net[3];
    t->sys_thread = prog.sys[0], t->sys_sleep = prog.sys[1], t->sys_ticks = prog.sys[2], t->sys_close = prog.sys[3];
    t->up_word_at = PHONE_SESSION; /* the phone program's own word about the phone's session: the piece sends a command only while it says "up" */
    declaration_into(t, record.way);
    name_is(&t->name_address, "initialURL");
    name_is(&t->name_areas, "viewAreas");
    name_is(&t->name_first_area, "initialViewArea");
    name_is(&t->name_safe, "safeArea");
    name_is(&t->name_origin_x, "originXPixels");
    name_is(&t->name_origin_y, "originYPixels");
    name_is(&t->name_enabled, "enabledFeatures");
    name_is(&t->name_second_screen, "altScreen");
    name_is(&t->name_show, "showUI");
    name_is(&t->text_number, SCREEN_NUMBER);
    t->message_at = block + BLOCK_MESSAGE, t->message_room = BLOCK_MESSAGE_ROOM;
    t->ring_at = block + BLOCK_RING, t->ring_room = BLOCK_RING_ROOM;
    t->settings_at = block + BLOCK_SETTINGS, t->settings_room = BLOCK_SETTINGS_ROOM;
    t->alive_ms = second_times.alone; /* the piece's rule 6 */
    t->alive_at = os_ticks();
}

/* The piece as it is to lie at that place: its bytes, each word that holds an address moved to where the block is, and
 * the table filled. NULL when there is no memory for it. */
static u8 *piece_for(u32 block)
{
    static PieceTable table; /* (not on the stack: the unit grows a stack a page at a time) */
    u8 *image = mem_get(PIECE_IMAGE_BYTES);
    u32 i, word;
    if (!image) return NULL;
    memcpy(image, piece_image, PIECE_IMAGE_HELD);
    for (i = 0; i < PIECE_IMAGE_MOVES; i++) {
        memcpy(&word, image + piece_image_moves[i], 4);
        word += block - PIECE_IMAGE_LINKED_AT;
        memcpy(image + piece_image_moves[i], &word, 4);
    }
    table_fill(&table, block);
    memcpy(image + PIECE_IMAGE_TABLE, &table, sizeof table);
    return image;
}

/* Does that block hold this program's piece for this phone program: the instructions byte for byte, and the table's words
 * that never change? 1: it does. 0: it does not. -1: it could not be read now, and nothing is known. */
static int block_is_ours(u32 block)
{
    static PieceTable now;
    u8 *image = piece_for(block), *there = mem_get(PIECE_IMAGE_TABLE + PAGE);
    u32 at;
    int is = -1, memory;
    if (image && there) {
        memory = memory_is(block, BLOCK_BYTES, BLOCK_BELOW);
        if (!memory) is = 0; /* not memory as this program sets it aside */
        if (memory == 1) {
            for (at = 0; at < PIECE_IMAGE_TABLE; at += PAGE)
                if (!get((uptr)block + at, there + at, PAGE)) break;
            if (at >= PIECE_IMAGE_TABLE && get((uptr)block + PIECE_IMAGE_TABLE, &now, sizeof now))
                is = memcmp(image, there, PIECE_IMAGE_TABLE) == 0 && memcmp(&now, image + PIECE_IMAGE_TABLE, __builtin_offsetof(PieceTable, level)) == 0 &&
                     memcmp(&now.library, image + PIECE_IMAGE_TABLE + __builtin_offsetof(PieceTable, library),
                            __builtin_offsetof(PieceTable, declare_wide) - __builtin_offsetof(PieceTable, library)) == 0;
        }
    }
    mem_drop(there);
    mem_drop(image);
    return is;
}

static int everything_back(void);

/* Rule 3: the block is there and holds the piece, with the switch at nought. 1 when it does. */
static int block_ready(void)
{
    u8 *image, *back;
    u32 block, at;
    int ok;
    if (second.block) return 1;
    if (second.placed < 0) return 0;
    if (record.program == prog.id && record.block) {
        /* An earlier start of this program set a block aside in this same phone program. */
        int ours = record.piece == PIECE_IMAGE_SUM ? block_is_ours(record.block) : 0;
        if (ours < 0) return 0; /* it could not be read now: not known, and looked at again */
        if (!ours && record.piece == PIECE_IMAGE_SUM) {
            /* The record names this build's own piece, and what lies at its place does not read as that piece. A block that was
             * written whole reads as ours for as long as its phone program lives, and one that was not never had a pointer led
             * or its switch raised: so this is another phone program with the number of the one on record, as after a start of
             * the unit (the record lies in storage and outlives it; in a car that is switched off with the phone in, it says
             * "led" at every such start). Nothing of ours is in this phone program: the record is dropped and NOTHING IS WRITTEN
             * by it (the reader of 2026-12-31, finding 2: until version 0.10 the switch was set to nought by the address on
             * record, over a word that need not be ours). */
            log_line("second: the record names this program's own piece at %x, and what lies there in this phone program is not that piece: the record "
                     "is of a phone program that is gone (the unit has started anew since), and is dropped; nothing is written by it", record.block);
            record.program = record.block = record.piece = record.led = 0;
            record.property = record.made = record.setup = record.switch_at = 0;
            record_save();
        }
        if (ours && second.stood_down) return 0;
        if (ours) {
            second.block = record.block;
            second.placed = 1;
            second.level = 0;
            /* Begun anew from nought, and what an earlier start's piece said of itself is taken off: this start asks anew. (What
             * the record says of it stays: rule 5.) */
            table_put(level, 0);
            table_put(stop, 0);
            table_put(ask_whole, 0);
            table_put(alive_at, os_ticks());
            table_put(tripped, 0);
            table_put(tripped_with, 0);
            log_line("second: the piece lies in the phone program already, at %x, from a start before this one: used again, from nought",
                     second.block);
            return 1;
        }
        /* Another piece than this program's lies there: an earlier build's. Rule 7: its place is not written over while its
         * pointers are on record as led; rule 8 comes first, from the record. */
        if (record.block && (record.led || record.switch_at)) {
            if (!everything_back()) {
                if (!second.older_said)
                    log_line("second: the record names another piece than this program's, at %x, whose pointers may still be led, and they could "
                             "not be put back now: no other piece is placed until they are", record.block);
                second.older_said = 1;
                return 0;
            }
        }
        if (second.stood_down) return 0; /* (the way back of an older piece is made by a start that has stood down as well; nothing new is placed by it) */
        if (record.block)
            log_line("second: the record names a block at %x that holds another piece than this program's: it is left where it is, switched off and "
                     "with no pointer led to it, and another block is set aside", record.block);
        record.switch_at = 0;
    }
    if (second.stood_down) return 0;
    if (!os.VirtualAllocEx || !os.FlushInstructionCache) {
        second.placed = -1;
        log_line("second: the system has not the functions for setting memory aside in the phone program: the piece cannot be placed");
        return 0;
    }
    block = (u32)(uptr)os.VirtualAllocEx(prog.handle, NULL, BLOCK_BYTES, MEM_COMMIT_RESERVE, ASIDE_TO_RUN);
    if (!block || (block & (PAGE - 1)) || block < FOLLOWED_FROM || block + BLOCK_BYTES > BLOCK_BELOW) {
        second.placed = -1;
        log_line("second: no memory could be set aside in the phone program (answer %x, error %u): the piece cannot be placed", block,
                 os.GetLastError ? os.GetLastError() : 0);
        return 0;
    }
    /* On record before a byte is written into it (rule 7). */
    record.program = prog.id;
    record.block = block;
    record.piece = PIECE_IMAGE_SUM;
    record.led = record.property = record.made = record.setup = record.switch_at = 0;
    if (!record_save()) {
        second.placed = -1;
        return 0;
    }
    second.block = block;
    image = piece_for(block);
    back = mem_get(PIECE_IMAGE_BYTES);
    ok = image && back;
    for (at = 0; ok && at < PIECE_IMAGE_BYTES; at += PAGE) {
        u32 n = PIECE_IMAGE_BYTES - at < PAGE ? PIECE_IMAGE_BYTES - at : PAGE;
        ok = write((uptr)block + at, image + at, n);
    }
    for (at = 0; ok && at < PIECE_IMAGE_BYTES; at += PAGE) {
        u32 n = PIECE_IMAGE_BYTES - at < PAGE ? PIECE_IMAGE_BYTES - at : PAGE;
        ok = get((uptr)block + at, back + at, n);
    }
    if (ok) ok = memcmp(image, back, PIECE_IMAGE_BYTES) == 0;
    if (ok) ok = os.FlushInstructionCache(prog.handle, (const void *)(uptr)block, PIECE_IMAGE_BYTES) != 0;
    mem_drop(back);
    mem_drop(image);
    if (!ok) {
        /* The block stays where it is, unused: no pointer leads to it. */
        second.block = 0;
        second.placed = -1;
        log_line("second: the piece could not be written into the phone program whole (at %x): no pointer is led to it", block);
        return 0;
    }
    second.placed = 1;
    second.level = 0;
    log_line("second: the piece is placed in the phone program at %x: %u bytes written, read back and the same; %u bytes set aside in all (the "
             "room for a message %u, the ring %u)", block, (u32)PIECE_IMAGE_BYTES, BLOCK_BYTES, BLOCK_MESSAGE_ROOM, BLOCK_RING_ROOM);
    return 1;
}

/* ---- one look ---- */

#define LINK_SERVER 0x00u   /* in the phone program's object for the phone link: the library's object for it, or nought */
#define LINK_SESSION 0x04u  /* and the session, or nought */
#define SERVER_PROPERTY 0x1Cu
#define SERVER_SESSION_MADE 0x24u

typedef struct {
    u32 client, server, session, session_word;
    u32 property, made, setup; /* the three pointers as they stand; nought where the object is not there */
    PieceTable table;          /* the piece's table as it stands */
} Seen;

static int look(Seen *s)
{
    s->client = s->server = s->session = s->session_word = s->property = s->made = s->setup = 0;
    if (!get_word(PHONE_CLIENT, &s->client) || !get_word(PHONE_SESSION, &s->session_word)) return 0;
    if (s->client) {
        if (!own_memory(s->client, 8) || !get_word(s->client + LINK_SERVER, &s->server) || !get_word(s->client + LINK_SESSION, &s->session)) return 0;
        if (s->server && (!own_memory(s->server + SERVER_PROPERTY, 12) || !get_word(s->server + SERVER_PROPERTY, &s->property) ||
                          !get_word(s->server + SERVER_SESSION_MADE, &s->made)))
            return 0;
        if (s->session && (!own_memory(s->session + PIECE_SESSION_SETUP, 4) || !get_word(s->session + PIECE_SESSION_SETUP, &s->setup))) return 0;
    }
    if (second.block && !get((uptr)second.block + PIECE_IMAGE_TABLE, &s->table, sizeof s->table)) return 0;
    return 1;
}

/* ---- one phone link, from the birth of its object to its end ---- */

static struct {
    u32 server;      /* the library's object for this phone link, or nought: none */
    u32 seen_at, led_at;
    int led;         /* both pointers lead to the piece */
    int unknown_said, session_said, streams_said, declared_said, port_said, connected_said, settings_said, first_said;
    int not_asked_said, no_streams_said, stayed_said;
    int verdict;     /* of a phone that was told of the second screen: 1 it stayed; -1 it did not, and that was counted */
    int up_seen;     /* its picture was up at some look since it was told */
    int way_changed; /* this link changed the way of declaring for the next phone, from `way_was` */
    u32 way_was;
    u32 streams_at, declared_at, taken_at, accepted_at, up_since, down_at;
    u32 asks, asked_at;
    u32 reported_at, generation;
    PieceTable birth; /* the piece's counts as they stood when the link began */
} link;

#define SINCE(field) (s->table.field - link.birth.field)

/* The reader outside: where it stands in the piece's ring. */
static struct {
    u32 at, row, total;
    int begun;
    int settings_owed; /* the stream began before this reader did: the piece's kept settings record is still to be handed on */
    u32 lost;
} ring;

static int stream_stands; /* at the last look: the second stream is up, and its session is the phone link's own, with its picture up */

static u8 *message; /* room for one message read out of the ring */

/* ---- the meeting with the face ---- */

static SecondMeeting *meeting;
static HANDLE meeting_memory;
static u32 meeting_asked_at;

/* The second keeper makes the meeting place. The face only opens one that is there already: where no second keeper has
 * made it there is nothing for the face to do, and a face of a plan without the line "second" does nothing of this file's. */
SecondMeeting *second_meeting(int make)
{
    u32 was_there, now = os_ticks();
    if (meeting) return meeting->mark == SECOND_MEETING_MARK ? meeting : NULL;
    if (!os.CreateFileMappingW || !os.MapViewOfFile) return NULL;
    if (meeting_asked_at && now - meeting_asked_at < 1000) return NULL; /* one that could not be had is asked for again once a second, not at every look */
    meeting_asked_at = now ? now : 1;
    if (os.SetLastError) os.SetLastError(0);
    meeting_memory = os.CreateFileMappingW(BAD_HANDLE, NULL, PAGE_READWRITE, 0, (u32)sizeof(SecondMeeting), SECOND_MEETING_NAME);
    was_there = meeting_memory && os.GetLastError && os.GetLastError() == ERROR_WAS_THERE;
    if (meeting_memory && (make || was_there)) meeting = (SecondMeeting *)os.MapViewOfFile(meeting_memory, SHARED_TO_WRITE, 0, 0, 0);
    if (!meeting) {
        if (meeting_memory && os.CloseHandle) os.CloseHandle(meeting_memory);
        meeting_memory = NULL;
        return NULL;
    }
    if (make) meeting->mark = SECOND_MEETING_MARK;
    return meeting->mark == SECOND_MEETING_MARK ? meeting : NULL; /* (one that its maker has not marked yet is asked for again) */
}

/* A clear message handed on to the face: into the ring of the meeting place, as the piece puts one into its own. */
static void second_took(u32 kind, const u8 *data, u32 length)
{
    SecondMeeting *m = second.allowed >= SECOND_DECODES ? second_meeting(1) : NULL;
    u32 need = PIECE_RING_HEAD + ((length + 3u) & ~3u), put;
    u32 head[3];
    if (!m || need + 4u > SECOND_RING_ROOM) return;
    if (kind == 1 && length <= SECOND_SETTINGS_ROOM) {
        m->settings_count++; /* odd: being written */
        memcpy(m->settings, data, length);
        m->settings_bytes = length;
        __sync_synchronize();
        m->settings_count++;
    }
    put = m->ring_put;
    if (put + need + 4u > SECOND_RING_ROOM) {
        if (put + 4u <= SECOND_RING_ROOM) {
            head[0] = PIECE_RING_TURN;
            memcpy(m->ring + put, head, 4);
        }
        m->ring_total += SECOND_RING_ROOM - put;
        put = 0;
        m->ring_turns++;
    }
    memcpy(m->ring + put + PIECE_RING_HEAD, data, length);
    head[0] = length, head[1] = kind, head[2] = m->ring_count;
    memcpy(m->ring + put, head, sizeof head);
    m->ring_count++;
    m->ring_total += need;
    __sync_synchronize();
    m->ring_put = put + need; /* last: the face goes by this word */
}

/* ---- the driver display's plane (step F; plane2.inc) ----
 *
 * This file goes by the record of that part, not by what its last call answered: while anything of this program's may stand
 * in the plane, the car's own is asked back for whenever the plane is not to be led, again every second until it is done,
 * and the face is told that its memory is still read. It is looked at in every turn of the thread, whether or not the phone
 * program could be read in that turn. */

static struct {
    u32 face_count, face_at; /* the face's count as last seen, and when it last moved */
    u32 turn, whole;         /* the face's last picture that the plane was led to; its last asking for a whole picture */
    u32 floor;               /* what the face's count of pictures was when this file last took its pictures for old: only a newer one is led to */
    u32 back_at;             /* when the way back was last asked for and could not be made */
    u32 phone_at;            /* when a look at the phone program last went through */
    u32 given_then, in_vain; /* the face's count of pictures its decoder took, at its last asking; askings since with that count standing */
    int led, off;            /* led by this start; left alone by this start */
    int phone;               /* a phone link's object was there at that look */
    u32 gone_at;             /* when it was last seen to have gone; nought: it is there, or was never there */
    int back_said;
} plane;

#define FACE_ASKS_IN_VAIN 20u

static void plane_status(void)
{
    second.status.plane = plane2_on_record() ? 1u : plane.off ? 2u : 0u;
}

static void plane_back(u32 now, const char *why)
{
    int done;
    if (!plane2_on_record()) {
        plane.led = 0;
        plane.back_at = 0;
        return;
    }
    if (plane.back_at && now - plane.back_at < second_times.back_again) return;
    done = plane2_back(); /* (plane2.inc says in the log what it found in the plane and what it wrote) */
    if (done || !plane.back_said)
        log_line("second: the driver display's plane is asked back for the car (%s): %s", why,
                 done ? "nothing of this program's stands in it now" : "it could NOT be put back now; it stays on record, and is asked for again and again");
    plane.back_said = !done;
    plane.back_at = done ? 0 : now ? now : 1;
    if (done) plane.led = 0;
}

/* The face's newest picture, and its askings. `looked`: the phone program's places were read in this turn. */
static void plane_follows(u32 now, int looked)
{
    SecondMeeting *m = second.allowed >= SECOND_DECODES ? second_meeting(1) : NULL;
    u32 turn = 0, address = 0, first = 0, other = 0;
    const char *why = "this start may not lead it";
    int alive = 0, answer, want = 0;
    /* A phone is there while the last look that went through found a phone link's object; half a second with no look that goes
     * through, and it counts as gone. */
    int had_phone = plane.phone, leaving;
    if (looked) {
        plane.phone = link.server != 0;
        plane.phone_at = now ? now : 1;
    } else if (plane.phone && now - plane.phone_at >= 500) {
        plane.phone = 0;
    }
    /* From version 0.10 the face lets what it shows go out when the phone has gone, a step darker at a time (second_face.c, rule
     * 6): the plane stays led for that long, and no longer, after the phone was last there. The face says "nothing to show"
     * when it is done, and the plane goes back at that word as before. */
    if (plane.phone) plane.gone_at = 0;
    else if (had_phone) plane.gone_at = now ? now : 1;
    leaving = !plane.phone && plane.led && plane.gone_at && now - plane.gone_at < second_times.leave;
    if (m) {
        if (m->face_count != plane.face_count) {
            /* A face begins to count: what the meeting place says of pictures is an older face's until this one has drawn. */
            if (!plane.face_at || now - plane.face_at >= second_times.face_gone) plane.floor = m->turn;
            plane.face_count = m->face_count;
            plane.face_at = now ? now : 1;
        }
        alive = plane.face_at && now - plane.face_at < second_times.face_gone;
        if (!alive && (m->surface[0] || m->surface[1])) m->surface[0] = m->surface[1] = 0; /* a face that is gone has no pictures: nobody is to go by its words */
        if (alive && m->face_whole != plane.whole) {
            /* Its decoder cannot go on from what comes: the phone is asked for a whole picture, through the piece. Not for
             * ever: twenty askings after which its decoder has taken nothing, and no more are handed on until it has. */
            plane.whole = m->face_whole;
            if (m->face_given != plane.given_then) {
                plane.given_then = m->face_given;
                plane.in_vain = 0;
            }
            if (stream_stands && plane.in_vain < FACE_ASKS_IN_VAIN) {
                table_put(ask_whole, 1);
                if (++plane.in_vain == FACE_ASKS_IN_VAIN)
                    log_line("second: the face has asked for a whole picture %u times and its decoder has taken none since: no more are asked "
                             "of the phone for it until it takes one", FACE_ASKS_IN_VAIN);
            }
        }
        turn = m->turn;
        address = m->surface[m->front & 1u];
        why = !alive ? "the face is gone, and its memory with it" : !plane.phone && !leaving ? "the phone is gone"
                     : !address ? "the face has nothing to show there" : why;
        want = alive && (plane.phone || leaving) && second.allowed >= SECOND_SHOWS && address && turn != plane.floor && !plane.off;
    }
    if (!want) {
        plane_back(now, why);
        plane_status();
        return;
    }
    if (!(plane.led && turn == plane.turn)) {
        answer = plane2_lead(address);
        if (answer < 0) {
            plane.off = 1;
            plane_back(now, "it is left alone by this start");
        } else if (answer) {
            plane.turn = turn;
            if (!plane.led) {
                plane.led = 1;
                if (plane2_shown(&first, &other))
                    log_line("second: STEP F: the driver display's plane is led to the face's picture at %x. Which plane goes to which of the "
                             "display unit's outputs: %08x and %08x; plane 2 %s", address, first, other,
                             (other & 0xF0u) == 0x20u ? "is shown on the second"
                                                      : "is NOT shown on the second: the car's own setting for a map in the driver display has to be on");
                else
                    log_line("second: STEP F: the driver display's plane is led to the face's picture at %x", address);
            }
        }
    }
    plane_status();
}

/* ---- rule 5: a phone that was told of the second screen has to stay ---- */

/* When the driver was last asked to take the phone out and put it in again; nought: never. Written by the line that leads
 * the keepers, on its own thread, and read here on the keeper's: one word. */
static volatile u32 asked_out_at;

void second_asked_out(void)
{
    u32 now = os_ticks();
    asked_out_at = now ? now : 1;
}

/* `taken_out`: this is how a phone that was taken out looks (its link ended, or its picture went a moment before that).
 * Only such an ending can be the driver doing as the page asked. A phone program that ends, or a picture that is not up
 * with the cable still in, counts whoever was asked what: those are the things this rule is for (the eighth reader of
 * 2026-12-31, defect 1.1: the first form of the excuse was asked for every way a telling can fail). And the asking has to
 * have been said during the link that ended: one that was said for the phone link before it says nothing about this one
 * (the same reader, doubt 2.1: fifteen seconds reached into the next link, with the phone told the large size by then). */
static void told_failed(const char *what, u32 number, int taken_out)
{
    u32 asked = asked_out_at;
    if (taken_out && asked && os_ticks() - asked < second_times.asked_out && (i32)(asked - link.seen_at) >= 0) {
        /* Taken out as the page asked. The telling is over, nothing is counted, and what the record held before stands. */
        link.verdict = -1;
        record.telling = 0;
        record_save();
        log_line("second: this phone was told of the second screen and did not stay: %s (%u). NOT counted against the step: the driver was asked to "
                 "take this phone out and put it in again (the car had told it the car's own size before the keeper of the full height was "
                 "ready); %u in a row stand as they were", what, number, record.fails);
        return;
    }
    link.verdict = -1;
    record.fails++;
    record.telling = 0;
    record_save();
    log_line("second: this phone was told of the second screen and did not stay: %s (%u). Counted against the step: %u in a row%s", what, number,
             record.fails, record.fails >= 2 ? "; the second screen is declared no more" : "");
}

/* The phone program, or the look at it, is lost while a phone that was told has not yet stayed. */
static void told_is_lost(const char *why)
{
    if (link.server && link.declared_at && !link.verdict) told_failed(why, 0, 0);
}

static void way_judged(const Seen *s);

static void link_ends(const Seen *s, u32 now)
{
    if (!link.server) return;
    log_line("second: the phone link ended after %u s: %u single values asked (%u last questions), %u sessions (%u led by the piece), %u set-ups "
             "(%u with streams; %u with no reply, %u whose reply was no dictionary, %u called from elsewhere); the second screen declared %u times, "
             "its stream asked for %u times; %u messages, %u pictures (%u cleared, %u whose check did not hold, %u too short for one), %u bytes; "
             "%u commands not sent and %u the library refused; the piece found this program's clock standing still %u times",
             (now - link.seen_at) / 1000, SINCE(count_property), SINCE(count_last), SINCE(count_session), SINCE(count_session_led),
             SINCE(count_setup), SINCE(count_setup_streams), SINCE(count_setup_none), SINCE(count_setup_other), SINCE(count_setup_elsewhere),
             SINCE(count_declared), SINCE(count_second), SINCE(count_messages), SINCE(count_pictures), SINCE(count_cleared), SINCE(count_bad),
             SINCE(count_short), SINCE(count_bytes), SINCE(count_unsent), SINCE(count_sent_refused), SINCE(count_alone));
    /* Rule 5: a phone that was told of the second screen and is gone before it has stayed counts against the step. One that
     * stayed and never asked for the stream changes the way of declaring (follow has seen to it by now, or does here). */
    if (link.declared_at && !link.verdict) told_failed("its phone link ended so many seconds after it was told", (now - link.declared_at) / 1000, 1);
    else if (link.verdict > 0) way_judged(s);
    /* A reader whose phone has gone is told to end: it would wait for a connection that never comes. And an asking for a whole
     * picture that was not served was for this phone's stream. */
    if (s->table.readers && s->table.generation) table_put(end_generation, s->table.generation);
    if (s->table.ask_whole) table_put(ask_whole, 0);
    if (record.led) {
        record.led = 0; /* the library's object for this phone link is gone, and its two pointers and its session's with it */
        record.property = record.made = record.setup = 0;
        record_save();
    }
    second.status.stream = 0;
    stream_stands = 0;
    memset(&link, 0, sizeof link);
}

static void link_begins(const Seen *s, u32 now)
{
    memset(&link, 0, sizeof link);
    link.server = s->server;
    link.seen_at = now ? now : 1;
    link.birth = s->table;
    /* What the face has drawn up to now was for a phone before this one: the plane is led only to a picture newer than that. */
    if (second.allowed >= SECOND_DECODES && second_meeting(1)) plane.floor = second_meeting(1)->turn;
    plane.in_vain = 0;
    second.status.cleared = second.status.lost = second.status.width = second.status.height = 0;
    /* The piece's clocks for this link begin at nought. */
    table_put(ticks_first_property, 0);
    table_put(ticks_first_session, 0);
    table_put(ticks_first_setup, 0);
    table_put(ticks_streams, 0);
    /* The way of declaring, when it has changed since the piece was placed (never under a phone that was told one). */
    if (second.block && record.way <= 2 && s->table.declare_high != ways[record.way == 2 ? 1 : 0].high) {
        static PieceTable fresh;
        uptr from = TABLE_AT(declare_wide);
        u32 bytes = __builtin_offsetof(PieceTable, name_address) - __builtin_offsetof(PieceTable, declare_wide);
        memset(&fresh, 0, sizeof fresh);
        declaration_into(&fresh, record.way);
        if (write(from, &fresh.declare_wide, bytes) && write(TABLE_AT(text_address), &fresh.text_address, sizeof fresh.text_address))
            log_line("second: the second screen is declared in the other published way from this phone on");
    }
}

/* Rule 4: the two pointers of the phone link, led to the piece. */
static void lead(const Seen *s, u32 now)
{
    u32 ours_property = second.block + PIECE_IMAGE_ENTRY_PROPERTY, ours_made = second.block + PIECE_IMAGE_ENTRY_SESSION;
    u32 own_property = prog.base + AT_ORIGINAL_PROPERTY, own_made = prog.base + AT_ORIGINAL_SESSION;
    int a, b;
    if (link.led || second.stood_down || !second.level) return;
    if (s->property == ours_property && s->made == ours_made && record.led && record.property == ours_property && record.made == ours_made) {
        link.led = 1; /* from a start of this program before this one, and on record as such */
        link.led_at = now;
        return;
    }
    if ((s->property != own_property && s->property != ours_property) || (s->made != own_made && s->made != ours_made)) {
        /* Not yet filled by the library (looked at again in a moment), or something else has them. */
        if (now - link.seen_at >= 1000 && !link.unknown_said) {
            link.unknown_said = 1;
            if (s->property != own_property && s->property != ours_property) stand_down("the phone link's pointer for a single value", s->server + SERVER_PROPERTY, s->property);
            else stand_down("the phone link's pointer for a new session", s->server + SERVER_SESSION_MADE, s->made);
        }
        return;
    }
    /* Rule 7: on record before the first of them is written, with what is written into each and where the switch lies. */
    if (!record.led || record.property != ours_property || record.made != ours_made) {
        record.led = 1;
        record.property = ours_property;
        record.made = ours_made;
        record.setup = second.block + PIECE_IMAGE_ENTRY_SETUP;
        record.switch_at = (u32)TABLE_AT(level);
        if (!record_save()) {
            record.led = 0;
            second.stood_down = 1;
            return;
        }
    }
    /* The one for a new session first: a session is led only if this one stood when it was made, and a phone is told of the
     * second screen only if its session is led (the piece's own rule 3). */
    b = pointer_put(s->server + SERVER_SESSION_MADE, ours_made, own_made);
    a = b >= PUT_HELD ? pointer_put(s->server + SERVER_PROPERTY, ours_property, own_property) : PUT_FAILED;
    if (a >= PUT_HELD && b >= PUT_HELD) {
        link.led = 1;
        link.led_at = now;
        log_line("second: a phone link begins (its object at %x): the two pointers were led to the piece %u ms after it was first seen; %s",
                 s->server, now - link.seen_at, s->session ? "its session was there already, and is left alone whole" : "no session yet");
    }
}

/* What the stream's settings record says: the size of the pictures, from its first parameter set. */
static void settings_seen(const u8 *data, u32 length)
{
    H264Size size;
    char hex[3 * 24 + 1];
    u32 i, n = length < 24 ? length : 24, set = 0;
    for (i = 0; i < n; i++) fmt(hex + 3 * i, 4, "%02x ", data[i]);
    hex[n ? 3 * n - 1 : 0] = 0;
    /* A record of the usual form: a version of one, three bytes of the profile and level, two bytes of counts, then each
     * parameter set with its length in two bytes in front. */
    if (length > 8 && data[0] == 1 && (data[5] & 0x1F) >= 1) set = (u32)data[6] << 8 | data[7];
    memset(&size, 0, sizeof size);
    if (set && 8 + set <= length && h264_size(data + 8, set, &size)) {
        second.status.width = size.width;
        second.status.height = size.height;
        log_line("second: the second stream's settings record: %u bytes; its parameter set (%u bytes) says %u by %u, profile %u, level %u; it "
                 "begins %s", length, set, size.width, size.height, size.profile, size.level, hex);
    } else {
        log_line("second: the second stream's settings record: %u bytes, and no parameter set this program can read in it; it begins %s", length, hex);
    }
}

static void picture_seen(u8 *data, u32 length, u32 row)
{
    H264Seen seen;
    char hex[3 * 16 + 1];
    u32 i, n = length < 16 ? length : 16;
    if (link.first_said) return;
    link.first_said = 1;
    for (i = 0; i < n; i++) fmt(hex + 3 * i, 4, "%02x ", data[i]);
    hex[n ? 3 * n - 1 : 0] = 0;
    memset(&seen, 0, sizeof seen);
    if (h264_units(data, length, &seen))
        log_line("second: the first clear picture read out (message %u of the ring): %u bytes, %u units, kinds %x%s; it began %s", row, length,
                 seen.units, seen.kinds, seen.kinds & (1u << H264_KEY) ? ", one that needs none before it" : "", hex);
    else
        log_line("second: the first clear picture read out (message %u of the ring): %u bytes, not a run of whole units; it begins %s", row, length, hex);
}

/* What the piece may be writing beyond the count of bytes it last said: one message. A reader that the writer has come this
 * close to, from behind, cannot tell whether what stands at its place is still the message it was. */
#define RING_IN_FLIGHT (BLOCK_MESSAGE_ROOM + PIECE_RING_HEAD + 8u)

static int ring_gone_round(u32 total_now)
{
    return total_now - ring.total > BLOCK_RING_ROOM - RING_IN_FLIGHT;
}

/* The reader has lost its place: counted, said, and a whole picture asked for (the pictures that follow build on ones that
 * were not read). It begins anew at the writer's place at the next look. */
static void ring_lost(const char *why, u32 behind)
{
    ring.lost++;
    second.status.lost++;
    ring.begun = 0;
    if (stream_stands) table_put(ask_whole, 1);
    log_line("second: this program's reader of the piece's ring lost its place (%s; %u bytes behind the writer): it begins anew at the writer's "
             "place%s", why, behind, stream_stands ? ", and the phone is asked for a whole picture" : "");
}

/* The piece's ring, read from outside: every message that has been put since the last look, in its row. */
static void ring_read(const Seen *s)
{
    u32 head[3], put = s->table.ring_put, need, guard = 0, total = 0, count = 0, bytes;
    uptr base = (uptr)second.block + BLOCK_RING;
    if (ring.begun && ring_gone_round(s->table.ring_total)) ring_lost("the writer went round it", s->table.ring_total - ring.total);
    if (!ring.begun) {
        /* Begun at the writer's place. A stream that is up began before this reader did: its settings record is owed. */
        ring.begun = 1;
        ring.at = put;
        ring.row = s->table.ring_count;
        ring.total = s->table.ring_total;
        ring.settings_owed = s->table.stream_up != 0;
    }
    if (ring.settings_owed) {
        /* The piece keeps the stream's last settings record by itself, and empties it when a new stream is set up. It is read as
         * it was written: its count before the bytes, and once more after them. */
        bytes = s->table.settings_bytes;
        if (!s->table.stream_up) {
            ring.settings_owed = 0;
        } else if (!(s->table.settings_count & 1u)) {
            if (!bytes || bytes > BLOCK_SETTINGS_ROOM) {
                ring.settings_owed = 0; /* none kept: this stream's record has not come yet, and comes through the ring */
            } else if (get((uptr)second.block + BLOCK_SETTINGS, message, bytes) && get_word(TABLE_AT(settings_count), &count) && count == s->table.settings_count) {
                ring.settings_owed = 0;
                if (!link.settings_said) {
                    link.settings_said = 1;
                    settings_seen(message, bytes);
                }
                second_took(1, message, bytes);
            }
        }
    }
    while (ring.begun && ring.at != put && guard++ < 4096) {
        if (ring.at + 4 > BLOCK_RING_ROOM || !get(base + ring.at, head, 4)) break;
        if (head[0] == PIECE_RING_TURN || ring.at + PIECE_RING_HEAD > BLOCK_RING_ROOM) {
            ring.total += BLOCK_RING_ROOM - ring.at;
            ring.at = 0;
            continue;
        }
        if (!get(base + ring.at, head, sizeof head)) break;
        need = PIECE_RING_HEAD + ((head[0] + 3u) & ~3u);
        if (head[0] > BLOCK_MESSAGE_ROOM || ring.at + need > BLOCK_RING_ROOM || head[2] != ring.row || head[1] > 1) {
            ring_lost("what stood at its place was no message in its row", s->table.ring_total - ring.total);
            break;
        }
        if (head[0] && !get(base + ring.at + PIECE_RING_HEAD, message, head[0])) break;
        /* The writer's count once more, now that the bytes are here: what was read is whole only if it has not come round. */
        if (!get_word(TABLE_AT(ring_total), &total)) break;
        if (ring_gone_round(total)) {
            ring_lost("the writer came round it while a message was read", total - ring.total);
            break;
        }
        ring.at += need;
        ring.total += need;
        ring.row++;
        if (head[1] == 1) {
            ring.settings_owed = 0;
            if (!link.settings_said) {
                link.settings_said = 1;
                settings_seen(message, head[0]);
            }
        } else {
            second.status.cleared++;
        }
        second_took(head[1], message, head[0]);
        if (head[1] == 0) picture_seen(message, head[0], ring.row - 1); /* last: it rewrites the picture's lengths in place */
    }
}

static const char *trip_text(u32 why)
{
    static const char *const texts[] = {"", "the entry for the second screen could not be made", "the phone's request has no number for the stream",
                                        "the session is of the older kind of secrecy", "the library did not make the stream's key",
                                        "the library gave no port to listen at", "the entry could not be added to the reply",
                                        "the reader thread could not be made", "a message was longer than the room for one",
                                        "the reader of the set-up before did not end", "the network refused the reader's look at its place fifty times"};
    return why < (u32)countof(texts) ? texts[why] : "a reason this program has no words for";
}

/* A phone that was told of the second screen, stayed, and has not asked for its stream: the other published way of declaring
 * is used for the next phone; when neither has brought the stream, none. Taken back if this phone asks after all (follow). */
static void way_judged(const Seen *s)
{
    if (link.way_changed || !link.declared_at || !link.streams_at || SINCE(count_second) || record.way > 2) return;
    link.way_was = record.way;
    link.way_changed = 1;
    /* From version 0.10 the way of declaring is left as it is. Until then one phone that did not ask set the other published
     * way for every phone after it, and a second such phone ended the second screen for the build: that other way has never
     * run in a car (the owner's phone asked under the first in every drive of test T-0022), and it would have gone live by
     * itself, decided by a phone nobody knows (the reader of 2026-12-31, finding 7). */
    log_line("second: this phone was told of the second screen, stayed, and has NOT asked for its stream: the way of declaring is left as it is "
             "(way %u), and the next phone is told the same", record.way);
}

/* The piece's clock at one of its firsts, counted from when this file first saw the phone link; -1: the piece never set it. */
static i32 since_seen(u32 ticks)
{
    return ticks ? (i32)(ticks - link.seen_at) : -1;
}

/* Rule 5: what this phone link shows, and how far the piece may go from here. */
static void follow(const Seen *s, u32 now)
{
    const PieceTable *t = &s->table;
    SecondStatus *out = &second.status;
    out->tripped = t->tripped;
    out->stream = !t->stream_up ? 0u : t->connection ? 2u : 1u;
    out->messages = SINCE(count_messages);
    out->pictures = SINCE(count_pictures);
    out->bad = SINCE(count_bad);
    /* The second stream stands while it is up and its session is the phone link's own, with the phone's picture up. Only then
     * is anything asked of the phone through the piece (the piece looks once more itself, right before it sends). */
    stream_stands = t->stream_up && t->session && s->session == t->session && s->session_word == PIECE_UP;
    if (t->tripped && !second.tripped_said) {
        second.tripped_said = 1;
        table_put(level, 0); /* the piece has set its own switch to nought; a raise of ours that crossed its trip is taken back here */
        second.level = 0;    /* and it is not raised again by this start */
        second.stood_down = 1;
        if (record.tripped != t->tripped) {
            record.tripped = t->tripped; /* rule 5: on record, for the starts after this one */
            record_save();
        }
        log_line("second: THE PIECE SWITCHED ITSELF OFF: %s (%x). It passes everything on from here; nothing more is asked of it by this start, "
                 "and no phone is told of a second screen by a later start either, until another piece is installed", trip_text(t->tripped),
                 t->tripped_with);
    }
    if (SINCE(count_session) && !link.session_said) {
        link.session_said = 1;
        log_line("second: the phone's session was made %u ms after the phone link was first seen: %s", now - link.seen_at,
                 SINCE(count_session_led) ? "its pointer for the end of a set-up leads to the piece"
                                          : "its pointer for the end of a set-up held something the piece does not know, and was left");
    }
    if (SINCE(count_setup_streams) && !link.streams_said) {
        link.streams_said = 1;
        link.streams_at = now ? now : 1;
        log_line("second: the phone's set-up with streams was seen %u ms after the phone link was first seen (by the piece's own clock, counted "
                 "from that moment, -1 for never: the first single value after %d ms, the session after %d, the first set-up after %d, this one "
                 "after %d); it asked for the kinds %u %u %u %u %u %u; the list of screens had %u entry before anything was added",
                 now - link.seen_at, since_seen(t->ticks_first_property), since_seen(t->ticks_first_session), since_seen(t->ticks_first_setup),
                 since_seen(t->ticks_streams), t->kinds_noted[0], t->kinds_noted[1], t->kinds_noted[2], t->kinds_noted[3], t->kinds_noted[4],
                 t->kinds_noted[5], t->displays_seen);
    }
    /* Rule 5: the telling goes on record at once, and stays there until the phone has stayed or has been counted. */
    if (SINCE(count_declared) && !link.declared_said) {
        link.declared_said = 1;
        link.declared_at = now ? now : 1;
        if (!record.telling) {
            record.telling = 1;
            record_save();
        }
        log_line("second: this phone was told of the second screen (the %s published way)", record.way == 2 ? "second" : "first");
    }
    if (s->session_word == PIECE_UP && !link.up_since) link.up_since = now ? now : 1;
    if (link.declared_at && !link.verdict) {
        if (s->session_word == PIECE_UP) link.up_seen = 1, link.down_at = 0;
        else if (link.up_seen && !link.down_at) link.down_at = now ? now : 1;
        if (link.down_at && now - link.down_at >= second_times.hold / 3) {
            told_failed("its picture came up and went again, so many seconds after the telling", (link.down_at - link.declared_at) / 1000, 1);
        } else if (now - link.declared_at >= second_times.came_up) {
            if (s->session_word != PIECE_UP) {
                told_failed("its picture is not up when it should have stayed; the phone program's own word about the session is", s->session_word, 0);
            } else {
                link.verdict = 1;
                record.telling = 0;
                record.fails = 0; /* in a row */
                record_save();
                log_line("second: this phone was told of the second screen and has stayed %u s with its picture up: nothing counts against the step",
                         second_times.came_up / 1000);
                way_judged(s);
            }
        }
    }
    if (link.way_changed && SINCE(count_second)) {
        record.way = link.way_was;
        link.way_changed = 0;
        record_save();
        log_line("second: this phone has asked for the second screen's stream after all: the way of declaring stays as it was");
    }
    /* A reader whose session is not the phone link's own any more is told to end: nothing else tells it. */
    if (t->readers && t->generation && t->session && s->session != t->session && t->end_generation != t->generation)
        table_put(end_generation, t->generation);
    if (t->stream_up && !link.port_said) {
        link.port_said = 1;
        link.taken_at = now ? now : 1;
        log_line("second: the phone asked for the second screen's stream, and was told the port %u", t->port);
    }
    if (SINCE(count_accepted) && !link.connected_said) {
        link.connected_said = 1;
        link.accepted_at = now ? now : 1;
        log_line("second: the phone has come to the second stream's port, and the piece has taken it in");
    }
    /* A whole picture is asked for when none has come: not in the first second, at most three times, two seconds apart, and
     * only while the stream stands. */
    if (link.accepted_at && stream_stands && !SINCE(count_pictures) && link.asks < 3 &&
        now - (link.asks ? link.asked_at : link.accepted_at) >= (link.asks ? second_times.ask_again : second_times.ask_first)) {
        link.asks++;
        link.asked_at = now;
        table_put(ask_whole, 1);
        log_line("second: no picture of the second stream has come: the phone is asked for a whole one (%u of 3)", link.asks);
    }
    /* The steps (the design, section 5). */
    if (link.streams_at && !t->tripped && now - link.streams_at >= second_times.hold) {
        int counts_right = SINCE(count_last) && SINCE(count_session_led) && !SINCE(count_session_other) && !SINCE(count_property_elsewhere) &&
                           !SINCE(count_setup_elsewhere) && !SINCE(count_setup_none) && !SINCE(count_setup_other) && SINCE(count_setup_first) &&
                           t->displays_seen == 1;
        if (record.reached < SECOND_COUNTS && second.level >= PIECE_COUNTS && counts_right && s->session_word == PIECE_UP) {
            record.reached = SECOND_COUNTS;
            record_save();
            log_line("second: STEP A HELD: the piece was called from where it should be and found what it should on the stack, the phone is "
                     "there with its session's word at 4, and everything was passed on");
        }
        if (record.reached < SECOND_COUNTS && !counts_right && !link.not_asked_said) {
            link.not_asked_said = 1;
            log_line("second: step A did NOT hold: last questions %u, sessions led %u (other %u), called from elsewhere %u and %u, set-ups with no "
                     "reply %u and with a reply that was no dictionary %u, first set-ups %u, the list of screens had %u entries%s. The piece goes no "
                     "further", SINCE(count_last), SINCE(count_session_led), SINCE(count_session_other), SINCE(count_property_elsewhere),
                     SINCE(count_setup_elsewhere), SINCE(count_setup_none), SINCE(count_setup_other), SINCE(count_setup_first),
                     t->displays_seen == 0xFFFFFFFFu ? 0 : t->displays_seen,
                     t->displays_seen == 0xFFFFFFFFu ? " (no answer with a list of screens was ever seen: the phone asked before its session only)" : "");
        }
        if (SINCE(count_declared) && !SINCE(count_second) && !link.not_asked_said && second.level >= PIECE_DECLARES) {
            link.not_asked_said = 1;
            log_line("second: this phone was told of the second screen, and its set-up with streams did not ask for the stream. It is judged when "
                     "the phone has stayed %u s", second_times.came_up / 1000);
        }
    }
    /* A phone whose picture is up and of which the piece has seen no set-up with streams at all: said, with what it did see. */
    if (!link.streams_at && link.up_since && !link.no_streams_said && !t->tripped && now - link.up_since >= second_times.came_up) {
        link.no_streams_said = 1;
        log_line("second: step A did NOT hold: the phone's picture has been up for %u s and the piece has seen no set-up with streams: %u set-ups "
                 "in all (%u first ones, %u with no reply, %u whose reply was no dictionary, %u called from elsewhere), %u sessions (%u led), %u "
                 "last questions; the piece found this program's clock standing still %u times", second_times.came_up / 1000, SINCE(count_setup),
                 SINCE(count_setup_first), SINCE(count_setup_none), SINCE(count_setup_other), SINCE(count_setup_elsewhere), SINCE(count_session),
                 SINCE(count_session_led), SINCE(count_last), SINCE(count_alone));
    }
    if (record.reached < SECOND_TAKES && second.level >= PIECE_DECLARES && link.accepted_at && SINCE(count_messages) >= 5 && !t->tripped &&
        s->session_word == PIECE_UP && now - link.accepted_at >= second_times.hold) {
        record.reached = SECOND_TAKES;
        record_save();
        log_line("second: STEPS B AND C HELD: the phone asked for the second screen's stream, came to the port it was told, and has sent %u "
                 "messages (%u pictures, %u bytes); its session's word is 4", SINCE(count_messages), SINCE(count_pictures), SINCE(count_bytes));
    }
    if (record.reached < SECOND_CLEARS && second.level >= PIECE_CLEARS && SINCE(count_cleared) >= 5 && !SINCE(count_bad) && !t->tripped) {
        record.reached = SECOND_CLEARS;
        record_save();
        log_line("second: STEP D HELD: %u pictures of the second stream came out in the clear, and every one's check held", SINCE(count_cleared));
    }
    if (t->ring_count != ring.row || !ring.begun || ring.settings_owed) ring_read(s);
    if (now - link.reported_at >= second_times.report && (SINCE(count_messages) || link.reported_at == 0)) {
        if (SINCE(count_messages))
            log_line("second: the second stream so far: %u messages (%u settings, %u pictures, %u others), %u bytes; %u cleared, %u whose check did "
                     "not hold; the ring has had %u messages and turned %u times; this program's reader lost its place %u times; %u askings for a "
                     "whole picture were sent on (%u the library refused, %u not sent)",
                     SINCE(count_messages), SINCE(count_settings), SINCE(count_pictures), SINCE(count_other), SINCE(count_bytes), SINCE(count_cleared),
                     SINCE(count_bad), t->ring_count, t->ring_turns, ring.lost, SINCE(count_asked), SINCE(count_sent_refused), SINCE(count_unsent));
        link.reported_at = now ? now : 1;
    }
}

/* Rule 5: how far the piece may go, by what has held. */
static u32 level_wanted(void)
{
    u32 wanted = second.allowed < record.reached + 1 ? second.allowed : record.reached + 1;
    if (wanted > PIECE_CLEARS) wanted = PIECE_CLEARS;
    if (wanted >= PIECE_DECLARES && (record.fails >= 2 || record.way >= 3 || record.tripped)) wanted = PIECE_COUNTS; /* its last sentences */
    return wanted;
}

/* The switch is brought to where it may stand. Down at once. Up to a step that declares only while no session is there: a
 * phone is told of the second screen when it connects, and nothing is added for a phone that was not told. From there up to
 * the step that clears at once: the piece has kept the secrecy's counter in step. */
static void level_follows(const Seen *s)
{
    u32 wanted = level_wanted(), to = wanted;
    if (second.stood_down) return;
    if (s->session && second.level < PIECE_DECLARES && to >= PIECE_DECLARES) to = PIECE_COUNTS;
    if (wanted < second.level) level_is(wanted, "the second screen is declared no more");
    else if (to > second.level)
        level_is(to, to >= PIECE_CLEARS && second.level >= PIECE_DECLARES ? "the step before it has held"
                     : to >= PIECE_DECLARES ? "the second screen is declared to the next phone that is plugged in" : "everything is passed on and counted");
}

/* ---- rule 8: the way back ---- */

/* The switch of the piece the record names, set to nought by the address on record: for a piece this start does not hold as
 * its own (an earlier build's). One whole word, inside the block on record, that holds a step now. 1 when it holds nought. */
static int switch_off_on_record(void)
{
    u32 holds = 0, nought = 0, mark = 0;
    int memory;
    if (!record.switch_at) return 1;
    if ((record.switch_at & 3) || record.switch_at < record.block + 8u || record.switch_at - record.block >= BLOCK_BYTES) return 0;
    /* Only where a piece's table stands around it: its mark, two words in front of the switch in every build's table
     * (inside/piece.h). */
    memory = memory_is(record.switch_at - 8u, 12, BLOCK_BELOW);
    if (memory < 0) return 0; /* the system could not be asked: looked at again */
    if (memory == 1 && (!get_word(record.switch_at, &holds) || !get_word(record.switch_at - 8u, &mark))) return 0;
    if (!memory || mark != PIECE_MARK) {
        /* No piece's table stands there: the phone program is another one than the record's, with its number (as after a start
         * of the unit), or the memory was given back. A word there is not ours to write, whatever it holds (the reader of
         * 2026-12-31, finding 2: until version 0.10 a word that held 1, 2 or 3 was set to nought). */
        log_line("second: the way back: no piece's table stands at the switch on record (at %x): its phone program is gone; nothing is written "
                 "there, and the switch is taken off the record", record.switch_at);
        record.switch_at = 0;
        return 1;
    }
    if (!holds) return 1;
    if (holds > PIECE_CLEARS) return 0; /* no step stands there: it is no switch of this program's, and is not written */
    return write(record.switch_at, &nought, 4) && get_word(record.switch_at, &holds) && !holds;
}

/* One pointer on the way back: put back to the library's own where it holds exactly what the record says was written. */
static int back_one(int which, uptr at, u32 holds, u32 ours, u32 own)
{
    static const char *const names[3] = {"the phone link's pointer for a single value", "the phone link's pointer for a new session",
                                         "the session's pointer for the end of a set-up"};
    if (holds == own || !holds) return PUT_HELD; /* the library's own, or not filled yet: as it should be */
    if (ours && holds == ours) return pointer_put(at, own, ours);
    if (second.unknown_said[which] != holds) {
        second.unknown_said[which] = holds;
        log_line("second: the way back: %s (at %P) holds %x, which is neither the library's own (%x) nor what this program wrote (%x): it is "
                 "left as it stands, and the record goes on saying that pointers may be led", names[which], at, holds, own, ours);
    }
    return PUT_UNKNOWN;
}

/* Everything back, as far as it can be put back now, from the record (rule 8). 1 when nothing is left on record. */
static int everything_back(void)
{
    static Seen s;
    u32 waited, own_property, own_made, own_setup;
    int a = PUT_HELD, b = PUT_HELD, c = PUT_HELD;
    if (prog.proven != 1 || prog.library != 1) return !record.led;
    if (!second.block && record.program == prog.id && record.block && record.piece == PIECE_IMAGE_SUM && block_is_ours(record.block) == 0) {
        /* The record names this build's own piece, and what lies at its place in this phone program is not that piece: the
         * record is of a phone program that is gone, with this one's number (block_ready says why that is what it means).
         * Nothing of ours is in this phone program: nothing is written, and the record is dropped. */
        log_line("second: the way back: the record names this program's own piece at %x, and what lies there in this phone program is not that "
                 "piece: the record is of a phone program that is gone, and is dropped; nothing is written by it", record.block);
        record.program = record.block = record.piece = record.led = 0;
        record.property = record.made = record.setup = record.switch_at = 0;
        record_save();
        return 1;
    }
    second.back = 1;
    own_property = prog.base + AT_ORIGINAL_PROPERTY, own_made = prog.base + AT_ORIGINAL_SESSION, own_setup = prog.base + AT_ORIGINAL_SETUP;
    /* The switch first: from here the piece passes everything on, and its reader ends. This start's own piece, and the one the
     * record names where that is another. */
    if (second.block) {
        table_put(level, 0);
        table_put(stop, 1);
        second.level = 0;
    }
    if (record.program == prog.id && record.switch_at && (!second.block || record.switch_at != (u32)TABLE_AT(level)) && !switch_off_on_record()) {
        if (!second.switch_said)
            log_line("second: the way back: the switch of the piece on record (at %x) could not be set to nought: the record stands", record.switch_at);
        second.switch_said = 1;
        record_save();
        second.back = 0;
        return 0;
    }
    if (record.led && record.program != prog.id) {
        record.led = 0; /* the record is of another phone program: nothing of it is in this one */
    } else if (record.led && !record.block) {
        record.led = 0; /* no block of ours in this phone program: no pointer of it can lead to one */
    } else if (record.led && look(&s)) {
        if (s.server) {
            a = back_one(0, s.server + SERVER_PROPERTY, s.property, record.property, own_property);
            b = back_one(1, s.server + SERVER_SESSION_MADE, s.made, record.made, own_made);
        }
        if (s.session) c = back_one(2, s.session + PIECE_SESSION_SETUP, s.setup, record.setup, own_setup);
        if (a == PUT_WRITTEN || b == PUT_WRITTEN || c == PUT_WRITTEN)
            log_line("second: the way back: the piece passes everything on, and the pointers hold the library's own addresses again%s%s%s",
                     a == PUT_WRITTEN ? "; the one for a single value written" : "", b == PUT_WRITTEN ? "; the one for a new session written" : "",
                     c == PUT_WRITTEN ? "; the session's one written" : "");
        if (a >= PUT_HELD && b >= PUT_HELD && c >= PUT_HELD) record.led = 0;
        /* The reader is given a second to end: it closes its own sockets. */
        for (waited = 0; second.block && waited < 1000 && s.table.readers; waited += 50) {
            os_sleep(50);
            if (!look(&s)) break;
        }
    }
    if (!record.led) record.property = record.made = record.setup = 0;
    record_save();
    second.back = 0;
    return !record.led;
}

/* ---- the thread ---- */

static void status_out(void);

static struct {
    u32 opened_at, known, missed, proved_at, withdrawn_at, alive_wrote;
} run;

/* One turn of the work with the phone program. It answers how long to wait before the next; *looked: the phone program's
 * places were read in this turn. */
static u32 one_turn(u32 now, int *looked)
{
    static Seen s;
    int opened;
    *looked = 0;
    if (!prog.handle || now - run.opened_at >= 2000) {
        run.opened_at = now;
        opened = prog_open();
        if (opened != PROG_OPEN) {
            if (opened == PROG_NONE) run.known = 0;
            return 250;
        }
    }
    if (prog.id != run.known) {
        /* Another phone program than the one before: nothing of the old one holds for it, and its block went with it. */
        run.known = prog.id;
        told_is_lost("the phone program is another one than the phone was told in");
        memset(&link, 0, sizeof link);
        memset(&ring, 0, sizeof ring);
        stream_stands = 0;
        second.block = 0;
        second.placed = 0;
        second.level = 0;
        /* A phone program that has ended refuses every write, and our clock is written into the piece's table four times a
         * second: three refusals come before the list of programs says that it is gone. That standing down was for the old
         * phone program; for the new one everything is begun anew, this as well (the reader of 2026-12-31, finding 3). One that
         * stood down for anything else stays so. */
        second.refused = 0;
        if (second.down_by_refusals) {
            second.down_by_refusals = 0;
            second.stood_down = 0;
            log_line("second: the writes that were refused were into a phone program that has ended: this start writes again, into the new one");
        }
        if (record.program && record.program != prog.id) {
            record.program = record.block = record.piece = record.led = 0;
            record.property = record.made = record.setup = record.switch_at = 0;
            record_save();
        }
        log_line("second: the phone program is %08x", prog.id);
    }
    if (!prog.proven) prog_prove();
    if (prog.proven == 1 && !prog.library && now - run.proved_at >= 500) {
        run.proved_at = now ? now : 1;
        library_prove();
    }
    if (prog.proven != 1 || prog.library != 1) return prog.proven < 0 || prog.library < 0 ? 1000 : 100;
    if (!second.block && !block_ready()) return 1000;
    /* The piece's rule 6: this program's clock, written for it at every look, and no less often than twenty times in the time
     * the piece goes on without it. */
    if (now - run.alive_wrote >= second_times.alone / 20) {
        run.alive_wrote = now;
        table_put(alive_at, now);
    }
    if (!look(&s)) {
        if (++run.missed >= 200) {
            log_line("second: the phone program's places could not be read for a while: let go, and looked for again");
            prog_close("its places could not be read");
            run.missed = 0;
        }
        return second_times.look;
    }
    run.missed = 0;
    *looked = 1;
    if (link.server && s.server != link.server) link_ends(&s, now);
    if (s.server && !link.server) link_begins(&s, now);
    level_follows(&s);
    if (link.server) {
        lead(&s, now);
        follow(&s, now);
    }
    if (second.stood_down && !second.back && record.led && (!run.withdrawn_at || now - run.withdrawn_at >= 2000)) {
        /* Stood down: the way back at once; one that could not be made is tried again every two seconds, and said once. */
        int back = everything_back();
        if (!run.withdrawn_at || back)
            log_line("second: stood down: the way back is made now, %s", back ? "and everything is put back" : "and the pointers stay on record; it is tried again");
        run.withdrawn_at = now ? now : 1;
    }
    return link.server ? second_times.look : second_times.idle;
}

static u32 second_run(void *unused)
{
    SecondMeeting *m;
    u32 now, wait = 0, turned_at = 0, nap;
    int looked = 0, turned;
    HANDLE alone = NULL;
    (void)unused;
    log_line("second: the second keeper begins; the stick allows step %u", second.allowed);
    if (os.CreateMutexW && os.WaitForSingleObject && os.ReleaseMutex) {
        u32 got = WAIT_TIMED_OUT;
        alone = os.CreateMutexW(NULL, 0, ONE_SECOND);
        if (alone) got = os.WaitForSingleObject(alone, 0);
        if (got != WAIT_GOT && got != WAIT_GOT_FROM_THE_DEAD) {
            log_line("second: another copy of this program keeps the second screen already: this one does not, and ends");
            if (alone && os.CloseHandle) os.CloseHandle(alone);
            second.running = 0;
            return 0;
        }
    }
    if (!message) message = mem_get(BLOCK_MESSAGE_ROOM + 16);
    memset(&plane, 0, sizeof plane);
    memset(&run, 0, sizeof run);
    now = os_ticks();
    m = second.allowed >= SECOND_DECODES ? second_meeting(1) : NULL;
    if (second.allowed >= SECOND_DECODES && !m)
        log_line("second: the meeting place with the face could not be had (error %u): nothing is handed to the face by this start, and steps 4 "
                 "and 5 cannot be taken", os.GetLastError ? os.GetLastError() : 0);
    if (m) {
        /* What stands there of a face is from before this start: a face counts as living when its count moves from here, and
         * only a picture it draws from here on is led to. */
        plane.face_count = m->face_count;
        plane.floor = m->turn;
    }
    if (plane2_on_record()) plane_back(now, "it was left on record by a start of this program before this one");
    record_load();
    if (record.telling) {
        /* Rule 5: a start before this one ended out of order while a phone that had been told had not yet stayed. */
        record.telling = 0;
        record.fails++;
        record_save();
        log_line("second: on record: a start of this program before this one ended while a phone that had been told of the second screen had "
                 "not yet stayed. Counted against the step: %u in a row", record.fails);
    }
    log_line("second: on record: the highest step that has held is %u; the way of declaring %u; %u phones in a row that were told of the second "
             "screen did not stay%s", record.reached, record.way, record.fails,
             record.tripped ? "; THIS PIECE SWITCHED ITSELF OFF in a start before this one, and no phone is told of a second screen by it" : "");
    if (record.tripped) log_line("second: on record: why it switched itself off: %s", trip_text(record.tripped));
    second.began = 1;
    while (!second.stop && message) {
        now = os_ticks();
        turned = !turned_at || now - turned_at >= wait;
        if (turned) {
            turned_at = now ? now : 1;
            wait = one_turn(now, &looked);
        }
        /* The plane in every turn, whether or not the phone program could be looked at in it. */
        plane_follows(now, turned && looked);
        second.status.led = link.led;
        status_out();
        nap = wait;
        if (nap > 100 && plane2_on_record()) nap = 100; /* while anything of ours may stand in the plane it is looked at ten times a second at the least */
        os_sleep(nap);
    }
    now = os_ticks();
    plane.back_at = 0;
    plane.back_said = 0; /* (said once more, here: this is how it is left) */
    plane_back(now, "the second keeper ends");
    plane_status();
    if (record.telling) {
        record.telling = 0; /* an end in order is nothing that counts against a step */
        record_save();
    }
    log_line("second: the second keeper ends: %s", everything_back() ? "the piece passes everything on, and the pointers are the library's own"
                                                                      : "the pointers could not be put back, and stay on record for the next way back");
    second.status.allowed = 0;
    second.status.led = 0;
    status_out();
    if (alone) {
        os.ReleaseMutex(alone);
        if (os.CloseHandle) os.CloseHandle(alone);
    }
    second.running = 0;
    return 0;
}

int second_start(u32 allowed)
{
    static ThreadStart start = {second_run, NULL};
    u32 waited;
    if (second.running || !allowed) return second.running;
    memset(&second.status, 0, sizeof second.status);
    memset(&link, 0, sizeof link);
    memset(&ring, 0, sizeof ring);
    second.allowed = allowed > SECOND_STEPS ? SECOND_STEPS : allowed;
    second.stop = 0;
    second.stood_down = 0;
    second.back = 0;
    second.refused = 0;
    second.began = 0;
    second.tripped_said = second.older_said = second.switch_said = 0;
    memset(second.unknown_said, 0, sizeof second.unknown_said);
    stream_stands = 0;
    second.running = 1;
    if (!os_thread(&start)) {
        second.running = 0;
        log_line("second: the second keeper's thread could not be started");
    } else {
        for (waited = 0; second.running && !second.began && waited < 2000; waited += 10) os_sleep(10);
    }
    return second.running;
}

int second_running(void)
{
    return second.running;
}

int second_on_record(void)
{
    return (record.led ? 1 : 0) + plane2_on_record();
}

int second_end(void)
{
    u32 waited;
    if (!second.running) return 1;
    second.stop = 1;
    for (waited = 0; second.running && waited < 10000; waited += 20) os_sleep(20);
    if (second.running) log_line("second: the second keeper's thread did not end within 10 s");
    return !second.running;
}

/* What the plan's line "restore" does when no second keeper runs: pointers that an earlier life left led are put back.
 * 1 when nothing is left on record. */
int second_way_back(void)
{
    HANDLE alone = NULL;
    int opened, done = 0, plane_done = 1;
    if (second.running) return 0;
    if (plane2_on_record()) {
        plane_done = plane2_back(); /* (plane2.inc says in the log what it found in the plane and what it wrote) */
        log_line("second: on record from before: an address of this program's may stand in the driver display's plane: %s",
                 plane_done ? "nothing of this program's stands in it now" : "it could not be put back now, and stays on record");
    }
    if (!record_load() || !record.led) return plane_done;
    if (os.CreateMutexW && os.WaitForSingleObject && os.ReleaseMutex) {
        u32 got = WAIT_TIMED_OUT;
        alone = os.CreateMutexW(NULL, 0, ONE_SECOND);
        if (alone) got = os.WaitForSingleObject(alone, 0);
        if (got != WAIT_GOT && got != WAIT_GOT_FROM_THE_DEAD) {
            if (alone && os.CloseHandle) os.CloseHandle(alone);
            return 0;
        }
    }
    log_line("second: on record from before: the phone link's pointers may lead to the piece at %x, in the phone program %08x", record.block,
             record.program);
    opened = prog_open();
    if (opened == PROG_UNKNOWN) {
        log_line("second: whether that phone program still runs could not be told: the record stands");
    } else if (opened == PROG_NONE || prog.id != record.program) {
        log_line("second: that phone program is gone: what was led in it went with it");
        record.program = record.block = record.piece = record.led = 0;
        record.property = record.made = record.setup = record.switch_at = 0;
        record_save();
        done = 1;
    } else {
        /* From the record alone (rule 8): the block need not be one this build takes for its own. */
        if (!prog.proven) prog_prove();
        if (prog.proven == 1 && library_prove()) {
            second.block = record.block && record.piece == PIECE_IMAGE_SUM && block_is_ours(record.block) == 1 ? record.block : 0;
            second.stood_down = 0;
            second.switch_said = 0;
            memset(second.unknown_said, 0, sizeof second.unknown_said);
            done = everything_back();
            second.block = 0;
        }
    }
    if (prog.handle && os.CloseHandle) os.CloseHandle(prog.handle);
    memset(&prog, 0, sizeof prog);
    if (alone) {
        os.ReleaseMutex(alone);
        if (os.CloseHandle) os.CloseHandle(alone);
    }
    return done && plane_done;
}

/* ---- what the face is handed (the design, section 1: only this copy of the program touches the phone program) ---- */

static void status_out(void)
{
    SecondMeeting *m = second.allowed >= SECOND_DECODES ? second_meeting(1) : NULL;
    second.status.allowed = second.running ? second.allowed : 0;
    second.status.level = second.level == 0xFFFFFFFFu ? 0 : second.level;
    second.status.reached = record.reached;
    second.status.placed = second.placed;
    second.status.stood_down = second.stood_down;
    second.status.way = record.way;
    second.status.ended = record.fails >= 2 ? 1u : record.tripped ? 2u : record.way >= 3 ? 3u : 0u;
    second.status.phone = second.running && plane.phone ? 1u : 0u;
    second.status.unknown = prog.proven == -1 || prog.library == -1 ? 1u : 0u;
    if (m) {
        m->status = second.status;
        m->keeper_count++;
    }
}

/* The driver's own word to try anew (second.h). */
int second_forgiven(void)
{
    if (second.running) return 0;
    record_load();
    if (record.fails || record.tripped || record.way != 1 || record.telling) {
        log_line("second: the driver has switched the map in the driver display on again: what the record held against the second screen is set "
                 "to nought (%u phones in a row that did not stay; the piece switched off for reason %u; the way of declaring %u)", record.fails,
                 record.tripped, record.way);
        record.fails = 0;
        record.tripped = 0;
        record.telling = 0;
        record.way = 1;
        record_save();
    }
    return !record.fails && !record.tripped && record.way == 1;
}

void second_status(SecondStatus *out)
{
    *out = second.status;
}

#endif
