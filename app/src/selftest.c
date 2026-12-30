/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Checks of the program's own parts, run on the PC with --selftest. They use
 * the same compiled code as the unit build, apart from the processor. */
#include "text.h"
#include "jobs.h"

static i32 failures;

static void check(int ok, const char *what)
{
    if (ok) return;
    failures++;
    log_line("selftest FAILED: %s", what);
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int wsame(const wch *a, const wch *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

#if !RIDGE_CE
typedef struct {
    uptr base;
    u32 size;
} Own;

static int first_module(const MODULE_ENTRY *m, void *argument)
{
    Own *own = (Own *)argument;
    own->base = (uptr)m->base;
    own->size = m->base_size;
    return 0; /* the first one is the program itself */
}
#endif

i32 selftest_run(void)
{
    char text[200];
    wch wide[200], path[PATH_CAP];
    u8 block[64];
    i32 i;
    HANDLE file;

    /* memory routines */
    memset(block, 0xAB, sizeof block);
    for (i = 0; i < 64; i++) check(block[i] == 0xAB, "memset fills");
    for (i = 0; i < 64; i++) block[i] = (u8)i;
    memmove(block + 4, block, 32);
    check(block[4] == 0 && block[35] == 31 && block[36] == 36, "memmove forwards over itself");
    memmove(block, block + 4, 32);
    check(block[0] == 0 && block[31] == 31, "memmove backwards over itself");
    memcpy(block + 40, block, 8);
    check(memcmp(block + 40, block, 8) == 0 && memcmp("abc", "abd", 3) < 0, "memcpy and memcmp");
    {
        /* The copy by words: every way the two pieces can lie to a multiple of four, every length up to a hundred and one,
         * and nothing written before the piece or behind it. */
        static u8 from[160], to[160];
        u32 a, b, n, k, wrong = 0;
        for (k = 0; k < sizeof from; k++) from[k] = (u8)(k * 7 + 3);
        for (a = 0; a < 4; a++)
            for (b = 0; b < 4; b++)
                for (n = 0; n <= 101; n++) {
                    memset(to, 0x5A, sizeof to);
                    if (mem_copy_words(to + 8 + b, from + 4 + a, n) != to + 8 + b) wrong++;
                    for (k = 0; k < sizeof to; k++)
                        if (to[k] != (k >= 8 + b && k < 8 + b + n ? from[4 + a + k - 8 - b] : 0x5A)) wrong++;
                }
        check(!wrong, "the copy by words is the copy by bytes");
        check(!mem_copy_words_astray, "the copy by words reads words only at multiples of four");
    }

    /* formatter */
    fmt(text, sizeof text, "%d %u %x %08x|%5u|%-5s|%s", -42, 4000000000u, 0xBEEFu, 0x1Au, 7u, "ab", "cd");
    check(same(text, "-42 4000000000 beef 0000001a|    7|ab   |cd"), "numbers, padding and strings");
    {
        u64 zero = 0, most = 18446744073709551615ull;
        fmt(text, sizeof text, "%q %q %c%% %w", &zero, &most, 'x', L"blåbær");
    }
    check(same(text, "0 18446744073709551615 x% bl\xC3\xA5" "b\xC3\xA6r"), "64-bit numbers and wide text");
    check(fmt(text, 6, "%s", "0123456789") == 5 && same(text, "01234"), "output stops at the end of the buffer");
    fmt(text, sizeof text, "%P", (uptr)0xABCDEFu);
    check(same(text, "abcdef"), "addresses");

    /* UTF-8 and UTF-16 */
    wide[0] = 0xD83D;
    wide[1] = 0xDE97; /* one character outside the basic plane */
    wide[2] = 0x00D7;
    wide[3] = 0;
    check(utf8_from_wide(text, sizeof text, wide) == 6 && same(text, "\xF0\x9F\x9A\x97\xC3\x97"), "UTF-16 to UTF-8");
    check(wide_from_utf8(wide, countof(wide), "\xF0\x9F\x9A\x97\xC3\x97") == 3 && wide[0] == 0xD83D && wide[2] == 0x00D7,
          "UTF-8 to UTF-16");
    wide[0] = 0xDC00; /* half a pair on its own */
    wide[1] = 0;
    utf8_from_wide(text, sizeof text, wide);
    check(same(text, "\xEF\xBF\xBD"), "a broken pair becomes the replacement character");

    /* case */
    check(wch_upper(0xE6) == 0xC6 && wch_upper(0xF8) == 0xD8 && wch_upper(0xE5) == 0xC5, "æ ø å to capitals");
    check(wch_upper(0xF7) == 0xF7 && wch_upper('z') == 'Z' && wch_upper('1') == '1', "signs and digits stay");
    check(wstr_eq_nocase(L"DiPO.exe", L"dipo.EXE") && !wstr_eq_nocase(L"DiPO.exe", L"DiPO.ex"), "names compare without case");
    check(wstr_ends_nocase(L"\\HDD3\\Qt\\0x1\\APP", L"\\app") && !wstr_ends_nocase(L"app", L"\\app"), "endings compare");

    /* checksum */
    check(crc32_update(0, "123456789", 9) == 0xCBF43926u, "CRC-32 of the standard test text");
    check(crc32_update(crc32_update(0, "1234", 4), "56789", 5) == 0xCBF43926u, "CRC-32 in two parts");

    /* the self-check the program runs on the unit, and the division it brings along */
    check(os_selfcheck(150) == 0 && os_selfcheck_rounds > 0, "the self-check finds nothing wrong here");
    {
        static const u32 pairs[][2] = {{1, 0}, {1, 1}, {7, 100}, {10, 4000000000u}, {3, 0xFFFFFFFFu}, {0xFFFFFFFFu, 0xFFFFFFFEu},
                                       {0x80000000u, 0xFFFFFFFFu}, {0x80000001u, 0xFFFFFFFFu}, {97, 1000003}, {1024, 218432}};
        static const i32 signed_pairs[][2] = {{7, -100}, {-7, 100}, {-7, -100}, {7, 100}, {1, -2147483647}, {-3, 2}};
        for (i = 0; i < countof(pairs); i++) {
            u64 both = rt_udivmod(pairs[i][0], pairs[i][1]);
            check((u32)both == pairs[i][1] / pairs[i][0] && (u32)(both >> 32) == pairs[i][1] % pairs[i][0], "unsigned division");
        }
        for (i = 0; i < countof(signed_pairs); i++) {
            u64 both = rt_sdivmod(signed_pairs[i][0], signed_pairs[i][1]);
            check((i32)(u32)both == signed_pairs[i][1] / signed_pairs[i][0] &&
                  (i32)(u32)(both >> 32) == signed_pairs[i][1] % signed_pairs[i][0], "signed division");
        }
        check((u32)rt_udivmod(0, 5) == 0 && (u32)(rt_udivmod(0, 5) >> 32) == 5, "division by zero gives nothing and the dividend back");
    }

    /* float bits made with integers */
    check(f32_ratio(1, 1) == 0x3F800000u && f32_ratio(1, 2) == 0x3F000000u && f32_ratio(3, 1) == 0x40400000u, "float bits of 1, 0.5 and 3");
    check(f32_ratio(2, 768) == 0x3B2AAAAAu && f32_ratio(2, 856) == 0x3B191F1Au, "float bits of the two screen scales"); /* the screen's width and the stage's height */
    check(f32_ratio(255, 255) == 0x3F800000u && f32_ratio(0, 255) == 0 && f32_ratio(5, 0) == 0, "float bits at the ends");

    /* paths */
    path_join(path, PATH_CAP, L"\\SD2", L"\\APL");
    check(wsame(path, L"\\SD2\\APL"), "joining with a slash on both sides");
    path_join(path, PATH_CAP, L"\\", L"Windows");
    check(wsame(path, L"\\Windows"), "joining to the root");

    /* the output gate */
    check(path_out[0] != 0, "there is an output folder");
    check(out_create(L"..\\outside.txt") == BAD_HANDLE, "a path that climbs out is refused");
    check(out_create(L"\\rooted.txt") == BAD_HANDLE, "a path from the root is refused");
    check(out_create(L"C:\\drive.txt") == BAD_HANDLE, "a path with a drive is refused");
    check(out_create(L"a/b.txt") == BAD_HANDLE, "a forward slash is refused");
    check(out_create(L"") == BAD_HANDLE, "an empty name is refused");
    {
        static wch deep[PATH_CAP + 40];
        for (i = 0; i < PATH_CAP + 30; i++) deep[i] = (wch)((i % 12) == 11 ? '\\' : 'a' + i % 7);
        deep[PATH_CAP + 30] = 0;
        check(!out_fits(deep) && out_create(deep) == BAD_HANDLE, "a path too long to be written whole is refused, not cut");
        deep[40] = 0;
        check(out_fits(deep) && out_plain(deep), "a short one passes");
        check(!out_plain(L"a\\..\\b") && !out_fits(L"a\\..\\b"), "two dots in a row are not plain");
    }
    check(!out_on_stick() || path_stick[0], "the folder is on a stick only when there is one");
    check(out_room(1), "there is room for one byte where the folder is");
    file = out_create(L"selftest\\deep\\ok.txt");
    check(file != BAD_HANDLE, "a plain path below the output folder is accepted");
    if (file != BAD_HANDLE) {
        check(file_write(file, "ridge", 5), "the file can be written");
        file_close(file);
    }
    path_join(path, PATH_CAP, path_out, L"selftest\\deep\\ok.txt");
    check(out_contains(path) && !out_contains(path_out) && !out_contains(L"C:\\Windows\\x"), "the gate knows its own folder");
    check(file_load(path, text, sizeof text) == 5 && same(text, "ridge"), "the file reads back");

#if !RIDGE_CE
    /* how far a program reaches in memory, asked of the system, against what the list of libraries says */
    if (os.OpenProcess && os.GetCurrentProcessId && os.CloseHandle) {
        Own own = {0, 0};
        HANDLE process = os.OpenProcess(0x0410, 0, os.GetCurrentProcessId());
        module_list(os.GetCurrentProcessId(), first_module, &own);
        check(process && own.base && own.size, "this program is first in its own list of libraries");
        check(process && copy_image_extent(process, own.base, 0x10000u) == ((own.size + 4095u) & ~4095u), "the system gives the extent of a program in memory");
        check(process && copy_image_extent(process, own.base + 4096, 4096) == 0, "and no extent for an address in the middle of one");
        check(process && copy_image_extent(process, own.base, 0x7FFFFFFFu) == 0, "and none that is smaller than what is believed");
        if (process) os.CloseHandle(process);
    }
#endif

    /* built-in letters: their sizes follow from the tokens */
    gfx_init(NULL, 768, 856);
    text_init(1);
    check(text_line(TS_LABEL) == 24 && text_line(TS_DISPLAY) == 67, "line heights come from the tokens");
    check(text_width(L"AB", TS_LABEL) == 23, "width of two built-in letters with tracking");
    check(text_width(L"", TS_BODY) == 0, "width of nothing");
    check(text_wrapped(L"en to tre fire fem seks", 0, 0, 80, 9, TS_SMALL, 0, 0) >= 3, "long text takes several lines");
    check(text_wrapped(L"kort", 0, 0, 400, 9, TS_SMALL, 0, 0) == 1, "short text takes one line");
    text_fit_tail(L"\\SD2\\APL\\a\\very\\long\\path\\to\\a\\file.dll", 120, TS_SMALL, wide, countof(wide));
    check(wide[0] == 0x2026 && text_width(wide, TS_SMALL) <= 120, "a long path is cut from the front");
    text_shutdown();
    gfx_shutdown();

    log_line("selftest: %d failed", failures);
    return failures;
}
