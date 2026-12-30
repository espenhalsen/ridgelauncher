/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The few things the program gets before it has looked anything up itself. */
#ifndef RIDGE_RT_H
#define RIDGE_RT_H

#include "base.h"

/* Set before app_main runs. */
extern void *rt_instance;       /* the program's own module handle, or NULL on the PC */
extern const wch *rt_cmdline;   /* never NULL */

/* The only two operating-system functions the image imports by name. Every
 * other function is looked up with these at run time, so a name the unit does
 * not have gives a NULL to test for instead of a program that will not load. */
void *rt_library(const wch *name);
void *rt_symbol(void *library, const char *name);
#define RT_NAME_CAP 192 /* a name as long as this or longer is never looked up */

/* Written by the application. Its return value is the exit code. */
int app_main(void);

/* The address to give the system for one of the functions it calls back:
 * ridge_thread, ridge_each_window and ridge_fault (and, where the program has a window, ridge_window and
 * ridge_each_font, which only the PC builds have). On the unit
 * that is the function's stub in entry_arm.S, without the bit that marks
 * Thumb code, because the stub is ARM code. On the PC it is the function.
 *
 * The same goes for what the car's own libraries call back when the program shows its face
 * through them (src/face.c): the function that is handed Qt's messages, and the fifteen
 * functions of the object the car tells an app about its tile through. And, from version 0.8,
 * for the three functions the unit's own decoder calls back (src/decode.c). */
#define RT_CAR_SLOTS 15
#if !RIDGE_HOSTED
void ridge_thread_entry(void);
void ridge_each_window_entry(void);
void ridge_fault_entry(void);
void ridge_qt_message_entry(void);
void ridge_car_0_entry(void);
void ridge_car_1_entry(void);
void ridge_car_2_entry(void);
void ridge_car_3_entry(void);
void ridge_car_4_entry(void);
void ridge_car_5_entry(void);
void ridge_car_6_entry(void);
void ridge_car_7_entry(void);
void ridge_car_8_entry(void);
void ridge_car_9_entry(void);
void ridge_car_10_entry(void);
void ridge_car_11_entry(void);
void ridge_car_12_entry(void);
void ridge_car_13_entry(void);
void ridge_car_14_entry(void);
void ridge_decoder_event_entry(void);
void ridge_decoder_emptied_entry(void);
void ridge_decoder_filled_entry(void);
void ridge_decoder2_event_entry(void);
void ridge_decoder2_emptied_entry(void);
void ridge_decoder2_filled_entry(void);
void ridge_qt_drawn_entry(void);
#define RT_ENTRY(function) ((void *)((uptr)function##_entry & ~(uptr)1))
u32 ridge_it_probe(u32 rounds); /* entry_arm.S */
#else
#define RT_ENTRY(function) ((void *)(uptr)function)
#endif

/* rt/div.c */
u64 rt_udivmod(u32 divisor, u32 dividend);
u64 rt_sdivmod(i32 divisor, i32 dividend);

#endif
