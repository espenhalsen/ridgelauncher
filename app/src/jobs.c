/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Running a piece of work beside the screen, and keeping count of it. */
#include "jobs.h"

JobStatus job;
static u64 bytes_total;
const wch *job_plan_file; /* set by the PC build's --plan option */
const char *job_plan_text; /* set by whoever starts JOB_HOLD, for as long as that work runs */
int job_by_stick;         /* the work in progress was started by the stick's auto.txt, not by a touch */
static int folder_used;   /* a piece of work has already written to the output folder in use */
static int own_files_failed; /* a file the work writes about itself (report, lists, file list) is not whole */

static void changed(void)
{
    job.changed++;
    job.alive++;
}

void job_alive(void)
{
    job.alive++;
}

void job_note(const char *format, ...)
{
    char text[400];
    __builtin_va_list args;
    __builtin_va_start(args, format);
    fmt_v(text, (i32)sizeof text, format, args);
    __builtin_va_end(args);
    wide_from_utf8(job.note, countof(job.note), text);
    log_line("note: %s", text);
    changed();
}

void job_current(const wch *what)
{
    wstr_copy(job.current, PATH_CAP, what);
    changed();
}

void job_bytes(u32 n)
{
    bytes_total += n;
    job.kilobytes = (u32)(bytes_total >> 10);
    out_spent(n);
    job.alive++;
}

void job_item(int ok)
{
    if (ok)
        job.files++;
    else
        job.failed++;
    changed();
}

int job_should_stop(void)
{
    return job.stop != 0;
}

int job_running(void)
{
    return job.state == JOB_RUNNING;
}

void job_stop(void)
{
    if (job_running() && !job.stop) {
        job.stop_asked = os_ticks();
        job.stop = 1;
    }
}

void job_own_file_failed(const char *which)
{
    log_line("job: %s could not be written whole", which);
    own_files_failed = 1;
}

int job_wanted_by_stick(void)
{
    wch path[PATH_CAP];
    if (!path_stick[0]) return 0;
    path_join(path, PATH_CAP, path_stick, L"RIDGE\\auto.txt");
    return path_exists(path);
}

/* The stick holds RIDGE\unit.txt: the report of the unit and its lists are asked for in so many words (from version 1.0).
 * They hold the car's own identity: the registry and the tree of files of our own car have its VIN in them, and the tree
 * the phone's address as well. Until version 1.0 every stick with the folder RIDGE and no word for the copy got them, and
 * the install guide tells strangers to make exactly such a stick, to get the logs of their drives and send them on. */
int job_unit_wanted_by_stick(void)
{
    wch path[PATH_CAP];
    if (!path_stick[0]) return 0;
    path_join(path, PATH_CAP, path_stick, L"RIDGE\\unit.txt");
    return path_exists(path);
}

static i32 log_part = 1; /* how many files the log has had in the folder this run writes in */

/* The log lets go of its file at the first line that does not go through, and keeps what follows
 * in memory. If the folder is still there (the stick was gone for a moment, or one write failed)
 * the rest goes into a file of its own beside the first, so that the stick says how the run
 * ended and not only the screen. */
void job_log_goes_on(void)
{
    wch name[24];
    HANDLE file;
    if (log_has_file() || !path_out[0] || log_part >= 9 || !path_is_folder(path_out)) return;
    wfmt(name, countof(name), "ridge-%d.log", log_part + 1);
    file = out_create(name);
    if (file == BAD_HANDLE) return;
    log_part++;
    log_attach_file(file);
    log_line("job: the log goes on in this file; the one before it stopped taking lines");
}

/* The part of the work that needs a phone session: the plan in job_plan_text, into a folder of
 * its own in the hold. The log goes with it, into that folder: a line written to the stick during
 * such a session would be a line lost. */
static void hold_run_here(void)
{
    int copied = COPY_NOT_DONE, state = JOB_FAILED;
    log_keep_start();
    job.kind = JOB_HOLD;
    job.state = JOB_RUNNING;
    job.files = job.failed = job.kilobytes = 0;
    job.current[0] = 0;
    job.note[0] = 0;
    bytes_total = 0;
    own_files_failed = 0;
    copy_no_room = 0;
    copy_write_failed = 0;
    job.started = job.ended = os_ticks();
    changed();

    log_line("job: hold asked for; from here on the log is written in the program's own folder");
    log_close();
    log_part = 1;
    if (out_begin_hold()) {
        if (job_at_home) {
            /* A run without a stick (version 0.10): its folder says what it is, so that it can be removed when there are too
             * many of them (os.c, hold_trim), and its log takes no more than one run may write. */
            HANDLE word = out_create(HOME_MARKER);
            if (word != BAD_HANDLE) {
                file_write(word, "a run without a stick\r\n", 23);
                out_close(word);
            }
            log_bound(HOME_LOG_BYTES);
        }
        log_attach_file(out_create(L"ridge.log"));
    }
    folder_used = 1;
    log_line("job: hold started");
    if (!path_out[0]) {
        log_line("job: no folder could be made in the hold: %s",
                 out_no_room ? "the system does not say there is room, or the hold is as full as it may be" : "the program has no data folder");
    } else if (!job_plan_text || !job_plan_text[0]) {
        log_line("job: there is no plan for the hold");
    } else {
        log_line("output folder %w", path_out);
        log_line("job: that is the program's own folder");
        copied = copy_run(NULL);
        job_log_goes_on();
        if (job.stop || copied == COPY_CUT_SHORT || own_files_failed || copy_write_failed)
            state = JOB_STOPPED;
        else if (copied == COPY_COMPLETE)
            state = JOB_DONE;
    }
    job.current[0] = 0;
    job.ended = os_ticks();
    log_line("job: ended in state %d: %u written, %u failed, %u kB, %u s", state, job.files, job.failed, job.kilobytes,
             (job.ended - job.started) / 1000);
    job.state = state;
    changed();
}

/* What the hold holds, to the stick (hold.c). It writes to the stick and nowhere else, and it
 * removes from the unit only what it has read back from the stick and found the same. */
static void bring_run_here(void)
{
    int state = JOB_FAILED;
    job.kind = JOB_BRING;
    job.state = JOB_RUNNING;
    job.files = job.failed = job.kilobytes = 0;
    job.current[0] = 0;
    job.note[0] = 0;
    bytes_total = 0;
    own_files_failed = 0;
    job.started = job.ended = os_ticks();
    changed();

    log_line("job: bringing out asked for");
    paths_find_stick();
    if (!path_stick[0]) {
        log_line("job: bringing out refused, there is no stick");
    } else {
        /* The log first: the file it has may lie in the hold, and what lies there is about to be moved. */
        if (!out_on_stick() || !path_is_folder(path_out) || !log_has_file()) {
            log_close();
            log_part = 1;
            if (out_begin(1)) log_attach_file(out_create(L"ridge.log"));
        }
        folder_used = 1;
        log_line("job: bringing out started");
        if (!path_out[0] || !out_on_stick()) {
            log_line("job: no folder could be made on the stick");
        } else {
            log_line("output folder %w", path_out);
            state = hold_bring_out() && !own_files_failed && !job.stop ? JOB_DONE : JOB_STOPPED;
            job_log_goes_on();
        }
    }
    job.current[0] = 0;
    job.ended = os_ticks();
    log_line("job: ended in state %d: %u written, %u failed, %u kB, %u s", state, job.files, job.failed, job.kilobytes,
             (job.ended - job.started) / 1000);
    job.state = state;
    changed();
}

void job_run_here(i32 kind)
{
    int copied = COPY_COMPLETE, state = JOB_FAILED;
    if (kind == JOB_HOLD) {
        hold_run_here();
        return;
    }
    if (kind == JOB_BRING) {
        bring_run_here();
        return;
    }
    log_keep_start();
    job.kind = kind;
    job.state = JOB_RUNNING;
    job.files = job.failed = job.kilobytes = 0;
    job.current[0] = 0;
    job.note[0] = 0;
    bytes_total = 0;
    own_files_failed = 0;
    copy_no_room = 0;
    copy_write_failed = 0;
    job.started = job.ended = os_ticks();
    changed();

    /* One line before anything is decided. If the log's file went away with the stick, this is
     * where that shows, so that the test below does not keep a folder whose log is dead. */
    log_line("job: %s asked for", kind == JOB_COPY ? "copy" : "report");
    paths_find_stick();
    if ((kind == JOB_COPY || job_by_stick) && !path_stick[0]) {
        /* A copy goes to the stick and nowhere else. Without one nothing is made, not even a
         * folder or a log in the unit's own storage. */
        log_line("job: %s refused, there is no stick", kind == JOB_COPY ? "copy" : "report");
        job_note("Minnepinnen er ikke tilkoblet. Sett inn minnepinnen med mappen RIDGE og prøv igjen.");
    } else {
        /* Where this run writes is decided now, before its first line is logged, and not when
         * the program started: the stick may have come or gone since. Every run gets its own
         * folder and its own log. The one exception is the folder the program opened on the
         * stick when it started, if that stick is still there, its log is still being written,
         * and nothing has used the folder yet. */
        if (folder_used || !out_on_stick() || !path_is_folder(path_out) || !log_has_file()) {
            log_close();
            log_part = 1;
            /* Work that the stick asked for goes to the stick and nowhere else: if the stick went away
             * after it asked, nothing is made in the unit's own storage in its place. */
            if (out_begin(kind == JOB_COPY || job_by_stick)) log_attach_file(out_create(L"ridge.log"));
        }
        folder_used = 1;
        if (job_by_stick && path_out[0] && out_on_stick()) {
            /* The word that says a piece of work began in this folder. It is written here, when the
             * folder is settled, so that it and the word about the end lie in the same folder. */
            HANDLE word = out_create(L"work.txt");
            if (word != BAD_HANDLE) {
                file_write(word, "started\r\n", 9);
                out_close(word);
            }
        }
        log_line("job: %s started", kind == JOB_COPY ? "copy" : "report");
        if (path_out[0]) {
            log_line("output folder %w", path_out);
            log_line("job: that is %s", out_on_stick() ? "on the stick" : "the program's own folder");
        }
        /* Short: for as long as it runs, the unit's own programs get the processors only in turns. */
        os_selfcheck_logged(300);

        if (path_stick[0] && !path_out[0]) {
            /* The stick is there, but no folder could be made on it. */
            job_note("Kan ikke skrive til minnepinnen. Er den full eller skrivebeskyttet?");
        } else if (kind == JOB_COPY && !out_on_stick()) {
            job_note("Minnepinnen er ikke tilkoblet. Sett inn minnepinnen med mappen RIDGE og prøv igjen.");
        } else if (!path_out[0]) {
            /* In the unit's own storage nothing is made, not even a folder, unless the system says there is room. */
            job_note(out_no_room ? "For lite ledig plass i enheten. Sett inn minnepinnen med mappen RIDGE og prøv igjen."
                                 : "Kan ikke lagre: fant ingen mappe å skrive i.");
        } else {
            /* A copy writes the short report itself: first, or where its plan says. Then the two
             * long lists, unless the plan has placed them. */
            if (kind == JOB_COPY)
                copied = copy_run(job_plan_file);
            else
                report_write();
            if (copied == COPY_COMPLETE && !job.stop && !(kind == JOB_COPY && copy_wrote_lists)) report_write_lists();
            /* The list of windows belongs to a report. In a copy it is the plan that says whether it
             * is wanted, and where: the built-in plan has it last, and a plan file may leave it out. */
            if (kind == JOB_REPORT && !job.stop && !copy_careful) report_write_windows();
            job_log_goes_on();
            if (job.stop) {
                job_note(out_on_stick() ? "Stoppet. Det som rakk å bli skrevet, ligger på minnepinnen."
                                        : "Stoppet. Det som rakk å bli skrevet, ligger i appens egen mappe.");
                state = JOB_STOPPED;
            } else if (copied == COPY_CUT_SHORT) {
                state = JOB_STOPPED; /* the copy has already said why */
            } else if (copied == COPY_NOT_DONE) {
                state = JOB_FAILED;  /* and here too */
            } else if (own_files_failed || (kind == JOB_COPY && copy_write_failed)) {
                /* The work ran to its end, but one of its own files, or something it copied, is
                 * not whole: the stick is full, faulty or was taken out. That is not "done", and
                 * it is asked before "nothing was written", which would send the reader to a log
                 * that went the same way. */
                job_note(out_on_stick() ? "Ikke alt kunne skrives til minnepinnen. Det som ble skrevet, ligger der."
                                        : "Ikke alt kunne skrives. Det som ble skrevet, ligger i appens egen mappe.");
                state = JOB_STOPPED;
            } else if (job.files == 0) {
                job_note("Ingenting ble skrevet. Se ridge.log.");
            } else if (kind == JOB_COPY && copy_no_room) {
                job_note("Ferdig, men %u ting fikk ikke plass på minnepinnen. Lukk Ridge før du tar den ut.", copy_no_room);
                state = JOB_DONE;
            } else if (kind == JOB_COPY) {
                job_note("Ferdig. Lukk Ridge før du tar ut minnepinnen.");
                state = JOB_DONE;
            } else if (out_on_stick()) {
                job_note("Ferdig. Rapporten ligger på minnepinnen, i mappen RIDGE. Lukk Ridge før du tar den ut.");
                state = JOB_DONE;
            } else {
                job_note("Ferdig. Rapporten er lagret i appens egen mappe. Sett inn en minnepinne med mappen RIDGE for å få den med ut.");
                state = JOB_DONE;
            }
        }
    }
    if (os_selfcheck_wrong && state == JOB_DONE)
        job_note(kind == JOB_COPY ? "Ferdig, men egenkontrollen fant regnefeil. Kopien må kontrolleres mot files.tsv før den brukes."
                                  : "Ferdig, men egenkontrollen fant regnefeil. Rapporten kan inneholde feil.");
    job.current[0] = 0;
    job.ended = os_ticks();
    job_by_stick = 0;
    log_line("job: ended in state %d: %u written, %u failed, %u kB, %u s", state, job.files, job.failed, job.kilobytes,
             (job.ended - job.started) / 1000);
    /* Last of all: the other thread takes this as "the work is over" and may close the log. */
    job.state = state;
    changed();
}

static u32 worker(void *argument)
{
    job_run_here((i32)(iptr)argument);
    return 0;
}

int job_start(i32 kind)
{
    static ThreadStart start = {worker, NULL};
    if (job_running()) return 0;
    job.kind = kind;
    job.stop = 0;            /* here and not in the worker: a stop asked for right after the start must not be lost */
    job.state = JOB_RUNNING; /* at once, so that a second touch cannot start another */
    job.files = job.failed = job.kilobytes = 0; /* here as well as in the worker: whoever adds the parts up reads them right after this call */
    job.started = job.ended = os_ticks();
    start.argument = (void *)(iptr)kind;
    if (!os_thread(&start)) {
        job.state = JOB_FAILED;
        job_note("Kunne ikke starte arbeidet.");
        return 0;
    }
    return 1;
}
