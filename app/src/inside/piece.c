/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The piece that runs inside the car's phone program: its logic (version 0.9).
 *
 * The method is the published one for this head unit (docs/plans/2026-12-29-version-0.9-design.md, sections 2 and 10, say
 * what is taken from it); the code is ours. Nothing here knows whether it runs in the unit or on a PC: every routine of the
 * phone link's library, of the system and of the network is called through piece_call, by an address the table holds, and
 * every address is a word.
 *
 * THE RULES (the design, section 3)
 *
 *  1. THE SWITCH. The word `level` of the table says how far the piece may go, and it is read at every entry. Nought: the
 *     entry does nothing at all. The piece itself sets it to nought when a step of a set-up fails, and says why (`tripped`).
 *
 *  2. NOTHING IS TOUCHED BEFORE THE CALLER IS KNOWN. The entries for a single value and for a set-up are told where the
 *     library will be returned to; only where that is the one place this file was written for is a word of the stack read.
 *     What is found there is asked its kind of the library first, or asked for by the library's own routines, which answer
 *     nought for an object of another kind. The entry for a new session reads no stack: the session is handed to it, and
 *     its one word is written only over the library's own address.
 *
 *  3. THE LIBRARY'S OWN ANSWER IS ADDED TO, NEVER CHANGED. The first screen's entry is not touched; a list of screens that
 *     has not exactly one entry is left alone; names that stand already are left as they stand. And a second screen is
 *     declared only to a phone whose session calls the piece at the end of its set-ups: a phone told of a screen is one the
 *     piece can answer.
 *
 *  4. ONE SECOND STREAM, AND ONE READER. A set-up that asks for the stream gets a port; the reader of a set-up before it is
 *     told to end and waited for first, for a second at most. A reader ends when it is told to, when a newer set-up has
 *     come, and when the switch is at nought.
 *
 *  5. NO LOCK OF THE CAR'S IS TAKEN, AND NOTHING OF THE CAR'S IS WAITED FOR by the three entries: they run inside the
 *     library's own calls and go on into the car's own functions. One of them waits for something of this file's own: the
 *     set-up's, for the reader of a set-up before it, a second at most (rule 4). The reader thread waits on its own sockets,
 *     and, when it sends a command, inside the library's own sender, which hands the command to the session's own queue. A
 *     command is sent only to a session that is still the phone link's own, and up, looked at right before it is sent.
 *
 *  6. THE PIECE DOES NOTHING FOR LONG BY ITSELF. Our program outside writes the system's clock into the table at every look.
 *     When that word has stood still for as long as the table says, the three entries pass everything on as with the switch
 *     at nought, and the reader ends: our program has ended, or cannot reach the phone program, and nobody reads what the
 *     piece takes in. The switch is not written for it: when the word moves again, the piece goes on. */
#include "piece.h"

typedef __UINTPTR_TYPE__ puptr;

#define WORD(address) (*(volatile pu32 *)(puptr)(address))
#define AT(pointer) ((pu32)(puptr)(pointer)) /* the address of something in the block, as a word */
#define NO_SOCKET 0xFFFFFFFFu

static pu32 call0(pu32 routine)
{
    return piece_call(routine, 0, 0, 0, 0, 0, 0, 0);
}

static pu32 call1(pu32 routine, pu32 a)
{
    return piece_call(routine, a, 0, 0, 0, 0, 0, 0);
}

static pu32 call2(pu32 routine, pu32 a, pu32 b)
{
    return piece_call(routine, a, b, 0, 0, 0, 0, 0);
}

static pu32 call3(pu32 routine, pu32 a, pu32 b, pu32 c)
{
    return piece_call(routine, a, b, c, 0, 0, 0, 0);
}

static pu32 call4(pu32 routine, pu32 a, pu32 b, pu32 c, pu32 d)
{
    return piece_call(routine, a, b, c, d, 0, 0, 0);
}

static void trip(PieceTable *t, pu32 why, pu32 with)
{
    if (!t->tripped) {
        t->tripped_with = with;
        t->tripped = why;
    }
    t->level = PIECE_OFF;
}

static pu32 ticks(PieceTable *t)
{
    return t->sys_ticks ? call0(t->sys_ticks) | 1u : 1u;
}

/* Rule 6. */
static int alone(PieceTable *t)
{
    pu32 since;
    if (!t->alive_ms || !t->sys_ticks) return 0;
    since = call0(t->sys_ticks) - t->alive_at;
    return since > t->alive_ms && since < 0x80000000u; /* (a clock read a moment before our program wrote its own is not "long ago") */
}

/* Rules 1 and 6: this entry passes everything on. */
static int off(PieceTable *t)
{
    if (t->mark != PIECE_MARK || t->level < PIECE_COUNTS) return 1;
    if (!alone(t)) return 0;
    t->count_alone++;
    return 1;
}

/* ---- the library's objects ---- */

static pu32 new_dict(PieceTable *t)
{
    return call4(t->dict_new, 0, 0, t->dict_keys, t->dict_values);
}

static pu32 new_list(PieceTable *t)
{
    return call3(t->list_new, 0, 0, t->list_table);
}

static void let_go(PieceTable *t, pu32 object)
{
    if (object) call1(t->release, object);
}

static void number_into(PieceTable *t, pu32 dict, pu32 key, pu32 value)
{
    call4(t->dict_set_number, dict, key, value, 0);
}

/* What stands under a key, if it is of that kind; nought if there is nothing there or something else. The word for the
 * routine's error is one of the caller's own (the entries and the reader thread run beside each other). */
static pu32 under(PieceTable *t, pu32 dict, pu32 key, pu32 kind, pu32 *error)
{
    pu32 found;
    *error = 0;
    found = call4(t->dict_get, dict, key, kind, AT(error));
    return found;
}

/* ---- what is declared (rule 3; the design, section 10) ---- */

/* A list of the two feature names, put under that key. */
static void names_into(PieceTable *t, pu32 dict, pu32 key)
{
    pu32 names = new_list(t);
    if (!names) return;
    call2(t->list_append, names, AT(&t->name_second_screen));
    call2(t->list_append, names, AT(&t->name_areas));
    call3(t->dict_set, dict, key, names);
    let_go(t, names);
}

static pu32 an_area(PieceTable *t, pu32 wide, pu32 high, pu32 x, pu32 y)
{
    pu32 area = new_dict(t);
    if (!area) return 0;
    number_into(t, area, t->key_wide, wide);
    number_into(t, area, t->key_high, high);
    number_into(t, area, AT(&t->name_origin_x), x);
    number_into(t, area, AT(&t->name_origin_y), y);
    return area;
}

static void declare(PieceTable *t, pu32 answer, pu32 screens)
{
    pu32 entry = new_dict(t), areas = new_list(t);
    pu32 area = an_area(t, t->declare_wide, t->declare_high, 0, 0);
    pu32 safe = an_area(t, t->declare_safe_wide, t->declare_safe_high, t->declare_safe_x, t->declare_safe_y);
    if (!entry || !areas || !area || !safe) {
        let_go(t, safe);
        let_go(t, area);
        let_go(t, areas);
        let_go(t, entry);
        trip(t, TRIP_NO_ENTRY, 0);
        return;
    }
    call3(t->dict_set, area, AT(&t->name_safe), safe);
    call2(t->list_append, areas, area);
    number_into(t, entry, t->key_features, t->declare_features);
    number_into(t, entry, t->key_fps, t->declare_fps);
    number_into(t, entry, t->key_wide, t->declare_wide);
    number_into(t, entry, t->key_high, t->declare_high);
    number_into(t, entry, t->key_mm_wide, t->declare_mm_wide);
    number_into(t, entry, t->key_mm_high, t->declare_mm_high);
    if (t->declare_kind) number_into(t, entry, t->key_type, PIECE_KIND_SECOND);
    if (t->declare_input_device) number_into(t, entry, t->key_input_device, t->declare_input_device);
    call3(t->dict_set, entry, t->key_uuid, AT(&t->text_number));
    call3(t->dict_set, entry, AT(&t->name_address), AT(&t->text_address));
    call3(t->dict_set, entry, AT(&t->name_areas), areas);
    number_into(t, entry, AT(&t->name_first_area), 0);
    call2(t->list_append, screens, entry);
    let_go(t, safe);
    let_go(t, area);
    let_go(t, areas);
    let_go(t, entry);
    if (t->declare_names_in_answer && !under(t, answer, t->key_more_features, call0(t->kind_list), &t->scratch[1]))
        names_into(t, answer, t->key_more_features);
    t->count_declared++;
}

/* ---- the entry for a single value of the answer (led from the server) ---- */

void piece_on_property(PieceTable *t, pu32 entry_sp, pu32 key, pu32 returns_to)
{
    pu32 answer, screens, count, client, session;
    (void)key;
    if (off(t)) return;
    t->count_property++;
    if (!t->ticks_first_property) t->ticks_first_property = ticks(t);
    if (returns_to != t->return_property) { /* rule 2: called from elsewhere, and nothing is known of the stack */
        t->count_property_elsewhere++;
        return;
    }
    /* The call's fifth word, at every call from that one place: the host's own object for the phone link (verified by us in
     * every copy of the phone program's memory made with a phone). Kept: a command goes only to the session it names. */
    client = WORD(entry_sp + PIECE_STACK_CLIENT);
    t->client = client;
    if (WORD(entry_sp + PIECE_STACK_RETURNS_TO) != t->return_last) return; /* not the last question of an answer */
    t->count_last++;
    answer = WORD(entry_sp + PIECE_STACK_ANSWER);
    if (!answer) {
        t->count_answer_none++;
        return;
    }
    screens = under(t, answer, t->key_displays, call0(t->kind_list), &t->scratch[0]);
    if (!screens) {
        t->displays_seen = 0xFFFFFFFFu; /* an answer made before any session has no list of screens */
        return;
    }
    count = call1(t->list_count, screens);
    t->displays_seen = count;
    t->count_displays++;
    if (t->level < PIECE_DECLARES || count != 1) return; /* rule 3 */
    /* Rule 3, its last sentence. The session is the one the car's own function noted for this phone link when it was made. */
    session = client ? WORD(client + PIECE_CLIENT_SESSION) : 0;
    if (!session || !t->entry_setup || WORD(session + PIECE_SESSION_SETUP) != t->entry_setup) {
        t->count_not_led++;
        return;
    }
    declare(t, answer, screens);
}

/* ---- the entry for a new session (led from the server; the car's own function has run) ---- */

void piece_on_session(PieceTable *t, pu32 server, pu32 session)
{
    (void)server;
    if (off(t) || !session) return;
    t->count_session++;
    if (!t->ticks_first_session) t->ticks_first_session = ticks(t);
    if (t->entry_setup && WORD(session + PIECE_SESSION_SETUP) == t->original_setup) {
        WORD(session + PIECE_SESSION_SETUP) = t->entry_setup;
        t->count_session_led++;
    } else {
        t->count_session_other++; /* another function stands there than the one this file knows: left as it is */
    }
}

/* ---- the second stream's set-up (rule 4; the design, section 9) ---- */

static void close_socket(PieceTable *t, pu32 socket)
{
    if (socket && socket != NO_SOCKET) call1(t->net_close, socket);
}

static void answer_second(PieceTable *t, pu32 session, pu32 asked, pu32 reply)
{
    pu64 number;
    pu32 entry, failed, i;
    number = piece_call_wide(t->dict_get_number, asked, t->key_stream_number, 0);
    if (!number) {
        trip(t, TRIP_NO_NUMBER, 0);
        return;
    }
    if (!WORD(session + PIECE_SESSION_PAIRED)) {
        trip(t, TRIP_OLD_SECRECY, 0);
        return;
    }
    /* Rule 4: a reader of an earlier set-up ends at its next look, and closes what it has. It is waited for, because the two
     * would share the room for a message; one that stays is the end of the second stream, and the first goes on untouched. */
    t->generation++;
    for (i = 0; i < 40 && t->readers; i++) call1(t->sys_sleep, 25);
    if (t->readers) {
        trip(t, TRIP_READER_STAYS, t->generation);
        return;
    }
    t->stream_up = 0;
    failed = piece_call(t->stream_key, session, (pu32)number, (pu32)(number >> 32), 0, 0, 32, AT(t->key));
    if (failed) {
        trip(t, TRIP_NO_KEY, failed);
        return;
    }
    for (i = 0; i < 8; i++) t->counter[i] = 0;
    t->clear_off = 0;
    t->shown = t->show_wanted = t->show_tries = t->show_tried_at = 0;
    t->ask_whole = 0; /* an asking left standing was for a stream before this one */
    t->looks_refused = 0;
    t->settings_count++; /* and so was the settings record that was kept: emptied, as it is written (odd: being written) */
    t->settings_bytes = 0;
    t->settings_count++;
    t->port = 0;
    t->listener = 0;
    failed = piece_call(t->socket_listen, *(volatile pu16 *)(puptr)(session + PIECE_SESSION_FAMILY), 1, 6, 0, AT(&t->port), PIECE_SOCKET_ROOM,
                        AT(&t->listener));
    if (failed || !t->port || !t->listener || t->listener == NO_SOCKET) {
        trip(t, TRIP_NO_SOCKET, failed);
        return;
    }
    /* The reader before the reply: a port that is told has someone listening on it. (The thread of a set-up before this one
     * has ended or is ending; what the system still holds for it is let go.) */
    if (t->thread) call1(t->sys_close, t->thread);
    t->session = session;
    t->reader_generation = t->generation; /* handed over before the thread is made: it is this set-up's reader and no other's */
    t->readers = 1;
    t->thread = piece_call(t->sys_thread, 0, 0, t->entry_thread, AT(t), 0, AT(&t->thread_number), 0);
    if (!t->thread) {
        t->readers = 0;
        close_socket(t, t->listener);
        t->listener = 0;
        trip(t, TRIP_NO_THREAD, 0);
        return;
    }
    entry = new_dict(t);
    failed = 1;
    if (entry) {
        number_into(t, entry, t->key_type, PIECE_KIND_SECOND);
        number_into(t, entry, t->key_port, t->port);
        failed = call2(t->reply_add, reply, entry);
        let_go(t, entry);
    }
    if (failed) {
        t->generation++; /* the reader ends, and closes the listener */
        trip(t, TRIP_NO_REPLY, failed);
        return;
    }
    t->stream_up = 1;
}

/* ---- the entry at the end of a set-up (led from the session) ---- */

void piece_on_setup(PieceTable *t, pu32 entry_sp, pu32 request, pu32 returns_to, pu32 session)
{
    pu32 reply, streams, count, i, asked, kind, kind_list, kind_dict;
    if (off(t)) return;
    t->count_setup++;
    if (!t->ticks_first_setup) t->ticks_first_setup = ticks(t);
    if (returns_to != t->return_setup || WORD(entry_sp + PIECE_STACK_SETUP_RETURNS) != t->return_setup_caller) { /* rule 2 */
        t->count_setup_elsewhere++;
        return;
    }
    reply = WORD(entry_sp + PIECE_STACK_REPLY);
    if (!reply || !request || !session) {
        t->count_setup_none++;
        return;
    }
    kind_list = call0(t->kind_list);
    kind_dict = call0(t->kind_dict);
    if (call1(t->kind_of, reply) != kind_dict) { /* rule 2: the library says what kind of thing stands there, before it is used as one */
        t->count_setup_other++;
        return;
    }
    streams = under(t, request, t->key_streams, kind_list, &t->scratch[0]);
    if (!streams) {
        /* The first set-up of a session: no streams yet. The two feature names go into its reply, where it has none. */
        t->count_setup_first++;
        if (t->level >= PIECE_DECLARES && !under(t, reply, AT(&t->name_enabled), kind_list, &t->scratch[1])) names_into(t, reply, AT(&t->name_enabled));
        return;
    }
    t->count_setup_streams++;
    if (!t->ticks_streams) t->ticks_streams = ticks(t);
    count = call1(t->list_count, streams);
    for (i = 0; i < PIECE_STREAMS_NOTED; i++) t->kinds_noted[i] = 0;
    for (i = 0; i < count && i < PIECE_STREAMS_NOTED; i++) {
        t->scratch[0] = 0;
        asked = call4(t->list_at, streams, i, kind_dict, AT(&t->scratch[0]));
        if (!asked) continue;
        kind = (pu32)piece_call_wide(t->dict_get_number, asked, t->key_type, 0);
        t->kinds_noted[i] = kind;
        if (kind != PIECE_KIND_SECOND) continue;
        t->count_second++;
        if (t->level >= PIECE_DECLARES) answer_second(t, session, asked, reply);
    }
}

/* ---- the ring ---- */

static void ring_put(PieceTable *t, pu32 kind, pu32 from, pu32 length)
{
    pu32 need = PIECE_RING_HEAD + ((length + 3u) & ~3u), put = t->ring_put, i;
    volatile pu32 *head;
    volatile pu8 *to;
    const volatile pu8 *bytes = (const volatile pu8 *)(puptr)from;
    if (!t->ring_at || need + 4u > t->ring_room) return; /* a message the ring has no room for at all is not put */
    if (put + need + 4u > t->ring_room) {
        /* It does not fit up to the ring's end: the row goes on at the start. */
        if (put + 4u <= t->ring_room) WORD(t->ring_at + put) = PIECE_RING_TURN;
        t->ring_total += t->ring_room - put;
        put = 0;
        t->ring_turns++;
    }
    head = (volatile pu32 *)(puptr)(t->ring_at + put);
    to = (volatile pu8 *)(puptr)(t->ring_at + put + PIECE_RING_HEAD);
    for (i = 0; i < length; i++) to[i] = bytes[i];
    head[2] = t->ring_count;
    head[1] = kind;
    head[0] = length;
    t->ring_count++;
    t->ring_total += need;
    t->ring_put = put + need; /* last: a reader outside goes by this word */
}

/* ---- the reader thread (rule 4) ---- */

static int ended(PieceTable *t, pu32 mine)
{
    if (t->stop || t->generation != mine || t->end_generation == mine || t->level < PIECE_DECLARES || t->mark != PIECE_MARK) return 1;
    if (!alone(t)) return 0;
    t->count_alone++; /* rule 6 */
    return 1;
}

#define LOOKS_REFUSED_MOST 50u

/* Is something to be read on that socket within a quarter of a second? (The piece is built without the program's own
 * dividing, so the time is said in the two parts the network's call takes it in: seconds, and millionths of one.)
 * A look the network refuses answers at once, so the reader waits a tenth of a second by itself before it looks again; fifty
 * refusals in a row, and the piece switches itself off: its reader is never left turning inside the phone program. */
static int readable(PieceTable *t, pu32 socket)
{
    int answer;
    t->reader_words[0] = 1; /* the set of sockets to look at: how many, and which */
    t->reader_words[1] = socket;
    t->reader_words[2] = 0;
    t->reader_words[3] = 250000u;
    answer = (int)piece_call(t->net_select, 0, AT(&t->reader_words[0]), 0, 0, AT(&t->reader_words[2]), 0, 0);
    if (answer >= 0) {
        t->looks_refused = 0;
        return answer == 1;
    }
    if (++t->looks_refused >= LOOKS_REFUSED_MOST) trip(t, TRIP_NETWORK, socket);
    else call1(t->sys_sleep, 100);
    return 0;
}

static int command(PieceTable *t, pu32 kind_text, int with_address);

#define SHOW_TRIES_MOST 40u /* ten seconds of tries a quarter of a second apart */

/* What the phone is to show on the second screen: owed from the stream's first picture on, and told until the library's own
 * sender has taken it, a quarter of a second apart, forty times at most. (The first picture can come before the phone
 * program says that a phone is there, and the sender refuses while its session is not ready: said once and lost, the second
 * screen would show nothing for the whole connection.) */
static void show_owed(PieceTable *t)
{
    pu32 now;
    if (!t->show_wanted || t->shown || t->show_tries >= SHOW_TRIES_MOST) return;
    now = ticks(t);
    if (t->show_tried_at && now - t->show_tried_at < 250u) return;
    t->show_tried_at = now;
    t->show_tries++;
    if (command(t, AT(&t->name_show), 1)) t->shown = 1;
}

/* Our program has asked for a whole picture: the phone is asked, once for each asking. Looked at before every message and
 * at every look that finds nothing to read: a whole picture is asked for when none comes. */
static void asked(PieceTable *t)
{
    show_owed(t);
    if (!t->ask_whole) return;
    t->ask_whole = 0;
    t->count_asked++;
    command(t, t->key_whole_picture, 0);
}

#define TAKES_REFUSED_MOST 20u

/* So many bytes from the connection, to that place. 0 when the connection is closed or failed, or the reader has ended. */
static int take(PieceTable *t, pu32 mine, pu32 connection, pu32 to, pu32 count)
{
    pu32 have = 0, refused = 0;
    int got;
    while (have < count) {
        if (ended(t, mine)) return 0;
        if (!readable(t, connection)) {
            /* The look waited up to a quarter of a second: whether the reader has ended is asked again before anything is
             * asked of the phone. */
            if (ended(t, mine)) return 0;
            asked(t);
            continue;
        }
        got = (int)call4(t->net_recv, connection, to + have, count - have, 0);
        if (!got) return 0; /* closed by the phone */
        if (got < 0) {
            /* Refused though the look said there was something: "nothing yet" on a connection that does not wait, or a
             * failure. Looked at again a moment later; twenty in a row is a failure. */
            if (++refused >= TAKES_REFUSED_MOST) return 0;
            call1(t->sys_sleep, 10);
            continue;
        }
        refused = 0;
        have += (pu32)got;
    }
    return 1;
}

/* The counter of the secrecy, counted up by one, the lowest byte first: once for every picture the phone has sent. */
static void counter_on(PieceTable *t)
{
    pu32 i;
    for (i = 0; i < 8; i++)
        if (++t->counter[i]) break;
}

/* A settings record: into the ring, and kept by itself for a reader that comes late. */
static void settings(PieceTable *t, pu32 length)
{
    pu32 i;
    ring_put(t, 1, t->message_at, length);
    if (!t->settings_at || length > t->settings_room) return;
    t->settings_count++; /* odd: being written */
    t->settings_bytes = 0;
    for (i = 0; i < length; i++) *(volatile pu8 *)(puptr)(t->settings_at + i) = *(volatile pu8 *)(puptr)(t->message_at + i);
    t->settings_bytes = length;
    t->settings_count++;
}

/* A picture: the secrecy is taken off in place, with the library's own routines in the order the library itself calls
 * them, and the clear bytes go into the ring. */
static void a_picture(PieceTable *t, pu32 length)
{
    pu32 body = t->message_at, first, rest;
    if (length < PIECE_CHECK) {
        t->count_short++; /* too short to hold a check: the library itself passes such a one on as it is; here it is counted and no more */
        return;
    }
    call3(t->secret_begin, AT(t->state), AT(t->key), AT(t->counter));
    call3(t->secret_head, AT(t->state), AT(t->head), PIECE_HEAD);
    first = call4(t->secret_body, AT(t->state), body, length - PIECE_CHECK, body);
    t->reader_words[4] = 0;
    rest = call4(t->secret_check, AT(t->state), body + first, body + length - PIECE_CHECK, AT(&t->reader_words[4]));
    if (t->reader_words[4] || first + rest != length - PIECE_CHECK) {
        /* The check did not hold. The counter is out of step from here on: pictures are counted and no longer cleared. */
        t->count_bad++;
        t->clear_off = 1;
        return;
    }
    counter_on(t);
    t->count_cleared++;
    ring_put(t, 0, body, length - PIECE_CHECK);
}

/* Rule 5, its last sentence: the session the second stream belongs to is still the one the host's own object for the phone
 * link names, and the phone program's own word says that a phone is there (connecting or connected; not "no phone"). */
static int session_stands(PieceTable *t)
{
    pu32 word;
    if (!t->session || !t->client || WORD(t->client + PIECE_CLIENT_SESSION) != t->session) return 0;
    if (!t->up_word_at) return 1;
    word = WORD(t->up_word_at);
    return word >= PIECE_THERE_FROM && word <= PIECE_UP;
}

/* What our program asks of the phone through the piece: a whole picture, and what to show on the second screen. Each is a
 * command with the screen's own number inside its parameters. 1 when it was sent and the library's sender took it. */
static int command(PieceTable *t, pu32 kind_text, int with_address)
{
    pu32 whole = new_dict(t), inner = new_dict(t), answer;
    int taken = 0;
    if (whole && inner) {
        call3(t->dict_set, inner, t->key_uuid, AT(&t->text_number));
        if (with_address) call3(t->dict_set, inner, t->key_url, AT(&t->text_address));
        call3(t->dict_set, whole, t->key_type, kind_text);
        call3(t->dict_set, whole, t->key_params, inner);
        if (session_stands(t)) { /* looked at last, right before the sending */
            answer = call4(t->command_send, t->session, whole, 0, 0);
            t->sent_answer = answer;
            if (answer) t->count_sent_refused++;
            else taken = 1;
        } else {
            t->count_unsent++;
        }
    }
    let_go(t, inner);
    let_go(t, whole);
    return taken;
}

void piece_reader(PieceTable *t)
{
    pu32 mine = t->reader_generation, listener = t->listener, connection = 0, length, kind;
    int lost;
    while (!ended(t, mine)) {
        if (!connection) {
            if (!readable(t, listener)) continue;
            connection = call3(t->net_accept, listener, 0, 0);
            if (!connection || connection == NO_SOCKET) {
                connection = 0;
                call1(t->sys_sleep, 100);
                continue;
            }
            t->connection = connection;
            t->count_accepted++;
            continue;
        }
        asked(t);
        lost = !take(t, mine, connection, AT(t->head), PIECE_HEAD);
        length = (pu32)t->head[0] | (pu32)t->head[1] << 8 | (pu32)t->head[2] << 16 | (pu32)t->head[3] << 24;
        kind = t->head[4];
        if (!lost) {
            t->last_length = length;
            t->last_kind = kind;
            if (length > t->message_room) {
                trip(t, TRIP_TOO_LONG, length);
                break;
            }
            lost = length && !take(t, mine, connection, t->message_at, length);
        }
        if (lost) {
            /* The connection is closed or failed (or the reader has ended, which the loop sees next): back to waiting for one. */
            close_socket(t, connection);
            connection = 0;
            t->connection = 0;
            continue;
        }
        t->count_messages++;
        t->count_bytes += length;
        if (kind == 0) {
            t->count_pictures++;
            /* A picture that is only counted is still one the phone has counted: the counter goes on, so that the first
             * picture cleared after the switch went up is cleared in step. */
            if (t->level >= PIECE_CLEARS && !t->clear_off) a_picture(t, length);
            else if (!t->clear_off && length >= PIECE_CHECK) counter_on(t);
            t->show_wanted = 1; /* from the first picture on: what the phone is to show there */
            show_owed(t);
        } else if (kind == 1) {
            t->count_settings++;
            settings(t, length); /* in the clear as it comes, and small: kept at every step that takes the stream */
        } else {
            t->count_other++;
        }
    }
    close_socket(t, connection);
    t->connection = 0;
    if (t->listener == listener) t->listener = 0;
    close_socket(t, listener);
    if (t->generation == mine) t->stream_up = 0;
    t->readers = 0; /* last: the set-up that waits for this reader goes on from here */
}
