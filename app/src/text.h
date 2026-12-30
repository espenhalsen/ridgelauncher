/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Text in the styles of the design system. */
#ifndef RIDGE_TEXT_H
#define RIDGE_TEXT_H

#include "gfx.h"

/* The seven styles of the design system, and the body size in bold that its buttons use. */
typedef enum { TS_DISPLAY, TS_TITLE, TS_HEADING, TS_BODY, TS_SMALL, TS_LABEL, TS_READOUT, TS_BUTTON, TS_COUNT } TextStyle;

void text_init(int built_in_only);
void text_shutdown(void);
const char *text_source(void);                    /* which letters are in use, for the report */
const wch *text_face(void);                       /* the system font's name, or empty with the built-in letters */

i32 text_line(TextStyle style);                   /* height of a line in this style */
i32 text_width(const wch *s, TextStyle style);
/* y is the top of the line. Returns the width drawn. */
i32 text_draw(const wch *s, i32 x, i32 y, TextStyle style, Color c);
i32 text_draw_right(const wch *s, i32 right, i32 y, TextStyle style, Color c);
/* Breaks at spaces to fit max_width. Returns the number of lines drawn (or needed, when draw is 0). */
i32 text_wrapped(const wch *s, i32 x, i32 y, i32 max_width, i32 max_lines, TextStyle style, Color c, int draw);
/* Keeps the end of a long path readable: "…\folder\file". Returns out. */
const wch *text_fit_tail(const wch *s, i32 max_width, TextStyle style, wch *out, i32 cap);
void text_frame_done(void);                       /* lets unused letters be forgotten */

#endif
