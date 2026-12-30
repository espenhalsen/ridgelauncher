/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Drawing. The design uses two things only: filled rectangles and text, and
 * text arrives here as a coverage mask that is painted in one colour. There
 * are two back ends behind this header: OpenGL ES on the unit (gfx_gles.c)
 * and a plain memory picture on the PC (gfx_soft.c). */
#ifndef RIDGE_GFX_H
#define RIDGE_GFX_H

#include "os.h"

typedef u32 Color; /* 0xRRGGBB */

int gfx_init(HANDLE window, i32 width, i32 height); /* 1 when drawing is possible */
void gfx_shutdown(void);
i32 gfx_width(void);
i32 gfx_height(void);
void gfx_describe(Writer *w);                       /* what the back end found, for the report */

void gfx_begin(Color clear);
void gfx_fill(i32 x, i32 y, i32 w, i32 h, Color c);
void gfx_end(void);                                 /* show the finished frame */

/* A mask is w x h bytes of coverage, 0 to 255, row by row from the top. */
i32 gfx_mask_create(i32 w, i32 h, const u8 *coverage); /* an id above 0, or 0 */
void gfx_mask_free(i32 id);
void gfx_mask_draw(i32 id, i32 x, i32 y, Color c);

#if RIDGE_HOSTED
int gfx_save_bmp(const wch *relative);              /* into the output folder */
#endif

#endif
