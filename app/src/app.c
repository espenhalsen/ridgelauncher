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
 *   no stick with a folder RIDGE      nothing at all; not a file is written anywhere
 *   RIDGE\auto.txt on the stick       the copy: RIDGE\plan.txt if there is one, or the built-in plan
 *   no such file                      the system report and the two long lists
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
    u32 target_moves;     /* for the tests of the copy that lets itself be changed: 1 its numbers, 2 its instruction, 3 both change by themselves */
    i32 job, screen, fake;
    u32 idle_ms, stop_at; /* stop_at is one more than the number given, so that 0 means "not given" */
    u32 hung_ms;          /* in place of HUNG_MS, for the tests */
    u32 longest_ms;       /* in place of LONGEST_MS, for the tests */
    u32 hold_longest_ms;  /* in place of HOLD_LONGEST_MS, for the tests */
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
 * without the stick it does nothing and writes nothing; work that is done is never done again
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
    kind = job_wanted_by_stick() ? JOB_COPY : JOB_REPORT;
    log_line("the stick asks for %s", kind == JOB_COPY ? "the copy" : "the report and the lists only: it has no RIDGE\\auto.txt");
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

static int start_second_copy(void)
{
    static wch arguments[PATH_CAP + 40];
    PROCESS_INFO made;
    int proof = copy_words[6] != 0 && copy_words[7] != 0;
    int target = proof && copy_words[9] == 't'; /* --work --target: the copy that lets itself be changed (change.inc) */
    if (!os.CreateProcessW || !path_self[0]) return 0;
    wstr_copy(arguments, countof(arguments), copy_words);
    wstr_cat(arguments, countof(arguments), rt_cmdline);
    memset(&made, 0, sizeof made);
    /* the line comes before the call */
    log_line(target ? "starting a copy of this program that is to be changed on purpose"
                    : proof ? "starting a copy of this program that faults on purpose" : "starting a second copy of this program");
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

static int guard_proof(void)
{
    static ThreadStart start;
    u32 began, code = 0xFFFFFFFFu;
    if (earlier.proven) return 1;
    if (!os.WaitForSingleObject || !os.GetExitCodeProcess || !os.CloseHandle) {
        log_line("the guard cannot be proven here: the system lacks a function to wait for a program with");
        return 0;
    }
    log_line("before the first face with this stick the guard is proven: a copy of this program is started that faults on purpose");
    leave_word(L"proving.txt", "a made fault began here\r\n");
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
        return 0;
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
            /* No stick: nothing is asked for, nothing is done, and nothing is written anywhere; but for the face
             * while a working copy lives through a phone session and says that one may be shown (session_face). */
            if (!session_face(missing)) stay();
            return 0;
        }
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
