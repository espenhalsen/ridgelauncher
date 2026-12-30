/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Start-up, and the two imported functions everything else is found with. */
#include "rt.h"

void *rt_instance;
const wch *rt_cmdline = (const wch *)L"";

/* The linker fills these two slots of the import table. They are reached as
 * data, through their own names, so that no import stub is generated: a stub
 * would need a kind of relocation that the unit's loader refuses. */
extern void *(*__imp_LoadLibraryW)(const wch *name);

#if RIDGE_STANDIN
/* In the build that runs against a made-up unit, the libraries of the car that the program calls
 * into are made up as well (tests/standin.c). Each answers 1 when the name, or the library, is
 * one of the car's: then what it put in *out is the answer, also when that is NULL, and nothing
 * of this PC is asked. */
int standin_library(const wch *name, void **out);
int standin_symbol(void *library, const char *name, void **out);
void standin_ending(void);
#endif

void *rt_library(const wch *name)
{
#if RIDGE_STANDIN
    void *made_up = NULL;
    if (standin_library(name, &made_up)) return made_up;
#endif
    return (*__imp_LoadLibraryW)(name);
}

#if !RIDGE_HOSTED

extern void *(*__imp_GetProcAddressW)(void *library, const wch *name);

void *rt_symbol(void *library, const char *name)
{
    wch wide[RT_NAME_CAP];
    i32 i = 0;
    if (!library) return NULL;
    while (name[i] && i < countof(wide) - 1) {
        wide[i] = (wch)(u8)name[i];
        i++;
    }
    /* The names of the car's own libraries are long. One that does not fit is not looked up cut
     * short: a cut name is another name. */
    if (name[i]) return NULL;
    wide[i] = 0;
    return (*__imp_GetProcAddressW)(library, wide);
}

/* The linker places this last in the code, so its address marks where the code ends. */
__attribute__((section(".text$zz"), noinline, used)) void rt_code_end(void)
{
}

extern const u8 __ImageBase; /* set by the linker: where the image starts in memory */

/* Read one byte from every page of the program's code before any more of it runs.
 *
 * The system brings a program's code into memory one page at a time, the first
 * time each page is needed. Some of this program's instructions are four
 * bytes long and lie across two pages. If the second of those pages were
 * missing when such an instruction ran, a kernel that looks only at where the
 * instruction starts would bring in the wrong page, for ever. Reading the
 * pages as data has no such case. The code is also marked "not paged" in the
 * image, which asks the system to load it whole and keep it; this is for a
 * system that does not honour the mark. Everything that runs before this
 * loop is done, and the loop itself, is in the first page, because
 * entry_arm.S and this file are linked first. */
static void touch_code(void)
{
    uptr page = (uptr)&__ImageBase + 0x1000;
    uptr last = (uptr)rt_code_end & ~(uptr)1;
    u32 sum = 0;
    for (; page < last; page += 0x1000) sum += *(const volatile u8 *)page;
    sum += *(const volatile u8 *)last;
    (void)sum;
}

/* Reached from rt/entry_arm.S with the four start-up arguments of the platform. */
int ridge_start(void *instance, void *previous, const wch *cmdline, int show)
{
    touch_code();
    (void)previous;
    (void)show;
    rt_instance = instance;
    if (cmdline) rt_cmdline = cmdline;
    return app_main();
}

#else

extern void *(*__imp_GetProcAddress)(void *library, const char *name);

void *rt_symbol(void *library, const char *name)
{
    i32 n = 0;
    if (!library) return NULL;
    while (name[n]) n++;
    if (n >= RT_NAME_CAP) return NULL; /* as on the unit */
#if RIDGE_STANDIN
    {
        void *made_up = NULL;
        if (standin_symbol(library, name, &made_up)) return made_up;
    }
#endif
    return (*__imp_GetProcAddress)(library, name);
}

/* Entry point of the PC build, which exists to test the program. */
void ridge_host_start(void)
{
    void *kernel = rt_library((const wch *)L"kernel32.dll");
    const wch *(*command_line)(void) = (const wch *(*)(void))rt_symbol(kernel, "GetCommandLineW");
    void (*leave)(u32) = (void (*)(u32))rt_symbol(kernel, "ExitProcess");
    if (command_line) rt_cmdline = command_line();
    {
        u32 code = (u32)app_main();
#if RIDGE_STANDIN
        standin_ending(); /* tests/standin.c: what must not be left behind when the program ends */
#endif
        leave(code);
    }
}

#endif
