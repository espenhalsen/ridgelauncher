/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Text helpers: lengths, case, UTF-8 and UTF-16, a small formatter, CRC-32,
 * and the one place where a floating-point bit pattern is produced. Nothing
 * here touches the operating system, so all of it is tested on the PC. */
#include "base.h"

i32 str_len(const char *s)
{
    i32 n = 0;
    while (s[n]) n++;
    return n;
}

i32 wstr_len(const wch *s)
{
    i32 n = 0;
    while (s[n]) n++;
    return n;
}

i32 wstr_copy(wch *dst, i32 cap, const wch *src)
{
    i32 n = 0;
    if (cap <= 0) return 0;
    while (src[n] && n < cap - 1) {
        dst[n] = src[n];
        n++;
    }
    dst[n] = 0;
    return n;
}

i32 wstr_cat(wch *dst, i32 cap, const wch *src)
{
    i32 n = wstr_len(dst);
    if (n >= cap) return n;
    return n + wstr_copy(dst + n, cap - n, src);
}

wch wch_upper(wch c)
{
    if (c >= 'a' && c <= 'z') return (wch)(c - 32);
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return (wch)(c - 32); /* à to þ, which holds æ ø å */
    return c;
}

int wstr_eq_nocase(const wch *a, const wch *b)
{
    while (*a && *b) {
        if (wch_upper(*a) != wch_upper(*b)) return 0;
        a++;
        b++;
    }
    return *a == *b;
}

int wstr_ends_nocase(const wch *s, const wch *tail)
{
    i32 n = wstr_len(s), m = wstr_len(tail);
    if (m > n) return 0;
    return wstr_eq_nocase(s + (n - m), tail);
}

/* Write one code point as UTF-8. Returns the number of bytes, 0 if it does not fit. */
static i32 utf8_put(char *dst, i32 room, u32 c)
{
    if (c < 0x80) {
        if (room < 1) return 0;
        dst[0] = (char)c;
        return 1;
    }
    if (c < 0x800) {
        if (room < 2) return 0;
        dst[0] = (char)(0xC0 | (c >> 6));
        dst[1] = (char)(0x80 | (c & 0x3F));
        return 2;
    }
    if (c < 0x10000) {
        if (room < 3) return 0;
        dst[0] = (char)(0xE0 | (c >> 12));
        dst[1] = (char)(0x80 | ((c >> 6) & 0x3F));
        dst[2] = (char)(0x80 | (c & 0x3F));
        return 3;
    }
    if (room < 4) return 0;
    dst[0] = (char)(0xF0 | (c >> 18));
    dst[1] = (char)(0x80 | ((c >> 12) & 0x3F));
    dst[2] = (char)(0x80 | ((c >> 6) & 0x3F));
    dst[3] = (char)(0x80 | (c & 0x3F));
    return 4;
}

/* Take one code point from UTF-16, joining a surrogate pair. A lone surrogate
 * becomes U+FFFD so that the output is always valid UTF-8. */
static u32 wide_next(const wch **p)
{
    u32 c = *(*p)++;
    if (c >= 0xD800 && c < 0xDC00) {
        u32 d = **p;
        if (d >= 0xDC00 && d < 0xE000) {
            (*p)++;
            return 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00);
        }
        return 0xFFFD;
    }
    if (c >= 0xDC00 && c < 0xE000) return 0xFFFD;
    return c;
}

i32 utf8_from_wide(char *dst, i32 cap, const wch *src)
{
    i32 n = 0;
    if (cap <= 0) return 0;
    while (*src) {
        const wch *before = src;
        i32 k = utf8_put(dst + n, cap - 1 - n, wide_next(&src));
        if (k == 0) {
            src = before;
            break;
        }
        n += k;
    }
    dst[n] = 0;
    return n;
}

i32 wide_from_utf8(wch *dst, i32 cap, const char *src)
{
    const u8 *s = (const u8 *)src;
    i32 n = 0;
    if (cap <= 0) return 0;
    while (*s) {
        u32 c = *s++;
        i32 more = 0;
        if (c >= 0xF0) { c &= 0x07; more = 3; }
        else if (c >= 0xE0) { c &= 0x0F; more = 2; }
        else if (c >= 0xC0) { c &= 0x1F; more = 1; }
        else if (c >= 0x80) { c = 0xFFFD; }
        while (more-- > 0) {
            if ((*s & 0xC0) != 0x80) { c = 0xFFFD; break; }
            c = (c << 6) | (*s++ & 0x3F);
        }
        if (c >= 0x10000) {
            if (n + 2 > cap - 1) break;
            c -= 0x10000;
            dst[n++] = (wch)(0xD800 + (c >> 10));
            dst[n++] = (wch)(0xDC00 + (c & 0x3FF));
        } else {
            if (n + 1 > cap - 1) break;
            dst[n++] = (wch)c;
        }
    }
    dst[n] = 0;
    return n;
}

/* ---- formatter ---- */

typedef struct {
    char *out;
    i32 cap;
    i32 n;
} Sink;

static void put(Sink *s, char c)
{
    if (s->n < s->cap - 1) s->out[s->n++] = c;
}

static void put_padded(Sink *s, const char *text, i32 len, i32 width, int left, char pad)
{
    i32 i, fill = width > len ? width - len : 0;
    if (!left)
        for (i = 0; i < fill; i++) put(s, pad);
    for (i = 0; i < len; i++) put(s, text[i]);
    if (left)
        for (i = 0; i < fill; i++) put(s, ' ');
}

/* Decimal digits of a 64-bit number, without a 64-bit division: the number is
 * four 16-bit limbs and is divided by ten the way it is done on paper. */
static i32 dec64(char *buf, u64 v)
{
    u16 limb[4];
    char tmp[24];
    i32 n = 0, i, len;
    limb[0] = (u16)(v >> 48);
    limb[1] = (u16)(v >> 32);
    limb[2] = (u16)(v >> 16);
    limb[3] = (u16)v;
    for (;;) {
        u32 rem = 0, any = 0;
        for (i = 0; i < 4; i++) {
            u32 cur = (rem << 16) | limb[i];
            limb[i] = (u16)(cur / 10);
            rem = cur % 10;
            any |= limb[i];
        }
        tmp[n++] = (char)('0' + rem);
        if (!any) break;
    }
    len = n;
    for (i = 0; i < len; i++) buf[i] = tmp[n - 1 - i];
    return len;
}

static i32 hex(char *buf, uptr v)
{
    char tmp[2 * sizeof(uptr)];
    i32 n = 0, i, len;
    do {
        tmp[n++] = "0123456789abcdef"[v & 15];
        v >>= 4;
    } while (v);
    len = n;
    for (i = 0; i < len; i++) buf[i] = tmp[n - 1 - i];
    return len;
}

i32 fmt_v(char *out, i32 cap, const char *f, __builtin_va_list args)
{
    Sink s;
    char num[40];
    if (cap <= 0) return 0;
    s.out = out;
    s.cap = cap;
    s.n = 0;
    for (; *f; f++) {
        int left = 0;
        char pad = ' ';
        i32 width = 0, len;
        if (*f != '%') {
            put(&s, *f);
            continue;
        }
        f++;
        if (*f == '-') { left = 1; f++; }
        if (*f == '0') { pad = '0'; f++; }
        while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
        switch (*f) {
        case 's': {
            const char *t = __builtin_va_arg(args, const char *);
            if (!t) t = "(null)";
            put_padded(&s, t, str_len(t), width, left, ' ');
            break;
        }
        case 'w': {
            const wch *t = __builtin_va_arg(args, const wch *);
            i32 written = 0;
            if (!t) t = (const wch *)L"(null)";
            while (*t) {
                char one[4];
                i32 i, k = utf8_put(one, 4, wide_next(&t));
                if (s.n + k > s.cap - 1) break; /* never half a character */
                for (i = 0; i < k; i++) put(&s, one[i]);
                written++;
            }
            for (; written < width; written++) put(&s, ' ');
            break;
        }
        case 'c':
            put(&s, (char)__builtin_va_arg(args, int));
            break;
        case 'd': {
            i32 v = __builtin_va_arg(args, i32);
            u32 mag = v < 0 ? 0u - (u32)v : (u32)v;
            len = 0;
            if (v < 0) num[len++] = '-';
            len += dec64(num + len, mag);
            put_padded(&s, num, len, width, left, pad);
            break;
        }
        case 'u':
            len = dec64(num, __builtin_va_arg(args, u32));
            put_padded(&s, num, len, width, left, pad);
            break;
        case 'q':
            /* By address: a 64-bit value in a variable argument list has to sit at a multiple of
             * eight, and whether the stack is aligned like that is the system's doing, not ours. */
            len = dec64(num, *__builtin_va_arg(args, const u64 *));
            put_padded(&s, num, len, width, left, pad);
            break;
        case 'x':
            len = hex(num, __builtin_va_arg(args, u32));
            put_padded(&s, num, len, width, left, pad);
            break;
        case 'P':
            len = hex(num, __builtin_va_arg(args, uptr));
            put_padded(&s, num, len, width, left, pad);
            break;
        case '%':
            put(&s, '%');
            break;
        case 0:
            f--;
            break;
        default:
            put(&s, '%');
            put(&s, *f);
            break;
        }
    }
    s.out[s.n] = 0;
    return s.n;
}

i32 fmt(char *out, i32 cap, const char *format, ...)
{
    __builtin_va_list args;
    i32 n;
    __builtin_va_start(args, format);
    n = fmt_v(out, cap, format, args);
    __builtin_va_end(args);
    return n;
}

i32 wfmt(wch *out, i32 cap, const char *format, ...)
{
    char tmp[1040]; /* a path of the longest kind in letters that take four bytes each: cut by `cap`, never here */
    __builtin_va_list args;
    __builtin_va_start(args, format);
    fmt_v(tmp, (i32)sizeof tmp, format, args);
    __builtin_va_end(args);
    return wide_from_utf8(out, cap, tmp);
}

/* ---- CRC-32, the same one zlib and PNG use ---- */

static u32 crc_table[256];
static int crc_ready;

u32 crc32_update(u32 crc, const void *data, uptr n)
{
    const u8 *p = (const u8 *)data;
    if (!crc_ready) {
        u32 i, k;
        for (i = 0; i < 256; i++) {
            u32 c = i;
            for (k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            crc_table[i] = c;
        }
        crc_ready = 1;
    }
    crc = ~crc;
    while (n--) crc = crc_table[(crc ^ *p++) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

/* The bits of the single-precision float nearest below num/den, for values
 * that are handed to the graphics library. Made with integers so that this
 * program contains no floating-point instruction at all. Both arguments must
 * be below 65536. */
u32 f32_ratio(u32 num, u32 den)
{
    u32 n = num, d = den, q = 0;
    i32 e = 0, i;
    if (num == 0 || den == 0) return 0;
    while (n < d) { n <<= 1; e--; }
    while (n >= (d << 1)) { d <<= 1; e++; }
    /* now d <= n < 2d: the quotient is 1.xxx, 24 bits of it follow */
    for (i = 0; i < 24; i++) {
        q <<= 1;
        if (n >= d) { n -= d; q |= 1; }
        n <<= 1;
    }
    return ((u32)(e + 127) << 23) | (q & 0x7FFFFF);
}
