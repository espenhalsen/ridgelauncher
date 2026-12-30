# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""What goes wrong on a unit, made to go wrong on a made-up one.

One case for each defect that the examination of 2026-12-25 showed and that was then put right:
six testers ran the unit's own branches of the program against made-up units, six more tried to
refute what they reported. Every case here failed before its fix. The made-up unit and its
faults are described at the top of tests/standin.c.

    python -m unittest discover -s app/tests -v
"""
from __future__ import annotations

import os
import re
import shutil
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent))

import support  # noqa: E402
from test_standin import DONE, FAILED, STOPPED, Standin  # noqa: E402

A, B = 0x0D000001, 0x0D000002


def text_of(path: Path) -> str:
    """A file the program wrote, with its line ends as they are."""
    return path.read_bytes().decode("utf-8")


def folders(root: Path) -> set[str]:
    return {str(p.relative_to(root)) for p in root.rglob("*") if p.is_dir()}


class Files(Standin):
    def test_a_listing_that_breaks_off_is_said_and_counted(self):
        for i in range(10):
            self.unit.file(f"\\SD\\broken\\f{i}.bin", bytes([i]) * 100)
        self.unit.file("\\SD\\whole\\x.bin", b"x" * 100)
        self.unit.line("listcut \\SD\\broken 3 23")
        self.unit.stick(plan="tree \\SD\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([r[4] for r in rows if r[0] == "list-broken-23"], ["\\SD\\broken"])
        self.assertEqual(sum(1 for r in rows if r[0] == "ok"), 4)
        self.assertRegex(log, r"job: ended in state 2: \d+ written, 1 failed")
        self.assertIn("(the listing of \\SD\\broken broke off here: 23)", text_of(out / "tree.txt"))

    def test_a_folder_that_cannot_be_listed_is_told_from_an_empty_one(self):
        self.unit.file("\\SD\\open\\a.bin", b"a")
        self.unit.file("\\SD\\closed\\b.bin", b"b")
        self.unit.dir("\\SD\\empty")
        self.unit.line("listfail \\SD\\closed 5")
        self.unit.stick(plan="tree \\SD\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        tree = text_of(out / "tree.txt").splitlines()
        closed = next(i for i, line in enumerate(tree) if line.split("\t")[2:3] == ["\\SD\\closed"])     # attributes, bytes, path, time
        empty = next(i for i, line in enumerate(tree) if line.split("\t")[2:3] == ["\\SD\\empty"])
        self.assertIn("(could not be listed: 5)", tree[closed + 1])
        self.assertNotIn("could not", tree[empty + 1] if empty + 1 < len(tree) else "")
        self.assertIn("cannot-list-5", [r[0] for r in support.rows(out)])

    def test_a_name_in_the_system_image_needs_no_room_on_the_stick(self):
        self.unit.file("\\Windows\\small.bin", os.urandom(1000))
        for i in range(5):
            self.unit.rom(f"\\Windows\\big{i}.dll", 0x600000)
        self.unit.stick(plan="tree \\Windows\n", free=16 * 1024 * 1024 + 2_000_000)
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual(sorted(r[0] for r in rows), ["in-system-image-5"] * 5 + ["ok"])
        self.assertNotIn("fikk ikke plass", log)
        self.assertRegex(log, r"job: ended in state 2: \d+ written, 0 failed")

    def test_a_pattern_in_a_plan_line_is_refused_and_not_called_copied(self):
        for name in "abc":
            self.unit.file(f"\\SD\\w\\{name}.bin", name.encode() * 5)
        self.unit.stick(plan="file \\SD\\w\\a.bin\nfile \\SD\\w\\*.bin\ntree \\SD\\w\\?.bin\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in self.check_copies(out)], ["ok", "pattern-not-supported", "pattern-not-supported"])
        self.assertRegex(log, r"job: ended in state 2: \d+ written, 2 failed")

    def test_a_plan_path_longer_than_any_path_is_refused_whole(self):
        self.unit.file("\\SD\\y.bin", b"y")
        self.unit.stick(plan="file \\SD\\" + "p" * 300 + "\nfile \\SD\\y.bin\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = support.rows(out)
        self.assertEqual([r[0] for r in rows], ["path-too-long", "ok"])
        self.assertTrue(rows[0][4].endswith("p" * 300), rows[0][4][-40:])       # the line as it was written, not a cut one

    def test_other_spellings_of_the_stick_do_not_bring_the_output_into_itself(self):
        self.unit.file("\\SD\\y.bin", b"y")
        stick = self.unit.stick(plan="tree \\UH10\\\\RIDGE\\\nfile \\\\SD\\\\y.bin\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertIn(("ok", "\\SD\\y.bin"), [(r[0], r[4]) for r in rows])
        self.assertIn(("ok", "\\UH10\\RIDGE\\plan.txt"), [(r[0], r[4]) for r in rows])
        self.assertFalse([r[4] for r in rows if out.name in r[4]], "the run copied its own output")
        self.assertFalse((out / "files" / "UH10" / "RIDGE" / "out" / out.name).exists())

    def test_an_empty_file_that_could_not_be_read_is_not_called_copied_the_second_time(self):
        self.unit.file("\\SD\\z\\empty.bin", b"")
        self.unit.file("\\SD\\z\\other.bin", b"other")
        self.unit.line("readfail empty.bin 0 23")
        self.unit.stick(plan="file \\SD\\z\\empty.bin\ntree \\SD\\z\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in support.rows(out) if r[4].endswith("empty.bin")], ["read-error", "read-error"])

    def test_a_file_that_ends_before_its_listed_size_is_noted_in_the_log(self):
        self.unit.file("\\SD\\r\\short.bin", os.urandom(5000))
        self.unit.line("readend short.bin 1000")
        self.unit.stick(plan="tree \\SD\\r\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([(r[0], r[1]) for r in support.rows(out)], [("ok", "1000")])
        self.assertIn("\\SD\\r\\short.bin was listed with 5000 bytes and gave 1000", log)

    def test_the_list_of_all_files_goes_as_deep_as_the_copy_and_says_where_it_stops(self):
        path = "\\SD\\t"
        self.unit.file(path + "\\f00.bin", b"0")
        for level in range(1, 21):
            path += f"\\l{level:02d}"
            self.unit.file(path + f"\\f{level:02d}.bin", bytes([level]))
        self.unit.stick(plan="tree \\SD\\t\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = support.rows(out)
        copied = [r[4] for r in rows if r[0] == "ok"]
        self.assertEqual(len(copied), 17)                                        # sixteen levels below the folder that was named
        self.assertEqual([r[0] for r in rows if r[0] != "ok"], ["too-deep"])
        tree = text_of(out / "tree.txt")
        for source in copied:
            self.assertRegex(tree, "\t" + re.escape(source) + "\t[0-9a-f]{16}\r\n")     # what was copied is in the list of all files, with its time
        self.assertIn("(not followed: too deep)", tree)


class Registry(Standin):
    def report(self) -> str:
        self.unit.stick()
        code, log, out = self.run_unit("--job", "report", state=DONE)
        return text_of(out / "registry.txt")

    def test_values_are_shown_whole(self):
        raw = bytes(range(200))
        both = "first\0second\0".encode("utf-16-le")
        self.unit.line(f"reg HKLM\\Kinds long-raw bin {raw.hex()}")
        self.unit.line(f"reg HKLM\\Kinds two-texts-in-one k1 {both.hex()}")
        self.unit.line("reg HKLM\\Kinds wide sz " + "\u8a9e" * 400)
        self.unit.line("reg HKLM\\Kinds number dword 0000beef")
        text = self.report()
        self.assertIn("  long-raw = (kind 3, 200 bytes) " + " ".join(f"{b:02x}" for b in raw) + "\r\n", text)
        self.assertIn('  two-texts-in-one = "first\\0second"\r\n', text)
        self.assertIn('  wide = "' + "\u8a9e" * 400 + '"\r\n', text)
        self.assertIn("  number = 0000beef\r\n", text)

    def test_a_value_too_long_is_named_with_its_size_whichever_way_the_system_answers(self):
        big = "ab" * 17000
        for shy in (False, True):
            with self.subTest(shy=shy):
                self.unit = support.Unit()
                self.addCleanup(self.unit.close)
                self.unit.line("reg HKLM\\Long before sz small")
                self.unit.line(f"reg HKLM\\Long much-too-long bin {big}")
                self.unit.line("reg HKLM\\Long after sz small-again")
                if shy:
                    self.unit.line("regshy")
                text = self.report()
                self.assertIn('  before = "small"\r\n', text)
                self.assertIn("  much-too-long = (kind 3, 17000 bytes: too long to show)\r\n", text)
                self.assertIn('  after = "small-again"\r\n', text)
                self.assertEqual(text.count("  before = "), 1)

    def test_what_is_left_out_is_said(self):
        key = "HKLM"
        for level in range(1, 16):
            key += f"\\L{level:02d}"
            self.unit.line(f"reg {key} depth dword {level:08x}")
        self.unit.line("key HKLM\\Empty")
        self.unit.line("reg HKLM\\Locked secret sz hidden")
        self.unit.line("reglock HKLM\\Locked 5")
        text = self.report().splitlines()
        self.assertFalse([line for line in text if line.endswith("\\L13]")])       # twelve levels are followed
        deepest = next(i for i, line in enumerate(text) if line.endswith("\\L12]"))
        self.assertIn("  depth = 0000000c", text[deepest + 1])
        self.assertIn("(the keys below this one are not followed: too deep)", text[deepest + 2])
        locked = next(i for i, line in enumerate(text) if line == "[HKEY_LOCAL_MACHINE\\Locked]")
        self.assertEqual(text[locked + 1], "  (could not be opened: 5)")
        empty = next(i for i, line in enumerate(text) if line == "[HKEY_LOCAL_MACHINE\\Empty]")
        self.assertNotIn("could not", text[empty + 1] if empty + 1 < len(text) else "")


class Programs(Standin):
    def two_with_one_library(self, **first):
        self.unit.program(A, "a.exe", readable=[(0x10000, 0x14000)], header=0x4000, **first)
        self.unit.program(B, "b.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        for ident in (A, B):
            self.unit.library(ident, "lib.dll", 0x40100000, 0x4000, readable=None)
        self.unit.line(f"memory {B:x} 40100000 40104000")                       # only b.exe is let read it
        self.unit.spans.setdefault(B, []).append((0x40100000, 0x40104000))

    def test_a_library_the_first_program_cannot_read_is_taken_from_the_next(self):
        for plan, failed in (("loaded all\n", 0), ("memory lib.dll\n", 1)):
            with self.subTest(plan=plan):
                self.unit = support.Unit()
                self.addCleanup(self.unit.close)
                self.two_with_one_library()
                self.unit.stick(plan=plan)
                code, log, out = self.run_unit("--job", "copy", state=DONE)
                rows = self.check_copies(out)
                about = [(r[0], r[4].split(" at ")[0]) for r in rows if "lib.dll" in r[4]]
                self.assertEqual(about, [("not-readable", f"memory lib.dll in {A:08x}"), ("memory", f"lib.dll in {B:08x}")])
                self.assertRegex(log, rf"job: ended in state 2: \d+ written, {failed} failed")   # the count is the failed lines

    def test_a_library_named_with_its_path_is_taken_under_the_last_part_of_the_name(self):
        self.unit.program(A, "a.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(A, "\\Windows\\withpath.dll", 0x40100000, 0x4000)
        self.unit.stick(plan="memory withpath.dll\nloaded all\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([(r[0], r[4]) for r in rows],
                         [("memory", f"withpath.dll in {A:08x} at 40100000 for 4000"),
                          ("memory", f"a.exe in {A:08x} at 10000 for 4000"),
                          ("already-copied", f"memory withpath.dll in {A:08x} at 40100000 for 4000")])
        self.assertRegex(log, r"job: ended in state 2: \d+ written, 0 failed")

    def test_library_names_the_stick_cannot_hold_do_not_end_the_copy(self):
        self.unit.program(A, "a.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        for i, name in enumerate(("a*1.dll", "a?2.dll", "a|3.dll", "a<4.dll", "after.dll")):
            self.unit.library(A, name, 0x40100000 + i * 0x10000, 0x1000)
        self.unit.stick(plan="loaded all\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([r[0] for r in rows], ["memory"] + ["name-refused"] * 4 + ["memory"])
        self.assertNotIn("Kan ikke skrive", log)

    def test_two_libraries_at_one_address_each_get_their_line(self):
        self.unit.program(A, "a.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.program(B, "b.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(A, "first.dll", 0x40100000, 0x4000)
        self.unit.library(B, "second.dll", 0x40100000, 0x4000)
        self.unit.stick(plan="loaded all\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[4].split(" in ")[0] for r in self.check_copies(out) if r[0] == "memory"],
                         ["a.exe", "first.dll", "b.exe", "second.dll"])

    def test_a_program_beyond_the_end_of_the_list_is_not_said_to_be_not_running(self):
        for i in range(170):
            self.unit.program(0x0E000000 + i, f"p{i}.exe", readable=[(0x10000, 0x11000)], header=0x1000)
        self.unit.file("\\Windows\\x", b"x")
        self.unit.stick(plan="memory p169.exe\nrange p169.exe 10000 11000\nloaded p169.exe\nmemory p3.exe\nfile \\Windows\\x\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in self.check_copies(out)],
                         ["program-list-full", "not-among-the-listed"] * 3 + ["program-list-full", "memory", "ok"])
        self.assertIn("160 processes (the list is full: more are running)", text_of(out / "report.txt"))

    def test_exactly_as_many_programs_as_the_list_holds_is_not_called_full(self):
        for i in range(159):                       # and this program itself is the 160th
            self.unit.program(0x0E000000 + i, f"p{i}.exe", readable=[(0x10000, 0x11000)], header=0x1000)
        self.unit.stick(plan="memory p158.exe\nmemory nothing.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in self.check_copies(out)], ["memory", "not-loaded"])

    def test_a_program_without_libraries_and_one_without_an_id_each_get_a_true_line(self):
        self.unit.program(A, "alone.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.program(0, "zero.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.program(B, "nolist.exe", readable=[(0x10000, 0x14000)], header=0x4000, flags="nolist")
        self.unit.stick(plan="loaded all\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([(r[0], r[4].split(" in ")[0]) for r in self.check_copies(out)],
                         [("memory", "alone.exe"), ("no-libraries-listed", "loaded alone.exe"), ("no-program-id", "loaded zero.exe"),
                          ("memory", "nolist.exe"), ("cannot-list-libraries", "loaded nolist.exe")])


class TheStick(Standin):
    def small(self):
        self.unit.file("\\Windows\\a.bin", os.urandom(3000))
        self.unit.file("\\Windows\\b.bin", os.urandom(150_000))
        self.unit.file("\\Windows\\c.bin", os.urandom(3000))
        self.unit.program(A, "a.exe", readable=[(0x10000, 0x14000)], header=0x4000)

    def test_one_thing_that_could_not_be_written_whole_is_not_done(self):
        self.small()
        self.unit.stick(plan="tree \\Windows\n")
        self.unit.line("fail b.bin 1")
        code, log, out = self.run_unit("--job", "copy", state=STOPPED)
        self.assertEqual([r[0] for r in self.check_copies(out)], ["ok", "write-error", "ok"])
        self.assertIn("Ikke alt kunne skrives til minnepinnen", log)
        self.assertEqual(code, 3)

    def test_the_log_goes_on_in_a_second_file_when_the_first_stops_taking_lines(self):
        self.small()
        self.unit.stick(plan="tree \\Windows\nmemory a.exe\n")
        self.unit.line("flaky ridge.log 12")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        first = (out / "ridge.log").read_text(encoding="utf-8")
        second = (out / "ridge-2.log").read_text(encoding="utf-8")
        self.assertNotIn("job: ended", first)
        self.assertIn("Ridgelauncher", second)                                   # it begins with how the run started
        self.assertIn("job: the log goes on in this file", second)
        self.assertRegex(second, r"job: ended in state 2: \d+ written, 0 failed")
        self.assertFalse((out / "ridge-3.log").exists())

    def test_a_report_on_a_stick_that_fills_names_the_stick_and_leaves_no_hole(self):
        def busy(unit):
            """Enough running programs and libraries for a report of several blocks."""
            for i in range(120):
                unit.program(0x0E000000 + i, f"program{i:03d}.exe", readable=[(0x10000, 0x11000)], header=0x1000)
                for k in range(3):
                    unit.library(0x0E000000 + i, f"library-{k}-of-program{i:03d}.dll", 0x40000000 + (i * 4 + k) * 0x10000, 0x1000)

        whole_unit = support.Unit()
        self.addCleanup(whole_unit.close)
        busy(whole_unit)
        whole_unit.stick()
        _, _, whole_out = whole_unit.run("--job", "report")
        whole = (whole_out / "report.txt").read_bytes()
        self.assertGreater(len(whole), 30000)
        for free in (6000, 8000, 14000, 18000):
            with self.subTest(free=free):
                self.unit = support.Unit()
                self.addCleanup(self.unit.close)
                busy(self.unit)
                self.unit.stick(free=free, total=4_000_000_000)
                code, log, out = self.run_unit("--job", "report", state=STOPPED)
                self.assertIn("Ikke alt kunne skrives til minnepinnen", log)
                self.assertNotIn("Ingenting ble skrevet", log)
                part = (out / "report.txt").read_bytes()
                self.assertLess(len(part), len(whole))
                # A beginning of the file and nothing after it. (The two runs differ in the lines that
                # name their folders and the clock, so the comparison is of the shape: no heading out of order.)
                headings = [line for line in part.decode("utf-8", "replace").splitlines() if line.startswith("== ")]
                self.assertEqual(headings, [line for line in whole.decode("utf-8").splitlines() if line.startswith("== ")][:len(headings)])

    def test_when_the_list_of_copies_cannot_be_started_the_sentence_names_the_stick(self):
        self.small()
        self.unit.stick(plan="tree \\Windows\n")
        self.unit.line("fail files.tsv 0")
        code, log, out = self.run_unit("--job", "copy", state=STOPPED)
        self.assertIn("Kan ikke skrive til minnepinnen lenger", log)
        self.assertNotIn("Kunne ikke starte kopieringen", log)

    def test_a_flush_the_system_refuses_counts_when_the_stick_is_gone(self):
        self.small()
        self.unit.stick(plan="tree \\Windows\n")
        self.unit.line("trace")
        code, log, out = self.unit.run("--job", "copy")
        writes = [int(n) for n in re.findall(r"stand-in: op (\d+) write ", log)]
        self.assertTrue(writes, "the trace of the stand-in gave no numbers")
        self.unit.lines.remove("trace")
        self.unit.line(f"away {max(writes) - 3} 0")
        self.unit.line("cached")
        code, log, out = self.unit.run("--job", "copy")
        self.assertNotIn("VIOLATION", log)
        self.assertNotIn("job: ended in state 2", log)                           # not FERDIG for files that never reached the stick

    def test_nothing_is_made_in_the_unit_before_it_says_there_is_room(self):
        for line in ("mute \\HDD3", "volume \\HDD3 1000000000 0", "volume \\HDD3 1000000000 8388607"):
            with self.subTest(line=line):
                self.unit = support.Unit()
                self.addCleanup(self.unit.close)
                self.unit.line(line)
                before = folders(self.unit.root)
                code, log, out = self.run_unit("--job", "report", state=FAILED)
                self.assertIn("For lite ledig plass i enheten", log)
                self.assertEqual(folders(self.unit.root), before)

    def test_with_exactly_the_room_asked_for_the_report_is_written(self):
        self.unit.line("volume \\HDD3 1000000000 8388608")
        code, log, out = self.run_unit("--job", "report", state=DONE)
        self.assertTrue((out / "report.txt").exists())

    def test_a_ridge_folder_in_the_units_own_storage_is_never_taken_for_a_stick(self):
        self.unit.file("\\Windows\\x", b"x")
        self.unit.dir("\\SD2\\RIDGE")
        before = folders(self.unit.root)
        code, log, out = self.run_unit("--job", "copy", state=FAILED)           # no stick: nothing is made anywhere
        self.assertIn("stick (none)", log)
        self.assertEqual(folders(self.unit.root), before)
        self.unit.stick(plan="file \\Windows\\x\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)             # with one: that is where the copy goes
        self.assertIn("stick \\UH10\r\n", log)
        self.assertFalse(list(self.unit.real("\\SD2\\RIDGE").iterdir()))

    def test_the_built_in_plan_names_only_storage_the_program_knows_as_the_units_own(self):
        import stick as stick_module
        source = (HERE.parent / "src" / "os.c").read_text(encoding="utf-8")
        own = set(re.findall(r'L"\\\\(\w+)"', source.split("static int unit_storage")[1].split("};")[0]))
        named = {line.split(None, 1)[1].lstrip("\\").split("\\")[0] for line in stick_module.built_in_plan()
                 if line.split(None, 1)[0] in ("file", "tree")}
        self.assertIn("HDD4", named)
        self.assertTrue(named)
        self.assertEqual(named - own, set(), "the built-in plan copies from a top folder that could still be taken for a stick")


class TheWindowSystem(Standin):
    """The one time the program went near the unit's display, the unit went down. It now asks the
    window system only questions, and only when everything else is on the stick."""

    def unit_with_windows(self):
        self.unit.file("\\Windows\\x.bin", b"x" * 300)
        self.unit.program(A, "a.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(A, "lib.dll", 0x40100000, 0x2000)
        for i in range(5):
            self.unit.line(f'window {0x1A00 + i:x} {A:x} shown {i} {i} 768 1024 Class{i} "title {i}"')

    def test_a_plan_without_the_windows_line_never_asks_the_window_system_anything(self):
        self.unit_with_windows()
        self.unit.stick(auto=True, plan="file \\Windows\\x.bin\nreport\nlists\nmemory a.exe\nloaded all\n")
        code, log, out = self.unit.start()
        self.assertIn("job: ended in state 2", log)
        self.assertNotIn("VIOLATION", log)
        self.assertNotIn("call into the window system", log)                   # not one, of any kind
        self.assertFalse((out / "windows.txt").exists())

    def test_if_the_unit_goes_down_at_any_question_everything_else_is_already_whole_on_the_stick(self):
        self.unit_with_windows()
        stick = self.unit.stick(auto=True)
        code, log, whole = self.unit.start()
        self.assertIn("job: ended in state 2", log)
        calls = int(re.search(r"windows: done, 5 top-level", log) is not None) and log.count("windows: window ")
        self.assertEqual(calls, 5)
        # The list of all files gives every entry's time of last writing. For a folder the PC's file
        # system keeps that time in the list of the folder above it and brings it up to date when it
        # sees fit, so two listings of an untouched folder, minutes apart, can differ in it (seen on
        # 2026-12-27: seven failures in a row here, all in the time of one top folder). What must not
        # differ is everything else, so a folder's time is taken out before the lists are compared.
        def settled(name: str, data: bytes) -> bytes:
            if name != "tree.txt":
                return data
            return re.sub(rb"(?m)^([0-9a-f]{6}[13579bdf][0-9a-f]\t[^\t\r\n]*\t[^\t\r\n]*\t)[0-9a-f]+", rb"\1(time)", data)

        expected = {name: settled(name, (whole / name).read_bytes()) for name in ("files.tsv", "registry.txt", "tree.txt")}
        whole_rows = [r[0] for r in support.rows(whole)]
        steps = {1: "windows: asking for the screen's numbers", 10: "windows: asking for the two descriptions of the platform",
                 12: "windows: asking which window is in front", 13: "windows: listing", 14: "windows: window 1 of 5",
                 21: "windows: window 1 of 5", 22: "windows: window 2 of 5"}                 # eight questions a window
        for at, last_line in steps.items():
            with self.subTest(at=at):
                self.unit.lines = [line for line in self.unit.lines if not line.startswith("down ")] + [f"down {at}"]
                shutil.rmtree(stick / "RIDGE" / "out")                   # a stick that no work has been done with
                code, log, out = self.unit.start()
                self.assertIn(f"the unit goes down at call {at} into the window system", log)
                self.assertNotIn("VIOLATION", log)
                self.assertNotIn("job: ended", log)                           # it never got that far
                for name, data in expected.items():                           # and nothing that came before is short of a byte
                    self.assertEqual(settled(name, (out / name).read_bytes()), data, name)
                self.assertGreater((out / "report.txt").stat().st_size, 1000)
                self.assertEqual([r[0] for r in self.check_copies(out)], whole_rows)
                self.assertFalse((out / "ended.txt").exists())                # it began, and it did not reach an end
                self.assertIn("the second copy is gone again without having reached an end: nothing more is started on this touch", log)
                on_stick = (out / "ridge.log").read_text(encoding="utf-8").rstrip().splitlines()
                self.assertIn(last_line, on_stick[-1])                         # the stick says which question it was

    def test_more_windows_than_the_list_holds(self):
        self.unit.program(A, "a.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        for i in range(30):
            self.unit.line(f'window {0x2000 + i:x} {A:x} hidden 0 0 1 1 Many "t"')
        self.unit.stick(plan="windows\n", auto=True)
        code, log, out = self.unit.start()
        self.assertNotIn("VIOLATION", log)
        self.assertIn("windows: the list function returned 1 after 30 calls of our callback", log)
        self.assertEqual((out / "windows.txt").read_text(encoding="utf-8").count('class "Many"'), 30)


class WorkThatHangs(Standin):
    """A call into the system that never comes back. The program asks the work to stop, and when
    that is not heard either, it leaves without it: nobody can close a program that has no screen."""

    def test_the_program_gives_the_work_up_and_leaves_and_does_not_keep_later_starts_out(self):
        self.unit.file("\\Windows\\stuck.bin", b"never read")
        self.unit.line("hang stuck.bin")
        self.unit.stick(auto=True, plan="file \\Windows\\stuck.bin\nmap\nwindows\n", again=2)
        code, log, out = self.unit.start("--hung-ms", "4000", "--beat-ms", "1000", timeout=120)
        self.assertNotIn("VIOLATION", log, log)
        self.assertIn("the work has shown no sign of life for 4000 ms; asking it to stop", log)
        self.assertIn("the work did not stop within 30000 ms of being asked; leaving without it", log)
        self.assertIn("leaving: the work is in state 1", log)                        # still "running": it never came back
        on_stick = (out / "ridge.log").read_text(encoding="utf-8")
        self.assertIn("asking it to stop", on_stick)
        self.assertIn("leaving without it", on_stick)
        self.assertLessEqual(on_stick.count("alive: "), 2)                           # no such line while the work shows no sign of life:
        # the thread that keeps time does not write to the stick that may be what the work is stuck on
        self.assertEqual((out / "ended.txt").read_bytes(), b"left behind\r\n")
        # Its mark is gone with it: a later touch on the tile starts the work again, since this stick
        # allows two tries. The first did not reach its end, so the second keeps to files.
        self.unit.lines.remove("hang stuck.bin")
        code, log, out = self.unit.start()
        self.assertIn("this is the second copy", log)
        self.assertIn("did not reach its end: this one asks nothing about other programs or about windows", log)
        self.assertEqual([r[0] for r in support.rows(out)], ["ok", "left-out-after-a-cut-run", "left-out-after-a-cut-run"])
        self.assertIn("(left out: the piece of work before this one on the stick was cut short)", text_of(out / "report.txt"))
        self.assertNotIn("the first call into the window system", log)
        self.assertIn("job: ended in state 2", log)
        # And a third touch starts nothing: the second try ran to its end, so the work is done.
        code, log, out = self.unit.start()
        self.assertEqual(code, 0)
        self.assertIn("the work is done and on this stick: nothing is started", log)
        self.assertNotIn("job:", log)
        self.assertEqual([p.name for p in out.iterdir()], ["ridge.log"])


if __name__ == "__main__":
    unittest.main()
