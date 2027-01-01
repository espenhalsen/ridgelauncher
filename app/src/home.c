/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* At home: what the program keeps for itself when it runs with no stick in the car (from version 0.10; the design is
 * docs/plans/2026-12-31-version-0.10-design.md, sections 3 and 4).
 *
 * Until version 0.10 a start without the stick did nothing and wrote nothing. From this version it does by itself what the
 * stick's plans told the versions before it to do, and small records in the program's data folder take the place of
 * the two things the stick was needed for: the driver's word, and the count of starts that went wrong.
 *
 *   THE SETTINGS (settings.txt and settings.2.txt): whether the phone's picture is to stand in full height, and whether the
 *   phone's map is to stand in the driver display. They are the driver's own word for what this program changes in the
 *   car's phone program (until this version: the stick's file RIDGE\write.txt). Two files that are not there, or of which
 *   neither can be read, mean both on: that is what the program is installed for.
 *
 *   THE LANGUAGE (language.txt and language.2.txt; from version 1.0): which of the languages the program carries the
 *   driver chose on the page. Without it the program speaks English.
 *
 *   THE RECORD OF STARTS (home.txt and home.2.txt): the guard against a start that takes the unit down again and again.
 *   A program that the car starts by itself at every drive must not be able to do that (test T-0006 showed what one such
 *   start looks like). The rule, as built:
 *
 *     - A RISKY MOMENT is the program's start by the car, and the moment a phone begins to connect while this program is
 *       about to change something for it. At each, the record is written: the unit's own start by the unit's clock, the
 *       unit's count of milliseconds, and "not yet lived through".
 *     - Sixty seconds later, with the program still alive, the record is written again: lived through.
 *     - A start that finds a record that was NOT lived through, written in an EARLIER stretch of the unit being up, counts
 *       one failed start: the unit went down within a minute of a risky moment.
 *     - Two failed starts in a row, and the program rests: it starts no working copy and touches nothing, and its page
 *       says so, with a button that sets the count to nought. Four, and a start the car makes by itself shows nothing at
 *       all; a start made by a touch of the tile still shows the page with its button.
 *     - AN END IN ORDER IS LIVED THROUGH: a start that leaves with the unit up and no working copy behind it says so on
 *       its way out, and so does a working copy that ends in order. (Left unsaid, the record stood "not lived through"
 *       until the unit went down hours later, and the next start counted a failed start that never was.)
 *     - A WORKING COPY THAT ENDS OUT OF ORDER (a fault of its own, or it never began) does not take the unit down, so no
 *       start would count it. It is counted once, whoever is there to see it: the copy itself says so as its last word
 *       when it ends on a fault ("gone 2": said, and not yet counted); the face that sees it go, or the next start in
 *       whichever stretch, counts it ("gone 1"). After two in a row the program rests, and one more working copy puts
 *       back what was changed and does nothing else (app.c).
 *     - THE COUNT IS FORGOTTEN BY THE START THAT FINDS THE STRETCH BEFORE IT CLEAN, AND BY NOTHING ELSE: its last risky
 *       moment lived through, and no working copy gone out of order in it. "Lived through" leaves the count as it is.
 *       This is the fifth form of the rule. Until it, "lived through" set a count under two to nought, a minute after
 *       every start: the count a drive's start had just taken over was forgotten a minute later, and a unit that went
 *       down at every drive when the phone was connected, later than that minute, was counted one each time and never
 *       two: the very thing this guard is for (the fifth reader of 2026-12-31, finding 1).
 *     - A record that cannot be read at one moment is never taken for "none": whoever is about to write it anew waits
 *       and asks again. A program that finds the record there and cannot read it, or cannot write it, at its start rests.
 *
 *   Why a minute after a risky moment and not the time between the last sign of life and the unit's next start, as this
 *   was first designed: the logs of tests T-0021 and T-0022 show the unit going down and coming up again within 62 seconds
 *   when the car is switched off and on (2026-12-30, 02:37:18 to 02:38:20). The time the unit is down cannot tell a fault
 *   from a short stop. What a fault of this program's would look like is a unit that goes down right after the program
 *   did something; a driver who switches the car off within a minute of switching it on, twice in a row, is the one case
 *   that is counted wrongly, and the page's button puts it right.
 *
 * Each record is kept in two files that are written in turn, each whole, with a count that goes up and a checksum at its
 * end: a writing that the unit's going down cuts short leaves the record before it standing. */
#include "jobs.h"

#define RECORD_CAP 256

/* ---- a record in two files, written in turn ---- */

static int digits(const char *text, i32 length, u32 *out)
{
    u32 v = 0;
    i32 i;
    if (length <= 0 || length > 10) return 0;
    for (i = 0; i < length; i++) {
        if (text[i] < '0' || text[i] > '9') return 0;
        v = v * 10 + (u32)(text[i] - '0');
    }
    *out = v;
    return 1;
}

/* The value of the line "KEY VALUE" in `n` bytes of text, as a number. 0 when there is no such line or it is no number. */
static int field(const char *text, i32 n, const char *key, u32 *out)
{
    i32 k = str_len(key), at = 0;
    while (at < n) {
        i32 end = at;
        while (end < n && text[end] != '\n') end++;
        if (end - at > k && memcmp(text + at, key, (uptr)k) == 0 && text[at + k] == ' ') return digits(text + at + k + 1, end - at - k - 1, out);
        at = end + 1;
    }
    return 0;
}

/* Is the text one whole record of that kind? The number of its bytes before the last line, or nought. */
static i32 whole(const char *text, i32 n, const char *head)
{
    i32 h = str_len(head), at, i;
    u32 sum = 0;
    if (n < h + 13 || memcmp(text, head, (uptr)h) != 0) return 0;
    at = n - 13; /* the last line: "end" and eight hex digits */
    if (text[n - 1] != '\n' || text[at - 1] != '\n' || memcmp(text + at, "end ", 4) != 0) return 0;
    for (i = 0; i < 8; i++) {
        char c = text[at + 4 + i];
        u32 d = c >= '0' && c <= '9' ? (u32)(c - '0') : c >= 'a' && c <= 'f' ? (u32)(c - 'a' + 10) : 99;
        if (d > 15) return 0;
        sum = sum << 4 | d;
    }
    return crc32_update(0, text, (uptr)at) == sum ? at : 0;
}

/* The newest whole one of the two files. `text` gets it, zero terminated; *count its count; *in which file held it.
 * The number of its bytes before the last line, or nought when neither file holds a whole record. */
static i32 pair_load(const wch *const names[2], const char *head, char *text, u32 *count, int *in)
{
    char one[2][RECORD_CAP]; /* the caller's own: the function that is told of a fault reads the record on whatever thread faulted,
                              * while the others go on (the fifth reader of 2026-12-31, finding 4) */
    i32 length[2] = { 0, 0 }, which, best = -1;
    u32 counts[2] = { 0, 0 };
    for (which = 0; which < 2; which++) {
        i32 n = data_load(names[which], one[which], RECORD_CAP);
        if (n <= 0 || n >= RECORD_CAP - 1) continue;
        length[which] = whole(one[which], n, head);
        if (length[which] && !field(one[which], length[which], "count", &counts[which])) length[which] = 0;
    }
    if (length[0] && (!length[1] || counts[0] > counts[1])) best = 0;
    else if (length[1]) best = 1;
    *in = best;
    *count = best < 0 ? 0 : counts[best];
    if (best < 0) return 0;
    memcpy(text, one[best], (uptr)length[best]);
    text[length[best]] = 0;
    return length[best];
}

/* One whole record into one file, with the count that is given: whole, pushed down to the storage. 1 when all of it went. */
static int pair_write(const wch *name, const char *head, u32 count, const char *body)
{
    char text[RECORD_CAP];
    i32 n;
    HANDLE file;
    n = fmt(text, (i32)sizeof text - 16, "%scount %u\n%s", head, count, body);
    n += fmt(text + n, (i32)sizeof text - n, "end %08x\n", crc32_update(0, text, (uptr)n));
    file = data_create(name);
    if (file == BAD_HANDLE) return 0;
    if (!file_write(file, text, (u32)n)) {
        file_close(file);
        return 0;
    }
    return out_close(file);
}

/* `body`: the record's lines after its count. Written into the file that does not hold the newest whole record, with that
 * record's count and one more. 1 when all of it went. */
static int pair_save_once(const wch *const names[2], const char *head, const char *body)
{
    char before[RECORD_CAP];
    u32 count = 0;
    int in = -1;
    pair_load(names, head, before, &count, &in);
    return pair_write(names[in == 0 ? 1 : 0], head, count + 1, body);
}

/* A file that cannot be made at one moment (the other copy of the program is writing its own word into the same one: a file
 * that is being written is not shared for writing) can be made the moment after: the whole of it is done anew, from the
 * reading of which file holds the newest record, four times at most (the second reader of 2026-12-31, finding C1). */
#define SAVE_TRIES 4
static int pair_save(const wch *const names[2], const char *head, const char *body)
{
    i32 tries;
    for (tries = 0; tries < SAVE_TRIES; tries++) {
        if (tries) os_sleep(40);
        if (pair_save_once(names, head, body)) return 1;
    }
    return 0;
}

/* ---- the settings ---- */

static const wch *const settings_files[2] = { L"settings.txt", L"settings.2.txt" };
static const char settings_head[] = "ridge settings 1\n";

int settings_read(Settings *out)
{
    char text[RECORD_CAP];
    u32 count, full = 1, map = 1, ended = 0;
    int in;
    i32 n = pair_load(settings_files, settings_head, text, &count, &in);
    out->full = out->map = 1;
    out->map_ended = 0;
    if (!n) return 0; /* none, or none that can be read: what the program is installed for */
    if (field(text, n, "full", &full)) out->full = full != 0;
    if (field(text, n, "map", &map)) out->map = map != 0;
    /* "ended 1" holds only beside a map that is off, and "ended 2" only beside one that is on (jobs.h). */
    if (field(text, n, "ended", &ended)) out->map_ended = ended == 1 && !out->map ? 1 : ended == 2 && out->map ? 2 : 0;
    return 1;
}

/* For the one who is about to write the settings anew from what they are (the page, at a switch the driver turned): a
 * moment at which files are there and neither can be read must not turn into "both on" and be written down as that. */
int settings_read_tried(Settings *out)
{
    i32 tries;
    for (tries = 0; tries < 3; tries++) {
        if (tries) os_sleep(30);
        if (settings_read(out)) return 1;
        if (!data_there(settings_files[0]) && !data_there(settings_files[1])) return 0; /* none was ever written */
    }
    return -1; /* there, and not to be read now: whoever asked writes nothing (the third reader of 2026-12-31, finding 3a) */
}

int settings_write(const Settings *in)
{
    char body[80];
    fmt(body, (i32)sizeof body, "full %u\nmap %u\nended %u\n", in->full ? 1u : 0u, in->map ? 1u : 0u,
        in->map_ended == 1 && !in->map ? 1u : in->map_ended == 2 && in->map ? 2u : 0u);
    return pair_save(settings_files, settings_head, body);
}

/* ---- the language (from version 1.0) ---- */

/* Which language the page and the tile speak: the two small letters of a language file (app/lang), as the driver chose
 * them on the page. A record of its own, and not a line of the settings: the settings are the driver's word for what is
 * changed in the car, and the working copy writes them too, from what it read a moment before (copy.c). Nothing that is
 * only words is put where writing it could ever cost a switch. Two files that are not there, or of which neither can be
 * read, or a record that names no language: the program speaks its first language (face.c). */
static const wch *const language_files[2] = { L"language.txt", L"language.2.txt" };
static const char language_head[] = "ridge language 1\n";

static int small_letter(char c)
{
    return c >= 'a' && c <= 'z';
}

/* out: the two letters and a nought, or a nought alone. 1 when a record was read that names two small letters; 0 when none
 * was ever written, or the newest whole one names none; -1 when files are there and neither can be read now. Files that
 * cannot be read at one moment are asked twice more: the other copy of the program never writes them, but the unit's own
 * storage may be busy. */
int language_read(char out[3])
{
    char text[RECORD_CAP];
    u32 count;
    int in;
    i32 tries, n = 0, at;
    out[0] = out[1] = out[2] = 0;
    for (tries = 0; tries < 3 && !n; tries++) {
        if (tries) os_sleep(30);
        n = pair_load(language_files, language_head, text, &count, &in);
        if (!n && !data_there(language_files[0]) && !data_there(language_files[1])) return 0; /* none was ever written */
    }
    if (!n) return -1; /* there, and not to be read now */
    for (at = 0; at < n;) {
        i32 end = at;
        while (end < n && text[end] != '\n') end++;
        if (end - at == 7 && memcmp(text + at, "lang ", 5) == 0 && small_letter(text[at + 5]) && small_letter(text[at + 6])) {
            out[0] = text[at + 5];
            out[1] = text[at + 6];
            return 1;
        }
        at = end + 1;
    }
    return 0;
}

/* 1 when it is written whole. Anything but two small letters is not written at all.
 *
 * Where the record is there and cannot be read at this moment, the choice is written all the same: into BOTH files, the
 * one after the other, with the counts 1 and 2, and asked of no reading. (Not as with the settings and the record of
 * starts, whose writers write nothing then: those two must never be written anew from a guess, and this one holds nothing
 * to guess. A file that was cut short at the very first writing would otherwise keep every later choice from being kept,
 * for good.) Both files then hold this choice, whatever either held and whatever can be read a moment later, so that no
 * older choice can be the newest at the next start. (The eighth reader of 2026-12-31, doubt 2.6: written once, by the
 * ordinary way, such a choice takes the lowest count, and an older one in the other file is the newest again. The ninth
 * reader, finding 3: written twice by the ordinary way, which asks at each writing which file is the newest, the second
 * writing undid the first where the reading failed, worked and failed again, and did nothing where it failed
 * throughout.) 1 only when both went: with one of them the older choice may still be the newest, and the log says that
 * the choice could not be written. */
int language_write(const char *id)
{
    char body[16], before[3];
    int first = 0, second = 0;
    i32 tries;
    if (!small_letter(id[0]) || !small_letter(id[1]) || id[2]) return 0;
    fmt(body, (i32)sizeof body, "lang %s\n", id);
    if (language_read(before) >= 0) return pair_save(language_files, language_head, body);
    for (tries = 0; tries < SAVE_TRIES && !(first && second); tries++) {
        if (tries) os_sleep(40);
        if (!first) first = pair_write(language_files[0], language_head, 1, body);
        if (!second) second = pair_write(language_files[1], language_head, 2, body);
    }
    return first && second;
}

/* ---- the record of starts ---- */

static const wch *const home_files[2] = { L"home.txt", L"home.2.txt" };
static const char home_head[] = "ridge home 1\n";

int home_record_read(HomeRecord *out)
{
    char text[RECORD_CAP];
    u32 count, safe = 0;
    int in;
    i32 n = pair_load(home_files, home_head, text, &count, &in);
    memset(out, 0, sizeof *out);
    if (!n) return 0;
    if (!field(text, n, "failed", &out->failed) || !field(text, n, "unit", &out->unit) || !field(text, n, "ticks", &out->ticks) ||
        !field(text, n, "safe", &safe))
        return 0;
    out->safe = safe != 0;
    if (!field(text, n, "gone", &out->gone) || out->gone > 2u) out->gone = 0;
    return 1;
}

/* Set by a working copy's last word (home_risk_now), before it reads the record: from then on every writing of the record
 * in this program says "gone 2". The function that is told of a fault runs on the thread that faulted while the others go
 * on, and a "risky moment" or "lived through" of the work thread that had read the record a moment before would otherwise
 * write its own, older "gone" over the word (the sixth reader of 2026-12-31, finding 5). */
static volatile i32 last_word_said;

static int record_put(const HomeRecord *in, int once)
{
    char body[96];
    u32 gone = last_word_said ? 2u : in->gone > 2u ? 0u : in->gone;
    int written;
    fmt(body, (i32)sizeof body, "failed %u\nunit %u\nticks %u\nsafe %u\ngone %u\n", in->failed, in->unit, in->ticks, in->safe ? 1u : 0u, gone);
    written = once ? pair_save_once(home_files, home_head, body) : pair_save(home_files, home_head, body);
    /* The word may have been said while this text was on its way to the file: a writing of the work thread that had made
     * its text before the fault came lands after the copy's last word, or over it, and says the older thing (the seventh
     * reader of 2026-12-31, doubt 2.1: the flag covered the two small reads, and not the making of the file, the write and
     * the pushing down to storage). So the flag is looked at once more when the write is done, and what was written
     * without the word is written again with it. (The copy's own one try is the other way round, and writes it already.) */
    if (!once && gone != 2u && last_word_said) {
        fmt(body, (i32)sizeof body, "failed %u\nunit %u\nticks %u\nsafe %u\ngone %u\n", in->failed, in->unit, in->ticks, in->safe ? 1u : 0u, 2u);
        written = pair_save(home_files, home_head, body);
    }
    return written;
}

int home_record_write(const HomeRecord *in)
{
    return record_put(in, 0);
}

/* When the unit itself began, by its own clock: nought when the clock cannot be asked or is not set. */
u32 home_unit_now(void)
{
    u32 clock = os_clock(), up = os_ticks() / 1000u;
    return clock > up ? clock - up : 0;
}

/* Has the unit been started anew since that record was written? Its count of milliseconds begins at nought with every
 * start, so a count that is lower than the record's says yes whatever the clock says; a count that is higher says nothing
 * (a later stretch can be longer), and then the unit's own start is asked, by the clock, where both have one. The clock
 * may be set a little while the unit is up: half a minute either way is the same start. */
int home_unit_anew(const HomeRecord *before, u32 unit_now, u32 ticks_now)
{
    if (ticks_now + 5000u < before->ticks) return 1;
    if (before->unit && unit_now) return unit_now > before->unit + 30u || before->unit > unit_now + 30u;
    return 0;
}

int home_judge(const HomeRecord *before, u32 unit_now, u32 ticks_now, HomeRecord *after)
{
    u32 failed = before ? before->failed : 0, gone = 0;
    if (before) {
        int anew = home_unit_anew(before, unit_now, ticks_now);
        if (before->gone == 2u) {
            /* A working copy's own last word, counted by nobody yet (no face was there to see it go, or the unit followed
             * it down): counted here, by a start in whichever stretch (the fifth reader of 2026-12-31, finding 2: a start
             * in the same stretch wrote its own moment over it). */
            if (failed < 1000u) failed++;
            gone = anew ? 0u : 1u;
        } else if (anew) {
            /* The stretch before this one. Not lived through: the unit went down within a minute of a risky moment, and
             * that is one more. Lived through, and no working copy gone out of order in it: a clean stretch, and a count
             * under two is forgotten. Lived through with a working copy counted in it: the count stands. */
            if (!before->safe) {
                if (failed < 1000u) failed++;
            } else if (!before->gone && failed < HOME_PAUSE_AT) {
                failed = 0;
            }
        } else {
            gone = before->gone; /* this same stretch: what it has seen stands */
        }
    }
    after->failed = failed;
    after->unit = unit_now;
    after->ticks = ticks_now;
    after->safe = 0;
    after->gone = gone;
    return failed >= HOME_NOTHING_AT ? HOME_NOTHING : failed >= HOME_PAUSE_AT ? HOME_PAUSED : HOME_GO;
}

/* The record for one who is about to write it anew from what it is: a moment at which its files are there and neither can
 * be read must not turn into "no failed starts" and be written down as that. 1: read; 0: none was ever written; -1: there,
 * and not to be read now. */
int home_record_read_tried(HomeRecord *r)
{
    i32 tries;
    for (tries = 0; tries < 3; tries++) {
        if (tries) os_sleep(30);
        if (home_record_read(r)) return 1;
        if (!data_there(home_files[0]) && !data_there(home_files[1])) {
            memset(r, 0, sizeof *r);
            return 0;
        }
    }
    return -1;
}

/* A risky moment begins now (the count of failed starts stays what the record says). 1 when the record says so: where it
 * cannot be read or written now, whoever asked asks again at its next look (the third reader of 2026-12-31, finding 3e). */
int home_risk(void)
{
    HomeRecord r;
    if (home_record_read_tried(&r) < 0) return 0;
    r.unit = home_unit_now();
    r.ticks = os_ticks();
    r.safe = 0;
    return home_record_write(&r);
}

/* The last word of a working copy that is ending on a fault of its own (app.c, leaving_after_fault): a risky moment begins
 * now. One try, and nothing in it waits. What that copy changed stands in the car's phone program with no keeper beside it;
 * and whoever comes next counts it once: the face, if one is there to see the copy gone (home_failed_now), or else the
 * start that finds this word in a later stretch of the unit being up. Without it a copy that faulted after its minute was
 * over, with no face alive or with the unit following it down, was counted by nobody (the fourth reader of 2026-12-31,
 * finding 6). */
void home_risk_now(void)
{
    HomeRecord r;
    last_word_said = 1;
    if (!home_record_read(&r)) return;
    r.unit = home_unit_now();
    r.ticks = os_ticks();
    r.safe = 0;
    r.gone = 2; /* said by the copy, and counted by nobody yet */
    record_put(&r, 1);
}

/* The last risky moment was lived through. The count is left as it is: it is forgotten by the start that finds this
 * stretch clean (home_judge), and a rest only by the driver's word. 1 when the record says so, or there is no record to
 * say it in; 0: asked again later. */
int home_safe(void)
{
    HomeRecord r;
    int had = home_record_read_tried(&r);
    if (had < 0) return 0;
    if (!had || r.safe) return 1;
    r.safe = 1;
    return home_record_write(&r);
}

/* The driver's word: the program is to start again. 1 when the record says so: a program that cannot write its record
 * of starts goes on resting (the second reader of 2026-12-31, finding B5). */
int home_again(void)
{
    HomeRecord r;
    memset(&r, 0, sizeof r);
    r.unit = home_unit_now();
    r.ticks = os_ticks();
    return home_record_write(&r);
}

/* A working copy without a stick ended out of order: by a fault of its own, or without having begun its work (the second
 * reader of 2026-12-31, finding B4). The unit did not go down, so no start would ever count it; it is counted here, as a
 * start that failed, by the face that saw it go.
 *
 * It is written as lived through, with "gone 1": the count is made, nothing is left for the next start to count once
 * more, and that start takes the count as it stands (home_judge), so a working copy that goes out of order in the drive
 * after as well makes two. Each of the earlier forms of these few lines was shown wrong by a reader. Written as lived
 * through with a start that set such a count to nought, a copy that faulted at every drive was never counted twice (the
 * third reader, finding 1). Written as not lived through, a face that the car ended inside the minute left it so for
 * good, and one working copy that went out of order rested the program at the next drive (the fourth reader, finding 1).
 *
 * How many in a row now; a record that cannot be read or written counts as the program resting. */
u32 home_failed_now(void)
{
    HomeRecord r;
    if (home_record_read_tried(&r) < 0) return HOME_PAUSE_AT;
    if (r.failed < 1000u) r.failed++;
    r.unit = home_unit_now();
    r.ticks = os_ticks();
    r.safe = 1;
    r.gone = 1;
    return home_record_write(&r) ? r.failed : HOME_PAUSE_AT;
}

/* Has a working copy said, as its last word, that it is ending on a fault, with nobody having counted it yet? */
int home_gone_said(void)
{
    HomeRecord r;
    return home_record_read_tried(&r) > 0 && r.gone == 2u;
}
