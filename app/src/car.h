/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The records of the car's own libraries that this program reads or fills, as they lie in memory.
 * Our own declarations, written from what the unit's files show (docs/vehicle/app-platform.md).
 * Shared by the part of the program that calls those libraries (face.c) and by the made-up ones
 * of the tests (tests/standin.c). */
#ifndef RIDGE_CAR_H
#define RIDGE_CAR_H

#include "rt.h"

/* Qt's text: an object of one address, which leads to a head of four numbers and then the letters. */
typedef struct {
    i32 references, size;
    u32 room;
    iptr offset; /* from the head to the first letter */
} QtTextHead;
typedef struct { QtTextHead *d; } QtText;
typedef struct { u64 room[4]; } QtBox; /* an address, a value or a colour: none is larger than 16 bytes on the unit */

/* What the car's interface library gives when asked for the tile's layout: where the app may
 * draw, a second point, and the state the tile goes to. */
typedef struct { i32 x, y, w, h, x2, y2, state; } CarLayout;

/* What it takes for the tile's texts: the two lines the car shows on the tile, and the path of a
 * picture. A length counts the zero at the end. */
typedef struct {
    const char *main_text;
    i32 main_length;
    const char *sub_text;
    i32 sub_length;
    const char *picture;
    i32 picture_length;
    i32 slider;
    u32 content, playing, duration;
    u8 flag;
} CarTexts;

#if !RIDGE_HOSTED
_Static_assert(sizeof(QtTextHead) == 16 && __builtin_offsetof(QtTextHead, offset) == 12, "the head of a text in the car's Qt");
_Static_assert(sizeof(CarLayout) == 28, "the layout record of the car's interface library");
_Static_assert(sizeof(CarTexts) == 44 && __builtin_offsetof(CarTexts, flag) == 40, "the record of the tile's texts");
#endif

/* The states a tile can be in, by the car's own numbers. */
enum { TILE_UNKNOWN, TILE_MINIMISED, TILE_DEFAULT, TILE_MAXIMISED, TILE_FULL, TILE_PAGES, TILE_BACKGROUND, TILE_ENDING };

/* Which of the fifteen functions of the object handed to the car say that the tile's state will
 * change, and that it has. */
#define CAR_SLOT_WILL 6
#define CAR_SLOT_DID 7

#endif
