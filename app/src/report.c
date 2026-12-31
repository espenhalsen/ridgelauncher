/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The system report: everything that can be learned by asking the system,
 * written as plain text. Four files: report.txt, registry.txt, tree.txt and
 * windows.txt. Every call in here reads; none of them changes anything on the
 * unit, and in the unit build none of them goes near drawing (decision D-051). */
#include "jobs.h"
#if RIDGE_SCREEN
#include "text.h"
#include "ui.h"
#endif

#if RIDGE_CE
#define SNAP_EXTRA SNAP_NO_HEAPS
#else
#define SNAP_EXTRA 0u
#endif

static Writer w;
static Writer windows; /* windows.txt */
static u8 first_process_bytes[64];

static void section(const char *title)
{
    writer_sync(&w); /* what is written so far survives if the program is stopped in the next part */
    writer_put(&w, "\r\n== %s ==\r\n", title);
    log_line("report: %s", title); /* if the unit stops answering in one of the parts, the log says which */
}

/* ---- what runs ---- */

int process_list_more;

i32 process_list(ProcessInfo *out, i32 cap)
{
    PROCESS_ENTRY e;
    HANDLE snapshot;
    i32 n = 0;
    u32 turns = 0;
    process_list_more = 0;
    if (!os.CreateToolhelp32Snapshot || !os.Process32First || !os.Process32Next) return 0;
    snapshot = os.CreateToolhelp32Snapshot(SNAP_PROCESSES | SNAP_EXTRA, 0);
    if (snapshot == BAD_HANDLE || !snapshot) {
        /* Never run on a unit before version 0.2: if it is refused, the stick must say with what. */
        log_line("report: the list of programs could not be had: flags %x, error %u", (u32)(SNAP_PROCESSES | SNAP_EXTRA), os.GetLastError ? os.GetLastError() : 0);
        return 0;
    }
#if !RIDGE_CE
    /* A PC runs more programs than the list holds; make sure this one is in it. */
    if (os.GetCurrentProcessId && cap > 0) {
        out[0].process_id = os.GetCurrentProcessId();
        out[0].threads = 0;
        out[0].base = 0;
        out[0].exe[0] = 0;
        if (os.GetModuleFileNameW) os.GetModuleFileNameW(NULL, out[0].exe, PATH_CAP - 1);
        n = 1;
    }
#endif
    memset(&e, 0, sizeof e);
    e.size = sizeof e;
    if (os.Process32First(snapshot, &e)) {
        memcpy(first_process_bytes, &e, sizeof first_process_bytes);
        do {
            if (n < cap) {
                out[n].process_id = e.process_id;
                out[n].threads = e.threads;
#if RIDGE_CE
                out[n].base = e.memory_base;
#else
                out[n].base = 0;
#endif
                wstr_copy(out[n].exe, PATH_CAP, e.exe);
                n++;
            } else {
                process_list_more = 1; /* more programs run than the list holds */
            }
            e.size = sizeof e;
        } while (++turns < 4096 && os.Process32Next(snapshot, &e)); /* a list that never ends is not followed for ever */
    } else {
        log_line("report: the list of programs gave no first entry: error %u", os.GetLastError ? os.GetLastError() : 0);
    }
    if (os.CloseSnapshot) os.CloseSnapshot(snapshot);
    return n;
}

static u32 module_list_errors; /* how many refusals have been written to the log: a few say it, hundreds say no more */

i32 module_list(u32 process_id, int (*each)(const MODULE_ENTRY *module, void *argument), void *argument)
{
    /* Large, and kept off the stack: so one entry for the whole program, and ONE THREAD AT A TIME lists into it. Until version
     * 0.10 nothing saw to that, and three threads list: the keeper of the phone picture, the second keeper and the plan. Two at
     * the same moment, and one thread's test of a name was followed by the base and size the other's call had just written:
     * for the second keeper a false "the phone link's library is not as this program knows it", which is final for that phone
     * program (the reader of 2026-12-31, finding 4). The two keepers list at the same moment exactly when both have just found
     * a new phone program, and a program that runs without a stick begins both in the same second. */
    static MODULE_ENTRY e;
    static volatile i32 listing;
    HANDLE snapshot;
    i32 n = 0;
    u32 turns = 0;
    if (!os.CreateToolhelp32Snapshot || !os.Module32First || !os.Module32Next) return -1;
    while (__sync_lock_test_and_set(&listing, 1)) os_sleep(1);
    snapshot = os.CreateToolhelp32Snapshot(SNAP_MODULES | SNAP_EXTRA, process_id);
    if (snapshot == BAD_HANDLE || !snapshot) { /* the list cannot be had, which is not the same as an empty one */
        __sync_lock_release(&listing);
        if (module_list_errors++ < 12) log_line("report: the list of libraries of %08x could not be had: error %u", process_id, os.GetLastError ? os.GetLastError() : 0);
        return -1;
    }
    memset(&e, 0, sizeof e);
    e.size = sizeof e;
    if (os.Module32First(snapshot, &e)) {
        do {
            n++;
            if (!each(&e, argument)) break;
            e.size = sizeof e;
        } while (++turns < 8192 && os.Module32Next(snapshot, &e));
    }
    if (os.CloseSnapshot) os.CloseSnapshot(snapshot);
    __sync_lock_release(&listing);
    return n;
}

static int write_module(const MODULE_ENTRY *m, void *argument)
{
    writer_put(&w, "  %P  %8u  %w  %w\r\n", (uptr)m->base, m->base_size, m->name, m->path);
    return 1;
}

static void write_processes(void)
{
    static ProcessInfo list[PROGRAM_LIST];
    i32 i, n;
    section("processes"); /* before the list is asked for: if the unit stops in that call, the log says where */
    if (copy_careful) {
        /* A run before this one was cut short, and what cut it is not known. Asking the system about
         * every program is one of the things that had never run on a unit: this run leaves it out. */
        writer_put(&w, "(left out: the piece of work before this one on the stick was cut short)\r\n");
        return;
    }
    n = process_list(list, countof(list));
    writer_put(&w, "%d processes%s. Columns: id, threads, base address, program.\r\n", n,
               process_list_more ? " (the list is full: more are running)" : "");
    for (i = 0; i < n; i++)
        writer_put(&w, "%08x  %3u  %P  %w\r\n", list[i].process_id, list[i].threads, list[i].base, list[i].exe);
    writer_put(&w, "first entry as the system returned it:");
    for (i = 0; i < (i32)sizeof first_process_bytes; i++) writer_put(&w, " %02x", first_process_bytes[i]);
    writer_put(&w, "\r\n");

    section("modules by process");
    writer_put(&w, "Columns: base address, size, name, path.\r\n");
    for (i = 0; i < n && !job_should_stop(); i++) {
#if !RIDGE_CE
        if (i > 0) break; /* on the PC only this program's own, which is first in the list */
#endif
        job_alive();
        writer_put(&w, "%w (%08x)\r\n", list[i].exe, list[i].process_id);
        writer_sync(&w);
        log_line("report: libraries of %w (%08x)", list[i].exe, list[i].process_id);
        {
            i32 libraries = module_list(list[i].process_id, write_module, NULL);
            if (libraries < 0)
                writer_put(&w, "  (no list)\r\n");
            else if (libraries == 0)
                writer_put(&w, "  (the list is empty)\r\n");
        }
    }
}

/* ---- windows.txt ----
 *
 * What the window system holds: which programs own windows, of what class, where, how large,
 * shown or hidden. Every question here is answered by the window system from its own tables.
 * None sends a message to another program's window (a window's title would, so titles are not
 * asked for), none draws, none changes anything.
 *
 * It is still the last thing a run does, in a file of its own. These calls have never run on a
 * unit, and the one time this program went near the unit's display the unit went down (test
 * T-0006). So everything else is on the stick first, and a line is written and flushed before
 * each step, so that the last line on the stick names the call if the unit goes down here. */

#define WINDOWS_KEPT 256

static HANDLE window_kept[WINDOWS_KEPT];
static volatile i32 window_kept_count, window_calls;
static i32 window_budget;

/* Called by the system once for every top-level window; on the unit through its stub. It keeps
 * the handle and does nothing else. It asks the system nothing and writes nothing: the system is
 * in the middle of its own work while it calls, and may be holding what other programs wait for. */
i32 ridge_each_window(HANDLE window, iptr argument)
{
    window_calls++;
    if (window_kept_count >= WINDOWS_KEPT) return 0;
    window_kept[window_kept_count++] = window;
    return 1;
}

static void write_window(HANDLE window, i32 depth)
{
    wch class_[64];
    RECT r;
    u32 process_id = 0, thread_id = 0;
    HANDLE child;
    if (window_budget <= 0) return;
    window_budget--;
    job_alive();
    class_[0] = 0;
    memset(&r, 0, sizeof r);
    if (os.GetClassNameW) os.GetClassNameW(window, class_, countof(class_));
    if (os.GetWindowRect) os.GetWindowRect(window, &r);
    if (os.GetWindowThreadProcessId) thread_id = os.GetWindowThreadProcessId(window, &process_id);
    writer_put(&windows, "%s%P  process %08x  thread %08x  %s  (%d,%d) %d x %d  style %08x %08x  owner %P  class \"%w\"\r\n",
               depth == 0 ? "" : depth == 1 ? "  " : depth == 2 ? "    " : "      ", (uptr)window, process_id, thread_id,
               os.IsWindowVisible && os.IsWindowVisible(window) ? "shown " : "hidden", r.left, r.top,
               r.right - r.left, r.bottom - r.top, os.GetWindowLongW ? (u32)os.GetWindowLongW(window, GWL_STYLE) : 0,
               os.GetWindowLongW ? (u32)os.GetWindowLongW(window, GWL_EXSTYLE) : 0,
               os.GetWindow ? (uptr)os.GetWindow(window, GW_OWNER) : 0, class_);
    if (depth >= 3 || !os.GetWindow) return;
    for (child = os.GetWindow(window, GW_CHILD); child && window_budget > 0; child = os.GetWindow(child, GW_HWNDNEXT))
        write_window(child, depth + 1);
}

void report_write_windows(void)
{
    static const i32 numbers[] = {0, 1, 76, 77, 78, 79, 80}; /* the screen; the whole desktop; how many screens */
    wch text[160];
    i32 i, listed;
    if (!os.EnumWindows) return;
    job_current(L"Systemrapport: vinduer");
    if (!writer_open(&windows, L"windows.txt")) {
        job_item(0);
        job_own_file_failed("windows.txt");
        return;
    }
    log_line("windows: everything else is written; from here on the window system is asked, and only asked");
    if (os.GetSystemMetrics) {
        log_line("windows: asking for the screen's numbers");
        writer_put(&windows, "The screen as the window system gives it: %d x %d.\r\n", os.GetSystemMetrics(SM_CXSCREEN),
                   os.GetSystemMetrics(SM_CYSCREEN));
        writer_put(&windows, "Its numbers 0, 1, 76 to 80 (screen; the whole desktop's corner and size; how many screens):");
        for (i = 0; i < countof(numbers); i++) writer_put(&windows, " %d", os.GetSystemMetrics(numbers[i]));
        writer_put(&windows, "\r\n");
        writer_sync(&windows);
    }
    if (os.SystemParametersInfoW) {
        log_line("windows: asking for the two descriptions of the platform");
        text[0] = 0;
        if (os.SystemParametersInfoW(SPI_GETPLATFORMTYPE, countof(text), text, 0)) writer_put(&windows, "platform type: %w\r\n", text);
        text[0] = 0;
        if (os.SystemParametersInfoW(SPI_GETOEMINFO, countof(text), text, 0)) writer_put(&windows, "maker's description: %w\r\n", text);
        writer_sync(&windows);
    }
    if (os.GetForegroundWindow) {
        log_line("windows: asking which window is in front");
        writer_put(&windows, "In front: %P\r\n", (uptr)os.GetForegroundWindow());
    }
    writer_put(&windows, "Top-level windows from front to back, with up to three levels of windows inside them.\r\n");
    writer_put(&windows, "Columns: handle, owning program, its thread, shown or hidden, place and size, two style words, owner, class.\r\n");
    writer_put(&windows, "Titles are not asked for: that question waits on the window's own program, which may never answer.\r\n");
    writer_sync(&windows);
    log_line("windows: listing");
    window_kept_count = window_calls = 0;
    listed = os.EnumWindows((i32 (*)(HANDLE, iptr))RT_ENTRY(ridge_each_window), 0);
    log_line("windows: the list function returned %d after %d calls of our callback", listed, window_calls);
    if (window_calls > window_kept_count)
        writer_put(&windows, "(only the first %d top-level windows are listed)\r\n", window_kept_count);
    window_budget = 1500;
    for (i = 0; i < window_kept_count && window_budget > 0 && !job_should_stop(); i++) {
        log_line("windows: window %d of %d, %P", i + 1, window_kept_count, (uptr)window_kept[i]);
        write_window(window_kept[i], 0);
        writer_sync(&windows);
    }
    log_line("windows: done, %d top-level, %d in all", window_kept_count, 1500 - window_budget);
    writer_close(&windows);
    job_bytes(windows.bytes);
    job_item(!windows.failed);
    if (windows.failed) job_own_file_failed("windows.txt");
    log_line("report: windows.txt written, %u bytes", windows.bytes);
}

#if RIDGE_SCREEN
/* ---- fonts ---- */

/* Called by the system once for every font family. */
i32 ridge_each_font(const LOG_FONT *font, const void *metrics, u32 kind, iptr argument)
{
    writer_put(&w, "%w  weight %d  character set %u  kind %u\r\n", font->face, font->weight, font->charset, kind);
    return 1;
}
#endif

/* ---- the facts ---- */

static void write_system(void)
{
    OS_VERSION version;
    SYSTEM_INFO info;
    MEMORY_STATUS memory;
    STORE_INFO store;
    section("system");
    memset(&version, 0, sizeof version);
    version.size = sizeof version;
    if (os.GetVersionExW && os.GetVersionExW(&version))
        writer_put(&w, "version: %u.%u build %u, platform %u, \"%w\"\r\n", version.major, version.minor, version.build,
                   version.platform, version.extra);
    if (os.GetSystemInfo) {
        memset(&info, 0, sizeof info);
        os.GetSystemInfo(&info);
        writer_put(&w, "processor: architecture %u, type %u, level %u, revision %04x, count %u\r\n", info.oem_id & 0xFFFF,
                   info.processor_type, info.processor_level, info.processor_revision, info.processors);
        writer_put(&w, "page size: %u, addresses for programs: %P to %P\r\n", info.page_size, (uptr)info.lowest,
                   (uptr)info.highest);
    }
    if (os.GlobalMemoryStatus) {
        memset(&memory, 0, sizeof memory);
        memory.length = sizeof memory;
        os.GlobalMemoryStatus(&memory);
        {
            u64 free_now = memory.free_physical, all = memory.total_physical;
            u64 space_free = memory.free_virtual, space = memory.total_virtual;
            writer_put(&w, "memory: %u %% in use, %q of %q bytes free\r\n", memory.load, &free_now, &all);
            writer_put(&w, "address space of this program: %q of %q bytes free\r\n", &space_free, &space);
        }
    }
    if (os.GetStoreInformation && os.GetStoreInformation(&store))
        writer_put(&w, "built-in store: %u bytes, %u free\r\n", store.store_size, store.free_size);
    /* What the window system says about the platform and the screen is not asked here: nothing
     * is asked of the window system before everything else is on the stick (windows.txt). */
#if RIDGE_SCREEN
    if (os.GetDC && os.ReleaseDC && os.GetDeviceCaps) {
        HANDLE dc = os.GetDC(NULL);
        writer_put(&w, "screen as the drawing system sees it: %d x %d, %d bits a pixel, %d dots an inch\r\n",
                   os.GetDeviceCaps(dc, 8), os.GetDeviceCaps(dc, 10), os.GetDeviceCaps(dc, 12), os.GetDeviceCaps(dc, 88));
        os.ReleaseDC(NULL, dc);
    }
#endif
}

static void write_volumes(void)
{
    u64 available = 0, total = 0, free_ = 0;
    section("storage");
#if RIDGE_CE
    {
        FIND_DATA found;
        HANDLE search;
        wch root[PATH_CAP];
        writer_put(&w, "Top level. Columns: attributes, size, name; for folders the size and free space of their volume.\r\n");
        if (!os.FindFirstFileW || !os.FindNextFileW || !os.FindClose) return;
        search = os.FindFirstFileW(L"\\*", &found);
        if (search == BAD_HANDLE) return;
        do {
            path_join(root, PATH_CAP, L"\\", found.name);
            writer_put(&w, "%08x  %10u  %w", found.attributes, found.size_low, root);
            if ((found.attributes & ATTR_DIRECTORY) && os_unknown_place(found.name)) {
                writer_put(&w, "   (not asked about)");
            } else if ((found.attributes & ATTR_DIRECTORY) && os.GetDiskFreeSpaceExW) {
                /* What lies behind a top folder is not known for every one of them. If the question
                 * never comes back, the log says which folder it was put about. */
                u32 began = os_ticks();
                writer_sync(&w);
                log_line("report: asking how much room %w has", root);
                if (os.GetDiskFreeSpaceExW(root, &available, &total, &free_)) writer_put(&w, "   volume of %q bytes, %q free", &total, &available);
                if (os_ticks() - began >= 500) log_line("report: the answer took %u ms", os_ticks() - began);
            }
            writer_put(&w, "\r\n");
        } while (os.FindNextFileW(search, &found));
        os.FindClose(search);
    }
#endif
    if (path_out[0] && os.GetDiskFreeSpaceExW && os.GetDiskFreeSpaceExW(path_out, &available, &total, &free_))
        writer_put(&w, "where this is written: %w, volume of %q bytes, %q free\r\n", path_out, &total, &available);
}

/* ---- registry.txt ---- */

static u32 registry_budget;
static wch registry_name[256];
static union {
    u8 bytes[16384 + 4];
    wch wide[8192 + 2]; /* the same bytes as text, properly aligned */
} registry_value;

/* A text of any length, in pieces that each fit a line of the writer. A zero inside it is shown
 * as \0: what follows a zero is part of the value too. The character after the last one must be
 * writable, which it is in registry_value. */
static void put_text(Writer *r, wch *text, u32 n)
{
    u32 i = 0;
    while (i < n) {
        u32 j = i;
        wch keep;
        while (j < n && j - i < 100 && text[j]) j++;
        if (j < n && j > i + 1 && text[j - 1] >= 0xD800 && text[j - 1] <= 0xDBFF) j--; /* not between the two halves of one character */
        keep = text[j];
        text[j] = 0;
        writer_put(r, "%w", text + i);
        text[j] = keep;
        if (j < n && !text[j]) {
            writer_put(r, "\\0");
            j++;
        }
        i = j;
    }
}

static void registry_key(Writer *r, HANDLE key, wch *path, i32 depth)
{
    u32 index;
    i32 here = wstr_len(path);
    for (index = 0; registry_budget && !job_should_stop(); index++) {
        u8 *data = registry_value.bytes;
        u32 name_len = countof(registry_name), data_len = sizeof registry_value - 4, kind = 0, i, n;
        i32 rc;
        registry_name[0] = 0; /* so that a name the system does not write is not taken from the value before */
        rc = os.RegEnumValueW(key, index, registry_name, &name_len, NULL, &kind, data, &data_len);
        if (rc != 0 && rc != 234) break; /* 234: there is more data than the buffer holds */
        registry_budget--;
        job_alive();
        if (rc == 234) {
            /* Whether the system has written the name and the kind when it says this is not
             * known for the unit. Asked once more without a place for the data, it gives both,
             * and the size. */
            u32 wanted = 0;
            name_len = countof(registry_name);
            registry_name[0] = 0;
            kind = 0;
            if (os.RegEnumValueW(key, index, registry_name, &name_len, NULL, &kind, NULL, &wanted) != 0) wanted = data_len;
            writer_put(r, "  %w = (kind %u, %u bytes: too long to show)\r\n", registry_name[0] ? registry_name : L"(name not given)", kind, wanted);
            continue;
        }
        if (data_len > sizeof registry_value - 4) data_len = sizeof registry_value - 4;
        memset(data + data_len, 0, 4);
        n = data_len / 2;
        if (kind == 1 || kind == 2) {
            if (n && !registry_value.wide[n - 1]) n--; /* the zero that ends the text */
            writer_put(r, "  %w = \"", registry_name);
            put_text(r, registry_value.wide, n);
            writer_put(r, (data_len & 1) ? "\" (and one odd byte, %02x)\r\n" : "\"\r\n", data[data_len - (data_len & 1)]);
        } else if (kind == 4 && data_len == 4) {
            writer_put(r, "  %w = %08x\r\n", registry_name, data[0] | ((u32)data[1] << 8) | ((u32)data[2] << 16) | ((u32)data[3] << 24));
        } else if (kind == 7) {
            wch *list = registry_value.wide;
            while (n && !list[n - 1]) n--; /* the zeros that end the last text and the list */
            for (i = 0; i + 1 < n; i++)
                if (!list[i] && list[i + 1]) list[i] = '|';
            writer_put(r, "  %w = [", registry_name);
            put_text(r, list, n);
            writer_put(r, "]\r\n");
        } else {
            writer_put(r, "  %w = (kind %u, %u bytes)", registry_name, kind, data_len);
            for (i = 0; i < data_len; i++) writer_put(r, " %02x", data[i]);
            writer_put(r, "\r\n");
        }
    }
    for (index = 0; registry_budget && !job_should_stop(); index++) {
        u32 name_len = countof(registry_name);
        HANDLE sub = NULL;
        i32 rc;
        if (os.RegEnumKeyExW(key, index, registry_name, &name_len, NULL, NULL, NULL, NULL) != 0) break;
        if (depth >= 12) {
            writer_put(r, "  (the keys below this one are not followed: too deep)\r\n");
            break;
        }
        if (here + 2 + wstr_len(registry_name) >= 512) {
            writer_put(r, "  (a key below this one is left out: its path is too long. Its name: %w)\r\n", registry_name);
            continue;
        }
        path[here] = '\\';
        wstr_copy(path + here + 1, 512 - here - 1, registry_name);
        if (depth == 0) {
            writer_sync(r);
            log_line("report: registry key %w", path);
        }
        writer_put(r, "[%w]\r\n", path);
        registry_budget--;
        rc = os.RegOpenKeyExW(key, registry_name, 0, KEY_READ, &sub);
        if (rc == 0 && sub) {
            registry_key(r, sub, path, depth + 1);
            os.RegCloseKey(sub);
        } else {
            writer_put(r, "  (could not be opened: %d)\r\n", rc);
        }
        path[here] = 0;
    }
}

static int registry_root(Writer *r, HANDLE root, const wch *name, const wch *below, u32 budget)
{
    static wch path[512];
    HANDLE key = root;
    registry_budget = budget;
    wstr_copy(path, countof(path), name);
    if (below) {
        if (os.RegOpenKeyExW(root, below, 0, KEY_READ, &key) != 0 || !key) return 0;
        wstr_cat(path, countof(path), L"\\");
        wstr_cat(path, countof(path), below);
    }
    writer_put(r, "[%w]\r\n", path);
    registry_key(r, key, path, 0);
    if (below) os.RegCloseKey(key);
    if (!registry_budget) writer_put(r, "(stopped here: the limit for this part was reached)\r\n");
    return 1;
}

#if RIDGE_CE
/* What the registry says about the display: which driver the window system uses, and what the
 * window system is set up with. Plain reading of the registry, the same as the long list does
 * later; here so that it is on the stick early. Nothing is asked of the window system itself. */
static void write_display_keys(void)
{
    static const wch keys[][24] = {L"System\\GDI", L"Drivers\\Display", L"System\\GWE"};
    i32 i;
    if (!os.RegOpenKeyExW || !os.RegEnumKeyExW || !os.RegEnumValueW || !os.RegCloseKey) return;
    section("the display, as the registry has it");
    for (i = 0; i < countof(keys); i++)
        if (!registry_root(&w, HKEY_MACHINE, L"HKEY_LOCAL_MACHINE", keys[i], 400))
            writer_put(&w, "[HKEY_LOCAL_MACHINE\\%w]\r\n  (no such key)\r\n", keys[i]);
}
#endif

static void write_registry(void)
{
    static Writer r; /* large: kept off the stack */
    if (!os.RegOpenKeyExW || !os.RegEnumKeyExW || !os.RegEnumValueW || !os.RegCloseKey) return;
    job_current(L"Systemrapport: registeret");
    if (!writer_open(&r, L"registry.txt")) {
        job_item(0);
        job_own_file_failed("registry.txt");
        return;
    }
    log_line("report: the registry");
#if RIDGE_CE
    registry_root(&r, HKEY_MACHINE, L"HKEY_LOCAL_MACHINE", NULL, 60000);
    registry_root(&r, HKEY_USER, L"HKEY_CURRENT_USER", NULL, 10000);
    registry_root(&r, HKEY_ROOT, L"HKEY_CLASSES_ROOT", NULL, 30000);
#else
    registry_root(&r, HKEY_USER, L"HKEY_CURRENT_USER", L"Environment", 200);
#endif
    writer_close(&r);
    job_bytes(r.bytes);
    job_item(!r.failed);
    if (r.failed) job_own_file_failed("registry.txt");
    log_line("report: registry.txt written, %u bytes", r.bytes);
}

/* ---- tree.txt ---- */

static u32 tree_budget;

/* The next entry of a folder. When there is none, *why says how the listing ended: 0 at its end,
 * or the system's error number when it broke off before that. */
int list_next(HANDLE search, FIND_DATA *found, u32 *why)
{
    *why = 0;
    if (os.SetLastError) os.SetLastError(0); /* so that an error left by something else is not taken for this one */
    if (os.FindNextFileW(search, found)) return 1;
    if (os.SetLastError && os.GetLastError) {
        u32 error = os.GetLastError();
        if (error != 18) *why = error; /* 18: no more files */
    }
    return 0;
}

#define TREE_EACH 40000u /* entries listed below one top folder: a large volume must not use up what the others need */

static void tree_list(Writer *t, const wch *folder, i32 depth, int top)
{
    wch pattern[PATH_CAP], child[PATH_CAP];
    FIND_DATA found;
    HANDLE search;
    u64 size;
    u32 why = 0;
    if (wstr_len(folder) + 2 >= PATH_CAP) {
        writer_put(t, "\t\t(not listed: the path is too long)\r\n");
        return;
    }
    path_join(pattern, PATH_CAP, folder, L"*");
    search = os.FindFirstFileW(pattern, &found);
    if (search == BAD_HANDLE) {
        /* On the unit a folder with nothing in it gives "no more files"; anything else is a folder that could not be listed. */
        why = os.GetLastError ? os.GetLastError() : 0;
        if (why != 18 && why != 2) writer_put(t, "\t\t(could not be listed: %u)\r\n", why);
        return;
    }
    do {
        if (found.name[0] == '.' && (!found.name[1] || (found.name[1] == '.' && !found.name[2]))) continue;
        if (!tree_budget || job_should_stop()) break;
        tree_budget--;
        job_alive();
        if (wstr_len(folder) + 1 + wstr_len(found.name) >= PATH_CAP) {
            writer_put(t, "%08x\t\t%w\\%w   (path too long to follow)\r\n", found.attributes, folder, found.name);
            continue;
        }
        path_join(child, PATH_CAP, folder, found.name);
        size = ((u64)found.size_high << 32) | found.size_low;
        writer_put(t, "%08x\t%q\t%w\t%08x%08x\r\n", found.attributes, &size, child, found.written.high, found.written.low);
        if ((tree_budget & 2047) == 0) writer_sync(t);
        if (!(found.attributes & ATTR_DIRECTORY)) continue;
        if (path_stick[0] && wstr_eq_nocase(child, path_stick)) continue; /* not our own stick */
        if (depth <= 0) {
            writer_put(t, "\t\t(not followed: too deep)\r\n");
            continue;
        }
        if (top) {
            if (os_unknown_place(found.name)) {
                writer_put(t, "\t\t(not followed)\r\n");
                continue;
            }
            writer_sync(t);
            log_line("report: listing %w", child);
            tree_budget = TREE_EACH;
        }
        tree_list(t, child, depth - 1, 0);
        if (top) {
            if (!tree_budget) writer_put(t, "\t\t(stopped here: the limit for one top folder was reached)\r\n");
            tree_budget = TREE_EACH;
        }
    } while (list_next(search, &found, &why));
    if (why) writer_put(t, "\t\t(the listing of %w broke off here: %u)\r\n", folder, why);
    os.FindClose(search);
}

static void write_tree(void)
{
    static Writer t; /* large: kept off the stack */
    if (!os.FindFirstFileW || !os.FindNextFileW || !os.FindClose) return;
    job_current(L"Systemrapport: filoversikt");
    if (!writer_open(&t, L"tree.txt")) {
        job_item(0);
        job_own_file_failed("tree.txt");
        return;
    }
    log_line("report: the list of all files");
    writer_put(&t, "attributes\tbytes\tpath\tlast written (the system's count of time, hex)\r\n");
#if RIDGE_CE
    tree_budget = TREE_EACH;
    tree_list(&t, L"\\", 20, 1); /* as deep as a copy goes below the folders the built-in plan names */
#else
    tree_budget = 2000;
    tree_list(&t, path_program, 1, 0);
#endif
    if (!tree_budget) writer_put(&t, "(stopped here: the limit was reached)\r\n");
    writer_close(&t);
    job_bytes(t.bytes);
    job_item(!t.failed);
    if (t.failed) job_own_file_failed("tree.txt");
    log_line("report: tree.txt written, %u bytes", t.bytes);
}

/* ---- report.txt ---- */

/* What stands in place of a list in the unit's own storage until, and unless, this run writes it. */
static void left_out(const wch *name)
{
    static Writer note; /* large: kept off the stack */
    if (!writer_open(&note, name)) {
        /* Then a list from an earlier run may still lie there: this run must not end as done. */
        job_own_file_failed("the note in place of a list");
        return;
    }
    writer_put(&note, "Not written in this run. The run ended before it came to this list, or it left the list out\r\n"
                      "because the unit's own storage did not have 64 MB free.\r\n");
    writer_close(&note);
}

void report_write(void)
{
    static char names[2400];
    SYSTEMTIME now;
    job_current(L"Systemrapport");
    if (!out_on_stick()) {
        /* The folder in the unit's own storage is used again by every run. A list from an earlier
         * run must not lie there as if it belonged to this one, however this run ends. */
        left_out(L"registry.txt");
        left_out(L"tree.txt");
    }
    if (!writer_open(&w, L"report.txt")) {
        log_line("report: report.txt could not be created");
        job_item(0);
        job_own_file_failed("report.txt");
        return;
    }
    memset(&now, 0, sizeof now);
    if (os.GetLocalTime) os.GetLocalTime(&now);
    writer_put(&w, "Ridgelauncher %s system report\r\n", RIDGE_VERSION);
    writer_put(&w, "written: %04u-%02u-%02u %02u:%02u:%02u by the unit's own clock\r\n", now.year, now.month, now.day,
               now.hour, now.minute, now.second);
    writer_put(&w, "program folder: %w\r\ndata folder: %w\r\nstick: %w\r\noutput folder: %w\r\nstart arguments: \"%w\"\r\n",
               path_program, path_data, path_stick[0] ? path_stick : L"(none)", path_out, rt_cmdline);

    section("system functions that were looked for and not found");
    os_missing_names(names, (i32)sizeof names);
    writer_put(&w, "%s\r\n", names[0] ? names : "(none)");

    section("self-check");
    writer_put(&w, "%u rounds of the same computation, %u gave a wrong result\r\n", os_selfcheck_rounds, os_selfcheck_wrong);
    if (os_selfcheck_wrong) writer_put(&w, "THE PROGRAM DOES NOT COMPUTE RELIABLY ON THIS UNIT. Check every copied file against files.tsv.\r\n");

    write_system();

#if RIDGE_SCREEN
    section("drawing");
    gfx_describe(&w);
    writer_put(&w, "text: %s\r\n", text_source());
#endif

    write_volumes();
    write_processes();
#if RIDGE_CE
    write_display_keys();
#endif

#if RIDGE_SCREEN
    section("fonts");
    if (os.GetDC && os.ReleaseDC && os.EnumFontFamiliesW) {
        HANDLE dc = os.GetDC(NULL);
        os.EnumFontFamiliesW(dc, NULL, (i32 (*)(const LOG_FONT *, const void *, u32, iptr))RT_ENTRY(ridge_each_font), 0);
        os.ReleaseDC(NULL, dc);
    }
#endif
    writer_close(&w);
    job_bytes(w.bytes);
    job_item(!w.failed);
    if (w.failed) job_own_file_failed("report.txt");
    log_line("report: report.txt written, %u bytes", w.bytes);
}

/* The registry and the list of all files. They are long, so they come last, and in the
 * unit's own storage they are written only when there is plenty of room for them. */
void report_write_lists(void)
{
    if (!out_on_stick() && !out_room_known(64u << 20)) {
        /* The notes written when the report began stay in place of the two lists. */
        log_line("report: the unit's own storage does not have 64 MB free for certain; the registry and file lists are left out");
        return;
    }
    if (!job_should_stop()) write_registry();
    if (!job_should_stop()) write_tree();
}
