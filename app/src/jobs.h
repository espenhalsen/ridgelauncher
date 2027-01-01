/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The two pieces of work the program can do, run on a thread of their own so
 * that whoever started them stays alive to watch over them, and what they
 * tell that watcher. */
#ifndef RIDGE_JOBS_H
#define RIDGE_JOBS_H

#include "os.h"

/* JOB_HOLD, from version 0.3: the part of the work that needs a phone session. It runs a plan that
 * is handed over as text, waits where that plan says to, and writes to the program's hold in the
 * unit and never to the stick, which the unit cannot reach while such a session runs. */
enum { JOB_NONE, JOB_REPORT, JOB_COPY, JOB_HOLD, JOB_BRING };
/* JOB_BRING: what the hold holds is moved to the stick (hold.c). */
enum { JOB_IDLE, JOB_RUNNING, JOB_DONE, JOB_FAILED, JOB_STOPPED };

typedef struct {
    volatile i32 kind;
    volatile i32 state;
    volatile i32 stop;        /* set by the screen, read by the work */
    volatile u32 stop_asked;  /* tick count when it was set */
    volatile u32 files;       /* files and memory images written */
    volatile u32 failed;      /* items that could not be read or written */
    volatile u32 kilobytes;   /* written so far */
    volatile u32 started, ended; /* tick counts */
    volatile u32 changed;     /* goes up whenever something above changes */
    volatile u32 alive;       /* goes up whenever the work has done anything at all, however small */
    volatile u32 waiting;     /* a "wait" line of the plan is waiting: the seconds it has left, at least 1; 0 otherwise */
    volatile u32 waiting_stick; /* a "stick" line is waiting for the stick to come back: the seconds it has left; 0 otherwise */
    wch current[PATH_CAP];    /* what is being worked on */
    wch note[160];            /* one sentence for the person, in Norwegian */
} JobStatus;

extern JobStatus job;

int job_start(i32 kind);      /* 0 when one is already running or it could not start */
void job_stop(void);
int job_running(void);
int job_wanted_by_stick(void);/* the stick holds RIDGE\auto.txt: start copying without being asked */
int job_unit_wanted_by_stick(void); /* the stick holds RIDGE\unit.txt: the report of the unit and its lists, which hold the car's identity */
void job_run_here(i32 kind);  /* same work on the calling thread, for tests and for a unit without a screen */

i32 selftest_run(void);       /* selftest.c: the number of checks that failed */

/* report.c: everything that can be learned by asking the system. report.txt is short; the two
 * long lists, registry.txt and tree.txt, come later, and windows.txt last of all. */
void report_write(void);
void report_write_lists(void);
void report_write_windows(void);

/* copy.c: the unit's software to the output folder. When the plan was not carried out to
 * its end, a note says why. */
enum { COPY_NOT_DONE = -1, COPY_CUT_SHORT = 0, COPY_COMPLETE = 1 };
int copy_run(const wch *plan_file);
extern int copy_careful;     /* leave out what asks about or reads other programs and the window system */
extern u32 wait_step_ms;     /* for the tests: the pause between two looks of a "wait" line, in place of the built-in one */
extern u32 stick_go_ms;      /* for the tests: how long a "stick" line gives a stick that is there to go away */

/* hold.c: everything in the hold to the output folder, which must be on the stick. 1 when the hold is empty afterwards. */
int hold_bring_out(void);
extern int copy_wrote_lists;  /* set by copy_run when its plan has already written the two long lists */
extern u32 copy_no_room;      /* things the last copy left out because they did not fit on the stick */
extern u32 copy_write_failed; /* things the last copy could not write whole though there was room */
extern int process_list_more; /* the last list of programs was full: more are running than it holds */
/* How many running programs are looked at. The unit runs a few dozen. A PC runs more than the
 * unit's list holds, and the PC build must not meet "the list is full" by accident in every
 * test; that limit is tried on a made-up unit instead. */
#if RIDGE_CE
#define PROGRAM_LIST 160
#else
#define PROGRAM_LIST 2048
#endif
u32 copy_image_extent(HANDLE process, uptr base, u32 least);

/* status.c: where the work stands, written by the program that does the work and read by the
 * program that shows its face. One record, a few lines of text. */
enum { PHASE_NONE, PHASE_WORK, PHASE_WAIT_PHONE, PHASE_SESSION, PHASE_WAIT_STICK, PHASE_BRING, PHASE_DONE,
       PHASE_FAILED, PHASE_STOPPED,
       PHASE_HOME, /* from version 0.10: the working copy of a program that runs without a stick is at its work (the plan's line "home") */
       PHASE_COUNT };
typedef struct {
    i32 phase;
    u32 files, failed, kilobytes;
    u32 seconds;       /* since this program's work began */
    u32 wait_left;     /* seconds left of a wait for a phone session; 0 when none is waited for */
    u32 held;          /* files held in the unit that have not been brought out to the stick */
    u32 session;       /* what a start by the car may do while this work lives through a phone session and no stick can
                          be reached: SESSION_FACE and the rest. The work looked at the stick while the stick was there. */
    u32 ticks;         /* the system's count of milliseconds when the record was written */
    u32 home;          /* from version 0.10: not nought when the work is that of a program without a stick (HOME_... below) */
    char current[128]; /* what is being worked on: the end of its name */
} Status;
#define STATUS_BEAT_MS 5000u                          /* a record that has not changed is written anew this often */
void status_begin(void);                              /* the work begins now: the clock of the record starts */
void status_part_done(void);                          /* a part of the reading has ended: its numbers are kept for the sum */
void status_part_begins(void);                        /* the next part has been started: its numbers are added to what is kept */
void status_tell(i32 phase);                          /* write the record if it has changed or a second has passed */
void status_tell_now(i32 phase);                      /* write it whatever */
i32 status_text(char *out, i32 cap, const Status *s); /* the record as the file holds it; the number of bytes */
int status_parse(const char *text, i32 n, Status *out); /* 1 when the text is one whole record */
int status_read(Status *out);                         /* 1 when the file holds one whole record */
extern u32 status_held;                               /* what the work knows is held in the unit; goes into the record */
extern u32 status_session;                            /* what a start without the stick may do while this work lives; goes into the record */
#define SESSION_FACE 1u  /* show the face: the stick asks for it, the guard is proven on it and a face came up whole on it */
#define SESSION_LARGE 2u /* offer the large view: the stick asks for it and no try of it on that stick failed */
#define SESSION_HOLE 4u  /* leave a part of the large view undrawn after a while: the stick asks for it */
extern int status_wanted;                             /* the record is written at all: only when the stick asks for the face */
extern u32 status_home;                               /* what a working copy without a stick says of itself; goes into the record */

/* home.c (from version 0.10): what the program keeps for itself when it runs with no stick in the car. */
typedef struct {
    int full;      /* the phone's picture in full height */
    int map;       /* the phone's map in the driver display */
    int map_ended; /* 1: the map was switched off by the program itself, not by the driver (the second keeper's record holds something
                      against the second screen), and it is off; 2: it was, and the driver has switched it on again: the word to try
                      anew, which the work acts on and takes away (the second reader of 2026-12-31, finding B2) */
} Settings;
int settings_read(Settings *out);        /* 1 when a record was read; without one, both are on */
int settings_read_tried(Settings *out);  /* for one who is about to write them anew: 1 read; 0 none was ever written (both on); -1
                                            there, and not to be read now */
int settings_write(const Settings *in);  /* 1 when it is written whole */
/* The language the driver chose on the page (from version 1.0): the two small letters of a language file, in a record of
 * its own. */
int language_read(char out[3]);          /* 1 when a record names one (out is then its two letters and a nought); 0 none; -1 there,
                                            and not to be read now */
int language_write(const char *id);      /* 1 when it is written whole */
typedef struct {
    u32 failed;  /* starts in a row after which the unit went down within a minute of a risky moment */
    u32 unit;    /* when the unit itself began, by its own clock in seconds, at the last risky moment; nought: not known */
    u32 ticks;   /* the unit's count of milliseconds at that moment */
    int safe;    /* that moment was lived through */
    u32 gone;    /* a working copy went out of order in this stretch of the unit being up: 1 counted in `failed`; 2 said by that
                    copy itself as its last word, and counted by nobody yet (from the fifth form of the rule: home.c) */
} HomeRecord;
#define HOME_PAUSE_AT 2u     /* so many failed starts in a row, and the program rests */
#define HOME_NOTHING_AT 4u   /* so many, and a start the car makes by itself shows nothing at all */
#define HOME_RISK_MS 60000u  /* how long after a risky moment the program has to live for it to count as lived through */
#define HOME_OWN_START_MS 120000u /* a start this long after the unit's own is a touch of the tile, not the car's own start */
enum { HOME_GO, HOME_PAUSED, HOME_NOTHING };
int home_record_read(HomeRecord *out);
int home_record_read_tried(HomeRecord *out); /* 1 read; 0 none was ever written; -1 there, and not to be read now */
int home_record_write(const HomeRecord *in);
u32 home_unit_now(void);
int home_unit_anew(const HomeRecord *before, u32 unit_now, u32 ticks_now);
int home_judge(const HomeRecord *before, u32 unit_now, u32 ticks_now, HomeRecord *after); /* what a start makes of the record before it: HOME_GO and the rest */
int home_risk(void);   /* a risky moment begins now; 1 when the record says so */
void home_risk_now(void); /* the same in one try and without waiting: the last word of a working copy that ends on a fault of its own */
int home_safe(void);   /* the last one was lived through; 1 when the record says so, or there is none */
int home_again(void);  /* the driver's word: start again, the count at nought; 1 when the record says so */
u32 home_failed_now(void); /* a working copy ended out of order: counted as a start that failed; how many in a row now */
int home_gone_said(void);  /* a working copy has said, as its last word, that it is ending on a fault, and nobody has counted it */
/* What a working copy without a stick says of itself in its record (Status.home), for the page: */
#define HOME_WORKS 1u        /* it is one */
#define HOME_FULL 2u         /* the keeper of the full height is at work */
#define HOME_MAP 4u          /* the second keeper is at work */
#define HOME_STICK 8u        /* a stick with a folder RIDGE is in the car: this work is ending, and the stick rules from the next start */
#define HOME_MARKER L"at-home.txt" /* the file a run without a stick leaves in its folder in the hold (os.c, hold_trim) */
#define HOME_FOLDERS 20u     /* so many folders of runs without a stick are kept in the hold */
#define HOME_BYTES (8u * 1024u * 1024u) /* and so many bytes of them at most */
#define HOME_LOG_BYTES (1024u * 1024u)  /* what one run without a stick may write of its log */
extern int job_at_home;      /* the work in hand is that of a program without a stick: its plan is the one built in for that */
extern u32 home_fault_look;  /* for the tests: the line "home" faults on purpose at its look of that number (copy.c) */

/* face.c: the program's picture on the car's screen, through the car's own Qt. handed: the words
 * the car's interface handed the program. told: what the face may do and whom it tells. 1 when
 * Qt's event loop ran to its end. */
typedef struct {
    void (*came_up)(void);     /* called once, when the face has been up for a while with its picture answering */
    int large;                 /* the stick asks for the large view to be offered (the car's page group view) */
    void (*large_began)(void); /* called before the car is first asked for the large view */
    void (*large_held)(void);  /* called once, when the picture has been in the large view for a while */
    int hole;                  /* the stick asks for a part of the large view to be left undrawn once it has been up a while */
    void (*where)(i32 state, int hole); /* called when the tile has come to another state, and when the hole comes or goes */
    void (*hole_began)(void);  /* called before a part of the large view is first left undrawn */
    void (*hole_held)(void);   /* called once, when it has been so for a while with the picture answering, or went in order */
    void (*left)(void);        /* called when Qt's event loop has ended in order, before anything is taken down */
    /* From version 0.10, for a start with no stick in the car (app.c, "at home"): */
    int home;                                /* the face is the page of that version: three pages and two switches */
    int (*home_state)(void);                 /* asked at every look: HOME_GO, or HOME_PAUSED when the program rests */
    void (*home_setting)(int which, int on); /* the driver turned a switch: 0 the full height, 1 the map in the driver display */
    void (*home_start_again)(void);          /* the driver asks a program that rests to start again */
    void (*home_look)(void);                 /* called at every look: what the start has to see to while its face is up */
} FaceTold;
int face_run(const wch *handed, const FaceTold *told);
extern u32 face_healthy_ms; /* for the tests: how long a face has to be up before it is called whole, in place of the built-in time */
extern u32 face_away_said_ms; /* for the tests: how often a face says that it is still there while the stick is away */
extern u32 face_hole_ms;      /* for the tests: how long the large view is up before a part of it is left undrawn */

/* The word a face leaves for the work about where it stands (app.c writes it, copy.c reads it): the state of its
 * tile, whether a part of its large view is left undrawn, and a count that goes up at every word. One small file in
 * the program's data folder, written whole each time, with a checksum; made only by a face, which is shown only when
 * the stick asks for it. */
typedef struct {
    i32 state;
    int hole;
    u32 count;
    u32 ticks; /* the system's count of milliseconds when the word was written */
} Front;
extern void (*job_while_the_stick_is_there)(void); /* called by the work, on its own thread, at every look for the stick that finds it while a
                                                       phone is waited for (copy.c); set by whoever started the work, or NULL */
int front_parse(const char *text, i32 n, Front *out); /* 1 when the text is one whole word */
i32 front_text(char *out, i32 cap, const Front *f);   /* the word as the file holds it; the number of bytes */
int copy_still_changed(void); /* copy.c: how many words and planes are still on record as changed by this program; -1 when a record cannot be read */
void ridge_qt_message(i32 kind, const void *where, const void *text); /* what Qt calls; never called from the program itself */

/* The copy of this program that is started to be changed (change.inc, rule 6; app.c). It holds
 * four numbers and one instruction for this purpose and for nothing else. The numbers stand in
 * its data, which can be written as it is; the instruction stands in its code, which cannot. */
#if RIDGE_CE
#define PROOF_WORDS 4
#define PROOF_HEAD 0x52494447u        /* the first and the last stay as they are: they mark the place */
#define PROOF_FIRST 0x00001111u
#define PROOF_SECOND 0x00002222u
#define PROOF_TAIL 0x45474449u
#define PROOF_FIRST_PUT 0x0000AAAAu   /* what the two in the middle are changed to */
#define PROOF_SECOND_PUT 0x0000BBBBu
#define PROOF_CODE_BEFORE 0xE3050A01u /* the instruction, as a word: on the unit "put 0x5A01 in the first register" */
#define PROOF_CODE_AFTER 0xE30A0502u  /* and what it is changed to: "put 0xA502 in the first register" */
#define PROOF_VALUE_BEFORE 0x5A01u
#define PROOF_VALUE_AFTER 0xA502u
#define PROOF_SAW 0x5EE25EE2u /* what the copy puts in place of the first of its four numbers when it has seen the middle two change */
#define PROOF_ENDED 20u               /* the copy ends with this, plus 1 if it saw its numbers change, plus 2 for its instruction */
uptr proof_block_address(void);       /* where the four numbers stand */
uptr proof_code_address(void);        /* where the instruction stands */
u32 proof_code_value(void);           /* what the instruction gives when it is run now */
int app_start_target(HANDLE *process, u32 *process_id); /* start that copy; 1 when the system says it started */
extern int change_word_on_stick;      /* copy.c: the stick holds RIDGE\write.txt (seen once, it stays seen) */
#endif

/* show.c: the attempt to show a number on the program's tile through the car's own interface.
 * handed: the words the car's interface handed the program. 1 when every step was taken. */
int show_run(const wch *handed);
void show_end(void);

/* shared by the two */
void job_note(const char *format, ...);
void job_current(const wch *what);
void job_bytes(u32 n);        /* so many more bytes written */
void job_item(int ok);        /* one more file or memory image finished, or failed */
void job_alive(void);         /* called from inside every long loop: the work is not stuck */
void job_own_file_failed(const char *which); /* one of the work's own files could not be written whole */
void job_log_goes_on(void);   /* if the log lost its file and the folder is still there: a new file for the rest */
int job_should_stop(void);
extern const wch *job_plan_file; /* a plan to use instead of the built-in one, or NULL */
extern const char *job_plan_text; /* a plan handed over as text; used in place of any file while it is set */
extern int job_by_stick;         /* the work in progress was started by the stick's auto.txt */

/* Looking at what runs (report.c). */
typedef struct {
    u32 process_id;
    u32 threads;
    uptr base;
    wch exe[PATH_CAP];
} ProcessInfo;

int list_next(HANDLE search, FIND_DATA *found, u32 *why); /* the next entry of a folder; *why: how the listing ended */
i32 process_list(ProcessInfo *out, i32 cap);
i32 module_list(u32 process_id, int (*each)(const MODULE_ENTRY *module, void *argument), void *argument);

#endif
