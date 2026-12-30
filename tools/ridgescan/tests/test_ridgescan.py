# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Tests of ridgescan. They use instructions and folders built here, never anything from a car."""
from __future__ import annotations

import os
import struct
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from ridgescan import arm, memmap, outcome, programs, runs, sites, tree  # noqa: E402


def a32(*words: int) -> bytes:
    return b"".join(struct.pack("<I", w) for w in words)


def t32(*halves: tuple[int, int]) -> bytes:
    return b"".join(struct.pack("<HH", a, b) for a, b in halves)


class ArmWords(unittest.TestCase):
    def test_known_encodings(self):
        # Worked out by hand from the processor manual's description of the immediate field.
        self.assertEqual(arm.a32_encode("mov", 3, 480), 0xE3A03E1E)
        self.assertEqual(arm.a32_encode("mov", 2, 424), 0xE3A02F6A)
        self.assertEqual(arm.a32_encode("mov", 3, 748), 0xE3A03FBB)
        self.assertEqual(arm.a32_encode("mov", 3, 60), 0xE3A0303C)
        self.assertEqual(arm.a32_encode("movw", 3, 840), 0xE3003348)
        self.assertEqual(arm.a32_encode("mov", 3, 0x70000), 0xE3A03807)
        self.assertEqual(arm.a32_encode("orr", 8, 0x800, rn=3), 0xE3838B02)

    def test_numbers_without_an_immediate_form(self):
        self.assertIsNone(arm.a32_immediate(462))          # nine significant bits at an odd position
        self.assertIsNone(arm.a32_immediate(0x70818))
        self.assertIsNotNone(arm.a32_immediate(0xFF000000))
        self.assertEqual(arm.a32_encode("mov", 3, 840), 0xE3A03FD2)     # 840 does have one: 0xD2 moved two bits up
        with self.assertRaises(ValueError):
            arm.a32_encode("mov", 0, 462)

    def test_every_form_reads_back(self):
        for value in (0, 1, 72, 86, 134, 255, 256, 480, 748, 0x800, 0x2F80, 0x70000, 0x104000, 0x1C0000, 0xFF000000):
            for name in ("mov", "mvn", "orr", "add", "sub", "cmp", "and", "bic"):
                word = arm.a32_encode(name, 5, value, rn=6)
                got = arm.a32_decode(word)
                self.assertEqual((got[0], got[2]), (name, value), hex(word))
                self.assertEqual(got[1], 6 if name == "cmp" else 5)
        for value in (0, 462, 840, 0xFFFF):
            self.assertEqual(arm.a32_decode(arm.a32_encode("movw", 9, value)), ("movw", 9, value))

    def test_things_that_are_not_constants(self):
        self.assertIsNone(arm.a32_decode(0xE1A03002))      # mov r3, r2
        self.assertIsNone(arm.a32_decode(0xE5923000))      # ldr r3, [r2]
        self.assertIsNone(arm.a32_decode(0xE12FFF1E))      # bx lr
        self.assertIsNone(arm.a32_decode(0xF57FF04F))      # an unconditional-space instruction
        self.assertIsNone(arm.a32_decode(0xE3200000))      # nop, in the space of tst without flags

    def test_literal_load(self):
        self.assertEqual(arm.a32_literal(0xE59F3004, 0x100), (3, 0x10C))     # ldr r3, [pc, #4]
        self.assertEqual(arm.a32_literal(0xE51F3004, 0x100), (3, 0x104))     # ldr r3, [pc, #-4]
        self.assertIsNone(arm.a32_literal(0xE5923004, 0x100))


class ThumbWords(unittest.TestCase):
    def test_modified_immediates(self):
        self.assertEqual(arm.t32_expand(0x0AB), 0xAB)
        self.assertEqual(arm.t32_expand(0x1AB), 0x00AB00AB)
        self.assertEqual(arm.t32_expand(0x2AB), 0xAB00AB00)
        self.assertEqual(arm.t32_expand(0x3AB), 0xABABABAB)
        self.assertEqual(arm.t32_expand(0x4FF), 0x7F800000)                  # rotate by 9
        for value in (480, 748, 840, 0x70000, 0x104000, 0xFF000000, 0x00AB00AB):
            self.assertEqual(arm.t32_expand(arm.t32_compress(value)), value)
        self.assertIsNone(arm.t32_compress(462 * 4 + 1))

    def test_every_form_reads_back(self):
        for value in (0, 255, 462, 480, 748, 840, 0xFFFF):
            self.assertEqual(arm.t32_decode(*arm.t32_encode("movw", 4, value)), ("movw", 4, value))
        self.assertEqual(arm.t32_encode("movw", 3, 840), (0xF240, 0x3348))
        for value in (480, 748, 0x70000, 0x104000):
            self.assertEqual(arm.t32_decode(*arm.t32_encode("mov", 2, value)), ("mov", 2, value))
            self.assertEqual(arm.t32_decode(*arm.t32_encode("orr", 2, value, rn=5)), ("orr", 2, value))
            self.assertEqual(arm.t32_decode(*arm.t32_encode("add", 2, value, rn=5)), ("add", 2, value))

    def test_things_that_are_not_constants(self):
        self.assertIsNone(arm.t32_decode(0xF7FF, 0xFFFE))  # a branch with link
        self.assertIsNone(arm.t32_decode(0xE92D, 0x4FF0))  # push
        self.assertIsNone(arm.t32_decode(0x4618, 0x4770))  # two 16-bit instructions


class Scan(unittest.TestCase):
    def test_arm_code_with_noise_around_it(self):
        code = os.urandom(0) + a32(0xE1A00000) * 5 + a32(arm.a32_encode("mov", 3, 480), 0xE1A00000,
                                                          arm.a32_encode("mov", 2, 424)) + a32(0xE1A00000) * 5
        uses = arm.scan(code, {480, 424})
        self.assertEqual([(u.offset, u.mode, u.what, u.register, u.value) for u in uses],
                         [(20, "arm", "mov", 3, 480), (28, "arm", "mov", 2, 424)])
        self.assertEqual(len(arm.together(uses, [480, 424], 64)), 1)
        self.assertEqual(arm.together(uses, [480, 424], 4), [])

    def test_literal_pool(self):
        code = a32(0xE59F3000, 0xE12FFF1E, 0x00070818)       # ldr r3, [pc]; bx lr; the number
        uses = arm.scan(code, {0x70818})
        self.assertEqual({(u.mode, u.what, u.offset) for u in uses}, {("arm", "ldr", 0), ("word", "data", 8)})

    def test_thumb_code(self):
        code = t32((0xBF00, 0xBF00), arm.t32_encode("movw", 3, 840), arm.t32_encode("mov", 2, 748))
        uses = arm.scan(code, {840, 748}, arm=False, words=False)
        self.assertEqual([(u.offset, u.what, u.value) for u in uses], [(4, "movw", 840), (8, "mov", 748)])

    def test_pairs_and_texts(self):
        data = b"\0" * 6 + struct.pack("<HH", 480, 748) + b"\0" * 3 + "748x480".encode("utf-16-le")
        self.assertEqual(arm.pairs(data, 480, 748), [6])
        self.assertEqual(arm.pairs(data, 748, 480), [])
        self.assertEqual(arm.text16(data, "748x480"), [13])


class Sites(unittest.TestCase):
    def site(self, key: str) -> sites.Site:
        return next(s for s in sites.SITES if s.key == key)

    def test_the_numbers_agree_with_each_other(self):
        self.assertEqual(sites.PICTURE_BYTES, 0x104000 + 0x2F80)
        self.assertEqual(sites.STREAM_BYTES, 0x70000 + 0x800)
        self.assertEqual(sites.STREAM_BYTES + 24, 0x70818)
        self.assertEqual(sites.FULL_H % 4, 0)
        self.assertEqual(len({s.key for s in sites.SITES}), len(sites.SITES))

    def test_a_made_up_phone_client(self):
        nop = 0xE1A00000
        data = a32(*[nop] * 40, arm.a32_encode("mov", 3, 480), nop, arm.a32_encode("mov", 2, 424), *[nop] * 40,
                   arm.a32_encode("mov", 3, 134), nop, nop, nop, arm.a32_encode("mov", 3, 86), *[nop] * 40)
        self.assertTrue(sites.look(self.site("phone-start-area"), data).found)
        self.assertTrue(sites.look(self.site("phone-physical-size"), data).found)
        self.assertFalse(sites.look(self.site("phone-asked-size"), data).found)
        self.assertFalse(sites.look(self.site("phone-touch-area"), data).found)
        text = "\n".join(sites.describe(sites.look(self.site("phone-start-area"), data)))
        self.assertIn("FOUND", text)
        self.assertIn("856", text)

    def test_a_made_up_buffer_and_layout(self):
        nop = 0xE1A00000
        client = a32(nop, arm.a32_encode("mov", 3, 0x70000), nop, arm.a32_encode("orr", 8, 0x800, rn=3), nop, 0x70818)
        self.assertTrue(sites.look(self.site("client-buffer"), client).found)
        self.assertFalse(sites.look(self.site("client-buffer"), client[:20]).found)      # the data word is missing
        layout = struct.pack("<HHHH", 480, 748, 592, 768)
        self.assertTrue(sites.look(self.site("layout-records"), layout).found)
        self.assertFalse(sites.look(self.site("layout-records"), layout[:4]).found)
        self.assertTrue(sites.look(self.site("window-texts"), "748x480 768x592".encode("utf-16-le")).found)


class Outcome(unittest.TestCase):
    def setUp(self):
        self.folder = Path(tempfile.mkdtemp(prefix="ridgescan-"))
        (self.folder / "files" / "SD2" / "APL").mkdir(parents=True)
        (self.folder / "memory").mkdir()
        self.a = os.urandom(5000)
        self.m = os.urandom(8192)
        (self.folder / "files" / "SD2" / "APL" / "DiPO.exe").write_bytes(self.a)
        (self.folder / "memory" / "HMIManager.exe-00400002-at-10000.bin").write_bytes(self.m)
        (self.folder / "memory" / "DiPO.exe-00500002-at-10000-for-2000.bin").write_bytes(self.m)

    def tearDown(self):
        import shutil
        shutil.rmtree(self.folder, ignore_errors=True)

    def listing(self, *lines: str) -> None:
        (self.folder / "files.tsv").write_text("result\tbytes\tcrc32\tattributes\tsource\r\n" + "".join(l + "\r\n" for l in lines),
                                               encoding="utf-8")

    def test_a_correct_copy(self):
        self.listing(f"ok\t5000\t{zlib.crc32(self.a) & 0xFFFFFFFF:08x}\t00000020\t\\SD2\\APL\\DiPO.exe",
                     f"memory\t8192\t{zlib.crc32(self.m) & 0xFFFFFFFF:08x}\t0-pages-unreadable\tHMIManager.exe in 00400002 at 10000",
                     "not-there\t\t\t\t\\SD2\\APL\\gone.dll", "cannot-open-5\t12\t\t00002000\t\\Windows\\nk.exe")
        result = outcome.check(self.folder)
        self.assertEqual((len(result.good), result.wrong, len(result.not_copied)), (2, [], 2))
        self.assertEqual(result.bytes_good, 13192)

    def test_a_damaged_copy_is_reported(self):
        self.listing(f"ok\t5000\t{(zlib.crc32(self.a) ^ 1) & 0xFFFFFFFF:08x}\t00000020\t\\SD2\\APL\\DiPO.exe",
                     "ok\t77\t00000000\t00000020\t\\SD2\\APL\\missing.dll",
                     f"memory\t4096\t{zlib.crc32(self.m) & 0xFFFFFFFF:08x}\t0-pages-unreadable\tHMIManager.exe in 00400002 at 10000")
        reasons = sorted(why.split(",")[0].split(" ")[0] for _, why in outcome.check(self.folder).wrong)
        self.assertEqual(reasons, ["CRC-32", "size", "the"])

    def test_a_file_listed_twice_is_checked_against_its_last_line(self):
        good = f"ok\t5000\t{zlib.crc32(self.a) & 0xFFFFFFFF:08x}\t00000020\t\\SD2\\APL\\DiPO.exe"
        self.listing("ok\t4000\t12345678\t00000020\t\\SD2\\APL\\DiPO.exe", good)
        result = outcome.check(self.folder)
        self.assertEqual((len(result.good), result.wrong), (1, []))

    def test_a_file_reached_twice_and_left_alone_counts_once(self):
        self.listing(f"ok\t5000\t{zlib.crc32(self.a) & 0xFFFFFFFF:08x}\t00000020\t\\SD2\\APL\\DiPO.exe",
                     "already-copied\t\t\t\t\\SD2\\APL\\DiPO.exe")
        result = outcome.check(self.folder)
        self.assertEqual((len(result.good), result.wrong, result.not_copied, len(result.repeated)), (1, [], [], 1))

    def test_memory_images_named_with_their_length_and_marked_as_doubtful(self):
        crc = zlib.crc32(self.m) & 0xFFFFFFFF
        self.listing(f"memory\t8192\t{crc:08x}\t0-pages-unreadable,more-follows\tDiPO.exe in 00500002 at 10000 for 2000",
                     f"memory\t8192\t{crc:08x}\t2-pages-unreadable\tHMIManager.exe in 00400002 at 10000")
        result = outcome.check(self.folder)
        self.assertEqual((len(result.good), result.wrong), (2, []))
        reasons = sorted(why.split(" ")[0] for _, why in result.doubtful)
        self.assertEqual(reasons, ["2", "more"])

    def test_a_stretch_of_what_a_program_holds_of_its_own_is_found_in_its_folder_and_under_its_old_name(self):
        crc = zlib.crc32(self.m) & 0xFFFFFFFF
        row = f"memory\t8192\t{crc:08x}\t0-pages-unreadable\tNavi.exe.own.2 in 0ca0004a at 13da0000 for 2000"
        # As version 0.5.1 writes it: a folder for the program, and the address in eight digits and capitals.
        (self.folder / "memory" / "Navi.exe.own.2-0ca0004a").mkdir(parents=True, exist_ok=True)
        (self.folder / "memory" / "Navi.exe.own.2-0ca0004a" / "13DA0000.BIN").write_bytes(self.m)
        self.listing(row)
        result = outcome.check(self.folder)
        self.assertEqual((len(result.good), result.wrong, result.not_copied), (1, [], []))
        # As the versions before it wrote it: one long name in the folder of all memory.
        (self.folder / "memory" / "Navi.exe.own.2-0ca0004a" / "13DA0000.BIN").unlink()
        (self.folder / "memory" / "Navi.exe.own.2-0ca0004a-at-13da0000-for-2000.bin").write_bytes(self.m)
        result = outcome.check(self.folder)
        self.assertEqual((len(result.good), result.wrong, result.not_copied), (1, [], []))

    def test_what_the_log_says_about_the_run(self):
        self.assertIn("not there", outcome.run_facts(self.folder)[0])
        (self.folder / "ridge.log").write_text(
            "     0.301  self-check: 4200000 rounds, 0 wrong\r\n     0.400  2 system functions were not found: eglBindAPI Foo\r\n"
            "     2.000  self-check: 9000000 rounds, 3 wrong\r\n     9.000  note: Ferdig. Lukk Ridge.\r\n"
            "     9.001  job: ended in state 2: 14 written, 1 failed, 2048 kB, 7 s\r\n", encoding="utf-8")
        text = "\n".join(outcome.run_facts(self.folder))
        for expected in ("4200000 rounds, 0 wrong", "3 wrong  <-- THE UNIT DID NOT COMPUTE RELIABLY", "work ended as done: 14 written",
                         "note: Ferdig. Lukk Ridge.", "2 system functions were not found: eglBindAPI Foo"):
            self.assertIn(expected, text)
        (self.folder / "ridge.log").write_text("     0.301  self-check: 1 rounds, 0 wrong\r\n", encoding="utf-8")
        self.assertIn("no line saying that the work ended", "\n".join(outcome.run_facts(self.folder)))

    def test_a_log_that_went_on_in_a_second_file_is_read_as_one(self):
        (self.folder / "ridge.log").write_text(
            "     0.301  self-check: 4200000 rounds, 0 wrong\r\n     1.000  job: copy started\r\n", encoding="utf-8")
        (self.folder / "ridge-2.log").write_text(
            "     0.301  self-check: 4200000 rounds, 0 wrong\r\n     5.000  job: the log goes on in this file; the one before it stopped taking lines\r\n"
            "     9.000  note: Ferdig. Lukk Ridge.\r\n     9.001  job: ended in state 2: 14 written, 0 failed, 2048 kB, 7 s\r\n", encoding="utf-8")
        text = "\n".join(outcome.run_facts(self.folder))
        self.assertIn("the log is in 2 files", text)
        self.assertIn("work ended as done: 14 written", text)
        self.assertNotIn("no line saying that the work ended", text)

    def test_the_end_of_an_earlier_refused_piece_of_work_is_not_taken_for_this_ones(self):
        (self.folder / "ridge.log").write_text(
            "     0.100  Ridgelauncher 0.1.0\r\n            (the lines above are from the start of this run; this file goes on from here)\r\n"
            "    20.000  job: copy asked for\r\n    20.001  job: copy refused, there is no stick\r\n    20.002  note: Minnepinnen er ikke tilkoblet.\r\n"
            "    20.003  job: ended in state 3: 0 written, 0 failed, 0 kB, 0 s\r\n    40.000  job: copy asked for\r\n"
            "            (the lines since the last rule waited in memory while the log had no file)\r\n"
            "    40.010  job: copy started\r\n    41.600  self-check: 9 rounds, 0 wrong\r\n    50.000  note: Ferdig. Lukk Ridge.\r\n"
            "    50.001  job: ended in state 2: 14 written, 0 failed, 2048 kB, 10 s\r\n", encoding="utf-8")
        facts = outcome.run_facts(self.folder)
        self.assertEqual([line for line in facts if line.startswith("work ended")], ["work ended as done: 14 written, 0 failed, 2048 kB in 10 s"])
        self.assertEqual([line for line in facts if line.startswith("note:")], ["note: Ferdig. Lukk Ridge."])

    def test_work_that_hung_is_said(self):
        (self.folder / "ridge.log").write_text(
            "     1.000  job: copy started\r\n     2.000  self-check: 9 rounds, 0 wrong\r\n     3.000  copy: file \\Windows\\stuck.bin\r\n"
            "   303.000  the work has shown no sign of life for 300000 ms; asking it to stop\r\n", encoding="utf-8")
        text = "\n".join(outcome.run_facts(self.folder))
        self.assertIn("showed no sign of life for 300 s", text)
        self.assertIn("no line saying that the work ended", text)

    def test_an_image_read_to_its_end_is_found_under_that_name(self):
        crc = zlib.crc32(self.m) & 0xFFFFFFFF
        (self.folder / "memory" / "QtArbiter.exe-00600002-at-10000-for-end.bin").write_bytes(self.m)
        self.listing(f"memory\t8192\t{crc:08x}\t0-pages-unreadable,read-until-256-pages-in-a-row-were-closed\tQtArbiter.exe in 00600002 at 10000 for end",
                     "memory-program-ended\t4096\t00000000\t1-pages-unreadable\tx.dll in 00600002 at 40000000 for 1000",
                     "not-among-the-listed\t\t\t\tmemory y.exe")
        result = outcome.check(self.folder)
        self.assertEqual((len(result.good), result.wrong, len(result.not_copied)), (1, [], 2))

    def test_summary_keeps_the_facts_and_drops_what_identifies(self):
        (self.folder / "report.txt").write_text(
            "Ridgelauncher 0.1.0 system report\r\nprogram folder: \\HDD3\\Qt\\0x48410002\\app\r\n\r\n"
            "== system functions that were looked for and not found ==\r\n(none)\r\n\r\n"
            "== system ==\r\nversion: 7.0 build 2864, platform 3, \"\"\r\nmemory: 61 % in use, 1 of 2 bytes free\r\n\r\n"
            "== drawing ==\r\nback end: OpenGL ES\r\nGL renderer: Some Renderer\r\nGL extensions: a b c\r\n\r\n"
            "== processes ==\r\n2 processes.\r\n00400002    9  10000  HMIManager.exe\r\n00500002    3  10000  Clock.exe\r\n\r\n"
            "== modules by process ==\r\nHMIManager.exe (00400002)\r\n  40100000    123456  Qt5Core.dll  \\SD2\\APL\\Qt5Core.dll\r\n"
            "  40200000      4096  other.dll  \\Windows\\other.dll\r\n\r\n"
            "== windows ==\r\n1a2b  process 00400002  shown   (10,424) 748 x 480  style 0 0  class \"VideoArea\"  title \"SECRET PHONE NAME\"\r\n\r\n"
            "== fonts ==\r\nSome Sans  weight 400  character set 0  kind 4\r\n", encoding="utf-8")
        text = "\n".join(outcome.summary(self.folder))
        for expected in ("version: 7.0 build 2864", "GL renderer: Some Renderer", "HMIManager.exe", "Qt5Core.dll at 40100000",
                         "Some Sans", "'VideoArea' at (10,424) 748 x 480", "processes: 2"):
            self.assertIn(expected, text)
        for unwanted in ("SECRET PHONE NAME", "Clock.exe", "other.dll", "GL extensions"):
            self.assertNotIn(unwanted, text)


def made_up_program(code: bytes, machine: int = 0x01C2, library: bool = False, signed: bool = False,
                    kept: bool = False, in_memory: bool = False, lookup: bool = True) -> bytes:
    """A small 32-bit program image with one import by number, one by name and two exported names."""
    code = code + bytes(-len(code) % 0x200)
    data = bytearray(0x200)
    struct.pack_into("<IIIII", data, 0x00, 0x2040 if lookup else 0, 0, 0, 0x2060, 0x2050)       # one imported library
    for table in (0x40, 0x50):
        struct.pack_into("<III", data, table, 0x80000000 | 34, 0x2070, 0)
    data[0x60:0x6C] = b"COREDLL.dll\0"
    data[0x70:0x72 + 13] = b"\0\0GetTickCount\0"
    struct.pack_into("<II", data, 0x90 + 20, 3, 2)                                                # three functions, two named
    struct.pack_into("<I", data, 0x90 + 32, 0x20C0)
    struct.pack_into("<II", data, 0xC0, 0x20D0, 0x20E0)
    data[0xD0:0xD6] = b"Alpha\0"
    data[0xE0:0xE5] = b"Beta\0"
    head = bytearray(0x200)
    head[:2] = b"MZ"
    struct.pack_into("<I", head, 0x3C, 0x40)
    head[0x40:0x44] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", head, 0x44, machine, 2, 0, 0, 0, 224, 0x0102 | (0x2000 if library else 0))
    opt = 0x58
    struct.pack_into("<H", head, opt, 0x10B)
    struct.pack_into("<I", head, opt + 16, 0x1000)
    struct.pack_into("<III", head, opt + 28, 0x10000, 0x1000, 0x200)
    struct.pack_into("<HH", head, opt + 48, 7, 0)
    struct.pack_into("<II", head, opt + 56, 0x3000, 0x200)
    struct.pack_into("<HH", head, opt + 68, 9, 0)
    struct.pack_into("<II", head, opt + 72, 0x10000, 0x1000)
    struct.pack_into("<I", head, opt + 92, 16)
    struct.pack_into("<IIII", head, opt + 96, 0x2090, 40, 0x2000, 40)                             # exports, imports
    if signed:
        struct.pack_into("<II", head, opt + 96 + 8 * 4, 0x200 + len(code) + 0x200, 8)
    table = opt + 224
    head[table:table + 8] = b".text\0\0\0"
    struct.pack_into("<IIII", head, table + 8, len(code), 0x1000, len(code), 0x200)
    struct.pack_into("<I", head, table + 36, 0x60000020 | (0x08000000 if kept else 0))
    head[table + 40:table + 48] = b".rdata\0\0"
    struct.pack_into("<IIII", head, table + 48, 0x200, 0x2000, 0x200, 0x200 + len(code))
    struct.pack_into("<I", head, table + 76, 0x40000040)
    if not in_memory:
        return bytes(head) + code + bytes(data)
    image = bytearray(0x3000)
    image[:0x200] = head
    image[0x1000:0x1000 + len(code)] = code
    image[0x2000:0x2200] = data
    if not lookup:                                       # a loaded program: the address table now holds addresses
        struct.pack_into("<III", image, 0x2050, 0x40012340, 0x40056780, 0)
    return bytes(image)


ARM_CODE = a32(*[0xE92D4010, 0xE1A04000, 0xE3A00001, 0xE0800004, 0xE8BD8010] * 60)
THUMB_CODE = struct.pack("<8H", 0xB510, 0x4604, 0x2001, 0x1900, 0xBD10, 0x4770, 0xF000, 0xF801) * 40


class Programs(unittest.TestCase):
    def test_the_two_instruction_sets_are_told_apart(self):
        self.assertEqual(programs.code_kind(ARM_CODE), "arm")
        self.assertEqual(programs.code_kind(THUMB_CODE), "thumb")
        self.assertEqual(programs.code_kind(bytes(4096)), "?")
        self.assertEqual(programs.code_kind(os.urandom(8)), "?")
        self.assertEqual(programs.code_kind("some text that is no code at all, ".encode() * 20), "?")

    def test_a_program_as_a_file(self):
        p = programs.read("files\\SD2\\APL\\x.exe", made_up_program(ARM_CODE, signed=True, kept=True), in_memory=False)
        self.assertEqual(p.problem, "")
        self.assertEqual((p.machine, p.library, p.subsystem, p.subsystem_version, p.entry, p.stack[0]),
                         (0x01C2, False, 9, (7, 0), 0x1000, 0x10000))
        self.assertEqual((p.entry_code, p.body_code, p.signed), ("arm", "arm", True))
        self.assertEqual(p.imports, {"COREDLL.dll": ["#34", "GetTickCount"]})
        self.assertEqual((p.exports, p.exports_by_number_only), (["Alpha", "Beta"], 1))
        self.assertEqual([s.marks() for s in p.sections], ["x,kept", "r"])
        text = programs.line(p)
        for expected in ("program", "machine 0x01c2", "entry 0x1000 in arm code", "signed", ".text(x,kept)",
                         "1 by name and 1 by number", "exports 2 names and 1 by number only"):
            self.assertIn(expected, text)

    def test_the_same_program_as_it_lies_in_memory(self):
        p = programs.read("memory\\x.dll-1-at-40000000-for-3000.bin",
                          made_up_program(THUMB_CODE, library=True, in_memory=True), in_memory=True)
        self.assertEqual((p.problem, p.library, p.body_code, p.signed), ("", True, "thumb", False))
        self.assertEqual(p.imports, {"COREDLL.dll": ["#34", "GetTickCount"]})
        self.assertEqual(p.exports, ["Alpha", "Beta"])
        loaded = programs.read("memory\\y.dll", made_up_program(THUMB_CODE, in_memory=True, lookup=False), in_memory=True)
        self.assertEqual(loaded.imports, {"COREDLL.dll": []})          # addresses are never taken for names
        self.assertIn("no lookup table", loaded.imports_problem)

    def test_what_is_not_a_program_or_is_cut_off_is_said_not_raised(self):
        for data in (b"", b"MZ", bytes(4096), made_up_program(ARM_CODE)[:0x90], THUMB_CODE * 8):
            p = programs.read("memory\\odd.bin", data, in_memory=True)
            self.assertNotEqual(p.problem, "")
        self.assertEqual(programs.read("m", THUMB_CODE * 8, in_memory=True).body_code, "thumb")
        self.assertIn("looks like thumb", programs.line(programs.read("m", THUMB_CODE * 8, in_memory=True)))

    def test_the_summary_answers_what_our_own_build_assumes(self):
        found = [programs.read("files\\a.exe", made_up_program(ARM_CODE), False),
                 programs.read("files\\b.dll", made_up_program(ARM_CODE, library=True, signed=True), False),
                 programs.read("memory\\c.dll-1-at-2-for-3.bin", made_up_program(THUMB_CODE, library=True, kept=True, in_memory=True), True),
                 programs.read("memory\\d.exe-1-at-2-for-3.bin", THUMB_CODE * 8, True)]
        text = "\n".join(programs.summary(found))
        for expected in ("4 programs and libraries in the copy; the header of 3 could be read",
                         "1 without a readable header", "instruction set of the body: arm: 2, thumb: 1",
                         "signed: 1 of 3", "kept in memory: 1 of 3", "stack set aside by programs: 0x10000: 1",
                         "imports: 3 by name, 3 by number", "coredll.dll: 3", "0x01c2 (ARM or Thumb): 3"):
            self.assertIn(expected, text)
        self.assertEqual(programs.exported(found, "b.dll"), ["Alpha", "Beta"])
        self.assertEqual(programs.exported(found, "c.dll"), ["Alpha", "Beta"])      # a memory image, found by its library's name
        self.assertEqual(programs.exported(found, "nothing.dll"), [])

    def test_our_own_program_for_the_unit_reads_as_we_built_it(self):
        ours = Path(__file__).resolve().parents[3] / "build" / "app" / "unit" / "Ridge.exe"
        if not ours.exists():
            self.skipTest("the unit build of the app is not there: python app/build.py unit")
        p = programs.read("Ridge.exe", ours.read_bytes(), in_memory=False)
        self.assertEqual((p.problem, p.machine, p.subsystem, p.subsystem_version, p.signed), ("", 0x01C2, 9, (7, 0), False))
        self.assertEqual((p.entry_code, p.body_code), ("arm", "thumb"))     # ARM entry stubs in front of Thumb-2 code
        self.assertEqual({k.lower(): sorted(v) for k, v in p.imports.items()}, {"coredll.dll": ["GetProcAddressW", "LoadLibraryW"]})
        self.assertEqual([s.marks() for s in p.sections], ["x,kept", "w,kept", "r,dropped"])

    def test_the_command_line_lists_programs_and_answers_about_names(self):
        import contextlib
        import io
        from ridgescan import cli
        folder = Path(tempfile.mkdtemp(prefix="ridgescan-programs-"))
        try:
            (folder / "files" / "Windows").mkdir(parents=True)
            (folder / "memory").mkdir()
            (folder / "files.tsv").write_text("result\tbytes\tcrc32\tattributes\tsource\r\n", encoding="utf-8")
            (folder / "files" / "Windows" / "a.exe").write_bytes(made_up_program(ARM_CODE))
            (folder / "files" / "Windows" / "notes.txt").write_bytes(b"not a program")
            (folder / "memory" / "coredll.dll-00400002-at-40000000-for-3000.bin").write_bytes(
                made_up_program(ARM_CODE, library=True, in_memory=True))
            wanted = folder / "list.inc"
            wanted.write_text('API(KERNEL, Alpha, i32, (void))\nAPIN(TOOLHELP, Thing, "Beta", "BetaW", i32, (void))\n'
                              "API(KERNEL, Gamma, i32, (void))\n#if !RIDGE_CE\nAPI(PCONLY, Delta, i32, (void))\n#endif\n", encoding="utf-8")
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                self.assertEqual(cli.main(["programs", str(folder)]), 0)
                self.assertEqual(cli.main(["exports", str(folder), "coredll.dll", str(wanted), "Epsilon"]), 0)
                self.assertEqual(cli.main(["exports", str(folder), "missing.dll"]), 1)
            text = out.getvalue()
            self.assertIn("2 programs and libraries in the copy", text)
            self.assertNotIn("notes.txt", text)
            self.assertIn("Of the 4 asked about, 2 are there.", text)
            self.assertIn("not there: Gamma", text)
            self.assertIn("not there: Epsilon", text)
            self.assertNotIn("Delta", text)
        finally:
            import shutil
            shutil.rmtree(folder, ignore_errors=True)


FRONT_LOG = (
    "     0.000  Ridgelauncher 0.2.1, started 5000 ms after the system did\r\n"
    "     0.000  program \\HDD3\\Qt\\0x48410002\\app\\Ridge2.exe, data folder \\HDD3\\Qt\\0x48410002\\data\r\n"
    "     0.000  stick \\UH10\r\n"
    '     0.000  start arguments "0x00000003 0x48410002 "" "" 0:3:1:0:0x19:2"\r\n'
    "     0.000  started by the car's interface; this stick holds 0 earlier starts without work and 0 with, and allows 2 with\r\n"
    "     0.015  started a second copy of this program to do the work: process 0a00002c\r\n"
    "     0.047  the second copy is there after 32 ms\r\n"
    "     2.060  leaving the work to it; leaving, code 0\r\n")

WORK_LOG = (
    "     0.000  Ridgelauncher 0.2.1, started 5040 ms after the system did\r\n"
    '     0.000  start arguments "--work 0x00000003 0x48410002 "" "" 0:3:1:0:0x19:2"\r\n'
    "     0.000  this is the second copy, started by the first to do the work\r\n"
    "     0.063  self-check: 40000000 rounds, 0 wrong (2 processors, 3 more threads started, 3 came back)\r\n"
    "     0.063  the stick asks for the copy\r\n"
    "     0.063  job: copy started\r\n"
    "     0.400  self-check: 49000000 rounds, 0 wrong (2 processors, 3 more threads started, 3 came back)\r\n"
    "    10.063  alive: 10 s, 7 written, 3 failed, 186 kB\r\n"
    "    60.000  copy: map\r\n"
    "    60.000  copy: about ourselves: id 0a00002c, base 10000, proof page 40021000\r\n"
    "    60.001  copy: about ourselves: a page that is in use is called readable by the system, and read back right\r\n"
    "    60.002  copy: about ourselves: 69632 bytes by our own header, 131072 by the system's answers: its answers about how far a program reaches are not used\r\n"
    "    60.100  copy: map of HMIManager.exe: 40 rows from 55 answers; pages in use 620, set aside or other 10, free 392591; in use with a mark 3; views of files 16\r\n"
    "    60.200  copy: map of servicesd.exe: 20000 rows from 20031 answers; pages in use 9, set aside or other 0, free 5; in use with a mark 0; views of files 0; cut short\r\n"
    "    61.000  copy: reading GraphicsLib.dll in 0a000011: 40300000 for 8000, from-its-list\r\n"
    "    61.010  copy: GraphicsLib.dll: 8 pages, 6 read, 6 in use before and 6 after\r\n")

WORK_END = (
    "    62.000  copy: windows\r\n"
    "    62.000  windows: everything else is written; from here on the window system is asked, and only asked\r\n"
    "    62.001  windows: asking for the screen's numbers\r\n"
    "    62.004  windows: done, 2 top-level, 5 in all\r\n"
    "    62.010  note: Ferdig. Lukk Ridge.\r\n"
    "    62.010  job: ended in state 2: 19 written, 12 failed, 1447 kB, 62 s\r\n"
    "    62.050  leaving: the work is in state 2 after 62 s\r\n")


class VersionTwo(unittest.TestCase):
    """What version 0.2 leaves on a stick: a folder for every start, and the work in a folder of its own."""

    def setUp(self):
        self.stick = Path(tempfile.mkdtemp(prefix="ridgescan-two-"))
        self.out = self.stick / "RIDGE" / "out"
        self.front = self.out / "20261226-101500"
        self.work = self.out / "20261226-101500-2"
        for folder in (self.front, self.work):
            folder.mkdir(parents=True)
        (self.front / "ridge.log").write_text(FRONT_LOG, encoding="utf-8")
        (self.front / "handing.txt").write_bytes(b"took the work on\r\n")       # from 0.2.2: said before the hand-over
        (self.work / "work.txt").write_bytes(b"started\r\n")

    def tearDown(self):
        import shutil
        shutil.rmtree(self.stick, ignore_errors=True)

    def finish(self, word: str = "done", log: str = WORK_LOG + WORK_END) -> None:
        (self.work / "ridge.log").write_text(log, encoding="utf-8")
        if word:
            (self.work / "ended.txt").write_bytes(word.encode() + b"\r\n")

    def test_a_start_that_handed_the_work_over_is_told_from_the_work(self):
        self.finish()
        self.assertEqual((outcome.kind_of(self.front), outcome.kind_of(self.work)), ("start", "work"))
        facts = "\n".join(outcome.run_facts(self.front))
        for expected in ("program: Ridgelauncher 0.2.1", 'start arguments: 0x00000003 0x48410002 "" "" 0:3:1:0:0x19:2',
                         "started by the car's interface, as start number 1 on this stick (0 earlier without work, 0 with; 2 pieces of work allowed)",
                         "it started a second copy of itself to do the work (process 0a00002c)", "the second copy was seen after 32 ms",
                         "this folder is of a start that did no work itself"):
            self.assertIn(expected, facts)
        self.assertNotIn("no line saying that the work ended", facts)       # it had no work to end
        self.assertNotIn("last line of the log", facts)                     # it left by itself, and said so

    def test_a_piece_of_work_that_ran_to_its_end(self):
        self.finish()
        facts = "\n".join(outcome.run_facts(self.work))
        for expected in ("this is the second copy", "self-check: 49000000 rounds, 0 wrong", "work ended as done: 19 written, 12 failed",
                         'ended.txt says "done": it ran to its end',
                         "about ourselves: 69632 bytes by our own header, 131072 by the system's answers: its answers about how far a program reaches are not used",
                         "memory images: 1 read, 6 pages of 8; for each, the number of pages in use was the same before and after",
                         "the map: 2 programs asked about, 20086 answers, 3 pages in use with a mark, 16 pages that are views of files; "
                         "not to the end for: servicesd.exe",
                         "the window questions ran to their end: 2 top-level windows, 5 in all",
                         "last sign of life in the log: alive: 10 s, 7 written, 3 failed, 186 kB"):
            self.assertIn(expected, facts)
        self.assertNotIn("CHANGED", facts)
        self.assertNotIn("DID NOT", facts)

    def test_work_that_was_cut_short_is_said_with_where_it_stood(self):
        self.finish(word="", log=WORK_LOG + "    62.000  copy: windows\r\n"
                    "    62.000  windows: everything else is written; from here on the window system is asked, and only asked\r\n"
                    "    62.001  windows: asking which window is in front\r\n")
        facts = "\n".join(outcome.run_facts(self.work))
        for expected in ("WORK BEGAN HERE AND DID NOT REACH AN END", "the log has no line saying that the work ended",
                         "THE WINDOW QUESTIONS DID NOT FINISH. The last line about them: windows: asking which window is in front",
                         "last line of the log: 62.001  windows: asking which window is in front"):
            self.assertIn(expected, facts)

    def test_the_other_endings_and_what_went_wrong_on_the_way(self):
        self.finish(word="left behind", log=WORK_LOG.replace("6 in use before and 6 after", "6 in use before and 9 after")
                    + "    70.000  copy: the proof read through QtArbiter.exe did not match: nothing is read from it\r\n"
                    "   400.000  the work has shown no sign of life for 300000 ms; asking it to stop\r\n"
                    "   430.000  the work did not stop within 30000 ms of being asked; leaving without it\r\n"
                    "   430.001  leaving: the work is in state 1 after 430 s\r\n")
        facts = "\n".join(outcome.run_facts(self.work))
        for expected in ('ended.txt says "left behind": the work never came back from a call into the system',
                         "THE WORK DID NOT STOP within 30000 ms of being asked",
                         "CHANGED BY READING?  GraphicsLib.dll: 6 of its 8 pages were in use before it was read and 9 after",
                         "PROOF READ FAILED through QtArbiter.exe", "the work showed no sign of life for 300 s"):
            self.assertIn(expected, facts)
        second = self.out / "20261226-103000"
        second.mkdir()
        (second / "ridge.log").write_text(FRONT_LOG.replace("0 earlier starts without work and 0 with", "1 earlier starts without work and 1 with")
                                          .replace("     0.015  started a second copy of this program to do the work: process 0a00002c\r\n"
                                                   "     0.047  the second copy is there after 32 ms\r\n"
                                                   "     2.060  leaving the work to it; leaving, code 0\r\n",
                                                   "     0.001  the work is done and on this stick: nothing is started\r\n"
                                                   "    20.001  leaving, code 0\r\n"), encoding="utf-8")
        facts = "\n".join(outcome.run_facts(second))
        self.assertIn("as start number 3 on this stick", facts)
        self.assertIn("the work was done and on the stick, so this start did nothing", facts)

    def test_every_start_on_the_stick_in_order(self):
        self.finish()
        (self.stick / "RIDGE" / "again.txt").write_bytes(b"2\r\n")
        for place in (self.stick, self.stick / "RIDGE", self.out):
            found = runs.read(place)
            self.assertEqual([(r.folder.name, r.kind, r.ended) for r in found],
                             [("20261226-101500", "start", None), ("20261226-101500-2", "work", "done")])
        self.assertEqual((runs.allowed(self.stick), runs.allowed(self.out)), (2, 2))
        text = "\n".join(runs.describe(runs.read(self.stick), runs.allowed(self.stick)))
        for expected in ("20261226-101500   a start that did no work itself", "20261226-101500-2   a piece of work that ended by itself: done",
                         "In all: 2 starts, 1 of them with work; the stick allows 2.",
                         "The last piece of work, 20261226-101500-2: ended by itself, done.",
                         "A whole run is on the stick: 20261226-101500-2."):
            self.assertIn(expected, text)
        self.assertNotIn("TOOK THE WORK ON AND LEFT NO PIECE OF WORK", text)
        cut = self.out / "20261226-110000"                       # a start that took the work on, and then nothing
        cut.mkdir()
        (cut / "ridge.log").write_text(FRONT_LOG.split("     0.015")[0] + "     0.010  starting a second copy of this program\r\n", encoding="utf-8")
        (cut / "handing.txt").write_bytes(b"took the work on\r\n")
        text = "\n".join(runs.describe(runs.read(self.stick)))
        self.assertIn("1 START(S) TOOK THE WORK ON AND LEFT NO PIECE OF WORK", text)
        self.assertIn("this start took the work on (handing.txt)", text)
        self.assertIn("last line of the log: 0.010  starting a second copy of this program", text)
        import shutil
        shutil.rmtree(cut)
        (self.work / "ended.txt").unlink()
        text = "\n".join(runs.describe(runs.read(self.stick)))
        self.assertIn("20261226-101500-2   a piece of work that DID NOT REACH AN END", text)
        self.assertIn("No piece of work on the stick ran to its end.", text)
        self.assertEqual(runs.read(self.stick / "RIDGE" / "nothing-here"), [])

    def test_the_command_line_takes_a_start_without_work_and_a_whole_stick(self):
        import contextlib
        import io
        from ridgescan import cli
        self.finish()
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            self.assertEqual(cli.main(["check", str(self.front)]), 0)       # nothing to compare, and no error
            self.assertEqual(cli.main(["runs", str(self.stick)]), 0)
            self.assertEqual(cli.main(["runs", str(self.front)]), 1)        # not a place that holds starts
        self.assertIn("this folder is of a start that did no work itself", said.getvalue())
        self.assertIn("In all: 2 starts, 1 of them with work", said.getvalue())

    def test_the_map_is_checked_by_its_length_and_the_new_results_are_counted(self):
        self.finish()
        image = os.urandom(8192)
        (self.work / "memory").mkdir()
        (self.work / "memory" / "GraphicsLib.dll-0a000011-at-40300000-for-2000.bin").write_bytes(image)
        (self.work / "memory" / "big.dll-0a000011-at-40400000-for-2000.bin").write_bytes(image)
        (self.work / "memory-map.tsv").write_bytes(b"x" * 300)
        crc = zlib.crc32(image) & 0xFFFFFFFF
        (self.work / "files.tsv").write_text(
            "result\tbytes\tcrc32\tattributes\tsource\r\n"
            "have-the-file\t\t\t\tmemory DiPO.exe\r\n"
            "map\t300\t\t\tmemory-map.tsv\r\n"
            "left-alone\t\t\t\tmemory udevice.exe in 0a000013: a host of drivers or services is never read\r\n"
            f"memory\t8192\t{crc:08x}\t0-pages-unreadable\tGraphicsLib.dll in 0a000011 at 40300000 for 2000\r\n"
            f"memory\t8192\t{crc:08x}\t1-pages-unreadable,1-of-them-not-touched,given-up-on-the-way\tbig.dll in 0a000011 at 40400000 for 2000\r\n"
            "left-out-after-a-cut-run\t\t\t\twindows\r\n", encoding="utf-8")
        result = outcome.check(self.work)
        self.assertEqual(result.wrong, [])
        self.assertEqual(sorted(item.result for item in result.good), ["map", "memory", "memory"])
        self.assertEqual(sorted(item.result for item in result.not_copied), ["have-the-file", "left-alone", "left-out-after-a-cut-run"])
        self.assertEqual([why.split(":")[0] for _, why in result.doubtful], ["given up on the way"])
        (self.work / "memory-map.tsv").write_bytes(b"x" * 299)
        self.assertIn("size 299, the unit wrote 300", outcome.check(self.work).wrong[0][1])
        (self.work / "memory-map.tsv").unlink()
        self.assertIn("the map is not on the stick", outcome.check(self.work).wrong[0][1])

    def test_what_the_unit_said_about_the_programs_addresses(self):
        (self.work / "memory-map.tsv").write_text(
            "program\tname\tstart\tset aside at\tbytes\tstate\tprotection\tprotection when set aside\tkind\r\n"
            "00400002\tNK.EXE\t(the system's own program: not asked about)\r\n"
            "0a000011\tHMIManager.exe\t10000\t10000\t20000\t1000\t20\t0\t1000000\r\n"
            "0a000011\tHMIManager.exe\t30000\t10000\t4000\t1000\t4\t0\t1000000\r\n"
            "0a000011\tHMIManager.exe\t34000\t0\t1ffcc000\t10000\t0\t0\t0\r\n"
            "0a000011\tHMIManager.exe\t20000000\t20000000\tf000\t2000\t0\t4\t20000\r\n"
            "0a000011\tHMIManager.exe\t2000f000\t20000000\t1000\t1000\t104\t4\t20000\r\n"
            "0a000011\tHMIManager.exe\t20010000\t20010000\t8000\t1000\t204\t204\t20000\r\n"
            "0a000011\tHMIManager.exe\t50000000\t50000000\t10000\t1000\t2\t2\t40000\r\n"
            "0a000013\tudevice.exe\t(could not be opened)\r\n"
            "0a000014\tsmall.exe\t10000\t10000\t3000\t1000\t20\t0\t1000000\r\n", encoding="utf-8")
        stretches, notes = memmap.read(self.work)
        self.assertEqual(len(stretches), 8)
        self.assertEqual(notes, ["NK.EXE (00400002): the system's own program: not asked about", "udevice.exe (0a000013): could not be opened"])
        self.assertEqual([memmap.would_read(s) for s in stretches], [True, True, False, False, False, False, False, True])
        text = "\n".join(memmap.describe(stretches, notes))
        for expected in ("2 programs answered about, 8 stretches", "read and write, guard", "read and write, not cached", "view of a file",
                         "Of 64 pages in use, the rule for reading (in use, an ordinary kind of access, no mark, not a view of a file) lets 39 be read.",
                         "Stretches in use that carry a mark: 2", "Views of files: 1 stretches, 16 pages",
                         "HMIManager.exe            first in use at 10000, set aside at 10000: 147456 bytes in 2 stretches"):
            self.assertIn(expected, text)
        (self.work / "memory-map.tsv").write_text("program\tname\r\n", encoding="utf-8")
        self.assertIn("The system gave no answer about any program.", "\n".join(memmap.describe(*memmap.read(self.work))))

    def test_the_list_of_all_files_says_what_was_written_when(self):
        from datetime import datetime
        def count(moment: datetime) -> str:
            return f"{int((moment - tree.EPOCH).total_seconds()) * 10_000_000:016x}"
        (self.work / "tree.txt").write_text(
            "attributes\tbytes\tpath\tlast written (the system's count of time, hex)\r\n"
            f"00000010\t0\t\\HDD3\t{count(datetime(2020, 5, 1, 12, 0, 0))}\r\n"
            f"00000020\t1736\t\\HDD3\\Qt\\0x48410002\\app\\ManifestFile.ini\t{count(datetime(2026, 12, 26, 10, 12, 30))}\r\n"
            f"00000020\t77824\t\\HDD3\\Qt\\0x48410002\\app\\Ridge.exe\t{count(datetime(2026, 12, 25, 14, 13, 5))}\r\n"
            "00000010\t0\t\\Network\t0000000000000000\r\n"
            "\t\t(not followed)\r\n"
            "00000020\t12\t\\Windows\\old.txt\r\n", encoding="utf-8")
        entries, notes = tree.read(self.work)
        self.assertEqual([e.path for e in entries], ["\\HDD3", "\\HDD3\\Qt\\0x48410002\\app\\ManifestFile.ini", "\\HDD3\\Qt\\0x48410002\\app\\Ridge.exe",
                                                    "\\Network", "\\Windows\\old.txt"])
        self.assertEqual(notes, ["(not followed)"])
        self.assertEqual([e.path.split("\\")[-1] for e in tree.written_since(entries, datetime(2026, 12, 25))], ["Ridge.exe", "ManifestFile.ini"])
        self.assertEqual(len(tree.written_since(entries, None)), 3)          # the entry without a time and the one with none set are left out
        text = "\n".join(tree.describe(entries, notes, datetime(2026, 12, 26)))
        self.assertIn("2026-12-26 10:12:30        1736  \\HDD3\\Qt\\0x48410002\\app\\ManifestFile.ini", text)
        self.assertNotIn("Ridge.exe", text.split("Entries below each top folder")[0])
        self.assertIn("       3  \\HDD3", text)
        self.assertIn("Where the list says it left something out: 1", text)

    def test_the_summary_reads_the_windows_from_their_own_file(self):
        (self.work / "report.txt").write_text(
            "== system ==\nversion: 7.0 build 2864, platform 3, \"\"\n\n== processes ==\n0a000011    3  10000  HMIManager.exe\n\n"
            "== modules by process ==\nHMIManager.exe (0a000011)\n  40300000 8000 GraphicsLib.dll\n\n"
            "== the display, as the registry has it ==\n[HKEY_LOCAL_MACHINE\\Drivers\\Display\\Main]\n  Name = \"A display\"\n", encoding="utf-8")
        (self.work / "windows.txt").write_text(
            "The screen as the window system gives it: 1 x 1.\nIn front: 1a2b\nTop-level windows from front to back, with up to three levels of windows inside them.\n"
            "Columns: handle, owning program, its thread, shown or hidden, place and size, two style words, owner, class.\n"
            "1a2b  process 0a000011  thread 0a000013  shown   (10,424) 748 x 480  style 90000000 00000000  owner 0  class \"VideoArea\"\n"
            "1a2c  process 0a000011  thread 0a000013  hidden  (0,0) 768 x 1024  style 80000000 00000000  owner 0  class \"HomeScreen\"\n", encoding="utf-8")
        text = "\n".join(outcome.summary(self.work))
        for expected in ("version: 7.0 build 2864", "The screen as the window system gives it: 1 x 1.", "In front: 1a2b", "windows: 2",
                         "top-level, shown: class 'VideoArea' at (10,424) 748 x 480", "the display, as the registry has it:", 'Name = "A display"'):
            self.assertIn(expected, text)

    def test_the_apps_list_of_system_functions_is_read_without_what_only_a_pc_build_has(self):
        from ridgescan import cli
        listing = self.stick / "os_api.inc"
        listing.write_text("API(KERNEL, CreateFileW, HANDLE, (void))\n#if RIDGE_CE\nAPI(KERNEL, CreateProcessW, i32, (void))\n#endif\n"
                           "#if RIDGE_HOSTED\nAPI(KERNEL, ExitProcess, void, (u32 code))\n#endif\n"
                           "#if RIDGE_SCREEN\nAPI(USER, CreateWindowExW, HANDLE, (void))\nAPIN(GDI, text_out, \"ExtTextOutW\", \"ExtTextOutW\", i32, (void))\n#endif\n"
                           "API(USER, EnumWindows, i32, (void))\n", encoding="utf-8")
        self.assertEqual(cli.wanted_names([str(listing)]), ["CreateFileW", "CreateProcessW", "EnumWindows"])


class WhatAStartLeavesBesidesItsLog(unittest.TestCase):
    """Version 0.3 and 0.4: what was brought out of the unit, the attempt to show, and the face."""

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.folder = Path(self.temp.name) / "20261227-140000"
        self.folder.mkdir()

    def log(self, *lines: str) -> None:
        (self.folder / "ridge.log").write_text("".join(f"{i:10.3f}  {line}\r\n" for i, line in enumerate(lines)), encoding="utf-8")

    def test_a_face_that_came_up_whole_is_told_with_what_the_car_said(self):
        (self.folder / "facing.txt").write_text("a face began here\r\n")
        (self.folder / "faced.txt").write_text("the face came up whole\r\n")
        self.log("face: the five libraries are loaded and have the 27 functions",
                 "face: the application object is there",
                 "face: the view is there; its context is there",
                 "face: the view says its state is 1 (ready)",
                 "face: shown; running Qt's event loop until the car ends the app",
                 'face: the QML is heard from: "ready"',
                 "face: the tile will change from 0 to 2; area (0,0) 0 x 0, second point (0,0)",
                 'face: answered "will change" with 1; the car took it',
                 "face: the tile has changed from 0 to 2; area (0,0) 0 x 0, second point (0,0)",
                 'face: answered "has changed" with 1; the car took it',
                 "face: the tile has changed from 2 to 3; area (10,186) 748 x 592, second point (0,0)",
                 'face: answered "has changed" with 0; the car took it',
                 "qt 1: a warning of Qt's own")
        told = runs.extras(self.folder)
        self.assertEqual(told[0], "the program's face was shown here and came up whole")
        self.assertIn("steps reached, of 7: the five libraries are loaded; the application object is there; the view is there; "
                      "the view says its state is 1; shown; running Qt's event loop; the QML is heard from", told)
        self.assertIn("the tile went from unknown to default: area 0 x 0 at (0,0)", told)
        self.assertIn("the tile went from default to maximised: area 748 x 592 at (10,186)", told)
        self.assertIn("3 answers to the car about the tile; the car took every one", told)
        self.assertIn("1 messages of Qt's own in the log; the first: qt 1: a warning of Qt's own", told)

    def test_a_face_that_did_not_come_up_whole_is_told_with_its_last_line(self):
        (self.folder / "facing.txt").write_text("a face began here\r\n")
        self.log("face: the five libraries are loaded and have the 27 functions",
                 "face: creating the application object with the words",
                 "FAULT of kind c0000005 at 4712abcd: the program ends itself here, so that the system does not take the fault")
        told = runs.extras(self.folder)
        self.assertTrue(told[0].startswith("A FACE BEGAN HERE AND LEFT NO WORD THAT IT CAME UP WHOLE; its last line: FAULT of kind c0000005"), told[0])
        self.assertIn("steps reached, of 7: the five libraries are loaded", told)

    def test_words_of_the_picture_that_the_program_did_not_know_are_told_as_that(self):
        """Version 0.4.0 in the car (T-0011): the car's Qt put "[Qt]" in front, and every word was written down as a message of Qt's."""
        (self.folder / "facing.txt").write_text("a face began here\r\n")
        self.log("face: shown; running Qt's event loop until the car ends the app",
                 "qt 0: [Qt]loading platform plugin - allow bypass ",
                 "qt 0: [Qt]RIDGE:ready",
                 "qt 0: [Qt]RIDGE:tick",
                 "qt 0: [Qt]RIDGE:drawn",
                 "qt 1: [Qt]file:///HDD3/Qt/0x48410006/app/main.qml:230:39: TypeError: Result of expression is not an object")
        told = runs.extras(self.folder)
        self.assertIn("THE PICTURE'S WORDS WERE NOT KNOWN FOR WHAT THEY WERE: 3 of them stand in the log as messages of Qt's, each with '[Qt]' "
                      "in front; the program acted on none, so the picture was renewed only when the car changed the tile", told)
        self.assertIn("2 messages of Qt's own in the log; the first: qt 0: [Qt]loading platform plugin - allow bypass", told)

    def test_words_the_program_knew_leave_no_such_line(self):
        (self.folder / "facing.txt").write_text("x")
        (self.folder / "faced.txt").write_text("x")
        self.log('face: the QML is heard from: "ready"', "qt 1: [Qt]a warning that says RIDGE:large somewhere far into its text")
        told = runs.extras(self.folder)
        self.assertFalse([line for line in told if "NOT KNOWN" in line], told)
        self.assertIn("1 messages of Qt's own in the log; the first: qt 1: [Qt]a warning that says RIDGE:large somewhere far into its text", told)

    def test_a_stick_that_went_away_from_under_the_face_is_told_with_what_came_out_later(self):
        (self.folder / "facing.txt").write_text("x")
        (self.folder / "faced.txt").write_text("x")
        self.log("face: shown; running Qt's event loop until the car ends the app", "face: the stick is away; the tile is in state 3")
        later = self.folder.parent / "20261227-141500" / "held" / (self.folder.name + "-face")
        later.mkdir(parents=True)
        (later / "ridge.log").write_text("            (kept in the unit while the run's folder on the stick could not be reached)\r\n"
                                         "    10.000  face: the stick is away; the tile is in state 3\r\n"
                                         "    40.000  face: still here, 30 s after the stick went away; the tile is in state 3\r\n"
                                         "    55.000  face: the tile will change from 3 to 7; area (0,0) 0 x 0, second point (0,0)\r\n"
                                         "    55.100  face: the car ends the app: leaving the event loop\r\n"
                                         "    55.300  leaving, code 0\r\n", encoding="utf-8")
        told = runs.extras(self.folder)
        self.assertIn("the stick went away from under the face 1 time(s); the last word about it: the stick is away", told)
        self.assertIn("what the face wrote while the stick was away was brought out later, in 20261227-141500: 6 lines; the last: leaving, code 0", told)

    def test_the_cars_areas_for_the_three_views_are_told_as_the_car_gave_them(self):
        (self.folder / "facing.txt").write_text("x")
        (self.folder / "faced.txt").write_text("x")
        lines = ["face: asking the car for its areas for the three views of an app"]
        for view, numbers in (("the large tile", "10 186 748 592"), ("the page group view", "0 64 768 848")):
            lines += [f"face: the car's area for {view}, kind of app {kind}: {numbers if kind in (2, 3) else '0 0 0 0'}" for kind in range(5)]
        lines += [f"face: the car's area for the full screen, kind of app {kind}: 0 0 0 0" for kind in range(5)]
        self.log(*lines)
        told = runs.extras(self.folder)
        self.assertIn("the car's area for the large tile, four numbers as the car gives them: kind of app 2: 10 186 748 592; "
                      "kind of app 3: 10 186 748 592", told)
        self.assertIn("the car's area for the page group view, four numbers as the car gives them: kind of app 2: 0 64 768 848; "
                      "kind of app 3: 0 64 768 848", told)
        self.assertIn("the car's area for the full screen, four numbers as the car gives them: four zeros for every kind of app", told)

    def test_the_large_view_is_told_as_held_as_not_held_or_as_never_asked_for(self):
        for name in ("facing.txt", "faced.txt"):
            (self.folder / name).write_text("x")
        self.log("the stick holds RIDGE\\large.txt: the picture may offer the large view")
        self.assertIn("the large view was allowed by the stick and never asked for", runs.extras(self.folder))
        (self.folder / "enlarging.txt").write_text("x")
        self.log("the stick holds RIDGE\\large.txt: the picture may offer the large view",
                 "face: asking the car for the page group view, as the car's own apps do from a button in the large tile",
                 "face: the car took it")
        told = runs.extras(self.folder)
        self.assertIn("THE LARGE VIEW WAS ASKED FOR HERE AND LEFT NO WORD THAT IT HELD; its last line: face: the car took it", told)
        self.assertIn("the car was asked for the page group view 1 time(s) and asked to leave it 0 time(s)", told)
        (self.folder / "enlarged.txt").write_text("x")
        self.log("face: asking the car for the page group view, as the car's own apps do from a button in the large tile",
                 "face: the large view held: it was shown, and left in order",
                 "face: asking the car to leave the page group view",
                 "face: the car asks the app to leave the page group view (the tile is in state 5)",
                 "face: told the car that the page group view is left; the car took it")
        told = runs.extras(self.folder)
        self.assertIn("the large view (the car's page group view) was asked for and held: it was shown, and left in order", told)
        self.assertIn("the car was asked for the page group view 1 time(s) and asked to leave it 1 time(s)", told)
        self.assertIn("the car asked the app to leave the page group view, and the app answered", told)
        self.log("face: the car asks the app to leave the page group view (the tile is in state 5)")
        self.assertIn("THE CAR ASKED THE APP TO LEAVE THE PAGE GROUP VIEW AND THE LOG HAS NO ANSWER", runs.extras(self.folder))

    def test_a_large_view_that_was_not_offered_says_why(self):
        for name in ("facing.txt", "faced.txt"):
            (self.folder / name).write_text("x")
        self.log("the stick holds RIDGE\\large.txt, and an earlier try of the large view on this stick did not hold: it is not offered")
        self.assertIn("the large view was not offered: the stick holds RIDGE\\large.txt, and an earlier try of the large view on this "
                      "stick did not hold: it is not offered", runs.extras(self.folder))

    def test_an_answer_the_car_did_not_take_is_told_loudly(self):
        (self.folder / "facing.txt").write_text("x")
        (self.folder / "faced.txt").write_text("x")
        self.log('face: answered "will change" with 1; the car did not take it', 'face: answered "has changed" with 1; the car took it')
        self.assertIn("2 answers to the car about the tile; THE CAR DID NOT TAKE 1 OF THEM", runs.extras(self.folder))

    PROOF_LINES = ("change: the stick holds RIDGE\\write.txt: lines that change memory are carried out, under their rules",
                   "change: the proof first: a copy of this program is started that holds four numbers and one instruction to be changed",
                   "change: copy-of-this-program (0a52000e) at 963d0: 00001111 became 0000aaaa",
                   "change: copy-of-this-program (0a52000e) at 963d4: 00002222 became 0000bbbb",
                   "change: copy-of-this-program (0a52000e) at 11280: e3050a01 became e30a0502",
                   "change: the copy's page was opened for that write and closed again; the system said yes to telling the processor",
                   "change: the copy ended with code 23, 140 ms after its instruction was written: it saw its numbers change and its instruction change",
                   "change: proven for memory that can be written: yes; for memory that cannot (code): yes")

    def test_a_change_that_was_made_and_put_back_is_summed_up_word_by_word(self):
        self.log(*self.PROOF_LINES,
                 "change: the 6 numbers stand at 2 places in what DiPO.exe holds of its own",
                 "change: DiPO.exe (1523000a) at 839308: 00000086 became 00000087",
                 "change: DiPO.exe (1523000a) at 83930c: 00000056 became 00000057",
                 "change: DiPO.exe (1523000a) at 8393d8: 00000086 became 00000087",
                 "change: DiPO.exe (1523000a) at 8393dc: 00000056 became 00000057",
                 "change: 4 words changed at 2 places in DiPO.exe (1523000a)")
        told = runs.extras(self.folder)
        self.assertEqual(told, [
            "the stick's word for changing memory (RIDGE\\write.txt) was there",
            "the proof of writing, on a copy of the program: proven for memory that can be written: yes; for memory that cannot (code): yes "
            "(the copy ended with code 23, 140 ms after its instruction was written: it saw its numbers change and its instruction change)",
            "4 words were written in DiPO.exe (1523000a); going by this log alone, 0 of them hold at its end what they held at its start, and 4 do not: "
            "839308 00000086 -> 00000087, 83930c 00000056 -> 00000057, 8393d8 00000086 -> 00000087, 8393dc 00000056 -> 00000057",
            "the 6 numbers stand at 2 places in what DiPO.exe holds of its own",
            "4 words changed at 2 places in DiPO.exe (1523000a)"])
        # The same log with the way back in it: every word holds what it held before.
        self.log(*self.PROOF_LINES,
                 "change: DiPO.exe (1523000a) at 839308: 00000086 became 00000087",
                 "change: DiPO.exe (1523000a) at 83930c: 00000056 became 00000057",
                 "change: DiPO.exe (1523000a) at 83930c: 00000057 became 00000056",
                 "change: DiPO.exe (1523000a) at 839308: 00000087 became 00000086",
                 "change: 2 words put back; 0 could not be and are still on record")
        told = runs.extras(self.folder)
        self.assertIn("2 words were written in DiPO.exe (1523000a); going by this log alone, 2 of them hold at its end what they held at its start, and 0 do not", told)
        self.assertIn("2 words put back; 0 could not be and are still on record", told)

    def test_a_change_put_back_during_a_phone_session_is_told_from_the_log_that_was_held(self):
        held = self.folder / "held" / "20261227-183327"
        held.mkdir(parents=True)
        (held / "ridge.log").write_text("\r\n".join(f"     1.000  {line}" for line in (
            "change: DiPO.exe (1523000a) at 83930c: 00000057 became 00000056",
            "change: DiPO.exe (1523000a) at 839308: 00000087 became 00000086",
            "change: 2 words put back; 0 could not be and are still on record")) + "\r\n", encoding="utf-8")
        face = self.folder / "held" / "20261227-183326-face"         # the face's own log is not a log of work
        face.mkdir()
        (face / "ridge.log").write_text("     1.000  change: nothing here\r\n", encoding="utf-8")
        self.log("leaving")
        told = runs.extras(self.folder)
        self.assertIn("in what was held in the unit (20261227-183327): 2 words put back; 0 could not be and are still on record", told)
        self.assertFalse(any("-face" in line for line in told), told)
        self.assertFalse(any("the stick had no word" in line for line in told), told)
        # A log that was held goes on from the log of the work before it, where the stick's word was seen: it does
        # not itself say whether the stick had it, and nothing is concluded from that.
        (held / "ridge.log").write_text("\r\n".join(["     0.194  the stick asks for the copy",
                                                    "            (the lines above are from the start of this run; this file goes on from here)",
                                                    "   121.479  change: 0 words put back; 4 could not be and are still on record"]) + "\r\n", encoding="utf-8")
        told = runs.extras(self.folder)
        self.assertIn("in what was held in the unit (20261227-183327): this log goes on from an earlier one; whether the stick had its word for "
                      "changing memory is said there", told)
        self.assertIn("in what was held in the unit (20261227-183327): NOT EVERYTHING WAS PUT BACK: 0 words put back; 4 could not be and are still on record", told)
        self.assertFalse(any("the stick had no word" in line for line in told), told)

    def test_what_went_wrong_in_a_change_is_told_loudly(self):
        self.log(self.PROOF_LINES[0], self.PROOF_LINES[1])
        self.assertIn("THE PROOF OF WRITING BEGAN HERE AND THE LOG HAS NO WORD ABOUT HOW IT ENDED", runs.extras(self.folder))
        self.log(*self.PROOF_LINES,
                 "change: the 6 numbers stand at 1 places in what DiPO.exe holds of its own; THE SEARCH WAS NOT MADE WHOLE",
                 "change: THE COPY'S PAGE OF 11280 COULD NOT BE CLOSED AGAIN: it was 20 before, and the system says 40 now",
                 "change: THE WORD AT 839308 COULD NOT BE PUT BACK: it holds 00000087 where 00000086 stood; it stays on record",
                 "change: THE RECORD OF CHANGED WORDS IS THERE AND CANNOT BE READ: nothing is changed and nothing is put back by this program; "
                 "a restart of the unit puts back whatever was changed",
                 "change: 1 words put back; 1 could not be and are still on record")
        told = runs.extras(self.folder)
        self.assertIn("SAID LOUDLY: the 6 numbers stand at 1 places in what DiPO.exe holds of its own; THE SEARCH WAS NOT MADE WHOLE", told)
        self.assertIn("SAID LOUDLY: THE COPY'S PAGE OF 11280 COULD NOT BE CLOSED AGAIN: it was 20 before, and the system says 40 now", told)
        self.assertIn("SAID LOUDLY: THE WORD AT 839308 COULD NOT BE PUT BACK: it holds 00000087 where 00000086 stood; it stays on record", told)
        self.assertTrue(any(line.startswith("SAID LOUDLY: THE RECORD OF CHANGED WORDS IS THERE AND CANNOT BE READ") for line in told), told)
        self.assertFalse(any(line.startswith("SAID LOUDLY: proven for") for line in told), told)
        self.assertIn("NOT EVERYTHING WAS PUT BACK: 1 words put back; 1 could not be and are still on record", told)

    def test_a_plan_that_asked_for_a_change_on_a_stick_without_the_word_and_the_copy_that_was_changed(self):
        self.log("change: the stick does not hold RIDGE\\write.txt: nothing is changed")
        self.assertEqual(runs.extras(self.folder), ["the stick had no word for changing memory: no line of a plan could change anything"])
        self.log("this copy was started to be changed on purpose: it holds four numbers at 963cc and one instruction at 11280, and watches them for at most 6000 ms",
                 "it saw its numbers change and its instruction change after 140 ms; it ends with code 23")
        self.assertEqual(runs.extras(self.folder),
                         ["this is the copy that let itself be changed: it saw its numbers change and its instruction change after 140 ms; it ends with code 23"])

    def test_a_proof_of_the_guard_that_held(self):
        (self.folder / "proving.txt").write_text("a made fault began here\r\n")
        (self.folder / "proven.txt").write_text("the guard held\r\n")
        self.log("before the first face with this stick the guard is proven: a copy of this program is started that faults on purpose",
                 "proven: the copy faulted, was told first, and ended itself with code 3; nothing else went down")
        self.assertEqual(runs.extras(self.folder),
                         ["the guard was proven here: a copy of the program faulted on purpose and ended itself"])

    def test_a_proof_that_did_not_come_to_its_end_is_told_loudly_with_the_reason_the_log_gives(self):
        (self.folder / "proving.txt").write_text("a made fault began here\r\n")
        self.log("before the first face with this stick the guard is proven: a copy of this program is started that faults on purpose",
                 "the copy ended with code 5, not with the 3 of a program that ended itself on a fault: the guard is not proven",
                 "no face is shown")
        self.assertEqual(runs.extras(self.folder),
                         ["A PROOF OF THE GUARD BEGAN HERE AND DID NOT COME TO ITS END: the copy ended with code 5, "
                          "not with the 3 of a program that ended itself on a fault: the guard is not proven"])

    def test_a_proof_that_the_unit_went_down_in_has_no_reason_to_give(self):
        (self.folder / "proving.txt").write_text("a made fault began here\r\n")
        self.log("before the first face with this stick the guard is proven: a copy of this program is started that faults on purpose")
        told = runs.extras(self.folder)
        self.assertEqual(len(told), 1)
        self.assertTrue(told[0].startswith("A PROOF OF THE GUARD BEGAN HERE AND DID NOT COME TO ITS END: the log has no word"), told[0])

    def test_the_copy_that_faulted_on_purpose_is_told_from_its_own_folder(self):
        self.log("this copy was started to prove the guard: it now reads memory that is not there, on purpose",
                 "FAULT of kind c0000005 at 00012f40: the program ends itself here, so that the system does not take the fault")
        self.assertEqual(runs.extras(self.folder),
                         ["this is the copy that faulted on purpose; it was told of its fault and wrote: FAULT of kind c0000005 "
                          "at 00012f40: the program ends itself here, so that the system does not take the fault"])
        self.log("this copy was started to prove the guard: it now reads memory that is not there, on purpose")
        self.assertTrue(runs.extras(self.folder)[0].startswith("THIS IS THE COPY THAT FAULTED ON PURPOSE, AND IT WROTE NOTHING AFTER SAYING SO"))
        self.log("this copy was started to prove the guard: it now reads memory that is not there, on purpose",
                 "THE READ DID NOT FAULT: it gave 0")
        self.assertEqual(runs.extras(self.folder), ["THIS IS THE COPY THAT WAS TO FAULT ON PURPOSE, AND ITS READ DID NOT FAULT"])
        self.log("this copy was started to prove the guard, but the system did not take the guard here: no fault is made")
        self.assertEqual(runs.extras(self.folder),
                         ["this is the copy that was to fault on purpose; the system did not take its guard, so it made no fault"])

    def test_a_start_without_a_face_says_nothing_about_one(self):
        self.log("started by the car's interface")
        self.assertEqual(runs.extras(self.folder), [])

    def test_the_attempt_to_show_and_what_was_brought_out(self):
        (self.folder / "showing.txt").write_text("an attempt to show began here\r\n")
        self.assertTrue(runs.extras(self.folder)[0].startswith("AN ATTEMPT TO SHOW BEGAN HERE AND LEFT NO WORD ABOUT ITS END"))
        (self.folder / "shown.txt").write_text("every step was taken\r\n")
        self.assertEqual(runs.extras(self.folder), ["an attempt to show a number on the tile: every step was taken"])
        (self.folder / "held.tsv").write_text("result\tbytes\tcrc32\tfile\nok\t100\t0\ta.bin\nok\t50\t0\tb.bin\nkept\t9\t0\tc.bin\n", encoding="utf-8")
        told = runs.extras(self.folder)
        self.assertIn("brought out of the unit's own storage: 2 files, 150 bytes, below held\\ (held.tsv)", told)
        self.assertIn("NOT BROUGHT OUT: 1 files stayed in the unit; held.tsv says why for each", told)


class WithTheStandin(unittest.TestCase):
    """The program as it runs on a unit, played on the made-up unit of the app's own tests: the app writes, this tool reads."""

    REPO = Path(__file__).resolve().parents[3]
    STANDIN = REPO / "build" / "app" / "standin" / "ridge-standin.exe"

    def test_a_touch_on_the_tile_and_a_second_one_read_from_the_stick(self):
        if not self.STANDIN.exists():
            self.skipTest("the stand-in build of the app is not there: python app/build.py standin")
        import contextlib
        import importlib.util
        import io
        from ridgescan import cli
        spec = importlib.util.spec_from_file_location("ridge_app_test_support", self.REPO / "app" / "tests" / "support.py")
        support = importlib.util.module_from_spec(spec)
        sys.modules[spec.name] = support
        spec.loader.exec_module(support)
        unit = support.Unit()
        self.addCleanup(unit.close)
        core = (0x40000000, 0x20000)
        unit.file("\\SD2\\APL\\DiPO.exe", os.urandom(20000))
        unit.file("\\Windows\\layoutCreators.dat", b"layout" * 50)
        unit.rom("\\Windows\\HMIManager.exe", 0x20000)
        unit.program(0x00400002, "NK.EXE", flags="closed")
        unit.library(support.OWN_ID, "coredll.dll", *core)
        unit.program(0x0A000011, "HMIManager.exe", readable=[(0x11000, 0x30000)], extent=0x20000)
        unit.library(0x0A000011, "coredll.dll", *core)
        unit.library(0x0A000011, "GraphicsLib.dll", 0x40300000, 0x8000)
        unit.guard(0x0A000011, 0x00200000, 0x00201000)
        unit.program(0x0A000013, "udevice.exe", readable=[(0x10000, 0x18000)], header=0x8000)
        stick = unit.stick(auto=True, again=2)

        code, log, out = unit.start()
        self.assertEqual(code, 0, log[-800:])
        self.assertNotIn("VIOLATION", log)
        self.assertNotIn("HARM", log)
        found = runs.read(stick)
        self.assertEqual([(r.kind, r.ended) for r in found], [("start", None), ("work", "done")])
        text = "\n".join(runs.describe(found, runs.allowed(stick)))
        for expected in ("a start that did no work itself", "started by the car's interface, as start number 1 on this stick",
                         "it started a second copy of itself to do the work", "the second copy was seen after",
                         "a piece of work that ended by itself: done", "this is the second copy", "work ended as done",
                         'ended.txt says "done"', "about ourselves: a page that is in use is called readable by the system, and read back right",
                         "the map: 3 programs asked about", "the window questions ran to their end", "0 WRONG",
                         "In all: 2 starts, 1 of them with work; the stick allows 2.", "A whole run is on the stick"):
            self.assertIn(expected, text)
        for never in ("CHANGED BY READING", "DID NOT", "PROOF READ FAILED", "COULD NOT"):
            self.assertNotIn(never, text)

        front, work = found[0].folder, found[1].folder
        result = outcome.check(work)
        self.assertEqual(result.wrong, [])
        self.assertIn("map", [item.result for item in result.good])
        taken = sorted(item.source.split(" in ")[0] for item in result.good if item.result == "memory")
        self.assertEqual(taken, ["GraphicsLib.dll", "HMIManager.exe", "coredll.dll"])
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(cli.main(["check", str(work)]), 0)
            self.assertEqual(cli.main(["check", str(front)]), 0)
            self.assertEqual(cli.main(["map", str(work)]), 0)
            self.assertEqual(cli.main(["written", str(work)]), 0)
            self.assertEqual(cli.main(["summary", str(work)]), 0)
            self.assertEqual(cli.main(["programs", str(work)]), 0)

        stretches, notes = memmap.read(work)
        self.assertEqual(sorted({s.name for s in stretches}), ["HMIManager.exe", "Ridge.exe", "udevice.exe"])
        self.assertEqual(notes, ["NK.EXE (00400002): the system's own program: not asked about"])
        described = "\n".join(memmap.describe(stretches, notes))
        self.assertIn("Stretches in use that carry a mark: 1", described)
        self.assertIn("read and write, guard", described)

        entries, _ = tree.read(work)
        self.assertIn("\\SD2\\APL\\DiPO.exe", [e.path for e in entries])
        self.assertTrue(next(e for e in entries if e.path == "\\SD2\\APL\\DiPO.exe").written)
        self.assertEqual([e.path for e in entries if not e.written], ["\\Windows\\HMIManager.exe"])   # a name in the system image has no time
        self.assertIn("The screen as the window system gives it: 1 x 1.", "\n".join(outcome.summary(work)))

        # A second touch on the tile: the work is done and on the stick, and nothing is started.
        code, log, out = unit.start()
        self.assertEqual(code, 0, log[-800:])
        found = runs.read(stick)
        self.assertEqual([r.kind for r in found], ["start", "work", "start"])
        self.assertIn("the work was done and on the stick, so this start did nothing", "\n".join(found[2].facts))


class WithTheApp(unittest.TestCase):
    """The app writes, this tool reads: run the PC build of the app and analyse what it produced."""

    APP = Path(__file__).resolve().parents[3] / "build" / "app" / "pc" / "ridge-pc.exe"

    def test_a_copy_made_by_the_app_checks_out_and_its_sites_are_found(self):
        if not self.APP.exists():
            self.skipTest("the PC build of the app is not there: python app/build.py pc")
        import re
        import shutil
        import subprocess
        from ridgescan import cli
        base = Path(tempfile.mkdtemp(prefix="ridgescan-app-"))
        try:
            unit, stick = base / "unit", base / "stick"
            (unit / "APL").mkdir(parents=True)
            (unit / "Windows").mkdir()
            (stick / "RIDGE").mkdir(parents=True)
            nop = 0xE1A00000
            (unit / "APL" / "DiPO.exe").write_bytes(a32(*[nop] * 30, arm.a32_encode("mov", 3, 480), nop,
                                                        arm.a32_encode("mov", 2, 424), *[nop] * 30))
            (unit / "APL" / "DipoClient.dll").write_bytes(a32(arm.a32_encode("mov", 3, 0x70000), nop,
                                                              arm.a32_encode("orr", 8, 0x800, rn=3), 0x70818))
            (unit / "Windows" / "layoutCreators.dat").write_bytes(struct.pack("<HHHH", 480, 748, 592, 768) * 3)
            (stick / "RIDGE" / "plan.txt").write_text(f"file {unit}\\APL\\DiPO.exe\ntree {unit}\\APL\ntree {unit}\\Windows\n"
                                                      "memory ridge-pc.exe\n", encoding="utf-8")
            done = subprocess.run([str(self.APP), "--job", "copy", "--stick", str(stick)], capture_output=True, timeout=120)
            self.assertEqual(done.returncode, 0, done.stdout[-600:])
            out = Path(re.findall(r"output folder (.+?)\r?\n", done.stdout.decode("utf-8", "replace"))[-1])

            result = outcome.check(out)
            self.assertEqual(result.wrong, [])
            self.assertEqual(len(result.good), 4)             # three files and one memory image; the file listed twice counts once
            self.assertEqual(cli.main(["check", str(out)]), 0)

            found = {s.key: [sites.look(s, p.read_bytes()).found for p in cli.candidates(out, s.program)] for s in sites.SITES}
            self.assertEqual(found["phone-start-area"], [True])
            self.assertEqual(found["client-buffer"], [True])
            self.assertEqual(found["layout-records"], [True])
            self.assertEqual(found["phone-touch-area"], [False])
            self.assertEqual(found["window-call"], [])          # that program was not copied
            self.assertEqual(cli.main(["sites", str(out)]), 1)  # so the run says something is missing
            self.assertIn("processes:", "\n".join(outcome.summary(out)))
        finally:
            shutil.rmtree(base, ignore_errors=True)


if __name__ == "__main__":
    unittest.main()
