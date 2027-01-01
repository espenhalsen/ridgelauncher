/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Copying the unit's software to the stick, for analysis on a PC.
 *
 * Five kinds of item: a file, a folder with everything below it, the memory
 * of a loaded program or library, a chosen range of a program's memory, and
 * the memory of everything that is loaded. The last three are for the parts
 * that live inside the system image and cannot be opened as files.
 *
 * A plan is plain text (ASCII or UTF-8), one item on a line; a line that
 * starts with # is a comment:
 *     file \SD2\APL\DiPO.exe
 *     tree \HDD3\Qt
 *     memory HMIManager.exe
 *     range HMIManager.exe 00010000 00400000      (first and one-past-last address, in hex)
 *     loaded HMIManager.exe                       (that program and every library loaded in it)
 *     loaded all                                  (the same for every running program; a shared library once)
 *     report                                      (write the short report, report.txt, here and not first)
 *     lists                                       (write registry.txt and tree.txt now, not at the end)
 *     windows                                     (ask the window system what windows there are: windows.txt.
 *                                                  Only a plan that has this line asks; the built-in one has it last)
 *
 * Sources are opened for reading only. Everything is written below the output
 * folder, through out_create. files.tsv lists every item with its size and
 * CRC-32, so that the copy can be checked on the PC. */
#include "jobs.h"

#define CHUNK 65536u
#define PAGE 4096u
#define LARGEST_FILE 0x30000000u /* 768 MB: nothing of interest is larger */
#define KEEP_FREE 0x01000000u    /* leave 16 MB on the stick */

/* What to do when the stick holds no RIDGE\plan.txt, in the order of what is known about each
 * step on a unit. Whatever goes wrong at a line, everything above it is already on the stick.
 * The PC build has no plan of its own: it exists for testing, and on a PC these lines would
 * name the PC's own system folder and every program the person has running. There it copies
 * only what a plan file names. */
#if RIDGE_CE
static const char built_in_plan[] =
    /* Small things by name: they are on the stick within the first seconds. The first two say
     * which music database the unit holds and what it has recorded as installed: the package
     * comes in by the route that updates that database, and they decide what the way back is. */
    "tree \\SD\\PartNumber\n"
    "file \\HDD4\\CDDB\\LocalDB\\Version.txt\n"
    "file \\SD2\\APL\\DiPO.exe\n"
    "file \\SD2\\APL\\DipoClient.dll\n"
    "file \\SD2\\APL\\QtArbiter.exe\n"
    "file \\SD2\\APL\\WatchDog.exe\n"
    "file \\Windows\\layoutCreators.dat\n"
    /* What the installer has written for this program: it shows what a second package did to
     * the files of the first. */
    "tree \\HDD3\\Qt\\0x48410002\n"
    /* What the system says about itself: version, storage, what runs and what each program has loaded. */
    "report\n"
    "tree \\SD2\\APL\n"
    "tree \\HDD3\\Qt\n"
    "tree \\Windows\n"
    "lists\n"
    /* From here on the program asks about, and then reads, the memory of other running programs,
     * which it has never done on a unit (see the four rules below). Questions first: the map
     * reads nothing. Then what this program itself has loaded, then libraries by name, and last
     * the programs that draw the car's own picture. A name that this run has already copied as a
     * file is passed over. Nothing here sweeps through everything that runs: a plan file can ask
     * for that with "loaded all" once a run has shown what this one brings. */
    "map\n"
    "loaded self\n"
    "memory GraphicsLib.dll\n"
    "memory NDeviceLib.dll\n"
    "memory libEGL.dll\n"
    "memory libGLESv2.dll\n"
    "memory IVIExtension.dll\n"
    "memory DipoSourceFilter.dll\n"
    "memory DecoderFilterH264.dll\n"
    "memory DTDVideoRenderer.dll\n"
    "memory QtArbiter.exe\n"
    "memory NEventWatcher.exe\n"
    "memory QtPreloader.exe\n"
    "memory HMIManager.exe\n"
    /* Last, when everything above is on the stick: what the window system says there is. */
    "windows\n";
#else
static const char built_in_plan[] = "";
#endif

#define LARGEST_IMAGE 0x04000000u /* 64 MB: a library said to be larger than this is not believed */

static u8 *chunk;
static Writer list;
static int given_up;     /* the stick is full or gone: nothing more is tried */
static u32 write_errors; /* writes that failed in a row */
static ProcessInfo processes[PROGRAM_LIST]; /* large, and only one thread copies: kept off the stack */
int copy_wrote_lists;    /* the plan had a "lists" line, so the two long lists are already written */
void (*job_while_the_stick_is_there)(void); /* jobs.h */
int copy_careful;        /* set by whoever starts the work: leave out everything that asks about or reads other programs and the window system */
u32 wait_step_ms;        /* for the tests: how long a wait lies between two looks, in place of WAIT_STEP_MS */
u32 stick_go_ms;         /* for the tests: how long a "stick" line gives a stick that is there to go away, in place of STICK_GO_MS */
u32 copy_no_room;        /* things left out because they did not fit, while smaller ones still did */
u32 copy_write_failed;   /* things that could not be written whole though there was room: the stick is faulty or gone */
static u32 copied;       /* files and memory images that were written whole */
static u32 list_failures; /* writes to files.tsv that failed, as far as they have been acted on */

static const wch *base_name(const wch *path)
{
    const wch *name = path;
    for (; *path; path++)
        if (*path == '\\') name = path + 1;
    return name;
}

/* Where a source lands below the output folder: files\ plus its own path. 0 if it does not fit. */
/* A number for a name, whatever its case and whatever folder it lies in. */
static u32 name_mark(const wch *name)
{
    u32 crc = 0;
    for (name = base_name(name); *name; name++) {
        wch c = wch_upper(*name);
        crc = crc32_update(crc, &c, sizeof c);
    }
    return crc;
}

/* The names of the files this run has copied whole. What can be had as a file is not also
 * read out of the memory of a running program. */
static u32 files_had[8192];
static i32 files_had_count;

static void file_had(const wch *path)
{
    if (files_had_count < countof(files_had)) files_had[files_had_count++] = name_mark(path);
}

static int have_file(const wch *name)
{
    u32 mark = name_mark(name);
    i32 i;
    for (i = 0; i < files_had_count; i++)
        if (files_had[i] == mark) return 1;
    return 0;
}

static int mirror(wch *relative, const wch *source)
{
    i32 n = wstr_copy(relative, PATH_CAP, L"files\\");
    for (; *source && n < PATH_CAP - 1; source++) {
        if (*source == ':') continue; /* a drive letter on the PC becomes a folder */
        if (*source == '\\' && relative[n - 1] == '\\') continue;
        relative[n++] = *source;
    }
    relative[n] = 0;
    return *source == 0;
}

/* Is there room for this item? One item that is too large is skipped; the copy
 * is over only when there is no room left for small ones either. */
static int room_for(u32 bytes)
{
    if (out_room(bytes + KEEP_FREE)) return 1;
    if (!given_up && !out_room(KEEP_FREE + CHUNK)) {
        job_note("Minnepinnen er full. Det som rakk å bli kopiert, ligger der.");
        given_up = 1;
    }
    return 0;
}

/* A write did not go through. If the output folder is gone, so is the stick;
 * otherwise three in a row end the copy. A name the gate refused is not a
 * failed write and never comes here. */
static void write_failed(void)
{
    if (given_up) return;
    if (!path_is_folder(path_out) || ++write_errors >= 3) {
        job_note("Kan ikke skrive til minnepinnen lenger. Det som rakk å bli kopiert, ligger der.");
        given_up = 1;
    }
}

/* Hand the list to the storage. If that does not go through, the stick is full or gone, and
 * no line in the list can say so: it counts as a failed write like any other. */
static void list_sync(void)
{
    writer_sync(&list);
    if (list.failed != list_failures) {
        list_failures = list.failed;
        if (!given_up) {
            /* The list is the proof of the copy. Without it nothing more is worth writing. */
            job_note("Kan ikke skrive til minnepinnen lenger. Det som rakk å bli kopiert, ligger der.");
            given_up = 1;
        }
    }
}

static void row(const char *result, const wch *source)
{
    writer_put(&list, "%s\t\t\t\t%w\r\n", result, source);
    list_sync();
}

static void copy_file(const wch *source, u32 attributes, u32 size_high, u32 size_low)
{
    wch relative[PATH_CAP];
    HANDLE in, out;
    u32 crc = 0, total = 0, there = 0;
    const char *result = "ok";
    job_current(source);
    if (size_high || size_low > LARGEST_FILE) {
        u64 size = ((u64)size_high << 32) | size_low;
        writer_put(&list, "skipped-large\t%q\t\t%08x\t%w\r\n", &size, attributes, source);
        return;
    }
    if (!mirror(relative, source) || (out_plain(relative) && !out_fits(relative))) {
        row("path-too-long", source); /* it would be cut short, and cut names can fall together */
        job_item(0);
        return;
    }
    if (!out_plain(relative)) {
        row("name-refused", source); /* holds two dots in a row or another thing the gate does not let through */
        job_item(0);
        return;
    }
    if (size_low && out_size_of(relative, &there) && there == size_low) {
        /* Earlier in this run, whole: leave the good copy alone. Not for an empty file: its size
         * on the stick is the same whether it was read or not, and reading it again costs nothing. */
        row("already-copied", source);
        return;
    }
    in = file_open(source);
    if (in == BAD_HANDLE) {
        u32 why = os.GetLastError ? os.GetLastError() : 0;
        if (attributes & ATTR_ROM_MODULE) {
            /* A program inside the system image: there is no file behind its name. That is how the
             * unit is built and not something that went wrong; "loaded" takes it from memory. */
            writer_put(&list, "in-system-image-%u\t%u\t\t%08x\t%w\r\n", why, size_low, attributes, source);
            return;
        }
        writer_put(&list, "cannot-open-%u\t%u\t\t%08x\t%w\r\n", why, size_low, attributes, source);
        job_item(0);
        return;
    }
    /* Asked only now that the file is open: a name in the system image has nothing behind it
     * and needs no room, and the unit has hundreds of them. */
    if (!room_for(size_low)) {
        file_close(in);
        writer_put(&list, "no-room\t%u\t\t%08x\t%w\r\n", size_low, attributes, source);
        job_item(0);
        copy_no_room++;
        return;
    }
    out = out_create(relative);
    if (out == BAD_HANDLE) {
        file_close(in);
        writer_put(&list, "cannot-create\t%u\t\t%08x\t%w\r\n", size_low, attributes, source);
        job_item(0);
        copy_write_failed++;
        write_failed();
        return;
    }
    for (;;) {
        i32 n = file_read(in, chunk, CHUNK);
        if (n < 0) {
            result = "read-error";
            break;
        }
        if (n == 0) break;
        if (!file_write(out, chunk, (u32)n)) {
            result = "write-error";
            break;
        }
        crc = crc32_update(crc, chunk, (uptr)n);
        total += (u32)n;
        job_bytes((u32)n);
        if (total < size_low && job_should_stop()) { /* a file that is already whole is finished as one */
            result = "stopped";
            break;
        }
    }
    file_close(in);
    /* A flush the system refuses is believed only if the stick does not show the file whole
     * either: what a refusal means on the unit is not known, what the folder lists is. */
    if (!out_close(out) && result[0] == 'o' && !(out_size_of(relative, &there) && there == total)) result = "write-error";
    if (result[0] == 'o' && total != size_low)
        log_line("copy: %w was listed with %u bytes and gave %u", source, size_low, total);
    writer_put(&list, "%s\t%u\t%08x\t%08x\t%w\r\n", result, total, crc, attributes, source);
    list_sync(); /* the list is the proof of the copy: keep it current on the stick */
    job_item(result[0] == 'o');
    if (result[0] == 'o') {
        copied++;
        /* Only a file that came whole stands in for its memory image: one that gave nothing, or less
         * than its listing says, is no copy of the program. */
        if (total == size_low && total) file_had(source);
    }
    if (result[0] == 'w') {
        copy_write_failed++;
        write_failed();
    } else {
        write_errors = 0;
    }
}

static void copy_tree(const wch *folder, i32 depth)
{
    wch pattern[PATH_CAP], child[PATH_CAP];
    FIND_DATA found;
    HANDLE search;
    u32 broke = 0;
    if (wstr_len(folder) + 2 >= PATH_CAP) {
        row("path-too-long", folder); /* no room for the pattern that lists it */
        job_item(0);
        return;
    }
    path_join(pattern, PATH_CAP, folder, L"*");
    search = os.FindFirstFileW(pattern, &found);
    if (search == BAD_HANDLE) {
        /* On the unit a folder with nothing in it has no entries at all, and the search says "no more files". */
        u32 why = os.GetLastError ? os.GetLastError() : 0;
        if (why == 18) {
            row("empty-folder", folder);
        } else {
            writer_put(&list, "cannot-list-%u\t\t\t\t%w\r\n", why, folder);
            job_item(0);
        }
        return;
    }
    do {
        if (found.name[0] == '.' && (!found.name[1] || (found.name[1] == '.' && !found.name[2]))) continue;
        if (wstr_len(folder) + 1 + wstr_len(found.name) >= PATH_CAP) {
            writer_put(&list, "path-too-long\t\t\t\t%w\\%w\r\n", folder, found.name);
            job_item(0);
            continue;
        }
        path_join(child, PATH_CAP, folder, found.name);
        if (out_contains(child) || (path_stick[0] && wstr_eq_nocase(child, path_stick))) continue;
        if (found.attributes & ATTR_DIRECTORY) {
            if (depth > 0) {
                copy_tree(child, depth - 1);
            } else {
                row("too-deep", child); /* never passed over without a line */
                job_item(0);
            }
        } else {
            copy_file(child, found.attributes, found.size_high, found.size_low);
        }
    } while (!job_should_stop() && !given_up && list_next(search, &found, &broke));
    if (broke) {
        /* The listing ended on an error and not at its end: what it had not yet given is not on
         * the stick, and nothing else would say so. */
        writer_put(&list, "list-broken-%u\t\t\t\t%w\r\n", broke, folder);
        job_item(0);
    }
    os.FindClose(search);
}

static void copy_path(const wch *path, int whole_tree)
{
    FIND_DATA found;
    HANDLE search;
    i32 i;
    for (i = 0; path[i]; i++)
        if (path[i] == '*' || path[i] == '?') {
            /* The search below would give the first name that fits and no more, and a line about
             * that one would say nothing of the rest. */
            row("pattern-not-supported", path);
            job_item(0);
            return;
        }
    if (whole_tree && ((path[0] == '\\' && !path[1]) || path_is_folder(path))) {
        copy_tree(path, 16);
        return;
    }
    search = os.FindFirstFileW(path, &found);
    if (search == BAD_HANDLE) {
        row("not-there", path);
        job_item(0);
        return;
    }
    os.FindClose(search);
    if (found.attributes & ATTR_DIRECTORY)
        row("is-a-folder", path);
    else
        copy_file(path, found.attributes, found.size_high, found.size_low);
}

/* ---- the memory of other running programs ----
 *
 * Programs that live inside the system image cannot be opened as files; their memory is the
 * only place they can be copied from. Reading another program's memory is not harmless
 * everywhere in it, and it has never run on a unit, so it follows four rules. They were set
 * after the first run in the car (test T-0006) and an examination of what such reading can do
 * on this platform (lab journal, 2026-12-25).
 *
 * 1. WHOSE. The system's own program is never opened. The programs that host drivers and
 *    services, and the unit's watchdog, are asked about but never read: that is where memory
 *    that stands for hardware lies.
 *
 * 2. WHERE. Only inside the image of a program or library that the system's own lists name.
 *    A library: at the place and with the size its list gives, and only in the part of a
 *    program's addresses that is kept for libraries, where no stack, no heap and no device's
 *    memory lies. A program: from its base, as far as its own header says, or as far as the
 *    system says it reaches (believed only if the same question about ourselves gave our own
 *    size), or else its leading stretch of pages that are in use and cannot be written, which
 *    can only be its code and constants. Nothing is ever read "on, until nothing more is there".
 *
 * 3. WHICH PAGES. Every page is asked about before it is touched, and read only when the system
 *    says it is in use, of an ordinary kind, carries no mark (the guard at the end of a stack
 *    and memory that must not be cached are marks) and is not a view of a file. A page that is
 *    set aside but not in use is never touched: on this platform a touch can put it into use,
 *    at the other program's cost. When the system gives no answer about a program at all, only
 *    a library at its listed place is read, a page at a time.
 *    What the unit turned out to answer (its maps, T-0007 to T-0013): every page in use is of
 *    one kind, a page of a view of a file like any other; only the pages of a view that are set
 *    aside and not in use say what they are. So a page of a view that is in use is read like any
 *    page in use, which costs the other program nothing; the check for a view stays for a system
 *    that does tell. Writing is another matter, and change.inc asks about the whole stretch.
 *
 * 4. PROOF. Before anything is read from a program, one page of the system's main library,
 *    which is the same memory in every program, is read through that program's handle and
 *    compared with our own. If it differs, nothing is read from that program. And before any
 *    of this, the same questions are put about our own program, where the answers are known. */

typedef struct {
    const wch *wanted;
    uptr base;
    u32 size;
} Search;

static int match_module(const MODULE_ENTRY *m, void *argument)
{
    Search *s = (Search *)argument;
    if (!wstr_eq_nocase(base_name(m->name), s->wanted)) return 1; /* the system may give the name with its path */
    s->base = (uptr)m->base;
    s->size = m->base_size;
    return 0;
}

#if RIDGE_CE
#define PROGRAMS_FROM 0x00010000u  /* the lowest address a program has */
#define LIBRARIES_FROM 0x40000000u /* the part of every program's addresses that is kept for libraries */
#define USER_END 0x60000000u       /* above it: memory shared between programs, then the system's own */
#define SHARED_END 0x70000000u     /* where the memory shared between programs ends */
#define SYSTEM_FROM 0x80000000u
#endif
#define STATE_IN_USE 0x1000u
#define STATE_SET_ASIDE 0x2000u
#define STATE_FREE 0x10000u
#define KIND_VIEW_OF_A_FILE 0x40000u

/* Is this one of the ordinary kinds of page, with nothing marked on it? */
static int plain(u32 protection)
{
    u32 kind = protection & 0xFFu;
    if (protection & ~0xFFu) return 0; /* a guard, "not cached", or a mark this program does not know */
    return kind == 0x02 || kind == 0x04 || kind == 0x08 || kind == 0x10 || kind == 0x20 || kind == 0x40 || kind == 0x80;
}

static int cannot_be_written(u32 protection)
{
    u32 kind = protection & 0xFFu;
    return kind == 0x02 || kind == 0x10 || kind == 0x20;
}

static struct {
    HANDLE process;
    uptr page;   /* the one page the last answer was about */
    int verdict; /* 1 may be read; 0 must not be touched; -1 the system gives no answer; -2 an answer this program cannot read */
    int fresh;   /* not used a second time yet: the question before a read and the one inside the read are one */
} asked_about;

static void forget_answers(void)
{
    asked_about.process = NULL;
}

static u32 odd_answers; /* answers that came and were not in the form this program knows; the first few go to the log */

/* Rule 3, for one page: every page is asked about by itself. An answer is never stretched over
 * its neighbours, whatever stretch the system names in it: what the unit puts in the size is not
 * known to us, and a page that is only set aside must not be touched on a neighbour's word.
 * 1: the page may be read. 0: it must not be touched. -1: the system gives no answer.
 * -2: an answer came that this program cannot read; then its reading of the unit's answers may be
 * wrong altogether, and nothing is read on it, by trial or otherwise. */
static int shared_reading; /* the pages asked about lie where memory shared between programs lies ("shared"): a view is what is there */

static int page_answer(HANDLE process, uptr address)
{
    MEMORY_INFO info;
    uptr page = address & ~(uptr)(PAGE - 1), end, got;
    if (asked_about.process == process && asked_about.page == page && asked_about.fresh) {
        asked_about.fresh = 0;
        return asked_about.verdict;
    }
    asked_about.process = process;
    asked_about.page = page;
    asked_about.fresh = 1;
    asked_about.verdict = -1;
    if (!os.VirtualQueryEx) return -1;
    memset(&info, 0, sizeof info);
    got = os.VirtualQueryEx(process, (const void *)page, &info, sizeof info);
    if (got == 0) return -1;
    /* An answer counts only if it is about this page: a whole number of pages, and the page in it.
     * Addresses are 32 bits wide on the unit: a stretch that reaches the very top of them ends at 0
     * by this sum, and a size that carries the sum past the top is no answer. */
    end = (uptr)info.base + info.size;
    if (got < sizeof info || (uptr)info.base > page || info.size < PAGE || (info.size & (PAGE - 1)) || (end != 0 && end <= page)) {
        if (odd_answers++ < 8)
            log_line("copy: an answer about %P that cannot be used: %u bytes long; start %P, set aside at %P, %P bytes, state %x, protection %x, kind %x",
                     page, (u32)got, (uptr)info.base, (uptr)info.allocation_base, info.size, info.state, info.protection, info.kind);
        asked_about.verdict = -2;
        return -2;
    }
    asked_about.verdict = info.state == STATE_IN_USE && plain(info.protection) && (info.kind != KIND_VIEW_OF_A_FILE || shared_reading);
    return asked_about.verdict;
}

/* How far the stretch of memory that starts at base reaches, according to the system:
 * everything that was set aside in one piece with it. What the unit answers here is not known
 * to us, so the first answers are written to the log, and the sum is used for another program
 * only after the same sum for our own program has been checked against our own header. 0 when
 * the sum is under `least` bytes or over 64 MB, or when no answer came. */
static u32 extent_lines = 24; /* how many of the system's answers are written to the log for one program */

u32 copy_image_extent(HANDLE process, uptr base, u32 least)
{
    MEMORY_INFO info;
    u32 total = 0, regions = 0;
    if (!os.VirtualQueryEx) return 0;
    while (total <= LARGEST_IMAGE && regions < 4096) {
        memset(&info, 0, sizeof info);
        if (os.VirtualQueryEx(process, (const void *)(base + total), &info, sizeof info) < sizeof info) break;
        if (regions < extent_lines)
            log_line("copy: memory at %P is part of what was set aside at %P: %P bytes, state %x, protection %x, kind %x",
                     base + total, (uptr)info.allocation_base, info.size, info.state, info.protection, info.kind);
        /* Each answer has to begin where the one before it ended, or the sum is of something else. */
        if ((uptr)info.allocation_base != base || (uptr)info.base != base + total || info.size == 0 || info.size > LARGEST_IMAGE) break;
        total += (u32)info.size;
        regions++;
    }
    if (total < least || total > LARGEST_IMAGE) {
        log_line("copy: the system's answer for %P, %u bytes in %u parts, is not used", base, total, regions);
        return 0;
    }
    return total;
}

/* The leading stretch of a program: from its base, the pages that are in use and cannot be
 * written, with set-aside pages between them passed over. It ends before the first page that
 * is free, or can be written, or carries a mark: a program's writable part comes after its code
 * and constants, and before anything that lies behind the program. */
static u32 leading_stretch(HANDLE process, uptr base)
{
    MEMORY_INFO info;
    u32 total = 0, good = 0, regions = 0;
    if (!os.VirtualQueryEx) return 0;
    while (total < LARGEST_IMAGE && regions < 4096) {
        uptr at = base + total, end;
        memset(&info, 0, sizeof info);
        if (os.VirtualQueryEx(process, (const void *)at, &info, sizeof info) < sizeof info) break;
        end = (uptr)info.base + info.size;
        if ((uptr)info.base > at || info.size < PAGE || (info.size & (PAGE - 1)) || end <= at || end - at > LARGEST_IMAGE) break;
        if (info.state == STATE_IN_USE && plain(info.protection) && cannot_be_written(info.protection) && info.kind != KIND_VIEW_OF_A_FILE) {
            total += (u32)(end - at);
            good = total;
        } else if (info.state == STATE_SET_ASIDE) {
            total += (u32)(end - at); /* passed over; it counts only if code or constants follow */
        } else {
            break;
        }
        regions++;
    }
    return good > LARGEST_IMAGE ? 0 : good;
}

/* Read one page of another program into `to`, if rule 3 lets it. `by_trial`: the system gives
 * no answer about this program at all, and the page lies in a library at its listed place.
 * 1 read, 0 the read failed, -1 not touched. */
static u32 allowed_reads_failed; /* in this run: reads the system's answer allowed, and that failed all the same */

static int read_page(HANDLE process, uptr address, u8 *to, int by_trial)
{
    uptr done = 0;
    int answer = page_answer(process, address);
    if (answer == 0 || answer == -2 || (answer < 0 && !by_trial)) return -1;
    if (os.ReadProcessMemory(process, (const void *)address, to, PAGE, &done) && done == PAGE) return 1;
    if (answer > 0) allowed_reads_failed++;
    return 0;
}

/* The size a program image says it has, read from its own header in memory, if there is one. */
static u32 image_size(HANDLE process, uptr base)
{
    static u8 head[PAGE];
    u32 pe;
    if (read_page(process, base, head, 0) <= 0) return 0;
    if (head[0] != 'M' || head[1] != 'Z') return 0;
    pe = head[0x3C] | ((u32)head[0x3D] << 8) | ((u32)head[0x3E] << 16) | ((u32)head[0x3F] << 24);
    if (pe > PAGE - 0x58 || head[pe] != 'P' || head[pe + 1] != 'E') return 0;
    return head[pe + 0x50] | ((u32)head[pe + 0x51] << 8) | ((u32)head[pe + 0x52] << 16) | ((u32)head[pe + 0x53] << 24);
}

/* ---- what is known about ourselves, and the one program that is open ---- */

static struct {
    int asked;       /* the questions about ourselves have been put in this run */
    int state_ok;    /* a page of ours that is certainly in use is reported so, and reads back right */
    int extent_ok;   /* the system's sum for our own program agrees with our own header */
    int silent;      /* the system gives no answer even about ourselves, and the read through our own handle was right */
    uptr proof_page; /* a page of the system's main library: the same memory in every program */
    uptr proof[4];   /* that page and up to three more of the same kind: a program may not have used every one of them yet */
    i32 proofs;
    u32 own_id;
} facts;

static struct {
    u32 id;
    HANDLE handle;
    int proved; /* rule 4: 1 held for it, 0 did not, -1 not tried: only a program that is to be read is tried */
} opened;

static i32 program_count = -1; /* the list of programs, taken once in a run */

static i32 programs(void)
{
    if (program_count < 0) program_count = process_list(processes, countof(processes));
    return program_count;
}

/* 2: the system's own program, never opened. 1: a host of drivers or services, or the watchdog:
 * asked about, never read. 0: any other program. */
static int program_kind(const ProcessInfo *p)
{
#if RIDGE_CE
    const wch *name = base_name(p->exe);
    if (wstr_eq_nocase(name, L"NK.EXE") || p->base >= SYSTEM_FROM) return 2;
    if (wstr_eq_nocase(name, L"udevice.exe") || wstr_eq_nocase(name, L"servicesd.exe") || wstr_eq_nocase(name, L"WatchDog.exe"))
        return 1;
#else
    (void)p;
#endif
    return 0;
}

/* On a PC only this program's own memory is ever looked at: everything else there is its owner's. */
static int may_look_at(const ProcessInfo *p)
{
#if RIDGE_CE
    (void)p;
    return 1;
#else
    return p->process_id == facts.own_id;
#endif
}

static void program_close(void)
{
    if (opened.handle && os.CloseHandle) os.CloseHandle(opened.handle);
    opened.handle = NULL;
    opened.id = 0;
    opened.proved = 0;
    forget_answers();
}

/* Rule 4: one page of the system's main library, read through this program's handle, must be
 * what we see at the same address ourselves. */
static int proof_read(HANDLE process, int own)
{
    static u8 theirs[PAGE];
    i32 i;
    for (i = 0; i < facts.proofs; i++) {
        uptr done = 0, page = facts.proof[i];
        int answer = page_answer(process, page);
        if (answer == 0 || answer == -2) continue;               /* not in use in that program: it has not come to that page yet */
        if (answer < 0 && !own && !facts.silent) continue;       /* no word about the page: read only where no question is ever answered */
        if (!os.ReadProcessMemory(process, (const void *)page, theirs, PAGE, &done) || done != PAGE) continue;
        return memcmp(theirs, (const void *)page, PAGE) == 0;    /* the first page that could be read decides */
    }
    return 0;
}

/* Open a program for asking and reading. One is open at a time, and it stays open while one item
 * after another is taken from it. NULL when it cannot be opened. */
static HANDLE program_open(u32 id, const wch *name)
{
    if (opened.handle && opened.id == id) return opened.handle;
    program_close();
    if (!os.OpenProcess || !os.CloseHandle) return NULL;
    job_log_goes_on();
    log_line("copy: opening %w (%08x)", name, id);
    opened.handle = os.OpenProcess(0x0410, 0, id); /* "ask and read"; the unit is said to ignore the number */
    if (!opened.handle) {
        opened.handle = os.OpenProcess(0, 0, id); /* as its documentation asks for */
        if (opened.handle) log_line("copy: it opened with no access asked for, not with 0x0410");
    }
    if (!opened.handle) {
        log_line("copy: it could not be opened, error %u", os.GetLastError ? os.GetLastError() : 0);
        return NULL;
    }
    opened.id = id;
    opened.proved = -1;
    forget_answers();
    return opened.handle;
}

/* The questions about ourselves, once in a run, before any other program is read. */
static void ask_about_ourselves(void)
{
    static const wch *self_name;
    uptr candidates[4], own_base = 0;
    i32 i, n;
    HANDLE self;
    if (facts.asked) return;
    facts.asked = 1;
    facts.state_ok = facts.extent_ok = facts.silent = 0;
    facts.proof_page = 0;
    facts.proofs = 0;
    facts.own_id = 0;
    /* A function of the system's main library that this program calls: its page is in use here,
     * and in every other program at the same address. */
    memset(candidates, 0, sizeof candidates);
    memcpy(&candidates[0], &os.GetTickCount, sizeof(uptr));
    memcpy(&candidates[1], &os.Sleep, sizeof(uptr));
    memcpy(&candidates[2], &os.GetLastError, sizeof(uptr));
    memcpy(&candidates[3], &os.CloseHandle, sizeof(uptr));
    for (i = 0; i < countof(candidates); i++) {
        uptr page = candidates[i] & ~(uptr)(PAGE - 1);
#if RIDGE_CE && !RIDGE_STANDIN
        if (page < LIBRARIES_FROM || page >= USER_END) continue; /* not where a library lies: not a page to prove anything with */
#endif
        if (!page || (facts.proofs && facts.proof[facts.proofs - 1] == page) || (facts.proofs > 1 && facts.proof[0] == page)) continue;
        facts.proof[facts.proofs++] = page;
    }
    facts.proof_page = facts.proof[0];
    n = programs();
    self_name = base_name(path_self);
    for (i = 0; i < n && !facts.own_id; i++)
        if (processes[i].process_id && wstr_eq_nocase(base_name(processes[i].exe), self_name)) {
            facts.own_id = processes[i].process_id;
            own_base = processes[i].base;
        }
    log_line("copy: about ourselves: id %08x, base %P, proof page %P", facts.own_id, own_base, facts.proof_page);
    if (!facts.own_id || !facts.proof_page || !os.OpenProcess || !os.CloseHandle || !os.ReadProcessMemory) return;
    self = os.OpenProcess(0x0410, 0, facts.own_id);
    if (!self) self = os.OpenProcess(0, 0, facts.own_id);
    if (!self) {
        log_line("copy: about ourselves: our own program could not be opened, error %u", os.GetLastError ? os.GetLastError() : 0);
        return;
    }
    forget_answers();
    {
        int answer = -1, same;
        for (i = 0; i < facts.proofs; i++) {
            /* What the system says about each of these pages, as it says it: whatever comes of the rest, this is on the stick. */
            MEMORY_INFO raw;
            uptr got;
            memset(&raw, 0, sizeof raw);
            got = os.VirtualQueryEx ? os.VirtualQueryEx(self, (const void *)facts.proof[i], &raw, sizeof raw) : 0;
            log_line("copy: about ourselves: page %P: an answer of %u bytes; start %P, set aside at %P, %P bytes, state %x, protection %x, kind %x",
                     facts.proof[i], (u32)got, (uptr)raw.base, (uptr)raw.allocation_base, raw.size, raw.state, raw.protection, raw.kind);
        }
        forget_answers();
        for (i = 0; i < facts.proofs && answer != 1; i++) answer = page_answer(self, facts.proof[i]);
        forget_answers();
        same = proof_read(self, 1);
        facts.state_ok = answer == 1 && same;
        facts.silent = answer == -1 && same; /* no answer at all; an answer that cannot be read is another matter, and nothing is read on it */
        log_line("copy: about ourselves: a page that is in use is %s by the system, and read back %s",
                 answer == 1 ? "called readable" : answer == 0 ? "NOT called readable" : answer == -2 ? "answered about in a form this program cannot read" : "not answered about",
                 same ? "right" : "WRONG or not at all");
        if (facts.silent) log_line("copy: the system answers no question about memory: only libraries at their listed places are read, by trial");
    }
    if (own_base) {
        u32 by_header = image_size(self, own_base), by_system = copy_image_extent(self, own_base, PAGE);
        facts.extent_ok = by_header && by_system >= by_header && by_system <= ((by_header + 0xFFFFu) & ~0xFFFFu);
        log_line("copy: about ourselves: %u bytes by our own header, %u by the system's answers: its answers about how far a program reaches are %s",
                 by_header, by_system, facts.extent_ok ? "used" : "not used");
    }
    os.CloseHandle(self);
    forget_answers();
}

/* Write a piece of a memory image and keep count of it. 0 when the write did not go through. */
static int put(HANDLE out, const u8 *data, u32 n, u32 *crc, u32 *written)
{
    if (!file_write(out, data, n)) {
        write_failed();
        return 0;
    }
    *crc = crc32_update(*crc, data, n);
    *written += n;
    job_bytes(n);
    return 1;
}

/* Write the pages of zeros that stand for pages that were not read. 0 when a write failed or a
 * stop was asked for on the way; what is left then is still in *zeros. */
static int put_zeros(HANDLE out, u32 *zeros, u32 *unreadable, u32 *crc, u32 *written)
{
    static const u8 nothing[PAGE];
    for (; *zeros; (*zeros)--, (*unreadable)++) {
        if (job_should_stop()) return 0;
        if (!put(out, nothing, PAGE, crc, written)) return 0;
    }
    return 1;
}

static int image_in_a_folder; /* the image that is taken next is one stretch of many of one program: see take_image */

/* How the stretch of an image was found; it goes into the image's line. */
enum { BY_LIST, BY_HEADER, BY_SYSTEM, BY_LEADING, BY_RANGE, BY_SHARED };
static const char *const found_by[] = {"from-its-list", "from-its-header", "from-the-system", "leading-stretch", "as-asked", "shared-as-asked"};

/* Take one image: the pages of [base, base + size) of the program that is open, each under
 * rule 3. A page that is not read goes into the file as zeros, so that every other page is at
 * its place. Nothing is written for an image of which not one page was read. Every outcome
 * leaves a line in the list.
 *
 * Returns 1 when the matter is settled for this piece of memory: it was written, was there
 * already, or cannot be had. 0 when a write to the stick failed or the work was stopped.
 * -1 when this program could not give it (nothing of it could be read, or the program ended on
 * the way): another program that has the same library may still give it. Every failed line is
 * counted here, so that the number of failures is the number of failed lines; in a sweep, what
 * one program could not give is no failure. */
static int take_image(u32 process_id, const wch *name, uptr base, u32 size, int how, int asked)
{
    wch relative[PATH_CAP], spared[48];
    HANDLE process = opened.handle, out = BAD_HANDLE;
    u32 offset = 0, crc = 0, unreadable = 0, there = 0, pages = 0, filled = 0, zeros = 0, left_alone = 0, spared_now = 0;
    u32 in_use_before = 0, in_use_after = 0, failed_run = 0, unanswered_run = 0, tried = 0, i;
    int failed = 0, stopped = 0, cut = 0, more = 0, ok, by_trial, got;
    const char *result = "memory";
    name = base_name(name); /* if the system gives a library's name with its path: the image is named by the last part */
    size = (size + PAGE - 1) & ~(PAGE - 1);
    if (image_in_a_folder) {
        /* A stretch of what a program holds of its own: a folder for the program, and in it a name
         * of eight digits and three letters, the address. The unit's file system gives a file with
         * a longer name a short, numbered one as well, and it has no number for the thousandth
         * file of a folder whose names begin alike: the navigation program holds more than 999
         * stretches, and the thousandth could not be made (T-0012). A name that is short already
         * needs no second one. How long the stretch is, is the length of the file. */
        i32 at;
        wfmt(relative, PATH_CAP, "memory\\%w-%08x\\%08x.BIN", name, process_id, (u32)base);
        for (at = wstr_len(relative) - 12; at >= 0 && relative[at] && relative[at] != '.'; at++)
            if (relative[at] >= 'a' && relative[at] <= 'f') relative[at] = (wch)(relative[at] - 'a' + 'A');
    } else {
        wfmt(relative, PATH_CAP, "memory\\%w-%08x-at-%P-for-%x.bin", name, process_id, base, size);
    }
    job_current(relative);
    if (wstr_len(relative) >= PATH_CAP - 1 || !out_fits(relative)) {
        /* The name comes from the system. One the gate does not let through is not a failed write. */
        writer_put(&list, "%s\t\t\t\tmemory %w in %08x at %P for %x\r\n", out_plain(relative) ? "path-too-long" : "name-refused",
                   name, process_id, base, size);
        if (asked) job_item(0);
        return 1;
    }
    if (out_size_of(relative, &there) && there == size) {
        writer_put(&list, "already-copied\t\t\t\tmemory %w in %08x at %P for %x\r\n", name, process_id, base, size);
        return 1;
    }
    /* When the system answers no question at all, only a library at its listed place is read,
     * a page at a time: nothing else lies in that part of the addresses. */
    by_trial = (facts.silent && how == BY_LIST) || how == BY_SHARED; /* "shared": where the system says nothing of a page, the read is tried */
    job_log_goes_on();
    log_line("copy: reading %w in %08x: %P for %x, %s%s", name, process_id, base, size, found_by[how], by_trial && how != BY_SHARED ? ", by trial" : "");
    while (pages * PAGE < size && !failed && !stopped && !cut) {
        u8 *page = chunk + filled;
        uptr address = base + (uptr)pages * PAGE;
        int verdict = page_answer(process, address);
        if (verdict > 0) in_use_before++;
        if (job_should_stop()) {
            stopped = 1;
            break;
        }
        got = read_page(process, address, page, by_trial && verdict < 0);
        if (by_trial && verdict == -1) tried++; /* read without the system's word about the page */
        pages++;
        if ((pages & 63) == 0) job_alive();
        if (got <= 0) {
            zeros++;
            if (got < 0) spared_now++; /* left alone, on the system's word or for want of it */
            failed_run = got == 0 ? failed_run + 1 : 0;
            unanswered_run = (verdict < 0 && !by_trial) ? unanswered_run + 1 : 0;
            /* Sixty-four reads in a row that fail, or sixteen pages in a row the system says
             * nothing about while it answers for others: this is not going anywhere. */
            if (failed_run >= 64 || unanswered_run >= 16) cut = 1;
            if ((zeros & 63) == 0) job_alive();
            continue;
        }
        failed_run = unanswered_run = 0;
        if (out == BAD_HANDLE) {
            /* The first page that could be read: now there is something to write. */
            if (!room_for(size)) {
                writer_put(&list, "no-room\t%u\t\t\tmemory %w in %08x\r\n", size, name, process_id);
                job_item(0);
                copy_no_room++;
                return 1;
            }
            out = out_create(relative);
            if (out == BAD_HANDLE) {
                writer_put(&list, "cannot-create\t%u\t\t\tmemory %w in %08x\r\n", size, name, process_id);
                job_item(0);
                copy_write_failed++;
                write_failed();
                return 0;
            }
        }
        if (zeros) {
            if (filled && !put(out, chunk, filled, &crc, &offset)) failed = 1;
            if (!failed && !put_zeros(out, &zeros, &unreadable, &crc, &offset)) {
                if (zeros && job_should_stop())
                    stopped = 1;
                else
                    failed = 1;
            }
            left_alone += spared_now; /* they are in the file now, as zeros */
            spared_now = 0;
            if (failed || stopped) break;
            memmove(chunk, page, PAGE);
            filled = 0;
        }
        filled += PAGE;
        if (filled == CHUNK) {
            if (!put(out, chunk, filled, &crc, &offset)) failed = 1;
            filled = 0;
        }
    }
    if (out == BAD_HANDLE && (how == BY_RANGE || how == BY_SHARED) && !stopped && pages) {
        /* A chosen range is a question, and "nothing there" is an answer to it: zeros, and counted. */
        if (!room_for(size)) {
            writer_put(&list, "no-room\t%u\t\t\tmemory %w in %08x\r\n", size, name, process_id);
            job_item(0);
            copy_no_room++;
            return 1;
        }
        out = out_create(relative);
        if (out == BAD_HANDLE) {
            writer_put(&list, "cannot-create\t%u\t\t\tmemory %w in %08x\r\n", size, name, process_id);
            job_item(0);
            copy_write_failed++;
            write_failed();
            return 0;
        }
    }
    if (out == BAD_HANDLE) {
        /* Not one page was read. A file full of zeros would only look like a copy. */
        writer_put(&list, "not-readable\t%u\t\t%u-of-%u-pages-not-touched\tmemory %w in %08x at %P for %x\r\n", size, spared_now, pages, name,
                   process_id, base, size);
        if (asked) job_item(0);
        return stopped ? 0 : -1; /* through this program; another that has it may be let read */
    }
    if (!failed && !stopped) {
        if (filled && !put(out, chunk, filled, &crc, &offset)) failed = 1;
        if (!failed) {
            /* What was not read after the last page that was: zeros too, to the image's full length. */
            zeros += (size - pages * PAGE) / PAGE;
            if (!put_zeros(out, &zeros, &unreadable, &crc, &offset)) {
                if (zeros && job_should_stop())
                    stopped = 1;
                else
                    failed = 1;
            }
            left_alone += spared_now;
        }
    }
    /* A flush the system refuses is believed only if the stick does not show the file whole either. */
    if (!out_close(out) && !failed && !stopped && !(out_size_of(relative, &there) && there == offset)) {
        failed = 1;
        write_failed();
    }
    forget_answers();
    if (failed)
        result = "memory-write-error";
    else if (stopped)
        result = "memory-stopped";
    else if (unreadable && !by_trial && page_answer(process, base) < 0 && !proof_read(process, 0))
        /* Pages were not read, and now the program answers nothing and its proof page is gone:
         * it ended while it was read. What is in the file is not the whole of it. */
        result = "memory-program-ended";
    /* Did the reading change anything in the other program? Asked again, page by page. */
    forget_answers();
    for (i = 0; i < pages && !failed && !stopped; i++)
        if (page_answer(process, base + (uptr)i * PAGE) > 0) in_use_after++;
    /* Is there more right behind it? Asked, never read: that page is not known to be part of anything. */
    if (how != BY_LIST && how != BY_RANGE && how != BY_SHARED && !cut
#if RIDGE_CE
        && base + size < LIBRARIES_FROM /* a program's image; nothing is asked beyond where programs lie */
#endif
    )
        more = page_answer(process, base + size) > 0;
    if (left_alone)
        wfmt(spared, countof(spared), ",%u-of-them-not-touched", left_alone);
    else
        spared[0] = 0;
    log_line("copy: %w: %u pages, %u read, %u in use before and %u after", name, pages, pages - unreadable, in_use_before, in_use_after);
    writer_put(&list, "%s\t%u\t%08x\t%u-pages-unreadable%w%s%s%s\t%w in %08x at %P for %x\r\n", result, offset, crc, unreadable, spared,
               by_trial && (how != BY_SHARED || tried) ? ",by-trial" : "", more ? ",more-follows" : "", cut ? ",given-up-on-the-way" : "", name, process_id,
               base, size);
    list_sync();
    if (result[6] != 0) { /* cut: what is on the stick is not the whole of it */
        if (!failed && !stopped) { /* the program ended while it was read */
            if (asked) job_item(0);
            return -1;
        }
        job_item(0);
        if (failed) copy_write_failed++;
        return 0;
    }
    /* "Written" means most of it could be read. A chosen range is a question, and "nothing
     * there" is an answer to it. */
    ok = offset > 0 && (how == BY_RANGE || how == BY_SHARED || unreadable * 2 * PAGE < offset);
    if (ok) {
        copied++;
        write_errors = 0;
    }
    if (ok || asked) job_item(ok); /* in a sweep, a part that is mostly closed is not a failure */
    return 1;
}

/* Rule 2 for a library: at the place and with the size its list gives, in the part of the
 * addresses that is kept for libraries. */
static int library_place_ok(uptr base, u32 size)
{
    if (size > LARGEST_IMAGE || (base & (PAGE - 1))) return 0; /* pages are read whole: an image begins on one */
    size = (size + PAGE - 1) & ~(PAGE - 1);                    /* as it will be read */
#if RIDGE_CE
    if (base < LIBRARIES_FROM || base >= USER_END || size > USER_END - base) return 0;
#endif
    return base != 0 && size != 0;
}

/* Rule 2 for a program: how far it reaches from its base. 0 when that cannot be established;
 * *how says which way it was. */
static u32 program_stretch(HANDLE process, uptr base, int *how)
{
    u32 size;
#if RIDGE_CE
    if (base < PROGRAMS_FROM || base >= LIBRARIES_FROM || (base & 0xFFFFu)) return 0;
#endif
    *how = BY_HEADER;
    size = image_size(process, base);
    if (size && size <= LARGEST_IMAGE) return size;
    if (facts.extent_ok) {
        *how = BY_SYSTEM;
        size = copy_image_extent(process, base, PAGE);
        if (size) return size;
    }
    if (facts.state_ok) {
        *how = BY_LEADING;
        size = leading_stretch(process, base);
        log_line("copy: its leading stretch of pages in use that cannot be written: %u bytes", size);
        return size;
    }
    return 0;
}

/* Lines that say why something by name may be missing though it runs: the list of programs
 * could not be had, or it is full. 0 when there is no list at all. */
static int programs_listed(i32 n, const char *line, const wch *what)
{
    if (n == 0) {
        writer_put(&list, "no-list-of-programs\t\t\t\t%s %w\r\n", line, what);
        job_item(0);
        return 0;
    }
    if (process_list_more)
        writer_put(&list, "program-list-full\t\t\t\t%s %w: only the first %d programs are looked at\r\n", line, what, n);
    return 1;
}

/* The line for something that was asked for by name and found in no program: when the list of
 * programs was full, it may still be running beyond the list's end, and the line says that. */
static void not_found(const char *result, const char *line, const wch *what)
{
    writer_put(&list, "%s\t\t\t\t%s %w\r\n", process_list_more ? "not-among-the-listed" : result, line, what);
    job_item(0);
}

/* Can the memory of other programs be read at all in this run? Says why not, once for a line. */
static int reading_possible(const char *line, const wch *what)
{
    if (!os.OpenProcess || !os.ReadProcessMemory || !os.CloseHandle) {
        writer_put(&list, "no-system-function\t\t\t\t%s %w\r\n", line, what);
        job_item(0);
        return 0;
    }
    ask_about_ourselves();
    if (!facts.state_ok && !facts.silent) {
        /* The system's answers about our own program are not what they must be: then its
         * answers about other programs cannot be gone by, and nothing of theirs is touched. */
        writer_put(&list, "answers-not-trusted\t\t\t\t%s %w\r\n", line, what);
        job_item(0);
        return 0;
    }
    return 1;
}

/* Open a program an item is wanted from, with a line if that or its proof does not hold. */
static int program_ready(const ProcessInfo *p, const char *line, const wch *what, int asked)
{
    if (!program_open(p->process_id, base_name(p->exe))) {
        writer_put(&list, "cannot-open-process\t\t\t\t%s %w in %08x\r\n", line, what, p->process_id);
        if (asked) job_item(0);
        return 0;
    }
    if (opened.proved < 0) {
        opened.proved = os.ReadProcessMemory ? proof_read(opened.handle, 0) : 0;
        if (!opened.proved) log_line("copy: the proof read through %w did not match: nothing is read from it", base_name(p->exe));
    }
    if (!opened.proved) {
        writer_put(&list, "proof-read-failed\t\t\t\t%s %w in %08x\r\n", line, what, p->process_id);
        if (asked) job_item(0);
        return 0;
    }
    return 1;
}

/* The program's own image, by rule 2. */
static int take_program(const ProcessInfo *p, const char *line, int asked)
{
    const wch *name = base_name(p->exe);
    uptr base = p->base;
    u32 size;
    int how = BY_HEADER;
#if RIDGE_CE
    if (!base) base = PROGRAMS_FROM; /* where every program on the unit begins, when its list does not say */
#endif
    if (!base) {
        writer_put(&list, "size-unknown\t\t\t\t%s %w in %08x: the list gives no base\r\n", line, name, p->process_id);
        return 1;
    }
    /* The programs that draw the car's own picture are the last to be read, and only while every
     * read the system allowed so far has also gone through. */
    if (allowed_reads_failed > 2) {
        writer_put(&list, "left-alone\t\t\t\t%s %w in %08x: reads the system allowed have failed before\r\n", line, name, p->process_id);
        if (asked) job_item(0);
        return 1;
    }
    if (!program_ready(p, line, name, asked)) return -1;
    size = program_stretch(opened.handle, base, &how);
    if (!size) {
        writer_put(&list, "size-unknown\t\t\t\t%s %w in %08x at %P\r\n", line, name, p->process_id, base);
        if (asked) job_item(0);
        return 1;
    }
    return take_image(p->process_id, name, base, size, how, asked);
}

static void copy_memory(const wch *name)
{
    i32 i, n, found = 0, pass;
    if (have_file(name)) {
        /* This run has copied a file of that name whole. Nothing of another program is touched for it. */
        writer_put(&list, "have-the-file\t\t\t\tmemory %w\r\n", name);
        return;
    }
    n = programs();
    if (!programs_listed(n, "memory", name)) return;
    if (!reading_possible("memory", name)) return;
    /* A library is the same in every program that has it. Our own program first: what it has
     * loaded can be read without touching another program at all. Then the others in the list's
     * order; if one could not give it, the next one that has it is tried. */
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < n && !job_should_stop() && !given_up; i++) {
            const ProcessInfo *p = &processes[i];
            Search s;
            if (!p->process_id || (p->process_id == facts.own_id) != (pass == 0) || program_kind(p) || !may_look_at(p)) continue;
            s.wanted = name;
            s.base = 0;
            s.size = 0;
            module_list(p->process_id, match_module, &s);
            if (!s.base) continue;
#if RIDGE_CE
            /* The program itself, if the unit lists it among its own libraries: taken as a program, below. */
            if (s.base < LIBRARIES_FROM && wstr_eq_nocase(base_name(p->exe), name)) continue;
#endif
            found = 1;
            if (!program_ready(p, "memory", name, 1)) continue;
            if (!s.size) {
                /* Listed without a size: its own header may give one. Nothing is guessed, and the header is
                 * asked for only at a place where a library can lie. */
                if (library_place_ok(s.base, PAGE)) s.size = image_size(opened.handle, s.base);
                log_line("copy: %w is listed without a size; its header gives %u", name, s.size);
            }
            if (!library_place_ok(s.base, s.size)) {
                /* Not at a place or of a size that is believed, as this program lists it: the next one that has it is tried. */
                writer_put(&list, "size-not-believed\t%u\t\t\tmemory %w in %08x at %P\r\n", s.size, name, p->process_id, s.base);
                job_item(0);
                continue;
            }
            if (take_image(p->process_id, name, s.base, s.size, BY_LIST, 1) >= 0) return; /* settled, or the stick failed */
        }
    }
    if (found || job_should_stop() || given_up) return;
    /* No library of that name: a program, then. It is not in its own list of libraries on the unit. */
    for (i = 0; i < n && !job_should_stop() && !given_up; i++) {
        const ProcessInfo *p = &processes[i];
        if (!p->process_id || !wstr_eq_nocase(base_name(p->exe), name) || !may_look_at(p)) continue;
        found = 1;
        if (program_kind(p)) {
            writer_put(&list, "left-alone\t\t\t\tmemory %w in %08x: %s\r\n", name, p->process_id,
                       program_kind(p) == 2 ? "the system's own program is never opened" : "a host of drivers or services is never read");
            job_item(0);
            continue;
        }
        take_program(p, "memory", 1);
    }
    if (!found && !job_should_stop() && !given_up) not_found("not-loaded", "memory", name); /* only when every program was looked at */
}

static uptr hex_number(const char **p)
{
    uptr v = 0;
    while (**p == ' ') (*p)++;
    for (;; (*p)++) {
        char c = **p;
        if (c >= '0' && c <= '9') v = (v << 4) | (uptr)(c - '0');
        else if (c >= 'a' && c <= 'f') v = (v << 4) | (uptr)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v = (v << 4) | (uptr)(c - 'A' + 10);
        else break;
    }
    return v;
}

/* "program first last": the memory of that program from first up to, not including, last. Only
 * a plan file has such a line. The pages are still each under rule 3, and the stretch has to lie
 * where programs and libraries lie. */
static void copy_range(const char *text)
{
    char narrow[80];
    wch name[80];
    uptr first, last;
    i32 i, n = 0, found = 0;
    while (*text && *text != ' ' && n < (i32)sizeof narrow - 1) narrow[n++] = *text++;
    narrow[n] = 0;
    wide_from_utf8(name, countof(name), narrow);
    first = hex_number(&text);
    last = hex_number(&text);
    /* Memory is read a page at a time, so the range is widened to whole pages. */
    if (name[0] && last > first) {
        first &= ~(uptr)(PAGE - 1);
        last = (last + PAGE - 1) & ~(uptr)(PAGE - 1);
    }
    if (!name[0] || last <= first || last - first > 0x10000000u
#if RIDGE_CE
        || first < PROGRAMS_FROM || last > USER_END
#endif
    ) {
        writer_put(&list, "bad-range\t\t\t\t%s %P %P\r\n", narrow, first, last);
        job_item(0);
        return;
    }
    n = programs();
    if (!programs_listed(n, "range", name)) return;
    if (!reading_possible("range", name)) return;
    for (i = 0; i < n && !job_should_stop() && !given_up; i++) {
        const ProcessInfo *p = &processes[i];
        if (!p->process_id || !wstr_eq_nocase(base_name(p->exe), name) || !may_look_at(p)) continue;
        found = 1;
        if (program_kind(p)) {
            writer_put(&list, "left-alone\t\t\t\trange %w in %08x: this program is never read\r\n", name, p->process_id);
            job_item(0);
            continue;
        }
        if (!program_ready(p, "memory", name, 1)) continue;
        /* The first program of that name that can be read from. */
        if (take_image(p->process_id, name, first, (u32)(last - first), BY_RANGE, 1) >= 0) break;
    }
    if (!found && !job_should_stop() && !given_up) not_found("not-running", "range", name);
}

/* "shared PROGRAM FIRST LAST": a piece of the memory that programs share with each other, as the named program
 * has it, from FIRST up to, not including, LAST. Only a plan file has such a line.
 *
 * The car's programs keep things they all look at in memory that each of them has as a view at the same
 * address: the table of the panels on the screen is one (docs/vehicle/phone-picture.md). Such memory lies
 * above where programs and libraries lie, where no other line of a plan reads. This line reads there, and only
 * there: the range has to lie between 60000000 and 70000000 and be at most one megabyte. It reads through the
 * named program's handle, a page at a time, as every other read of memory does, and writes nothing. A page the
 * system says is in use and plain is read, whatever kind it is called (a view is what lies there); a page it
 * says is free, set aside or marked is not touched; where it says nothing about a page, the read is tried, and
 * a read of nothing fails and harms nothing. It opens no shared memory by its name: that would make the memory
 * where it did not exist, and what its makers find there then is not known. */
#define SHARED_MOST 0x100000u
#if RIDGE_CE
static u32 shared_times; /* how many such lines this piece of work has carried out: each copy after the first has its number in its name */
#endif

static void copy_shared(const char *text)
{
#if RIDGE_CE
    char narrow[80];
    wch name[80], called[112];
    uptr first, last;
    i32 i, n = 0, found = 0;
    while (*text && *text != ' ' && n < (i32)sizeof narrow - 1) narrow[n++] = *text++;
    narrow[n] = 0;
    wide_from_utf8(name, countof(name), narrow);
    first = hex_number(&text);
    last = hex_number(&text);
    while (*text == ' ') text++;
    if (name[0] && last > first) {
        first &= ~(uptr)(PAGE - 1);
        last = (last + PAGE - 1) & ~(uptr)(PAGE - 1);
    }
    if (!name[0] || *text || last <= first || last - first > SHARED_MOST || first < USER_END || last > SHARED_END) {
        writer_put(&list, "bad-range\t\t\t\tshared %s %P %P\r\n", narrow, first, last);
        job_item(0);
        return;
    }
    n = programs();
    if (!programs_listed(n, "shared", name)) return;
    if (!reading_possible("shared", name)) return;
    /* A plan reads the same piece more than once: before a phone session, during it and after. A copy of the same
     * piece under the same name would be passed over as copied already, so every one after the first says which it is. */
    if (++shared_times > 1) wfmt(called, countof(called), "%w.shared.%u", name, shared_times);
    else wfmt(called, countof(called), "%w.shared", name);
    for (i = 0; i < n && !job_should_stop() && !given_up; i++) {
        const ProcessInfo *p = &processes[i];
        if (!p->process_id || !wstr_eq_nocase(base_name(p->exe), name) || !may_look_at(p)) continue;
        found = 1;
        if (program_kind(p)) {
            writer_put(&list, "left-alone\t\t\t\tshared %w in %08x: this program is never read\r\n", name, p->process_id);
            job_item(0);
            continue;
        }
        if (!program_ready(p, "memory", name, 1)) continue;
        /* The first program of that name that can be read from. */
        shared_reading = 1;
        forget_answers();
        found = take_image(p->process_id, called, first, (u32)(last - first), BY_SHARED, 1) >= 0 ? 2 : 1;
        shared_reading = 0;
        forget_answers();
        if (found == 2) break;
    }
    if (!found && !job_should_stop() && !given_up) not_found("not-running", "shared", name);
#else
    writer_put(&list, "not-on-a-pc\t\t\t\tshared %s\r\n", text);
#endif
}

/* ---- what a program holds of its own ----
 *
 * "own NAME [megabytes]": every stretch of memory that the named program has in use, may write
 * and shares with no one, in the part of the addresses below where libraries lie: its data, the
 * slots through which it calls other libraries, its heaps and its stacks, as they are while it
 * runs. The program's code and its constants are not taken; they cannot be written, and "memory"
 * and "loaded" give those. Each stretch becomes an image of its own, named NAME.own, and every
 * page of it is read under rule 3 like any other page. A stretch larger than the limit is left
 * out and named in the list, and so is everything once eight times the limit has been taken. The
 * limit is 8 MB when the line gives none, and never more than 64.
 *
 * The system's answers say where the stretches are, as for the map; they are a guide only, and
 * each page is still asked about by itself before it is read.
 *
 * This shows the state of the car's programs: where a picture is placed right now, and through
 * which slot a call goes. It also holds what the driver and the driver's phone have told the car,
 * so what it brings back is kept out of the repository like everything else from the car, and
 * nothing of it is repeated in a document. */
#define OWN_LIMIT_MB 8u
#define OWN_LIMIT_MOST_MB 64u
#define OWN_TOTAL_TIMES 8u
#define KIND_OWN 0x20000u

#if RIDGE_CE
static int writable(u32 protection)
{
    u32 kind = protection & 0xFFu;
    return plain(protection) && (kind == 0x04 || kind == 0x08 || kind == 0x40 || kind == 0x80);
}

static struct {
    u32 taken, bytes, too_large, over;
} own;

/* A plan may gather what a program holds of its own more than once in a run, to see it before
 * and after something: every time after the first has its number in the name, "p.exe.own.2". */
static struct {
    u32 id, times;
} own_times[16];
static i32 own_times_count;

/* One gathered stretch. 0 when a write to the stick failed or the work was stopped. */
static int own_stretch(const ProcessInfo *p, const wch *label, uptr from, uptr end, u32 limit, u32 most)
{
    u32 size = (u32)(end - from);
    int settled;
    if (size > limit) {
        writer_put(&list, "too-large\t%u\t\t\t%w in %08x at %P for %x\r\n", size, label, p->process_id, from, size);
        own.too_large++;
        return 1;
    }
    if (own.bytes + size > most) {
        writer_put(&list, "over-the-total\t%u\t\t\t%w in %08x at %P for %x\r\n", size, label, p->process_id, from, size);
        own.over++;
        return 1;
    }
    image_in_a_folder = 1;
    settled = take_image(p->process_id, label, from, size, BY_RANGE, 0);
    image_in_a_folder = 0;
    if (settled == 0) return 0;
    own.taken++;
    own.bytes += size;
    return 1;
}
#endif

static void copy_own(const char *text)
{
#if RIDGE_CE
    char narrow[80];
    static wch name[80], label[96]; /* kept off the stack */
    u32 megabytes = 0, limit, most, asked = 0, silent = 0;
    i32 i, n = 0, found = 0;
    while (*text && *text != ' ' && n < (i32)sizeof narrow - 1) narrow[n++] = *text++;
    narrow[n] = 0;
    wide_from_utf8(name, countof(name), narrow);
    while (*text == ' ') text++;
    for (; *text >= '0' && *text <= '9' && megabytes < 1000; text++) megabytes = megabytes * 10 + (u32)(*text - '0');
    if (!name[0] || *text || megabytes > OWN_LIMIT_MOST_MB) {
        writer_put(&list, "bad-line\t\t\t\town %s %s\r\n", narrow, text);
        job_item(0);
        return;
    }
    if (!megabytes) megabytes = OWN_LIMIT_MB;
    limit = megabytes << 20;
    most = limit * OWN_TOTAL_TIMES;
    if (!os.VirtualQueryEx) {
        writer_put(&list, "no-system-function\t\t\t\town %w\r\n", name);
        job_item(0);
        return;
    }
    n = programs();
    if (!programs_listed(n, "own", name)) return;
    if (!reading_possible("own", name)) return;
    for (i = 0; i < n && !job_should_stop() && !given_up; i++) {
        const ProcessInfo *p = &processes[i];
        uptr at = PROGRAMS_FROM, from = 0, end = 0; /* the stretch being gathered is [from, end) */
        int go_on = 1;
        if (!p->process_id || !wstr_eq_nocase(base_name(p->exe), name) || !may_look_at(p)) continue;
        found = 1;
        if (program_kind(p)) {
            writer_put(&list, "left-alone\t\t\t\town %w in %08x: this program is never read\r\n", name, p->process_id);
            job_item(0);
            continue;
        }
        if (allowed_reads_failed > 2) {
            writer_put(&list, "left-alone\t\t\t\town %w in %08x: reads the system allowed have failed before\r\n", name, p->process_id);
            job_item(0);
            break;
        }
        if (!program_ready(p, "own", name, 1)) continue;
        {
            u32 times = 1;
            i32 k;
            for (k = 0; k < own_times_count && own_times[k].id != p->process_id; k++) {}
            if (k < own_times_count) {
                times = ++own_times[k].times;
            } else if (own_times_count < countof(own_times)) {
                own_times[own_times_count].id = p->process_id;
                own_times[own_times_count++].times = 1;
            }
            if (times > 1) wfmt(label, countof(label), "%w.own.%u", base_name(p->exe), times);
            else wfmt(label, countof(label), "%w.own", base_name(p->exe));
        }
        memset(&own, 0, sizeof own);
        log_line("copy: what %w (%08x) holds of its own: stretches of at most %u MB, %u MB in all", base_name(p->exe), p->process_id, megabytes,
                 megabytes * OWN_TOTAL_TIMES);
        while (go_on) {
            MEMORY_INFO info;
            uptr reach = 0;
            int answered = 0, fits = 0;
            if (at >= LIBRARIES_FROM || asked >= 200000 || job_should_stop() || given_up) {
                go_on = 0;
            } else {
                memset(&info, 0, sizeof info);
                asked++;
                answered = os.VirtualQueryEx(opened.handle, (const void *)at, &info, sizeof info) >= sizeof info && (uptr)info.base <= at &&
                           info.size >= PAGE && !(info.size & (PAGE - 1)) && (uptr)info.base + info.size > at;
                if (answered) {
                    reach = (uptr)info.base + info.size;
                    if (reach > LIBRARIES_FROM) reach = LIBRARIES_FROM;
                    fits = info.state == STATE_IN_USE && info.kind == KIND_OWN && writable(info.protection);
                }
                if ((asked & 255) == 0) job_alive();
            }
            if (fits && end > from && end == at) {
                end = reach; /* it goes on */
            } else {
                if (end > from && !own_stretch(p, label, from, end, limit, most)) go_on = 0;
                /* The answers were asked through the handle that take_image has just used for
                 * its own questions: nothing is kept from before. */
                from = end = 0;
                if (fits) {
                    from = at;
                    end = reach;
                }
            }
            if (answered) {
                at = reach;
                silent = 0;
            } else if (go_on) {
                silent++;
                at = silent <= 16 ? at + PAGE : (at + 0x10000u) & ~(uptr)0xFFFFu;
            }
        }
        log_line("copy: of its own, %w gave %u stretches of %u kB; %u were larger than %u MB and %u came after the total was reached; %u questions",
                 base_name(p->exe), own.taken, own.bytes >> 10, own.too_large, megabytes, own.over, asked);
        if (!own.taken && !own.too_large && !own.over && !job_should_stop() && !given_up) {
            writer_put(&list, "nothing-there\t\t\t\town %w in %08x\r\n", name, p->process_id);
            job_item(0);
        }
        list_sync();
        break; /* the first program of that name that can be read from */
    }
    if (!found && !job_should_stop() && !given_up) not_found("not-running", "own", name);
#else
    writer_put(&list, "not-on-a-pc\t\t\t\town %s\r\n", text);
    job_item(0);
#endif
}

/* ---- everything that is loaded in a program, or in all ---- */

/* Libraries this sweep is done with. A library that several programs have loaded sits at the
 * same address in all of them, so its address, size and name tell it apart. One is put here only
 * when the matter is settled; if the program it was read from could not give it, the next
 * program that has it is tried. */
static struct {
    uptr base;
    u32 size, name;
} swept[2048];
static i32 swept_count;
static int swept_full_said;

static int sweep_library(const MODULE_ENTRY *m, void *argument)
{
    const ProcessInfo *p = (const ProcessInfo *)argument;
    uptr base = (uptr)m->base;
    u32 name = name_mark(m->name), size = m->base_size;
    int settled;
    i32 i;
    if (job_should_stop() || given_up) return 0;
    for (i = 0; i < swept_count; i++)
        if (swept[i].base == base && swept[i].size == m->base_size && swept[i].name == name) return 1;
    if (!size && library_place_ok(base, PAGE)) size = image_size(opened.handle, base); /* listed without a size: its header may give one */
    if (!library_place_ok(base, size)) {
        writer_put(&list, "size-not-believed\t%u\t\t\tmemory %w in %08x at %P\r\n", m->base_size, base_name(m->name), p->process_id, base);
        settled = 1;
    } else {
        settled = take_image(p->process_id, m->name, base, size, BY_LIST, 0) > 0;
    }
    if (settled && swept_count < countof(swept)) {
        swept[swept_count].base = base;
        swept[swept_count].size = m->base_size;
        swept[swept_count].name = name;
        swept_count++;
    } else if (settled && !swept_full_said) {
        swept_full_said = 1;
        writer_put(&list, "library-list-full\t\t\t\tloaded: more than %d libraries; from here on one that several programs share may be written once for each\r\n",
                   (i32)countof(swept));
    }
    return 1;
}

/* "all", "self", or the name of a program: the image of the program and of every library loaded
 * in it. "self" is this program: what it has loaded is the system's main library, and reading
 * our own memory touches no other program. "all" is every program but the system's own, the
 * hosts of drivers and services and the watchdog. Read only, and each item under the four rules. */
static void copy_loaded(const wch *which)
{
    i32 i, n, found = 0;
    int all = wstr_eq_nocase(which, L"all"), self = wstr_eq_nocase(which, L"self");
#if !RIDGE_CE
    if (all) {
        /* Never on a PC: that would be the memory of everything its owner has open. */
        writer_put(&list, "not-on-a-pc\t\t\t\tloaded all\r\n");
        job_item(0);
        return;
    }
#endif
    n = programs();
    if (!programs_listed(n, "loaded", which)) return;
    if (!reading_possible("loaded", which)) return;
    swept_count = 0;
    swept_full_said = 0;
    extent_lines = 4; /* dozens of programs: a few lines each are enough */
    for (i = 0; i < n && !job_should_stop() && !given_up; i++) {
        const ProcessInfo *p = &processes[i];
        const wch *program = base_name(p->exe);
        i32 libraries;
        if (self ? p->process_id != facts.own_id : !all && !wstr_eq_nocase(program, which)) continue;
        if (!may_look_at(p)) continue;
        if (all && p->process_id == facts.own_id) continue; /* this program is no part of "all": "loaded self" asks for it */
        if (!p->process_id) {
            /* Id 0 would mean "this program" to the system. Passed over, but never without a line. */
            writer_put(&list, "no-program-id\t\t\t\tloaded %w\r\n", program);
            continue;
        }
        found = 1;
        if (program_kind(p)) {
            writer_put(&list, "left-alone\t\t\t\tloaded %w in %08x: %s\r\n", program, p->process_id,
                       program_kind(p) == 2 ? "the system's own program is never opened" : "a host of drivers or services is never read");
            if (!all) job_item(0); /* asked for by name */
            continue;
        }
        if (!program_ready(p, "loaded", program, !all)) continue;
        log_line("copy: everything loaded in %w (%08x)", program, p->process_id);
#if RIDGE_CE
        /* On the unit a program is not in its own list of libraries. */
        if (!self) take_program(p, "loaded", 0);
#endif
        if (!opened.handle || opened.id != p->process_id) continue; /* it went away on the way */
        libraries = module_list(p->process_id, sweep_library, (void *)p);
        if (libraries < 0) {
            writer_put(&list, "cannot-list-libraries\t\t\t\tloaded %w in %08x\r\n", program, p->process_id);
            if (!all) job_item(0);
        } else if (libraries == 0) {
            /* The list can be had and holds nothing. Not expected on the unit, and not a fault. */
            writer_put(&list, "no-libraries-listed\t\t\t\tloaded %w in %08x\r\n", program, p->process_id);
        }
    }
    extent_lines = 24;
    if (!found && !job_should_stop() && !given_up) not_found("not-running", "loaded", which);
}

/* ---- the map: what the system says about every stretch of a program's addresses ----
 *
 * Questions only: nothing is read. One row for each answer, as the system gave it, in
 * memory-map.tsv. It shows how this unit lays a program out and how it marks stacks, devices'
 * memory and views of files, which is what the next run needs to be exact. The system's own
 * program is not asked about. */
#if RIDGE_CE
static void map_program(Writer *map, const ProcessInfo *p)
{
    MEMORY_INFO info;
    static const uptr parts[4] = {PROGRAMS_FROM, LIBRARIES_FROM, USER_END, SHARED_END};
    static const char *const part_name[3] = {"the programs'", "the libraries'", "the shared memory's"};
    uptr at = PROGRAMS_FROM, free_from = 0, free_bytes = 0;
    u32 rows = 0, asked = 0, by_state[3] = {0, 0, 0}, marked = 0, views = 0, early = 0;
    i32 part;
    const wch *name = base_name(p->exe);
    if (!program_open(p->process_id, name)) {
        writer_put(map, "%08x\t%w\t(could not be opened)\r\n", p->process_id, name);
        return;
    }
    /* Three parts, each with limits of its own, so that the part where libraries lie, and the one above it where
     * the memory lies that programs share with each other, is reached whatever the part below it costs: at most
     * 20,000 rows and 200,000 questions for each. (The third part is asked about from version 0.7.0: the car's
     * programs keep the table of their panels there, and where each has it is what a line "shared" needs.) */
    for (part = 0; part < 3 && !job_should_stop(); part++) {
        u32 part_rows = 0, part_asked = 0, silent = 0;
        if (at < parts[part]) at = parts[part];
        while (at < parts[part + 1] && part_rows < 20000 && part_asked < 200000 && !job_should_stop()) {
            int answered;
            memset(&info, 0, sizeof info);
            part_asked++;
            answered = os.VirtualQueryEx(opened.handle, (const void *)at, &info, sizeof info) >= sizeof info && (uptr)info.base <= at &&
                       (uptr)info.base + info.size > at;
            /* Free addresses take one row for each stretch, however many answers the system cuts it into. */
            if (answered && info.state == STATE_FREE && (!free_bytes || free_from + free_bytes == (uptr)info.base)) {
                if (!free_bytes) free_from = (uptr)info.base;
                free_bytes += info.size;
                by_state[2] += (u32)(info.size / PAGE);
                at = (uptr)info.base + info.size;
                silent = 0;
                if ((part_asked & 255) == 0) job_alive();
                continue;
            }
            if (free_bytes) {
                writer_put(map, "%08x\t%w\t%P\t0\t%P\t%x\t0\t0\t0\r\n", p->process_id, name, free_from, free_bytes, STATE_FREE);
                part_rows++;
                free_bytes = 0;
            }
            if (!answered) {
                /* Silence is not the end: a unit may say nothing about addresses that are neither set
                 * aside nor in use. Sixteen pages on, then from one 64 kB line to the next; the limit
                 * on questions is what ends it. */
                silent++;
                at = silent <= 16 ? at + PAGE : (at + 0x10000u) & ~(uptr)0xFFFFu;
                if ((part_asked & 255) == 0) job_alive();
                continue;
            }
            silent = 0;
            if (info.state == STATE_FREE) continue; /* a free stretch that does not follow on the last: asked again, to begin a new row */
            writer_put(map, "%08x\t%w\t%P\t%P\t%P\t%x\t%x\t%x\t%x\r\n", p->process_id, name, (uptr)info.base, (uptr)info.allocation_base,
                       info.size, info.state, info.protection, info.allocation_protection, info.kind);
            part_rows++;
            by_state[info.state == STATE_IN_USE ? 0 : 1] += (u32)(info.size / PAGE);
            if (info.state == STATE_IN_USE && (info.protection & ~0xFFu)) marked += (u32)(info.size / PAGE);
            if (info.kind == KIND_VIEW_OF_A_FILE) views += (u32)(info.size / PAGE);
            at = (uptr)info.base + info.size;
            if ((part_asked & 255) == 0) job_alive();
        }
        if (free_bytes) {
            writer_put(map, "%08x\t%w\t%P\t0\t%P\t%x\t0\t0\t0\r\n", p->process_id, name, free_from, free_bytes, STATE_FREE);
            part_rows++;
            free_bytes = 0;
        }
        if (at < parts[part + 1]) {
            early |= 1u << part;
            writer_put(map, "%08x\t%w\t(%s part: stopped at %P, at the limit for one part)\r\n", p->process_id, name, part_name[part], at);
        }
        rows += part_rows;
        asked += part_asked;
    }
    writer_sync(map);
    log_line("copy: map of %w: %u rows from %u answers; pages in use %u, set aside or other %u, free %u; in use with a mark %u; views of files %u%s", name,
             rows, asked, by_state[0], by_state[1], by_state[2], marked, views,
             !early ? "" : early == 1 ? "; the programs' part not to its end" : early == 2 ? "; the libraries' part not to its end"
                                                                                              : early == 4 ? "; the shared memory's part not to its end"
                                                                                                           : "; more than one part not to its end");
}
#endif

static void copy_map(void)
{
#if RIDGE_CE
    static Writer map; /* large: kept off the stack */
    i32 i, n;
    if (!os.VirtualQueryEx || !os.OpenProcess || !os.CloseHandle) {
        writer_put(&list, "no-system-function\t\t\t\tmap\r\n");
        job_item(0);
        return;
    }
    ask_about_ourselves();
    n = programs();
    if (!programs_listed(n, "map", L"")) return;
    if (!writer_open(&map, L"memory-map.tsv")) {
        job_item(0);
        job_own_file_failed("memory-map.tsv");
        return;
    }
    writer_put(&map, "program\tname\tstart\tset aside at\tbytes\tstate\tprotection\tprotection when set aside\tkind\r\n");
    for (i = 0; i < n && !job_should_stop() && !given_up; i++) {
        const ProcessInfo *p = &processes[i];
        if (!p->process_id) continue;
        if (program_kind(p) == 2) {
            writer_put(&map, "%08x\t%w\t(the system's own program: not asked about)\r\n", p->process_id, base_name(p->exe));
            continue;
        }
        map_program(&map, p);
    }
    program_close();
    writer_close(&map);
    job_bytes(map.bytes);
    job_item(!map.failed);
    if (map.failed) job_own_file_failed("memory-map.tsv");
    writer_put(&list, "map\t%u\t\t\tmemory-map.tsv\r\n", map.bytes);
#else
    writer_put(&list, "not-on-a-pc\t\t\t\tmap\r\n");
    job_item(0);
#endif
}

/* ---- the plan ---- */

/* "wait NAME SECONDS": stay until a library of that name is loaded in some program, or the time
 * is up. This is how the program learns that a phone session has begun: the libraries that carry
 * the phone's picture are loaded only then. It asks for the lists of programs and of their
 * libraries, once every WAIT_STEP_MS, and reads nothing. Every look is a sign of life, so that the
 * watch over the work does not take a wait for a call that never came back. */
#define WAIT_STEP_MS 5000u
static int session_over(void); /* below, with the two words for a phone session */
#define WAIT_LONGEST 3600u /* seconds: no line waits longer, whatever it says; but the one below */
/* A "stick" line waits for the stick to come back, which is the phone session itself: it lasts as long as the drive. Until
 * version 0.8.2 it waited an hour at most like every other line, and a session ended there. Twelve hours. */
#define SESSION_LONGEST 43200u

static void copy_wait(const char *text)
{
    static wch name[PATH_CAP];
    char first[200];
    u32 seconds = 0, began = os_ticks(), looked = 0;
    i32 i, n = 0;
    int given = 0;
    while (*text == ' ') text++;
    while (*text && *text != ' ' && n < (i32)sizeof first - 1) first[n++] = *text++;
    first[n] = 0;
    while (*text == ' ') text++;
    for (; *text >= '0' && *text <= '9' && seconds < 100000u; text++) {
        seconds = seconds * 10 + (u32)(*text - '0');
        given = 1;
    }
    while (*text == ' ') text++;
    if (!first[0] || !given || *text) {
        writer_put(&list, "unknown-line\t\t\t\twait %s: a name and a number of seconds are wanted\r\n", first);
        job_item(0);
        return;
    }
    if (seconds > WAIT_LONGEST) seconds = WAIT_LONGEST;
    wide_from_utf8(name, countof(name), first);
    for (;;) {
        u32 waited = (os_ticks() - began) / 1000;
        i32 count;
        program_count = -1; /* the list of programs anew at every look: what is waited for is a change in it */
        count = programs();
        looked++;
        for (i = 0; i < count; i++) {
            const ProcessInfo *p = &processes[i];
            Search s;
            if (!p->process_id) continue; /* every program is looked at, the system's own too: a look reads nothing */
            s.wanted = name;
            s.base = 0;
            s.size = 0;
            module_list(p->process_id, match_module, &s);
            if (s.base) {
                log_line("copy: %w is loaded in %w (%08x) after %u s and %u looks", name, base_name(p->exe), p->process_id, waited, looked);
                writer_put(&list, "there\t\t\t\twait %w: loaded in %08x after %u s\r\n", name, p->process_id, waited);
                list_sync();
                job.waiting = 0;
                return;
            }
        }
        if (job_should_stop() || given_up) {
            job.waiting = 0;
            return;
        }
        if (waited >= seconds) {
            log_line("copy: %w was not loaded in any program in %u s and %u looks", name, waited, looked);
            writer_put(&list, "waited-in-vain\t\t\t\twait %w: not loaded in %u s\r\n", name, waited);
            list_sync();
            job_item(0);
            job.waiting = 0;
            return;
        }
        if (session_over()) { /* the cable is out: what the line waited for belongs to a session that is over */
            job.waiting = 0;
            return;
        }
        job.waiting = seconds - waited; /* for whoever shows where the work stands: it waits, and for how long yet */
        for (i = 0; i < 50 && !job_should_stop(); i++) {
            os_sleep(wait_step_ms ? wait_step_ms / 50 + 1 : WAIT_STEP_MS / 50);
            job_alive();
        }
    }
}

/* "away SECONDS": stay until the stick cannot be reached, or the time is up.
 * "stick SECONDS": stay until the stick can be reached again, or the time is up.
 *
 * On this unit a phone session takes the stick away, at the moment the phone is connected and
 * some seconds before the libraries for the phone's picture are loaded, and the stick is there
 * again when the phone cable is taken out (tests T-0008 to T-0012). In the plan for a phone
 * session "away" therefore means "until a phone is connected" and "stick" means "until it is
 * disconnected", each for SECONDS at most. What follows a "stick" line is carried out whatever
 * came of the wait. An "away" line that waited in vain ends the plan: no phone was connected, and
 * the plan's way back is made at once. Unlike the libraries, which stay loaded once a session has loaded them, the stick
 * tells of every session.
 *
 * A stick counts as gone when two looks in a row did not find it; one look may be a hiccup of the
 * port. A "stick" line that finds the stick there when it begins gives it a short while to go first:
 * the session may not have taken it yet. Both read nothing and write nothing but their line in
 * the list, and every look is a sign of life. While "away" waits the picture says what it says
 * while a "wait" line waits: connect the phone. */
#define STICK_GO_MS 20000u
#define STICK_GONE_LOOKS 2u /* a stick counts as gone when this many looks in a row did not find it: one may be a hiccup of the port */

/* What is known of the programs is as old as the wait was long: one of them may have ended and
 * been started anew meanwhile, under another number. What follows a wait asks afresh. */
static void programs_anew(void)
{
    program_close();
    program_count = -1;
}

/* A plan for a phone session does things that have a sense only while the session runs: between its line "away",
 * which saw the stick go as the phone was connected, and its line "stick", which waits for the stick to come back
 * as the cable is taken out. If the stick is there again before the plan has come to that line, the session is
 * over already: the plan ends where it stands, nothing more of it is carried out, and its way back is made
 * (run_plan). Until version 0.7.0 the remaining lines were carried out all the same, on a unit with no session.
 * Three looks in a row, a second and a half apart, have to find the stick: nothing from the car says that the
 * port stays quiet while a session is set up, and a stick that shows for a moment must not end the plan and cost
 * the visit. A stick that was seen and is gone again is written down, so that a visit shows it. */
#define SESSION_BACK_LOOKS 3u
#define SESSION_BACK_MS 1500u
static int session_on; /* "away" saw the stick go, and no "stick" line has begun to wait for it since */
/* The face's word as it stood at the moment "away" saw the stick go (begun: such a moment has been in this plan;
 * was: a word stood there then). A word that is still that very one when the plan comes to its "stick" line was
 * said before the session, in this life of the unit or in an earlier one, and is not acted on. The word's time
 * cannot tell that: the unit's clock begins at nought with every start of the unit. */
static struct {
    int begun, was;
    u32 count, ticks;
} session_front;
static int plan_ends;  /* a line found that the plan in hand has nothing more to do: no later line of it is carried out */

/* A stick that has just been seen again, by the caller's own look: is it there to stay? The looks that remain of
 * SESSION_BACK_LOOKS are made, SESSION_BACK_MS apart. 1: every one of them found it. 0: one did not (*seen says how many
 * looks had found it), or the work was asked to stop, so that the looks would not lie apart (*seen is nought then). */
static int stick_stays(u32 *seen)
{
    for (*seen = 1; *seen < SESSION_BACK_LOOKS; ++*seen) {
        u32 began = os_ticks(), each = wait_step_ms ? wait_step_ms / 10 + 1 : SESSION_BACK_MS;
        while (os_ticks() - began < each && !job_should_stop()) {
            os_sleep(each < 100u ? each : 100u);
            job_alive();
        }
        if (job_should_stop()) {
            *seen = 0;
            return 0;
        }
        if (!paths_find_stick()) return 0;
    }
    return 1;
}

static int session_over(void)
{
    u32 seen;
    if (!session_on || plan_ends) return 0;
    if (!paths_find_stick()) return 0;
    if (!stick_stays(&seen)) {
        if (!seen) return 0; /* the looks would not lie apart: the plan ends for the stop, and says so */
        log_line("copy: the stick was seen at %u looks and is gone again: that is no session that is over, and the plan goes on", seen);
        writer_put(&list, "stick-seen-for-a-moment\t\t\t\t%u looks, and gone again: the plan goes on\r\n", seen);
        list_sync();
        return 0;
    }
    session_on = 0;
    plan_ends = 1;
    log_line("copy: the stick is there again before the plan came to its line \"stick\": the phone session is over; no more of the plan is carried "
             "out, and its way back is made");
    writer_put(&list, "session-over\t\t\t\tthe stick is back before the plan's line \"stick\": the plan ends here\r\n");
    list_sync();
    job_item(0);
    return 1;
}

static u32 copy_planes(void);
#define STICK_PLANES_MOST 400u /* readings of the planes one "stick" line makes at most: an hour of them, one every ten seconds */
#define STICK_PLANES_NONE 3u   /* readings in a row that gave no plane at all, after which the line makes no more */
static int work_before_lost_the_stick; /* the piece of work before this one, in this life of the program, was cut short */

/* The word a face has left about where it stands (jobs.h, Front), if one is there and whole. */
static int front_look(Front *out)
{
    static char text[200];
    i32 n = front_load(text, (i32)sizeof text);
    return n > 0 && front_parse(text, n, out);
}

static int front_other(const Front *a, const Front *b)
{
    return a->count != b->count || a->state != b->state || a->hole != b->hole;
}

static void copy_own(const char *text);
#define FRONT_LARGE 5   /* the car's number for the page group view, the program's large view (car.h, TILE_PAGES) */
#define FRONT_NAMES 2

static void copy_stick(const char *text, int back)
{
    const char *verb = back ? "stick" : "away";
    static char front_name[FRONT_NAMES][80];
    u32 seconds = 0, began = os_ticks(), looked = 0, waited, missed = 0, every = 0, read_next = 0, readings = 0, none = 0;
    int given = 0, away = 0, there, front = 0, front_seen = 0, front_owned = 0;
    Front seen, now_front;
    i32 i, names = 0;
    memset(&seen, 0, sizeof seen);
    while (*text == ' ') text++;
    for (; *text >= '0' && *text <= '9' && seconds < 100000u; text++) {
        seconds = seconds * 10 + (u32)(*text - '0');
        given = 1;
    }
    while (*text == ' ') text++;
    if (given && back && text[0] == 'p' && text[1] == 'l' && text[2] == 'a' && text[3] == 'n' && text[4] == 'e' && text[5] == 's' && text[6] == ' ') {
        /* "stick SECONDS planes EVERY": while the stick is away, the planes of the display unit are read
         * every so many seconds (planes.inc). It reads and writes nothing to the display. */
        for (text += 7; *text == ' '; text++) {
        }
        for (; *text >= '0' && *text <= '9' && every < 100000u; text++) every = every * 10 + (u32)(*text - '0');
        while (*text == ' ') text++;
        if (!every) given = 0;
        if (given && text[0] == 'f' && text[1] == 'r' && text[2] == 'o' && text[3] == 'n' && text[4] == 't' && (text[5] == ' ' || !text[5])) {
            /* "stick SECONDS planes EVERY front [NAME [NAME]]": and whenever the program's face says that it has come
             * somewhere new (its tile in another state, or a part of its large view left undrawn), the planes are
             * read at once; and the first time it says it is in its large view, what each named program holds of
             * its own is copied, as a line "own NAME" would. With that a reading is made at the moment the driver has
             * the program's own picture in front, which no plan can know beforehand. It reads; it writes nothing
             * but what "planes" and "own" write. */
            front = 1;
            for (text += 5; *text == ' '; text++) {
            }
            while (*text && names < FRONT_NAMES) {
                i32 n = 0;
                while (*text && *text != ' ' && n < (i32)sizeof front_name[0] - 1) front_name[names][n++] = *text++;
                front_name[names][n] = 0;
                if (*text && *text != ' ') given = 0; /* a name too long to be one */
                names++;
                while (*text == ' ') text++;
            }
        }
    }
    if (!given || *text) {
        writer_put(&list, "unknown-line\t\t\t\t%s: a number of seconds is wanted\r\n", verb);
        job_item(0);
        return;
    }
    if (seconds > (back ? SESSION_LONGEST : WAIT_LONGEST)) seconds = back ? SESSION_LONGEST : WAIT_LONGEST;
    if (back) session_on = 0; /* from here on this line is what waits for the session's end */
    if (front) {
        /* What stands there now was said before this line began. A word from before this phone session is an old one, and
         * only a new word is acted on. One that the face wrote during this session, while the plan was still on its way
         * to this line, is news all the same: it is acted on at the first look. Which of the two it is, is known by
         * whether it is still the word that stood there when "away" saw the stick go. */
        front_seen = front_look(&seen);
        if (front_seen && session_front.begun && !(session_front.was && seen.count == session_front.count && seen.ticks == session_front.ticks))
            front_seen = 0;
    }
    for (;;) {
        there = paths_find_stick();
        if (back && away && there) {
            /* The stick that went with the phone is seen again. In the line that waits for the session's end, that is the
             * session's end, and what follows it in the plan is the way back: so it is taken for that only when it is there
             * to stay, as where the plan looks for the same thing before it has come to this line (session_over). Until
             * version 0.8.2 one look was enough here, in a wait that lasted minutes; in a drive of hours a port that shows
             * the stick for a moment would end the phone's picture for the rest of it. */
            u32 stayed = 0;
            if (!stick_stays(&stayed)) {
                there = 0;
                if (stayed) {
                    log_line("copy: the stick was seen at %u looks and is gone again: that is no cable taken out, and the line goes on waiting", stayed);
                    writer_put(&list, "stick-seen-for-a-moment\t\t\t\t%u looks, and gone again: the line goes on waiting\r\n", stayed);
                    list_sync();
                }
            }
        }
        waited = (os_ticks() - began) / 1000;
        looked++;
        missed = there ? 0 : missed + 1;
        if (missed >= STICK_GONE_LOOKS) away = 1;
        if (front && away && !there && front_look(&now_front) && (!front_seen || front_other(&now_front, &seen))) {
            seen = now_front;
            front_seen = 1;
            log_line("copy: the program's face says that its tile is in state %d%s: the planes are read now", seen.state,
                     seen.hole ? ", with a part of its large view left undrawn" : "");
            writer_put(&list, "front\t\t\t\tthe face: its tile in state %d, hole %d\r\n", seen.state, seen.hole);
            if (readings < STICK_PLANES_MOST) {
                copy_planes();
                readings++;
                read_next = (os_ticks() - began) / (wait_step_ms ? wait_step_ms : 1000u) + every;
            }
            if (seen.state == FRONT_LARGE && !front_owned) {
                /* Once in a session: what the named programs hold while this program's large view is in front. */
                front_owned = 1;
                for (i = 0; i < names && !job_should_stop() && !given_up; i++) copy_own(front_name[i]);
                programs_anew();
            }
            list_sync();
        }
        if (every && away && !there && readings < STICK_PLANES_MOST) {
            /* By the plan's own clock, which the tests run fast. A reading that got some of the planes is a reading like
             * any other: one plane the driver does not give, or one answer that fails, must not end what the session is
             * read for, and rule 8 of planes.inc looks at the moved plane at every reading. Only where no plane at all was
             * read three times running does the line make no more. */
            u32 now = (os_ticks() - began) / (wait_step_ms ? wait_step_ms : 1000u);
            if (now >= read_next) {
                none = copy_planes() ? 0 : none + 1;
                readings = none >= STICK_PLANES_NONE ? STICK_PLANES_MOST : readings + 1;
                list_sync();
                read_next = now + every;
            }
        }
        if (!back && away) {
            log_line("copy: the stick is gone after %u s and %u looks", waited, looked);
            writer_put(&list, "there\t\t\t\taway: gone after %u s\r\n", waited);
            list_sync();
            job.waiting = 0;
            programs_anew();
            session_on = 1;
            {
                Front stood;
                session_front.begun = 1;
                session_front.was = front_look(&stood);
                session_front.count = session_front.was ? stood.count : 0;
                session_front.ticks = session_front.was ? stood.ticks : 0;
            }
            return;
        }
        if (back && there && (away || os_ticks() - began >= (stick_go_ms ? stick_go_ms : STICK_GO_MS))) {
            if (away) log_line("copy: the stick is there again after %u s and %u looks", waited, looked);
            else log_line("copy: the stick was there all the time, %u s and %u looks: nothing took it away", waited, looked);
            writer_put(&list, "there\t\t\t\tstick: %s after %u s\r\n", away ? "back" : "never away", waited);
            list_sync();
            job.waiting_stick = 0;
            programs_anew();
            return;
        }
        if (job_should_stop() || given_up) {
            job.waiting = job.waiting_stick = 0;
            programs_anew();
            return;
        }
        /* While a phone is waited for and the stick is still there, whoever started the work may want it looked at:
         * on this thread, which is the one that deals with the stick. The thread that watches over the work never does. */
        if (!back && there && job_while_the_stick_is_there) job_while_the_stick_is_there();
        if (waited >= seconds) {
            if (back) log_line("copy: the stick did not come back in %u s and %u looks", waited, looked);
            else log_line("copy: the stick did not go away in %u s and %u looks: no phone session began in the time the plan gave it, and the plan ends here", waited, looked);
            writer_put(&list, back ? "waited-in-vain\t\t\t\tstick: not back in %u s\r\n" : "waited-in-vain\t\t\t\taway: still there after %u s; the plan ends here\r\n", waited);
            list_sync();
            job_item(0);
            job.waiting = job.waiting_stick = 0;
            programs_anew();
            /* "away" stands in front of what is done to a phone session. Without a session none of it has a sense, and
             * what the plan before this one changed is not left changed while the lines for a session wait and read in
             * vain: the plan ends, and its way back is made (run_plan). What follows a "stick" line is carried out
             * whatever came of the wait: that is the way back. */
            if (!back) plan_ends = 1;
            return;
        }
        if (back) job.waiting_stick = seconds - waited ? seconds - waited : 1;
        else job.waiting = seconds - waited ? seconds - waited : 1; /* for whoever shows where the work stands: connect the phone */
        for (i = 0; i < 50 && !job_should_stop(); i++) {
            os_sleep(wait_step_ms ? wait_step_ms / 50 + 1 : WAIT_STEP_MS / 50);
            job_alive();
            /* A new word of the face is acted on within a second, not at the next look for the stick. */
            if (front && away && (i % 10) == 9 && front_look(&now_front) && (!front_seen || front_other(&now_front, &seen))) break;
        }
    }
}

static int word_is(const char *text, const char *word)
{
    while (*word && *text == *word) {
        text++;
        word++;
    }
    return !*word && (*text == ' ' || *text == 0);
}

/* Is every line of the plan short enough to be read whole? */
static int lines_fit(const char *plan, i32 longest)
{
    i32 n = 0;
    for (; *plan; plan++) {
        if (*plan == '\n')
            n = 0;
        else if (++n > longest)
            return 0;
    }
    return 1;
}

/* A path as the plan wrote it, made plain: one backslash between its parts and none at its end.
 * The output folder is told from everything else by its text, so the same folder must not be
 * known by two spellings. */
static void tidy_path(wch *path)
{
    i32 i, n = 0;
    for (i = 0; path[i]; i++) {
        if (path[i] == '\\' && n > 0 && path[n - 1] == '\\') continue;
        path[n++] = path[i];
    }
    if (n > 1 && path[n - 1] == '\\') n--;
    path[n] = 0;
}

#include "change.inc"
#include "planes.inc"
#include "phone.h"
#include "second.h"

static void copy_change(const char *text)
{
#if RIDGE_CE
    change_line(text);
#else
    writer_put(&list, "not-on-a-pc\t\t\t\tchange %s\r\n", text);
#endif
}

static void copy_know(const char *text)
{
#if RIDGE_CE
    change_know(text);
#else
    writer_put(&list, "not-on-a-pc\t\t\t\tknow %s\r\n", text);
#endif
}

static void copy_needs(const char *text)
{
#if RIDGE_CE
    /* "needs plane N" asks about a plane of the display unit (planes.inc); anything else names a program. */
    if (word_is(text, "plane")) {
        for (text += 5; *text == ' '; text++) {
        }
        planes_needs(text);
    } else {
        change_needs(text);
    }
#else
    writer_put(&list, "not-on-a-pc\t\t\t\tneeds %s\r\n", text);
#endif
}

/* The way back: every word that was changed, and the plane that was moved. Where it met something a second
 * look may get past (the programs could not be listed or opened, a write was refused, the plane could not be
 * read), it is made again a moment later, three times in all, with the list of programs and the questions
 * about this program asked anew. */
#define RESTORE_TRIES 3u
#define RESTORE_AGAIN_S 2u
static void copy_restore(void)
{
#if RIDGE_CE
    u32 tried;
    /* The keeper of the phone picture first: it gives the screen back and puts back what it changed (phone.c, rule 7). With no
     * keeper running, what an earlier life of this program left on its record is put back. */
    int kept = phone_running(), ended = 1, second_kept = second_running(), second_ended = 1;
    /* The second keeper before it (second.c, rule 8): its piece passes everything on and the phone link's pointers are the
     * library's own again, before the screen is given back. */
    if (second_kept) second_ended = second_end();
    if (kept) ended = phone_end();
    for (tried = 1;; tried++) {
        u32 began, each = wait_step_ms ? wait_step_ms : 1000u;
        restore_again = 0;
        /* What a keeper left on its record, in this life of the program or an earlier one: put back from the record, and asked
         * again with the rest when it could not be done now. Never beside a keeper that has not ended (phone_way_back sees to it). */
        if (!second_way_back()) restore_again = 1;
        if (!phone_way_back()) restore_again = 1;
        change_restore(0);
        planes_restore();
        if (!restore_again || tried >= RESTORE_TRIES) break;
        log_line("copy: the way back left something on record that a second look may put back: it is made again in %u s (%u of %u)", RESTORE_AGAIN_S,
                 tried + 1, RESTORE_TRIES);
        list_sync();
        for (began = os_ticks(); os_ticks() - began < RESTORE_AGAIN_S * each;) {
            os_sleep(each < 250u ? each / 4 + 1 : 250u);
            job_alive();
        }
        programs_anew();
        facts.asked = 0;
    }
    if (!ended && phone_running()) {
        /* Its record is not read beside it (and its way back is its own to make: phone_way_back made none above). */
        writer_put(&list, "failed\t\t\t\tkeep: the way back was asked for, and the keeper has not ended\r\n");
        job_item(0);
    } else if (phone_on_record()) {
        writer_put(&list, "left-on-record\t\t\t\tkeep: something the keeper changed could not be put back now\r\n");
        job_item(0);
    } else if (kept) {
        writer_put(&list, "there\t\t\t\tkeep: ended at the way back\r\n");
    }
    if (!second_ended && second_running()) {
        writer_put(&list, "failed\t\t\t\tsecond: the way back was asked for, and the second keeper has not ended\r\n");
        job_item(0);
    } else if (second_on_record()) {
        writer_put(&list, "left-on-record\t\t\t\tsecond: something of the second keeper's could not be put back now (the phone link's pointers, or the driver display's plane: the log says which)\r\n");
        job_item(0);
    } else if (second_kept) {
        writer_put(&list, "there\t\t\t\tsecond: ended at the way back\r\n");
    }
#else
    writer_put(&list, "not-on-a-pc\t\t\t\trestore\r\n");
#endif
}

/* How many of the eight planes were read. */
static u32 copy_planes(void)
{
#if RIDGE_CE
    return planes_line();
#else
    writer_put(&list, "not-on-a-pc\t\t\t\tplanes\r\n");
    return 0;
#endif
}

static void copy_plane(const char *text)
{
#if RIDGE_CE
    plane_line(text);
#else
    writer_put(&list, "not-on-a-pc\t\t\t\tplane %s\r\n", text);
#endif
}

/* How many words and planes are still on record as changed by this program, as the plans of this life of the
 * program left it: for the last word of the work (app.c). Nothing is looked up for it: a life in which no line
 * looked at a record has changed nothing. -1 when a record is there and could not be read. Asked when no plan
 * runs. */
int copy_still_changed(void)
{
#if RIDGE_CE
    i32 i, standing = 0;
    if (record_state < 0 || moved_state < 0) return -1;
    if (record_state == 1)
        for (i = 0; i < changed_count; i++)
            if (changed[i].after != changed[i].before) standing++;
    if (moved_state == 1 && moved.there) standing++;
    /* and what the keeper of the phone picture has on its own record (phone.c, rule 6), and the second keeper on its (second.c, rule 7) */
    return standing + phone_on_record() + second_on_record();
#else
    return 0;
#endif
}

/* "pause SECONDS": stay where the plan stands for that long, and do nothing. It is there so that
 * what one line has changed can be looked at before the next line changes more. Every quarter of
 * a second is a sign of life; a stop ends it. */
#define PAUSE_LONGEST 600u
/* "keep N": the keeper of the phone picture begins, with N the highest stage it may reach (phone.c; the design of version 0.8,
 * section 6). "keep off": it ends, with its way back. The line is the stick's word for the keeper: it is carried out only when the
 * stick holds RIDGE\write.txt, as every line that changes something, and not in a plan in which a "needs" line did not hold. */
#define KEEP_STAGES 7u
static void copy_keep(const char *text)
{
#if RIDGE_CE
    u32 stage = 0;
    int given = 0;
    while (*text == ' ') text++;
    if (word_is(text, "off")) {
        const char *rest = text + 3;
        while (*rest == ' ') rest++;
        if (!*rest) {
            if (phone_running() && !phone_end()) {
                writer_put(&list, "failed\t\t\t\tkeep: off, and the keeper has not ended\r\n");
                job_item(0);
                return;
            }
            /* What the keeper could not put back at its end stays on its record (phone.c, rule 6), and the work is not one that is done. */
            if (phone_on_record()) {
                writer_put(&list, "left-on-record\t\t\t\tkeep: off, and something the keeper changed could not be put back\r\n");
                job_item(0);
            } else {
                writer_put(&list, "there\t\t\t\tkeep: off\r\n");
            }
            return;
        }
    }
    for (; *text >= '0' && *text <= '9' && stage <= KEEP_STAGES; text++) {
        stage = stage * 10 + (u32)(*text - '0');
        given = 1;
    }
    while (*text == ' ') text++;
    if (!given || *text || !stage || stage > KEEP_STAGES) {
        writer_put(&list, "unknown-line\t\t\t\tkeep: a stage from 1 to %u is wanted, or \"off\"\r\n", KEEP_STAGES);
        job_item(0);
        return;
    }
    change_look_at_the_stick();
    if (!change_word_on_stick) {
        log_line("keep: the stick does not hold RIDGE\\write.txt: the phone program is left alone");
        writer_put(&list, "not-allowed\t\t\t\tkeep %u: the stick does not hold its word for changes\r\n", stage);
        job_item(0);
        return;
    }
    if (changes_barred) {
        writer_put(&list, "not-there\t\t\t\tkeep %u: a line before it did not hold\r\n", stage);
        job_item(0);
        return;
    }
    if (phone_running() && !phone_end()) { /* another stage than before: begun anew, once the one before has ended */
        writer_put(&list, "failed\t\t\t\tkeep %u: the keeper that ran has not ended\r\n", stage);
        job_item(0);
        return;
    }
    /* A plan that begins the keeper has every part of the face tried anew: the marks of parts that ended a face are taken away (os.c). */
    part_mark("decode", 0);
    part_mark("draw", 0);
    part_mark("touch", 0);
    if (!phone_start(stage)) {
        writer_put(&list, "failed\t\t\t\tkeep %u: the keeper could not be started\r\n", stage);
        job_item(0);
        return;
    }
    writer_put(&list, "there\t\t\t\tkeep: stage %u\r\n", stage);
#else
    (void)text;
    writer_put(&list, "not-on-a-pc\t\t\t\tkeep\r\n");
#endif
}

/* "second N": the second keeper begins, with N the highest step it may reach (second.c; the design of version 0.9, section 5).
 * "second off": it ends, with its way back. The line is the stick's word for it, as "keep" is for the keeper: carried out only
 * when the stick holds RIDGE\write.txt, and not in a plan in which a "needs" line did not hold. */
static void copy_second(const char *text)
{
#if RIDGE_CE
    u32 step = 0;
    int given = 0;
    while (*text == ' ') text++;
    if (word_is(text, "off")) {
        const char *rest = text + 3;
        while (*rest == ' ') rest++;
        if (!*rest) {
            if (second_running() && !second_end()) {
                writer_put(&list, "failed\t\t\t\tsecond: off, and the second keeper has not ended\r\n");
                job_item(0);
            } else if (second_on_record()) {
                writer_put(&list, "left-on-record\t\t\t\tsecond: off, and something of it could not be put back (the phone link's pointers, or the driver display's plane: the log says which)\r\n");
                job_item(0);
            } else {
                writer_put(&list, "there\t\t\t\tsecond: off\r\n");
            }
            return;
        }
    }
    for (; *text >= '0' && *text <= '9' && step <= SECOND_STEPS; text++) {
        step = step * 10 + (u32)(*text - '0');
        given = 1;
    }
    while (*text == ' ') text++;
    if (!given || *text || !step || step > SECOND_STEPS) {
        writer_put(&list, "unknown-line\t\t\t\tsecond: a step from 1 to %u is wanted, or \"off\"\r\n", SECOND_STEPS);
        job_item(0);
        return;
    }
    change_look_at_the_stick();
    if (!change_word_on_stick) {
        log_line("second: the stick does not hold RIDGE\\write.txt: the phone program is left alone");
        writer_put(&list, "not-allowed\t\t\t\tsecond %u: the stick does not hold its word for changes\r\n", step);
        job_item(0);
        return;
    }
    if (changes_barred) {
        writer_put(&list, "not-there\t\t\t\tsecond %u: a line before it did not hold\r\n", step);
        job_item(0);
        return;
    }
    if (second_running() && !second_end()) {
        writer_put(&list, "failed\t\t\t\tsecond %u: the second keeper that ran has not ended\r\n", step);
        job_item(0);
        return;
    }
    /* A plan that begins the second keeper has the face's part for the second picture tried anew: its mark is taken away (os.c). */
    part_mark("second", 0);
    if (!second_start(step)) {
        writer_put(&list, "failed\t\t\t\tsecond %u: the second keeper could not be started\r\n", step);
        job_item(0);
        return;
    }
    writer_put(&list, "there\t\t\t\tsecond: step %u\r\n", step);
#else
    (void)text;
    writer_put(&list, "not-on-a-pc\t\t\t\tsecond\r\n");
#endif
}

static void copy_pause(const char *text)
{
    u32 seconds = 0, began = os_ticks(), looked = began, each = wait_step_ms ? wait_step_ms : 1000u;
    int given = 0;
    while (*text == ' ') text++;
    for (; *text >= '0' && *text <= '9' && seconds < 100000u; text++) {
        seconds = seconds * 10 + (u32)(*text - '0');
        given = 1;
    }
    while (*text == ' ') text++;
    if (!given || *text) {
        writer_put(&list, "unknown-line\t\t\t\tpause: a number of seconds is wanted\r\n");
        job_item(0);
        return;
    }
    if (seconds > PAUSE_LONGEST) seconds = PAUSE_LONGEST;
    while (os_ticks() - began < seconds * each && !job_should_stop() && !given_up) {
        os_sleep(each < 250u ? each / 4 + 1 : 250u);
        job_alive();
        if (session_on && os_ticks() - looked >= each) {
            looked = os_ticks();
            if (session_over()) break; /* the cable is out: nothing waits for a session that is over */
        }
    }
    programs_anew(); /* what runs may be other programs than before the pause: the next line asks */
    writer_put(&list, "there\t\t\t\tpause: %u s\r\n", seconds);
}

/* "home" (from version 0.10; the design of that version, section 3): the work of a program that runs with no stick in the
 * car. It is the one line of the plan that is built in for such a run, between two lines "restore", and no plan from a
 * stick can hold it. It does what the stick's plans for a phone session told the versions before to do, for as long as the
 * unit is up, one phone after another, and it is steered by the settings in the program's own folder, which are looked at
 * anew every second:
 *
 *   - "full" on: the keeper of the phone picture is at work, at its highest stage. Switched off, it is ended as soon as no
 *     phone is connected: nothing in a connection that is under way is changed by a switch.
 *   - "map" on: the second keeper is at work, at its highest step. Switched off, it is ended at once, and the driver
 *     display's plane goes back to the car with it.
 *   - The settings are the driver's own word for what is changed, as RIDGE\write.txt is the stick's.
 *   - The guard against a start that takes the unit down again and again (home.c): the program's start is one risky moment,
 *     and a phone that begins to connect is another; a minute after each, this line says that it was lived through.
 *   - A stick with a folder RIDGE that is seen at three looks in a row ends the line: the stick rules from the next start,
 *     and what follows the line makes the way back.
 *
 * It reads nothing and copies nothing. Every look is a sign of life; a stop ends it. */
#define HOME_LOOK_MS 1000u
#define HOME_TRY_AGAIN_MS 30000u /* between two tries to start a keeper that could not be started, to end one, or to make a way back */
#define HOME_STICK_EVERY 5u      /* the stick is looked for at every fifth look */
#define HOME_STICK_LOOKS 3u
#define HOME_HEARD_MS 10000u     /* what the keeper of the phone picture last said of the phone holds for so long while it is not heard */
#define HOME_SILENT_MS 60000u    /* a keeper that has said nothing for so long is not at work: it is ended when its switch is off */
int job_at_home;
u32 home_fault_look;
static void copy_home(void)
{
#if RIDGE_CE
    Settings set, read;
    PhoneStatus phone;
    SecondStatus second;
    u32 each = wait_step_ms ? wait_step_ms : HOME_LOOK_MS, try_again = wait_step_ms ? wait_step_ms * 4u : HOME_TRY_AGAIN_MS;
    u32 risk_ms = wait_step_ms ? wait_step_ms * 6u : HOME_RISK_MS;
    u32 looked = 0, looks = 0, full_tried = 0, map_tried = 0, stick_seen = 0, risk_at = 0, session_before = 1, stream_before = 0;
    u32 heard_at = 0, session_heard = 1, off_tried = 0, back_tried = 0, full_begun = 0, phone2_away = 3;
    u32 map_off_tried = 0, risk_tried = 0, safe_tried = 0, anew_tried = 0;
    int cleared = 0, second_cleared = 0, full_before = -1, map_before = -1, by_stick = 0, set_known = 0, ended_said = 0;
    int anew_acted = 0, anew_end_said = 0, risk_owed = 0, was_read;
    memset(&set, 0, sizeof set);
    change_word_on_stick = 1;
    /* The start itself is the first risky moment. (A time is kept as it was read, or as 1 where it was nought: one that is
     * made odd by adding to it lies a millisecond after the clock, and a look in that same millisecond takes the difference
     * for seven weeks. The first form of this line did that, and said "lived through" at its first look every other time:
     * found by a test that failed two times of three.) */
    risk_at = os_ticks();
    if (!risk_at) risk_at = 1;
    /* Said in the record by this copy itself: the face that started it wrote the record a moment ago when it is the start the
     * car made, but one that is started later (a switch turned on, a stick taken out, a copy that went before it) begins long
     * after the record was last written, and a unit that went down within its first minute would not have been counted. */
    risk_owed = !home_risk(); /* (one that could not be written now is written at a look that follows) */
    if (risk_owed) risk_tried = risk_at;
    /* (One line for each risky moment and one when it is lived through, from version 1.0: until then a car's logs could not
     * show how near a drive came to a count, only the next start's line did: the seventh reader of 2026-12-31.) */
    log_line(risk_owed ? "copy: home: the start of this work is a risky moment, and the record of starts could not be written now: asked again"
                       : "copy: home: the start of this work is a risky moment: the record of starts says so");
    /* The second keeper says every five seconds how its stream stands (150 kB an hour in the logs of test T-0022, each line
     * pushed down to the unit's own storage). In a car that is only driven, a line a minute tells as much. */
    if (!wait_step_ms) second_times.report = 60000u;
    log_line("copy: home: no stick is in the car. The settings in the program's own folder are the driver's word for what is changed: the "
             "keepers are begun and ended by them, and what was changed is put back when this line ends");
    writer_put(&list, "there\t\t\t\thome: begun\r\n");
    list_sync();
    while (!job_should_stop()) {
        u32 now = os_ticks();
        if (!looked || now - looked >= each) {
            u32 session = 1;
            int fresh = 0;
            looked = now ? now : 1;
            looks++;
            if (home_fault_look && looks == home_fault_look) {
                log_line("copy: home: (for the tests) a fault on purpose at look %u", looks);
                *(volatile u32 *)(uptr)12u = looks; /* memory that is not there */
            }
            /* The settings as the files say them. A look at which neither file can be read says nothing: what the look before
             * read holds on (the second reader of 2026-12-31, finding C2: "both on" for one look began the keepers for a second
             * for a driver who had switched them off). Where none was ever read, both are on: what the program is installed for. */
            was_read = settings_read(&read);
            if (was_read || !set_known) {
                set = read;
                set_known = 1;
            }
            if (set.full != full_before || set.map != map_before) {
                log_line("copy: home: the settings say: full height %s, the map in the driver display %s%s", set.full ? "on" : "off", set.map ? "on" : "off",
                         set.map_ended == 1 ? " (switched off by this program)" : set.map_ended == 2 ? " (switched on again by the driver)" : "");
                full_before = set.full;
                map_before = set.map;
                full_tried = map_tried = off_tried = map_off_tried = 0; /* a switch that was turned is acted on now */
                ended_said = 0;
            }
            /* What the keeper of the phone picture says of the phone. Inside a call and its waits the keeper's count stands still
             * for several seconds (a taking that waits its five seconds, a giving back that waits three), and it is not heard
             * then: what it last said holds for ten seconds, as the face has it, so that a keeper that is busy is not taken for
             * a phone that has gone (the second reader of 2026-12-31, finding B1: the first form of this line took it so, ended
             * the keeper in the middle of a session when its switch was off, and wrote down a risky moment that never was). */
            if (!phone_running()) {
                heard_at = 0;
                session_heard = 1;
                full_begun = 0;
            } else if (phone_face_hears(&phone)) {
                fresh = 1;
                heard_at = now ? now : 1;
                session_heard = phone.session ? phone.session : 1;
            }
            if (heard_at && (i32)(now - heard_at) < (i32)HOME_HEARD_MS) session = session_heard;
            /* A phone that the car told its own size before the keeper of the full height was ready is one the page asks the
             * driver to take out and put in again (face.c, SAYS_CABLE: the same four things are asked there). When it is taken
             * out its link ends within seconds of the second keeper's telling, and that is the driver doing as asked: the second
             * keeper is told at every such look, so that it does not count the phone against the second screen (test T-0023,
             * 13:37:55: counted once. Two drives in a row that begin with the phone in the cable would have switched the map
             * off by this program's own hand). Not where that keeper has stood down: it tells every phone the car's own
             * size from then on, to the end of this work, and taking the phone out helps nothing; the excuse would hold
             * for every phone (the eighth reader of 2026-12-31, defect 1.2). */
            if (set.full && fresh && session_heard >= 2 && phone.told_height > 0 && phone.told_height <= 480 && !phone.stood_down && second_running())
                second_asked_out();
            /* The keeper of the full height. */
            if (set.full && !phone_running() && (!full_tried || now - full_tried >= try_again)) {
                full_tried = now ? now : 1;
                if (!cleared) { /* every part of the face is tried anew by a start of this work, as by a plan that begins the keeper (os.c) */
                    part_mark("decode", 0);
                    part_mark("draw", 0);
                    part_mark("touch", 0);
                    cleared = 1;
                }
                if (phone_start(KEEP_STAGES)) {
                    full_begun = now ? now : 1;
                    writer_put(&list, "there\t\t\t\thome: keep: stage %u\r\n", KEEP_STAGES);
                } else {
                    log_line("copy: home: the keeper of the phone picture could not be started: tried again in %u s", try_again / 1000);
                    writer_put(&list, "failed\t\t\t\thome: keep: the keeper could not be started\r\n");
                }
                list_sync();
            } else if (!set.full && phone_running() && (!off_tried || (i32)(now - off_tried) >= (i32)try_again)) {
                /* Ended only when the keeper itself says, at this look, that no phone is there; or when it has said nothing at
                 * all for a minute, and so is not at work. An ending that did not go through is tried again in half a minute.
                 * (The minute of one that was never heard runs from when it was begun, kept where a turned switch does not set
                 * it to nought: the third reader of 2026-12-31, finding 2.) */
                u32 since = heard_at ? heard_at : full_begun;
                int none = fresh && session_heard <= 1, silent = !fresh && since && (i32)(now - since) >= (i32)HOME_SILENT_MS;
                if (none || silent) {
                    off_tried = now ? now : 1;
                    log_line(none ? "copy: home: full height is switched off and no phone is there: the keeper is ended, with its way back"
                                  : "copy: home: full height is switched off and the keeper has said nothing for a minute: it is ended, with its way back");
                    if (!phone_end()) writer_put(&list, "failed\t\t\t\thome: keep: off, and the keeper has not ended\r\n");
                    else writer_put(&list, phone_on_record() ? "left-on-record\t\t\t\thome: keep: off, and something the keeper changed could not be put back\r\n"
                                                             : "there\t\t\t\thome: keep: off\r\n");
                    list_sync();
                }
            }
            /* The second keeper. What its record holds against the second screen (second.c, rule 5: two phones in a row that
             * were told and did not stay, or a piece that switched itself off) ended the map for the life of the build until
             * version 0.10, and nothing said so. Now the switch goes to off by this program's own hand, the page says why, and
             * the driver's turning it on again is the word to try anew. */
            memset(&second, 0, sizeof second);
            if (second_running()) second_status(&second);
            /* The settings' own files are the one place that says who switched the map off and whether the driver has asked for
             * it anew (jobs.h, Settings.map_ended): nothing of it is kept in this line's own memory, which a write that failed
             * would leave saying something else than the files (the second reader of 2026-12-31, finding B2). */
            /* (Cleared only by settings that were read at this look and say something else: at a look that could read
             * nothing, `set` holds what this line itself put into it: the fourth reader of 2026-12-31, finding 4.) */
            if (was_read && read.map_ended != 2) anew_acted = anew_end_said = 0;
            if (anew_acted && !was_read) set.map_ended = 0; /* acted on, and not yet taken out: as at the look before */
            if (set.map && set.map_ended == 2) {
                /* The driver's word, turned on the page, also when no work was running at that turn. It is acted on once in
                 * this life of the line, with no second keeper at work (one that is still there, telling no phone anything, is
                 * ended first), and then taken out of the settings; a taking out that cannot be written is tried again at every
                 * look, and until it is written the word counts as acted on here (the third reader of 2026-12-31, finding 3d:
                 * left standing it shut the program's own switching off out, and was acted on again and again). */
                Settings acted = set;
                acted.map_ended = 0;
                if (!anew_acted && second_running()) {
                    if (!anew_end_said)
                        log_line("copy: home: the driver has switched the map on again, and the second keeper that this program had stopped "
                                 "telling phones with is still at work: it is ended first");
                    anew_end_said = 1;
                    second_end();
                    memset(&second, 0, sizeof second);
                }
                if (!anew_acted && !second_running()) {
                    log_line("copy: home: the driver has switched the map on again after this program had switched it off: what the second "
                             "keeper's record holds against the second screen is set to nought");
                    second_forgiven();
                    anew_acted = 1;
                    map_tried = 0;
                }
                if (anew_acted) {
                    /* Tried at once, and after that every half minute for as long as it cannot be written. */
                    if (!anew_tried || (i32)(now - anew_tried) >= (i32)try_again) {
                        anew_tried = now ? now : 1;
                        if (settings_write(&acted)) anew_acted = 0, anew_tried = 0;
                    }
                    set = acted;
                }
            }
            if (set.map && second.ended && set.map_ended != 2) {
                /* Written first, and acted on from what is written: a switch that could not be written stays on, with the second
                 * keeper at work beside it (it tells no phone of a second screen while its record stands so), and is tried again
                 * at the next look. */
                Settings off = set;
                off.map = 0;
                off.map_ended = 1;
                if (settings_write(&off)) {
                    log_line("copy: home: the second keeper's record says that no phone is told of a second screen any more (reason %u): the map in "
                             "the driver display is switched off by this program, and the page says so", second.ended);
                    set = off;
                    map_before = 0;
                    ended_said = 0;
                } else if (!ended_said) {
                    ended_said = 1;
                    log_line("copy: home: the second keeper's record says that no phone is told of a second screen any more (reason %u), and the "
                             "switch could not be written off: tried again at every look", second.ended);
                }
            }
            if (set.map && !second_running() && (!map_tried || now - map_tried >= try_again)) {
                map_tried = now ? now : 1;
                if (!second_cleared) {
                    part_mark("second", 0);
                    second_cleared = 1;
                }
                if (second_start(SECOND_STEPS)) {
                    phone2_away = 3; /* a phone that is there when a second keeper begins is a risky moment, whenever the one before ended */
                    writer_put(&list, "there\t\t\t\thome: second: step %u\r\n", SECOND_STEPS);
                } else {
                    log_line("copy: home: the second keeper could not be started: tried again in %u s", try_again / 1000);
                    writer_put(&list, "failed\t\t\t\thome: second: the second keeper could not be started\r\n");
                }
                list_sync();
            } else if (!set.map && second_running() && (!map_off_tried || (i32)(now - map_off_tried) >= (i32)try_again)) {
                map_off_tried = now ? now : 1; /* (an ending that did not go through is tried again in half a minute, not at every look) */
                log_line("copy: home: the map in the driver display is switched off: the second keeper is ended, with its way back");
                if (!second_end()) writer_put(&list, "failed\t\t\t\thome: second: off, and the second keeper has not ended\r\n");
                else writer_put(&list, second_on_record() ? "left-on-record\t\t\t\thome: second: off, and something of it could not be put back\r\n"
                                                          : "there\t\t\t\thome: second: off\r\n");
                list_sync();
            }
            /* What a keeper that was ended could not put back then stays on record. It is asked for again here every half
             * minute for as long as that keeper's switch is off, so that the car has its own back as soon as it can be given and
             * not first when the unit goes down (the second reader of 2026-12-31, finding B7). */
            if (((!set.full && !phone_running()) || (!set.map && !second_running())) && (!back_tried || (i32)(now - back_tried) >= (i32)try_again)) {
                back_tried = now ? now : 1;
                if (!set.map && !second_running() && second_on_record()) {
                    log_line("copy: home: something of the second keeper's is still on record with its switch off: the way back is asked for again");
                    second_way_back();
                }
                if (!set.full && !phone_running() && phone_on_record()) {
                    log_line("copy: home: something of the keeper's is still on record with its switch off: the way back is asked for again");
                    phone_way_back();
                }
            }
            /* The guard: a phone that begins to connect while a keeper is at work is a risky moment. */
            /* (And with only the map switched on, a phone link that appears: the piece in the phone program handles it, told of
             * the second screen or not. Until the second keeper said so itself, such a phone was no moment at all: the third
             * reader of 2026-12-31, seen on the way.) */
            if ((session_before <= 1 && session >= 2) || (!stream_before && second.stream) || (phone2_away >= 3 && second.phone)) {
                risk_owed = 1;
                risk_at = now ? now : 1;
                /* (The words keep clear of the one word that is the name of a function this program must not have: a test
                 * counts how often it stands in the program, and the whole check of 2026-12-31 found it here.) */
                log_line("copy: home: a risky moment begins: %s", session_before <= 1 && session >= 2 ? "a phone is coming"
                                                                 : !stream_before && second.stream ? "the phone's second stream appears"
                                                                                                    : "a phone link appears");
            }
            session_before = session;
            stream_before = second.stream;
            /* (A phone link counts as new when none was there at three looks in a row: one look of the second keeper's that
             * does not go through is no phone that went and came.) */
            if (second.phone) phone2_away = 0;
            else if (phone2_away < 3) phone2_away++;
            /* Said at once; where the record cannot be read or written then, asked again every half minute until it says so,
             * and "lived through" the same (the fourth reader of 2026-12-31, finding 5: not at every look). */
            if (risk_owed && (!risk_tried || (i32)(now - risk_tried) >= (i32)try_again)) {
                int late = risk_tried != 0;
                risk_tried = now ? now : 1;
                if (home_risk()) {
                    if (late) log_line("copy: home: the risky moment that began %u s ago stands in the record of starts now", (now - risk_at) / 1000);
                    risk_owed = 0, risk_tried = 0;
                } else if (!late) {
                    /* (The count goes by the record, and the lines are there to show how near a drive came to a count:
                     * the eighth reader of 2026-12-31, doubt 2.7.) */
                    log_line("copy: home: the record of starts could not be written at this risky moment: asked again every %u s", try_again / 1000);
                }
            }
            if (risk_at && !risk_owed && (i32)(now - risk_at) >= (i32)risk_ms && (!safe_tried || (i32)(now - safe_tried) >= (i32)try_again)) {
                safe_tried = now ? now : 1;
                if (home_safe()) {
                    log_line("copy: home: the risky moment that began %u s ago is lived through: the record of starts says so", (now - risk_at) / 1000);
                    risk_at = 0, safe_tried = 0;
                }
            }
            /* The stick. */
            if (looks % HOME_STICK_EVERY == 0 || stick_seen) {
                if (paths_find_stick()) {
                    if (++stick_seen >= HOME_STICK_LOOKS) {
                        by_stick = 1;
                        status_home = HOME_WORKS | HOME_STICK;
                        log_line("copy: home: a stick with a folder RIDGE has been there at %u looks in a row: this work ends here, and the stick rules "
                                 "from the next start", HOME_STICK_LOOKS);
                        break;
                    }
                } else {
                    stick_seen = 0;
                }
            }
            status_home = HOME_WORKS | (phone_running() ? HOME_FULL : 0u) | (second_running() ? HOME_MAP : 0u);
        }
        job_alive();
        os_sleep(each < 100u ? each / 4u + 1u : 100u);
    }
    /* An end in order, with the unit up: a risky moment that was still open is lived through. (Left open, it stood so until
     * the unit went down, and the start after that counted a failed start that never was: the same as finding D1 of the
     * second reader of 2026-12-31, on this copy's side.) */
    if (risk_at && !risk_owed && home_safe())
        log_line("copy: home: this work ends in order with the unit up: the risky moment that was still open is lived through");
    writer_put(&list, "there\t\t\t\thome: ended%s\r\n", by_stick ? " (a stick with a folder RIDGE is in the car)" : job_should_stop() ? " (asked to stop)" : "");
    list_sync();
#else
    writer_put(&list, "not-on-a-pc\t\t\t\thome\r\n");
#endif
}

/* Does the plan hold a line that is this one word and nothing else? */
static int plan_has(const char *plan, const char *word)
{
    i32 n = str_len(word), i;
    while (*plan) {
        const char *line = plan;
        while (*line == ' ' || *line == '\t' || (u8)*line == 0xEF || (u8)*line == 0xBB || (u8)*line == 0xBF) line++;
        for (i = 0; i < n && line[i] == word[i]; i++) {
        }
        if (i == n) {
            const char *rest = line + n;
            while (*rest == ' ' || *rest == '\t' || *rest == '\r') rest++;
            if (!*rest || *rest == '\n') return 1;
        }
        while (*plan && *plan != '\n') plan++;
        if (*plan) plan++;
    }
    return 0;
}

/* Carry out a plan. Returns the number of lines that named something to do. */
static u32 run_plan(const char *plan)
{
    static char line[400]; /* these two are large and only one thread runs a plan: kept off the stack */
    static wch argument[400]; /* as long as a line can be, so that a path too long to use is seen and not cut */
    u32 carried_out = 0;
#if RIDGE_CE
    changes_barred = 0; /* a "needs" line holds for the plan it stands in */
    plane_needed = 0;   /* and so does "needs plane N" (change.inc) */
    outside_tried = 0;  /* planes.inc, rule 8 */
    rest_off = 0;       /* planes.inc, rule 9 */
    shown_off = 0;
    with_the_plane_tried = 0;
    if (job_plan_text && work_before_lost_the_stick) {
        /* The work before the phone lost the stick before it was done: on this unit that is a phone that was
         * connected while that work still ran. The session that began then was not set up from what that work
         * changed, so nothing that is meant for a session set up from it is done to this one: the lines of this
         * plan read, wait and make the way back, and change nothing. */
        changes_barred = 1;
        log_line("copy: the work before this one lost the stick before it was done, as when a phone session begins too early: no line of this plan "
                 "changes memory or moves a plane");
        writer_put(&list, "not-there\t\t\t\tthe work before this one was cut short: what follows changes nothing\r\n");
    }
#else
    (void)work_before_lost_the_stick; /* a PC build has no line that changes anything */
#endif
    plan_ends = 0;
    session_on = 0;
    memset(&session_front, 0, sizeof session_front);
    while (*plan && !job_should_stop() && !given_up && !plan_ends && !session_over()) {
        i32 n = 0;
        const char *verb, *rest;
        while (*plan && *plan != '\n') {
            if (n < (i32)sizeof line - 1 && *plan != '\r') line[n++] = *plan == '\t' ? ' ' : *plan;
            plan++;
        }
        job_alive();
        if (*plan == '\n') plan++;
        while (n > 0 && line[n - 1] == ' ') n--;
        line[n] = 0;
        verb = line;
        while (*verb == ' ' || (u8)*verb == 0xEF || (u8)*verb == 0xBB || (u8)*verb == 0xBF) verb++; /* spaces, UTF-8 mark */
        if (!*verb || *verb == '#') continue;
        rest = verb;
        while (*rest && *rest != ' ') rest++;
        while (*rest == ' ') rest++;
        wide_from_utf8(argument, countof(argument), rest);
        job_log_goes_on();
        log_line("copy: %s", verb);
        if (wstr_len(argument) >= PATH_CAP) {
            /* Longer than any path can be. Half a path is never acted on. */
            writer_put(&list, "path-too-long\t\t\t\t%s\r\n", verb);
            job_item(0);
        } else if (copy_careful && (word_is(verb, "memory") || word_is(verb, "range") || word_is(verb, "loaded") || word_is(verb, "map") ||
                                    word_is(verb, "windows") || word_is(verb, "wait") || word_is(verb, "own") || word_is(verb, "change") ||
                                    word_is(verb, "restore") || word_is(verb, "stick") || word_is(verb, "away") || word_is(verb, "know") ||
                                    word_is(verb, "shared") || word_is(verb, "keep") || word_is(verb, "second") ||
                                    word_is(verb, "planes") || word_is(verb, "plane") || word_is(verb, "needs"))) {
            /* A run before this one, on this stick, was cut short. This one keeps to files. */
            writer_put(&list, "left-out-after-a-cut-run\t\t\t\t%s\r\n", verb);
            carried_out++;
        } else if (word_is(verb, "map") && !argument[0]) {
            list_sync();
            copy_map();
            carried_out++;
        } else if (word_is(verb, "lists") && !argument[0]) {
            list_sync();
            report_write_lists();
            copy_wrote_lists = 1;
            carried_out++;
        } else if (word_is(verb, "report") && !argument[0]) {
            list_sync();
            report_write();
            carried_out++;
        } else if (word_is(verb, "windows") && !argument[0]) {
            list_sync();
            report_write_windows();
            carried_out++;
        } else if (word_is(verb, "restore") && !argument[0]) {
            copy_restore();
            list_sync();
            carried_out++;
        } else if (word_is(verb, "home") && !argument[0] && job_at_home) {
            /* Only in the plan that is built in for a run without a stick (app.c): in any other plan the word is unknown. */
            copy_home();
            list_sync();
            carried_out++;
        } else if (word_is(verb, "planes") && !argument[0]) {
            copy_planes();
            list_sync();
            carried_out++;
        } else if (word_is(verb, "needs")) {
            /* With nothing behind the word too: a line that was to hold something back must not be passed over. */
            copy_needs(rest);
            list_sync();
            carried_out++;
        } else if (!argument[0]) {
            writer_put(&list, "unknown-line\t\t\t\t%s\r\n", verb);
            job_item(0);
        } else if (word_is(verb, "loaded")) {
            copy_loaded(argument);
            carried_out++;
        } else if (word_is(verb, "tree")) {
            tidy_path(argument);
            copy_path(argument, 1);
            carried_out++;
        } else if (word_is(verb, "file")) {
            tidy_path(argument);
            copy_path(argument, 0);
            carried_out++;
        } else if (word_is(verb, "wait")) {
            copy_wait(rest);
            carried_out++;
        } else if (word_is(verb, "stick") || word_is(verb, "away")) {
            copy_stick(rest, word_is(verb, "stick"));
            carried_out++;
        } else if (word_is(verb, "memory")) {
            copy_memory(argument);
            carried_out++;
        } else if (word_is(verb, "range")) {
            copy_range(rest);
            carried_out++;
        } else if (word_is(verb, "shared")) {
            copy_shared(rest);
            carried_out++;
        } else if (word_is(verb, "own")) {
            copy_own(rest);
            carried_out++;
        } else if (word_is(verb, "change")) {
            copy_change(rest);
            list_sync();
            carried_out++;
        } else if (word_is(verb, "know")) {
            copy_know(rest);
            list_sync();
            carried_out++;

        } else if (word_is(verb, "plane")) {
            copy_plane(rest);
            list_sync();
            carried_out++;
        } else if (word_is(verb, "keep")) {
            copy_keep(rest);
            list_sync();
            carried_out++;
        } else if (word_is(verb, "second")) {
            copy_second(rest);
            list_sync();
            carried_out++;
        } else if (word_is(verb, "pause")) {
            copy_pause(rest);
            carried_out++;
        } else {
            writer_put(&list, "unknown-line\t\t\t\t%s\r\n", verb);
            job_item(0);
        }
    }
    /* A plan that was stopped, lost what it writes to, or ended because the session it was for is over, with a line
     * "restore" still ahead of it: the way back is made all the same. It needs the programs and the display, and no
     * place to write but the record in the program's own folder. Not in the careful run, which leaves every such
     * line out. (Until version 0.7.0 this asked whether any "restore" had been carried out: a plan that had one in
     * front of its changes, to empty an old record, and one behind them, got no way back when it was cut short.) */
    if (*plan && !copy_careful && plan_has(plan, "restore")) {
        log_line("copy: the plan ended before its line \"restore\": the way back is made now");
        copy_restore();
        list_sync();
    }
#if RIDGE_CE
    /* phone.c, rule 1: the end of the plan ends a keeper that no line of it ended, with its way back. (A keeper that is to live
     * through a phone session is begun in the plan for the session.) */
    if (second_running()) { /* second.c, rule 1: the same for the second keeper, and before the keeper */
        log_line("copy: the plan has come to its end with the second keeper at work: it is ended now, with its way back");
        if (!second_end()) {
            writer_put(&list, "failed\t\t\t\tsecond: the plan has ended, and the second keeper has not\r\n");
            job_item(0);
        } else if (second_on_record()) {
            writer_put(&list, "left-on-record\t\t\t\tsecond: ended with the plan, and something of it could not be put back (the phone link's pointers, or the driver display's plane: the log says which)\r\n");
            job_item(0);
        } else {
            writer_put(&list, "there\t\t\t\tsecond: ended with the plan\r\n");
        }
        list_sync();
    }
    if (phone_running()) {
        log_line("copy: the plan has come to its end with the keeper of the phone picture at work: it is ended now, with its way back");
        if (!phone_end()) {
            /* Its record is not read beside it; the work's last word says that it failed (app.c). */
            writer_put(&list, "failed\t\t\t\tkeep: the plan has ended, and the keeper has not\r\n");
            job_item(0);
        } else if (phone_on_record()) {
            writer_put(&list, "left-on-record\t\t\t\tkeep: ended with the plan, and something the keeper changed could not be put back\r\n");
            job_item(0);
        } else {
            writer_put(&list, "there\t\t\t\tkeep: ended with the plan\r\n");
        }
        list_sync();
    }
    display_done(); /* planes.inc, rule 2: the driver was kept open for the plan, and the plan is over */
#endif
    return carried_out;
}

/* COPY_COMPLETE when the plan was carried out to its end, COPY_CUT_SHORT when
 * the stick filled up or went away on the way, COPY_NOT_DONE when there was
 * nothing that could be carried out. In the last two cases a note says why. */
int copy_run(const wch *plan_file)
{
    static char plan_text[8192];
    static wch on_stick[PATH_CAP];
    const char *plan = built_in_plan, *trouble = NULL;
    i32 n = -1, i;
    int usable = 1, closed = 0;
    copy_wrote_lists = 0;
    copy_no_room = 0;
    copy_write_failed = 0;
    program_count = -1;
    facts.asked = 0;
    allowed_reads_failed = 0;
    files_had_count = 0;
#if RIDGE_CE
    own_times_count = 0;
    shared_times = 0;
    change_look_at_the_stick(); /* rule 1 of change.inc, while the stick can still be seen */
#endif
    /* The plan first, because it also says when the short report is written. */
    if (job_plan_text) {
        /* Handed over as text by the program itself (the work for the hold). Held to the same rules as a file. */
        for (n = 0; job_plan_text[n] && n < (i32)sizeof plan_text - 1; n++) plan_text[n] = job_plan_text[n];
        plan_text[n] = 0;
        if (job_plan_text[n]) n = (i32)sizeof plan_text - 1; /* too long: said below */
    } else if (plan_file) {
        n = file_load(plan_file, plan_text, (i32)sizeof plan_text);
        closed = n < 0;
    } else if (path_stick[0]) {
        path_join(on_stick, PATH_CAP, path_stick, L"RIDGE\\plan.txt");
        n = file_load(on_stick, plan_text, (i32)sizeof plan_text);
        closed = n < 0 && path_exists(on_stick);
    }
    if (closed) {
        /* A plan was meant to be used. Falling back on the built-in one would do something
         * other than what was asked for. */
        trouble = "Planfilen plan.txt finnes, men kan ikke leses.";
    } else if (n >= 0) {
        /* A plan file is there. It has to be plain text: an editor's "Unicode" saves two bytes a letter. */
        for (i = 0; i < n; i++)
            if (!plan_text[i]) usable = 0;
        if (n >= 2 && (((u8)plan_text[0] == 0xFF && (u8)plan_text[1] == 0xFE) || ((u8)plan_text[0] == 0xFE && (u8)plan_text[1] == 0xFF)))
            usable = 0;
        if (!usable)
            trouble = "Planfilen plan.txt er ikke lagret som vanlig tekst (UTF-8). Lagre den på nytt og prøv igjen.";
        else if (n >= (i32)sizeof plan_text - 1 || !lines_fit(plan_text, 398))
            /* A plan is used whole or not at all: a part of one, or half a path, is never acted on. */
            trouble = "Planfilen plan.txt er for lang, eller har en for lang linje. Kort den ned og prøv igjen.";
        plan = plan_text;
    }
    usable = !trouble;
    /* The short report comes first unless a usable plan says where it goes. What it brings back
     * does not depend on the plan being right, or on anything that follows going well. */
    /* (A run without a stick gathers nothing: it writes no report, at the start of every drive, into the unit's own storage.) */
    if (!job_at_home && (!usable || !plan_has(plan, "report"))) report_write();
    if (job_should_stop()) return COPY_COMPLETE; /* a stop was asked for meanwhile: whoever called sees that */
    if (!os.FindFirstFileW || !os.FindNextFileW || !os.FindClose || !os.CreateFileW) {
        job_note("Systemet mangler funksjoner som trengs for å kopiere.");
        return COPY_NOT_DONE;
    }
    chunk = (u8 *)mem_get(CHUNK);
    if (!chunk) {
        job_note("Kunne ikke starte kopieringen.");
        job_item(0);
        return COPY_NOT_DONE;
    }
    if (!writer_open(&list, L"files.tsv")) {
        /* The folder was made, and now a file cannot be made in it: the stick went away or
         * stopped taking writes in between. */
        mem_drop(chunk);
        chunk = NULL;
        job_note("Kan ikke skrive til minnepinnen lenger. Det som rakk å bli skrevet, ligger der.");
        job_item(0);
        work_before_lost_the_stick = 1;
        return COPY_CUT_SHORT;
    }
    given_up = 0;
    write_errors = 0;
    copied = 0;
    list_failures = 0;
    writer_put(&list, "result\tbytes\tcrc32\tattributes\tsource\r\n");
    if (trouble) job_note("%s", trouble);
    log_line("copy: using %s", plan == built_in_plan ? "the built-in plan" : job_plan_text ? "the plan for the hold" : "a plan file");
    if (usable && run_plan(plan) == 0 && !job_should_stop() && !given_up) {
        job_note("Planen hadde ingen linjer som kunne utføres.");
        usable = 0;
    }
    if (usable && copied == 0 && !job_should_stop() && !given_up && !job_at_home) {
        /* Every line was tried and nothing came of it. That is not a finished copy. Why: either
         * nothing fitted on the stick, or the plan names things this unit does not have. */
        if (copy_no_room)
            job_note("Ingenting fikk plass på minnepinnen. Den har for lite ledig plass.");
        else
            job_note("Ingenting ble kopiert: det planen ber om, finnes ikke eller kan ikke leses her. Se files.tsv.");
        usable = 0;
    }
    program_close();
    writer_close(&list);
    job_bytes(list.bytes);
    job_item(!list.failed);
    if (list.failed) job_own_file_failed("files.tsv");
    log_line("copy: %u written whole, %u left out for lack of room, %u not written whole", copied, copy_no_room, copy_write_failed);
    mem_drop(chunk);
    chunk = NULL;
    work_before_lost_the_stick = given_up != 0; /* for the piece of work that follows this one, if one does (run_plan) */
    if (!usable) return COPY_NOT_DONE;
    return given_up ? COPY_CUT_SHORT : COPY_COMPLETE;
}
