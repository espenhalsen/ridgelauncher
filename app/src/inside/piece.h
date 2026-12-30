/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The piece that runs inside the car's phone program, so that the phone is told of a second screen
 * and its picture for that screen is taken in (version 0.9; the design is
 * docs/plans/2026-12-29-version-0.9-design.md).
 *
 * This header is shared by three things: the piece's own logic (inside/piece.c), the part of the
 * program that places the piece from outside and reads what it leaves (src/second.c), and the
 * test program that runs the logic on a PC against a made-up phone link library
 * (tests/piece_harness.c). They agree on one thing only: the table below.
 *
 * Everything in the table is a word of 32 bits, an address of the unit among them. The logic
 * never keeps an address of its own stack in a word: on a PC such an address does not fit one. */
#ifndef RIDGE_PIECE_H
#define RIDGE_PIECE_H

typedef unsigned int pu32;
typedef unsigned short pu16;
typedef unsigned char pu8;
typedef unsigned long long pu64;

#define PIECE_MARK 0x45434950u /* the table's first word */
#define PIECE_VERSION 1u

/* ---- the switch (the design, section 3, rule 3) ---- */
enum {
    PIECE_OFF,      /* everything is passed on at once */
    PIECE_COUNTS,   /* step A: the three entries count, check where they were called from and what lies on the stack, and pass on */
    PIECE_DECLARES, /* steps B and C: the second screen is declared, the set-up of its stream answered, one connection taken, messages counted */
    PIECE_CLEARS    /* step D: the secrecy is taken off and the clear messages go into the ring */
};

/* Why the piece switched itself off (the word `tripped`; nought: it did not). */
enum {
    TRIP_NONE,
    TRIP_NO_ENTRY,      /* the dictionary for the second screen's entry could not be made */
    TRIP_NO_NUMBER,     /* the request's entry for the stream has no number of the stream */
    TRIP_OLD_SECRECY,   /* the session is of the older kind of secrecy, which the piece does not take */
    TRIP_NO_KEY,        /* the library's routine did not make the stream's key */
    TRIP_NO_SOCKET,     /* the library's routine did not open a listening socket */
    TRIP_NO_REPLY,      /* the entry could not be added to the reply */
    TRIP_NO_THREAD,     /* the reader thread could not be made */
    TRIP_TOO_LONG,      /* a message said it was longer than the piece has room for */
    TRIP_READER_STAYS,  /* the reader of an earlier set-up did not end when it was told to */
    TRIP_NETWORK        /* the network refused the reader's look at its socket fifty times in a row */
};
#define PIECE_TRIPS 11u /* one more than the highest of them */

/* ---- what lies where when the library calls in (the design, section 2; file addresses less the library's base) ---- */
#define PIECE_STACK_CLIENT 0x00u        /* at the entry for a single value: the call's fifth word, the host's own object for the phone link */
#define PIECE_CLIENT_SESSION 0x04u      /* in that object: the session, as the car's own function notes it when one is made */
#define PIECE_STACK_ANSWER 0x5Cu        /* and the register in which the builder keeps the answer */
#define PIECE_STACK_RETURNS_TO 0x78u    /* and the address the builder is returned to */
/* At the entry for a set-up: the caller's own variable for the reply. The set-up function opens with nine registers and 0x8C
 * bytes, and its one caller keeps that variable at its own sp+0x10; the function has written the reply into it before it
 * calls. (The function keeps the variable's ADDRESS at its sp+0x34 at first, and uses that place for the request's name
 * later, before the call: what stands at sp+0x34 at the entry is a text or nought, and is not read here.) */
#define PIECE_STACK_REPLY 0xC0u
#define PIECE_STACK_SETUP_RETURNS 0xACu /* and the address the set-up function itself is returned to */
#define PIECE_SESSION_SETUP 0x48u       /* in a session: the pointer the library calls at the end of a set-up */
#define PIECE_SESSION_FAMILY 0x94u      /* the session's address family, 16 bits */
#define PIECE_SESSION_PAIRED 0x310u     /* not nought: the newer secrecy, with a key of 32 bytes */
#define PIECE_UP 4u                     /* what the phone program's own word about its session holds while the phone's picture is up */
#define PIECE_THERE_FROM 2u             /* and from here up to PIECE_UP: a phone is there, connecting or connected (1: no phone) */

#define PIECE_KIND_SECOND 111u    /* the kind of a stream for a second screen */
#define PIECE_HEAD 128u           /* a message's head */
#define PIECE_CHECK 16u           /* the bytes of check at the end of a picture's body */
#define PIECE_STATE_WORDS 64u     /* room for the state of the secrecy: the library's own is 0xEC bytes */
#define PIECE_STREAMS_NOTED 8u    /* so many kinds of stream of a set-up are noted */
#define PIECE_TEXT 96u            /* the longest text of a name of the piece's own, with the nought at its end */
#define PIECE_SOCKET_ROOM 0xFFFD4000u /* what the library gives its own listening socket for room */

/* A text the library can take for one of its own constant names: the byte 0x56, the kind 7, the mark "constant", a count
 * that is never counted, and the text with a nought at its end (the design, section 8). */
#define PIECE_NAME_MARK 0x00010756u
#define PIECE_NAME_COUNT 0x7FFFFFFFu
typedef struct {
    pu32 mark, count;
    char text[PIECE_TEXT];
} PieceName;

/* ---- the table ---- */
typedef struct {
    /* -- filled from outside, before any pointer is led to the piece -- */
    pu32 mark, version;
    volatile pu32 level; /* the switch: PIECE_OFF and up */
    volatile pu32 stop;  /* not nought: the reader thread ends at its next look (written from outside only) */
    volatile pu32 end_generation; /* the reader of the set-up with this number ends at its next look (its phone has gone) */
    pu32 library;        /* where the phone link's library lies */
    /* The car's own three functions, which every entry goes on into, and where the library's own code is returned to from
     * each of the three calls. */
    pu32 original_property, original_session, original_setup;
    pu32 return_property, return_last, return_setup, return_setup_caller;
    pu32 entry_setup;  /* the piece's own entry for a set-up, as a session's pointer is to hold it */
    pu32 entry_thread; /* and the one a thread begins at */
    /* Routines of the library. */
    pu32 dict_new, dict_keys, dict_values; /* a new dictionary, and the two tables it is made with */
    pu32 dict_set, dict_set_number, dict_get, dict_get_number;
    pu32 list_new, list_table, list_append, list_count, list_at;
    pu32 kind_dict, kind_list, kind_of, release;
    pu32 reply_add, socket_listen, stream_key;
    pu32 secret_begin, secret_head, secret_body, secret_check;
    pu32 command_send;
    /* Names of the library's own. */
    pu32 key_displays, key_uuid, key_features, key_fps, key_wide, key_high, key_mm_wide, key_mm_high, key_more_features;
    pu32 key_streams, key_type, key_port, key_stream_number, key_params, key_whole_picture, key_input_device, key_url;
    /* Functions of the system and of the network, as they are called inside the phone program. */
    pu32 sys_thread, sys_sleep, sys_ticks, sys_close;
    pu32 net_accept, net_recv, net_select, net_close;
    pu32 up_word_at; /* where the phone program keeps its own word about the phone's session (PIECE_UP while it is up); nought: not looked at */
    /* What is declared (the design, section 10). */
    pu32 declare_wide, declare_high, declare_fps, declare_mm_wide, declare_mm_high, declare_features;
    pu32 declare_kind;         /* not nought: the entry says its kind as well (the other published way) */
    pu32 declare_input_device; /* not nought: and a first input device, this one */
    pu32 declare_safe_x, declare_safe_y, declare_safe_wide, declare_safe_high;
    pu32 declare_names_in_answer; /* not nought: the two feature names go into the answer too, where it has none */
    PieceName name_address, name_areas, name_first_area, name_safe, name_origin_x, name_origin_y, name_enabled, name_second_screen;
    PieceName name_show;
    PieceName text_number, text_address; /* the second screen's own number, and the address the phone is to show there */
    /* Room that our program set aside behind the piece: one message, the ring, and the last settings record of the stream. */
    pu32 message_at, message_room, ring_at, ring_room, settings_at, settings_room;
    /* -- written from outside while the piece is at work -- */
    volatile pu32 alive_at; /* the system's clock at our program's last look */
    pu32 alive_ms;          /* so long after it the piece passes everything on and its reader ends (rule 6); nought: no such rule */

    /* -- written by the piece, read from outside -- */
    volatile pu32 tripped, tripped_with; /* why the piece switched itself off, and a number that goes with it */
    volatile pu32 count_property, count_property_elsewhere, count_last, count_answer_none, count_displays, count_declared;
    volatile pu32 count_not_led; /* an answer with one screen, for a session that does not call the piece at its set-ups: nothing declared */
    volatile pu32 count_session, count_session_led, count_session_other;
    volatile pu32 count_setup, count_setup_elsewhere, count_setup_none, count_setup_first, count_setup_streams, count_second;
    volatile pu32 count_setup_other; /* what stood in the caller's variable for the reply was no dictionary: nothing was done */
    volatile pu32 count_alone;       /* an entry or the reader found our program's clock standing still (rule 6) */
    volatile pu32 client;            /* the host's own object for the phone link, as the entry for a single value last found it */
    volatile pu32 kinds_noted[PIECE_STREAMS_NOTED]; /* the kinds of stream the last set-up with streams asked for */
    volatile pu32 displays_seen;                     /* how many entries the list of screens had at the last answer; all ones: no list */
    volatile pu32 ticks_first_property, ticks_first_session, ticks_first_setup, ticks_streams; /* the clock at each first, for one connection */
    /* -- the second stream -- */
    volatile pu32 stream_up; /* a port was given for this session's second stream */
    volatile pu32 generation;
    volatile pu32 session;   /* the session whose set-up was answered: commands for the second screen go to it */
    volatile pu32 port, listener, connection, thread, thread_number;
    volatile pu32 reader_generation; /* the number of the set-up whose reader was made last: the reader takes it for its own */
    volatile pu32 readers;   /* 1 from before a reader thread is made until it has ended: there is never more than one */
    volatile pu32 looks_refused; /* how many looks at a socket the network has refused in a row */
    volatile pu32 clear_off; /* a picture's check did not hold: from here on pictures are counted and not cleared */
    volatile pu32 count_accepted, count_messages, count_pictures, count_settings, count_other, count_bytes, count_cleared, count_bad;
    volatile pu32 count_short; /* pictures too short to hold a check: counted, and neither cleared nor called bad */
    volatile pu32 last_length, last_kind;
    volatile pu32 ask_whole, count_asked; /* written from outside: ask the phone for a whole picture; and how often it was asked */
    volatile pu32 count_unsent;           /* commands not sent: the session they were for is not the phone link's any more, or is not up */
    volatile pu32 count_sent_refused, sent_answer; /* commands the library's sender refused, and what it last answered */
    volatile pu32 shown;                  /* the phone was told what to show there, and the library's sender took the command */
    volatile pu32 show_wanted, show_tries, show_tried_at; /* from the stream's first picture on it is owed; tried so often, last then */
    /* The stream's last settings record, kept for a reader that comes late: the bytes at settings_at, their count written
     * after them, and how many records were kept, counted up before the bytes are written and after. */
    volatile pu32 settings_bytes, settings_count;
    pu32 key[8];
    pu8 counter[8];
    pu32 state[PIECE_STATE_WORDS];
    pu32 scratch[8];     /* words whose addresses are handed to routines of the library, by the three entries */
    pu32 reader_words[8]; /* and by the reader thread, which runs beside them */
    pu8 head[PIECE_HEAD];
    /* -- the ring: messages one after another, each with its length, its kind and its place in the row in front -- */
    volatile pu32 ring_total; /* how many bytes of the ring were used up since the piece was placed, what is left over at each turn with them */
    volatile pu32 ring_count; /* how many messages were put */
    volatile pu32 ring_turns; /* how often the ring began at its start again */
    volatile pu32 ring_put;   /* where the next message goes; written last */
} PieceTable;

/* A message in the ring: three words, then the bytes, then nothing up to a multiple of four. A length of all ones says:
 * the row goes on at the ring's start. */
#define PIECE_RING_HEAD 12u
#define PIECE_RING_TURN 0xFFFFFFFFu

/* ---- the logic (inside/piece.c) ---- */
void piece_on_property(PieceTable *t, pu32 entry_sp, pu32 key, pu32 returns_to);
void piece_on_session(PieceTable *t, pu32 server, pu32 session);
void piece_on_setup(PieceTable *t, pu32 entry_sp, pu32 request, pu32 returns_to, pu32 session);
void piece_reader(PieceTable *t);

/* ---- what the logic stands on (the unit: inside/piece_unit.c; the PC: tests/piece_harness.c) ---- */
pu32 piece_call(pu32 routine, pu32 a, pu32 b, pu32 c, pu32 d, pu32 e, pu32 f, pu32 g);
pu64 piece_call_wide(pu32 routine, pu32 a, pu32 b, pu32 c);

#endif
