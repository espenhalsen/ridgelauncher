/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The piece as it is built for the unit: its table, what the entries in entry_arm.S call, and the calls by address.
 * Nothing here is linked into the program itself: the piece is a small image of its own, which the program carries as bytes
 * and places in the car's phone program (app/build.py; src/second.c). It imports nothing and names no function of the system:
 * every address it calls is one our program wrote into its table from outside. */
#include "piece.h"

typedef __UINTPTR_TYPE__ puptr;

/* All nought until our program has filled it: with another first word than the mark, every entry passes on at once. */
PieceTable piece_table;

/* The entries in entry_arm.S go on into the car's own functions by these three places of the table. */
_Static_assert(__builtin_offsetof(PieceTable, original_property) == 0x18, "entry_arm.S reads the car's own function for a single value at 0x18");
_Static_assert(__builtin_offsetof(PieceTable, original_session) == 0x1C, "entry_arm.S reads the car's own function for a new session at 0x1C");
_Static_assert(__builtin_offsetof(PieceTable, original_setup) == 0x20, "entry_arm.S reads the car's own function for a set-up at 0x20");
_Static_assert(sizeof(puptr) == sizeof(pu32), "the piece for the unit is built for addresses of 32 bits");

void piece_property_c(pu32 entry_sp, pu32 key, pu32 returns_to)
{
    piece_on_property(&piece_table, entry_sp, key, returns_to);
}

void piece_session_c(pu32 server, pu32 session)
{
    piece_on_session(&piece_table, server, session);
}

void piece_setup_c(pu32 entry_sp, pu32 request, pu32 returns_to, pu32 session)
{
    piece_on_setup(&piece_table, entry_sp, request, returns_to, session);
}

pu32 piece_thread_c(pu32 parameter)
{
    (void)parameter;
    piece_reader(&piece_table);
    return 0;
}

/* A routine of the library, of the system or of the network, by its address. The library's own are ARM code, and the address
 * says so by its lowest bit; a routine that takes fewer than seven things leaves the rest alone. */
pu32 piece_call(pu32 routine, pu32 a, pu32 b, pu32 c, pu32 d, pu32 e, pu32 f, pu32 g)
{
    return ((pu32 (*)(pu32, pu32, pu32, pu32, pu32, pu32, pu32))(puptr)routine)(a, b, c, d, e, f, g);
}

pu64 piece_call_wide(pu32 routine, pu32 a, pu32 b, pu32 c)
{
    return ((pu64 (*)(pu32, pu32, pu32))(puptr)routine)(a, b, c);
}
