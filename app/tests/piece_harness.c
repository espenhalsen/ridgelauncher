/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* A PC program that runs the logic of the piece (src/inside/piece.c) step by step against a made-up phone link library, a
 * made-up session and a made-up phone (tests/piece_world.inc), and prints what came of it (tests/test_piece.py reads that).
 * One thread runs everything: the library's calls into the piece, and then the piece's reader, to its end.
 *
 *     piece-test.exe LEVEL [word ...]
 *
 * Words: nosession  displays=N  twice  elsewhere  othersetup  hasnames  hasenabled  oldsecrecy  nonumber  keyfails
 * socketfails  replyfails  threadfails  kinds=110,111  pictures=N  settings=N  badat=K  long  ring=BYTES  chunk=BYTES
 * otherway  asks=K (our program asks for a whole picture before message K)  off=K (the switch goes to nought before message K)
 * up=K (the switch goes up to "clears" before message K)  notled (the session's pointer is the library's own again when the
 * answer is made)  noclient (the call's fifth word is nought)  again (the phone sets the second stream up a second time)
 * stays (the reader of the first set-up never ends)  stays=N (it ends after the piece has waited N times)
 * askidle (our program asks for a whole picture when the phone has sent everything and nothing more comes)
 * looksfail (the network refuses every look at a socket)
 * noname (the request of a set-up has no name: nought stands where the library keeps it)
 * notdict (what stands in the caller's variable for the reply is a list)
 * gone=K  othersession=K  down=K  (before message K: the host's object names no session; another one; the phone program's word
 * says "no phone")   late=K (it says "no phone" until message K)   connecting (it says "connecting", 3, throughout)
 * senderrefuses (the library's sender answers an error)      senderlate=N (it refuses the first N commands)
 * alone (our program's clock has stood still from the start)   alone=K (it stands still from message K on)
 * recvfails=N (the network refuses the first N readings of the connection)   short=K (message K is a picture of eight bytes)
 * askleft (an asking of our program's for a whole picture is left standing when the phone sets the stream up a second time)
 * askstop (our program asks for a whole picture at the very look in which it tells the reader to end) */
#include "../src/inside/piece.h"

#define WORLD_LOCK() ((void)0)
#define WORLD_UNLOCK() ((void)0)
#include "piece_world.inc"

#define MESSAGE_AT (BLOCK + 0x00100000u)
#define MESSAGE_ROOM 0x00080000u
#define RING_AT (BLOCK + 0x00200000u)
#define SETTINGS_AT (BLOCK + 0x00060000u)
#define SETTINGS_ROOM 0x00001000u

/* The system's and the network's functions, and the piece's own two entries, as the numbers the table holds for them. */
enum {
    SYS_THREAD = 0x40011000u, SYS_SLEEP, SYS_TICKS, SYS_CLOSE,
    NET_ACCEPT = 0x41C01000u, NET_RECV, NET_SELECT, NET_CLOSE,
    ENTRY_SETUP = 0x30000100u, ENTRY_THREAD = 0x30000140u
};

static PieceTable *table;

/* ---- what the run is told ---- */

static struct {
    u32 level, nosession, displays, twice, elsewhere, othersetup, hasnames, hasenabled, oldsecrecy, nonumber, keyfails, socketfails,
        replyfails, threadfails, kinds[8], kind_count, pictures, settings, badat, too_long, ring, chunk, otherway, asks, off, up,
        notled, noclient, again, stays, askidle, looksfail, noname, notdict, gone, othersession, down, alone, alone_at, recvfails, short_at, askleft, askstop, late, connecting, sender_late;
} told;

/* ---- the made-up phone: the stream it sends ---- */

static u8 stream[0x180000];
static u32 stream_bytes, stream_at, message_starts[64], message_count;

static void stream_message(u32 kind, u32 body_bytes, int secret, u32 number, int spoil, u32 said_length)
{
    if (message_count < 64) message_starts[message_count++] = stream_bytes;
    stream_bytes += phone_message(stream + stream_bytes, kind, body_bytes, secret, number, spoil, said_length);
}

/* ---- the outside reader of the ring, as our own program will read it: from the word the piece writes last ---- */

static u32 ring_read_at, ring_seen;

static void ring_look(void)
{
    u32 length, kind, row, i, sum;
    u8 *bytes;
    while (ring_read_at != table->ring_put) {
        if (ring_read_at + 4u > table->ring_room || *word_at(table->ring_at + ring_read_at) == PIECE_RING_TURN) {
            ring_read_at = 0;
            put("ring: the row goes on at the start\n");
            continue;
        }
        length = *word_at(table->ring_at + ring_read_at);
        kind = *word_at(table->ring_at + ring_read_at + 4);
        row = *word_at(table->ring_at + ring_read_at + 8);
        bytes = (u8 *)at(table->ring_at + ring_read_at + PIECE_RING_HEAD, length);
        sum = 2166136261u;
        for (i = 0; i < length; i++) sum = mix(sum, bytes[i]);
        put("ring: kind ");
        put_number(kind, 10);
        put(" bytes ");
        put_number(length, 10);
        put(" row ");
        put_number(row, 10);
        put(" sum ");
        put_number(sum, 16);
        put(row == ring_seen ? "\n" : " OUT OF ROW\n");
        ring_seen = row + 1;
        ring_read_at += PIECE_RING_HEAD + ((length + 3u) & ~3u);
    }
}

/* ---- the system and the network, made up ---- */

static u32 thread_made, connection_given, idle_looks, sleeps, tick = 100000, sockets_closed, looks_failed, recvs_failed, clock_stands;

static u32 harness_call(u32 routine, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, int *known)
{
    u32 found, i, n;
    u8 *bytes;
    *known = 1;
    switch (routine) {
    case SYS_THREAD:
        if (a || b || c != ENTRY_THREAD || d != (u32)(u64)table || e) violation("the reader thread was asked for with other things than the piece's own", c);
        if (told.threadfails) return 0;
        *word_at(f) = 4711;
        thread_made++;
        connection_given = 0;
        idle_looks = 0;
        return 0x900;
    case SYS_SLEEP:
        sleeps++;
        if (told.stays > 1 && sleeps >= told.stays - 1) table->readers = 0; /* the reader of the set-up before has ended */
        return 0;
    case SYS_TICKS:
        tick += 7;
        if (!clock_stands) table->alive_at = tick; /* this program plays ours: it writes the clock at every look, until a word says it is gone */
        return tick;
    case SYS_CLOSE:
        return 1;
    case NET_SELECT:
        /* The made-up network. A look at the listener: a connection waits once. A look at the connection: bytes wait as long
         * as the phone has any. Three looks in a row that find nothing, and the run tells the reader to end. */
        if (a || c || d) violation("the network was looked at in another form than the piece's own", a);
        if (*word_at(b) != 1 || *word_at(e) != 0 || *word_at(e + 4) != 250000u) violation("the set of sockets or the time of a look is not the piece's own", *word_at(e + 4));
        if (told.looksfail) {
            if (++looks_failed > 60) table->stop = 1; /* (a piece that goes on looking for ever is ended by the run) */
            return 0xFFFFFFFFu;
        }
        ring_look();
        found = *word_at(b + 4);
        if (found == world.listener && !connection_given) return 1;
        if (found == world.listener + 1 && stream_at < stream_bytes) {
            for (i = 0; i < message_count; i++)
                if (message_starts[i] == stream_at) {
                    if (told.asks && i + 1 == told.asks) table->ask_whole = 1;
                    if (told.gone && i + 1 == told.gone) *word_at(CLIENT_AT + LIB_CLIENT_SESSION) = 0;
                    if (told.othersession && i + 1 == told.othersession) *word_at(CLIENT_AT + LIB_CLIENT_SESSION) = OTHER_SESSION_AT;
                    if (told.down && i + 1 == told.down) *word_at(UP_WORD_AT) = 1;
                    if (told.late && i + 1 == told.late) *word_at(UP_WORD_AT) = 4;
                    if (told.alone_at && i + 1 == told.alone_at && !clock_stands) clock_stands = 1, tick += 6000;
                    if (told.off && i + 1 == told.off) table->level = PIECE_OFF;
                    if (told.up && i + 1 == told.up) table->level = PIECE_CLEARS;
                }
            return 1;
        }
        if (told.askidle && idle_looks == 0 && found == world.listener + 1) table->ask_whole = 1; /* nothing comes, and our program asks */
        if (told.askstop && idle_looks == 0 && found == world.listener + 1) table->ask_whole = 1, table->stop = 1; /* and in the same moment tells the reader to end */
        if (++idle_looks >= 3) table->stop = 1;
        return 0;
    case NET_ACCEPT:
        if (a != world.listener || b || c) violation("a connection was taken from another socket than the listener", a);
        connection_given = 1;
        return world.listener + 1;
    case NET_RECV:
        if (a != world.listener + 1 || d) violation("bytes were read from another socket than the connection", a);
        if (recvs_failed < told.recvfails) {
            recvs_failed++;
            return 0xFFFFFFFFu; /* refused: nothing yet, or a failure */
        }
        n = stream_bytes - stream_at;
        if (n > c) n = c;
        if (told.chunk && n > told.chunk) n = told.chunk;
        if (!n) return 0; /* the phone has closed */
        bytes = (u8 *)at(b, n);
        for (i = 0; i < n; i++) bytes[i] = stream[stream_at + i];
        stream_at += n;
        idle_looks = 0;
        return n;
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

/* ---- the run ---- */

static void fill(PieceTable *t)
{
    t->mark = PIECE_MARK;
    t->version = PIECE_VERSION;
    t->level = told.level;
    t->library = world.library;
    t->original_property = L(O_ORIGINAL_PROPERTY), t->original_session = L(O_ORIGINAL_SESSION), t->original_setup = L(O_ORIGINAL_SETUP);
    t->return_property = L(O_RETURN_PROPERTY), t->return_last = L(O_RETURN_LAST), t->return_setup = L(O_RETURN_SETUP);
    t->return_setup_caller = L(O_RETURN_SETUP_CALLER);
    t->entry_setup = ENTRY_SETUP, t->entry_thread = ENTRY_THREAD;
    t->dict_new = L(O_DICT_NEW), t->dict_keys = L(O_DICT_KEYS), t->dict_values = L(O_DICT_VALUES);
    t->dict_set = L(O_DICT_SET), t->dict_set_number = L(O_DICT_SET_NUMBER), t->dict_get = L(O_DICT_GET), t->dict_get_number = L(O_DICT_GET_NUMBER);
    t->list_new = L(O_LIST_NEW), t->list_table = L(O_LIST_TABLE), t->list_append = L(O_LIST_APPEND), t->list_count = L(O_LIST_COUNT);
    t->list_at = L(O_LIST_AT);
    t->kind_dict = L(O_KIND_DICT), t->kind_list = L(O_KIND_LIST), t->kind_of = L(O_KIND_OF), t->release = L(O_RELEASE);
    t->reply_add = L(O_REPLY_ADD), t->socket_listen = L(O_SOCKET_LISTEN), t->stream_key = L(O_STREAM_KEY);
    t->secret_begin = L(O_SECRET_BEGIN), t->secret_head = L(O_SECRET_HEAD), t->secret_body = L(O_SECRET_BODY), t->secret_check = L(O_SECRET_CHECK);
    t->command_send = L(O_COMMAND_SEND);
    t->key_displays = L(N_DISPLAYS), t->key_uuid = L(N_UUID), t->key_features = L(N_FEATURES), t->key_fps = L(N_FPS);
    t->key_wide = L(N_WIDE), t->key_high = L(N_HIGH), t->key_mm_wide = L(N_MM_WIDE), t->key_mm_high = L(N_MM_HIGH);
    t->key_more_features = L(N_MORE_FEATURES), t->key_streams = L(N_STREAMS), t->key_type = L(N_TYPE), t->key_port = L(N_PORT);
    t->key_stream_number = L(N_STREAM_NUMBER), t->key_params = L(N_PARAMS), t->key_whole_picture = L(N_WHOLE_PICTURE);
    t->key_input_device = L(N_INPUT_DEVICE), t->key_url = L(N_URL);
    t->sys_thread = SYS_THREAD, t->sys_sleep = SYS_SLEEP, t->sys_ticks = SYS_TICKS, t->sys_close = SYS_CLOSE;
    t->net_accept = NET_ACCEPT, t->net_recv = NET_RECV, t->net_select = NET_SELECT, t->net_close = NET_CLOSE;
    t->up_word_at = UP_WORD_AT;
    t->alive_ms = 5000;
    t->alive_at = told.alone ? tick - 60000u : tick;
    clock_stands = told.alone;
    if (told.otherway) {
        t->declare_wide = 640, t->declare_high = 480, t->declare_fps = 30, t->declare_mm_wide = 110, t->declare_mm_high = 83;
        t->declare_features = 10, t->declare_kind = 1, t->declare_input_device = 1;
        t->declare_safe_x = 88, t->declare_safe_y = 42, t->declare_safe_wide = 464, t->declare_safe_high = 370;
        t->declare_names_in_answer = 0;
        name(&t->text_address, "maps:/car/instrumentcluster?showCompass=no&showETA=yes&showSpeedLimit=user");
    } else {
        t->declare_wide = 640, t->declare_high = 384, t->declare_fps = 30, t->declare_mm_wide = 115, t->declare_mm_high = 69;
        t->declare_safe_x = 96, t->declare_safe_y = 16, t->declare_safe_wide = 448, t->declare_safe_high = 352;
        t->declare_names_in_answer = 1;
        name(&t->text_address, "maps:/car/instrumentcluster?showETA=yes&maneuverLayout=topAligned");
    }
    name(&t->name_address, "initialURL");
    name(&t->name_areas, "viewAreas");
    name(&t->name_first_area, "initialViewArea");
    name(&t->name_safe, "safeArea");
    name(&t->name_origin_x, "originXPixels");
    name(&t->name_origin_y, "originYPixels");
    name(&t->name_enabled, "enabledFeatures");
    name(&t->name_second_screen, "altScreen");
    name(&t->name_show, "showUI");
    name(&t->text_number, "52494447-4500-4000-8000-00000000d15b");
    t->message_at = MESSAGE_AT, t->message_room = MESSAGE_ROOM;
    t->ring_at = RING_AT, t->ring_room = told.ring ? told.ring : 0x00100000u;
    t->settings_at = SETTINGS_AT, t->settings_room = SETTINGS_ROOM;
}

/* One question of the library's to the host while it builds an answer: the piece's entry is entered with the stack as the
 * library's own property function leaves it. */
static void a_question(u32 answer, u32 key, u32 returns_to_builder, u32 called_from)
{
    u32 sp = STACK_AT + 0x1000u;
    frame_of_a_question(sp, told.noclient ? 0 : CLIENT_AT, answer, returns_to_builder);
    piece_on_property(table, sp, key, called_from);
}

static u32 an_answer(int with_session)
{
    u32 answer = make(K_DICT), screens, first, i;
    set(answer, L(N_DEVICE), number_object(0xD15B));
    if (with_session) {
        screens = make(K_LIST);
        for (i = 0; i < (told.displays == 99 ? 0 : told.displays ? told.displays : 1); i++) { /* 99: a list with nothing in it */
            first = make(K_DICT);
            set(first, L(N_FEATURES), number_object(8));
            set(first, L(N_WIDE), number_object(748));
            set(first, L(N_HIGH), number_object(856));
            append(screens, first);
        }
        set(answer, L(N_DISPLAYS), screens);
    }
    if (told.hasnames) {
        first = make(K_LIST);
        append(first, L(N_DEVICE));
        set(answer, L(N_MORE_FEATURES), first);
    }
    /* The library asks the host for one value after another; the last is the vehicle's information. */
    a_question(answer, L(N_AUDIO_FORMATS), L(0x06C00), L(O_RETURN_PROPERTY));
    a_question(answer, L(N_MORE_FEATURES), L(0x06D20), L(O_RETURN_PROPERTY));
    if (told.elsewhere) a_question(answer, L(N_VEHICLE), L(O_RETURN_LAST), L(0x99999)); /* called from somewhere else, with a stack that only looks alike */
    else a_question(answer, L(N_VEHICLE), L(O_RETURN_LAST), L(O_RETURN_PROPERTY));
    return answer;
}

static u32 a_setup(u32 request, u32 reply)
{
    u32 sp = STACK_AT + 0x2000u;
    /* The frame as the library leaves it: the request's name (a text) or nought where it keeps that, and the reply in its
     * caller's own variable. */
    frame_of_a_setup(sp, told.noname ? 0 : L(N_DEVICE), told.notdict ? make(K_LIST) : reply, L(O_RETURN_SETUP_CALLER));
    /* The library calls what the session's pointer holds: the piece's entry only if the piece led it there. */
    if (*word_at(SESSION_AT + PIECE_SESSION_SETUP) == ENTRY_SETUP)
        piece_on_setup(table, sp, request, told.elsewhere ? L(0x99999) : L(O_RETURN_SETUP), SESSION_AT);
    return reply;
}

/* The set-up with streams, as the phone asks for it. */
static u32 a_setup_with_streams(void)
{
    u32 request = make(K_DICT), streams = make(K_LIST), entry, i;
    for (i = 0; i < told.kind_count; i++) {
        entry = make(K_DICT);
        set(entry, L(N_TYPE), number_object(told.kinds[i]));
        if (!(told.nonumber && told.kinds[i] == PIECE_KIND_SECOND))
            set(entry, L(N_STREAM_NUMBER), number_object(told.kinds[i] == PIECE_KIND_SECOND ? world.stream_number : 0x99));
        append(streams, entry);
    }
    set(request, L(N_STREAMS), streams);
    return a_setup(request, make(K_DICT));
}

/* The phone connects to the port it was given and sends: settings, then pictures in secret; the reader runs to its end. */
static void a_stream(void)
{
    u32 i;
    stream_bytes = stream_at = message_count = 0;
    table->stop = 0; /* (this program plays ours: the word is written from outside only) */
    idle_looks = 0;
    for (i = 0; i < (told.settings ? told.settings : 1); i++) stream_message(1, 40 + i, 0, 0, 0, 0);
    for (i = 0; i < told.pictures; i++) {
        /* (a picture of eight bytes is too short to hold a check: the phone does not count it among those it has made secret) */
        if (told.short_at && message_count + 1 == told.short_at) stream_message(0, 8, 0, 0, 0, 0);
        stream_message(0, 300 + 97 * i, 1, i, told.badat && i + 1 == told.badat, 0);
    }
    if (told.too_long) stream_message(0, 0, 0, 0, 0, MESSAGE_ROOM + 1);
    piece_reader(table);
    ring_look();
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
    *after = p;
    return 1;
}

void piece_test_start(void)
{
    const wch *p = GetCommandLineW(), *q;
    u32 i, answer, request, reply, entry, made, sum;
    world_begin();
    table = (PieceTable *)(u64)BLOCK;
    world.table = table;
    world.library = 0x10000000u;
    world.stream_number = 0x1122334455667788ull;
    world.entry_setup = ENTRY_SETUP, world.entry_thread = ENTRY_THREAD;
    /* the program's own name, then the words */
    if (*p == '"') {
        for (p++; *p && *p != '"'; p++) {
        }
        if (*p) p++;
    } else {
        while (*p && *p != ' ') p++;
    }
    while (*p == ' ') p++;
    told.level = number_from(&p);
    told.kinds[0] = 110, told.kinds[1] = 111, told.kind_count = 2;
    while (*p) {
        while (*p == ' ') p++;
        if (word_is(p, "nosession", &q)) told.nosession = 1;
        else if (word_is(p, "displays=", &q)) told.displays = number_from(&q);
        else if (word_is(p, "twice", &q)) told.twice = 1;
        else if (word_is(p, "elsewhere", &q)) told.elsewhere = 1;
        else if (word_is(p, "othersetup", &q)) told.othersetup = 1;
        else if (word_is(p, "hasnames", &q)) told.hasnames = 1;
        else if (word_is(p, "hasenabled", &q)) told.hasenabled = 1;
        else if (word_is(p, "oldsecrecy", &q)) told.oldsecrecy = 1;
        else if (word_is(p, "nonumber", &q)) told.nonumber = 1;
        else if (word_is(p, "keyfails", &q)) told.keyfails = world.keyfails = 1;
        else if (word_is(p, "socketfails", &q)) told.socketfails = world.socketfails = 1;
        else if (word_is(p, "replyfails", &q)) told.replyfails = world.replyfails = 1;
        else if (word_is(p, "threadfails", &q)) told.threadfails = 1;
        else if (word_is(p, "pictures=", &q)) told.pictures = number_from(&q);
        else if (word_is(p, "settings=", &q)) told.settings = number_from(&q);
        else if (word_is(p, "badat=", &q)) told.badat = number_from(&q);
        else if (word_is(p, "long", &q)) told.too_long = 1;
        else if (word_is(p, "ring=", &q)) told.ring = number_from(&q);
        else if (word_is(p, "chunk=", &q)) told.chunk = number_from(&q);
        else if (word_is(p, "otherway", &q)) told.otherway = 1;
        else if (word_is(p, "asks=", &q)) told.asks = number_from(&q);
        else if (word_is(p, "off=", &q)) told.off = number_from(&q);
        else if (word_is(p, "up=", &q)) told.up = number_from(&q);
        else if (word_is(p, "notled", &q)) told.notled = 1;
        else if (word_is(p, "askidle", &q)) told.askidle = 1;
        else if (word_is(p, "looksfail", &q)) told.looksfail = 1;
        else if (word_is(p, "noname", &q)) told.noname = 1;
        else if (word_is(p, "notdict", &q)) told.notdict = 1;
        else if (word_is(p, "gone=", &q)) told.gone = number_from(&q);
        else if (word_is(p, "othersession=", &q)) told.othersession = number_from(&q);
        else if (word_is(p, "down=", &q)) told.down = number_from(&q);
        else if (word_is(p, "senderrefuses", &q)) world.sender_refuses = 1;
        else if (word_is(p, "alone=", &q)) told.alone_at = number_from(&q);
        else if (word_is(p, "alone", &q)) told.alone = 1;
        else if (word_is(p, "recvfails=", &q)) told.recvfails = number_from(&q);
        else if (word_is(p, "short=", &q)) told.short_at = number_from(&q);
        else if (word_is(p, "askleft", &q)) told.askleft = 1;
        else if (word_is(p, "askstop", &q)) told.askstop = 1;
        else if (word_is(p, "late=", &q)) told.late = number_from(&q);
        else if (word_is(p, "connecting", &q)) told.connecting = 1;
        else if (word_is(p, "senderlate=", &q)) world.sender_late = number_from(&q);
        else if (word_is(p, "noclient", &q)) told.noclient = 1;
        else if (word_is(p, "again", &q)) told.again = 1;
        else if (word_is(p, "stays=", &q)) told.stays = number_from(&q) + 1;
        else if (word_is(p, "stays", &q)) told.stays = 1;
        else if (word_is(p, "kinds=", &q)) {
            told.kind_count = 0;
            while (*q >= '0' && *q <= '9' && told.kind_count < 8) {
                told.kinds[told.kind_count++] = number_from(&q);
                if (*q == ',') q++;
            }
        } else {
            for (q = p; *q && *q != ' '; q++) {
            }
            if (q != p) violation("a word this program does not know", (u64)*p);
        }
        p = q;
    }
    fill(table);

    /* 1. An answer made before any session: no list of screens. */
    answer = an_answer(0);
    show_as("answer before a session", answer);

    if (!told.nosession) {
        /* 2. A session is made: the car's own function has noted it and filled its pointers; the piece's entry follows it. */
        *word_at(CLIENT_AT + LIB_CLIENT_SESSION) = SESSION_AT;
        *word_at(UP_WORD_AT) = told.late ? 1 : told.connecting ? 3 : 4;
        *word_at(SESSION_AT + PIECE_SESSION_SETUP) = told.othersetup ? L(0x12345) : L(O_ORIGINAL_SETUP);
        *(pu16 *)at(SESSION_AT + PIECE_SESSION_FAMILY, 2) = 23;
        *word_at(SESSION_AT + PIECE_SESSION_PAIRED) = told.oldsecrecy ? 0 : 0x00812340u;
        piece_on_session(table, SERVER_AT, SESSION_AT);
        say("the session's pointer for a set-up is the piece's own: ", *word_at(SESSION_AT + PIECE_SESSION_SETUP) == ENTRY_SETUP);

        /* 3. The first set-up: no streams. */
        request = make(K_DICT);
        set(request, L(N_DEVICE), number_object(1));
        reply = make(K_DICT);
        if (told.hasenabled) {
            entry = make(K_LIST);
            append(entry, L(N_DEVICE));
            name(&table->name_enabled, "enabledFeatures");
            set(reply, (u32)(u64)&table->name_enabled, entry);
        }
        show_as("reply to the first set-up", a_setup(request, reply));

        /* 4. The answer with a session: one screen, the library's own. */
        if (told.notled) *word_at(SESSION_AT + PIECE_SESSION_SETUP) = L(O_ORIGINAL_SETUP); /* as for a session made before the piece was there */
        answer = an_answer(1);
        show_as("answer", answer);
        if (told.twice) {
            a_question(answer, L(N_VEHICLE), L(O_RETURN_LAST), L(O_RETURN_PROPERTY));
            show_as("answer asked for again", answer);
        }

        /* 5. The set-up with streams. */
        show_as("reply to the set-up with streams", a_setup_with_streams());

        /* 6. The stream. */
        made = thread_made;
        if (made) {
            if (told.stays) say("the first reader is left standing: ", 1); /* it is not run: for the piece it never ends, or ends when told */
            else a_stream();
        }

        /* 7. The phone sets the second stream up once more (the same session). */
        if (told.again) {
            if (told.askleft) table->ask_whole = 1;
            show_as("reply to the second set-up with streams", a_setup_with_streams());
            say("settings kept when the second stream is set up, bytes: ", table->settings_bytes);
            say("the count of kept settings records is even: ", !(table->settings_count & 1u));
            if (thread_made > made) a_stream();
        }
    }

    /* What the piece left. */
    put("table:");
#define SHOW(field) put(" " #field "="), put_number(table->field, 10)
    SHOW(level), SHOW(tripped), SHOW(tripped_with), SHOW(count_property), SHOW(count_property_elsewhere), SHOW(count_last);
    SHOW(count_answer_none), SHOW(count_displays), SHOW(count_declared), SHOW(count_not_led), SHOW(count_session), SHOW(count_session_led);
    SHOW(count_session_other), SHOW(count_setup), SHOW(count_setup_elsewhere), SHOW(count_setup_none), SHOW(count_setup_first);
    SHOW(count_setup_streams), SHOW(count_second), SHOW(stream_up), SHOW(port), SHOW(count_accepted), SHOW(count_messages);
    SHOW(count_pictures), SHOW(count_settings), SHOW(count_other), SHOW(count_bytes), SHOW(count_cleared), SHOW(count_bad);
    SHOW(clear_off), SHOW(count_asked), SHOW(shown), SHOW(ring_count), SHOW(ring_turns), SHOW(last_length), SHOW(listener), SHOW(connection);
    SHOW(readers), SHOW(generation), SHOW(settings_bytes), SHOW(settings_count), SHOW(count_setup_other), SHOW(count_alone), SHOW(count_short);
    SHOW(count_unsent), SHOW(count_sent_refused), SHOW(reader_generation), SHOW(show_tries);
    put("\n");
    put("kinds:");
    for (i = 0; i < PIECE_STREAMS_NOTED; i++) put(" "), put_number(table->kinds_noted[i], 10);
    put("\n");
    sum = 2166136261u;
    for (i = 0; i < table->settings_bytes; i++) sum = mix(sum, *(u8 *)at(SETTINGS_AT + i, 1));
    put("settings kept: sum ");
    put_number(sum, 16);
    put("\n");
    say("displays seen: ", table->displays_seen == 0xFFFFFFFFu ? 999 : table->displays_seen);
    say("threads made: ", thread_made);
    say("waits of the reader: ", sleeps);
    say("sockets closed: ", sockets_closed);
    say("looks the network refused: ", looks_failed);
    say("readings the network refused: ", recvs_failed);
    say("commands the phone got: ", world.commands);
    say("bytes the phone has left: ", stream_bytes - stream_at);
    say("objects the piece made and did not let go of: ", objects_kept());
    say("violations: ", violations);
    flush();
    ExitProcess(violations ? 1 : 0);
}
