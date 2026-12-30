/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* A made-up phone link library for the piece of version 0.9 (src/inside/piece.c) to run against on a PC: its objects, its
 * routines by the places they have in the unit's library, its secrecy, and the stream a made-up phone sends. Two test
 * programs are built on it: tests/piece_harness.c (the piece's logic alone, step by step) and tests/second_harness.c (the
 * piece together with the part of the program that places it and reads what it leaves, src/second.c).
 *
 * The piece keeps every address in a word of 32 bits. So everything it is handed an address of lies in one stretch of
 * memory that the test program asks the system for below four gigabytes (`BLOCK`). The library's objects are numbers, not
 * addresses, and its routines are numbers too: where the library lies (`world.library`) plus the place of each routine in
 * the unit's library. A routine called by any other number is a violation.
 *
 * What it is strict about: a routine called with something this file does not know prints a line that begins with
 * VIOLATION, and so does an address outside the stretch, an object let go of that the piece did not make, and one it made
 * and kept.
 *
 * The file that includes this one gives: WORLD_LOCK() and WORLD_UNLOCK() (nothing, where one thread runs everything), and
 * harness_call(), which is asked for every routine that is not the library's own (the system's and the network's). */

typedef unsigned long long u64;
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef unsigned short wch;

__declspec(dllimport) void *GetStdHandle(u32 which);
__declspec(dllimport) int WriteFile(void *file, const void *bytes, u32 count, u32 *written, void *overlapped);
__declspec(dllimport) void *VirtualAlloc(void *address, u64 size, u32 kind, u32 protection);
__declspec(dllimport) void ExitProcess(u32 code);
__declspec(dllimport) wch *GetCommandLineW(void);

/* ---- printing ---- */

static char line[16384];
static u32 line_n, violations;

static void flush(void)
{
    u32 written = 0;
    WORLD_LOCK();
    if (line_n) WriteFile(GetStdHandle((u32)-11), line, line_n, &written, 0);
    line_n = 0;
    WORLD_UNLOCK();
}

static void put(const char *text)
{
    WORLD_LOCK();
    while (*text) {
        if (line_n >= sizeof line - 1) flush();
        line[line_n++] = *text++;
    }
    WORLD_UNLOCK();
}

static void put_number(u64 value, u32 base)
{
    char digits[24];
    int n = 0;
    do {
        u32 d = (u32)(value % base);
        digits[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
        value /= base;
    } while (value);
    while (n) {
        char one[2] = {digits[--n], 0};
        put(one);
    }
}

static void say(const char *what, u64 number)
{
    WORLD_LOCK();
    put(what);
    put_number(number, 10);
    put("\n");
    WORLD_UNLOCK();
}

static void violation(const char *what, u64 number)
{
    WORLD_LOCK();
    violations++;
    put("VIOLATION: ");
    put(what);
    put(" (");
    put_number(number, 16);
    put(")\n");
    WORLD_UNLOCK();
}

static void give_up(void)
{
    flush();
    ExitProcess(3);
}

/* ---- the stretch of memory in which an address is a word ---- */

#define BLOCK 0x30000000u
#define BLOCK_SIZE 0x00800000u
#define STACK_AT (BLOCK + 0x00010000u)
#define SESSION_AT (BLOCK + 0x00020000u)
#define OTHER_SESSION_AT (BLOCK + 0x00030000u) /* a session that is not the one the second stream belongs to */
#define CLIENT_AT (BLOCK + 0x00040000u) /* the host's own object for the phone link: the session at 4 */
#define SERVER_AT (BLOCK + 0x00050000u)
#define UP_WORD_AT (BLOCK + 0x00058000u) /* the phone program's own word about the phone's session: 4 while its picture is up */

static void *at(u32 address, u32 bytes)
{
    if (address < BLOCK || address + bytes > BLOCK + BLOCK_SIZE || address + bytes < address) {
        violation("an address outside the stretch was handed to a routine", address);
        give_up();
    }
    return (void *)(u64)address;
}

static u32 *word_at(u32 address)
{
    return (u32 *)at(address, 4);
}

static void world_begin(void)
{
    if ((u64)VirtualAlloc((void *)(u64)BLOCK, BLOCK_SIZE, 0x3000, 4) != BLOCK) {
        put("the stretch could not be had below four gigabytes\n");
        flush();
        ExitProcess(2);
    }
}

/* ---- how the library leaves its stack at the two calls into the piece that read it ----
 *
 * Written out here from the library's own instructions (read in our own copy of it; the design, section 2), and NOT taken
 * from the piece's header: a place the piece reads wrongly holds something else here, and a test fails. Everything else in
 * each frame is filled with words that are no address of the stretch and no object. */
#define LIB_FIFTH_WORD 0x00u          /* the property function's call: its fifth word, the host's own object for the phone link (0x1000170C) */
#define LIB_BUILDERS_ANSWER 0x5Cu     /* the builder's own register for the answer, put away by the property function's nine registers and 0x58 bytes */
#define LIB_BUILDERS_RETURN 0x78u     /* and the address the builder is returned to */
#define LIB_SETUP_NAME 0x34u          /* the set-up function: the request's name, or nought, kept here before the call (0x100160CC) */
#define LIB_SETUP_RETURN 0xACu        /* its own return address: the last of nine registers, above 0x8C bytes */
#define LIB_SETUP_CALLERS_REPLY 0xC0u /* its caller's own variable for the reply: the caller's sp+0x10 (0x10008074), above the frame of 0xB0 */
#define LIB_CLIENT_SESSION 0x04u      /* in the host's own object: the session, as the car's own function notes it (0x1007962C) */

static void frame_of_a_question(u32 sp, u32 fifth, u32 answer, u32 returns_to_builder)
{
    u32 i;
    for (i = 0; i < 0x80u; i += 4) *word_at(sp + i) = 0xDEAD0000u + i;
    *word_at(sp + LIB_FIFTH_WORD) = fifth;
    *word_at(sp + LIB_BUILDERS_ANSWER) = answer;
    *word_at(sp + LIB_BUILDERS_RETURN) = returns_to_builder;
}

static void frame_of_a_setup(u32 sp, u32 name_text, u32 reply, u32 own_return)
{
    u32 i;
    for (i = 0; i < 0xD0u; i += 4) *word_at(sp + i) = 0xDEAD0000u + i;
    *word_at(sp + LIB_SETUP_NAME) = name_text;
    *word_at(sp + LIB_SETUP_RETURN) = own_return;
    *word_at(sp + LIB_SETUP_CALLERS_REPLY) = reply;
}

/* ---- the library: where it lies, and the places in it (those of the unit's library, less its base) ---- */

enum {
    O_DICT_NEW = 0x1CA60, O_DICT_SET = 0x1CAF8, O_DICT_SET_NUMBER = 0x2762C, O_DICT_GET = 0x26160, O_DICT_GET_NUMBER = 0x26118,
    O_LIST_NEW = 0x1C6D0, O_LIST_APPEND = 0x1C768, O_LIST_COUNT = 0x1C720, O_LIST_AT = 0x25D54,
    O_KIND_DICT = 0x1CA5C, O_KIND_LIST = 0x1C614, O_KIND_OF = 0x1C5BC, O_RELEASE = 0x1C5E4,
    O_REPLY_ADD = 0x0BEF0, O_SOCKET_LISTEN = 0x543E4, O_STREAM_KEY = 0x0C248,
    O_SECRET_BEGIN = 0x2C264, O_SECRET_HEAD = 0x2C878, O_SECRET_BODY = 0x2C920, O_SECRET_CHECK = 0x2CAF0, O_COMMAND_SEND = 0x0E470,
    O_DICT_KEYS = 0x82E90, O_DICT_VALUES = 0x82EA8, O_LIST_TABLE = 0x82E68,
    O_ORIGINAL_PROPERTY = 0x74540, O_ORIGINAL_SESSION = 0x7956C, O_ORIGINAL_SETUP = 0x74E2C,
    O_RETURN_PROPERTY = 0x01720, O_RETURN_LAST = 0x07594, O_RETURN_SETUP = 0x1622C, O_RETURN_SETUP_CALLER = 0x08080,
    /* the library's own names */
    N_DISPLAYS = 0x7E460, N_UUID = 0x7E39C, N_FEATURES = 0x7EC34, N_FPS = 0x82050, N_WIDE = 0x8200C, N_HIGH = 0x81FF4,
    N_MM_WIDE = 0x82038, N_MM_HIGH = 0x82020, N_MORE_FEATURES = 0x7F5CC, N_VEHICLE = 0x7F410, N_STREAMS = 0x7E8F8, N_TYPE = 0x7E14C,
    N_PORT = 0x81A98, N_STREAM_NUMBER = 0x7FC48, N_PARAMS = 0x7F38C, N_WHOLE_PICTURE = 0x811AC, N_INPUT_DEVICE = 0x82060,
    N_URL = 0x80BFC, N_AUDIO_FORMATS = 0x7E000, N_DEVICE = 0x7E010
};

static const struct { u32 place; const char *text; } names[] = {
    {N_DISPLAYS, "displays"}, {N_UUID, "uuid"}, {N_FEATURES, "features"}, {N_FPS, "maxFPS"},
    {N_WIDE, "widthPixels"}, {N_HIGH, "heightPixels"}, {N_MM_WIDE, "widthPhysical"}, {N_MM_HIGH, "heightPhysical"},
    {N_MORE_FEATURES, "extendedFeatures"}, {N_VEHICLE, "vehicleInformation"}, {N_STREAMS, "streams"}, {N_TYPE, "type"},
    {N_PORT, "dataPort"}, {N_STREAM_NUMBER, "streamConnectionID"}, {N_PARAMS, "params"}, {N_WHOLE_PICTURE, "forceKeyFrame"},
    {N_INPUT_DEVICE, "primaryInputDevice"}, {N_URL, "url"}, {N_AUDIO_FORMATS, "audioFormats"}, {N_DEVICE, "deviceID"},
};

static struct {
    u32 library;               /* where the made-up library lies */
    PieceTable *table;         /* the piece's table, in the stretch */
    u32 entry_setup, entry_thread; /* the piece's own two entries, as the table is to hold them */
    u32 replyfails, socketfails, keyfails; /* a routine of the library fails */
    u32 sockets;               /* how many listening sockets the library has opened */
    u32 listener, port;        /* the newest of them */
    u32 commands;              /* how many commands were sent to the phone */
    u32 commands_whole, commands_show;
    u32 sender_refuses;        /* the library's sender answers an error (its session's own word says it is not ready) */
    u32 sender_late;           /* it refuses so many commands, and then takes them */
    u64 stream_number;         /* the number of the second stream, as the phone's request has it */
} world;

#define L(place) (world.library + (u32)(place))

/* ---- the library's objects ---- */

enum { K_LIST = 1, K_DICT = 5, K_NUMBER = 6, K_TEXT = 7 };
#define OBJECTS 4000
#define ENTRIES 24
#define HANDLE_FIRST 0x52000000u
typedef struct {
    int kind, held, pieces; /* held: how many hold it; pieces: 1 while the piece holds the one it made */
    u32 count, key[ENTRIES], value[ENTRIES];
    u64 number;
} Object;
static Object objects[OBJECTS];
static u32 object_count, by_piece; /* by_piece: objects are being made by the piece (inside a call from it) */

static int is_object(u32 handle)
{
    return handle >= HANDLE_FIRST && handle < HANDLE_FIRST + OBJECTS * 16u && !(handle & 15u) && (handle - HANDLE_FIRST) / 16u < object_count;
}

static Object *object(u32 handle)
{
    if (!is_object(handle)) {
        violation("something that is no object of the library was handed to a routine", handle);
        give_up();
    }
    return &objects[(handle - HANDLE_FIRST) / 16u];
}

static u32 make(int kind)
{
    Object *o;
    if (object_count >= OBJECTS) {
        violation("the made-up library has no room for another object", object_count);
        give_up();
    }
    o = &objects[object_count];
    o->kind = kind;
    o->held = 1;
    o->pieces = by_piece ? 1 : 0;
    return HANDLE_FIRST + 16u * object_count++;
}

/* A text: one of the library's own names, or one of the piece's own, which has to have the form of a constant name. */
static const char *text_of(u32 handle)
{
    u32 i, table = (u32)(u64)world.table;
    PieceName *own;
    for (i = 0; i < sizeof names / sizeof names[0]; i++)
        if (L(names[i].place) == handle) return names[i].text;
    if (table && handle >= table && handle < table + sizeof(PieceTable)) {
        own = (PieceName *)at(handle, sizeof(PieceName));
        if (own->mark != PIECE_NAME_MARK || own->count != PIECE_NAME_COUNT) violation("a name of the piece's own that has not the form of a constant name", handle);
        return own->text;
    }
    return 0;
}

static int same_key(u32 a, u32 b)
{
    const char *x = text_of(a), *y = text_of(b);
    if (a == b) return 1;
    if (!x || !y) return 0;
    while (*x && *x == *y) x++, y++;
    return *x == *y;
}

static void hold(u32 handle)
{
    if (is_object(handle)) object(handle)->held++;
}

static void set(u32 dict, u32 key, u32 value)
{
    Object *d = object(dict);
    u32 i;
    if (d->kind != K_DICT) violation("a value was put into something that is no dictionary", dict);
    if (!text_of(key)) violation("a key that is no text", key);
    if (!is_object(value) && !text_of(value)) violation("a value that is neither an object nor a text", value);
    for (i = 0; i < d->count; i++)
        if (same_key(d->key[i], key)) break;
    if (i == d->count) {
        if (d->count >= ENTRIES) {
            violation("a dictionary of the made-up library is full", dict);
            return;
        }
        d->count++;
    }
    d->key[i] = key;
    d->value[i] = value;
    hold(value);
}

static u32 get(u32 dict, u32 key)
{
    Object *d = object(dict);
    u32 i;
    for (i = 0; i < d->count; i++)
        if (same_key(d->key[i], key)) return d->value[i];
    return 0;
}

static void append(u32 list, u32 value)
{
    Object *l = object(list);
    if (l->kind != K_LIST) violation("something was appended to what is no list", list);
    if (l->count >= ENTRIES) {
        violation("a list of the made-up library is full", list);
        return;
    }
    l->value[l->count++] = value;
    hold(value);
}

static u32 number_object(u64 value)
{
    u32 n = make(K_NUMBER);
    object(n)->number = value;
    return n;
}

static void show(u32 handle)
{
    Object *o;
    u32 i;
    const char *text = text_of(handle);
    if (text) {
        put("\"");
        put(text);
        put("\"");
        return;
    }
    o = object(handle);
    if (o->kind == K_NUMBER) {
        put_number(o->number, 10);
    } else if (o->kind == K_LIST) {
        put("[");
        for (i = 0; i < o->count; i++) {
            if (i) put(", ");
            show(o->value[i]);
        }
        put("]");
    } else {
        put("{");
        for (i = 0; i < o->count; i++) {
            if (i) put(", ");
            show(o->key[i]);
            put(": ");
            show(o->value[i]);
        }
        put("}");
    }
}

static void show_as(const char *what, u32 handle)
{
    WORLD_LOCK();
    put(what);
    put(": ");
    show(handle);
    put("\n");
    WORLD_UNLOCK();
}

static u32 objects_kept(void)
{
    u32 i, held = 0;
    for (i = 0; i < object_count; i++) held += objects[i].pieces != 0;
    return held;
}

/* ---- the made-up secrecy: of the same shape as the library's, and it fails when anything is out of step ---- */

typedef struct {
    u32 stage, sum, done, left_at, left;
    u8 key[32], counter[8];
} Secret;

static u8 pad(const Secret *s, u32 i)
{
    return (u8)(s->key[i & 31] + s->counter[i & 7] * 3u + (u8)(i * 7u) + (u8)(i >> 8));
}

static u32 mix(u32 sum, u8 byte)
{
    return (sum ^ byte) * 16777619u;
}

static void stream_key_of(u64 number, u8 *key)
{
    u32 i;
    for (i = 0; i < 32; i++) key[i] = (u8)((number >> ((i & 7) * 8)) ^ (0xA5u + i));
}

/* One message as the made-up phone sends it, written to `out`: the head, and the body, a picture's in secret under the
 * stream's key and the picture's place in the row of pictures. Returns how many bytes it is. */
static u32 phone_message(u8 *out, u32 kind, u32 body_bytes, int secret, u32 number, int spoil, u32 said_length)
{
    Secret s;
    u8 *head = out, *body = head + PIECE_HEAD;
    u32 i, total = secret ? body_bytes + PIECE_CHECK : body_bytes, sum = 2166136261u, check;
    for (i = 0; i < PIECE_HEAD; i++) head[i] = (u8)(i * 3u + kind);
    if (said_length) total = said_length;
    head[0] = (u8)total, head[1] = (u8)(total >> 8), head[2] = (u8)(total >> 16), head[3] = (u8)(total >> 24);
    head[4] = (u8)kind;
    if (said_length) return PIECE_HEAD; /* a head that says more than will ever come */
    for (i = 0; i < body_bytes; i++) body[i] = (u8)(i * 31u + number * 17u + kind);
    if (secret) {
        stream_key_of(world.stream_number, s.key);
        for (i = 0; i < 8; i++) s.counter[i] = (u8)((u64)number >> (i * 8)); /* the piece counts in eight bytes, lowest first */
        for (i = 0; i < PIECE_HEAD; i++) sum = mix(sum, head[i]);
        for (i = 0; i < body_bytes; i++) sum = mix(sum, body[i]);
        for (i = 0; i < 32; i++) sum = mix(sum, s.key[i]);
        for (i = 0; i < 8; i++) sum = mix(sum, s.counter[i]);
        for (i = 0; i < body_bytes; i++) body[i] ^= pad(&s, i);
        check = sum;
        for (i = 0; i < PIECE_CHECK; i++) body[body_bytes + i] = (u8)(check >> ((i & 3) * 8)) ^ (u8)i;
        if (spoil) body[body_bytes / 2] ^= 0x40;
    }
    return PIECE_HEAD + total;
}

/* The checksum of a clear picture's bytes as the made-up phone made them, for a reader of the ring to compare with. */
__attribute__((unused)) static u32 clear_sum(u32 kind, u32 body_bytes, u32 number)
{
    u32 i, sum = 2166136261u;
    for (i = 0; i < body_bytes; i++) sum = mix(sum, (u8)(i * 31u + number * 17u + kind));
    return sum;
}

/* ---- the calls ---- */

static u32 harness_call(u32 routine, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, int *known);

static u32 lookup_error(u32 address, u32 value)
{
    *word_at(address) = value;
    return 0;
}

pu64 piece_call_wide(pu32 routine, pu32 a, pu32 b, pu32 c)
{
    u32 found;
    pu64 answer = 0;
    (void)c;
    WORLD_LOCK();
    if (routine != L(O_DICT_GET_NUMBER)) {
        violation("a routine that answers in two words was called that is none", routine);
    } else {
        found = get(a, b);
        if (found && is_object(found) && object(found)->kind == K_NUMBER) answer = object(found)->number;
    }
    WORLD_UNLOCK();
    return answer;
}

static u32 library_call(u32 place, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g)
{
    u32 found, i, n;
    Secret *s;
    u8 *bytes, *out;
    switch (place) {
    case O_DICT_NEW:
        if (a || b || c != L(O_DICT_KEYS) || d != L(O_DICT_VALUES)) violation("a dictionary made with other tables than the library's own", c);
        by_piece = 1;
        found = make(K_DICT);
        by_piece = 0;
        return found;
    case O_LIST_NEW:
        if (a || b || c != L(O_LIST_TABLE)) violation("a list made with another table than the library's own", c);
        by_piece = 1;
        found = make(K_LIST);
        by_piece = 0;
        return found;
    case O_DICT_SET:
        set(a, b, c);
        return 0;
    case O_DICT_SET_NUMBER:
        found = number_object((u64)c | (u64)d << 32);
        set(a, b, found);
        object(found)->held--; /* the dictionary holds it now, and nobody else */
        return 0;
    case O_DICT_GET:
        if (!is_object(a) || object(a)->kind != K_DICT) violation("a value was asked of what is no dictionary", a);
        found = get(a, b);
        if (!found) return lookup_error(d, 0xFFFFE5C6u);
        if (!is_object(found) || (u32)object(found)->kind != c) return lookup_error(d, 0xFFFFE5C5u);
        *word_at(d) = 0;
        return found;
    case O_LIST_APPEND:
        if (!is_object(b) && !text_of(b)) violation("something appended that is neither an object nor a text", b);
        append(a, b);
        return 0;
    case O_LIST_COUNT:
        if (object(a)->kind != K_LIST) violation("the count was asked of what is no list", a);
        return object(a)->count;
    case O_LIST_AT:
        if (object(a)->kind != K_LIST || b >= object(a)->count) return lookup_error(d, 0xFFFFE5C6u);
        found = object(a)->value[b];
        if (!is_object(found) || (u32)object(found)->kind != c) return lookup_error(d, 0xFFFFE5C5u);
        *word_at(d) = 0;
        return found;
    case O_KIND_OF: /* the library reads the thing's first two bytes and answers nought for what is no object of its own */
        if (text_of(a)) return K_TEXT;
        if (!is_object(a)) {
            violation("the kind was asked of something that is neither an object nor a text of the library", a);
            return 0;
        }
        return (u32)object(a)->kind;
    case O_KIND_DICT:
        return K_DICT;
    case O_KIND_LIST:
        return K_LIST;
    case O_RELEASE:
        if (text_of(a)) return 0; /* a constant: neither counted nor let go */
        if (!object(a)->pieces) violation("the piece let go of an object that it did not make, or twice", a);
        object(a)->pieces = 0;
        object(a)->held--;
        return 0;
    case O_REPLY_ADD:
        if (world.replyfails) return 0xFFFFE5B9u;
        found = get(a, L(N_STREAMS));
        if (!found) {
            found = make(K_LIST);
            set(a, L(N_STREAMS), found);
            object(found)->held--;
        }
        append(found, b);
        return 0;
    case O_SOCKET_LISTEN:
        if (a != 23 || b != 1 || c != 6 || d != 0 || f != PIECE_SOCKET_ROOM)
            violation("the listening socket was asked for with other things than the library asks its own with", a);
        if (world.socketfails) return 0xFFFFE5B8u;
        world.port = 49300 + world.sockets;
        world.listener = 0x700 + 16 * world.sockets;
        world.sockets++;
        *word_at(e) = world.port;
        *word_at(g) = world.listener;
        return 0;
    case O_STREAM_KEY:
        if (a != SESSION_AT || d || e || f != 32) violation("the stream's key was asked for with other things than the library asks its own with", f);
        if (((u64)b | (u64)c << 32) != world.stream_number) violation("the stream's key was asked for with another number than the request's", b);
        if (world.keyfails) return 0xFFFFE5B7u;
        stream_key_of(world.stream_number, (u8 *)at(g, 32));
        return 0;
    case O_SECRET_BEGIN:
        s = (Secret *)at(a, sizeof(Secret));
        bytes = (u8 *)at(b, 32);
        for (i = 0; i < 32; i++) s->key[i] = bytes[i];
        bytes = (u8 *)at(c, 8);
        for (i = 0; i < 8; i++) s->counter[i] = bytes[i];
        s->stage = 1;
        s->sum = 2166136261u;
        s->done = 0;
        return 0;
    case O_SECRET_HEAD:
        s = (Secret *)at(a, sizeof(Secret));
        if (s->stage != 1 || c != PIECE_HEAD) violation("the head was given to the secrecy out of its turn, or not whole", c);
        bytes = (u8 *)at(b, c);
        for (i = 0; i < c; i++) s->sum = mix(s->sum, bytes[i]);
        s->stage = 2;
        return 0;
    case O_SECRET_BODY:
        s = (Secret *)at(a, sizeof(Secret));
        if (s->stage != 2) violation("the body was given to the secrecy out of its turn", s->stage);
        n = c & ~63u; /* whole stretches of 64 now; the rest when the check is asked for, as a routine of this kind does */
        bytes = (u8 *)at(b, c ? c : 1);
        out = (u8 *)at(d, c ? c : 1);
        for (i = 0; i < n; i++) {
            out[i] = bytes[i] ^ pad(s, i);
            s->sum = mix(s->sum, out[i]);
        }
        s->done = n;
        s->left_at = b + n;
        s->left = c - n;
        s->stage = 3;
        return n;
    case O_SECRET_CHECK:
        s = (Secret *)at(a, sizeof(Secret));
        if (s->stage != 3) violation("the check was asked of the secrecy out of its turn", s->stage);
        if (b != s->left_at) violation("the rest of the body was not asked for where the first part ended", b);
        n = s->left;
        bytes = (u8 *)at(s->left_at, n ? n : 1);
        for (i = 0; i < n; i++) {
            bytes[i] ^= pad(s, s->done + i);
            s->sum = mix(s->sum, bytes[i]);
        }
        for (i = 0; i < 32; i++) s->sum = mix(s->sum, s->key[i]);
        for (i = 0; i < 8; i++) s->sum = mix(s->sum, s->counter[i]);
        bytes = (u8 *)at(c, PIECE_CHECK);
        found = 0;
        for (i = 0; i < PIECE_CHECK; i++)
            if (bytes[i] != ((u8)(s->sum >> ((i & 3) * 8)) ^ (u8)i)) found = 0xFFFFE5A0u;
        *word_at(d) = found;
        s->stage = 0;
        return n;
    case O_COMMAND_SEND:
        if (a != SESSION_AT || c || d) violation("a command was sent with other things than the library sends its own with", a);
        if (*word_at(CLIENT_AT + LIB_CLIENT_SESSION) != SESSION_AT) violation("a command was sent to a session that is not the phone link's own any more", a);
        if (*word_at(UP_WORD_AT) < 2 || *word_at(UP_WORD_AT) > 4) violation("a command was sent while the phone program's own word says that no phone is there", *word_at(UP_WORD_AT));
        if (world.sender_refuses) return 0xFFFFE5B6u;
        if (world.sender_late) {
            world.sender_late--;
            return 0xFFFFE5B6u;
        }
        world.commands++;
        found = get(b, L(N_TYPE));
        if (found == L(N_WHOLE_PICTURE)) world.commands_whole++;
        else world.commands_show++;
        show_as("command", b);
        return 0;
    default:
        violation("a routine was called at a place of the library where the made-up one has none", place);
        return 0;
    }
}

pu32 piece_call(pu32 routine, pu32 a, pu32 b, pu32 c, pu32 d, pu32 e, pu32 f, pu32 g)
{
    int known = 0;
    u32 answer = harness_call(routine, a, b, c, d, e, f, g, &known); /* the system's and the network's: they may wait, and are not under the lock */
    if (known) return answer;
    WORLD_LOCK();
    if (routine < world.library || routine - world.library >= 0xAD000u) {
        violation("a routine was called that is neither the library's nor the system's", routine);
        answer = 0;
    } else {
        answer = library_call(routine - world.library, a, b, c, d, e, f, g);
    }
    WORLD_UNLOCK();
    return answer;
}

/* ---- the table as a test fills it by itself (the program's own filling is src/second.c, tried by tests/second_harness.c) ---- */

__attribute__((unused)) static void name(PieceName *into, const char *text)
{
    u32 i = 0;
    into->mark = PIECE_NAME_MARK;
    into->count = PIECE_NAME_COUNT;
    for (; text[i] && i < PIECE_TEXT - 1; i++) into->text[i] = text[i];
    into->text[i] = 0;
}
