/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The phone's own view for the driver display (from version 0.9): what its parts share.
 * What the whole does, and the rules it runs under, are in docs/plans/2026-12-29-version-0.9-design.md. */
#ifndef RIDGE_SECOND_H
#define RIDGE_SECOND_H

#include "os.h"
#include "phone.h"

#if RIDGE_CE
/* How far the stick's plan lets the second keeper go ("second N"). Each step is everything of the steps before it and one
 * thing more, and each is begun only when the one before it has held. */
enum {
    SECOND_NOTHING,
    SECOND_COUNTS,  /* 1, step A: the piece is placed, the pointers are led, everything is passed on and counted */
    SECOND_TAKES,   /* 2, steps B and C: the second screen is declared, its stream taken in, its messages counted */
    SECOND_CLEARS,  /* 3, step D: the secrecy is taken off; the clear messages are read out of the phone program */
    SECOND_DECODES, /* 4, step E: the face decodes them */
    SECOND_SHOWS    /* 5, step F: the driver display's plane is led to the picture */
};
#define SECOND_STEPS 5u

typedef struct {
    u32 allowed;   /* the highest step the stick allows; nought: no second keeper is at work */
    u32 level;     /* how far the piece may go now: the word of its table (inside/piece.h) */
    u32 reached;   /* the highest step that has held, in this start of the program or one before it */
    int placed;    /* 1: the piece is in the phone program, written and read back; -1: it could not be, and why is in the log */
    int led;       /* the phone link's two pointers lead to the piece now */
    int stood_down; /* something was not as this program knows it: nothing more is written but the way back */
    u32 tripped;   /* why the piece switched itself off (inside/piece.h), or nought */
    u32 way;       /* which of the two published ways of declaring is in use: 1 or 2; 3: this phone took neither */
    u32 stream;    /* the second stream: 0 not up; 1 a port was told; 2 the phone has connected to it */
    u32 messages, pictures, cleared, bad, lost; /* of the second stream, since this phone connected */
    u32 width, height; /* what its settings record says; nought before one was read */
    u32 plane;     /* the driver display's plane: 0 the car's own; 1 an address of this program's may stand in it (the face keeps its
                      memory); 2 the car's own, and left alone by this start (the log says why) */
    u32 ended;     /* from version 0.10: not nought when the record says that no phone is told of a second screen any more: 1 two phones
                      in a row that were told did not stay; 2 the piece switched itself off; 3 no phone asked under either way */
    u32 phone;     /* from version 0.10: a phone link's object is there, by this keeper's own look: a phone is connected */
    u32 unknown;   /* from version 0.10: the car's phone program, or its library for the phone link, is another build than the one this
                      program knows: nothing was written, and nothing will be */
} SecondStatus;

int second_start(u32 allowed); /* starts the second keeper on a thread of its own; 1 when it runs */
int second_running(void);
int second_end(void);          /* it is told to end, and waited for: the switch to nought and the pointers back; 1 when it has ended */
int second_way_back(void);     /* with no second keeper running: what an earlier life left on record is put back; 1 when nothing is left */
int second_on_record(void);    /* how many things its record says are still changed in the phone program */
void second_status(SecondStatus *out);
/* From version 0.10: the driver's own word to try anew (the page's switch for the map, turned on again after this program had
 * turned it off). With no second keeper running: what the record holds against the second screen is set to nought: the
 * phones in a row that did not stay, the piece's own switching off, and the way of declaring. 1 when the record says so. */
int second_forgiven(void);
/* From version 1.0: the driver is being asked to take the phone out and put it in again (the page says so while the phone at
 * hand was told the car's own size before the keeper of the full height was ready). Said at every look at which that holds,
 * by the line that leads both keepers (copy.c). A phone that is gone within a while of this was taken out as asked, and is
 * not held against the second screen (second.c, rule 5). */
void second_asked_out(void);

/* ---- where the second keeper and the face meet: one piece of shared memory of this program's own ----
 *
 * Only the copy of the program that carries out the plan touches the phone program (the design, section 1). It reads the
 * clear messages of the second stream out of it and puts them into the ring below, in the form the piece's own ring has
 * (inside/piece.h); the face reads them there, decodes, and draws into two pictures of memory the car's graphics library
 * gave it. The face says where those lie and which holds the newest whole picture; the second keeper leads the driver
 * display's plane there (planes.inc), and puts the car's own back when the face's count stands still. */
/* (Its name says which make-up it has: "RIDGE_SECOND_1" was version 0.9.0's, whose record of where the second keeper stands was
 * one word shorter. A face and a second keeper of two versions that are both in a car never meet in one piece of memory that
 * each reads its own way.) */
#define SECOND_MEETING_NAME L"RIDGE_SECOND_2"
#define SECOND_MEETING_MARK 0x32444952u
#define SECOND_RING_ROOM 0x100000u
#define SECOND_SETTINGS_ROOM 2048u
typedef struct {
    volatile u32 mark;
    volatile u32 keeper_count;  /* goes up at every look of the second keeper */
    volatile u32 face_count;    /* goes up while the face's part for the second picture lives */
    SecondStatus status;        /* where the second keeper stands */
    /* what the face says */
    volatile u32 face_decoded, face_drawn; /* pictures of the second stream it has decoded, and drawn into one of its two pictures */
    volatile u32 face_whole;    /* goes up when the face asks for a whole picture: its decoder cannot go on from what comes */
    volatile u32 face_given;    /* pictures its decoder has taken: an asking after which this moves was not in vain */
    volatile u32 surface[2];    /* where its two pictures lie, as the display unit counts; nought: it has none */
    volatile u32 front;         /* which of the two holds the newest whole picture */
    volatile u32 turn;          /* goes up, last, each time `front` holds a new picture */
    /* The stream's last settings record, for a face that comes late: how many were kept (counted up before the bytes are
     * written and after), how long it is, and its bytes. */
    volatile u32 settings_count, settings_bytes;
    u8 settings[SECOND_SETTINGS_ROOM];
    /* the ring of clear messages, from the second keeper to the face */
    volatile u32 ring_total, ring_count, ring_turns, ring_put;
    u8 ring[SECOND_RING_ROOM];
} SecondMeeting;
SecondMeeting *second_meeting(int make); /* made by the second keeper (1); only opened, where it is there already, by the face (0); NULL when it cannot be had */

/* planes.inc: the driver display's plane, for the second keeper's thread and no other while it runs. */
int plane2_lead(u32 address);  /* 1: plane 2's two addresses hold that picture; 0: not now; -1: left alone by this start */
int plane2_back(void);         /* the car's own two back; 1 when nothing is left on record */
int plane2_on_record(void);
int plane2_shown(u32 *first, u32 *second); /* which plane goes to which of the display unit's two outputs, for the log */

/* second_face.c: the face's part. */
int second_face_start(void);   /* at every look of the face: it begins once a second keeper's meeting place is there; 1 when it runs */
void second_face_stop(void);
void second_face_first(int wanted, u32 came, u32 decoded); /* the first picture, at every look: what the second watches it by */
int second_face_yield(void);   /* the first picture's decoder could not be opened: the second lets its own go; 1 when it had one */
extern volatile int decode_second_stays; /* decode.c: the second picture's threads could not be ended: the library is not told the end */

/* decode2.c: a second instance of the client of the unit's decoder (decode.c compiled once more), for the second picture. */
int decode2_there(void);
int decode2_open(const H264Size *size);
void decode2_close(void);
void decode2_end(void);
int decode2_give(const u8 *data, u32 length, u32 time_low, u32 time_high);
int decode2_copy_out(void);
const u8 *decode2_newest(u32 *width, u32 *height, u32 *number);
void decode2_counts(u32 *given, u32 *decoded, u32 *errors, u32 *refused, u32 *first_sum);
void decode2_times(u32 *copied, u32 *passed_over, u32 *copy_ms, u32 *copy_ms_most, u32 *wait_ms_most);
void decode2_forget_for(u32 beginning);

/* How long things take, in milliseconds: the unit's own times, which a test on a PC makes shorter. */
extern struct second_times {
    u32 look;     /* between two looks while a phone is there */
    u32 idle;     /* and while none is */
    u32 hold;     /* how long a step has to have stood before it counts as held */
    u32 came_up;  /* how long a phone that was told of the second screen has to be connected */
    u32 report;   /* between two lines of counts in the log */
    u32 ask_first, ask_again; /* before the first asking for a whole picture, and between two */
    u32 alone;    /* how long the piece goes on without a look of this program's (inside/piece.c, rule 6) */
    u32 face_gone; /* a face whose count has stood still this long is gone, and its memory with it */
    u32 back_again; /* between two askings for the driver display's plane back, while it cannot be put back */
    u32 leave;     /* from version 0.10: how long the plane stays led after the phone has gone, while the face lets what it shows go out */
    u32 asked_out; /* from version 1.0: for how long after the driver was last asked to take the phone out its going is the driver's doing */
} second_times;
#endif

#endif
