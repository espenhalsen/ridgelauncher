/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The parts that call into a library of the car's for the first time: which of them a call is being made into, on which
 * thread, and which of them a fault is laid to. (What a mark is, and how it is written and read, is in os.c.)
 *
 * From version 0.9 a fault is laid to the part THE THREAD THAT FAULTED was inside, and to no part that another thread was
 * inside at that moment: the second picture's part runs on threads of its own beside the first picture's, and a fault in the
 * new part is not to take the first picture, which has driven for days, out of the next faces. Where the thread that faulted
 * was inside no part at all and the second picture's part is at work, the second picture's part is the one marked, alone:
 * blamed wrongly, it costs the driver display's picture for the rest of a plan; the first picture blamed wrongly costs the
 * full screen for as long. */
#include "os.h"

volatile u32 part_inside, part_open;
static volatile uptr part_stack[32]; /* for each bit of part_inside: an address on the stack of the thread that set it */

void part_enter(u32 part)
{
    u32 i;
    for (i = 0; i < 32; i++)
        if (part >> i & 1) part_stack[i] = (uptr)&i;
    __sync_fetch_and_or(&part_inside, part);
}

void part_leave(u32 part)
{
    __sync_fetch_and_and(&part_inside, ~part);
}

void part_opened(u32 part, int open)
{
    if (open) __sync_fetch_and_or(&part_open, part);
    else __sync_fetch_and_and(&part_open, ~part);
}

/* Do the two addresses lie on one thread's stack? The system is asked: each thread's stack is a stretch of memory set aside
 * by itself. 1: they do. 0: they do not. -1: the system could not say. */
static int one_stack(uptr a, uptr b)
{
    MEMORY_INFO first, second;
    if (!os.VirtualQueryEx || !a || !b) return -1;
    memset(&first, 0, sizeof first);
    memset(&second, 0, sizeof second);
    if (os.VirtualQueryEx(OWN_PROCESS, (const void *)a, &first, sizeof first) < sizeof first ||
        os.VirtualQueryEx(OWN_PROCESS, (const void *)b, &second, sizeof second) < sizeof second || !first.allocation_base || !second.allocation_base)
        return -1;
    return first.allocation_base == second.allocation_base;
}

/* Called on the thread that faulted, on its way out: the parts the fault is laid to. */
u32 part_blamed(void)
{
    const u32 seconds = PART_SECOND | PART_SECOND_OUT | PART_SECOND_SHOW;
    u32 inside = part_inside, open = part_open, mine = 0, i;
    for (i = 0; i < 32; i++)
        if ((inside >> i & 1) && one_stack((uptr)&i, part_stack[i]) == 1) mine |= 1u << i;
    if (mine) return mine;                           /* a call into these was being made on this very thread */
    if ((inside | open) & seconds) return seconds;   /* on no part's call, with the second picture's part at work: that one, alone */
    return inside ? inside : open;                   /* as before version 0.9 */
}
