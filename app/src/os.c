/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Looking up the system's functions, the log, memory, and the one gate that
 * every file this program writes has to pass. */
#include "os.h"

struct os_api os;

#if RIDGE_STANDIN
void standin_install(void); /* tests/standin.c */
#endif

enum { G_KERNEL, G_USER, G_GDI, G_REG, G_TOOLHELP, G_CEONLY, G_PCONLY, G_PCGDI, G_EGL, G_GLES, G_COUNT };

/* Which library holds each group on this platform; NULL where the group does not exist. */
static const wch *const group_library[G_COUNT] = {
#if !RIDGE_HOSTED
    /* No drawing library and no graphics library: the unit build has no function of theirs, and
     * must not so much as load them (decision D-051). */
    L"coredll.dll", L"coredll.dll", NULL, L"coredll.dll", L"toolhelp.dll",
    L"coredll.dll", NULL, NULL, NULL, NULL,
#elif RIDGE_SCREEN
    L"kernel32.dll", L"user32.dll", L"gdi32.dll", L"advapi32.dll", L"kernel32.dll",
    NULL, L"kernel32.dll", L"gdi32.dll", NULL, NULL,
#else
    L"kernel32.dll", L"user32.dll", NULL, L"advapi32.dll", L"kernel32.dll",
    NULL, L"kernel32.dll", NULL, NULL, NULL,
#endif
};

typedef struct {
    u8 group;
    u16 offset;
    const char *name;
} Entry;

static const Entry entries[] = {
#if !RIDGE_HOSTED
#define APIN(group, field, unit_name, pc_name, ret, params) {G_##group, (u16)__builtin_offsetof(struct os_api, field), unit_name},
#else
#define APIN(group, field, unit_name, pc_name, ret, params) {G_##group, (u16)__builtin_offsetof(struct os_api, field), pc_name},
#endif
#define API(group, name, ret, params) {G_##group, (u16)__builtin_offsetof(struct os_api, name), #name},
#include "os_api.inc"
#undef API
#undef APIN
};

static void **slot(const Entry *e)
{
    return (void **)(void *)((u8 *)&os + e->offset);
}

i32 os_init(void)
{
    void *library[G_COUNT];
    i32 g, i, missing = 0;
    for (g = 0; g < G_COUNT; g++) library[g] = group_library[g] ? rt_library(group_library[g]) : NULL;
    for (i = 0; i < countof(entries); i++) {
        const Entry *e = &entries[i];
        *slot(e) = rt_symbol(library[e->group], e->name);
        if (!*slot(e) && group_library[e->group]) missing++;
    }
#if RIDGE_STANDIN
    /* Here and nowhere else, so that no path through the program can use the PC's own files,
     * programs or registry in the unit's name. */
    standin_install();
#endif
    return missing;
}

i32 os_missing_names(char *out, i32 cap)
{
    i32 i, n = 0;
    out[0] = 0;
    for (i = 0; i < countof(entries); i++) {
        const Entry *e = &entries[i];
        if (!*slot(e) && group_library[e->group]) n += fmt(out + n, cap - n, "%s%s", n ? " " : "", e->name);
    }
    return n;
}

u32 os_ticks(void)
{
    return os.GetTickCount ? os.GetTickCount() : 0;
}

void os_sleep(u32 ms)
{
    if (os.Sleep) os.Sleep(ms);
}

/* ---- threads ---- */


/* Every thread of the program starts here. On the unit it is reached through
 * the stub in rt/entry_arm.S, which has put the stack in order first. */
u32 ridge_thread(void *start)
{
    ThreadStart *s = (ThreadStart *)start;
    return s->run(s->argument);
}

int os_thread(ThreadStart *start)
{
    HANDLE thread;
    u32 id = 0;
    if (!os.CreateThread) return 0;
    thread = os.CreateThread(NULL, 0, (u32 (*)(void *))RT_ENTRY(ridge_thread), start, 0, &id);
    if (!thread) return 0;
    if (os.CloseHandle) os.CloseHandle(thread);
    return 1;
}

/* ---- self-check ---- */

u32 os_selfcheck_rounds, os_selfcheck_wrong;
static u32 selfcheck_processors, selfcheck_started, selfcheck_back;
static volatile i32 probing;
static volatile u32 probes_done, probes_wrong;

#if RIDGE_HOSTED
/* The PC has nothing to probe; this keeps the threads busy the same way. */
static u32 ridge_it_probe(u32 rounds)
{
    volatile u32 n = rounds;
    while (n) n--;
    return 0;
}
#endif

static u32 probe_thread(void *unused)
{
    u32 wrong = 0;
    while (probing) wrong += ridge_it_probe(20000);
    __sync_fetch_and_add(&probes_wrong, wrong);
    __sync_fetch_and_add(&probes_done, 1);
    return 0;
}

/* The program is built from an instruction set the unit's own programs may
 * not use, in which a conditional instruction depends on processor state that
 * the kernel has to save and restore whenever it interrupts a thread or
 * switches to another. If the kernel did not, results would now and then be
 * wrong without any other sign.
 *
 * So, for the given time: one busy thread more than there are processors,
 * all running the hand-written probe in entry_arm.S, so that they are
 * interrupted and have to take turns in the middle of conditional
 * instructions. Every instruction that runs though it must not is counted.
 * Division, which the program also brings itself, is checked on the way. */
u32 os_selfcheck(u32 ms)
{
    static ThreadStart others[9];
    SYSTEM_INFO info;
    u32 i, threads = 2, started = 0, wrong = 0, rounds = 0, begin = os_ticks();
    memset(&info, 0, sizeof info);
    if (os.GetSystemInfo) os.GetSystemInfo(&info);
    if (info.processors >= 1 && info.processors <= 8) threads = info.processors + 1;
    if (!os.GetTickCount) ms = 0; /* without a clock: one round, not an endless loop */
    probes_done = probes_wrong = 0;
    probing = 1;
    for (i = 0; i + 1 < threads; i++) {
        others[i].run = probe_thread;
        others[i].argument = NULL;
        started += (u32)os_thread(&others[i]);
    }
    do {
        u64 both = rt_udivmod(rounds % 97 + 3, 1000003u + rounds);
        if ((u32)both * (rounds % 97 + 3) + (u32)(both >> 32) != 1000003u + rounds) wrong++;
        wrong += ridge_it_probe(20000);
        rounds++;
    } while (os_ticks() - begin < ms && rounds < 0x7FFFFFFF);
    probing = 0;
    for (i = 0; i < 500 && probes_done < started; i++) os_sleep(1);
    os_selfcheck_rounds = rounds * 20000;
    os_selfcheck_wrong = wrong + probes_wrong;
    selfcheck_processors = info.processors;
    selfcheck_started = started;
    selfcheck_back = probes_done;
    return os_selfcheck_wrong;
}

/* The line before it starts is there for a unit that goes down during it: that line is then the
 * last one on the stick. */
void os_selfcheck_logged(u32 ms)
{
    log_line("self-check: starting, for %u ms", ms);
    os_selfcheck(ms);
    log_line("self-check: %u rounds, %u wrong (%u processors, %u more threads started, %u came back)", os_selfcheck_rounds,
             os_selfcheck_wrong, selfcheck_processors, selfcheck_started, selfcheck_back);
}

/* ---- log ---- */

static char log_memory[16384];
static i32 log_used;
static char log_start[8192]; /* the first lines of the run, kept for the log files that are opened later */
static i32 log_start_used, log_files;
static int log_start_open = 1;
static int log_lost; /* lines had nowhere to go: no file, and the memory was full */
static HANDLE log_file = BAD_HANDLE;
static volatile i32 log_busy;
static u32 log_origin;
static int log_started;
static u32 log_room; /* not nought: one more than the bytes the log's file may still take (log_bound) */

void log_bound(u32 bytes)
{
    log_room = bytes ? bytes + 1u : 0u; /* nought: no bound (the log goes to a stick again) */
}

/* 1 when the log is this thread's. A thread that is stuck inside a write to the stick holds the
 * log for ever; whoever comes after it gives up after about two seconds, so that the thread that
 * keeps time can always get out. Its line is then lost, and counted. */
static void log_copy_write(void); /* the log's copy in the unit, below */

static int log_enter(void)
{
    u32 turns = 0;
    while (__sync_lock_test_and_set(&log_busy, 1)) {
        if (++turns > 2000) return 0;
        os_sleep(1);
    }
    return 1;
}

static void log_leave(void)
{
    __sync_lock_release(&log_busy);
}

/* Set when the line about a fault of this program's own is about to be written: that line is the
 * log's last. A line another thread comes with after that is not taken; without this, the thread
 * that says every few seconds that the work is alive could get a line in between the fault line
 * and the end of the program, and the log's last line would not say how the program ended. */
static volatile i32 log_ended;

static void log_take(const char *format, __builtin_va_list args, int last)
{
    char line[720];
    u32 now = os_ticks(), done;
    i32 n;
    int in_start = 0;
    if (!log_started) {
        log_started = 1;
        log_origin = now;
    }
    n = fmt(line, 24, "%6u.%03u  ", (now - log_origin) / 1000, (now - log_origin) % 1000);
    n += fmt_v(line + n, (i32)sizeof line - n - 2, format, args);
    line[n++] = '\r';
    line[n++] = '\n';
    if (!log_enter()) {
        log_lost++;
        return;
    }
    if (log_ended && !last) { /* it waited for the log while the fault line was written */
        log_leave();
        return;
    }
    if (log_start_open) {
        if (log_start_used + n <= (i32)sizeof log_start) {
            memcpy(log_start + log_start_used, line, (uptr)n);
            log_start_used += n;
            in_start = 1;
        } else {
            log_start_open = 0;
        }
    }
    if (log_room && log_file != BAD_HANDLE && os.WriteFile && !last) {
        /* A file that has taken what it may takes one sentence more, which says so, and then nothing. The lines that come
         * after it are not kept in memory either: there is no later file for them. */
        static const char full[] = "            (this file has taken what one run may write of its log in the unit: nothing more is written to it)\r\n";
        if (log_room == 1u) {
            log_leave();
            return;
        }
        if ((u32)n + (u32)sizeof full >= log_room) {
            os.WriteFile(log_file, full, (u32)sizeof full - 1, &done, NULL);
            if (os.FlushFileBuffers) os.FlushFileBuffers(log_file);
            log_room = 1u;
            log_leave();
            return;
        }
        log_room -= (u32)n;
    }
    if (log_file != BAD_HANDLE && os.WriteFile) {
        done = 0;
        if (os.WriteFile(log_file, line, (u32)n, &done, NULL) && done == (u32)n) {
            if (os.FlushFileBuffers) os.FlushFileBuffers(log_file);
        } else {
            /* The file is gone, most likely with the stick. Let go of it, and keep this line and
             * the ones that follow in memory for the next file. */
            if (os.CloseHandle) os.CloseHandle(log_file);
            log_file = BAD_HANDLE;
        }
    }
    /* With no file, the line waits in memory for the next one. Not when it is already among the
     * start lines and a file has been opened before: every later file begins with those. */
    if (log_file == BAD_HANDLE && !(in_start && log_files)) {
        if (log_used + n <= (i32)sizeof log_memory) {
            memcpy(log_memory + log_used, line, (uptr)n);
            log_used += n;
        } else {
            log_lost = 1;
        }
    }
    if (log_file == BAD_HANDLE) log_copy_write();
    log_leave();
#if RIDGE_HOSTED
    if (os.GetStdHandle && os.WriteFile) os.WriteFile(os.GetStdHandle((u32)-11), line, (u32)n, &done, NULL);
#endif
}

void log_line(const char *format, ...)
{
    __builtin_va_list args;
    if (log_ended) return;
    __builtin_va_start(args, format);
    log_take(format, args, 0);
    __builtin_va_end(args);
}

/* The line about a fault of this program's own: the last line the log takes. */
static void log_last_line(const char *format, ...)
{
    __builtin_va_list args;
    log_ended = 1;
    __builtin_va_start(args, format);
    log_take(format, args, 1);
    __builtin_va_end(args);
}

void log_attach_file(HANDLE file)
{
    u32 done;
    if (file == BAD_HANDLE) return;
    if (!log_enter()) return;
    log_file = file;
    if (log_files && log_start_used && os.WriteFile) {
        /* Not the first file of this run: begin it with how the run started. */
        static const char rule[] = "            (the lines above are from the start of this run; this file goes on from here)\r\n";
        os.WriteFile(file, log_start, (u32)log_start_used, &done, NULL);
        os.WriteFile(file, rule, (u32)sizeof rule - 1, &done, NULL);
    }
    if (log_used && os.WriteFile) {
        static const char waited[] = "            (the lines since the last rule waited in memory while the log had no file)\r\n";
        os.WriteFile(file, log_memory, (u32)log_used, &done, NULL);
        if (log_files) os.WriteFile(file, waited, (u32)sizeof waited - 1, &done, NULL);
    }
    if (log_lost && os.WriteFile) {
        static const char gap[] = "            (lines are missing here: for a while the log had no file and no room left in memory)\r\n";
        os.WriteFile(file, gap, (u32)sizeof gap - 1, &done, NULL);
    }
    log_used = 0;
    log_lost = 0;
    log_files++;
    log_leave();
}

void log_keep_start(void)
{
    if (!log_enter()) return;
    log_start_open = 0;
    log_leave();
}

void log_close(void)
{
    if (!log_enter()) return; /* held by a write that never came back: the system closes the file when the program ends */
    if (log_file != BAD_HANDLE && os.CloseHandle) os.CloseHandle(log_file);
    log_file = BAD_HANDLE;
    log_leave();
}

int log_has_file(void)
{
    return log_file != BAD_HANDLE;
}

/* ---- faults ----
 *
 * On the unit a fault that a program does not deal with itself ends with the whole head unit
 * starting anew: the system hands the fault to the maker's own debugger, which stops the watchdog
 * and writes its record. That is how version 0.1 took the unit down twice (tests T-0006 and
 * T-0007; read from the unit's own logs in T-0008). So this program asks to be told first, which
 * the system does before it looks for anyone else to deal with the fault. When the program is
 * told, it writes one line, lets go of what would keep later starts out, and ends itself. It does
 * not try to go on: whatever faulted cannot be trusted any more.
 *
 * Only the kinds a processor or the memory system raises end the program. Anything else is
 * somebody's own signal, raised and dealt with above us, and is passed on untouched. */

volatile u32 os_fault;
extern volatile u32 part_inside, part_open; /* below: the parts that call into a library of the car's */
static void (*fault_leaving)(void);
static volatile i32 fault_entered;

static int fault_ends_the_program(u32 code)
{
    return code == 0xC0000005u     /* memory that is not there was read, written or jumped to */
           || code == 0xC0000006u  /* a page could not be brought in */
           || code == 0xC000001Du  /* what was run is not an instruction */
           || code == 0xC0000096u  /* an instruction a program may not use */
           || code == 0xC00000FDu  /* the stack is used up */
           || code == 0x80000002u  /* a number was read at an address it cannot lie at */
           || code == 0xC0000094u; /* a division by zero */
}

/* Called by the system, through its stub in rt/entry_arm.S on the unit. 0 means: go on looking for
 * someone who deals with this. For a fault of ours the function does not return at all. */
i32 ridge_fault(FAULT_INFO *info)
{
    u32 code = info && info->record ? info->record->code : 0;
    if (!fault_ends_the_program(code)) return 0;
    if (__sync_lock_test_and_set(&fault_entered, 1)) {
        /* A fault while a fault was being dealt with: nothing more is tried, not even a line. */
        if (os.TerminateProcess) os.TerminateProcess(OWN_PROCESS, FAULT_CODE + 1);
        return 0;
    }
    os_fault = code;
    /* The thread that faulted may have been in the middle of a line. Its hold on the log is taken
     * away, or the line below would wait two seconds and be lost. */
    __sync_lock_release(&log_busy);
    log_last_line("FAULT of kind %08x at %P: the program ends itself here, so that the system does not take the fault (calls into the car's "
                  "libraries at that moment: %x; libraries at work: %x)", code, (uptr)info->record->address, part_inside, part_open);
    if (fault_leaving) fault_leaving();
    if (os.TerminateProcess) os.TerminateProcess(OWN_PROCESS, FAULT_CODE);
    return 0; /* reached only where the system has no function to end a program with */
}

int os_guard(void (*before_leaving)(void))
{
    fault_leaving = before_leaving;
    if (!os.AddVectoredExceptionHandler || !os.TerminateProcess) return 0;
    return os.AddVectoredExceptionHandler(1, (i32 (*)(FAULT_INFO *))RT_ENTRY(ridge_fault)) != NULL;
}

/* ---- memory ---- */

void *mem_get(uptr size)
{
    if (!os.VirtualAlloc || size == 0) return NULL;
    return os.VirtualAlloc(NULL, size, MEM_COMMIT_RESERVE, PAGE_READWRITE);
}

void mem_drop(void *block)
{
    if (block && os.VirtualFree) os.VirtualFree(block, 0, MEM_RELEASE);
}

/* ---- paths ---- */

wch path_program[PATH_CAP];
wch path_self[PATH_CAP];
wch path_data[PATH_CAP];
wch path_stick[PATH_CAP];
wch path_out[PATH_CAP];
#if !RIDGE_CE
static wch stick_given[PATH_CAP]; /* the folder that plays the stick in the PC build */
#endif

void path_join(wch *dst, i32 cap, const wch *folder, const wch *name)
{
    i32 n = wstr_copy(dst, cap, folder);
    if (n > 0 && dst[n - 1] != '\\' && n < cap - 1) {
        dst[n++] = '\\';
        dst[n] = 0;
    }
    while (*name == '\\') name++;
    wstr_copy(dst + n, cap - n, name);
}

int path_exists(const wch *path)
{
    return os.GetFileAttributesW && os.GetFileAttributesW(path) != ATTR_NONE;
}

int path_is_folder(const wch *path)
{
    u32 a = os.GetFileAttributesW ? os.GetFileAttributesW(path) : ATTR_NONE;
    return a != ATTR_NONE && (a & ATTR_DIRECTORY);
}

static int stick_has_marker(const wch *root)
{
    wch marker[PATH_CAP];
    path_join(marker, PATH_CAP, root, L"RIDGE");
    return path_is_folder(marker);
}

#if RIDGE_CE
/* Is this top-level folder the one the program itself is stored under? That is the unit's own
 * storage and never the stick, whatever it holds. */
static int own_volume(const wch *root)
{
    i32 i, n = wstr_len(root);
    for (i = 0; i < n; i++)
        if (wch_upper(path_program[i]) != wch_upper(root[i])) return 0;
    return path_program[n] == '\\' || path_program[n] == 0;
}
#endif

#if RIDGE_CE
/* The unit's own storage, as the built-in plan names it. A folder called RIDGE in one of these
 * is not a stick, whoever made it: the program writes nowhere in the unit but its own folder. */
static int unit_storage(const wch *root)
{
    static const wch own[][10] = {L"\\Windows", L"\\SD", L"\\SD2", L"\\HDD3", L"\\HDD4"};
    i32 i;
    for (i = 0; i < countof(own); i++)
        if (wstr_eq_nocase(root, own[i])) return 1;
    return 0;
}
#endif

/* Top folders that may stand for something that is not there: the network, and a developer's
 * PC. Nothing is asked about them, nothing below them is listed, and the stick is not looked
 * for in them. */
int os_unknown_place(const wch *name)
{
    return wstr_eq_nocase(name, L"Network") || wstr_eq_nocase(name, L"Release");
}

int paths_find_stick(void)
{
#if RIDGE_CE
    FIND_DATA found;
    HANDLE search;
    wch root[PATH_CAP];
    if (path_stick[0] && stick_has_marker(path_stick)) return 1;
    path_stick[0] = 0;
    if (!os.FindFirstFileW || !os.FindNextFileW || !os.FindClose) return 0;
    search = os.FindFirstFileW(L"\\*", &found);
    if (search == BAD_HANDLE) return 0;
    do {
        if (!(found.attributes & ATTR_DIRECTORY) || os_unknown_place(found.name)) continue;
        path_join(root, PATH_CAP, L"\\", found.name);
        if (own_volume(root) || unit_storage(root)) continue;
        if (stick_has_marker(root)) {
            wstr_copy(path_stick, PATH_CAP, root);
            break;
        }
    } while (os.FindNextFileW(search, &found));
    os.FindClose(search);
    return path_stick[0] != 0;
#else
    /* The same coming and going as on the unit: a stick whose marker is gone is forgotten,
     * and found again when the marker is back. */
    if (stick_given[0] && stick_has_marker(stick_given))
        wstr_copy(path_stick, PATH_CAP, stick_given);
    else
        path_stick[0] = 0;
    return path_stick[0] != 0;
#endif
}

void paths_init(const wch *stick_override)
{
    i32 n = 0, i;
    if (os.GetModuleFileNameW) n = (i32)os.GetModuleFileNameW(NULL, path_program, PATH_CAP - 1);
    path_program[n] = 0;
    wstr_copy(path_self, PATH_CAP, path_program);
    for (i = n - 1; i >= 0; i--)
        if (path_program[i] == '\\') {
            path_program[i] = 0;
            break;
        }
    /* A package keeps its program in ...\app and may write in ...\data beside it. When the system
     * does not say where the program is stored there is no such folder: "\data" at the unit's top
     * would be somewhere this program has no business writing. */
    path_data[0] = 0;
    if (path_program[0]) {
        wstr_copy(path_data, PATH_CAP, path_program);
        if (wstr_ends_nocase(path_data, L"\\app")) path_data[wstr_len(path_data) - 4] = 0;
        wstr_cat(path_data, PATH_CAP, L"\\data");
    }
    path_stick[0] = 0;
#if !RIDGE_CE
    stick_given[0] = 0;
    if (stick_override) wstr_copy(stick_given, PATH_CAP, stick_override);
#else
    (void)stick_override;
#endif
    if (!paths_find_stick()) path_stick[0] = 0;
}

/* ---- the output gate ---- */

static void make_levels(wch *path, i32 from)
{
    i32 i;
    if (!os.CreateDirectoryW) return;
    for (i = from; path[i]; i++)
        if (path[i] == '\\' && i > from) {
            path[i] = 0;
            os.CreateDirectoryW(path, NULL);
            path[i] = '\\';
        }
    os.CreateDirectoryW(path, NULL);
}

int out_no_room;

static int room_at(const wch *where, u32 bytes);

int out_begin(int stick_only)
{
    SYSTEMTIME now;
    wch base[PATH_CAP], name[40];
    i32 attempt, from;
    path_out[0] = 0;
    out_no_room = 0;
    paths_find_stick();
    if (stick_only && !path_stick[0]) return 0;
    if (path_stick[0]) {
        /* On the stick: a folder of its own for every run, named by the unit's clock. */
        memset(&now, 0, sizeof now);
        if (os.GetLocalTime) os.GetLocalTime(&now);
        path_join(base, PATH_CAP, path_stick, L"RIDGE\\out");
        from = wstr_len(path_stick) + 6; /* past "\\RIDGE": that folder is the stick's mark and is never made here */
        for (attempt = 0; attempt < 99; attempt++) {
            if (attempt == 0)
                wfmt(name, countof(name), "%04u%02u%02u-%02u%02u%02u", now.year, now.month, now.day, now.hour, now.minute, now.second);
            else
                wfmt(name, countof(name), "%04u%02u%02u-%02u%02u%02u-%u", now.year, now.month, now.day, now.hour, now.minute, now.second, attempt + 1);
            path_join(path_out, PATH_CAP, base, name);
            if (!path_exists(path_out)) break;
        }
        if (attempt == 99) { /* every name for this second is taken: do not write into someone else's folder */
            path_out[0] = 0;
            return 0;
        }
    } else {
        /* In the unit's own storage: always the same folder, so that one run replaces the last. */
        if (!path_data[0]) return 0;
        /* Nothing is made here, not even a folder, before the system has said that there is room.
         * The question is put about the folder the program is stored in: that one exists, which
         * the folder to be made does not yet, and it lies in the same storage. */
        if (room_at(path_program, UNIT_ROOM) != 1) {
            out_no_room = 1;
            return 0;
        }
        path_join(path_out, PATH_CAP, path_data, L"out\\latest");
        from = wstr_len(path_data);
        if (from > 5) from -= 5;    /* the data folder itself may not exist yet */
    }
    make_levels(path_out, from);
    if (!path_is_folder(path_out)) {
        path_out[0] = 0;
        return 0;
    }
    return 1;
}

int out_on_stick(void)
{
    i32 i, n = wstr_len(path_stick);
    if (n == 0 || path_out[0] == 0) return 0;
    for (i = 0; i < n; i++)
        if (wch_upper(path_out[i]) != wch_upper(path_stick[i])) return 0;
    return path_out[n] == '\\';
}

/* 1 enough, 0 not enough, -1 the system does not say. The question is put about the folder
 * itself, and if the system gives no answer about that, about the top folder it lies in: on the
 * unit the top folders are the storages, and those are what the system has been seen to answer
 * about (the report of T-0008). */
static int room_at(const wch *where, u32 bytes)
{
    u64 available = 0, total = 0, free_ = 0;
    wch top[PATH_CAP];
    i32 i;
    if (!where[0]) return 0;
    if (!os.GetDiskFreeSpaceExW) return -1;
    if (!os.GetDiskFreeSpaceExW(where, &available, &total, &free_)) {
        if (where[0] != '\\') return -1;
        for (i = 1; where[i] && where[i] != '\\' && i < PATH_CAP - 1; i++) {
        }
        if (!where[i]) return -1; /* it was a top folder already */
        memcpy(top, where, (uptr)i * sizeof(wch));
        top[i] = 0;
        available = 0;
        if (!os.GetDiskFreeSpaceExW(top, &available, &total, &free_)) return -1;
    }
    return available >= (u64)bytes;
}

static int room(u32 bytes)
{
    return room_at(path_out, bytes);
}

static u64 hold_room_left; /* how much this run may still write in the hold */

/* For the stick: when the system does not say, go on; a write that fails will tell. In the hold,
 * which is the unit's own storage: only what the system says there is room for, and no more than
 * the run has left of what the hold may take. */
int out_room(u32 bytes)
{
    if (out_in_hold()) return room(bytes) == 1 && (u64)bytes <= hold_room_left;
    return room(bytes) != 0;
}

void out_spent(u32 bytes)
{
    if (out_in_hold()) hold_room_left = hold_room_left > bytes ? hold_room_left - bytes : 0;
}

/* For the unit's own storage: when the system does not say, do not write. */
int out_room_known(u32 bytes)
{
    return room(bytes) == 1;
}

int out_contains(const wch *path)
{
    i32 i, n = wstr_len(path_out);
    if (n == 0) return 0;
    for (i = 0; i < n; i++)
        if (wch_upper(path[i]) != wch_upper(path_out[i])) return 0;
    return path[n] == '\\';
}

int out_plain(const wch *relative)
{
    i32 i;
    if (!relative[0] || relative[0] == '\\') return 0;
    for (i = 0; relative[i]; i++) {
        wch c = relative[i];
        if (c == ':' || c == '/') return 0;
        if (c == '.' && relative[i + 1] == '.') return 0;
        /* What the stick's file system does not take in a name. Met as a failed write, three of
         * these in a row would end a copy on a stick that has nothing wrong with it. */
        if (c < ' ' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return 0;
    }
    return 1;
}

int out_fits(const wch *relative)
{
    return path_out[0] && out_plain(relative) && wstr_len(path_out) + 1 + wstr_len(relative) < PATH_CAP;
}

int out_size_of(const wch *relative, u32 *size)
{
    wch full[PATH_CAP];
    FIND_DATA found;
    HANDLE search;
    if (!out_fits(relative) || !os.FindFirstFileW || !os.FindClose) return 0;
    path_join(full, PATH_CAP, path_out, relative);
    search = os.FindFirstFileW(full, &found);
    if (search == BAD_HANDLE) return 0;
    os.FindClose(search);
    if ((found.attributes & ATTR_DIRECTORY) || found.size_high) return 0;
    *size = found.size_low;
    return 1;
}

int out_make_folders(const wch *relative_file)
{
    wch full[PATH_CAP];
    i32 i, last = -1;
    if (!out_fits(relative_file)) return 0;
    path_join(full, PATH_CAP, path_out, relative_file);
    for (i = 0; full[i]; i++)
        if (full[i] == '\\') last = i;
    if (last <= wstr_len(path_out)) return 1;
    full[last] = 0;
    make_levels(full, wstr_len(path_out) + 1);
    return path_is_folder(full);
}

HANDLE out_create(const wch *relative)
{
    wch full[PATH_CAP];
    /* A name that would be cut short is refused: cut names can fall together into one file. */
    if (!os.CreateFileW || !out_fits(relative)) return BAD_HANDLE;
    path_join(full, PATH_CAP, path_out, relative);
    if (!out_contains(full)) return BAD_HANDLE;
    out_make_folders(relative);
    return os.CreateFileW(full, GENERIC_WRITE, SHARE_READ, NULL, CREATE_ALWAYS, ATTR_NORMAL, NULL);
}

/* ---- the hold ----
 *
 * While a phone session runs the unit cannot reach the stick: the car switches the other USB
 * devices off when it starts one (test T-0008). What the program reads during such a session is
 * held in a folder of its own, "hold", in the program's data folder, and is moved to the stick
 * when the stick is back (decisions D-059 and D-063). The frame: only that folder; at most
 * HOLD_CAP bytes in it; nothing made there unless the system says there is room; and what was
 * moved to the stick is removed from the unit once the copy has been read back and compared.
 *
 * The two functions that remove are the only ones in the program, and each asks hold_contains
 * first: nothing outside the hold can be removed through them, whatever path they are handed. */

wch path_hold[PATH_CAP];

static void hold_place(void)
{
    path_hold[0] = 0;
    if (path_data[0]) path_join(path_hold, PATH_CAP, path_data, L"hold");
}

/* Is this path strictly below the hold, written plainly, with nothing in it that steps out again? */
int hold_contains(const wch *path)
{
    i32 i, n;
    hold_place();
    n = wstr_len(path_hold);
    if (n == 0 || !path) return 0;
    for (i = 0; i < n; i++)
        if (wch_upper(path[i]) != wch_upper(path_hold[i])) return 0;
    if (path[n] != '\\' || !path[n + 1]) return 0;
    for (i = n; path[i]; i++) {
        if (path[i] == '/' || path[i] == ':' || path[i] == '*' || path[i] == '?') return 0;
        if (path[i] == '.' && path[i + 1] == '.') return 0;
        if (path[i] == '\\' && path[i + 1] == '\\') return 0;
    }
    return 1;
}

int hold_remove_file(const wch *path)
{
    if (!hold_contains(path) || !os.DeleteFileW) return 0;
    return os.DeleteFileW(path) != 0;
}

int hold_remove_folder(const wch *path)
{
    if (!hold_contains(path) || !os.RemoveDirectoryW) return 0;
    return os.RemoveDirectoryW(path) != 0;
}

/* How much lies below a folder of the hold, and in how many files. A run makes folders only a few
 * levels deep; deeper than HOLD_DEPTH nothing is looked at. */
static void hold_measure_in(const wch *folder, i32 depth, u64 *bytes, u32 *files)
{
    FIND_DATA found;
    HANDLE search;
    wch path[PATH_CAP];
    if (depth > HOLD_DEPTH || !os.FindFirstFileW || !os.FindNextFileW || !os.FindClose) return;
    path_join(path, PATH_CAP, folder, L"*");
    search = os.FindFirstFileW(path, &found);
    if (search == BAD_HANDLE) return;
    do {
        if (found.name[0] == '.' && (!found.name[1] || (found.name[1] == '.' && !found.name[2]))) continue;
        if (wstr_len(folder) + 1 + wstr_len(found.name) >= PATH_CAP) continue;
        path_join(path, PATH_CAP, folder, found.name);
        if (found.attributes & ATTR_DIRECTORY) {
            hold_measure_in(path, depth + 1, bytes, files);
        } else {
            *bytes += ((u64)found.size_high << 32) | found.size_low;
            ++*files;
        }
    } while (os.FindNextFileW(search, &found));
    os.FindClose(search);
}

void hold_measure(u64 *bytes, u32 *files)
{
    *bytes = 0;
    *files = 0;
    hold_place();
    if (path_hold[0] && path_is_folder(path_hold)) hold_measure_in(path_hold, 0, bytes, files);
}

int out_in_hold(void)
{
    return path_out[0] && hold_contains(path_out);
}

/* A folder of its own in the hold for one run, named by the unit's clock. 0 when there is no data
 * folder, when the system does not say there is room, or when the hold is as full as it may be;
 * out_no_room tells the last two from the first. */
int out_begin_hold(void)
{
    SYSTEMTIME now;
    wch name[40];
    u64 held = 0;
    u32 files = 0;
    i32 attempt, from;
    path_out[0] = 0;
    out_no_room = 0;
    hold_place();
    if (!path_hold[0]) return 0;
    if (room_at(path_program, UNIT_ROOM) != 1) {
        out_no_room = 1;
        return 0;
    }
    hold_measure(&held, &files);
    if (held >= HOLD_CAP) {
        out_no_room = 1;
        return 0;
    }
    hold_room_left = HOLD_CAP - held;
    memset(&now, 0, sizeof now);
    if (os.GetLocalTime) os.GetLocalTime(&now);
    for (attempt = 0; attempt < 99; attempt++) {
        if (attempt == 0)
            wfmt(name, countof(name), "%04u%02u%02u-%02u%02u%02u", now.year, now.month, now.day, now.hour, now.minute, now.second);
        else
            wfmt(name, countof(name), "%04u%02u%02u-%02u%02u%02u-%u", now.year, now.month, now.day, now.hour, now.minute, now.second, attempt + 1);
        path_join(path_out, PATH_CAP, path_hold, name);
        if (!path_exists(path_out)) break;
    }
    if (attempt == 99) {
        path_out[0] = 0;
        return 0;
    }
    from = wstr_len(path_data);
    if (from > 5) from -= 5; /* the data folder itself may not exist yet */
    make_levels(path_out, from);
    if (!path_is_folder(path_out)) {
        path_out[0] = 0;
        return 0;
    }
    return 1;
}

/* ---- the logs of runs without a stick (from version 0.10) ----
 *
 * Until version 0.10 nothing left the hold but what had been read back from a stick. A program that runs at every drive
 * with no stick in the car writes a log at every drive, and a stick may never come: so the folders of such runs, and only
 * those, are removed when there are too many of them. A run without a stick says what it is with a file of its own in its
 * folder (the marker); a folder without that file is some stick's work that waits for its stick, and is never touched
 * here. Both removers ask hold_contains, as before. */
#define TRIM_FOLDERS 64

/* Does the first name come after the second, letter by letter? The folders' names are their times. */
static int folder_after(const wch *a, const wch *b)
{
    for (; *a && *a == *b; a++, b++) {
    }
    return *a > *b;
}

static void hold_remove_below(const wch *folder, i32 depth)
{
    FIND_DATA found;
    HANDLE search;
    wch path[PATH_CAP];
    if (depth > HOLD_DEPTH || !os.FindFirstFileW || !os.FindNextFileW || !os.FindClose) return;
    path_join(path, PATH_CAP, folder, L"*");
    search = os.FindFirstFileW(path, &found);
    if (search == BAD_HANDLE) return;
    do {
        if (found.name[0] == '.' && (!found.name[1] || (found.name[1] == '.' && !found.name[2]))) continue;
        if (wstr_len(folder) + 1 + wstr_len(found.name) >= PATH_CAP) continue;
        path_join(path, PATH_CAP, folder, found.name);
        if (found.attributes & ATTR_DIRECTORY) {
            hold_remove_below(path, depth + 1);
            hold_remove_folder(path);
        } else {
            hold_remove_file(path);
        }
    } while (os.FindNextFileW(search, &found));
    os.FindClose(search);
}

u32 hold_trim(const wch *marker, u32 folders_most, u32 bytes_most)
{
    static wch names[TRIM_FOLDERS][40]; /* large: kept off the stack; only the start the car made calls this */
    static u32 sizes[TRIM_FOLDERS];
    FIND_DATA found;
    HANDLE search;
    wch path[PATH_CAP], inside[PATH_CAP];
    u32 count = 0, removed = 0, kept = 0, sum = 0, i, k;
    hold_place();
    if (!path_hold[0] || !path_is_folder(path_hold) || !os.FindFirstFileW || !os.FindNextFileW || !os.FindClose) return 0;
    path_join(path, PATH_CAP, path_hold, L"*");
    search = os.FindFirstFileW(path, &found);
    if (search == BAD_HANDLE) return 0;
    do {
        u64 bytes = 0;
        u32 files = 0;
        if (!(found.attributes & ATTR_DIRECTORY) || found.name[0] == '.' || wstr_len(found.name) >= 40) continue;
        if (wstr_len(path_hold) + wstr_len(found.name) + wstr_len(marker) + 3 >= PATH_CAP) continue;
        path_join(path, PATH_CAP, path_hold, found.name);
        path_join(inside, PATH_CAP, path, marker);
        if (!path_exists(inside)) continue; /* not a run without a stick: never touched here */
        hold_measure_in(path, 1, &bytes, &files);
        /* Kept in the order of their names, which are their times: the place is found from the end. */
        if (count == TRIM_FOLDERS) { /* more than this are never there; if they are, the ones looked at last are left for the next start */
            continue;
        }
        for (i = count; i > 0 && folder_after(names[i - 1], found.name); i--) {
            wstr_copy(names[i], 40, names[i - 1]);
            sizes[i] = sizes[i - 1];
        }
        wstr_copy(names[i], 40, found.name);
        sizes[i] = bytes > 0xFFFFFFFFu ? 0xFFFFFFFFu : (u32)bytes;
        count++;
    } while (os.FindNextFileW(search, &found));
    os.FindClose(search);
    /* From the newest back: how many are kept. */
    for (k = count; k > 0; k--) {
        if (kept >= folders_most || sizes[k - 1] > bytes_most || sum > bytes_most - sizes[k - 1]) break;
        sum += sizes[k - 1];
        kept++;
    }
    for (i = 0; i + kept < count; i++) {
        path_join(path, PATH_CAP, path_hold, names[i]);
        /* Its log first: a folder whose log another copy of this program still writes is left whole, marker and all, and is
         * met again by a later start. */
        path_join(inside, PATH_CAP, path, L"ridge.log");
        if (path_exists(inside) && !hold_remove_file(inside)) continue;
        hold_remove_below(path, 1);
        if (hold_remove_folder(path)) removed++;
    }
    return removed;
}

/* ---- small records in the data folder (from version 0.10; home.c) ---- */

static void data_place(const wch *name, wch *path)
{
    i32 i;
    path[0] = 0;
    if (!path_data[0] || !name || !name[0]) return;
    for (i = 0; name[i]; i++)
        if (name[i] == '\\' || name[i] == '/' || name[i] == ':' || (name[i] == '.' && name[i + 1] == '.')) return; /* a plain name and nothing else */
    if (wstr_len(path_data) + 1 + i >= PATH_CAP) return;
    path_join(path, PATH_CAP, path_data, name);
}

HANDLE data_create(const wch *name)
{
    wch path[PATH_CAP], folder[PATH_CAP];
    i32 from;
    data_place(name, path);
    if (!path[0] || !os.CreateFileW) return BAD_HANDLE;
    if (!path_is_folder(path_data)) {
        /* The data folder is the program's to make, beside its own; nothing above it is made. */
        wstr_copy(folder, PATH_CAP, path_data);
        from = wstr_len(folder);
        if (from > 5) from -= 5;
        make_levels(folder, from);
        if (!path_is_folder(path_data)) return BAD_HANDLE;
    }
    return os.CreateFileW(path, GENERIC_WRITE, SHARE_READ, NULL, CREATE_ALWAYS, ATTR_NORMAL, NULL);
}

i32 data_load(const wch *name, char *buffer, i32 cap)
{
    wch path[PATH_CAP];
    data_place(name, path);
    if (!path[0]) return -1;
    return file_load(path, buffer, cap);
}

int data_there(const wch *name)
{
    wch path[PATH_CAP];
    data_place(name, path);
    return path[0] && path_exists(path);
}


/* The unit's own clock as one number. It is what the names of the output folders are made from; here it is the seconds since
 * the year 2000 began, for telling one stretch of the unit being up from the next (home.c). A clock that stands before the
 * year 2001 is one that has not been set, and counts as none. */
u32 os_clock(void)
{
    static const u16 before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    SYSTEMTIME now;
    u32 years, days;
    memset(&now, 0, sizeof now);
    if (!os.GetLocalTime) return 0;
    os.GetLocalTime(&now);
    if (now.year < 2001 || now.year > 2099 || now.month < 1 || now.month > 12 || now.day < 1 || now.day > 31 || now.hour > 23 || now.minute > 59 ||
        now.second > 61)
        return 0;
    years = now.year - 2000u;
    days = years * 365u + (years + 3u) / 4u + before[now.month - 1] + (now.day - 1u);
    if ((now.year % 4u) == 0 && now.month > 2) days++;
    return days * 86400u + now.hour * 3600u + now.minute * 60u + now.second;
}

/* ---- the log's copy in the unit ----
 *
 * The start that shows the face lives through a phone session, and during one the stick is away.
 * In test T-0011 what the car told the face then, and how the face ended, was written nowhere:
 * the lines waited in memory for a stick that came back after the program was gone. So a run
 * that asks for it (log_keeps_a_copy) has, while its log has no file and its folder on the stick
 * cannot be reached, a copy of the waiting lines in the hold: the file ridge.log in a folder
 * named after its folder on the stick, with "-face" behind. The file is written anew, whole, at
 * every line, and closed again, so that the
 * bringing out (hold.c) can take it at any moment; a line that comes after it was taken makes
 * the file again with everything in it. It holds the first lines of the run and what waits in
 * memory, and no more, and at most LOG_COPY_SPENT bytes are written for it in one run. The hold's frame is kept: only below the
 * hold, and only when the system says there is room. */
#define LOG_COPY_SPENT (4u * 1024u * 1024u)

static wch log_copy_path[PATH_CAP];
static u32 log_copy_spent;

void log_keeps_a_copy(void)
{
    wch name[64];
    i32 i, last = -1;
    log_copy_path[0] = 0;
    hold_place();
    if (!path_hold[0] || !path_out[0] || out_in_hold()) return;
    for (i = 0; path_out[i]; i++)
        if (path_out[i] == '\\') last = i;
    if (last < 0 || !path_out[last + 1] || wstr_len(path_out + last + 1) + 6 >= countof(name)) return;
    wstr_copy(name, countof(name), path_out + last + 1);
    wstr_cat(name, countof(name), L"-face");
    if (wstr_len(path_hold) + 1 + wstr_len(name) + 11 >= PATH_CAP) return;
    path_join(log_copy_path, PATH_CAP, path_hold, name);
    wstr_cat(log_copy_path, PATH_CAP, L"\\ridge.log");
    if (!hold_contains(log_copy_path)) log_copy_path[0] = 0;
}

/* Called with the log held, after a line that found no file. Writes no line of its own. */
static void log_copy_write(void)
{
    static const char head[] =
        "            (kept in the unit while the run's folder on the stick could not be reached: the first lines of the run, and after the rule what came later)\r\n";
    static const char rule[] = "            (the lines above are from the start of this run; the ones below waited in memory)\r\n";
    static const char gap[] = "            (lines are missing here: the memory they waited in was full)\r\n";
    wch folder[PATH_CAP];
    HANDLE file;
    u32 done, size;
    i32 i, last = -1, from;
    if (!log_copy_path[0] || !os.CreateFileW || !os.WriteFile || !os.CloseHandle) return;
    if (path_is_folder(path_out)) return; /* the stick is there again: the next file on it takes these lines */
    size = (u32)(log_start_used + log_used) + (u32)sizeof head + (u32)sizeof rule + (u32)sizeof gap;
    if (log_copy_spent + size > LOG_COPY_SPENT) return;
    if (room_at(path_program, UNIT_ROOM) != 1) return;
    wstr_copy(folder, PATH_CAP, log_copy_path);
    for (i = 0; folder[i]; i++)
        if (folder[i] == '\\') last = i;
    if (last < 0) return;
    folder[last] = 0;
    if (!path_is_folder(folder)) {
        from = wstr_len(path_data);
        if (from > 5) from -= 5; /* the data folder itself may not exist yet */
        make_levels(folder, from);
    }
    file = os.CreateFileW(log_copy_path, GENERIC_WRITE, SHARE_READ, NULL, CREATE_ALWAYS, ATTR_NORMAL, NULL);
    if (file == BAD_HANDLE) return;
    os.WriteFile(file, head, (u32)sizeof head - 1, &done, NULL);
    if (log_start_used) os.WriteFile(file, log_start, (u32)log_start_used, &done, NULL);
    if (log_used) {
        /* Once the log has had a file, a line stands in one of the two and never in both (log_line). */
        os.WriteFile(file, rule, (u32)sizeof rule - 1, &done, NULL);
        os.WriteFile(file, log_memory, (u32)log_used, &done, NULL);
    }
    if (log_lost) os.WriteFile(file, gap, (u32)sizeof gap - 1, &done, NULL);
    os.CloseHandle(file);
    log_copy_spent += size;
}

/* ---- the word about the work ---- */

static void status_place(wch *path)
{
    path[0] = 0;
    if (path_data[0]) path_join(path, PATH_CAP, path_data, L"status.txt");
}

HANDLE status_create(void)
{
    wch path[PATH_CAP], folder[PATH_CAP];
    i32 from;
    status_place(path);
    if (!path[0] || !os.CreateFileW) return BAD_HANDLE;
    if (!path_is_folder(path_data)) {
        /* The data folder is the program's to make, beside its own; nothing above it is made. */
        wstr_copy(folder, PATH_CAP, path_data);
        from = wstr_len(folder);
        if (from > 5) from -= 5;
        make_levels(folder, from);
        if (!path_is_folder(path_data)) return BAD_HANDLE;
    }
    return os.CreateFileW(path, GENERIC_WRITE, SHARE_READ, NULL, CREATE_ALWAYS, ATTR_NORMAL, NULL);
}

i32 status_load(char *buffer, i32 cap)
{
    wch path[PATH_CAP];
    status_place(path);
    if (!path[0]) return -1;
    return file_load(path, buffer, cap);
}

/* The word a face leaves for the work about where it stands (jobs.h, Front): front.txt beside status.txt. */
HANDLE front_create(void)
{
    wch path[PATH_CAP];
    path[0] = 0;
    if (!path_data[0] || !os.CreateFileW || !path_is_folder(path_data)) return BAD_HANDLE; /* the work made the folder for its own word; without it no face is shown at all */
    path_join(path, PATH_CAP, path_data, L"front.txt");
    return os.CreateFileW(path, GENERIC_WRITE, SHARE_READ, NULL, CREATE_ALWAYS, ATTR_NORMAL, NULL);
}

i32 front_load(char *buffer, i32 cap)
{
    wch path[PATH_CAP];
    if (!path_data[0]) return -1;
    path_join(path, PATH_CAP, path_data, L"front.txt");
    return file_load(path, buffer, cap);
}

/* ---- the marks of parts that call into a library of the car's for the first time ----
 *
 * The decoder, the drawing inside Qt's own drawing and the touch library are called from the face as they were read to be called,
 * and none of that has run in a car when it first does. If such a call faults, the program's own fault handler ends the program:
 * the face is gone, and the car starts a new one at the next touch of the tile, which would call the same thing again.
 *
 * So each such part says when a call into its library is being made (part_enter, part_leave) and while its library has threads
 * or state of its own in this program (part_opened). The fault handler, on its way out, leaves a mark in the program's own folder
 * for the part a call was being made into on the thread that faulted; if none was, for the parts that were open (parts.c says
 * which, and how the second picture's part is kept from taking the first picture's with it). Nothing else sets a mark: a face that
 * the car ends, or that ends in order, leaves none. A face that finds a mark at its start leaves that part out: the rest of the
 * picture is shown, and the picture says which part was left out. The marks are taken away when a plan begins the keeper anew. */

static void part_place(const char *part, wch *path)
{
    wch name[40];
    path[0] = 0;
    if (!path_data[0]) return;
    wfmt(name, countof(name), "trying-%s.txt", part);
    path_join(path, PATH_CAP, path_data, name);
}

/* 1 when the mark of that part stands: a fault ended the program while that part was at work, and no plan has begun the keeper since. */
int part_marked(const char *part)
{
    wch path[PATH_CAP];
    char text[16];
    part_place(part, path);
    if (!path[0]) return 0;
    return file_load(path, text, (i32)sizeof text) >= 5 && memcmp(text, "began", 5) == 0;
}

/* The mark set (by the fault handler, on its way out) or taken away (a plan begins the keeper anew). */
void part_mark(const char *part, int on)
{
    wch path[PATH_CAP];
    HANDLE file;
    part_place(part, path);
    if (!path[0] || !os.CreateFileW || !path_is_folder(path_data)) return;
    if (!on && !path_exists(path)) return; /* nothing to take away */
    file = os.CreateFileW(path, GENERIC_WRITE, SHARE_READ, NULL, CREATE_ALWAYS, ATTR_NORMAL, NULL);
    if (file == BAD_HANDLE) return;
    file_write(file, on ? "began\r\n" : "held\r\n", on ? 7u : 6u);
    if (os.FlushFileBuffers) os.FlushFileBuffers(file);
    file_close(file);
}

/* On the way out after a fault of this program's own (called from what the fault handler is handed, app.c, on the thread that
 * faulted): the mark of each part the fault is laid to (parts.c). */
void part_fault_marks(void)
{
    u32 which = part_blamed();
    if (which & (PART_DECODE | PART_DECODE_OUT)) part_mark("decode", 1);
    if (which & PART_DRAW) part_mark("draw", 1);
    if (which & PART_TOUCH) part_mark("touch", 1);
    if (which & (PART_SECOND | PART_SECOND_OUT | PART_SECOND_SHOW)) part_mark("second", 1);
}

/* ---- the word about what was changed in memory ----
 *
 * When the program has changed words in the memory of another program (change.inc), it keeps
 * what it changed, and what stood there before, in one more small file in its data folder,
 * changed.txt: so that a later start can put the words back without the unit being restarted.
 * The file is made only by a run that changes something, is written anew, whole, at every change,
 * and is written empty when everything has been put back. A restart of the unit makes what it
 * says untrue; whoever puts words back checks each one before it is touched. */
/* The record of changed words is kept in two files that are written in turn (change.inc, rule 7).
 * A third, planes.txt, says which plane of the display unit the program has moved, and where it
 * was (planes.inc). A fourth, phone.txt, is the keeper's record of what it has changed in the car's
 * phone program that does not heal by itself (phone.c, rule 6). A fifth, faceleft.txt (from version
 * 0.8.3), holds the name of the start whose face the car last ended in order (app.c, first_face_left). A sixth and a
 * seventh, second.txt and second.2.txt (from version 0.9), are the second keeper's record, written in turn (second.c, rule 7);
 * an eighth and a ninth, plane2.txt and plane2.2.txt, written in turn, hold the car's own two addresses of the driver display's plane, and
 * this program's own that may stand in it, while it is led away (plane2.inc, rule D). */
static void changes_place(int which, wch *path)
{
    path[0] = 0;
    if (path_data[0])
        path_join(path, PATH_CAP, path_data,
                  which == 9 ? L"plane2.2.txt" : which == 8 ? L"plane2.txt" : which == 7 ? L"second.2.txt" : which == 6 ? L"second.txt" : which == 5 ? L"faceleft.txt"
                             : which == 4 ? L"phone.2.txt" : which == 3 ? L"phone.txt" : which == 2 ? L"planes.txt" : which ? L"changed.2.txt" : L"changed.txt");
}

int changes_there(int which)
{
    wch path[PATH_CAP];
    changes_place(which, path);
    return path[0] && path_exists(path);
}

HANDLE changes_create(int which)
{
    wch path[PATH_CAP], folder[PATH_CAP];
    i32 from;
    changes_place(which, path);
    if (!path[0] || !os.CreateFileW) return BAD_HANDLE;
    if (!path_is_folder(path_data)) {
        wstr_copy(folder, PATH_CAP, path_data);
        from = wstr_len(folder);
        if (from > 5) from -= 5;
        make_levels(folder, from);
        if (!path_is_folder(path_data)) return BAD_HANDLE;
    }
    return os.CreateFileW(path, GENERIC_WRITE, SHARE_READ, NULL, CREATE_ALWAYS, ATTR_NORMAL, NULL);
}

i32 changes_load(int which, char *buffer, i32 cap)
{
    wch path[PATH_CAP];
    changes_place(which, path);
    if (!path[0]) return -1;
    return file_load(path, buffer, cap);
}

int writer_open(Writer *w, const wch *relative)
{
    w->file = out_create(relative);
    w->used = 0;
    w->failed = 0;
    w->bytes = 0;
    return w->file != BAD_HANDLE;
}

static void writer_flush(Writer *w)
{
    if (w->used && w->file != BAD_HANDLE && !w->failed) {
        if (file_write(w->file, w->buffer, (u32)w->used))
            w->bytes += (u32)w->used;
        else
            w->failed++;
    }
    w->used = 0;
}

void writer_bytes(Writer *w, const void *data, i32 n)
{
    const u8 *p = (const u8 *)data;
    while (n > 0) {
        i32 room = (i32)sizeof w->buffer - w->used, take = n < room ? n : room;
        memcpy(w->buffer + w->used, p, (uptr)take);
        w->used += take;
        p += take;
        n -= take;
        if (w->used == (i32)sizeof w->buffer) writer_flush(w);
    }
}

void writer_put(Writer *w, const char *format, ...)
{
    char line[900];
    __builtin_va_list args;
    i32 n;
    __builtin_va_start(args, format);
    n = fmt_v(line, (i32)sizeof line, format, args);
    __builtin_va_end(args);
    if (n >= (i32)sizeof line - 1) {
        /* Too long for one line of the file: cut it at a whole character and keep the line ending. */
        i32 cut = (i32)sizeof line - 6;
        while (cut > 0 && ((u8)line[cut] & 0xC0) == 0x80) cut--;
        memcpy(line + cut, "...\r\n", 6);
        n = cut + 5;
    }
    writer_bytes(w, line, n);
}

void writer_sync(Writer *w)
{
    writer_flush(w);
    if (w->file != BAD_HANDLE && os.FlushFileBuffers) os.FlushFileBuffers(w->file);
}

void writer_close(Writer *w)
{
    writer_flush(w);
    /* A flush the system refuses, with the folder gone: the stick was taken out, and what the
     * system took into its own memory never reached it. */
    if (w->file != BAD_HANDLE && !out_close(w->file) && !path_is_folder(path_out)) w->failed++;
    w->file = BAD_HANDLE;
}

/* ---- reading and writing through handles ---- */

HANDLE file_open(const wch *path)
{
    if (!os.CreateFileW) return BAD_HANDLE;
    return os.CreateFileW(path, GENERIC_READ, SHARE_READ | SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
}

i32 file_read(HANDLE file, void *buffer, u32 n)
{
    u32 done = 0;
    if (!os.ReadFile || !os.ReadFile(file, buffer, n, &done, NULL)) return -1;
    return (i32)done;
}

int file_write(HANDLE file, const void *buffer, u32 n)
{
    u32 done = 0;
    return os.WriteFile && os.WriteFile(file, buffer, n, &done, NULL) && done == n;
}

void file_close(HANDLE file)
{
    if (file != BAD_HANDLE && os.CloseHandle) os.CloseHandle(file);
}

int out_close(HANDLE file)
{
    int flushed = 1;
    if (file == BAD_HANDLE) return 1;
    if (os.FlushFileBuffers && !os.FlushFileBuffers(file)) flushed = 0;
    if (os.CloseHandle) os.CloseHandle(file);
    return flushed;
}

i32 file_load(const wch *path, char *buffer, i32 cap)
{
    HANDLE f = file_open(path);
    i32 n;
    if (f == BAD_HANDLE) return -1;
    n = file_read(f, buffer, (u32)(cap - 1));
    file_close(f);
    if (n < 0) n = 0;
    buffer[n] = 0;
    return n;
}
