/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Ridgelauncher: start-up, and what keeps the program alive until its work is done.
 *
 * ON THE UNIT the program is started when its tile is opened, and it has no screen. The window
 * system there says the screen is 1 pixel by 1, and the one time this program started graphics
 * of its own the whole head unit went down (test T-0006, decision D-051). So in the unit build
 * the program makes no window, brings nothing to the front and draws nothing, and it has no
 * function to do any of that with (os_api.inc). It looks for the stick, does the work the stick
 * asks for, writes everything to the stick, and ends:
 *
 *   no stick with a folder RIDGE      from version 0.10 the program is at home (at_home, further down)
 *   RIDGE\auto.txt on the stick       the copy: RIDGE\plan.txt if there is one, or the built-in plan
 *   RIDGE\unit.txt and no auto.txt    the system report and the two long lists (they hold the car's identity: jobs.c)
 *   neither of the two                from version 1.0: nothing but what the unit holds for the stick, the logs of the
 *                                     drives without one (until then such a stick got the report and the lists)
 *
 * The car's own interface started the program and waits for it to show something, which it
 * never will. What the interface does with a program like that is not known. So the program
 * that the tile starts only hands the work on: it starts its own file a second time with the
 * word --work in front of what it was given, sees that the second one is there, and ends. The
 * second one is not the interface's to wait for or to end, and does the work. If a second one
 * cannot be started, the first does the work itself. While the work runs a line goes into the
 * log every ten seconds, so that the log shows for how long the program was let live.
 *
 * From version 0.4 the first one can stay, as an app of the car's own kind: when the stick asks
 * for it with a file RIDGE\face.txt, it shows where the work stands, with a picture that the
 * car's own Qt draws from a file of QML and with two lines of text on its tile (face.c, decision
 * D-067). It still makes no window and draws nothing itself.
 *
 * ON THE PC the same program has a window and takes options, for testing:
 *   --selftest                 run the checks in selftest.c
 *   --job report|copy          do the work without a window
 *   --shot NAME.bmp            draw one screen into the output folder
 *   --screen home|homework|homestopped|work|stopping|stuck|done|stopped|failed|about
 *                              which screen --shot draws, and in what state
 *   --stick FOLDER             a folder that plays the stick (it must hold RIDGE)
 *   --plan FILE                a copy plan to use
 *   --phone-code FILE          hold a copy of the car's phone program, as it lay in memory, against the build the keeper
 *                              of the phone picture knows (phone.c, rule 2): its checksum, and the addresses it uses
 *   --ring FOLDER              read copies of the video ring that lie in FOLDER as 00.bin, 01.bin and so on, each the
 *                              ring at one moment, the way the ring is read in the car (ring.c), and say what they hold
 *   --ring-at N                with --ring: where the ring begins inside each file (a decimal number of bytes)
 *   --ring-from N              with --ring: begin at that place of the data and take all the first file holds as
 *                              arrived (the desk's way with one copy), not at the writer's place
 *   --ring-takes N             with --ring: take no more than N pictures from each file, as a reader that is kept away
 *   --stop-at N                with --job: ask the work to stop once N items are written, as Avbryt does
 *   --tap X,Y[,X2,Y2]          with --shot: press at X,Y and let go there, or at X2,Y2; repeatable
 *   --builtin-font  --day      the built-in letters; the day theme
 *   --show                     open a window and run with it
 *   --idle-ms N                with --show: close after N milliseconds without a touch (90000 otherwise);
 *                              an unread result stays ten times as long
 *   --hung-ms N                work that shows no sign of life for N milliseconds is asked to stop (300000 otherwise)
 *   --longest-ms N             work that is not done after N milliseconds is asked to stop (an hour and a half otherwise)
 *   --hold-longest-ms N        the same for the part of the work that lasts through a phone session (fourteen hours otherwise)
 *   --home-longest-ms N        the same for the work of a program that runs with no stick (which has no longest time otherwise)
 *   --home-again-ms N          a face without a stick starts a working copy anew N milliseconds after the one before (30000 otherwise)
 *   --home-back                the working copy of a program without a stick puts back what was changed and does nothing else: the
 *                              word the face hands the one copy it starts when the program has come to rest
 *   --home-fault-look N        the work of a program without a stick faults on purpose at its N-th look (never otherwise)
 *   --home-fault-silent        and leaves out its last word in the record of starts, as a copy that is ended from outside does
 *   --home-end-failed          for the tests: the working copy of a program without a stick says in its last record of the work that
 *                              it failed, as one does whose bringing out to a stick was left behind
 *
 * The build that runs the unit's code on a PC against a made-up unit (tests/standin.c) takes
 * --job, --plan, --stop-at and --hung-ms too, and --beat-ms N for how often the line in the log
 * comes; --healthy-ms N for how long a face has to be up before it counts as having come up
 * whole; --away-said-ms N for how often a face says that it is still there while the stick is
 * away. Started with none of them it does what the unit does. */
#include "jobs.h"
#include "phone.h"
#if RIDGE_SCREEN
#include "ui.h"
#include "tokens.h"
#endif

#if RIDGE_GL_EMULATION
void gl_emulation_install(void); /* tests/gl_emulation.c */
#endif

#define STOP_WAIT_MS 30000u /* how long the program waits for work it has asked to stop */
/* Work that has shown no sign of life for this long is taken to be waiting on the system for
 * good. Every file, every block written, every entry of a list and every 64 pages of memory is
 * a sign of life, so only one call into the system that never returns takes this long. */
#define HUNG_MS 300000u

static struct {
    int selftest, built_in, day, show, stopping, work, fault, target;
    int home;             /* with --work: the copy that does the work of a program without a stick (from version 0.10) */
    u32 target_moves;     /* for the tests of the copy that lets itself be changed: 1 its numbers, 2 its instruction, 3 both change by themselves */
    i32 job, screen, fake;
    u32 idle_ms, stop_at; /* stop_at is one more than the number given, so that 0 means "not given" */
    u32 hung_ms;          /* in place of HUNG_MS, for the tests */
    u32 longest_ms;       /* in place of LONGEST_MS, for the tests */
    u32 hold_longest_ms;  /* in place of HOLD_LONGEST_MS, for the tests */
    u32 home_longest_ms;  /* for the tests: the work of a program without a stick is asked to stop after so long (in a car it has no longest time) */
    u32 home_again_ms;    /* in place of HOME_WORK_AGAIN_MS, for the tests */
    int home_back;        /* the working copy without a stick only makes the way back (the face's word to it; app.c, home_looked) */
    int home_fault_silent; /* for the tests: a working copy that faults says nothing in the record of starts */
    int home_end_failed;   /* for the tests: a working copy without a stick ends with the word that it failed */
    u32 beat_ms;          /* in place of BEAT_MS, for the tests */
    u32 stay_ms;          /* in place of STAY_MS, for the tests; one more than the number given */
    u32 look_ms;          /* in place of STICK_LOOK_MS, for the tests */
    u32 back_ms;          /* in place of STICK_BACK_MS, for the tests; one more than the number given */
    wch shot[80], stick[PATH_CAP], plan[PATH_CAP];
    wch ring[PATH_CAP]; /* for the tests and the desk: a folder of copies of the video ring, read as the car's would be */
    wch phone_code[PATH_CAP]; /* for the tests and the desk: a copy of the phone program as it lay in memory, to hold rule 2 of phone.c against */
    u32 ring_at;        /* where the ring begins inside each of those files */
    i32 ring_from;      /* one more than the place in the data to begin at; 0: as in the car, at the writer's place */
    u32 ring_takes;     /* not nought: no more pictures than this are taken from each file */
    i16 taps[8][4];
    i32 tap_count;
} option;

/* ---- options ---- */

static const wch *next_word(const wch *p, wch *out, i32 cap)
{
    i32 n = 0;
    int quoted = 0;
    while (*p == ' ') p++;
    for (; *p && (quoted || *p != ' '); p++) {
        if (*p == '"') {
            quoted = !quoted;
            continue;
        }
        if (n < cap - 1) out[n++] = *p;
    }
    out[n] = 0;
    return p;
}

static u32 number_after(const wch **p)
{
    wch word[PATH_CAP];
    u32 value = 0;
    i32 i;
    *p = next_word(*p, word, PATH_CAP);
    for (i = 0; word[i] >= '0' && word[i] <= '9'; i++) value = value * 10 + (u32)(word[i] - '0');
    return value;
}

/* This program's own words all begin with two dashes and come first. On the unit they are
 * --work, which this program puts in front when it starts itself, and --fault right after it
 * for the one copy that proves the guard. The first word that does
 * not begin so ends the reading: what follows is what the car's interface handed over, and no
 * part of that decides anything. It is written to the log. */
#if !RIDGE_SCREEN
static const wch *handed_over = L""; /* what follows the option words: what the car's interface handed the program */
#endif

static void read_options(void)
{
    wch word[PATH_CAP];
    const wch *p = rt_cmdline;
#if RIDGE_HOSTED
    p = next_word(p, word, PATH_CAP); /* the program's own name */
#endif
    for (;;) {
#if !RIDGE_SCREEN
        handed_over = p;
#endif
        p = next_word(p, word, PATH_CAP);
        if (word[0] != '-' || word[1] != '-') break;
        if (wstr_eq_nocase(word, L"--work")) option.work = 1;
        else if (wstr_eq_nocase(word, L"--fault")) option.fault = 1; /* with --work: the copy that proves the guard */
        else if (wstr_eq_nocase(word, L"--target")) option.target = 1; /* with --work: the copy that is started to be changed */
        else if (wstr_eq_nocase(word, L"--home")) option.home = 1; /* with --work: the copy that works with no stick in the car */
#if RIDGE_STANDIN
        else if (wstr_eq_nocase(word, L"--unit")) p = next_word(p, word, PATH_CAP); /* the made-up unit's folder: read by tests/standin.c */
        else if (wstr_eq_nocase(word, L"--target-moves")) option.target_moves = number_after(&p); /* with --target, for the tests of that copy */
#endif
        else if (wstr_eq_nocase(word, L"--stay-ms")) option.stay_ms = number_after(&p) + 1;
        else if (wstr_eq_nocase(word, L"--selftest")) option.selftest = 1;
        else if (wstr_eq_nocase(word, L"--builtin-font")) option.built_in = 1;
        else if (wstr_eq_nocase(word, L"--day")) option.day = 1;
        else if (wstr_eq_nocase(word, L"--show")) option.show = 1;
        else if (wstr_eq_nocase(word, L"--hung-ms")) option.hung_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--longest-ms")) option.longest_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--hold-longest-ms")) option.hold_longest_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--home-longest-ms")) option.home_longest_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--home-again-ms")) option.home_again_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--home-back")) option.home_back = 1;
        else if (wstr_eq_nocase(word, L"--home-fault-silent")) option.home_fault_silent = 1;
        else if (wstr_eq_nocase(word, L"--home-end-failed")) option.home_end_failed = 1;
        else if (wstr_eq_nocase(word, L"--home-fault-look")) home_fault_look = number_after(&p);
        else if (wstr_eq_nocase(word, L"--beat-ms")) option.beat_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--wait-ms")) wait_step_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--stick-go-ms")) stick_go_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--healthy-ms")) face_healthy_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--away-said-ms")) face_away_said_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--hole-ms")) face_hole_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--look-ms")) option.look_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--back-ms")) option.back_ms = number_after(&p) + 1;
        else if (wstr_eq_nocase(word, L"--idle-ms")) option.idle_ms = number_after(&p);
        else if (wstr_eq_nocase(word, L"--stop-at")) option.stop_at = number_after(&p) + 1;
        else if (wstr_eq_nocase(word, L"--stick")) p = next_word(p, option.stick, PATH_CAP);
        else if (wstr_eq_nocase(word, L"--plan")) p = next_word(p, option.plan, PATH_CAP);
#if RIDGE_HOSTED
        else if (wstr_eq_nocase(word, L"--ring")) p = next_word(p, option.ring, PATH_CAP);
        else if (wstr_eq_nocase(word, L"--phone-code")) p = next_word(p, option.phone_code, PATH_CAP);
        else if (wstr_eq_nocase(word, L"--ring-at")) option.ring_at = number_after(&p);
        else if (wstr_eq_nocase(word, L"--ring-from")) option.ring_from = (i32)number_after(&p) + 1;
        else if (wstr_eq_nocase(word, L"--ring-takes")) option.ring_takes = number_after(&p);
#endif
        else if (wstr_eq_nocase(word, L"--shot")) p = next_word(p, option.shot, countof(option.shot));
        else if (wstr_eq_nocase(word, L"--tap")) {
            i32 value[4] = {0, 0, -1, -1}, part = 0, i;
            p = next_word(p, word, PATH_CAP);
            for (i = 0; word[i]; i++) {
                if (word[i] == ',') {
                    if (++part > 3) break;
                    value[part] = 0;
                } else if (word[i] >= '0' && word[i] <= '9') {
                    value[part] = value[part] * 10 + (word[i] - '0');
                }
            }
            if (value[2] < 0 || value[3] < 0) { /* let go where it was pressed */
                value[2] = value[0];
                value[3] = value[1];
            }
            if (option.tap_count < countof(option.taps)) {
                for (i = 0; i < 4; i++) option.taps[option.tap_count][i] = (i16)value[i];
                option.tap_count++;
            }
        } else if (wstr_eq_nocase(word, L"--job")) {
            p = next_word(p, word, PATH_CAP);
            option.job = wstr_eq_nocase(word, L"copy") ? JOB_COPY : JOB_REPORT;
        }
#if RIDGE_SCREEN
        else if (wstr_eq_nocase(word, L"--screen")) {
            p = next_word(p, word, PATH_CAP);
            if (wstr_eq_nocase(word, L"about")) option.screen = SCREEN_ABOUT;
            else if (wstr_eq_nocase(word, L"work")) { option.screen = SCREEN_WORK; option.fake = JOB_RUNNING; }
            else if (wstr_eq_nocase(word, L"done")) { option.screen = SCREEN_WORK; option.fake = JOB_DONE; }
            else if (wstr_eq_nocase(word, L"failed")) { option.screen = SCREEN_WORK; option.fake = JOB_FAILED; }
            else if (wstr_eq_nocase(word, L"stopped")) { option.screen = SCREEN_WORK; option.fake = JOB_STOPPED; }
            else if (wstr_eq_nocase(word, L"stopping")) { option.screen = SCREEN_WORK; option.fake = JOB_RUNNING; option.stopping = 1; }
            else if (wstr_eq_nocase(word, L"stuck")) { option.screen = SCREEN_WORK; option.fake = JOB_RUNNING; option.stopping = 2; }
            else if (wstr_eq_nocase(word, L"homework")) { option.screen = SCREEN_HOME; option.fake = JOB_RUNNING; }
            else if (wstr_eq_nocase(word, L"homestopped")) { option.screen = SCREEN_HOME; option.fake = JOB_STOPPED; }
        }
#endif
    }
}

/* ---- the watch over the work, shared by every build ---- */

static u32 alive_seen, alive_at;
static int watching;

/* Ask work that has stopped showing signs of life to stop. If it really waits on the system it
 * will not hear that either; then the program goes on without it. */
static void watch_work(void)
{
    u32 now = os_ticks(), limit = option.hung_ms ? option.hung_ms : HUNG_MS;
    if (!job_running()) {
        watching = 0;
    } else if (!watching || job.alive != alive_seen) {
        watching = 1; /* the clock starts when the work is first seen running, not at whatever it stood at before */
        alive_seen = job.alive;
        alive_at = now;
    } else if (!job.stop && now - alive_at >= limit) {
        job_stop(); /* first the act, then the line: the line goes to the stick, which may be what does not answer */
        log_line("the work has shown no sign of life for %u ms; asking it to stop", limit);
    }
}

/* Has work that was asked to stop had its time, so that the program may go on without it? */
static int work_given_up(void)
{
    return job_running() && job.stop && os_ticks() - job.stop_asked >= STOP_WAIT_MS;
}

/* Is another one of this program at the same thing? Asked through a named object of the system
 * that lives as long as the program that made it. 1: yes, another has it. 0: no, and this one
 * has it now. */
static HANDLE running_mark;

static int mark_taken(const wch *name)
{
    HANDLE mark;
    if (!os.CreateEventW || !os.GetLastError || !os.SetLastError) return 0;
    os.SetLastError(0); /* so that an old "already exists" from something else is not taken for ours */
    mark = os.CreateEventW(NULL, 0, 0, name);
    if (mark && os.GetLastError() == 183) { /* "already exists": the other one made it */
        if (os.CloseHandle) os.CloseHandle(mark);
        return 1;
    }
    running_mark = mark;
    return 0;
}

/* Let go of the mark on the way out, and not only when the system clears up after the program:
 * if work was left behind that never ends, the program may linger, and it must not keep every
 * later start away. */
static void not_running(void)
{
    if (running_mark && os.CloseHandle) os.CloseHandle(running_mark);
    running_mark = NULL;
}

static int guarded; /* the system has taken the request to tell this program of its own faults first */

static void first_lines(i32 missing)
{
    static char names[2400];
    log_line("Ridgelauncher %s, started %u ms after the system did", RIDGE_VERSION, os_ticks());
    log_line(guarded ? "a fault of this program's own ends the program and nothing else: the system tells it first"
                     : "NOT GUARDED: the system has no way to tell this program of its own faults first");
    log_line("program %w, data folder %w", path_self, path_data);
    log_line("stick %w", path_stick[0] ? path_stick : L"(none)");
    if (path_out[0]) log_line("output folder %w", path_out);
    log_line("start arguments \"%w\"", rt_cmdline);
    if (missing) {
        os_missing_names(names, (i32)sizeof names);
        log_line("%d system functions were not found: %s", missing, names);
    }
}

#if !RIDGE_SCREEN
/* ==== the unit: no screen ====
 *
 * The car's interface starts this program when its tile is touched, and may for all that is known
 * start it at other times too. So every start is harmless and cheap, whatever started it:
 * without the stick it is at home from version 0.10 (at_home, below); work that is done is never done again
 * by itself, and work that was cut short is tried again only as often as the stick allows; and it always ends by itself, with code 0. The one the interface started hands the
 * work to a second copy of this same file and leaves within seconds, so that the work does not
 * hang on what the interface does with a program that shows nothing and answers nothing. */

#define BEAT_MS 10000u                 /* a line in the log this often while the work runs */
#define LONGEST_MS (90u * 60u * 1000u) /* work that is not done after an hour and a half is asked to stop */
/* The part of the work that lasts through a phone session (hold_part) is as long as the drive: it ends when the stick is back,
 * or when the last wait of its plan has run out. Until version 0.8.2 it was asked to stop after the hour and a half as well,
 * and the phone's picture went back to the car's own size with it. Fourteen hours: the longest wait for a phone to be
 * connected and the longest wait for the stick a plan can ask for (copy.c, WAIT_LONGEST and SESSION_LONGEST: one hour and
 * twelve), and an hour more for the plan's other lines, so that the lines that follow the wait for the stick, the way back
 * among them, are carried out by the plan itself before anything is asked to stop. */
#define HOLD_LONGEST_MS (14u * 60u * 60u * 1000u)
#define WORK_MARK L"RidgeLauncherWorking"
#define SECOND_WAIT_MS 5000u /* how long the first copy waits to see the second one there */
#define SEEN_WAIT_MS 2000u   /* and how long it then stays to see that it is still there */
/* A start that has nothing to do stays this long before it leaves, so that an interface that
 * starts an ended program again can do so three times a minute and not many times a second. */
#define STAY_MS 20000u
#define FRONTS_KEPT 20 /* so many starts leave a folder with their log on one stick; later ones write nothing */

static void stay(void)
{
    u32 began = os_ticks(), ms = option.stay_ms ? option.stay_ms - 1 : STAY_MS;
    while (os_ticks() - began < ms) os_sleep(50);
}

/* What earlier starts have left on this stick. Every start makes a folder below RIDGE\out for its
 * log. One that did work has work.txt in it, written before the work began, and ended.txt when it
 * reached an end by itself. */
typedef struct {
    i32 fronts, works;
    i32 idle;         /* of the starts without work, the ones that neither took the work on nor brought anything out */
    i32 handed;       /* starts that took the work on: each leaves handing.txt before it hands over or begins */
    i32 cut;          /* of those, the ones with no piece of work to show for it: the try ended in its first moments */
    i32 shows, shown; /* attempts to show something (show.c): begun, and come to their end */
    i32 faces, faced; /* starts that showed the program's face (face.c): begun, and come up whole */
    i32 proving, proven; /* proofs of the guard: begun, and come to their end with the guard holding */
    i32 enlarging, enlarged; /* starts that asked the car for the large view: begun, and held */
    /* Faces, counted back from the newest, that began and left no word of having come up whole or of having ended in order
     * (version 0.8.3; see look_at_earlier_starts); the same with the newest one left out when it has no word and belongs to
     * the newest start that took the work on, since it may be the face that is up at this moment; and the same two for tries
     * of the large view. */
    i32 face_row, face_row_before, large_row, large_row_before;
    i32 holing, holed;       /* starts that left a part of the large view undrawn: begun, and held */
    int done;         /* one piece of work on this stick ran to its end: the work is done */
    int newest_ended; /* the newest piece of work reached its end, and not by being left behind */
    wch newest[48];
} Earlier;
static Earlier earlier;

static int name_after(const wch *a, const wch *b)
{
    for (; *a && *a == *b; a++, b++) {
    }
    return *a > *b;
}

/* The three newest of some kind of folder on the stick, the newest first, each with whether it went well. The folders' names
 * are their times, so the later folder has the later name. */
typedef struct {
    wch name[3][48];
    int good[3];
} Newest;

static void newest_add(Newest *n, const wch *name, int good)
{
    i32 i, j;
    for (i = 0; i < 3; i++)
        if (!n->name[i][0] || name_after(name, n->name[i])) break;
    if (i == 3) return;
    for (j = 2; j > i; j--) {
        wstr_copy(n->name[j], countof(n->name[j]), n->name[j - 1]);
        n->good[j] = n->good[j - 1];
    }
    wstr_copy(n->name[i], countof(n->name[i]), name);
    n->good[i] = good;
}

/* How many in a row did not go well, from that one on. */
static i32 newest_row(const Newest *n, i32 from)
{
    i32 i, row = 0;
    for (i = from; i < 3 && n->name[i][0] && !n->good[i]; i++) row++;
    return row;
}

/* A face that the car ends has no stick to say so on: a phone that is connected takes the stick away a moment before the car
 * ends the app (test T-0019: 1.8 s before). So the first face of a start says in the unit that it came to its end in order:
 * one small file in the program's own folder, which holds the name of that start's folder on the stick and is written anew by
 * every such end (os.c, the fifth of the small files). */
static wch face_folder[48]; /* the name of this start's folder on the stick, noted when its face began */

static void first_face_left(void)
{
    char text[64];
    i32 n = 0;
    HANDLE file;
    if (!face_folder[0]) return;
    for (; face_folder[n] && n < 48; n++) text[n] = (char)face_folder[n];
    text[n++] = '\r';
    text[n++] = '\n';
    file = changes_create(5);
    if (file == BAD_HANDLE) return;
    file_write(file, text, (u32)n);
    file_close(file);
}

/* Is that folder of the stick the one whose face last said, in the unit, that it ended in order? */
static int face_left_in_order(const wch *name)
{
    static char text[64];
    i32 n = changes_load(5, text, (i32)sizeof text - 1), i;
    if (n <= 0) return 0;
    while (n > 0 && (text[n - 1] == '\r' || text[n - 1] == '\n' || text[n - 1] == ' ')) n--;
    for (i = 0; i < n && name[i]; i++)
        if (name[i] != (wch)(u8)text[i]) return 0;
    return i == n && !name[i] && n > 0;
}

static void look_at_earlier_starts(void)
{
    static FIND_DATA found; /* large: kept off the stack */
    static wch folder[PATH_CAP], path[PATH_CAP];
    static char state[16];
    static Newest faces, larges;
    static wch took_newest[48]; /* the newest folder of a start that took the work on: the start whose face may be up at this moment */
    HANDLE search;
    memset(&earlier, 0, sizeof earlier);
    memset(&faces, 0, sizeof faces);
    memset(&larges, 0, sizeof larges);
    took_newest[0] = 0;
    if (!path_stick[0] || !os.FindFirstFileW || !os.FindNextFileW || !os.FindClose) return;
    path_join(path, PATH_CAP, path_stick, L"RIDGE\\out\\*");
    search = os.FindFirstFileW(path, &found);
    if (search == BAD_HANDLE) return;
    do {
        if (!(found.attributes & ATTR_DIRECTORY) || found.name[0] == '.' || wstr_len(found.name) >= countof(earlier.newest)) continue;
        path_join(folder, PATH_CAP, path_stick, L"RIDGE\\out");
        path_join(folder, PATH_CAP, folder, found.name);
        path_join(path, PATH_CAP, folder, L"handing.txt");
        if (path_exists(path)) {
            earlier.handed++;
            if (!took_newest[0] || name_after(found.name, took_newest)) wstr_copy(took_newest, countof(took_newest), found.name);
        }
        path_join(path, PATH_CAP, folder, L"showing.txt");
        if (path_exists(path)) earlier.shows++;
        path_join(path, PATH_CAP, folder, L"shown.txt");
        if (path_exists(path)) earlier.shown++;
        {
            int began, whole;
            path_join(path, PATH_CAP, folder, L"facing.txt");
            began = path_exists(path);
            path_join(path, PATH_CAP, folder, L"faced.txt");
            whole = path_exists(path);
            if (began) earlier.faces++;
            if (whole) earlier.faced++;
            if (began) newest_add(&faces, found.name, whole || face_left_in_order(found.name));
        }
        path_join(path, PATH_CAP, folder, L"proving.txt");
        if (path_exists(path)) earlier.proving++;
        path_join(path, PATH_CAP, folder, L"proven.txt");
        if (path_exists(path)) earlier.proven++;
        {
            int began, held;
            path_join(path, PATH_CAP, folder, L"enlarging.txt");
            began = path_exists(path);
            path_join(path, PATH_CAP, folder, L"enlarged.txt");
            held = path_exists(path);
            if (began) earlier.enlarging++;
            if (held) earlier.enlarged++;
            if (began) newest_add(&larges, found.name, held);
        }
        path_join(path, PATH_CAP, folder, L"holing.txt");
        if (path_exists(path)) earlier.holing++;
        path_join(path, PATH_CAP, folder, L"holed.txt");
        if (path_exists(path)) earlier.holed++;
        path_join(path, PATH_CAP, folder, L"work.txt");
        if (!path_exists(path)) {
            path_join(path, PATH_CAP, folder, L"ridge.log");
            if (path_exists(path)) {
                int took, brought;
                earlier.fronts++;
                /* A start that took the work on, or that brought out what was held, is no start that had nothing to do: with a
                 * stick that lets the work be done at every drive there is one of each for every piece of work, and they are
                 * not what the limit on starts without work is there for. */
                path_join(path, PATH_CAP, folder, L"handing.txt");
                took = path_exists(path);
                path_join(path, PATH_CAP, folder, L"held.tsv");
                brought = path_exists(path);
                if (!took && !brought) earlier.idle++;
            }
            continue;
        }
        earlier.works++;
        path_join(path, PATH_CAP, folder, L"ended.txt");
        state[0] = 0;
        if (file_load(path, state, (i32)sizeof state) <= 0) state[0] = 0;
        if (state[0] == 'd') earlier.done = 1; /* "done" */
        if (earlier.newest[0] && !name_after(found.name, earlier.newest)) continue;
        wstr_copy(earlier.newest, countof(earlier.newest), found.name);
        earlier.newest_ended = state[0] && state[0] != 'l' && state[0] != 'c'; /* "left behind" and "cut short by a fault" are no end */
    } while (os.FindNextFileW(search, &found));
    os.FindClose(search);
    /* Every piece of work has one start that took it on. A start that took the work on and has no
     * piece of work to show for it ended in the hand-over or in the second copy's first moments,
     * before that copy could write its word. The second copy itself is one such start ahead of
     * the work it is about to begin. */
    earlier.cut = earlier.handed - earlier.works - (option.work ? 1 : 0);
    if (earlier.cut < 0) earlier.cut = 0;
    /* A face, or a try of the large view, that has left no word yet is not held against the session of the very start it
     * belongs to: that start is the newest one that took the work on, and its face may be up at this moment. */
    earlier.face_row = newest_row(&faces, 0);
    earlier.face_row_before = newest_row(&faces, !faces.good[0] && took_newest[0] && wstr_eq_nocase(faces.name[0], took_newest) ? 1 : 0);
    earlier.large_row = newest_row(&larges, 0);
    earlier.large_row_before = newest_row(&larges, !larges.good[0] && took_newest[0] && wstr_eq_nocase(larges.name[0], took_newest) ? 1 : 0);
}

/* So many faces, or tries of the large view, in a row that did not go well, and no more are shown with that stick. Until
 * version 0.8.3 it was one, ever: right for a stick that is written anew for every visit, and the end of a stick that stays
 * in the car, where a phone that is connected a moment after the tile was touched ends a face before it has been up for long
 * enough to say that it came up whole. From 0.8.3 a face that the car ended in order counts as one that went well (it says so
 * in the unit: first_face_left), and it takes two in a row that left no word at all, as it does among the faces of one
 * session (session_look_back). */
#define STICK_STRIKES 2

/* The stick's word that work which has come to its end may be done anew (decision D-104): RIDGE\anew.txt. Without it, work
 * that is done is never done again with the same stick. With it, every start by the car that finds the stick and no working
 * copy does the work again, the part for a phone session with it, as often as RIDGE\again.txt allows pieces of work in
 * all: a session at every drive, with the stick left in the car.
 *
 * What this gives up: a piece of work whose session took the unit down looks, to the next start, exactly like a drive that
 * ended with the car turned off, so nothing here can keep the second from being done again without keeping the first. What
 * bounds it is the number in again.txt, and that every session takes the driver's own hand three times over (the touch of the
 * tile, the phone's cable, the large view). */
static int works_anew(void)
{
    wch path[PATH_CAP];
    if (!path_stick[0]) return 0;
    path_join(path, PATH_CAP, path_stick, L"RIDGE\\anew.txt");
    return path_exists(path);
}

/* How many tries at the work this stick allows: the number in RIDGE\again.txt, and one without it.
 * A program that took the unit down, or was ended from outside, must not run into the same
 * thing over and over because something keeps starting it. Work that ran to its end is never
 * done again by itself, whatever the number: see earlier.done. */
static i32 works_allowed(void)
{
    wch path[PATH_CAP];
    char text[16];
    i32 i, n = 0;
    path_join(path, PATH_CAP, path_stick, L"RIDGE\\again.txt");
    if (file_load(path, text, (i32)sizeof text) <= 0) return 1;
    i = 0;
    if ((u8)text[0] == 0xEF && (u8)text[1] == 0xBB && (u8)text[2] == 0xBF) i = 3; /* the mark some editors put first */
    while (text[i] == ' ' || text[i] == '\t') i++;
    for (; text[i] >= '0' && text[i] <= '9' && n < 100; i++) n = n * 10 + (text[i] - '0');
    return n > 0 ? n : 1;
}

/* A small file in this run's folder that says where the work stands. */
static void leave_word(const wch *name, const char *word)
{
    HANDLE file = out_create(name);
    if (file == BAD_HANDLE) return;
    file_write(file, word, (u32)str_len(word));
    out_close(file);
}

static int work_begun; /* a piece of work was started from this program, in the folder that is the output folder now */

/* On the way out after a fault of this program's own (os.c). Short, and nothing in it waits for
 * anything. The word about the end says that it was a fault, so that the next start keeps to
 * files, as after any piece of work that did not reach its end. */
static void leaving_after_fault(void)
{
    part_fault_marks(); /* which part of the face a call was being made into, for the next face (os.c) */
    /* A working copy without a stick that does the work: its last word in the record of starts (home.c says what for). Before
     * the mark of a working copy goes: the face that sees the mark gone reads that word (the fifth reader of 2026-12-31,
     * finding 4). */
    if (job_at_home && !option.home_back && !option.home_fault_silent) home_risk_now();
    not_running();
    if (work_begun) leave_word(L"ended.txt", "cut short by a fault\r\n");
}

static int face_asked(void); /* the stick holds RIDGE\face.txt (below) */

/* What the stick wants done during a phone session: RIDGE\hold.txt, read while the stick can be
 * read. During such a session the unit cannot reach the stick at all (test T-0008). */
static char hold_plan[4096];

#define STICK_BACK_MS (90u * 60u * 1000u) /* how long the program waits for the stick to come back, to bring out what it holds: a drive with the phone connected */
#define STICK_LOOK_MS 5000u               /* and how often it looks for it */

/* Stay with a piece of work until it has ended or has been given up. 1: it was left behind. */
/* Where the piece of work in hand stands, for the record that the face reads (status.c). */
static i32 phase_now(void)
{
    if (job_at_home && job.kind == JOB_HOLD) return PHASE_HOME;
    if (job.kind == JOB_HOLD) return job.waiting ? PHASE_WAIT_PHONE : job.waiting_stick ? PHASE_WAIT_STICK : PHASE_SESSION;
    if (job.kind == JOB_BRING) return PHASE_BRING;
    return PHASE_WORK;
}

static u32 session_word(int *looked); /* below: what a start without the stick may do while this work lives */

/* The word goes into the work's record (status.c), and the log says when it has changed. */
static void session_say(u32 word)
{
    if (word == status_session) return;
    status_session = word;
    if (word)
        log_line("while this work lives through a phone session, a start by the car that finds no stick may show the face%s%s",
                 word & SESSION_LARGE ? ", offer the large view" : "", word & SESSION_HOLE ? ", and leave a part of that view undrawn" : "");
    else
        log_line("a start by the car that finds no stick does nothing again");
}

/* While the phone is waited for, the stick is still there, and the start that shows the face may only now have
 * said on it that its face came up whole, or that a try of its large view did not hold. So the stick is looked at
 * again as the work looks for it, every three seconds (copy.c calls this, on the work's own thread: the thread that
 * watches over the work never touches the stick, so that it can always get the program out). Only a look that
 * found the stick there before and after counts: one that catches the stick as it goes sees less than there is,
 * and leaves the word as it was. */
#define SESSION_LOOK_MS 3000u
static void session_look(void)
{
    static u32 looked_at;
    u32 now = os_ticks(), word;
    int looked = 0;
    if (looked_at && now - looked_at < (option.look_ms ? option.look_ms : SESSION_LOOK_MS)) return;
    looked_at = now ? now : 1;
    word = session_word(&looked);
    if (looked) session_say(word);
}

static int stay_with_the_work(u32 began, u32 longest)
{
    u32 beat = began, every = option.beat_ms ? option.beat_ms : BEAT_MS, beat_alive = 0;
    while (job_running()) {
        u32 now = os_ticks();
        watch_work();
        status_tell(phase_now());
        /* Work that was asked to stop and has not done so in this time is waiting on the system
         * and may never come back. Leaving ends the program and that thread with it; what it has
         * written is where it wrote it, line by line. */
        if (work_given_up()) {
            not_running(); /* before any more lines: a later start must not be kept out by what follows */
            log_line("the work did not stop within %u ms of being asked; leaving without it", STOP_WAIT_MS);
            return 1;
        }
        if (!job.stop && now - began >= longest) {
            log_line("the work has run for %u s; asking it to stop", longest / 1000);
            job_stop();
        }
        if (now - beat >= every) {
            beat = now;
            /* Only while the work shows signs of life. If it is stuck in a write, this thread, which
             * is the one that gets the program out, does not follow it there. */
            if (job.alive != beat_alive) {
                beat_alive = job.alive;
                log_line("alive: %u s, %u written, %u failed, %u kB", (now - began) / 1000, job.files, job.failed, job.kilobytes);
            }
        }
        os_sleep(50);
    }
    return 0;
}

static const char *end_word(int left_behind)
{
    return left_behind ? "left behind\r\n" : job.state == JOB_DONE ? "done\r\n" : job.state == JOB_STOPPED ? "stopped\r\n" : "failed\r\n";
}

/* The part of the work that needs a phone session (jobs.h, JOB_HOLD): the plan the stick gave for
 * it, written to the program's hold in the unit. 1: the work was left behind. */
static int hold_part(void)
{
    u32 began = os_ticks();
    int left;
    log_line("the stick holds RIDGE\\hold.txt: the program now does what that plan says, and holds what it reads in its own folder in the unit");
    job_plan_text = hold_plan;
    session_look(); /* no work runs at this moment: the stick is this thread's to look at */
    job_while_the_stick_is_there = session_look;
    if (!job_start(JOB_HOLD)) {
        log_line("the work for the hold could not be started");
        job_plan_text = NULL;
        job_while_the_stick_is_there = NULL;
        session_say(0);
        return 0;
    }
    status_part_begins();
    left = stay_with_the_work(began, option.hold_longest_ms ? option.hold_longest_ms : HOLD_LONGEST_MS);
    if (!left) job_while_the_stick_is_there = NULL; /* work that was left behind may still be in its wait */
    session_say(0); /* the session part is over */
    if (!left) status_part_done();
    log_line("leaving the hold: the work is in state %d after %u s", job.state, (os_ticks() - began) / 1000);
    leave_word(L"ended.txt", end_word(left));
    if (!left) job_plan_text = NULL; /* work that was left behind may still be reading its plan */
    return left;
}

/* Bring out what the program holds in the unit, when the stick can be reached; if it cannot be
 * yet, wait for it for at most wait_ms. Whatever is not brought out stays held, and every later
 * start with the stick in tries again. 1: the work was left behind. */
static int bring_part(u32 wait_ms)
{
    u64 bytes = 0;
    u32 files = 0, began = os_ticks(), look = option.look_ms ? option.look_ms : STICK_LOOK_MS;
    int left;
    int waited = 0;
    hold_measure(&bytes, &files);
    status_held = files;
    if (!files) return 0;
    for (;;) {
        u32 at;
        if (!paths_find_stick()) {
            if (!waited) log_line("%u files of %u kB are held in the unit; waiting for the stick for at most %u s", files, (u32)(bytes >> 10), wait_ms / 1000);
            waited = 1;
            while (!paths_find_stick()) {
                if (os_ticks() - began >= wait_ms) {
                    log_line("the stick did not come back: what is held stays in the unit until a start with the stick in");
                    return 0;
                }
                status_tell(PHASE_WAIT_STICK);
                os_sleep(look);
            }
            log_line("the stick is there again after %u s", (os_ticks() - began) / 1000);
        }
        at = os_ticks();
        if (!job_start(JOB_BRING)) {
            log_line("the bringing out could not be started");
            return 0;
        }
        left = stay_with_the_work(at, option.longest_ms ? option.longest_ms : LONGEST_MS);
        log_line("leaving the bringing out: state %d after %u s", job.state, (os_ticks() - at) / 1000);
        hold_measure(&bytes, &files);
        status_held = files;
        if (left || job.state == JOB_DONE) return left;
        /* Not everything went out. If not even a folder could be made on the stick, the stick only
         * looked as if it were there: the wait goes on. If a folder was made, what stayed behind
         * has its reason in held.tsv, and a later start tries again. */
        if (path_out[0] && out_on_stick()) return 0;
        if (os_ticks() - began >= wait_ms) {
            log_line("the stick could not be written to: what is held stays in the unit until a start with the stick in");
            return 0;
        }
        waited = 1;
        os_sleep(look);
    }
}

/* Is anything still on record as changed by this program: a word in another program's memory, or a plane of
 * the display? Asked when the work has come to its end, for its last word; said in the log. */
static int something_left_changed(void)
{
    int left, stuck = 0;
#if RIDGE_CE
    /* A keeper of the phone picture that a plan began and no line ended: the work is over, and so is it (phone.c, rule 7). */
    if (phone_running()) {
        log_line("the work has come to its end with the keeper of the phone picture still at work: it is ended now, with its way back");
        stuck = !phone_end();
        if (stuck)
            log_line("the keeper of the phone picture has not ended: the work's last word is that it failed; a restart of the unit puts everything back");
    }
#endif
    left = copy_still_changed();
    if (left > 0)
        log_line("%d words or planes are still on record as changed by this program: the work's last word is that it failed; a restart of the unit "
                 "puts everything back", left);
    else if (left < 0)
        log_line("a record of what this program has changed cannot be read: the work's last word is that it failed; a restart of the unit puts "
                 "everything back");
    return left != 0 || stuck;
}

/* Do what the stick asks for, here, and stay until it is done. With bring_only there is no work
 * left to do with this stick, and only what is held in the unit is brought out to it. */
static int work_without_a_screen(int bring_only)
{
    u32 began = os_ticks();
    i32 kind, first_state;
    int left_behind = 0;
    /* The stick asked for the work, and the work goes to the stick and nowhere else. If the stick
     * is gone by now, nothing is done: not a line in the unit's own storage. */
    paths_find_stick();
    if (!path_stick[0]) {
        log_line("the stick is gone: nothing is done");
        log_close();
        not_running();
        return 0;
    }
    /* Where the work stands is written down in the unit only for a face to read: when the stick
     * asks for one. Without that, nothing is made in the unit that the stick's plans do not ask for. */
    status_wanted = face_asked();
    status_begin();
    if (bring_only) {
        status_tell_now(PHASE_BRING);
        bring_part(0);
        status_tell_now(status_held ? PHASE_FAILED : PHASE_DONE);
        log_close();
        not_running();
        return 0;
    }
    {
        /* What an earlier piece of work left in the unit goes out to the stick before this one begins (version 0.8.3). A
         * session that ended with the car turned off never came to its own bringing out; and the faces of a session count
         * what lies in the hold (the two hundred starts, the two in a row), which is to be this session's own and nobody
         * else's. If the stick cannot take it, this piece of work goes on all the same. */
        u64 bytes = 0;
        u32 files = 0;
        hold_measure(&bytes, &files);
        if (files) {
            log_line("%u files of %u kB are held in the unit from an earlier piece of work: they are brought out before this one begins", files,
                     (u32)(bytes >> 10));
            status_tell_now(PHASE_BRING);
            if (bring_part(0)) {
                log_line("the bringing out was left behind: this piece of work is not begun");
                leave_word(L"ended.txt", "left behind\r\n");
                log_close();
                not_running();
                return 0;
            }
        }
    }
    /* What the stick asks for is asked of a stick that is there at this moment: one that has gone since the look above
     * (the bringing out lets go of it where it is not there) answers "no" to every question, and was taken for a stick that
     * says nothing, with the words that its work was done written to it if it came back in that instant (the eighth reader
     * of 2026-12-31, doubt 2.5). */
    if (!paths_find_stick()) {
        log_line("the stick is gone: nothing more is done, and no word about a piece of work is left");
        log_close();
        not_running();
        return 0;
    }
    if (!job_wanted_by_stick() && !job_unit_wanted_by_stick() && !option.plan[0]) {
        /* A stick with the folder RIDGE and no word in it asks for nothing but what the unit held for it: the logs of the
         * drives without a stick, which went out above. From version 1.0 nothing else is written for such a stick: no report
         * of the unit, no registry, no tree of files, no list of windows (jobs.c says what they hold, and which word asks
         * for them). Its two words say that this piece of work began and came to its end, so that a later start with the
         * same stick has nothing to do but bring out what is held by then. */
        log_line("the stick has neither RIDGE\\auto.txt nor RIDGE\\unit.txt: it asks for nothing but what the unit held for it. No report of the unit "
                 "and none of its lists is written: they hold the car's own identity, and are asked for with RIDGE\\unit.txt");
        leave_word(L"work.txt", "started\r\n");
        leave_word(L"ended.txt", "done\r\n");
        status_tell_now(status_held ? PHASE_FAILED : PHASE_DONE);
        log_close();
        not_running();
        return 0;
    }
    kind = job_wanted_by_stick() ? JOB_COPY : JOB_REPORT;
    log_line("the stick asks for %s", kind == JOB_COPY ? "the copy" : "the report and the lists only: it has RIDGE\\unit.txt and no RIDGE\\auto.txt");
    if (earlier.cut || (earlier.works && !earlier.newest_ended)) {
        /* What cut the last one short is not known. This one keeps to reading files. */
        copy_careful = 1;
        log_line("the last piece of work on this stick, %w, did not reach its end: this one asks nothing about other programs or about windows",
                 earlier.works && !earlier.newest_ended ? earlier.newest : L"which ended in its first moments");
    }
    hold_plan[0] = 0;
    if (kind == JOB_COPY && !copy_careful) {
        static wch path[PATH_CAP];
        i32 n = 0;
        if (earlier.done) {
            /* A piece of work that is done anew (the stick's word RIDGE\anew.txt, version 0.8.3) has plans of its own when
             * the stick holds them: RIDGE\later-hold.txt for its phone session, RIDGE\later-plan.txt for what comes before
             * (below). The first piece of work with a stick can then read what no later one has any need of. Without
             * those files, or with one that cannot be read, the stick's ordinary plan is used. */
            path_join(path, PATH_CAP, path_stick, L"RIDGE\\later-hold.txt");
            n = file_load(path, hold_plan, (i32)sizeof hold_plan);
            if (n > 0) log_line("work on this stick is done already: this piece has RIDGE\\later-hold.txt for its phone session");
            else if (path_exists(path)) log_line("RIDGE\\later-hold.txt is there and cannot be used: RIDGE\\hold.txt is the plan for the phone session");
        }
        if (n <= 0) {
            path_join(path, PATH_CAP, path_stick, L"RIDGE\\hold.txt");
            n = file_load(path, hold_plan, (i32)sizeof hold_plan);
        }
        if (n <= 0) hold_plan[0] = 0;
    }
    if (option.plan[0]) {
        job_plan_file = option.plan;
    } else if (earlier.done && kind == JOB_COPY) {
        static wch later_plan[PATH_CAP];
        path_join(later_plan, PATH_CAP, path_stick, L"RIDGE\\later-plan.txt");
        if (path_exists(later_plan)) {
            job_plan_file = later_plan;
            log_line("work on this stick is done already: this piece has RIDGE\\later-plan.txt for its plan");
        }
    }
    job_by_stick = 1;
    if (!job_start(kind)) {
        log_line("the work could not be started");
        leave_word(L"ended.txt", "not started\r\n");
        log_close();
        not_running();
        return 0;
    }
    work_begun = 1;
    status_tell_now(PHASE_WORK);
    left_behind = stay_with_the_work(began, option.longest_ms ? option.longest_ms : LONGEST_MS);
    first_state = job.state;
    if (!left_behind) status_part_done(); /* what follows adds to it (status.c) */
    log_line("leaving: the work is in state %d after %u s", job.state, (os_ticks() - began) / 1000);
    leave_word(L"ended.txt", end_word(left_behind));
    /* What needs a phone session comes after everything that went to the stick, and what it reads
     * is brought out as soon as the stick can be reached again. */
    if (!left_behind && hold_plan[0]) left_behind = hold_part();
    if (!left_behind) left_behind = bring_part(option.back_ms ? option.back_ms - 1 : STICK_BACK_MS);
    /* The last word of the record: how the work for the stick ended; what is still held goes with it. A word or a
     * plane that is still on record as changed by this program is no work that is done, whatever was brought out:
     * until version 0.7.0 the picture said "Ferdig" then, and only the count of failures told. */
    {
        /* Asked whatever became of the work: it is also what ends a keeper of the phone picture that is still running (phone.c,
         * rule 7), and that has to happen before this program ends, also when the work was left behind. */
        int changed = something_left_changed();
        status_tell_now(left_behind || first_state == JOB_FAILED || changed ? PHASE_FAILED : first_state == JOB_STOPPED ? PHASE_STOPPED : PHASE_DONE);
    }
    log_close();
    /* The mark last: a start that finds no mark then always finds the word about the end. (Work that
     * was left behind let go of it before its last lines; "left behind" is read as no end at all.) */
    not_running();
    return 0;
}

/* Start this program's own file a second time, with --work in front of what this one was given.
 * It is the only thing this program can start, and it takes no path from anywhere else.
 * 1 when the system says it started. */
static const wch *copy_words = L"--work "; /* what goes in front: --work, or --work with one more word for a copy that proves something */
static HANDLE copy_kept;                   /* such a copy's handle, kept for the one who waits for it to end */
static u32 copy_kept_id;                   /* and its number */

#define COPY_WORDS_CAP (4 * PATH_CAP)
static int start_second_copy(void)
{
    static wch arguments[COPY_WORDS_CAP];
    PROCESS_INFO made;
    int at_home = copy_words[6] != 0 && copy_words[7] != 0 && copy_words[9] == 'h'; /* --work --home: the working copy of a program without a stick */
    int proof = !at_home && copy_words[6] != 0 && copy_words[7] != 0;
    int target = proof && copy_words[9] == 't'; /* --work --target: the copy that lets itself be changed (change.inc) */
    if (!os.CreateProcessW || !path_self[0]) return 0;
    /* The copy is handed this program's own words, with its own in front. Words that do not fit are not cut: a copy that
     * is handed the first part of them does something else than it was started for. (Until version 1.0 there was room for
     * 300 letters and what did not fit was dropped without a line. In a car the words are some forty letters; in the tests,
     * run from a folder with a long name, they were 330, the copy took its longest time to be 200 ms where 20000 was
     * said, and seven groups of tests failed with nothing in any log to say why: 2026-12-31.) */
    if (wstr_len(copy_words) + wstr_len(rt_cmdline) >= COPY_WORDS_CAP) {
        log_line("the words for a copy of this program do not fit (%d letters and %d, and room for %d): no copy is started", wstr_len(copy_words),
                 wstr_len(rt_cmdline), COPY_WORDS_CAP - 1);
        return 0;
    }
    wstr_copy(arguments, countof(arguments), copy_words);
    wstr_cat(arguments, countof(arguments), rt_cmdline);
    memset(&made, 0, sizeof made);
    /* the line comes before the call */
    log_line(target ? "starting a copy of this program that is to be changed on purpose"
                    : proof ? "starting a copy of this program that faults on purpose"
                            : at_home ? "starting a working copy of this program" : "starting a second copy of this program");
    if (!os.CreateProcessW(path_self, arguments, NULL, NULL, 0, 0, NULL, NULL, NULL, &made)) {
        log_line("a second copy could not be started, error %u", os.GetLastError ? os.GetLastError() : 0);
        return 0;
    }
    log_line(proof ? "started it: process %08x" : "started a second copy of this program to do the work: process %08x", made.process_id);
    if (os.CloseHandle) {
        if (made.thread) os.CloseHandle(made.thread);
        if (made.process && !proof) os.CloseHandle(made.process);
    }
    if (proof) {
        copy_kept = made.process;
        copy_kept_id = made.process_id;
    }
    return 1;
}

/* The call that starts the second copy is made from a thread of its own. It has never run on a
 * unit, and a program that makes it from its first thread is said to wait for ever on this
 * system; a thread that waits for ever takes nothing with it, since the first thread goes on by
 * the clock. 1: the call is being made. 2: the system said yes. 3: it said no, or the call could
 * not be made. */
static volatile int second_copy;

static u32 second_copy_thread(void *unused)
{
    (void)unused;
    second_copy = start_second_copy() ? 2 : 3;
    return 0;
}

/* Is the mark of a working copy there? Looked at without keeping it. */
static int work_mark_there(void)
{
    HANDLE mark;
    int there;
    if (!os.CreateEventW || !os.GetLastError || !os.SetLastError) return 0;
    os.SetLastError(0);
    mark = os.CreateEventW(NULL, 0, 0, WORK_MARK);
    there = mark && os.GetLastError() == 183;
    if (mark && os.CloseHandle) os.CloseHandle(mark);
    return there;
}

/* The program's face (face.c, decision D-067): its picture on the car's screen, through the car's
 * own Qt, showing where the work stands. The stick asks for it with RIDGE\face.txt, and only the
 * start the car's interface made can show it, since that is the program the car gave a tile.
 * It is shown when that start has nothing else left to do: the work is handed to the second copy,
 * or there is none to do.
 *
 * The start says on the stick that a face began before the first step is taken, and that it came
 * up whole once it has been up for a while with its picture answering. A face that left the first
 * word and not the second took the program or the unit down, or never got its picture: no further
 * one is shown with that stick. Without the guard against this program's own faults none is shown
 * at all, since everything in it runs inside the car's libraries. */
static int face_wanted;

/* The proof of the guard. Everything the face does runs inside the car's libraries, and what
 * keeps a fault there from taking the unit down is the guard (os.c): the system tells this
 * program of its own faults first, and the program ends itself. That the unit's system does so
 * is written in its maker's documentation and has never been seen. So before the first face
 * with a stick, the program starts a copy of itself that reads memory that is not there, on
 * purpose, and waits to see how that copy ends. If it ended itself with the code of a fault, the
 * guard holds, and the stick is told so; no later start with that stick asks again. If it did
 * not, or if the unit went down with it, no face is ever shown with that stick: the word that a
 * proof began is on the stick before the copy is started, and the word that it held is not.
 * 1: proven, now or by an earlier start. */
#define PROOF_WAIT_MS 8000u

static int guard_proof(void);

/* Asked at most once in a start; later askers get the same answer. */
static int guard_proven(void)
{
    static int known;
    if (!known) known = guard_proof() ? 1 : -1;
    return known > 0;
}

/* The made fault itself: a copy of this program is started that faults on purpose, and is waited for. 1 when it was told of
 * its fault first and ended itself. -1 when no such copy was started at all: the system said no to the start, and nothing was
 * proven either way. (Until version 0.10 this was the middle of guard_proof; from that version a start without a stick
 * proves the guard as well, with its words in the program's own folder: home_proof.) */
static int made_fault_held(void)
{
    static ThreadStart start;
    u32 began, code = 0xFFFFFFFFu;
    copy_words = L"--work --fault ";
    copy_kept = NULL;
    second_copy = 1;
    start.run = second_copy_thread;
    start.argument = NULL;
    if (!os_thread(&start)) second_copy = 3;
    for (began = os_ticks(); os_ticks() - began < SECOND_WAIT_MS && second_copy == 1;) os_sleep(20);
    copy_words = L"--work ";
    if (second_copy != 2 || !copy_kept) {
        log_line("the copy that was to prove the guard could not be started: the guard is not proven");
        return second_copy == 3 ? -1 : 0; /* (one whose start has not come back may yet run: that is no "never started") */
    }
    if (os.WaitForSingleObject(copy_kept, PROOF_WAIT_MS) != 0) {
        log_line("the copy that was to prove the guard had not ended after %u ms: the guard is not proven", PROOF_WAIT_MS);
        os.CloseHandle(copy_kept);
        return 0;
    }
    if (!os.GetExitCodeProcess(copy_kept, &code)) code = 0xFFFFFFFFu;
    os.CloseHandle(copy_kept);
    if (code != FAULT_CODE) {
        log_line("the copy ended with code %u, not with the %u of a program that ended itself on a fault: the guard is not proven", code, FAULT_CODE);
        return 0;
    }
    log_line("proven: the copy faulted, was told first, and ended itself with code %u; nothing else went down", FAULT_CODE);
    return 1;
}

static int guard_proof(void)
{
    if (earlier.proven) return 1;
    if (!os.WaitForSingleObject || !os.GetExitCodeProcess || !os.CloseHandle) {
        log_line("the guard cannot be proven here: the system lacks a function to wait for a program with");
        return 0;
    }
    log_line("before the first face with this stick the guard is proven: a copy of this program is started that faults on purpose");
    leave_word(L"proving.txt", "a made fault began here\r\n");
    if (made_fault_held() <= 0) return 0;
    leave_word(L"proven.txt", "the guard held\r\n");
    return 1;
}

/* The copy that proves the guard: it says what it is about to do, and reads memory that is not
 * there. With the guard holding, the function that is told of the fault writes its line and ends
 * this program with FAULT_CODE, and the two lines after the read are never reached. */
static int fault_on_purpose(i32 missing)
{
    volatile u32 *nowhere = (volatile u32 *)(uptr)16;
    paths_init(NULL);
    if (path_stick[0] && out_begin(1)) log_attach_file(out_create(L"ridge.log"));
    first_lines(missing);
    if (!guarded) {
        log_line("this copy was started to prove the guard, but the system did not take the guard here: no fault is made");
        log_close();
        return 6;
    }
    log_line("this copy was started to prove the guard: it now reads memory that is not there, on purpose");
    log_line("THE READ DID NOT FAULT: it gave %u", *nowhere);
    log_close();
    return 5;
}

/* ---- the copy that is started to be changed (change.inc, rule 6) ----
 *
 * Before the program changes a word in a program of the car, it does the same to a copy of
 * itself, and the copy says what it saw. This is that copy: it puts four numbers in place, says
 * so, and watches them and the one instruction of rt/entry_arm.S until both have changed or its
 * time is up. It does no work, takes no mark, and ends with a code that says what it saw. */
#if RIDGE_CE
#define TARGET_WAIT_MS 6000u

#if RIDGE_HOSTED
/* On a PC the numbers and the word that stands in for the instruction each get a page to
 * themselves, as on the unit, where the one lies in the program's data and the other in its code:
 * the made-up unit of the tests answers about a page, and must be able to tell the two apart.
 * There is no instruction to change on a PC: what the word "gives" is read out of it the way the
 * unit's processor would read it. */
static volatile u32 proof_block[1024] __attribute__((aligned(4096)));
static volatile u32 proof_code_word[1024] __attribute__((aligned(4096))) = {PROOF_CODE_BEFORE};

uptr proof_block_address(void)
{
    return (uptr)proof_block;
}

uptr proof_code_address(void)
{
    return (uptr)proof_code_word;
}

u32 proof_code_value(void)
{
    u32 word = proof_code_word[0];
    return ((word >> 4) & 0xF000u) | (word & 0xFFFu);
}
#else
static volatile u32 proof_block[PROOF_WORDS];

uptr proof_block_address(void)
{
    return (uptr)proof_block;
}

/* The instruction lies in the program's code, and the tool that links the program sets the lowest
 * bit of every address in the code that it hands out: a call through such an address runs Thumb
 * code, which the rest of this program is and this one instruction is not. So the bit has to be
 * cleared when the program runs. The address is declared as bytes, so that nothing is taken for
 * granted about it, and it goes through a variable that has to be read back. (Version 0.5.0
 * declared it as words. The compiler then knew the lowest bits to be nought, left the clearing
 * out, and the copy ran its instruction in the wrong state and faulted: T-0012.) */
extern const u8 ridge_proof_code[]; /* rt/entry_arm.S */

uptr proof_code_address(void)
{
    volatile uptr named = (uptr)ridge_proof_code;
    return named & ~(uptr)3;
}

u32 proof_code_value(void)
{
    u32 (*volatile run)(void) = (u32 (*)(void))proof_code_address(); /* a multiple of four: entered as ARM code */
    return run();
}
#endif

/* What stands at the instruction's address now, read as a number and not run. */
static u32 proof_code_stands(void)
{
    return *(const volatile u32 *)proof_code_address();
}

/* The copy that lets itself be changed is started by the one call this program starts anything
 * with: its own file, with words of its own in front. Its handle goes to the caller, who waits
 * for it to end and closes it. */
int app_start_target(HANDLE *process, u32 *process_id)
{
    const wch *words = copy_words;
    int started;
    *process = NULL;
    *process_id = 0;
    copy_kept = NULL;
    copy_kept_id = 0;
    copy_words = L"--work --target ";
    started = start_second_copy();
    copy_words = words;
    if (!started || !copy_kept) return 0;
    *process = copy_kept;
    *process_id = copy_kept_id;
    copy_kept = NULL;
    return 1;
}

static int be_changed_on_purpose(i32 missing)
{
    u32 began, numbers = 0, instruction = 0, stands;
    int said_not_run = 0;
#if RIDGE_HOSTED
    u32 looks = 0;
#endif
    /* The numbers first: the copy that started this one looks for them to know that it is ready. */
    proof_block[0] = PROOF_HEAD;
    proof_block[1] = PROOF_FIRST;
    proof_block[2] = PROOF_SECOND;
    proof_block[3] = PROOF_TAIL;
    paths_init(NULL);
    if (path_stick[0] && out_begin(1)) log_attach_file(out_create(L"ridge.log"));
    first_lines(missing);
    log_line("this copy was started to be changed on purpose: it holds four numbers at %P and one instruction at %P, and watches them for at most %u ms",
             proof_block_address(), proof_code_address(), TARGET_WAIT_MS);
    log_line("the word at the instruction's address is %08x", proof_code_stands());
    /* An instruction that another program writes over is run only under the guard against this
     * program's own faults, as the read of the copy that faults on purpose is. */
    if (!guarded) log_line("the system did not take the guard here: this copy does not run its instruction, and says nothing about it");
    for (began = os_ticks(); os_ticks() - began < TARGET_WAIT_MS && !(numbers && instruction);) {
#if RIDGE_HOSTED
        /* For the tests of this copy's own watching: after three looks it makes the changes itself, in its own memory. */
        if (option.target_moves && looks++ == 3) {
            if (option.target_moves & 1) proof_block[1] = PROOF_FIRST_PUT, proof_block[2] = PROOF_SECOND_PUT;
            if (option.target_moves & 2) proof_code_word[0] = PROOF_CODE_AFTER;
            if (option.target_moves & 4) proof_code_word[0] = 0x12345678u; /* something that is not the instruction */
        }
#endif
        if (!numbers && proof_block[0] == PROOF_HEAD && proof_block[1] == PROOF_FIRST_PUT && proof_block[2] == PROOF_SECOND_PUT &&
            proof_block[3] == PROOF_TAIL) {
            /* Said at once, in its own memory, where the copy that changed them can read it: what
             * happens to this copy afterwards, when its instruction is changed, then takes nothing
             * away from what it saw of its numbers. */
            numbers = 1;
            proof_block[0] = PROOF_SAW;
            log_line("it sees its numbers changed after %u ms, and says so in its own memory", os_ticks() - began);
        }
        /* The instruction is run only while what stands at its address is the instruction, as it was
         * built or as it is to become: an address that does not hold it is not called. */
        stands = proof_code_stands();
        if (stands != PROOF_CODE_BEFORE && stands != PROOF_CODE_AFTER) {
            if (!said_not_run) log_line("what stands at the instruction's address is %08x, which is not the instruction: it is not run", stands);
            said_not_run = 1;
        } else if (guarded && proof_code_value() == PROOF_VALUE_AFTER) {
            instruction = 1;
        }
        if (!(numbers && instruction)) os_sleep(20);
    }
    log_line("it saw its numbers %s and its instruction %s after %u ms; it ends with code %u", numbers ? "change" : "stay as they were",
             instruction ? "change" : "stay as it was", os_ticks() - began, PROOF_ENDED + numbers + 2 * instruction);
    log_close();
    return (int)(PROOF_ENDED + numbers + 2 * instruction);
}
#endif

static int face_asked(void)
{
    wch path[PATH_CAP];
    path_join(path, PATH_CAP, path_stick, L"RIDGE\\face.txt");
    return path_exists(path);
}

static void face_came_up(void)
{
    leave_word(L"faced.txt", "the face came up whole\r\n");
}

/* The large view (the car's page group view) is offered by the picture only when the stick asks
 * for it with RIDGE\large.txt, and never again with a stick on which a try of it did not hold. */
static int large_asked(void)
{
    wch path[PATH_CAP];
    path_join(path, PATH_CAP, path_stick, L"RIDGE\\large.txt");
    return path_exists(path);
}

static void large_began(void)
{
    leave_word(L"enlarging.txt", "the car was asked for the large view here\r\n");
}

static void large_held(void)
{
    leave_word(L"enlarged.txt", "the large view held\r\n");
}

/* A part of the large view left undrawn after a while (face.c, 7): only when the stick asks for it with RIDGE\hole.txt. */
static int hole_asked(void)
{
    wch path[PATH_CAP];
    path_join(path, PATH_CAP, path_stick, L"RIDGE\\hole.txt");
    return path_exists(path);
}

static void hole_began(void)
{
    leave_word(L"holing.txt", "a part of the large view was about to be left undrawn here\r\n");
}

static void hole_held(void)
{
    leave_word(L"holed.txt", "the part left undrawn held\r\n");
}

/* Where the face stands, written down for the work (jobs.h, Front; os.c). The work reads the display's planes
 * at once when the face has come somewhere new, where it would otherwise read them every so often. Only the face
 * of a start during a phone session leaves this word: at no other time does the work read for it. The count
 * begins at the clock, so that a later face never writes the word an earlier one wrote last. */
static void face_is_at(i32 state, int hole)
{
    static char text[160];
    static u32 count;
    Front f;
    HANDLE file;
    i32 tries;
    if (!count) count = os_ticks() | 1u;
    f.state = state;
    f.hole = hole;
    f.count = ++count;
    f.ticks = os_ticks();
    /* The work may have the file open this moment, to read the word before this one. A word that is not written is
     * lost for good, where the record of the work is written anew every five seconds: so this one is tried again. */
    for (tries = 0; tries < 6; tries++) {
        file = front_create();
        if (file != BAD_HANDLE) break;
        os_sleep(20);
    }
    if (file == BAD_HANDLE) {
        log_line("the word about where the face stands could not be written for the work (state %d)", state);
        return;
    }
    file_write(file, text, (u32)front_text(text, (i32)sizeof text, &f));
    file_close(file);
}

/* What a start by the car may do while this work lives through a phone session and the stick cannot be reached
 * (jobs.h, SESSION_FACE and the rest). Asked by the work while the stick is still there: the stick asks for the
 * face, the guard is proven on it, a face has begun on it, and no two faces in a row on it went wrong (until version
 * 0.8.3: every face that began on it came up whole, one at least); for the large view, the stick asks for it and no
 * two tries of it in a row on that stick failed. Where the stick cannot be looked at, nothing is said. */
static u32 session_word(int *looked)
{
    static Earlier kept; /* large: kept off the stack */
    wch path[PATH_CAP];
    u32 word = 0;
    *looked = 0;
    if (!status_wanted || !guarded || !path_stick[0]) return 0;
    path_join(path, PATH_CAP, path_stick, L"RIDGE\\out");
    if (!path_is_folder(path)) return 0;
    /* What the start itself counted, and goes by, stays as it was: this look is for the word alone, and it may
     * be one that the stick went away under. */
    kept = earlier;
    look_at_earlier_starts();
    /* The newest face on the stick may be the one that is up at this very moment and has not yet been up for long enough to
     * say that it came up whole: it is not held against the session (face_row_before). */
    if (earlier.proven > 0 && earlier.proving == earlier.proven && earlier.faces > 0 && earlier.face_row_before < STICK_STRIKES && face_asked()) {
        word = SESSION_FACE;
        if (large_asked() && earlier.large_row_before < STICK_STRIKES) {
            word |= SESSION_LARGE;
            if (hole_asked() && earlier.holing == earlier.holed) word |= SESSION_HOLE;
        }
    }
    earlier = kept;
    /* Was the stick there for the whole of the look? If it went on the way, less was counted than there is. */
    if (!path_is_folder(path)) return 0;
    *looked = 1;
    return word;
}

/* 1 when the face was shown and Qt's event loop has run to its end. */
static int face_shown(void)
{
    static FaceTold about;
    int went;
    if (!face_wanted) return 0;
    if (!guard_proven()) { /* a start that found a copy at work comes here without having asked */
        log_line("no face is shown");
        return 0;
    }
    log_line("the stick holds RIDGE\\face.txt: this start now shows the program's face through the car's own Qt (number %d with this stick)",
             earlier.faces + 1);
    memset(&about, 0, sizeof about);
    about.came_up = face_came_up;
    about.left = first_face_left;
    about.large_began = large_began;
    about.large_held = large_held;
    {
        /* The name of this start's folder on the stick, for the word the face leaves in the unit when the car ends it. */
        i32 at = wstr_len(path_out), i = 0;
        while (at > 0 && path_out[at - 1] != '\\' && path_out[at - 1] != '/') at--;
        for (; path_out[at + i] && i < (i32)countof(face_folder) - 1; i++) face_folder[i] = path_out[at + i];
        face_folder[i] = 0;
    }
    if (large_asked()) {
        about.large = earlier.large_row < STICK_STRIKES;
        log_line(about.large ? "the stick holds RIDGE\\large.txt: the picture may offer the large view"
                             : "the stick holds RIDGE\\large.txt, and the last two tries of the large view on this stick did not hold: it is not offered");
        about.hole = about.large && hole_asked() && earlier.holing == earlier.holed;
        about.hole_began = hole_began;
        about.hole_held = hole_held;
        if (hole_asked())
            log_line(about.hole ? "the stick holds RIDGE\\hole.txt: a part of the large view is left undrawn once it has been up for a while"
                                : "the stick holds RIDGE\\hole.txt, and it is not acted on: the large view is not offered, or an earlier try of the part "
                                  "left undrawn on this stick did not hold");
    }
    leave_word(L"facing.txt", "a face began here\r\n");
    /* A face lives through a phone session, when the stick is away: what it writes then is kept
     * in the program's own folder in the unit and brought out with the rest (os.c). */
    log_keeps_a_copy();
    went = face_run(handed_over, &about);
    log_line(went ? "the face has ended" : "no face was shown");
    return went;
}

/* The end of a start that did no work: it shows the face if that is asked for, or stays a
 * while; then it says so, and leaves. */
static int leave_idle(const char *why)
{
    log_line("%s", why);
    if (!face_shown()) stay();
    log_line("leaving, code 0");
    log_close();
    return 0;
}

/* A start by the car while no stick can be reached. Until version 0.7.0 that was the end of it: nothing is asked
 * for, so nothing is done and nothing is written. One thing is done now, for the time a phone session lasts (the
 * session takes the stick away): while a working copy of this program lives, and its record says that it is in
 * its part for a session and that a face may be shown (session_word, above: it looked at the stick while the
 * stick was there), this start shows the face. What it writes goes into a folder of its own in the hold, below
 * the program's data folder, under the hold's own frame, and comes out to the stick with the rest.
 *
 * What earlier faces of the same session left in the hold is looked at first, as a start with the stick looks at
 * what earlier starts left on the stick:
 *   - A face that began and neither came up whole nor came to its end by itself is the last one: it took the
 *     program down, or hangs, and its folder says that it began and nothing more. A face the car ended in order
 *     before it had been up long enough to be called whole is not such a one: the car ends an app's face as it
 *     sees fit (2.4 s after the phone picture comes up, test T-0015), and the next touch may show one again.
 *   - A try of the large view that began and did not hold: the large view is not offered again.
 *   - A part left undrawn that began and did not hold: no part is left undrawn again.
 *   - Twelve folders of such starts, and no more are made: whatever keeps starting this must not fill the hold.
 *
 * A start that the working copy's record allows a face in principle, and that shows none all the same (the working
 * copy is in another part of its work, its record is old, an earlier face went wrong), says why in a folder of
 * its own, so that a visit can tell "the car did not start the app" from "the program said no". A start without
 * a working copy, or one whose record allows no face, writes nothing anywhere, as before. 1 when the start is
 * dealt with here. */
#define SESSION_STALE_S 30u   /* a record of the work older than this is of work that is gone */
/* Starts during one session that leave a folder in the hold. Twelve until version 0.8.2, which was enough for a visit; a
 * drive of some hours with the phone connected has the driver go to another app and come back more often than that, and each
 * coming back is a start. */
#define SESSION_FOLDERS 200

static struct {
    i32 folders;
    int broken, large_failed, hole_failed;
} session_before;
#define SESSION_STRIKES 2 /* so many in a row: see session_look_back */

static int in_folder(const wch *folder, const wch *name)
{
    static wch path[PATH_CAP];
    if (wstr_len(path_hold) + wstr_len(folder) + wstr_len(name) + 3 >= PATH_CAP) return 0;
    path_join(path, PATH_CAP, path_hold, folder);
    path_join(path, PATH_CAP, path, name);
    return path_exists(path);
}

/* What the faces of this session have left in the hold, each in its own folder (the folders' names are their times, so the
 * later folder has the later name).
 *
 * A face that began and neither came up whole nor ended by itself, and a try of the large view that began and did not hold,
 * count against the faces after them. Until version 0.8.2 one of either kept every later face of the session from being shown,
 * or from offering the large view: right for a visit of minutes, and too hard on a drive of hours, in which the driver comes
 * back to the program tens of times and one of those may be cut short by the car with nothing wrong (a face ended within its
 * first seconds, a large view the car did not take or took away again at once). From version 0.8.2 it takes SESSION_STRIKES
 * in a row: one that went well after them makes them count no more. What a fault of the program's own does to the faces
 * after it is another matter and is as it was (the parts left out, os.c). A part left undrawn that did not hold counts at
 * once, as before.
 *
 * Two goes through the folders: the first finds the newest face that went well and the newest large view that held, the
 * second counts what went wrong after those. */
static void session_look_back(void)
{
    static FIND_DATA found; /* large: kept off the stack */
    static wch pattern[PATH_CAP], good_face[80], good_large[80];
    HANDLE search;
    u64 bytes;
    u32 files;
    i32 go, broken = 0, large_failed = 0;
    memset(&session_before, 0, sizeof session_before);
    good_face[0] = good_large[0] = 0;
    hold_measure(&bytes, &files); /* sets where the hold is */
    if (!path_hold[0] || !path_is_folder(path_hold) || !os.FindFirstFileW || !os.FindNextFileW || !os.FindClose) return;
    path_join(pattern, PATH_CAP, path_hold, L"*");
    for (go = 0; go < 2; go++) {
        search = os.FindFirstFileW(pattern, &found);
        if (search == BAD_HANDLE) return;
        do {
            int faced, enlarged;
            if (!(found.attributes & ATTR_DIRECTORY) || found.name[0] == '.' || wstr_len(found.name) >= countof(good_face)) continue;
            faced = in_folder(found.name, L"faced.txt") || in_folder(found.name, L"faceleft.txt");
            enlarged = in_folder(found.name, L"enlarged.txt");
            if (!go) {
                if (in_folder(found.name, L"sessionstart.txt")) session_before.folders++;
                if (in_folder(found.name, L"holing.txt") && !in_folder(found.name, L"holed.txt")) session_before.hole_failed = 1;
                if (faced && in_folder(found.name, L"facing.txt") && (!good_face[0] || name_after(found.name, good_face)))
                    wstr_copy(good_face, countof(good_face), found.name);
                if (enlarged && (!good_large[0] || name_after(found.name, good_large))) wstr_copy(good_large, countof(good_large), found.name);
                continue;
            }
            if (in_folder(found.name, L"facing.txt") && !faced && (!good_face[0] || name_after(found.name, good_face))) broken++;
            if (in_folder(found.name, L"enlarging.txt") && !enlarged && (!good_large[0] || name_after(found.name, good_large))) large_failed++;
        } while (os.FindNextFileW(search, &found));
        os.FindClose(search);
    }
    session_before.broken = broken >= SESSION_STRIKES;
    session_before.large_failed = large_failed >= SESSION_STRIKES;
}

static void face_left(void)
{
    leave_word(L"faceleft.txt", "the face came to its end by itself\r\n");
}

static int session_face(i32 missing)
{
    static FaceTold about;
    Status s;
    const char *why = NULL;
    int went, have = 0;
    i32 tries;
    if (!guarded || !work_mark_there()) return 0;
    /* The working copy writes its record anew, whole, at least every five seconds: a look that catches it half
     * written, or while it is being made, is no record. Looked at a few times before it is taken to be none. */
    for (tries = 0; tries < 6 && !have; tries++) {
        if (tries) os_sleep(60);
        memset(&s, 0, sizeof s);
        have = status_read(&s);
    }
    if (!have || !(s.session & SESSION_FACE)) return 0;
    session_look_back();
    if (session_before.folders >= SESSION_FOLDERS) return 0; /* said in the folders that are there; no more are made */
    if (s.phase != PHASE_SESSION && s.phase != PHASE_WAIT_STICK) why = "the working copy is not in its part for a phone session";
    else if ((os_ticks() - s.ticks) / 1000 >= SESSION_STALE_S) why = "the working copy's record is old: that work is taken to be gone";
    else if (session_before.broken) why = "the last two faces of this session began, and neither came up whole nor came to its end by itself";
    if (!out_begin_hold()) return 0; /* no folder for its words: no face, and nothing to say it in */
    log_attach_file(out_create(L"ridge.log"));
    leave_word(L"sessionstart.txt", "a start by the car while no stick could be reached\r\n");
    first_lines(missing);
    if (why) {
        log_line("started by the car's interface while no stick can be reached; a working copy of this program lives and its record allows a face, "
                 "but none is shown: %s", why);
        log_line("leaving, code 0");
        log_close();
        stay();
        return 1;
    }
    log_line("started by the car's interface while no stick can be reached; a working copy of this program lives through a phone session, and its "
             "record says that a face may be shown: this start shows it, and writes into its own folder in the unit (start %d of this session)",
             session_before.folders + 1);
    memset(&about, 0, sizeof about);
    about.came_up = face_came_up;
    about.large_began = large_began;
    about.large_held = large_held;
    about.hole_began = hole_began;
    about.hole_held = hole_held;
    about.left = face_left;
    about.where = face_is_at;
    about.large = (s.session & SESSION_LARGE) != 0 && !session_before.large_failed;
    about.hole = about.large && (s.session & SESSION_HOLE) != 0 && !session_before.hole_failed;
    if (s.session & SESSION_LARGE)
        log_line(!about.large ? "the last two tries of the large view in this session did not hold: it is not offered"
                              : about.hole ? "the picture may offer the large view, and a part of that view is left undrawn once it has been up for a while"
                                           : (s.session & SESSION_HOLE) ? "the picture may offer the large view; an earlier try of the part left undrawn did "
                                                                          "not hold, and none is left undrawn"
                                                                        : "the picture may offer the large view");
    leave_word(L"facing.txt", "a face began here\r\n");
    went = face_run(handed_over, &about);
    log_line(went ? "the face has ended" : "no face was shown");
    log_line("leaving, code 0");
    log_close();
    if (!went) stay(); /* whatever keeps starting this does so no more than three times a minute */
    return 1;
}

/* The attempt to show a number on the tile through the car's own interface (show.c, decision
 * D-064). The stick asks for it with RIDGE\show.txt, and it is made only by a start that has
 * nothing else to do: the work is done and on the stick, and nothing is held in the unit. The
 * start says on the stick that an attempt began before it takes the first step, and that it
 * ended after the last: an attempt that left the first word and not the second took the program
 * or the unit down, and no further one is made with that stick. */
#define SHOWS_ALLOWED 3

static int show_asked(void)
{
    wch path[PATH_CAP];
    path_join(path, PATH_CAP, path_stick, L"RIDGE\\show.txt");
    return path_exists(path);
}

static int show_attempt(void)
{
    int went;
    /* The attempt runs inside the car's own library. Without the guard a fault there would be the system's to deal with. */
    if (!guarded) return leave_idle("the stick asks for an attempt to show, but this program is not guarded against its own faults here: no attempt is made");
    log_line("the work is done, nothing is held, and the stick holds RIDGE\\show.txt: this start tries to show a number on its tile (attempt %d of at most %d with this stick)",
             earlier.shown + 1, SHOWS_ALLOWED);
    leave_word(L"showing.txt", "an attempt to show began here\r\n");
    went = show_run(handed_over);
    leave_word(L"shown.txt", went ? "every step was taken\r\n" : "the attempt stopped early; the log says where\r\n");
    if (went) show_end();
    log_line("leaving, code 0");
    log_close();
    return 0;
}

/* ==== at home: a start with no stick in the car (from version 0.10) ====
 *
 * Until version 0.10 a start that found no stick did nothing. From this version it does what the design of that version says
 * (docs/plans/2026-12-31-version-0.10-design.md, sections 3 to 5): the start the car made shows the program's page and starts
 * a working copy, which carries out the plan that is built in for this (copy.c, the line "home"): the keeper of the full
 * height and the second keeper, as the settings in the program's own folder say, for as long as the unit is up. A stick with
 * a folder RIDGE that is in the car rules as before, and this part is never reached.
 *
 * What takes the place of the stick's own counts and words:
 *   - the guard against a start that takes the unit down again and again (home.c): the record of starts is judged here,
 *     before anything else is done, by the start the car made and by no other;
 *   - the proof of the guard against this program's own faults, once for each installing, with its two words in the
 *     program's own folder (home_proof);
 *   - the log of each such start, in a folder of its own in the hold, of which the newest twenty are kept and no more than
 *     eight megabytes (os.c, hold_trim); a stick that is put in later gets them, as it gets everything the hold holds. */
static int home_now = HOME_GO;   /* what this start made of the record of starts */
static u32 home_started_at;      /* when this start last started a working copy, by the unit's count; nought: never */
static u32 home_starts;          /* how many it has started */
static u32 home_risk_at;         /* a risky moment of this start's own that has not been said to be lived through; nought: none */
static u32 home_known_at;        /* since when this start has known of a working copy, started by it or found alive; nought: it knows of none */
static int home_alive_seen;      /* that copy's mark has been seen since then */
static u32 home_gone_at;         /* since when that mark, once seen, has not been there; nought: it is there, or was never seen */
static int home_stick_seen;      /* a stick with a folder RIDGE was in the car at the last look at which that copy lived: one that ends then ends in order */
#define HOME_GONE_MS 5000u       /* a working copy that is gone is judged when it has been gone for so long: a unit that is going down takes its
                                  * programs one after another, and the face is gone before this is over */
static int home_back_owed;       /* the program has come to rest by a working copy that went: one more is to be started, which only makes the way back */
static int home_back_known;      /* the working copy this start knows of is that one: its ending is nothing to count */
static u32 home_safe_tried;      /* when "lived through" was last asked of a record that could not be read or written then */
static int home_wordless;        /* the working copy this start knows of is gone without a word of its own: judged once more, later */
#define HOME_WORK_AGAIN_MS 30000u /* between two working copies started by one face */
#define HOME_WORK_STARTS 4u       /* and how many one face starts at most */
static const char home_plan[] = "restore\nhome\nrestore\n";
static const char home_back_plan[] = "restore\n"; /* for a program that rests: what was changed is put back, and nothing else is done */

static void home_word(const wch *name, const char *word)
{
    HANDLE file = data_create(name);
    if (file == BAD_HANDLE) return;
    file_write(file, word, (u32)str_len(word));
    out_close(file);
}

/* The proof of the guard (guard_proof, above) for a program without a stick: made once for each installing, before the
 * first page is shown. 1: proven, now or by an earlier start. A proof that began and did not come to its end is the last:
 * no page is shown without a stick after it, and nothing is done. */
/* Does the word that a made fault began stand? It does not when it was taken back: written over with the word that no copy
 * was started. (Written over and not removed: this program removes nothing but what it holds in its hold, and a test keeps
 * it to that one call.) A word that is there and cannot be read stands. */
static const char proof_taken_back[] = "taken back";
static int home_proving_stands(void)
{
    char text[40];
    i32 n;
    if (!data_there(L"proving.txt")) return 0;
    n = data_load(L"proving.txt", text, (i32)sizeof text - 1);
    return !(n >= (i32)sizeof proof_taken_back - 1 && memcmp(text, proof_taken_back, sizeof proof_taken_back - 1) == 0);
}

static int home_proof(void)
{
    int held;
    if (data_there(L"proven.txt")) return 1;
    if (home_proving_stands()) {
        log_line("an earlier proof of the guard without a stick did not come to its end: no face is shown without a stick");
        return 0;
    }
    if (!os.WaitForSingleObject || !os.GetExitCodeProcess || !os.CloseHandle) {
        log_line("the guard cannot be proven here: the system lacks a function to wait for a program with");
        return 0;
    }
    log_line("before the first face without a stick the guard is proven: a copy of this program is started that faults on purpose");
    home_word(L"proving.txt", "a made fault began here\r\n");
    if (!home_proving_stands()) { /* (not "is the file there": after a word that was taken back it is, and says the other thing) */
        log_line("the word that a proof begins could not be written in the program's own folder: the guard is not proven");
        return 0;
    }
    held = made_fault_held();
    if (held < 0) {
        /* No copy was started, so no made fault began: the word that one did is taken back, and the start after this one
         * tries anew. Left standing it would keep every page away for good, for a start that the system could not make at one
         * busy moment (the second reader of 2026-12-31, finding B5). */
        home_word(L"proving.txt", "taken back: no copy was started, so no made fault began\r\n");
        log_line(home_proving_stands() ? "no copy was started, and the word that a proof began could not be taken back"
                                       : "no copy was started, so no made fault began: the word that one did is taken back, and the next start tries anew");
        return 0;
    }
    if (!held) return 0;
    home_word(L"proven.txt", "the guard held\r\n");
    return 1;
}

/* A working copy for the work without a stick, started from a thread of its own, as the one for a stick is. `back`: the one
 * that only makes the way back, for a program that has come to rest. 1 when the call that starts it has gone out.
 *
 * The start is a risky moment, and it is said in the record here, before the copy is started: the first line of every
 * working copy is the way back for what the copy before it left, and that writes into the car's phone program before the
 * line "home" says anything itself (the third reader of 2026-12-31, finding 1). */
static int home_work_start(const char *why, int back)
{
    static ThreadStart start;
    if (second_copy == 1) return 0; /* the call that starts one has not come back: no second one beside it */
    /* (Not for the copy that only makes the way back: the count that rested the program is written, and stands whatever
     * happens next. Its word goes in front, where this program's own words are read: behind the car's five words nothing is
     * read at all, and the first form of this line put it there: the fourth reader of 2026-12-31, finding 3.) */
    if (!back) home_risk();
    log_line("home: %s: a working copy is started", why);
    if (back)
        copy_words = L"--work --home --home-back ";
    else
        copy_words = L"--work --home ";
    copy_kept = NULL;
    second_copy = 1;
    start.run = second_copy_thread;
    start.argument = NULL;
    if (!os_thread(&start)) {
        second_copy = 3;
        log_line("no thread could be started to start the working copy from");
    }
    home_started_at = os_ticks();
    if (!home_started_at) home_started_at = 1; /* (kept as read, or 1 where it was nought: never a millisecond after the clock; copy.c says why) */
    home_known_at = home_started_at;
    home_alive_seen = 0;
    home_gone_at = 0;
    home_wordless = 0;
    home_stick_seen = 0;
    home_back_known = back;
    home_starts++;
    return 1;
}

static int home_state_asked(void)
{
    return home_now;
}

/* The driver turned a switch on the page. It is written at once and used by the working copy within a second (copy.c). A
 * map that this program had switched off itself and that the driver switches on again is the driver's word to try anew. */
static void home_setting_turned(int which, int on)
{
    Settings set;
    if (settings_read_tried(&set) < 0) {
        /* There, and not to be read now: written anew from "both on" they would begin the keeper of a switch the driver has
         * off. Nothing is written; the page shows what holds, and the driver turns once more. */
        log_line("home: the driver turned a switch, and the settings cannot be read now: nothing is written");
        return;
    }
    if (which == 0) {
        set.full = on != 0;
    } else {
        /* A map that this program switched off itself, switched on by the driver: the word to try anew goes into the record
         * itself ("ended 2"), where the work finds it whenever it comes to look, also work that is first started by this turn
         * (the second reader of 2026-12-31, finding B2). Switched off again before the work has acted on it, it is what it was. */
        set.map_ended = !set.map_ended ? 0 : on ? 2 : 1;
        set.map = on != 0;
    }
    log_line(settings_write(&set) ? "home: the driver has switched %s %s" : "home: the driver switched %s %s, and the setting could not be written",
             which == 0 ? "the full height" : "the map in the driver display", on ? "on" : "off");
}

static void home_start_again_asked(void)
{
    if (home_now == HOME_GO) return;
    if (!home_again()) {
        /* A program that cannot keep its record of starts changes nothing in the car: it goes on resting. */
        log_line("home: the driver asks the program to start again, and the record of starts cannot be written: the program goes on resting");
        return;
    }
    home_now = HOME_GO;
    home_risk_at = os_ticks();
    if (!home_risk_at) home_risk_at = 1;
    home_starts = 0;
    home_started_at = 0;
    home_back_owed = 0;
    home_safe_tried = 0;
    /* (A working copy that is known is left known, as what it is: pressed while the copy that only makes the way back is at
     * work, the button made this start take that copy for an ordinary one, and count its ending: the fifth reader of
     * 2026-12-31, finding 3.) */
    if (!home_known_at && !work_mark_there()) {
        home_alive_seen = 0;
        home_gone_at = 0;
        home_stick_seen = 0;
        home_back_known = 0;
        home_wordless = 0;
    }
    log_line("home: the driver asks the program to start again: the count of failed starts is at nought");
}

/* The record of a working copy without a stick, read whole: looked at a few times, since a look can meet it half written. */
static int home_record_of_work(Status *s)
{
    int have = 0;
    i32 tries;
    for (tries = 0; tries < 6 && !have; tries++) {
        if (tries) os_sleep(60);
        memset(s, 0, sizeof *s);
        have = status_read(s);
    }
    return have && s->home;
}

/* Did the working copy this start knew of end in order? It did when a stick with a folder RIDGE ended it (the face has seen
 * that stick), or when its own record, written since this start came to know of it, says that it came to its end by itself. */
static int home_work_ended_in_order(void)
{
    Status s;
    if (home_stick_seen) return 1;
    if (!home_record_of_work(&s)) return 0;
    if ((i32)(s.ticks - home_known_at) < 0 || (i32)(os_ticks() - s.ticks) < 0) return 0; /* a record from before, or from an earlier
                                                                                          * stretch of the unit being up: it says
                                                                                          * nothing of this one */
    /* Its own last record says that it failed, beside the word that a stick with a folder RIDGE ended its work: an end in
     * order. (A stick that is pulled out while everything is brought out to it leaves "failed": the bringing out was left
     * behind. Until version 1.0 that was passed over at the first asking only, and a face that still lived half a minute
     * later counted it: the seventh reader of 2026-12-31, finding 1.2.) Only a last record: a copy that faulted after the
     * stick had ended its line leaves the phase it was in and its own last word in the record of starts, and is judged by
     * that word, here and now, as it was (the eighth reader of the same day, doubt 2.2: the first form of this line took
     * the stick's word whatever the phase, and that copy was counted first by a later start). */
    if ((s.home & HOME_STICK) && s.phase == PHASE_FAILED) return 1;
    return s.phase == PHASE_DONE || s.phase == PHASE_STOPPED;
}

/* A working copy this start knew of is gone. One that a stick ended, or that came to its end by itself, ended in order. Any
 * other ended on a fault of its own, or never began its work: the unit did not go down with it, so no start would ever count
 * it, and until this was written it was started anew, with both keepers, four times by every face and anew at every drive
 * (the second reader of 2026-12-31, finding B4). It counts as a start that failed. After two in a row the program rests, as
 * after two starts that took the unit down, and one more working copy is started, which finds the record so and only puts
 * back what was changed. `leaving`: the start is on its way out, and starts nothing. */
static void home_work_gone(int leaving)
{
    Status s;
    int was_back = home_back_known, never_came = !home_alive_seen, in_order = was_back || home_work_ended_in_order();
    /* Its own record of the work says that it ended, and not in order. (Not one that a stick ended: a stick that is pulled
     * out while everything is brought out to it leaves that word as well, and that is no fault of the work's.) */
    int said_failed = !was_back && !in_order && home_record_of_work(&s) && (i32)(s.ticks - home_known_at) >= 0 &&
                      (i32)(os_ticks() - s.ticks) >= 0 && s.phase == PHASE_FAILED && !(s.home & HOME_STICK);
    u32 again = option.home_again_ms ? option.home_again_ms : HOME_WORK_AGAIN_MS, gone_for = again < HOME_GONE_MS ? again : HOME_GONE_MS;
    /* Asked a second time, half a minute after the first, and this start still lives. (By the time, and not by the question
     * having been asked before: a start that leaves in between asks as well, and is to say nothing.) */
    int late = home_wordless && home_gone_at && (i32)(os_ticks() - home_gone_at) >= (i32)(gone_for + again);
    u32 failed;
    /* Counted on a word, not on the mark being gone: the copy's own last word in the record of starts (it ended on a fault
     * of its own), or its own record of the work saying that it ended and not in order, or that it never came at all.
     *
     * A working copy that was there and is gone without a word was ended from outside, or went in a way that left it no
     * word (a fault inside the function that is told of faults; the one try of the word meeting a file in use). The first
     * may be the unit going down, taking its programs one after another: a face that outlives the working copy by seconds
     * must then neither count a drive that ended as drives do, nor start another working copy and write that start down as
     * a risky moment (with the count kept from one drive to the next, two such endings would rest the program; the sixth
     * reader of 2026-12-31, finding 1, and seen by the writer the same hour). So nothing is done at all, and the question
     * is asked once more half a minute later: a face that still lives then was not in a unit that was going down, and the
     * copy is counted then, as any other that went out of order (the same reader, finding 3). How the unit takes its
     * programs down has not been seen; this rule does not lean on it either way. */
    if (!was_back && !in_order && !never_came && !said_failed && !late && !home_gone_said()) {
        if (!leaving) {
            home_wordless = 1; /* it stays known, so that nothing is started beside the question */
            log_line("home: the working copy is gone without a word of its own: nothing is counted and nothing is started now; asked again in "
                     "half a minute, if this start still lives then");
        }
        return;
    }
    home_known_at = 0;
    home_alive_seen = 0;
    home_gone_at = 0;
    home_stick_seen = 0;
    home_back_known = 0;
    home_wordless = 0;
    if (was_back) {
        /* However it ended: the program rests already, and its count is written. Counted once more, a way back that could not
         * be made whole would take the count to where a start the car makes shows nothing, with the unit never having gone
         * down (the fourth reader of 2026-12-31, finding 1). What it could not put back is on record, for the next way back. */
        log_line("home: the working copy that only made the way back has ended");
        return;
    }
    if (in_order) {
        log_line("home: the working copy has ended in order");
        return;
    }
    failed = home_failed_now(); /* (counted once, and written as over: home.c says why) */
    if (late) log_line("home: the working copy that went without a word is still gone, and this start still lives: the unit was not going down");
    log_line("home: the working copy is gone, and neither a stick nor its own end in order took it: counted as a start that failed, %u in a row", failed);
    if (failed < HOME_PAUSE_AT || home_now != HOME_GO) return;
    home_now = HOME_PAUSED;
    if (leaving) {
        log_line("home: the program rests until the driver asks it to start again");
        return;
    }
    log_line("home: the program rests until the driver asks it to start again: one more working copy is started, which only puts back what was changed");
    home_back_owed = 1; /* started at the look that follows, and asked for again there for as long as the call cannot go out */
}

/* At every look of the face. A risky moment of this start's own is said to be lived through when no working copy does so
 * (copy.c); and a working copy is started when one is wanted and none lives: the driver switched something on, asked a
 * program that rested to start again, or took a stick out; or the one before it is gone. */
static void home_looked(void)
{
    Settings set;
    u32 now = os_ticks(), again = option.home_again_ms ? option.home_again_ms : HOME_WORK_AGAIN_MS;
    u32 gone_for = again < HOME_GONE_MS ? again : HOME_GONE_MS; /* (the tests' shorter time) */
    int working = work_mark_there();
    if (working) {
        if (!home_known_at) {
            home_known_at = now ? now : 1;
            if (home_now != HOME_GO) home_back_known = 1; /* found alive while the program rests: the one that only makes the way back */
        }
        home_alive_seen = 1;
        home_gone_at = 0;
        home_wordless = 0;
        home_stick_seen = path_stick[0] != 0;
    } else if (home_alive_seen && !home_gone_at) {
        home_gone_at = now ? now : 1;
    }
    /* Gone: its mark was seen and has not been there for five seconds; or it was started so long ago and its mark never
     * came. Judged before this start says anything of its own about the record of starts. (Not at the first look that
     * misses the mark: when the unit goes down its programs go one after another, and a face that outlived the working
     * copy by a moment would count a failed start that was none.) */
    if (!working && home_known_at &&
        (home_wordless ? (i32)(now - home_gone_at) >= (i32)(gone_for + again)
                       : home_gone_at ? (i32)(now - home_gone_at) >= (i32)gone_for : !home_alive_seen && (i32)(now - home_known_at) >= (i32)again))
        home_work_gone(0);
    if (home_back_owed && !working && !home_known_at && home_work_start("the program rests", 1)) home_back_owed = 0;
    if (home_risk_at && (i32)(now - home_risk_at) >= (i32)(wait_step_ms ? wait_step_ms * 6u : HOME_RISK_MS)) { /* (the tests' shorter time, as in copy.c) */
        if ((!working && !home_known_at) || home_back_known) {
            /* Nobody else says it: no working copy is there, or the one that is only makes the way back, and that one never
             * writes the record of starts (its plan is the one line "restore"). Left unsaid beside such a copy, this start's
             * own moment stood "not lived through" until the unit went down, and the next start counted a failed start that
             * never was: three, and with a second such, four (the seventh reader of 2026-12-31, finding 1.1). A record that
             * cannot be read or written now is asked for again five seconds later, not at every look: a look is on the thread
             * that answers the car (the fourth reader of 2026-12-31, finding 5). */
            if (!home_safe_tried || (i32)(now - home_safe_tried) >= 5000) {
                home_safe_tried = now ? now : 1;
                if (home_safe()) {
                    home_risk_at = 0, home_safe_tried = 0;
                    if (home_back_known)
                        log_line("home: the working copy this start knows of only makes the way back and writes no record of starts: this start says "
                                 "itself that its risky moment is lived through");
                }
            }
        } else {
            home_risk_at = 0; /* a working copy that does the work says it itself, a minute after its own start (copy.c) */
        }
    }
    if (home_now != HOME_GO || working || home_known_at) return;
    if (home_starts >= HOME_WORK_STARTS || (home_started_at && (i32)(now - home_started_at) < (i32)again)) return;
    if (path_stick[0]) return; /* a stick with a folder RIDGE is in the car (the face looks every two seconds): it rules from the next start */
    settings_read(&set);
    if (!set.full && !set.map) return;
    home_work_start("no working copy lives, and the settings ask for one", 0);
}

static void home_face_came_up(void)
{
    leave_word(L"faced.txt", "the face came up whole\r\n");
}

/* On every way out of a start without a stick. The start is a risky moment, and its record says "not lived through" until
 * someone says otherwise: the working copy, a minute after its own start, or this start's face, a minute after its own.
 * A start that leaves before its minute is over and leaves no working copy behind (the program rests; both switches are
 * off; the car ended the face when the phone's picture came up in the car's own page) has ended in order with the unit up:
 * said here. Left unsaid, the record stood "not lived through" until the unit went down hours later, and the next start
 * counted a failed start that never was; two such, and a driver who had only switched both off was told that the last two
 * drives had not ended as they should (the second reader of 2026-12-31, finding D1). */
static void home_left(void)
{
    u32 again = option.home_again_ms ? option.home_again_ms : HOME_WORK_AGAIN_MS;
    u32 gone_for = again < HOME_GONE_MS ? again : HOME_GONE_MS; /* (the tests' shorter time, as at a look: the seventh reader, doubt 2.4) */
    /* The working copy that only makes the way back never writes the record of starts: beside it, or with it known and not
     * yet judged, "lived through" is this start's own to say, as with no working copy at all (the seventh reader of
     * 2026-12-31, finding 1.1). */
    int back = home_back_known;
    if (!back) {
        if (work_mark_there()) return; /* a working copy is left behind: the record is that copy's to write */
        if (home_known_at) {
            /* A working copy this start knew of is not there, and has not been judged. Gone for five seconds: judged here, as
             * at a look. Gone in these last moments, with this start on its way out as well: the unit may be going down, and
             * nothing is said. Started so lately that its mark has not come yet: it may still come, and writes the record itself. */
            if (home_gone_at && (i32)(os_ticks() - home_gone_at) >= (i32)gone_for) home_work_gone(1);
            return;
        }
    }
    if (!home_risk_at) return;
    home_safe(); /* (after a working copy that went out of order was counted, the record says "over" already and its count stands) */
    home_risk_at = 0;
    log_line(back ? "home: this start ends in order, with the unit up and no working copy left behind but the one that only makes the way back: its "
                    "risky moment is lived through"
                  : "home: this start ends in order, with the unit up and no working copy left behind: its risky moment is lived through");
}

/* 1 always: the start is dealt with here. */
static int at_home(i32 missing)
{
    static FaceTold about;
    HomeRecord before, after;
    Settings set;
    Status s;
    int working = work_mark_there(), went, record_read;
    u32 trimmed, began;
    if (!guarded || !path_data[0]) {
        stay();
        return 1;
    }
    if (working) {
        /* Whose working copy is it? One that does a stick's work and lives through a phone session is not this part's: what
         * a start may do beside it is session_face's to say, and it has said no. The record has to say "at home" and to be
         * of these last seconds: the file keeps what the last working copy without a stick wrote, and a stick's work that
         * writes no record of its own would be taken for that one by a record of any age (the second reader of 2026-12-31,
         * finding B6). A record whose time lies after the clock is from an earlier stretch of the unit being up. */
        i32 age = home_record_of_work(&s) ? (i32)(os_ticks() - s.ticks) : -1;
        if (age < 0 || age >= (i32)(SESSION_STALE_S * 1000u)) {
            stay();
            return 1;
        }
    }
    trimmed = hold_trim(HOME_MARKER, HOME_FOLDERS, HOME_BYTES);
    if (out_begin_hold()) {
        leave_word(HOME_MARKER, "a run without a stick\r\n");
        log_bound(HOME_LOG_BYTES / 2u);
        log_attach_file(out_create(L"ridge.log"));
    }
    first_lines(missing);
    log_line("started by the car's interface with no stick in the car: the program is at home%s", working ? "; a working copy of it is at work already" : "");
    if (working && home_record_read(&before) && before.failed >= HOME_PAUSE_AT) {
        home_now = HOME_PAUSED; /* (the copy at work is the one that only puts back what was changed) */
        log_line("home: the record of starts says that the program rests (%u failed in a row)", before.failed);
    }
    if (trimmed)
        log_line("%u folders of earlier starts without a stick were removed from the program's own folder: the newest %u are kept, and %u kB of them at most",
                 trimmed, HOME_FOLDERS, HOME_BYTES >> 10);
    record_read = working ? 0 : home_record_read_tried(&before);
    if (!working && record_read < 0) {
        /* There, and not to be read: not "no record". This is the one place that decides the count, and a count of nought
         * written over a record that says something else would be the guard forgetting what it knew (the fourth reader of
         * 2026-12-31, finding 7). The program rests, and writes nothing over it; the page's button writes the record anew. */
        home_now = HOME_PAUSED;
        log_line("home: the record of starts is there and cannot be read: the program rests, and starts no working copy");
    } else if (!working) {
        int had = record_read > 0;
        u32 unit = home_unit_now(), ticks = os_ticks();
        int written;
        home_now = home_judge(had ? &before : NULL, unit, ticks, &after);
        written = home_record_write(&after);
        home_risk_at = ticks ? ticks : 1;
        if (!had)
            log_line("home: no record of earlier starts without a stick: this is the first");
        else
            log_line("home: the record of the start before this one: %u failed in a row; its last risky moment was %s, in %s", before.failed,
                     before.safe ? "lived through" : "not lived through", home_unit_anew(&before, unit, ticks) ? "an earlier stretch of the unit being up"
                                                                                                                 : "this stretch of the unit being up");
        if (had && before.gone == 2u)
            log_line("home: a working copy said as its last word that it was ending on a fault of its own, and nobody had counted it: counted here");
        log_line("home: %u failed starts in a row now%s", after.failed,
                 home_now == HOME_GO ? "" : home_now == HOME_PAUSED ? ": the program rests, and starts no working copy until the driver asks it to"
                                                                    : ": the program rests");
        if (had && before.gone == 2u && home_now != HOME_GO && !home_unit_anew(&before, unit, ticks)) {
            /* That copy went in this same stretch of the unit being up, and what it changed stands in the car's phone program
             * with no keeper beside it. The program rests; the one working copy that only puts back what was changed is
             * started all the same, at the face's first look (the sixth reader of 2026-12-31, finding 2). */
            home_back_owed = 1;
            log_line("home: it went in this stretch of the unit being up: one working copy is started, which only puts back what was changed");
        }
        if (!written && home_now == HOME_GO) {
            /* The guard against a start that takes the unit down again and again is this record. A program that cannot write
             * it would never count such a start: it rests, and changes nothing (the second reader of 2026-12-31, finding B5). */
            home_now = HOME_PAUSED;
            log_line("home: the record of starts cannot be written: the program rests, and starts no working copy");
        }
        if (home_now == HOME_NOTHING) {
            if (ticks < HOME_OWN_START_MS) {
                log_line("home: this start came %u s after the unit's own, by the car itself: nothing is shown; a touch of the tile shows the page", ticks / 1000);
                home_left(); /* nothing is done, so nothing of this start is left to live through */
                log_line("leaving, code 0");
                log_close();
                stay();
                return 1;
            }
            home_now = HOME_PAUSED; /* a touch of the tile: the page, with its button */
        }
    }
    if (!home_proof()) {
        log_line("no face is shown, and nothing is done");
        home_left();
        log_line("leaving, code 0");
        log_close();
        stay();
        return 1;
    }
    settings_read(&set);
    log_line("home: the settings say: full height %s, the map in the driver display %s%s", set.full ? "on" : "off", set.map ? "on" : "off",
             set.map_ended == 1 ? " (switched off by this program)" : set.map_ended == 2 ? " (switched on again by the driver)" : "");
    if (!working && home_now == HOME_GO && (set.full || set.map)) {
        home_work_start("the settings ask for the work", 0);
        /* Seen to be there before the face is shown, as a second copy for a stick is; if it is not, the face looks for it again. */
        for (began = os_ticks(); os_ticks() - began < SECOND_WAIT_MS && second_copy != 3 && !work_mark_there();) os_sleep(20);
        if (work_mark_there()) log_line("the working copy is there after %u ms", os_ticks() - began);
        else log_line("the working copy has given no sign of itself in %u ms", os_ticks() - began);
    }
    memset(&about, 0, sizeof about);
    about.home = 1;
    about.large = 1;
    about.came_up = home_face_came_up;
    about.large_began = large_began;
    about.large_held = large_held;
    about.left = face_left;
    about.home_state = home_state_asked;
    about.home_setting = home_setting_turned;
    about.home_start_again = home_start_again_asked;
    about.home_look = home_looked;
    leave_word(L"facing.txt", "a face began here\r\n");
    went = face_run(handed_over, &about);
    log_line(went ? "the face has ended" : "no face was shown");
    home_left();
    log_line("leaving, code 0");
    log_close();
    if (!went) stay(); /* whatever keeps starting this does so no more than three times a minute */
    return 1;
}

/* The working copy of a program without a stick: the plan that is built in for it, into a folder of its own in the hold, for
 * as long as the unit is up. It ends when it is asked to, or when a stick with a folder RIDGE is in the car; what the unit
 * holds is then brought out to that stick at once, this copy's own log with it. */
static int work_at_home(i32 missing)
{
    u32 began = os_ticks();
    i32 first_state;
    int left_behind, changed;
    job_at_home = 1;
    status_wanted = 1;
    status_home = HOME_WORKS;
    status_begin();
    first_lines(missing);
    log_line("this is the working copy of a program without a stick, started by the start the car made: it does what the settings in the program's own "
             "folder say, until the unit goes down or a stick with a folder RIDGE is in the car");
    os_selfcheck_logged(50);
    job_plan_text = home_plan;
    {
        /* A program that rests has one thing left to do: put back what was changed (app.c, home_looked: the face starts this
         * copy once, when the second working copy in a row has ended out of order). */
        HomeRecord r;
        int had = home_record_read_tried(&r);
        if (had > 0 && r.failed >= HOME_PAUSE_AT) {
            job_plan_text = home_back_plan;
            log_line("the record of starts says that the program rests (%u failed in a row): this copy puts back what was changed and does nothing else",
                     r.failed);
        } else if (option.home_back) {
            /* The face's own word, for a rest that the record could not be made to say (the third reader of 2026-12-31, 3b). */
            job_plan_text = home_back_plan;
            log_line("this copy was started to put back what was changed and to do nothing else: the program rests");
        } else if (had < 0) {
            job_plan_text = home_back_plan; /* (the same reader, 3c: a record that cannot be read is no word to begin the keepers) */
            log_line("the record of starts is there and cannot be read: this copy puts back what was changed and does nothing else");
        }
    }
    job_by_stick = 0;
    if (!job_start(JOB_HOLD)) {
        log_line("the work could not be started");
        job_plan_text = NULL;
        log_close();
        not_running();
        return 0;
    }
    work_begun = 1;
    status_tell_now(PHASE_HOME);
    /* No longest time: the work is as long as the unit is up. (The tests give one, since a made-up unit is never switched off.) */
    left_behind = stay_with_the_work(began, option.home_longest_ms ? option.home_longest_ms : 0xFFFFFFFFu);
    first_state = job.state;
    log_line("leaving home: the work is in state %d after %u s", job.state, (os_ticks() - began) / 1000);
    leave_word(L"ended.txt", end_word(left_behind));
    if (!left_behind) job_plan_text = NULL; /* work that was left behind may still be reading its plan */
    changed = something_left_changed();
    if (!left_behind && paths_find_stick()) {
        log_line("a stick with a folder RIDGE is in the car: what the unit holds is brought out to it");
        log_bound(0); /* the log goes on in a file on the stick, which takes what comes */
        status_tell_now(PHASE_BRING);
        left_behind = bring_part(0);
    }
    status_home = HOME_WORKS | (path_stick[0] ? HOME_STICK : 0u);
    if (option.home_end_failed) {
        log_line("(for the tests) the last word of this work is that it failed");
        changed = 1;
    }
    status_tell_now(left_behind || first_state == JOB_FAILED || changed ? PHASE_FAILED : first_state == JOB_STOPPED ? PHASE_STOPPED : PHASE_DONE);
    log_close();
    not_running();
    return 0;
}

/* A start with the stick in that finds a working copy without a stick at work: that copy ends by itself once it has seen the
 * stick at three looks (copy.c), makes its way back and brings out what the unit holds. Waited for here, so that one touch of
 * the tile with the stick in is enough. 1: a copy is still at work. */
#define HOME_ENDS_MS 45000u
static int home_work_still_there(void)
{
    Status s;
    u32 began = os_ticks();
    if (!home_record_of_work(&s)) return 1; /* not one of those: a stick's own working copy, as before */
    while (work_mark_there() && os_ticks() - began < (option.stay_ms ? option.stay_ms - 1 : HOME_ENDS_MS)) os_sleep(100);
    return work_mark_there();
}

static int without_a_screen(i32 missing)
{
    i32 allowed;
    int bring_only = 0, show = 0;
    u64 held_bytes = 0;
    u32 held_files = 0;
    if (!option.work) {
        /* Started by the car's interface. */
        int busy = work_mark_there(), idle, anew;
        u32 began;
        paths_init(NULL);
        if (!path_stick[0]) {
            /* No stick. Until version 0.10: nothing is asked for, nothing is done, and nothing is written anywhere; but for
             * the face while a working copy lives through a phone session and says that one may be shown (session_face).
             * From version 0.10 the program is then at home, and does by itself what the stick's plans told it to (at_home). */
            if (!session_face(missing)) at_home(missing);
            return 0;
        }
        if (busy) busy = home_work_still_there(); /* a working copy without a stick ends by itself when it sees the stick */
        look_at_earlier_starts();
        allowed = works_allowed();
        anew = works_anew();
        idle = busy || (earlier.done && !anew) || earlier.works + earlier.cut >= allowed;
        /* Whatever keeps starting this must not fill the stick with folders. After twenty starts that
         * did no work, a start that has nothing to do makes no folder and writes no log. One that takes
         * the work on still gets its folder, so that it is counted; after forty, nothing is started. */
        if (earlier.idle >= 2 * FRONTS_KEPT) {
            stay();
            return 0;
        }
        /* A start that has no work to do may still have something to bring out: what an earlier
         * start read during a phone session and holds in the unit. */
        hold_measure(&held_bytes, &held_files);
        bring_only = idle && !busy && held_files > 0;
        face_wanted = guarded && earlier.face_row < STICK_STRIKES && earlier.proving == earlier.proven && face_asked();
        /* A stick that asks for the face gets that and not the earlier attempt to show a number. */
        show = earlier.done && !busy && !bring_only && !face_asked() && earlier.shows == earlier.shown && earlier.shown < SHOWS_ALLOWED && show_asked();
        if ((!idle || bring_only || show || face_wanted || earlier.idle < FRONTS_KEPT) && out_begin(1)) log_attach_file(out_create(L"ridge.log"));
        if (face_wanted && !path_out[0]) face_wanted = 0; /* no folder on the stick for its words: no face */
        first_lines(missing);
        log_line("started by the car's interface; this stick holds %d earlier starts without work and %d with, and allows %d with", earlier.fronts,
                 earlier.works, allowed);
        if (earlier.cut) log_line("%d earlier starts took the work on and have no piece of work to show for it: each counts as a try", earlier.cut);
        if (anew)
            log_line("the stick holds RIDGE\\anew.txt: work that is done may be done anew (this would be piece %d of the %d the stick allows)",
                     earlier.works + earlier.cut + 1, allowed);
        if (held_files) log_line("%u files of %u kB are held in the program's own folder in the unit", held_files, (u32)(held_bytes >> 10));
        if (face_asked() && !face_wanted)
            log_line(!guarded ? "the stick asks for the face, but this program is not guarded against its own faults here: none is shown"
                     : earlier.proving != earlier.proven ? "an earlier proof of the guard on this stick did not come to its end: no face is shown with this stick"
                                                         : "the last two faces on this stick neither came up whole nor ended in order: no more are shown with this stick");
        if (busy) return leave_idle("a copy of this program is at work: nothing is started");
        /* The proof of the guard comes before any work is taken on. If the unit goes down with the
         * made fault, no piece of work is cut short by it, and the next start does the work as if
         * this one had not been, without a face. */
        if (face_wanted && !guard_proven()) {
            face_wanted = 0;
            log_line("no face is shown");
        }
        if (bring_only) {
            log_line("no work is left to do with this stick; what is held in the unit is brought out to it");
        } else {
            if (show) return show_attempt();
            if (earlier.done && earlier.shows != earlier.shown)
                log_line("an earlier attempt to show did not come to its end: no more are made with this stick");
            if (earlier.done && !anew) return leave_idle("the work is done and on this stick: nothing is started");
            if (idle) return leave_idle("the work this stick allows has been done or tried: nothing is started (RIDGE\\again.txt holds the number allowed)");
            /* From here on this start has taken the work on, and says so on the stick before anything else:
             * if the unit goes down in the next moments, the next start counts this one as a try. */
            leave_word(L"handing.txt", "took the work on\r\n");
        }
        if (!bring_only && earlier.cut) {
            /* A start before this one took the work on and nothing came of it. Whatever ended it lay in
             * the hand-over or in the second copy's first moments, so this one does not hand over. */
            log_line("an earlier start took the work on and nothing came of it: this one does the work itself");
        } else {
            static ThreadStart start;
            second_copy = 1;
            start.run = second_copy_thread;
            start.argument = NULL;
            if (!os_thread(&start)) {
                second_copy = 3;
                log_line("no thread could be started to start the second copy from");
            }
            /* Seen to be there before this one ends: if it is not, the work would be lost without a word. */
            for (began = os_ticks(); os_ticks() - began < SECOND_WAIT_MS && second_copy != 3 && !work_mark_there();) os_sleep(20);
            if (second_copy != 3 && work_mark_there()) {
                log_line("the second copy is there after %u ms", os_ticks() - began);
                for (began = os_ticks(); os_ticks() - began < SEEN_WAIT_MS && work_mark_there();) os_sleep(50);
                if (work_mark_there()) {
                    log_line("leaving the work to it");
                    face_shown();
                    log_line("leaving, code 0");
                    log_close();
                    return 0;
                }
                if (bring_only) {
                    log_line("the second copy has ended already");
                    face_shown();
                    log_line("leaving, code 0");
                    log_close();
                    return 0;
                }
                look_at_earlier_starts();
                if (earlier.done || (earlier.works && earlier.newest_ended)) {
                    log_line("the second copy has ended its work already");
                    face_shown();
                    log_line("leaving, code 0");
                    log_close();
                    return 0;
                }
                /* Its try counts as one. Whether there is to be another is for the next touch on the tile. */
                return leave_idle("the second copy is gone again without having reached an end: nothing more is started on this touch");
            }
            if (second_copy == 1)
                log_line("the call that starts a second copy has not come back in %u ms", SECOND_WAIT_MS);
            else if (second_copy == 2)
                log_line("the second copy gave no sign of itself in %u ms", SECOND_WAIT_MS);
        }
        /* No second copy. This one does the work, and takes the mark so that a late second copy leaves. */
        if (mark_taken(WORK_MARK)) {
            log_line("a working copy is there after all; leaving the work to it; leaving, code 0");
            log_close();
            return 0;
        }
        log_line(bring_only ? "bringing out in the program the interface started" : "doing the work in the program the interface started");
    } else {
        /* The second copy. The mark first, before anything else: the first copy waits to see it.
         * The first copy looks for the mark by making it for an instant; a mark that is still there
         * after three looks 50 ms apart is a working copy's. */
        int taken = 1, look;
        if (option.fault) return fault_on_purpose(missing); /* the copy that proves the guard: no mark, no work */
#if RIDGE_CE
        if (option.target) return be_changed_on_purpose(missing); /* the copy that is changed on purpose: no mark, no work */
#endif
        for (look = 0; look < 3 && taken; look++) {
            if (look) os_sleep(50);
            taken = mark_taken(WORK_MARK);
        }
        if (taken) return 0;
        paths_init(NULL);
        if (option.home) return work_at_home(missing); /* the working copy of a program without a stick: whether a stick has come since is its plan's to see */
        if (path_stick[0]) look_at_earlier_starts();
        if (!path_stick[0]) {
            not_running();
            return 0;
        }
        if ((earlier.done && !works_anew()) || earlier.works + earlier.cut >= works_allowed()) {
            /* No work is left to do with this stick. The one thing a second copy is then started for
             * is to bring out what is held; if nothing is, the first copy has written why. */
            hold_measure(&held_bytes, &held_files);
            if (!held_files) {
                not_running();
                return 0;
            }
            bring_only = 1;
        }
        if (out_begin(1)) log_attach_file(out_create(L"ridge.log"));
        first_lines(missing);
        log_line(bring_only ? "this is the second copy, started by the first to bring out what is held"
                            : "this is the second copy, started by the first to do the work");
    }
    os_selfcheck_logged(50);
    return work_without_a_screen(bring_only);
}

int app_main(void)
{
    i32 missing = os_init();
    read_options();
    guarded = os_guard(leaving_after_fault);
#if RIDGE_HOSTED
    if (option.job) {
        /* For the tests: one piece of work, in this program, against the made-up unit. */
        paths_init(NULL);
        if (path_stick[0] && out_begin(1)) log_attach_file(out_create(L"ridge.log"));
        first_lines(missing);
        if (option.plan[0]) job_plan_file = option.plan;
        os_selfcheck_logged(300);
        if (option.stop_at) {
            /* The work on a thread of its own, as on the unit, and a stop asked for from this one. */
            if (job_start(option.job)) {
                while (job_running() && job.files + 1 < option.stop_at) os_sleep(1);
                job_stop();
                while (job_running()) os_sleep(5);
            }
        } else {
            job_run_here(option.job);
        }
        log_close();
        return job.state == JOB_DONE ? 0 : job.state == JOB_STOPPED ? 3 : 1;
    }
#endif
    return without_a_screen(missing);
}

#else
/* ==== the PC: a window, a screen, touches ==== */

/* The window never stays unattended: with no touch and no work in progress for this long, it
 * closes itself. The result of a piece of work that nobody has touched the screen after stays up
 * ten times as long, so that it can be read by someone who was not watching. */
#define IDLE_CLOSE_MS 90000u
#define RESULT_STAYS 10u

static HANDLE window;
static i32 window_w, window_h;
static u32 last_touch;
static int touched_since_work = 1;

/* A made-up state, so that every screen can be drawn and looked at without doing the work. */
static void pretend(void)
{
    if (!option.fake) return;
    job.kind = JOB_COPY;
    job.state = option.fake;
    job.files = 128;
    job.failed = option.fake == JOB_FAILED ? 128 : 2;
    job.kilobytes = 218432;
    job.ended = os_ticks();
    job.started = job.ended - 187000;
    if (option.stopping) {
        job.stop = 1;
        job.stop_asked = job.ended - (option.stopping == 2 ? 60000u : 0u);
    }
    wstr_copy(job.current, PATH_CAP, L"\\SD2\\APL\\Qt\\qml\\QtQuick.2\\qtquick2plugin.dll");
    if (option.fake == JOB_DONE) wstr_copy(job.note, countof(job.note), L"Ferdig. Lukk Ridge før du tar ut minnepinnen.");
    if (option.fake == JOB_FAILED) wstr_copy(job.note, countof(job.note), L"Ingenting ble skrevet. Se ridge.log.");
    if (option.fake == JOB_STOPPED)
        wstr_copy(job.note, countof(job.note), L"Stoppet. Det som rakk å bli skrevet, ligger på minnepinnen.");
}

/* The window procedure. */
iptr ridge_window(HANDLE w, u32 message, uptr wparam, iptr lparam)
{
    i32 x = (i16)(lparam & 0xFFFF), y = (i16)((lparam >> 16) & 0xFFFF);
    switch (message) {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
        /* The window manager may count in other units than the drawing surface. */
        if (window_w > 0 && window_h > 0 && (window_w != gfx_width() || window_h != gfx_height())) {
            x = x * gfx_width() / window_w;
            y = y * gfx_height() / window_h;
        }
        last_touch = os_ticks();
        touched_since_work = 1;
        if (message == WM_LBUTTONDOWN)
            ui_press(x, y);
        else
            ui_release(x, y);
        return 0;
    case WM_PAINT: {
        PAINT paint;
        if (os.BeginPaint && os.EndPaint) {
            os.BeginPaint(w, &paint);
            os.EndPaint(w, &paint);
        }
        ui_invalidate();
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_DESTROY:
        if (os.PostQuitMessage) os.PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return os.DefWindowProcW(w, message, wparam, lparam);
}

static int open_window(void)
{
    WINDOW_CLASS class_;
    i32 x = 80, y = 40, screen_w, screen_h;
    u32 style = WS_POPUP | WS_VISIBLE;
    if (!os.RegisterClassW || !os.CreateWindowExW || !os.DefWindowProcW || !os.PeekMessageW || !os.DispatchMessageW ||
        !os.GetSystemMetrics) {
        log_line("window: the window functions are not all there");
        return 0;
    }
    screen_w = os.GetSystemMetrics(SM_CXSCREEN);
    screen_h = os.GetSystemMetrics(SM_CYSCREEN);
    window_w = TOK_SCREEN_W;
    window_h = TOK_STAGE_H;
    memset(&class_, 0, sizeof class_);
    class_.proc = (WINDOW_PROC)RT_ENTRY(ridge_window);
    class_.instance = rt_instance;
    class_.name = L"RidgeLauncher";
    os.RegisterClassW(&class_);
    window = os.CreateWindowExW(0, class_.name, L"Ridge", style, x, y, window_w, window_h, NULL, NULL, rt_instance, NULL);
    log_line("window: screen %d x %d, window %P at (%d,%d) %d x %d", screen_w, screen_h, (uptr)window, x, y, window_w, window_h);
    if (!window) return 0;
    if (os.SetForegroundWindow) os.SetForegroundWindow(window);
    return 1;
}

/* Wait for the work to end while still answering the window's messages. */
static void wait_for_work(void)
{
    MSG message;
    while (job_running()) {
        watch_work();
        while (os.PeekMessageW && os.PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
            if (os.TranslateMessage) os.TranslateMessage(&message);
            if (os.DispatchMessageW) os.DispatchMessageW(&message);
        }
        /* Work that was asked to stop and has not done so in this time is waiting on the system
         * and may never come back. Leaving ends the program and that thread with it; what it has
         * written is on the stick, line by line. */
        if (work_given_up()) {
            log_line("the work did not stop within %u ms of being asked; leaving without it", STOP_WAIT_MS);
            break;
        }
        os_sleep(50);
    }
}

static void close_window(void)
{
    HANDLE w = window;
    window = NULL;
    if (w && os.DestroyWindow) os.DestroyWindow(w);
}

/* One at a time. A second start brings the first one's window forward and leaves. */
static int already_running(void)
{
    HANDLE window_there = os.FindWindowW ? os.FindWindowW(L"RidgeLauncher", NULL) : NULL;
    if (!mark_taken(L"RidgeLauncherRunning") && !window_there) return 0;
    if (window_there && os.SetForegroundWindow) os.SetForegroundWindow(window_there);
    log_line("already running; leaving");
    return 1;
}

/* The stick can ask for a copy by itself, with a file RIDGE\\auto.txt: start it if it does. */
static void obey_stick(void)
{
    if (!job_wanted_by_stick()) return;
    job_by_stick = 1; /* before the work starts, so that the work cannot end first and have it set after */
    if (job_start(JOB_COPY)) {
        log_line("the stick asks for a copy at once");
        ui_show(SCREEN_WORK);
    } else {
        job_by_stick = 0;
    }
}

/* Without a screen there is still the work the stick asked for: finish it, then leave. */
static int finish_without_screen(int code)
{
    wait_for_work();
    log_line("leaving without a screen, code %d", code);
    log_close();
    not_running();
    return code;
}

int app_main(void)
{
    i32 missing = os_init();
    MSG message;
    int running = 1, no_screen = 0, windowed, stick_asked;

#if RIDGE_GL_EMULATION
    gl_emulation_install();
#endif
    read_options();
    guarded = os_guard(not_running);
    windowed = option.show && !option.selftest && !option.job && !option.shot[0];
    /* One at a time. A second start, from a second touch, brings the first one forward if it has
     * a window, and leaves before it has written anything. */
    if (windowed && already_running()) return 4;
    paths_init(option.stick[0] ? option.stick : NULL);
    /* With the stick in, the log goes there from the first line. Without it nothing is written
     * yet: the log waits in memory until a piece of work gives it a place. */
    if (path_stick[0] && out_begin(1)) log_attach_file(out_create(L"ridge.log"));
    first_lines(missing);
    if (option.plan[0]) job_plan_file = option.plan;
    os_selfcheck_logged(300);

    if (option.selftest) {
        i32 failed;
        if (!path_out[0] && out_begin(0)) {
            log_attach_file(out_create(L"ridge.log"));
            log_line("output folder %w", path_out);
        }
        failed = selftest_run();
        log_close();
        return failed ? 1 : 0;
    }
    if (option.phone_code[0]) {
        i32 failed = phone_code_file(option.phone_code);
        log_close();
        return failed;
    }
    if (option.ring[0]) {
        i32 pictures = ring_files(option.ring, option.ring_at, option.ring_from - 1, option.ring_takes);
        log_close();
        return pictures < 0 ? 1 : 0;
    }
    if (option.job) {
        gfx_init(NULL, TOK_SCREEN_W, TOK_STAGE_H);
        text_init(option.built_in);
        if (option.stop_at) {
            /* The work on a thread of its own, and a stop asked for from this one. */
            if (job_start(option.job)) {
                while (job_running() && job.files + 1 < option.stop_at) os_sleep(1);
                job_stop();
                while (job_running()) os_sleep(5);
            }
        } else {
            job_run_here(option.job);
        }
        log_close();
        return job.state == JOB_DONE ? 0 : job.state == JOB_STOPPED ? 3 : 1;
    }
    if (option.shot[0]) {
        int ok = gfx_init(NULL, TOK_SCREEN_W, TOK_STAGE_H);
        if (!path_out[0] && out_begin(0)) {
            log_attach_file(out_create(L"ridge.log"));
            log_line("output folder %w", path_out);
        }
        text_init(option.built_in);
        ui_init(option.day);
        pretend();
        ui_show(option.screen);
        ui_draw();
        {
            /* Touches, played the way the window would deliver them: down, a frame, up, the work, a frame. */
            i32 i;
            for (i = 0; i < option.tap_count; i++) {
                ui_press(option.taps[i][0], option.taps[i][1]);
                ui_draw();
                ui_release(option.taps[i][2], option.taps[i][3]);
                while (job_running() && !option.fake) os_sleep(20); /* a made-up state never ends */
                ui_draw();
                log_line("after touch %d at (%d,%d): screen %d, close wanted %d, work kind %d state %d", i + 1,
                         option.taps[i][0], option.taps[i][1], ui_screen(), ui_wants_close(), job.kind, job.state);
            }
        }
        ok = ok && gfx_save_bmp(option.shot);
        log_line("picture %w: %s", option.shot, ok ? "saved" : "FAILED");
        log_close();
        return ok ? 0 : 1;
    }
    if (!option.show) {
        log_line("nothing to do: give --selftest, --job, --shot or --show");
        log_close();
        return 2;
    }

    ui_init(option.day);
    if (!open_window())
        no_screen = 2;
    else if (!gfx_init(window, window_w, window_h))
        no_screen = 3;
    if (no_screen)
        close_window(); /* a window that cannot be drawn in must not stay on the screen */
    else
        text_init(option.built_in);
    /* Only now, so that the report can say what the screen turned out to be. */
    stick_asked = path_stick[0] != 0;
    obey_stick();
    if (no_screen) return finish_without_screen(no_screen);

    last_touch = os_ticks();
    if (!option.idle_ms) option.idle_ms = IDLE_CLOSE_MS;
    while (running) {
        while (os.PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                running = 0;
                break;
            }
            if (os.TranslateMessage) os.TranslateMessage(&message);
            os.DispatchMessageW(&message);
        }
        if (!running) break;
        if (ui_wants_close()) {
            job_stop();
            break;
        }
        /* A stick that is put in after the start is asked once, like one that was there from the
         * start, as long as nothing has been done yet in this run. (The start screen looks for the
         * stick once a second.) */
        if (!stick_asked && path_stick[0]) {
            stick_asked = 1;
            if (job.state == JOB_IDLE) obey_stick();
        }
        watch_work();
        if (job_running() && !work_given_up()) {
            last_touch = os_ticks(); /* the clock starts again when the work ends, or is given up */
            touched_since_work = 0;
        } else {
            u32 limit = touched_since_work ? option.idle_ms : option.idle_ms * RESULT_STAYS;
            if (os_ticks() - last_touch >= limit) {
                log_line("closing: no touch and no work for %u ms", limit);
                break;
            }
        }
        if (ui_tick())
            ui_draw();
        else
            os_sleep(15);
    }

    /* The window is going away. Work the person started from the screen stops with it; a copy the
     * stick asked for goes on to its end, because that is what the file on the stick is for. */
    if (!job_by_stick) job_stop();
    wait_for_work(); /* let the work close its files */
    text_shutdown();
    gfx_shutdown();
    close_window();
    log_line("closed");
    log_close();
    not_running();
    return 0;
}
#endif
