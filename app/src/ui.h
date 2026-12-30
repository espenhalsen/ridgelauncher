/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The screens. They follow the Ridgelauncher Design System; every colour,
 * size and distance comes from its tokens (tokens.h is made from them). */
#ifndef RIDGE_UI_H
#define RIDGE_UI_H

#include "text.h"

enum { SCREEN_HOME, SCREEN_WORK, SCREEN_ABOUT };

void ui_init(int day_theme);
void ui_show(int screen);
void ui_draw(void);              /* the whole frame, from gfx_begin to gfx_end */
void ui_press(i32 x, i32 y);
void ui_release(i32 x, i32 y);
int ui_tick(void);               /* 1 when the picture has to be drawn again */
int ui_wants_close(void);
void ui_invalidate(void);        /* something outside drew over the window */
int ui_screen(void);             /* which screen is showing */

#endif
