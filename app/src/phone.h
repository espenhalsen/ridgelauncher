/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The phone picture in the program's own view (from version 0.8): what its parts share.
 * What the whole does, and the rules it writes under, are in
 * docs/plans/2026-12-28-version-0.8-design.md. */
#ifndef RIDGE_PHONE_H
#define RIDGE_PHONE_H

#include "os.h"

/* ---- phone.c: the keeper, and the places of the car's phone program ----
 *
 * The places are those of one build of that program, known by the checksum of its code. Each is
 * verified by us to hold what is said of it, in the copies of test T-0016; what the program's
 * own code does with each was read in our copy of it (the design, section 13). */

#define PHONE_BASE 0x10000u      /* where the program lies in its own memory */
#define PHONE_CODE_FROM 0x1E000u /* the part of its code the build is known by: from here */
#define PHONE_CODE_TO 0x38000u   /* up to here, and not with it */
#define PHONE_BUILD 0x4971FD1Fu  /* the checksum of that part in the build the places are known for */

#define PHONE_WORD_OF_THE_HOME_SCREEN 0xC2ADCu /* the last word the home screen said about the screen: PHONE_SAYS_... */
#define PHONE_CLIENT 0xD038Cu                  /* a pointer to the client object of the phone link */
#define PHONE_SESSION 0xD0390u                 /* 1 no phone, 2 and 3 connecting, 4 connected */
#define PHONE_WHAT_TO_OPEN 0xD0398u            /* what the phone is to open when it is asked for its screen; nought: what was open last */
#define PHONE_SCREEN 0xD03A8u                  /* a pointer to the screen object; at PHONE_SCREEN_OWNER in it, who has the screen */
#define PHONE_INPUT 0xD03ACu                   /* a pointer to the input object */
#define PHONE_ASK_THE_PHONE 0xD03B9u           /* a byte: the phone is to be asked for its screen at the next chance */
#define PHONE_BUT_DO_NOT 0xD03BCu              /* a byte: but it is not to be asked (the driver's own touch on the icon has asked already) */
#define PHONE_PLAYER_HAS_LOADED 0xD03EDu       /* a byte: the car's own player has loaded the stream; only ever read here */
#define PHONE_LIBRARY_SLOT 0xBF124u            /* the address of a function of the phone link's library, PHONE_SLOT_LEADS into it */
#define PHONE_FIXED 10
extern const u32 phone_fixed[PHONE_FIXED];     /* those ten: the fixed addresses that have to stand in the code itself */

#define PHONE_SCREEN_OWNER 0x1Cu /* in the screen object: 0 the car, 1 and 2 lent to the car, 3 the phone (4 is tested by the code and never written) */

enum { /* what the home screen says is in front; any other number is dropped by the phone program */
    PHONE_SAYS_CAMERA, PHONE_SAYS_TELEMATICS, PHONE_SAYS_MEDIA, PHONE_SAYS_THE_PHONE, PHONE_SAYS_DISPLAY_OFF, PHONE_SAYS_POP_UP,
    PHONE_SAYS_OTHER
};

u32 phone_code_sum(const u8 *code, u32 bytes);                 /* the checksum a build is known by */
u32 phone_code_names(const u8 *code, u32 bytes, u32 address);  /* how often that address stands as a whole word in the code */
int phone_code_is_the_build(const u8 *code, u32 bytes, u32 *sum, u32 *lacks); /* rule 2 of phone.c */
#if RIDGE_HOSTED
i32 phone_code_file(const wch *path); /* for the tests and the desk: rule 2 held against a copy of the program as it lay in memory; 0 when it holds */
#endif

#if RIDGE_CE
/* The keeper as the face sees it (the unit's program only). */
enum { PHONE_IDLE, PHONE_CONNECTING, PHONE_WAITING, PHONE_OURS, PHONE_LENT };
typedef struct {
    u32 stage;     /* the highest stage the stick allows; nought: the keeper does nothing */
    int build;     /* 0: the phone program has not been looked at; 1: the build the places are known for; -1: another, and nothing is written */
    u32 sum;       /* the checksum of its code as found */
    u32 session, word, owner; /* as last seen in the phone program: the session, the home screen's word, who has the screen */
    int phase;     /* PHONE_IDLE to PHONE_LENT */
    int size_ours; /* the next phone is told the large size */
    u32 told_width, told_height; /* what the connected phone was told, as far as this program knows; nought when it does not */
    int stood_down; /* a place held something unknown: nothing more is written by this start of the program */
    u32 calls, calls_failed;    /* calls made through the car's call system, and how many of them were not answered as done */
    u32 pictures, keys, lost;   /* from the ring, since the phone connected: pictures seen, those that need nothing before them, times begun anew */
    u32 width, height;          /* of the pictures, by their parameter set; nought before one was seen */
    u32 hidden;                 /* large pictures kept from the car's own player */
    u32 ring;                   /* the video ring: 0 not open; 1 found in the phone program's memory and open; 2 open and guarded */
} PhoneStatus;

/* The keeper lives in the program that carries out the plan (the design, section 14): begun by a line of the plan, ended by one. */
int phone_start(u32 stage); /* starts the keeper on a thread of its own; 1 when it runs */
int phone_running(void);
int phone_end(void);                     /* the keeper is told to end, and waited for; 1 when it has ended (it may take the time of a call in flight) */
int phone_way_back(void);   /* with no keeper running: what an earlier life of the program left on record is put back; 1 when nothing is left */
int phone_on_record(void);  /* how many things the keeper's record says are still changed in the phone program */

/* The face is another program, which the car starts and ends as it likes. The two meet in one small piece of shared memory of
 * this program's own: the face says whether its large view is up and that a press began; the keeper says where it stands. */
void phone_face_says(int large, u32 decoded, u32 drawn); /* called by the face at every word of its picture and at every change of
                                             its tile: whether its large view is up, and how many pictures it has decoded and drawn */
void phone_face_pressed(void);            /* a press began in the picture */
int phone_face_notice(u32 *finger, u32 *time); /* the face asks: has the keeper found a press that no notice was given of? */
void phone_face_wants_anew(void);         /* the face asks for the stream begun anew: the screen given back and asked for again */
u32 phone_face_ours_count(void);          /* how often the keeper has asked the phone to draw for the program */
int phone_face_draws_for_us(void);        /* for the ring's reader in the face, on its thread alone: the phone draws for the program now */
void phone_face_alive(void);              /* the face says it lives, between its words (from its drawing) */
void phone_face_noticed(u32 answer);      /* the face says: the notice was given, and what the car's library answered */
int phone_face_hears(PhoneStatus *out);   /* where the keeper stands; 1 when a keeper is alive */

/* ring.c, the unit's side. The keeper finds the ring in the phone program's memory first (phone.c, rule 4); only then is it
 * opened here, by its name, and only when that name was there already. */
int ring_open(int to_write);          /* 1 when it is open; with to_write also its lock and its event, so that the guard can declare it empty */
void ring_close(void);
int ring_is_open(void);
int ring_read_start(void);            /* reading along on a thread of its own, from the writer's place on */
void ring_read_stop(void);
void ring_counts(u32 *pictures, u32 *keys, u32 *lost, u32 *width, u32 *height, u32 *last_picture_at, u32 *hidden);
void ring_counts_anew(void);          /* a phone has connected: count from nought */
void ring_reader_counts(u32 *bytes, u32 *behind_most); /* for the log: the bytes read as pictures, and the furthest the reader lay behind since last asked */
int ring_guard_start(void);           /* large pictures are kept from the car's own player from now on */
void ring_guard_expect(int large);    /* what the phone that connects was told: large pictures are to be expected, or not */
void ring_guard_stop(void);
int ring_guarded(void);               /* 1 while the guard is in place */
#endif

/* ---- decode.c: the client of the unit's own decoder (the unit's program only) ---- */
#if RIDGE_CE
int decode_there(void);                 /* the decoder's library and its functions are there */
void decode_close(void);                /* the decoder let go */
void decode_end(void);                  /* and the library told the end, when the program ends */
int decode_give(const u8 *data, u32 length, u32 time_low, u32 time_high); /* one whole picture, a start code in front of each unit, and the eight bytes the ring has in front of it; 1 when the decoder has it */
int decode_copy_out(void);              /* what the decoder has handed back is looked at, and the newest picture copied out; 1 when there was anything */
const u8 *decode_newest(u32 *width, u32 *height, u32 *number); /* the newest picture: brightness, then pairs of colour; NULL when none */
void decode_counts(u32 *given, u32 *decoded, u32 *errors, u32 *refused, u32 *first_sum);
void decode_times(u32 *copied, u32 *passed_over, u32 *copy_ms, u32 *copy_ms_most, u32 *wait_ms_most); /* where the time goes, for the log */
#endif

/* ---- touch.c: a press in the phone's picture handed on to the phone program (the unit's program only) ---- */
#if RIDGE_CE
int touch_there(void);                   /* the notice can be given: the car's library is there and has its one object */
u32 touch_notice(u32 finger, u32 time);  /* the notice itself; what the library answers */
int touch_follow_start(void);           /* the face's part: from now on the notice of a press the keeper has found is given */
int touch_left_out(void);               /* 1: the touch library ended this program the last time, and is left out by this face */
void touch_follow_stop(void);
#endif

/* ---- picture.c: the phone's picture drawn inside Qt's own drawing (the unit's program only) ---- */
#if RIDGE_CE
void picture_place(i32 x, i32 y); /* where the picture's upper left corner belongs in the view */
int picture_draw(void);           /* at the moment Qt has drawn the frame, and at no other: 1 when a picture was drawn */
u32 picture_drawn(void);          /* how many times */
#endif

/* ---- h264.c: what the program reads of the picture stream itself ----
 *
 * Only two things, and neither is decoding: how large the pictures are (from a sequence
 * parameter set, before a decoder is opened for that size), and where the units of a picture
 * begin and what kind each is (so that the stream can be handed on in the form the unit's
 * decoder takes, and so that a start can be made at a picture that needs nothing before it). */

typedef struct {
    u32 width, height;             /* the picture as it is to be shown */
    u32 coded_width, coded_height; /* as it is coded: whole blocks of 16 */
    u32 left, top;                 /* where the shown picture begins inside the coded one */
    u32 profile, level, references;
    int frames_only;
} H264Size;

/* A sequence parameter set, from the byte that says its kind, without a start code or a length
 * in front. 1 when it was read to its crop and says a size this program can take; 0 otherwise,
 * with nothing read past the end of what was handed over. */
int h264_size(const u8 *unit, u32 length, H264Size *out);

#define H264_KEY 5         /* a part of a picture that needs nothing before it */
#define H264_SET 7         /* a sequence parameter set */
#define H264_PICTURE_SET 8 /* a picture parameter set */
#define H264_SIDE_MOST 4096u /* the widest and the highest picture a parameter set may say */

typedef struct {
    u32 units, bad;                         /* how many units; how many of them are empty or marked forbidden */
    u32 kinds;                              /* bit k is set when a unit of kind k is there */
    u32 set_at, set_length;                 /* the first sequence parameter set, from the byte that says its kind */
    u32 picture_set_at, picture_set_length; /* the first picture parameter set, likewise */
    u32 picture_at;                         /* where the first unit that is part of a picture begins, start code and all; the length if none is */
    int had_lengths;                        /* the units had lengths in front; they have start codes now */
} H264Seen;

/* The units of one record of the stream. As the phone program hands it on, each unit has its
 * length in front, in four bytes, the most significant first; the unit's decoder wants a start
 * code there (0, 0, 0, 1), which is as long, so the lengths are written over in place. Data that
 * has start codes already is only looked through. 1 when the data is a run of whole units from
 * its first byte to its last; 0 otherwise, with the data left as it was. */
int h264_units(u8 *data, u32 length, H264Seen *seen);
#if RIDGE_CE
int decode_open(const H264Size *size);  /* decode.c: the decoder opened for pictures of that size; 1 when it runs */
void ring_hand_to(void (*take)(u8 *picture, u32 length, const H264Seen *seen, u32 time_low, u32 time_high)); /* ring.c: the reader hands each picture on */
int pictures_start(void);               /* picture.c: the face's own way from the ring to the newest picture begins; 1 when it runs */
int pictures_left_out(void);            /* 1: the decoder ended this program the last time it was asked, and is left out by this face */
void picture_want(int yes);             /* the phone's picture is to be drawn (the large view is up and the phone draws for the program), or not */
void pictures_ask_anew(const char *why); /* the face asks the keeper to have the stream begun anew, as often as picture.c allows */
void decode_forget_for(u32 beginning);  /* what was decoded before the phone was last asked to draw for the program is forgotten (once for each asking) */
int ring_is_reading(void);              /* ring.c: 1 while the reader's thread lives */
void pictures_stop(void);
void pictures_counts(u32 *given, u32 *decoded, u32 *drawn, u32 *width, u32 *height);
#endif

/* ---- ring.c: the ring through which the phone program hands the video on ----
 *
 * Memory that the phone program and the car's own player share: six words and then the data.
 * The phone program writes records into the data, round and round; the player takes them. This
 * program reads along with a place of its own and takes nothing. */

#define RING_MARK 0x11435612u /* the ring's first word; anything else is no ring */
#define RING_HEAD 0x18u       /* six words: the mark, put, got, used, readers, stop */
#define RING_DATA 0x70800u    /* the bytes of data behind them */
#define RING_WHOLE (RING_HEAD + RING_DATA)
#define RING_PUT 4u           /* where the writer is, counted in the data */
#define RING_GOT 8u           /* where the reader that takes is */
#define RING_USED 12u         /* how much waits for it */
#define RING_STOP 20u         /* not nought: the reader is to end once the ring is empty */

typedef struct {
    u32 at;                  /* where the next record begins, counted in the data */
    u32 seen;                /* where the writer was at the last look */
    u32 time_low, time_high; /* the time of the picture that follows, once its record has been passed */
    int timed;
    u32 pictures, lost, bad, large; /* counts, for the log */
} RingPlace;

enum {
    RING_WAIT,      /* nothing whole has arrived since the last look */
    RING_PICTURE,   /* one picture was copied out */
    RING_LOST,      /* the writer went round us, or what stood at our place was no record: begun anew at the writer's place */
    RING_NOT_A_RING /* the mark is not there, or the writer's place lies outside the data */
};

/* Begin at the writer's place: what lies before it is not ours. 0 when it is no ring. */
int ring_begin(RingPlace *place, const volatile u8 *ring);
/* One look. Copies at most one picture into `out` (at most `cap` bytes; a larger one is passed
 * over and counted) and says what it found. Never writes to the ring. */
int ring_next(RingPlace *place, const volatile u8 *ring, u8 *out, u32 cap, u32 *length);

#if RIDGE_HOSTED
/* For the tests and the desk: the reading run over copies of a ring that lie as files 00.bin,
 * 01.bin and so on in a folder, each the ring as it stood at one moment. `ring_at` is where the
 * ring begins inside each file. `from` below nought: begin as in the car, at the writer's place
 * in the first file; otherwise at that place of the data, with all the first file holds taken
 * as arrived. `takes`, when not nought: no more pictures than that are taken from each file, as
 * by a reader that is kept from reading for a while. Returns the number of pictures read, or -1. */
i32 ring_files(const wch *folder, u32 ring_at, i32 from, u32 takes);
#endif

#endif
