/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The screens of the first version: start, work in progress, and about.
 *
 * The picture is rebuilt from nothing every time it is drawn. While it is
 * built, each thing that can be touched leaves a rectangle and an action
 * behind; a touch is then just a search in that list. */
#include "ui.h"
#include "jobs.h"
#include "tokens.h"
#include "mark.h"

typedef struct {
    Color ground, surface, raised, line, line_strong, ink, ink_soft, ink_muted;
    Color inverse, on_inverse, signal, on_signal, signal_ink, ok, warn, alert;
} Theme;

static const Theme night = {
    TOK_NIGHT_GROUND, TOK_NIGHT_SURFACE, TOK_NIGHT_SURFACE_RAISED, TOK_NIGHT_LINE, TOK_NIGHT_LINE_STRONG,
    TOK_NIGHT_INK, TOK_NIGHT_INK_SOFT, TOK_NIGHT_INK_MUTED, TOK_NIGHT_INVERSE, TOK_NIGHT_ON_INVERSE,
    TOK_NIGHT_SIGNAL, TOK_NIGHT_ON_SIGNAL, TOK_NIGHT_SIGNAL_INK, TOK_NIGHT_OK, TOK_NIGHT_WARN, TOK_NIGHT_ALERT,
};
static const Theme day = {
    TOK_DAY_GROUND, TOK_DAY_SURFACE, TOK_DAY_SURFACE_RAISED, TOK_DAY_LINE, TOK_DAY_LINE_STRONG,
    TOK_DAY_INK, TOK_DAY_INK_SOFT, TOK_DAY_INK_MUTED, TOK_DAY_INVERSE, TOK_DAY_ON_INVERSE,
    TOK_DAY_SIGNAL, TOK_DAY_ON_SIGNAL, TOK_DAY_SIGNAL_INK, TOK_DAY_OK, TOK_DAY_WARN, TOK_DAY_ALERT,
};

enum { ACT_NONE, ACT_REPORT, ACT_COPY, ACT_ABOUT, ACT_CLOSE, ACT_BACK, ACT_STOP };
enum { TILE_PLAIN, TILE_LIVE, TILE_WAITING };

#define PAD TOK_SPACE_6        /* inside tiles and at the edge of the stage */
#define GAP TOK_SPACE_2        /* between tiles */
#define STAGE_W TOK_SCREEN_W
#define STAGE_H TOK_STAGE_H
#define TILE_H 200
#define ROW_H TOK_SPACE_16
#define MARK_BOX 14            /* the small square beside a state word */
/* How long a stop may take before the screen offers to close without waiting. Closing a large
 * file on a slow stick takes time, and the offer appears where Avbryt was: it must not come while
 * a second, impatient touch on Avbryt is still likely. */
#define STUCK_MS 20000u

static const Theme *th = &night;
static int screen = SCREEN_HOME;
static int close_wanted;
static struct { i16 x, y, w, h; i32 action; } hits[16];
static i32 hit_count, pressed;
static u32 drawn_at, stick_checked_at, seen_change = 0xFFFFFFFFu;
static int dirty = 1, stick_shown = -1;

/* ---- pieces ---- */

static void outline(i32 x, i32 y, i32 w, i32 h, i32 t, Color c)
{
    gfx_fill(x, y, w, t, c);
    gfx_fill(x, y + h - t, w, t, c);
    gfx_fill(x, y + t, t, h - 2 * t, c);
    gfx_fill(x + w - t, y + t, t, h - 2 * t, c);
}

static void dashes(i32 x, i32 y, i32 w, i32 h, i32 t, Color c)
{
    const i32 on = 10, step = 16;
    i32 i;
    for (i = 0; i < w; i += step) {
        i32 len = i + on > w ? w - i : on;
        gfx_fill(x + i, y, len, t, c);
        gfx_fill(x + i, y + h - t, len, t, c);
    }
    for (i = 0; i < h; i += step) {
        i32 len = i + on > h ? h - i : on;
        gfx_fill(x, y + i, t, len, c);
        gfx_fill(x + w - t, y + i, t, len, c);
    }
}

/* The mark, from the rectangles of design/brand/render_mark.py. */
static void logo(i32 x, i32 y, i32 size, Color c)
{
    i32 i;
    for (i = 0; i < countof(mark_rects); i++) {
        i32 l = (mark_rects[i][0] * size + MARK_SIDE / 2) / MARK_SIDE;
        i32 t = (mark_rects[i][1] * size + MARK_SIDE / 2) / MARK_SIDE;
        i32 r = (mark_rects[i][2] * size + MARK_SIDE / 2) / MARK_SIDE;
        i32 b = (mark_rects[i][3] * size + MARK_SIDE / 2) / MARK_SIDE;
        gfx_fill(x + l, y + t, r - l, b - t, c);
    }
}

/* A state word with its square: filled when the state is known, hollow when not. */
static i32 state_width(const wch *word)
{
    return MARK_BOX + TOK_SPACE_3 + text_width(word, TS_LABEL);
}

static void state(const wch *word, i32 x, i32 y, Color c, int filled)
{
    i32 top = y + (text_line(TS_LABEL) - MARK_BOX) / 2;
    if (filled)
        gfx_fill(x, top, MARK_BOX, MARK_BOX, c);
    else
        outline(x, top, MARK_BOX, MARK_BOX, TOK_BORDER_STRONG, c);
    text_draw(word, x + MARK_BOX + TOK_SPACE_3, y, TS_LABEL, c);
}

static void touchable(i32 x, i32 y, i32 w, i32 h, i32 action)
{
    if (hit_count >= countof(hits)) return;
    hits[hit_count].x = (i16)x;
    hits[hit_count].y = (i16)y;
    hits[hit_count].w = (i16)w;
    hits[hit_count].h = (i16)h;
    hits[hit_count].action = action;
    hit_count++;
}

static void tile(i32 x, i32 y, i32 w, int kind, const wch *eyebrow, Color eyebrow_color, int eyebrow_filled,
                 const wch *title, const wch *text, i32 action)
{
    Color title_color = th->ink, text_color = th->ink_soft;
    i32 inner = w - 2 * PAD, lines, top;
    if (kind == TILE_LIVE) {
        gfx_fill(x, y, w, TILE_H, th->signal);
        title_color = text_color = eyebrow_color = th->on_signal;
        eyebrow_filled = 1;
    } else if (kind == TILE_WAITING) {
        dashes(x, y, w, TILE_H, TOK_BORDER_STRONG, th->line_strong);
        title_color = th->ink_muted;
    } else {
        gfx_fill(x, y, w, TILE_H, pressed == action ? th->raised : th->surface);
        outline(x, y, w, TILE_H, TOK_BORDER_WIDTH, th->line_strong);
    }
    state(eyebrow, x + PAD, y + PAD, eyebrow_color, eyebrow_filled);
    lines = text_wrapped(text, 0, 0, inner, 2, TS_SMALL, 0, 0);
    if (lines > 2) lines = 2;
    top = y + TILE_H - PAD - lines * text_line(TS_SMALL) - text_line(TS_HEADING);
    text_draw(title, x + PAD, top, TS_HEADING, title_color);
    text_wrapped(text, x + PAD, top + text_line(TS_HEADING), inner, 2, TS_SMALL, text_color, 1);
    if (kind != TILE_WAITING && action) touchable(x, y, w, TILE_H, action);
}

static void button(i32 x, i32 y, i32 w, const wch *word, int primary, i32 action)
{
    i32 h = TOK_TOUCH_MIN;
    Color fill = primary ? th->inverse : (pressed == action ? th->raised : th->ground);
    Color ink = primary ? th->on_inverse : th->ink;
    gfx_fill(x, y, w, h, fill);
    outline(x, y, w, h, TOK_BORDER_WIDTH, primary ? th->inverse : th->line_strong);
    text_draw(word, x + (w - text_width(word, TS_BUTTON)) / 2, y + (h - text_line(TS_BUTTON)) / 2, TS_BUTTON, ink);
    touchable(x, y, w, h, action);
}

/* A block of rows, each a term on the left and its value on the right. */
static void readouts(i32 x, i32 y, i32 w, const wch *const *terms, const wch *const *values, i32 n)
{
    i32 i;
    gfx_fill(x, y, w, n * ROW_H, th->surface);
    for (i = 0; i < n; i++) {
        i32 top = y + i * ROW_H;
        if (i) gfx_fill(x + 1, top, w - 2, TOK_BORDER_WIDTH, th->line);
        text_draw(terms[i], x + PAD, top + (ROW_H - text_line(TS_LABEL)) / 2, TS_LABEL, th->ink_muted);
        text_draw_right(values[i], x + w - PAD, top + (ROW_H - text_line(TS_READOUT)) / 2, TS_READOUT, th->ink);
    }
    outline(x, y, w, n * ROW_H, TOK_BORDER_WIDTH, th->line_strong);
}

/* ---- screens ---- */

static void job_tile(i32 x, i32 y, i32 w, i32 kind, const wch *title, const wch *text, i32 action)
{
    if (job.kind == kind && job.state == JOB_RUNNING)
        tile(x, y, w, TILE_LIVE, L"Kjører", 0, 1, title, text, action);
    else if (job.kind == kind && job.state == JOB_DONE)
        tile(x, y, w, TILE_PLAIN, L"Ferdig", th->ok, 1, title, text, action);
    else if (job.kind == kind && job.state == JOB_FAILED)
        tile(x, y, w, TILE_PLAIN, L"Feil", th->alert, 1, title, text, action);
    else if (job.kind == kind && job.state == JOB_STOPPED)
        tile(x, y, w, TILE_PLAIN, L"Stoppet", th->warn, 1, title, text, action);
    else
        tile(x, y, w, TILE_PLAIN, L"Verktøy", th->ink_muted, 0, title, text, action);
}

static void draw_home(void)
{
    const i32 head = 99, mark = 88;
    i32 w = (STAGE_W - 2 * PAD - GAP) / 2, left = PAD, right = PAD + w + GAP;
    i32 top = PAD + head + PAD, step = TILE_H + GAP;
    int stick = path_stick[0] != 0;
    const wch *stick_word = stick ? L"Minnepinne tilkoblet" : L"Minnepinne ikke tilkoblet";

    logo(PAD, PAD + (head - mark) / 2, mark, th->ink);
    text_draw(L"Ridgelauncher", PAD + mark + 20, PAD + 4, TS_LABEL, th->ink_muted);
    text_draw(L"Ridge", PAD + mark + 20, PAD + 4 + text_line(TS_LABEL) + TOK_SPACE_1, TS_DISPLAY, th->ink);
    state(stick_word, STAGE_W - PAD - state_width(stick_word), PAD + head - text_line(TS_LABEL) - TOK_SPACE_2,
          stick ? th->ok : th->ink_muted, stick);

    tile(left, top, w, TILE_WAITING, L"Venter", th->ink_muted, 0, L"Fullskjerm",
         L"Kommer etter analysen.", ACT_NONE);
    tile(right, top, w, TILE_WAITING, L"Venter", th->ink_muted, 0, L"Kart bak rattet",
         L"Kommer etter fullskjerm.", ACT_NONE);
    job_tile(left, top + step, w, JOB_REPORT, L"Systemrapport", L"Les ut hva enheten kjører.", ACT_REPORT);
    if (stick || (job.kind == JOB_COPY && job.state != JOB_IDLE))
        job_tile(right, top + step, w, JOB_COPY, L"Kopier programvare",
                 L"Kopier til minnepinnen.", ACT_COPY);
    else
        tile(right, top + step, w, TILE_WAITING, L"Ikke tilkoblet", th->ink_muted, 0, L"Kopier programvare",
             L"Sett inn minnepinnen.", ACT_NONE);
    tile(left, top + 2 * step, w, TILE_PLAIN, L"Informasjon", th->ink_muted, 0, L"Om Ridge",
         L"Versjon og utvikler.", ACT_ABOUT);
    tile(right, top + 2 * step, w, TILE_PLAIN, L"Avslutt", th->ink_muted, 0, L"Lukk",
         L"Tilbake til bilens skjerm.", ACT_CLOSE);
}

static void draw_work(void)
{
    static const wch *const terms[4] = {L"Filer", L"Skrevet", L"Feil", L"Tid"};
    wch files[24], written[24], failed[24], clock[24], tail[PATH_CAP];
    const wch *values[4];
    u32 end = job.state == JOB_RUNNING ? os_ticks() : job.ended, seconds = (end - job.started) / 1000;
    i32 w = STAGE_W - 2 * PAD, y = PAD;
    /* A stop was asked for and the work has not ended: it may be waiting on the system for good. */
    int stuck = job.state == JOB_RUNNING && job.stop && os_ticks() - job.stop_asked >= STUCK_MS;
    const wch *title = job.kind == JOB_COPY ? L"Kopier programvare" : L"Systemrapport";

    text_draw(title, PAD, y, TS_TITLE, th->ink);
    y += text_line(TS_TITLE) + TOK_SPACE_3;
    if (job.state == JOB_RUNNING)
        state(L"Kjører", PAD, y, th->signal_ink, 1);
    else if (job.state == JOB_DONE)
        state(L"Ferdig", PAD, y, th->ok, 1);
    else if (job.state == JOB_STOPPED)
        state(L"Stoppet", PAD, y, th->warn, 1);
    else if (job.state == JOB_FAILED)
        state(L"Feil", PAD, y, th->alert, 1);
    else
        state(L"Venter", PAD, y, th->ink_muted, 0);
    y += text_line(TS_LABEL) + PAD;

    wfmt(files, countof(files), "%u", job.files);
    if (job.kilobytes < 10240)
        wfmt(written, countof(written), "%u kB", job.kilobytes);
    else
        wfmt(written, countof(written), "%u MB", job.kilobytes / 1024);
    wfmt(failed, countof(failed), "%u", job.failed);
    wfmt(clock, countof(clock), "%u:%02u", seconds / 60, seconds % 60);
    values[0] = files;
    values[1] = written;
    values[2] = failed;
    values[3] = clock;
    readouts(PAD, y, w, terms, values, 4);
    y += 4 * ROW_H + PAD;

    if (job.state == JOB_RUNNING && job.current[0]) {
        text_draw(L"Arbeider med", PAD, y, TS_LABEL, th->ink_muted);
        text_draw(text_fit_tail(job.current, w, TS_SMALL, tail, PATH_CAP), PAD, y + text_line(TS_LABEL) + TOK_SPACE_1,
                  TS_SMALL, th->ink_soft);
    }
    y += text_line(TS_LABEL) + TOK_SPACE_1 + text_line(TS_SMALL) + PAD;
    if (job.state == JOB_RUNNING && job.stop) {
        /* Drawn here and not written into the work's own sentence, which belongs to the other thread. */
        text_wrapped(stuck ? L"Arbeidet svarer ikke. Du kan lukke Ridge uten å vente; det som er skrevet, blir liggende."
                           : L"Stopper så snart det som pågår, er skrevet.",
                     PAD, y, w, 4, TS_BODY, th->ink, 1);
    } else if (job.note[0]) {
        text_wrapped(job.note, PAD, y, w, 4, TS_BODY, th->ink, 1);
    }

    if (job.state == JOB_RUNNING && stuck)
        button(PAD, STAGE_H - PAD - TOK_TOUCH_MIN, w, L"Lukk", 0, ACT_CLOSE);
    else if (job.state == JOB_RUNNING)
        button(PAD, STAGE_H - PAD - TOK_TOUCH_MIN, w, L"Avbryt", 0, ACT_STOP);
    else
        button(PAD, STAGE_H - PAD - TOK_TOUCH_MIN, w, L"Tilbake", 1, ACT_BACK);
}

static void draw_about(void)
{
    static const wch *const terms[4] = {L"Navn", L"Utvikler", L"Versjon", L"Lisens"};
    static const wch *const values[4] = {L"Ridgelauncher", L"Halsen Utvikling", RIDGE_VERSION_W, L"GPL-3.0"};
    const i32 lockup = 120, mark = 72;
    wch detail[160];
    i32 w = STAGE_W - 2 * PAD, y = PAD, notice_h;

    text_draw(L"Om Ridge", PAD, y, TS_TITLE, th->ink);
    y += text_line(TS_TITLE) + PAD - TOK_SPACE_1;

    gfx_fill(PAD, y, w, lockup, th->surface);
    outline(PAD, y, w, lockup, TOK_BORDER_WIDTH, th->line_strong);
    logo(PAD + PAD, y + (lockup - mark) / 2, mark, th->ink);
    text_draw(L"Ridgelauncher", PAD + PAD + mark + PAD, y + PAD + 4, TS_HEADING, th->ink);
    text_draw(L"Utviklet av Halsen Utvikling.", PAD + PAD + mark + PAD, y + PAD + 4 + text_line(TS_HEADING), TS_SMALL, th->ink_soft);
    y += lockup + TOK_SPACE_4;

    readouts(PAD, y, w, terms, values, 4);
    y += 4 * ROW_H + TOK_SPACE_4;

    notice_h = PAD + text_line(TS_LABEL) + TOK_SPACE_2 + 2 * text_line(TS_BODY) + PAD;
    gfx_fill(PAD, y, w, notice_h, th->surface);
    outline(PAD, y, w, notice_h, TOK_BORDER_WIDTH, th->line_strong);
    text_draw(L"Uavhengig", PAD + PAD, y + PAD, TS_LABEL, th->ink_muted);
    text_wrapped(L"Ridge er ikke laget av bilprodusenten eller telefonprodusenten, og er ikke tilknyttet dem.",
                 PAD + PAD, y + PAD + text_line(TS_LABEL) + TOK_SPACE_2, w - 2 * PAD, 2, TS_BODY, th->ink_soft, 1);
    y += notice_h + TOK_SPACE_3;

    if (text_face()[0])
        wfmt(detail, countof(detail), "Skrift: %w. Tegneflate: %d × %d.", text_face(), gfx_width(), gfx_height());
    else
        wfmt(detail, countof(detail), "Skrift: innebygd. Tegneflate: %d × %d.", gfx_width(), gfx_height());
    text_draw(detail, PAD, y, TS_SMALL, th->ink_muted);

    button(PAD, STAGE_H - PAD - TOK_TOUCH_MIN, w, L"Tilbake", 1, ACT_BACK);
}

/* ---- the interface ---- */

void ui_init(int day_theme)
{
    th = day_theme ? &day : &night;
    screen = SCREEN_HOME;
    dirty = 1;
}

void ui_show(int which)
{
    screen = which;
    pressed = ACT_NONE;
    hit_count = 0; /* what could be touched on the old screen is gone; the next frame says what can be now */
    dirty = 1;
}

void ui_draw(void)
{
    hit_count = 0;
    gfx_begin(th->ground);
    if (screen == SCREEN_WORK)
        draw_work();
    else if (screen == SCREEN_ABOUT)
        draw_about();
    else
        draw_home();
    gfx_end();
    text_frame_done();
    dirty = 0;
    drawn_at = os_ticks();
    seen_change = job.changed;
    stick_shown = path_stick[0] != 0;
}

static i32 action_at(i32 x, i32 y)
{
    i32 i;
    for (i = 0; i < hit_count; i++)
        if (x >= hits[i].x && x < hits[i].x + hits[i].w && y >= hits[i].y && y < hits[i].y + hits[i].h)
            return hits[i].action;
    return ACT_NONE;
}

void ui_press(i32 x, i32 y)
{
    if (close_wanted) return; /* closing: nothing more is acted on */
    pressed = action_at(x, y);
    if (pressed) dirty = 1;
}

void ui_release(i32 x, i32 y)
{
    i32 action = close_wanted ? ACT_NONE : action_at(x, y);
    if (action != pressed) action = ACT_NONE;
    pressed = ACT_NONE;
    dirty = 1;
    switch (action) {
    case ACT_REPORT:
    case ACT_COPY: {
        i32 kind = action == ACT_COPY ? JOB_COPY : JOB_REPORT;
        if (!job_running()) job_start(kind);
        if (job.kind == kind) ui_show(SCREEN_WORK);
        break;
    }
    case ACT_ABOUT:
        ui_show(SCREEN_ABOUT);
        break;
    case ACT_BACK:
        ui_show(SCREEN_HOME);
        break;
    case ACT_STOP:
        job_stop();
        break;
    case ACT_CLOSE:
        close_wanted = 1;
        break;
    default:
        break;
    }
}

int ui_tick(void)
{
    u32 now = os_ticks();
    /* While work runs every copied file changes the numbers: draw at most four times a second.
     * The end of the work is shown at once. */
    if (job.changed != seen_change && (job.state != JOB_RUNNING || now - drawn_at >= 250)) dirty = 1;
    if (job.state == JOB_RUNNING && now - drawn_at >= 500) dirty = 1;      /* the clock */
    if (screen == SCREEN_HOME && !job_running() && now - stick_checked_at >= 1000) { /* never while the work uses the paths */
        stick_checked_at = now;
        paths_find_stick();
        if ((path_stick[0] != 0) != stick_shown) dirty = 1;
    }
    if (now - drawn_at >= 3000) dirty = 1;      /* in case something else drew over the window */
    return dirty;
}

int ui_wants_close(void)
{
    return close_wanted;
}

void ui_invalidate(void)
{
    dirty = 1;
}

int ui_screen(void)
{
    return screen;
}
