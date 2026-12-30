/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Division. The program is built for any ARMv7-A processor, and not all of
 * them have a divide instruction, so the compiler calls the two routines at
 * the bottom of this file instead of using one. Which processor the unit has
 * is then one thing less to be right about. */
#include "base.h"

/* Quotient in the low half of the result, remainder in the high half.
 * Division by zero gives quotient 0 and the dividend as remainder. */
u64 rt_udivmod(u32 divisor, u32 dividend)
{
    u32 quotient = 0, rest = 0;
    i32 bit;
    if (divisor == 0) return (u64)dividend << 32;
    for (bit = 31; bit >= 0; bit--) {
        u32 carry = rest >> 31;
        rest = (rest << 1) | ((dividend >> bit) & 1);
        if (carry || rest >= divisor) {
            rest -= divisor;
            quotient |= 1u << bit;
        }
    }
    return ((u64)rest << 32) | quotient;
}

/* As C divides: the quotient rounds toward zero and the remainder has the sign of the dividend. */
u64 rt_sdivmod(i32 divisor, i32 dividend)
{
    u32 d = divisor < 0 ? 0u - (u32)divisor : (u32)divisor;
    u32 n = dividend < 0 ? 0u - (u32)dividend : (u32)dividend;
    u64 both = rt_udivmod(d, n);
    u32 quotient = (u32)both, rest = (u32)(both >> 32);
    if ((divisor < 0) != (dividend < 0)) quotient = 0u - quotient;
    if (dividend < 0) rest = 0u - rest;
    return ((u64)rest << 32) | quotient;
}

#if RIDGE_CE
/* The names and the argument order the compiler uses on this target: divisor first, quotient
 * returned in r0 and remainder in r1, which is exactly how a 64-bit value is returned. */
u64 __rt_udiv(u32 divisor, u32 dividend)
{
    return rt_udivmod(divisor, dividend);
}

u64 __rt_sdiv(i32 divisor, i32 dividend)
{
    return rt_sdivmod(divisor, dividend);
}
#endif
