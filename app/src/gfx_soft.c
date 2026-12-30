/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Drawing on the PC: a picture in memory. It can be shown in a window and
 * saved as a file, which is how the screens are checked against the design. */
#include "gfx.h"

#define MASKS 256

static u32 *frame;
static i32 width, height;
static HANDLE target;
static struct { u8 *data; i32 w, h; } masks[MASKS];

int gfx_init(HANDLE window, i32 w, i32 h)
{
    width = w;
    height = h;
    target = window;
    frame = (u32 *)mem_get((uptr)w * (uptr)h * 4);
    return frame != NULL;
}

void gfx_shutdown(void)
{
    i32 i;
    for (i = 0; i < MASKS; i++) gfx_mask_free(i + 1);
    mem_drop(frame);
    frame = NULL;
}

i32 gfx_width(void) { return width; }
i32 gfx_height(void) { return height; }

void gfx_describe(Writer *w)
{
    writer_put(w, "back end: memory picture\r\nsurface: %d x %d\r\n", width, height);
}

void gfx_begin(Color clear)
{
    i32 i, n = width * height;
    if (!frame) return;
    for (i = 0; i < n; i++) frame[i] = clear;
}

void gfx_fill(i32 x, i32 y, i32 w, i32 h, Color c)
{
    i32 x1 = x + w, y1 = y + h, row, col;
    if (!frame) return;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > width) x1 = width;
    if (y1 > height) y1 = height;
    for (row = y; row < y1; row++)
        for (col = x; col < x1; col++) frame[row * width + col] = c;
}

i32 gfx_mask_create(i32 w, i32 h, const u8 *coverage)
{
    i32 i;
    if (w <= 0 || h <= 0) return 0;
    for (i = 0; i < MASKS && masks[i].data; i++) {}
    if (i == MASKS) return 0;
    masks[i].data = (u8 *)mem_get((uptr)w * (uptr)h);
    if (!masks[i].data) return 0;
    memcpy(masks[i].data, coverage, (uptr)w * (uptr)h);
    masks[i].w = w;
    masks[i].h = h;
    return i + 1;
}

void gfx_mask_free(i32 id)
{
    if (id < 1 || id > MASKS || !masks[id - 1].data) return;
    mem_drop(masks[id - 1].data);
    masks[id - 1].data = NULL;
}

static u32 mix(u32 over, u32 under, u32 a)
{
    return (over * a + under * (255 - a) + 127) / 255;
}

void gfx_mask_draw(i32 id, i32 x, i32 y, Color c)
{
    i32 row, col, w, h;
    const u8 *data;
    if (!frame || id < 1 || id > MASKS || !masks[id - 1].data) return;
    data = masks[id - 1].data;
    w = masks[id - 1].w;
    h = masks[id - 1].h;
    for (row = 0; row < h; row++) {
        i32 py = y + row;
        if (py < 0 || py >= height) continue;
        for (col = 0; col < w; col++) {
            i32 px = x + col;
            u32 a = data[row * w + col], under;
            if (px < 0 || px >= width || a == 0) continue;
            under = frame[py * width + px];
            frame[py * width + px] = (mix((c >> 16) & 255, (under >> 16) & 255, a) << 16) |
                                     (mix((c >> 8) & 255, (under >> 8) & 255, a) << 8) |
                                     mix(c & 255, under & 255, a);
        }
    }
}

void gfx_end(void)
{
    BITMAP_HEADER header;
    HANDLE dc;
    if (!frame || !target || !os.GetDC || !os.ReleaseDC || !os.SetDIBitsToDevice) return;
    memset(&header, 0, sizeof header);
    header.size = sizeof header;
    header.width = width;
    header.height = -height; /* rows from the top */
    header.planes = 1;
    header.bits = 32;
    dc = os.GetDC(target);
    os.SetDIBitsToDevice(dc, 0, 0, (u32)width, (u32)height, 0, 0, 0, (u32)height, frame, &header, 0);
    os.ReleaseDC(target, dc);
}

static void put32(u8 *p, u32 v)
{
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
    p[2] = (u8)(v >> 16);
    p[3] = (u8)(v >> 24);
}

int gfx_save_bmp(const wch *relative)
{
    u8 head[54];
    i32 row, col, stride = (width * 3 + 3) & ~3;
    u8 *line;
    HANDLE file;
    int ok = 1;
    if (!frame) return 0;
    file = out_create(relative);
    line = (u8 *)mem_get((uptr)stride);
    if (file == BAD_HANDLE || !line) {
        file_close(file);
        mem_drop(line);
        return 0;
    }
    memset(head, 0, sizeof head);
    head[0] = 'B';
    head[1] = 'M';
    put32(head + 2, 54 + (u32)(stride * height));
    put32(head + 10, 54);
    put32(head + 14, 40);
    put32(head + 18, (u32)width);
    put32(head + 22, (u32)height); /* rows from the bottom */
    head[26] = 1;
    head[28] = 24;
    put32(head + 34, (u32)(stride * height));
    ok &= file_write(file, head, 54);
    for (row = height - 1; row >= 0; row--) {
        for (col = 0; col < width; col++) {
            u32 c = frame[row * width + col];
            line[col * 3] = (u8)c;
            line[col * 3 + 1] = (u8)(c >> 8);
            line[col * 3 + 2] = (u8)(c >> 16);
        }
        ok &= file_write(file, line, (u32)stride);
    }
    file_close(file);
    mem_drop(line);
    return ok;
}
