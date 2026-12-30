/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Bringing out what the program holds in the unit.
 *
 * What was read while no stick could be reached lies in the hold (os.c). Here every file below
 * the hold is copied into the output folder, which is on the stick; the copy is then read back
 * from the stick and compared with what was read from the unit; and only when the two agree is
 * the file removed from the unit. A file that could not be copied, or whose copy does not
 * compare, stays where it is, and the next start with the stick in tries again. Nothing outside
 * the hold is read here, and nothing outside it can be removed: the two functions that remove
 * ask the hold's gate first (os.c).
 *
 * On the stick the files land below "held", under the paths they had below the hold, and
 * held.tsv lists every one with its size and CRC-32, or with why it was kept. */
#include "jobs.h"

static u8 block[65536]; /* large, and only one thread brings out: kept off the stack */
static Writer listed;
static u32 kept;

/* Read a file whole and give its size and CRC-32. 0 when it cannot be read to its end. */
static int measure(const wch *path, u32 *size, u32 *crc)
{
    HANDLE in = file_open(path);
    i32 n;
    *size = 0;
    *crc = 0;
    if (in == BAD_HANDLE) return 0;
    while ((n = file_read(in, block, (u32)sizeof block)) > 0) {
        *crc = crc32_update(*crc, block, (uptr)n);
        *size += (u32)n;
        job_alive();
    }
    file_close(in);
    return n == 0;
}

static void keep(const char *why, const wch *source)
{
    kept++;
    writer_put(&listed, "kept\t\t\t%s\t%w\r\n", why, source);
    log_line("bring: %w stays in the unit: %s", source, why);
    job_item(0);
}

/* One file of the hold to the stick. relative: its path below the hold. */
static void bring_file(const wch *source, const wch *relative, u32 size_high, u32 size_low)
{
    static wch target[PATH_CAP], full[PATH_CAP];
    HANDLE in, out;
    u32 crc = 0, written = 0, back_size, back_crc;
    i32 n = 0;
    int ok = 1;
    job_current(source);
    if (size_high) {
        keep("larger than this program copies", source);
        return;
    }
    if (wstr_len(relative) + 6 >= PATH_CAP) {
        keep("its path is too long for the stick", source);
        return;
    }
    wstr_copy(target, PATH_CAP, L"held\\");
    wstr_cat(target, PATH_CAP, relative);
    if (!out_fits(target)) {
        keep("its path is too long for the stick, or has a sign the stick does not take", source);
        return;
    }
    if (!out_room(size_low)) {
        keep("there is no room for it on the stick", source);
        return;
    }
    in = file_open(source);
    if (in == BAD_HANDLE) {
        keep("it cannot be opened", source);
        return;
    }
    out = out_create(target);
    if (out == BAD_HANDLE) {
        file_close(in);
        keep("no file could be made for it on the stick", source);
        return;
    }
    while (ok && (n = file_read(in, block, (u32)sizeof block)) > 0) {
        if (job_should_stop()) {
            ok = 0;
        } else if (!file_write(out, block, (u32)n)) {
            ok = 0;
        } else {
            crc = crc32_update(crc, block, (uptr)n);
            written += (u32)n;
            job_bytes((u32)n);
        }
    }
    file_close(in);
    if (!out_close(out)) ok = 0; /* the stick did not take all of it */
    if (!ok || n < 0 || written != size_low) {
        keep("it could not be read or written whole", source);
        return;
    }
    /* The copy, read back from the stick. Only a copy that compares lets the original go. */
    path_join(full, PATH_CAP, path_out, target);
    if (!measure(full, &back_size, &back_crc) || back_size != written || back_crc != crc) {
        keep("its copy on the stick does not read back the same", source);
        return;
    }
    if (!hold_remove_file(source)) {
        /* On the stick and compared, and still in the unit: said, and tried again another time. */
        writer_put(&listed, "ok-not-removed\t%u\t%08x\t\t%w\r\n", written, crc, source);
        log_line("bring: %w is on the stick, and could not be removed from the unit", source);
        kept++;
        job_item(1);
        return;
    }
    writer_put(&listed, "ok\t%u\t%08x\t\t%w\r\n", written, crc, source);
    job_item(1);
}

static void bring_folder(const wch *folder, const wch *relative, i32 depth)
{
    FIND_DATA found;
    HANDLE search;
    wch path[PATH_CAP], below[PATH_CAP];
    if (depth > HOLD_DEPTH || !os.FindFirstFileW || !os.FindNextFileW || !os.FindClose) return;
    path_join(path, PATH_CAP, folder, L"*");
    search = os.FindFirstFileW(path, &found);
    if (search == BAD_HANDLE) return;
    do {
        if (job_should_stop()) break;
        if (found.name[0] == '.' && (!found.name[1] || (found.name[1] == '.' && !found.name[2]))) continue;
        if (wstr_len(folder) + 1 + wstr_len(found.name) >= PATH_CAP || wstr_len(relative) + 1 + wstr_len(found.name) >= PATH_CAP) {
            kept++;
            continue;
        }
        path_join(path, PATH_CAP, folder, found.name);
        if (relative[0])
            path_join(below, PATH_CAP, relative, found.name);
        else
            wstr_copy(below, PATH_CAP, found.name);
        if (found.attributes & ATTR_DIRECTORY) {
            bring_folder(path, below, depth + 1);
            hold_remove_folder(path); /* goes only when nothing is left in it */
        } else {
            bring_file(path, below, found.size_high, found.size_low);
        }
        job_alive();
    } while (os.FindNextFileW(search, &found));
    os.FindClose(search);
}

int hold_bring_out(void)
{
    u64 bytes = 0;
    u32 files = 0;
    i32 pass;
    kept = 0;
    hold_measure(&bytes, &files);
    if (!files) return 1;
    if (!out_on_stick() || !path_hold[0]) return 0;
    log_line("bring: %u files of %u kB are held; they go to the stick, below held", files, (u32)(bytes >> 10));
    if (!writer_open(&listed, L"held.tsv")) {
        log_line("bring: no list could be made on the stick: nothing is moved");
        return 0;
    }
    writer_put(&listed, "result\tbytes\tcrc32\twhy\tsource\r\n");
    /* A folder that is being emptied while it is listed may not show every entry the first time. */
    for (pass = 0; pass < 3 && !job_should_stop(); pass++) {
        bring_folder(path_hold, L"", 0);
        hold_measure(&bytes, &files);
        if (!files || kept) break;
    }
    writer_close(&listed);
    job_bytes(listed.bytes);
    if (listed.failed) job_own_file_failed("held.tsv");
    hold_measure(&bytes, &files);
    log_line("bring: done; %u files of %u kB are still held", files, (u32)(bytes >> 10));
    return files == 0 && kept == 0 && !listed.failed;
}
