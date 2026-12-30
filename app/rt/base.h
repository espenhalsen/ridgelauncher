/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Basic types for a program that has no C library under it. */
#ifndef RIDGE_BASE_H
#define RIDGE_BASE_H

/* The builds are told apart by two switches, and a third that follows from them.
 *
 *   RIDGE_CE       the head unit's ways: its structures, its folders, its rules for what a
 *                  program finds around it. 1 in the program for the unit.
 *   RIDGE_STANDIN  1 in a build that has the unit's ways but runs on a PC, with a made-up unit
 *                  behind the system functions (tests/standin.c). It exists so that the code
 *                  that only ever runs on the unit can be run and tested before it does.
 *   RIDGE_HOSTED   follows from the two: the program runs on a PC and is started as one. */
#ifndef RIDGE_STANDIN
#define RIDGE_STANDIN 0
#endif
#define RIDGE_HOSTED (!RIDGE_CE || RIDGE_STANDIN)
/*   RIDGE_SCREEN   the program has a screen of its own: a window, drawing, text, touches. Only on
 *                  a PC. On the head unit the window system's screen is 1 pixel by 1 and the one
 *                  start of our own graphics took the whole unit down (test T-0006), so there the
 *                  program has no window and not one function to make a window or draw with
 *                  (decision D-051). */
#define RIDGE_SCREEN (!RIDGE_CE)

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef signed char i8;
typedef short i16;
typedef int i32;
typedef long long i64;
typedef unsigned short wch; /* one UTF-16 code unit */

#if defined(_WIN64)
typedef unsigned long long uptr;
typedef long long iptr;
#else
typedef unsigned int uptr;
typedef int iptr;
#endif

#ifndef NULL
#define NULL ((void *)0)
#endif
#define countof(a) ((i32)(sizeof(a) / sizeof((a)[0])))

/* The compiler may call these four on its own, so they keep their usual names. */
void *memset(void *dst, int value, uptr n);
void *memcpy(void *dst, const void *src, uptr n);
void *memmove(void *dst, const void *src, uptr n);
int memcmp(const void *a, const void *b, uptr n);
/* As memcpy, for large pieces that may lie in memory the processor does not keep a copy of: the source is read a word at a time. */
void *mem_copy_words(void *dst, const void *src, uptr n);
#if RIDGE_HOSTED
extern u32 mem_copy_words_astray; /* (builds for a PC) words read at an address that is no multiple of four: must stay nought */
#endif

/* Text helpers (rt/fmt.c). Output is UTF-8 and always ends with a zero. */
i32 str_len(const char *s);
i32 wstr_len(const wch *s);
i32 wstr_copy(wch *dst, i32 cap, const wch *src);              /* returns length written */
i32 wstr_cat(wch *dst, i32 cap, const wch *src);               /* returns new length */
int wstr_eq_nocase(const wch *a, const wch *b);
int wstr_ends_nocase(const wch *s, const wch *tail);
wch wch_upper(wch c);                                          /* Latin, with Æ Ø Å */
i32 utf8_from_wide(char *dst, i32 cap, const wch *src);        /* returns bytes written */
i32 wide_from_utf8(wch *dst, i32 cap, const char *src);        /* returns units written */
/* %s text, %w wide text, %c, %d, %u, %x, %P an address, %q the ADDRESS of a u64, %%; with a width and 0. */
i32 fmt(char *out, i32 cap, const char *format, ...);
i32 fmt_v(char *out, i32 cap, const char *format, __builtin_va_list args);
i32 wfmt(wch *out, i32 cap, const char *format, ...);          /* same, result as UTF-16 */
u32 crc32_update(u32 crc, const void *data, uptr n);           /* start with 0 */
u32 f32_ratio(u32 num, u32 den);                               /* bits of the float num/den, made with integers only */

#endif
