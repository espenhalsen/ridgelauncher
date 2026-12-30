/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Text. The design system asks for the platform's own sans, so letters are
 * drawn by the system into a picture in memory, turned into a coverage mask
 * and painted by gfx. Finished masks are kept between frames. When the system
 * cannot do this, the built-in letters of font5x7.h are used instead. */
#include "text.h"
#include "tokens.h"
#include "font5x7.h"

#define MAX_CHARS 200
#define CACHE 96
#define PAD 2 /* empty columns on each side of a mask, for letters that reach outside their cell */

typedef struct {
    i16 size, line, weight, track; /* track in thousandths of the size */
    u8 upper;
} Style;

static const Style styles[TS_COUNT] = {
    {TOK_TYPE_DISPLAY_SIZE, TOK_TYPE_DISPLAY_LINE, TOK_TYPE_DISPLAY_WEIGHT, TOK_TYPE_DISPLAY_TRACK, 0},
    {TOK_TYPE_TITLE_SIZE, TOK_TYPE_TITLE_LINE, TOK_TYPE_TITLE_WEIGHT, TOK_TYPE_TITLE_TRACK, 0},
    {TOK_TYPE_HEADING_SIZE, TOK_TYPE_HEADING_LINE, TOK_TYPE_HEADING_WEIGHT, TOK_TYPE_HEADING_TRACK, 0},
    {TOK_TYPE_BODY_SIZE, TOK_TYPE_BODY_LINE, TOK_TYPE_BODY_WEIGHT, TOK_TYPE_BODY_TRACK, 0},
    {TOK_TYPE_SMALL_SIZE, TOK_TYPE_SMALL_LINE, TOK_TYPE_SMALL_WEIGHT, TOK_TYPE_SMALL_TRACK, 0},
    {TOK_TYPE_LABEL_SIZE, TOK_TYPE_LABEL_LINE, TOK_TYPE_LABEL_WEIGHT, TOK_TYPE_LABEL_TRACK, 1},
    {TOK_TYPE_READOUT_SIZE, TOK_TYPE_READOUT_LINE, TOK_TYPE_READOUT_WEIGHT, TOK_TYPE_READOUT_TRACK, 0},
    {TOK_TYPE_BODY_SIZE, TOK_TYPE_BODY_LINE, 700, 0, 0},
};

static HANDLE dc;
static HANDLE fonts[TS_COUNT];
static int system_text;
static char source[96] = "built-in letters";
static wch face_name[64];
static struct { u32 key; i32 mask; i16 w, h; u32 seen; } cache[CACHE];
static u32 frame_number = 1;
static u8 coverage[1024 * 128];

static i32 tracking(const Style *st)
{
    return (st->size * st->track) / 1000;
}

static i32 prepare(const wch *s, const Style *st, wch *out)
{
    i32 n = 0;
    while (s[n] && n < MAX_CHARS - 1) {
        out[n] = st->upper ? wch_upper(s[n]) : s[n];
        n++;
    }
    out[n] = 0;
    return n;
}

/* ---- letters drawn by the system ---- */

static int measure(const wch *t, i32 n, TextStyle style, i32 *advance, i32 *w, i32 *h)
{
    i32 extents[MAX_CHARS], i, total = 0, track = tracking(&styles[style]);
    SIZE size;
    size.cx = size.cy = 0;
    os.SelectObject(dc, fonts[style]);
    if (!os.GetTextExtentExPointW(dc, t, n, 0, NULL, extents, &size) || size.cy <= 0) return 0;
    for (i = 0; i < n; i++) {
        i32 a = extents[i] - (i ? extents[i - 1] : 0) + track;
        advance[i] = a < 0 ? 0 : a;
        total += advance[i];
    }
    total -= track; /* no space after the last letter */
    *w = total > 0 ? total : 1;
    *h = size.cy;
    return 1;
}

/* Fill `coverage` with the text. Returns 1 and the size of the mask. */
static int rasterise(const wch *t, i32 n, TextStyle style, i32 *out_w, i32 *out_h)
{
    i32 advance[MAX_CHARS], w, h, i;
    BITMAP_HEADER header;
    void *bits = NULL;
    HANDLE bitmap, before;
    if (!measure(t, n, style, advance, &w, &h)) return 0;
    w += 2 * PAD;
    if ((uptr)w * (uptr)h > sizeof coverage) return 0;
    memset(&header, 0, sizeof header);
    header.size = sizeof header;
    header.width = w;
    header.height = -h; /* rows from the top */
    header.planes = 1;
    header.bits = 32;
    bitmap = os.CreateDIBSection(dc, &header, 0, &bits, NULL, 0);
    if (!bitmap || !bits) return 0;
    before = os.SelectObject(dc, bitmap);
    memset(bits, 0, (uptr)w * (uptr)h * 4);
    os.SetBkMode(dc, 1);             /* leave the background alone */
    os.SetTextColor(dc, 0x00FFFFFF); /* white on black: any channel is the coverage */
    /* With no tracking the system places the letters itself, exactly as it measured them. */
    os.ExtTextOutW(dc, PAD, 0, 0, NULL, t, (u32)n, tracking(&styles[style]) ? advance : NULL);
    for (i = 0; i < w * h; i++) coverage[i] = (u8)(((const u32 *)bits)[i] >> 8);
    os.SelectObject(dc, before);
    os.DeleteObject(bitmap);
    *out_w = w;
    *out_h = h;
    return 1;
}

/* ---- built-in letters ---- */

static i32 dot(const Style *st)
{
    i32 s = (st->size + 5) / 10;
    return s < 1 ? 1 : s;
}

static const Glyph *glyph_for(wch c)
{
    i32 i;
    c = wch_upper(c);
    for (i = 0; i < countof(glyphs); i++)
        if (glyphs[i].ch == c) return &glyphs[i];
    return NULL;
}

static i32 built_in_width(i32 n, const Style *st)
{
    return n ? n * 6 * dot(st) - dot(st) + (n - 1) * tracking(st) : 0;
}

static i32 built_in_draw(const wch *t, i32 n, i32 x, i32 y, const Style *st, Color c)
{
    i32 d = dot(st), top = y + (st->line - 7 * d) / 2, start = x, i, row, col;
    for (i = 0; i < n; i++) {
        const Glyph *g = glyph_for(t[i]);
        if (g) {
            for (row = 0; row < 7; row++) {
                for (col = 0; col < 5; col++) {
                    i32 run = 0;
                    while (col + run < 5 && (g->rows[row] & (0x10 >> (col + run)))) run++;
                    if (run) {
                        gfx_fill(x + col * d, top + row * d, run * d, d, c);
                        col += run;
                    }
                }
            }
        }
        x += 6 * d + tracking(st);
    }
    return n ? x - start - d - tracking(st) : 0;
}

/* ---- the interface ---- */

void text_init(int built_in_only)
{
    i32 i, w = 0, h = 0, lit = 0;
    system_text = 0;
    face_name[0] = 0;
    fmt(source, (i32)sizeof source, "built-in letters");
    if (built_in_only) return;
    if (!(os.CreateCompatibleDC && os.CreateDIBSection && os.SelectObject && os.DeleteObject &&
          os.CreateFontIndirectW && os.SetTextColor && os.SetBkMode && os.ExtTextOutW && os.GetTextExtentExPointW)) {
        log_line("text: the system's text functions are not all there; using the built-in letters");
        return;
    }
    dc = os.CreateCompatibleDC(NULL);
    if (!dc) return;
    for (i = 0; i < TS_COUNT; i++) {
        LOG_FONT font;
        memset(&font, 0, sizeof font);
        font.height = -styles[i].size;
        font.weight = styles[i].weight;
        font.charset = 1;            /* whatever the system's default is */
        font.quality = 4;            /* smooth edges in grey, not coloured ones */
        font.pitch_and_family = 0x22; /* proportional, without serifs */
#if !RIDGE_CE
        wstr_copy(font.face, countof(font.face), L"Segoe UI");
#endif
        fonts[i] = os.CreateFontIndirectW(&font);
        if (!fonts[i]) return;
    }
    /* Trust the system only after it has put something on a test line. */
    if (!rasterise(L"Ridge", 5, TS_BODY, &w, &h)) return;
    for (i = 0; i < w * h; i++) lit += coverage[i] > 128;
    if (lit < 20) {
        log_line("text: the system drew nothing on the test line; using the built-in letters");
        return;
    }
    system_text = 1;
    os.SelectObject(dc, fonts[TS_BODY]);
    if (os.GetTextFaceW) os.GetTextFaceW(dc, countof(face_name), face_name);
    if (!face_name[0]) wstr_copy(face_name, countof(face_name), L"systemets");
    fmt(source, (i32)sizeof source, "system font \"%w\"", face_name);
    log_line("text: %s, test line %d x %d", source, w, h);
}

void text_shutdown(void)
{
    i32 i;
    for (i = 0; i < CACHE; i++)
        if (cache[i].mask) {
            gfx_mask_free(cache[i].mask);
            cache[i].mask = 0;
        }
    for (i = 0; i < TS_COUNT; i++)
        if (fonts[i] && os.DeleteObject) {
            os.DeleteObject(fonts[i]);
            fonts[i] = NULL;
        }
    if (dc && os.DeleteDC) os.DeleteDC(dc);
    dc = NULL;
    system_text = 0;
}

const char *text_source(void)
{
    return source;
}

const wch *text_face(void)
{
    return system_text ? face_name : L"";
}

i32 text_line(TextStyle style)
{
    return styles[style].line;
}

i32 text_width(const wch *s, TextStyle style)
{
    wch t[MAX_CHARS];
    i32 advance[MAX_CHARS], w, h, n = prepare(s, &styles[style], t);
    if (!n) return 0;
    if (system_text && measure(t, n, style, advance, &w, &h)) return w;
    return built_in_width(n, &styles[style]);
}

static u32 key_of(const wch *t, i32 n, TextStyle style)
{
    u32 k = 2166136261u ^ (u32)style;
    i32 i;
    for (i = 0; i < n; i++) k = (k ^ t[i]) * 16777619u;
    return k ? k : 1;
}

i32 text_draw(const wch *s, i32 x, i32 y, TextStyle style, Color c)
{
    const Style *st = &styles[style];
    wch t[MAX_CHARS];
    i32 n = prepare(s, st, t);
    if (!n) return 0;
    if (system_text) {
        u32 key = key_of(t, n, style);
        i32 i, slot = -1, oldest = 0, w, h;
        for (i = 0; i < CACHE; i++) {
            if (cache[i].mask && cache[i].key == key) {
                cache[i].seen = frame_number;
                gfx_mask_draw(cache[i].mask, x - PAD, y + (st->line - cache[i].h) / 2, c);
                return cache[i].w - 2 * PAD;
            }
        }
        for (i = 0; i < CACHE; i++) {
            if (!cache[i].mask) {
                slot = i;
                break;
            }
            if (cache[i].seen < cache[oldest].seen) oldest = i;
        }
        if (slot < 0) {
            gfx_mask_free(cache[oldest].mask);
            cache[oldest].mask = 0;
            slot = oldest;
        }
        if (rasterise(t, n, style, &w, &h)) {
            i32 mask = gfx_mask_create(w, h, coverage);
            if (mask) {
                cache[slot].key = key;
                cache[slot].mask = mask;
                cache[slot].w = (i16)w;
                cache[slot].h = (i16)h;
                cache[slot].seen = frame_number;
                gfx_mask_draw(mask, x - PAD, y + (st->line - h) / 2, c);
                return w - 2 * PAD;
            }
        }
    }
    return built_in_draw(t, n, x, y, st, c);
}

i32 text_draw_right(const wch *s, i32 right, i32 y, TextStyle style, Color c)
{
    return text_draw(s, right - text_width(s, style), y, style, c);
}

i32 text_wrapped(const wch *s, i32 x, i32 y, i32 max_width, i32 max_lines, TextStyle style, Color c, int draw)
{
    wch line[MAX_CHARS], attempt[MAX_CHARS], word[80];
    i32 lines = 0, step = styles[style].line;
    line[0] = 0;
    for (;;) {
        i32 n = 0;
        while (*s == ' ') s++;
        while (*s && *s != ' ' && n < countof(word) - 1) word[n++] = *s++;
        word[n] = 0;
        if (!n) break;
        wstr_copy(attempt, MAX_CHARS, line);
        if (line[0]) wstr_cat(attempt, MAX_CHARS, L" ");
        wstr_cat(attempt, MAX_CHARS, word);
        if (!line[0] || text_width(attempt, style) <= max_width) {
            wstr_copy(line, MAX_CHARS, attempt);
        } else {
            if (draw && lines < max_lines) text_draw(line, x, y + lines * step, style, c);
            lines++;
            wstr_copy(line, MAX_CHARS, word);
        }
    }
    if (line[0]) {
        if (draw && lines < max_lines) text_draw(line, x, y + lines * step, style, c);
        lines++;
    }
    return lines;
}

const wch *text_fit_tail(const wch *s, i32 max_width, TextStyle style, wch *out, i32 cap)
{
    i32 n = wstr_len(s), skip;
    wstr_copy(out, cap, s);
    if (text_width(out, style) <= max_width) return out;
    for (skip = 4; skip < n; skip += 4) {
        out[0] = 0x2026;
        wstr_copy(out + 1, cap - 1, s + skip);
        if (text_width(out, style) <= max_width) return out;
    }
    return out;
}

void text_frame_done(void)
{
    frame_number++;
}
