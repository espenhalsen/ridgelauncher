/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The four memory routines a compiler expects to find. Plain byte loops:
 * the copies in this program are small or go through the operating system.
 * The one copy that is neither, a decoded picture out of the unit's decoder,
 * has a routine of its own below, which reads a word at a time. */
#include "base.h"

void *memset(void *dst, int value, uptr n)
{
    u8 *d = (u8 *)dst;
    while (n--) *d++ = (u8)value;
    return dst;
}

void *memcpy(void *dst, const void *src, uptr n)
{
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    while (n--) *d++ = *s++;
    return dst;
}

/* A copy for large pieces that may lie in memory the processor does not keep a copy of (the unit's decoder hands its pictures
 * back in such memory: test T-0018). Every read there is a turn on the memory's bus, so nothing is read a byte at a time that
 * can be read a word at a time: the source is read at addresses that are multiples of four, eight words in a row where there
 * are eight. The result is the same as memcpy's, for any two pieces that do not overlap. */
typedef u32 __attribute__((may_alias)) WordOfBytes;

#if RIDGE_HOSTED
/* In the builds for a PC: how many times the routine was about to read words at an address that is no multiple of four. A PC
 * does that without complaint and the unit need not, so no result on a PC would show it; the program's own check
 * (src/selftest.c) looks at this count instead. (Words are written only in the branch that has tested the target's address.) */
u32 mem_copy_words_astray;
#define WORDS_AT(p) (((uptr)(p) & 3u) ? (void)mem_copy_words_astray++ : (void)0)
#else
#define WORDS_AT(p) ((void)0)
#endif

void *mem_copy_words(void *dst, const void *src, uptr n)
{
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    while (n && ((uptr)s & 3u)) {
        *d++ = *s++;
        n--;
    }
    if (n >= 4) WORDS_AT(s);
    if (!((uptr)d & 3u)) {
        /* Both lie at a multiple of four now. */
        WordOfBytes *to = (WordOfBytes *)(void *)d;
        const WordOfBytes *from = (const WordOfBytes *)(const void *)s;
        while (n >= 32) {
            u32 a = from[0], b = from[1], c = from[2], e = from[3], f = from[4], g = from[5], h = from[6], i = from[7];
            to[0] = a;
            to[1] = b;
            to[2] = c;
            to[3] = e;
            to[4] = f;
            to[5] = g;
            to[6] = h;
            to[7] = i;
            from += 8;
            to += 8;
            n -= 32;
        }
        while (n >= 4) {
            *to++ = *from++;
            n -= 4;
        }
        d = (u8 *)to;
        s = (const u8 *)from;
    } else {
        /* Only the source does: it is read a word at a time all the same, and each word is put down as its four bytes (the
         * lowest first, as both the unit and a PC keep a word). */
        const WordOfBytes *from = (const WordOfBytes *)(const void *)s;
        while (n >= 4) {
            u32 word = *from++;
            d[0] = (u8)word;
            d[1] = (u8)(word >> 8);
            d[2] = (u8)(word >> 16);
            d[3] = (u8)(word >> 24);
            d += 4;
            n -= 4;
        }
        s = (const u8 *)from;
    }
    while (n--) *d++ = *s++;
    return dst;
}

void *memmove(void *dst, const void *src, uptr n)
{
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    if (d == s || n == 0) return dst;
    if (d < s) {
        while (n--) *d++ = *s++;
    } else {
        d += n;
        s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}

int memcmp(const void *a, const void *b, uptr n)
{
    const u8 *x = (const u8 *)a, *y = (const u8 *)b;
    for (; n; n--, x++, y++)
        if (*x != *y) return *x < *y ? -1 : 1;
    return 0;
}
