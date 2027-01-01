# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The unit's own branches of Ridgelauncher, run on the PC against a made-up unit.

The program for the unit does things the PC build never does: it finds the
stick by looking through the top folders, takes programs that are not in their
own list of libraries, meets files that have a name but nothing behind it, and
copies everything that is loaded. A third build (python app/build.py standin)
has the unit's ways and structures but runs here, with tests/standin.c in the
place of the system: files, programs, memory, registry and windows are all
made up by the test.

    python -m unittest discover -s app/tests -v

What this shows: that those branches do what they are meant to do against a
unit that behaves the way our sources say a unit behaves. What it cannot show:
that the real unit behaves that way.

The stand-in also refuses and reports ("VIOLATION") every write outside the
run's output folder on the stick and the program's own data folder, and
reports as "HARM" every read of another program's memory that the made-up
system had not called readable: the guard at the end of a stack, a device's
memory, memory that is not in use. Each test requires that there was neither.

The made-up unit is like the car where the car has been seen: the stick is
\\UH10, the window system's screen is 1 pixel by 1, and a program started from
its tile is handed the words the car handed ours (test T-0006). The program
has no window and no graphics on a unit, and no function to make either.
"""
from __future__ import annotations

import os
import re
import sys
import unittest
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402

DONE, FAILED, STOPPED = 2, 3, 4


class Standin(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not support.STANDIN.exists():
            raise unittest.SkipTest("build first: python app/build.py standin")

    def setUp(self):
        self.unit = support.Unit()
        self.addCleanup(self.unit.close)

    def run_unit(self, *args: str, state: int | None = None, timeout: int = 180):
        code, log, out = self.unit.run(*args, timeout=timeout)
        self.assertNotIn("VIOLATION", log, log)
        self.assertNotIn("HARM", log, log)
        if state is not None:
            self.assertIn(f"job: ended in state {state}", log, log)
        return code, log, out

    def check_copies(self, out: Path) -> list[list[str]]:
        """Every line that says something was copied must be true, byte for byte."""
        rows = support.rows(out)
        for result, size, crc, note, source in rows:
            if result == "ok":
                data = self.unit.real(source).read_bytes()
                copy = (out / "files" / source.lstrip("\\")).read_bytes()
                self.assertEqual(copy, data, source)
                self.assertEqual((int(size), int(crc, 16)), (len(data), zlib.crc32(data)), source)
            elif result.startswith("memory"):
                found = re.fullmatch(r"(.+) in ([0-9a-f]+) at ([0-9a-f]+) for ([0-9a-f]+|end)", source)
                self.assertIsNotNone(found, source)
                name, program, base, length = found.group(1), int(found.group(2), 16), int(found.group(3), 16), found.group(4)
                copy = support.memory_file(out, name, program, base, length).read_bytes()
                if length != "end" and result == "memory":
                    self.assertEqual(len(copy), int(length, 16), source)
                self.assertEqual((int(size), int(crc, 16)), (len(copy), zlib.crc32(copy)), source)
                expected, _ = self.unit.image(program, base, len(copy))
                self.assertEqual(copy, expected, source)
                closed = sum(1 for page in range(0, len(copy), support.PAGE)
                             if not self.unit.can_read(program, base + page, base + page + support.PAGE))
                self.assertEqual(note.split(",")[0], f"{closed}-pages-unreadable", source)
        return rows


def typical(unit: support.Unit) -> None:
    """A unit with a little of everything the built-in plan names, and of what it may meet."""
    unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)) * 3)
    unit.file("\\SD2\\APL\\DiPO.exe", os.urandom(50_001))
    unit.file("\\SD2\\APL\\DipoClient.dll", os.urandom(70_000))
    unit.file("\\SD2\\APL\\Qt5Core.dll", os.urandom(65_536))
    unit.file("\\Windows\\layoutCreators.dat", b"layout" * 100)
    unit.file("\\Windows\\Fonts\\a font.ttf", os.urandom(3_000))
    unit.file("\\Windows\\empty.txt", b"")
    unit.dir("\\Windows\\Nothing in here")
    unit.rom("\\Windows\\coredll.dll", 0x90000)
    unit.rom("\\Windows\\HMIManager.exe", 0x70000)
    unit.rom("\\Windows\\DipoSourceFilter.dll", 0x20000)
    unit.file("\\HDD3\\Qt\\0x00000017\\app\\VolvoID.exe", os.urandom(9_000))
    unit.file("\\HDD3\\Qt\\0x00000017\\app\\ManifestFile.ini", b"[Package]\r\n")

    core = (0x40000000, 0x90000)
    unit.library(support.OWN_ID, "coredll.dll", *core)                 # what this program itself has loaded
    # The kernel: listed, never opened. Its libraries lie where no program can read.
    unit.program(0x00400002, "NK.EXE", flags="closed")
    unit.library(0x00400002, "gwes.dll", 0x80100000, 0x40000, readable=None)
    # A program from a file: its header is in memory and gives its size.
    unit.program(0x0A000010, "DiPO.exe", readable=[(0x10000, 0x50000)], header=0x40000)
    unit.library(0x0A000010, "coredll.dll", *core)
    unit.library(0x0A000010, "DipoClient.dll", 0x40200000, 0x30000)
    # A program inside the system image: no header in memory, but the system says how far it reaches.
    unit.program(0x0A000011, "HMIManager.exe", readable=[(0x11000, 0x80000)], extent=0x70000)
    unit.library(0x0A000011, "coredll.dll", *core)
    unit.library(0x0A000011, "IVIExtension.dll", 0x40300000, 0x12345)                               # not a whole number of pages
    unit.library(0x0A000011, "DipoSourceFilter.dll", 0x40400000, 0x20000, readable=[(0x40401000, 0x40420000)])  # first page closed
    unit.library(0x0A000011, "DTDVideoRenderer.dll", 0x40500000, 0x8000, readable=None)             # not one page can be read
    unit.library(0x0A000011, "Qt5Core.dll", 0x40600000, 0x100000)
    # One the system says nothing about: no header, no extent. Asked for by name it is read until nothing more is there.
    unit.program(0x0A000012, "QtArbiter.exe", readable=[(0x11000, 0x40000)])
    unit.library(0x0A000012, "coredll.dll", *core)
    unit.library(0x0A000012, "Qt5Core.dll", 0x40600000, 0x100000)
    # Two of the same program, as the unit has many of its driver hosts.
    for ident in (0x0A000013, 0x0A000014):
        unit.program(ident, "udevice.exe", readable=[(0x10000, 0x18000)], header=0x8000)
        unit.library(ident, "coredll.dll", *core)
        unit.library(ident, "driver.dll", 0x40800000, 0x6000)
    # A program that ends while it is being read, and another that has the same library.
    unit.program(0x0A000015, "gone.exe", readable=[(0x10000, 0x14000)], header=0x4000, flags="dies 1")
    unit.library(0x0A000015, "only.dll", 0x40900000, 0x5000)
    unit.program(0x0A000016, "stays.exe", readable=[(0x10000, 0x14000)], header=0x4000)
    unit.library(0x0A000016, "only.dll", 0x40900000, 0x5000)
    # One whose list of libraries cannot be had.
    unit.program(0x0A000017, "nolist.exe", readable=[(0x10000, 0x14000)], header=0x4000, flags="nolist")

    unit.line("reg HKLM\\Drivers\\Display\\Main Name sz \"A made-up display\"")
    unit.line("reg HKLM\\Drivers\\Display\\Main Depth dword 10")
    unit.line("reg HKLM\\Init Launch20 multi device.exe|gwes.exe")
    unit.line("reg HKCU\\Software\\Ridge Raw bin 0102ff")
    unit.line("reg HKCR\\.exe Default sz exefile")
    unit.line("window 1A2B 0A000011 shown 10 424 748 480 VideoArea \"the phone picture\"")
    unit.line("window 1A2C 0A000011 hidden 0 0 768 1024 HomeScreen \"\"")


class TheBuiltInPlan(Standin):
    """The whole of what the program does by itself on a unit, from finding the stick to the last sweep."""

    def setUp(self):
        super().setUp()
        typical(self.unit)
        self.stick = self.unit.stick(auto=True)
        self.before = support.tree_state(self.unit.root, skip=self.stick)

    def test_everything_named_and_everything_loaded_is_brought_out_and_nothing_else_is_touched(self):
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(code, 0, log)
        self.assertIn("stick \\UH10", log)
        self.assertTrue(str(out).startswith(str(self.stick / "RIDGE" / "out")), out)
        self.assertEqual(support.tree_state(self.unit.root, skip=self.stick), self.before)     # the unit is as it was
        rows = self.check_copies(out)
        by_source = {}
        for row in rows:
            by_source.setdefault(row[4], []).append(row[0])

        # What the plan names.
        self.assertEqual(by_source["\\SD\\PartNumber\\PartNumber3.bin"], ["ok"])
        self.assertEqual(by_source["\\SD2\\APL\\DiPO.exe"], ["ok", "already-copied"])           # by name, then with its folder
        self.assertEqual(by_source["\\SD2\\APL\\DipoClient.dll"], ["ok", "already-copied"])
        self.assertEqual(by_source["\\Windows\\layoutCreators.dat"], ["ok", "already-copied"])
        self.assertEqual(by_source["\\SD2\\APL\\WatchDog.exe"], ["not-there"])                  # a name that is not there costs one line
        self.assertEqual(by_source["memory DecoderFilterH264.dll"], ["not-loaded"])
        self.assertEqual(by_source["HMIManager.exe in 0a000011 at 10000 for 70000"], ["memory"])  # no header in memory: as far as the system says
        self.assertEqual(by_source["memory QtArbiter.exe in 0a000012 at 10000"], ["size-unknown"])  # no header, no word from the system: not read
        self.assertEqual(by_source["DipoSourceFilter.dll in 0a000011 at 40400000 for 20000"], ["memory"])
        self.assertEqual(by_source["IVIExtension.dll in 0a000011 at 40300000 for 13000"], ["memory"])  # widened to whole pages
        self.assertEqual({r[0] for r in rows if r[4].startswith("memory DTDVideoRenderer.dll in")}, {"not-readable"})
        self.assertFalse(list((out / "memory").glob("DTDVideoRenderer*")))                      # nothing written for it
        # What this program itself has loaded, read through its own handle.
        self.assertEqual(by_source["coredll.dll in 0000f00d at 40000000 for 90000"], ["memory"])
        # Nothing but what was asked for by name is read: no sweep, nothing of the kernel, nothing of a host of drivers.
        self.assertEqual(sorted(r[4].split(" in ")[0] for r in rows if r[0] == "memory"),
                         sorted(["coredll.dll", "IVIExtension.dll", "DipoSourceFilter.dll", "HMIManager.exe"]))
        self.assertNotIn("copy: opening NK.EXE", log)
        self.assertNotIn("copy: loaded all", log)
        # The map: questions only, one program after the other; the kernel is not even asked.
        memory_map = (out / "memory-map.tsv").read_text(encoding="utf-8")
        self.assertIn("00400002\tNK.EXE\t(the system's own program: not asked about)", memory_map)
        self.assertIn("0a000013\tudevice.exe\t10000\t10000\t8000\t1000\t40\t0\t20000", memory_map)         # asked about, never read; answered for as the unit answers
        self.assertIn("0a000011\tHMIManager.exe\t10000\t10000\t1000\t2000\t1\t0\t1000000", memory_map)  # its first page: set aside, and of a program file
        self.assertLess(len(memory_map.splitlines()), 400)                                      # free addresses: one row a stretch
        self.assertEqual(by_source["memory-map.tsv"], ["map"])

        # What it meets in the folders.
        self.assertEqual(by_source["\\Windows\\Nothing in here"], ["empty-folder"])
        self.assertEqual(by_source["\\Windows\\coredll.dll"], ["in-system-image-5"])
        self.assertEqual(by_source["\\Windows\\HMIManager.exe"], ["in-system-image-5"])
        self.assertEqual(by_source["\\Windows\\Fonts\\a font.ttf"], ["ok"])
        self.assertEqual(by_source["\\Windows\\empty.txt"], ["ok"])
        self.assertEqual(by_source["\\HDD3\\Qt\\0x00000017\\app\\VolvoID.exe"], ["ok"])
        self.assertEqual(by_source["\\HDD3\\Qt\\0x48410002\\app"], ["empty-folder", "empty-folder"])   # by name, then with its folder

        # The order of the work: small files by name, what the system says about itself, the folders,
        # the lists, and only then questions about other programs and their memory; the windows last of all.
        steps = ["job: copy started", "copy: using the built-in plan", "copy: tree \\SD\\PartNumber", "copy: file \\SD2\\APL\\DiPO.exe",
                 "copy: tree \\HDD3\\Qt\\0x48410002", "copy: report", "report: report.txt written", "copy: tree \\SD2\\APL",
                 "copy: tree \\HDD3\\Qt\r\n", "copy: tree \\Windows", "copy: lists", "report: registry.txt written", "report: tree.txt written",
                 "copy: map", "copy: map of nolist.exe", "copy: loaded self", "copy: memory GraphicsLib.dll", "copy: memory HMIManager.exe",
                 "copy: windows", "report: windows.txt written", "job: ended in state 2"]
        at = [log.index(step) for step in steps]
        self.assertEqual(at, sorted(at))
        self.assertEqual(log.count("report: report.txt written"), 1)
        self.assertIn("Ferdig.", log)

        # The lists, written the unit's way.
        registry = (out / "registry.txt").read_text(encoding="utf-8")
        for expected in ("[HKEY_LOCAL_MACHINE\\Drivers\\Display\\Main]", 'Name = "A made-up display"', "Depth = 00000010",
                         "Launch20 = [device.exe|gwes.exe]", "[HKEY_CURRENT_USER\\Software\\Ridge]", "01 02 ff",
                         "[HKEY_CLASSES_ROOT\\.exe]"):
            self.assertIn(expected, registry)
        tree = (out / "tree.txt").read_text(encoding="utf-8")
        self.assertIn("00002041\t589824\t\\Windows\\coredll.dll", tree)
        self.assertIn("\\Windows\\Fonts\\a font.ttf", tree)
        self.assertNotIn("\\UH10\\RIDGE", tree)                                             # not its own stick
        report = (out / "report.txt").read_text(encoding="utf-8")
        for expected in ("0a000011    3  10000  HMIManager.exe", "IVIExtension.dll", "NK.EXE (00400002)", "\\UH10",
                         "== the display, as the registry has it ==", "[HKEY_LOCAL_MACHINE\\Drivers\\Display]",
                         'Name = "A made-up display"', "[HKEY_LOCAL_MACHINE\\System\\GDI]\n  (no such key)"):
            self.assertIn(expected, report)
        for never in ("== windows ==", "== drawing ==", "== fonts ==", "screen as", "maker's description"):
            self.assertNotIn(never, report)                              # nothing of a screen, and nothing asked of the window system
        windows = (out / "windows.txt").read_text(encoding="utf-8")
        for expected in ("The screen as the window system gives it: 1 x 1.", "maker's description: tests/standin.c",
                         "In front: 1a2b", "class \"VideoArea\"", "class \"HomeScreen\"", "process 0a000011  thread 0a000013",
                         "Titles are not asked for"):
            self.assertIn(expected, windows)
        # The window system is asked nothing until everything else is written, and then only asked.
        first_ask = log.index("stand-in: the first call into the window system")
        for before in ("report: report.txt written", "report: tree.txt written", "copy: memory HMIManager.exe",
                       "copy: windows", "windows: everything else is written"):
            self.assertLess(log.index(before), first_ask, before)
        self.assertIn("windows: the list function returned 1 after 2 calls of our callback", log)
        self.assertIn("windows: done, 2 top-level, 2 in all", log)

    def test_started_from_its_tile_it_hands_the_work_to_a_second_copy_and_that_one_does_all_of_it(self):
        code, log, out = self.unit.start("--beat-ms", "300")
        self.assertNotIn("VIOLATION", log, log)
        self.assertNotIn("HARM", log, log)
        self.assertEqual(code, 0, log)                                                       # the one the tile started: gone at once
        first, second = self.unit.outs[0], out
        self.assertNotEqual(first, second)
        handed = (first / "ridge.log").read_text(encoding="utf-8")
        for expected in ("Ridgelauncher 1.", "started by the car's interface; this stick holds 0 earlier starts without work and 0 with, and allows 1 with",
                         "starting a second copy of this program", "started a second copy of this program to do the work",
                         "the second copy is there after", "leaving, code 0"):
            self.assertIn(expected, handed)
        self.assertEqual(sorted(p.name for p in first.iterdir()), ["handing.txt", "ridge.log"])   # it took the work on, said so, and did none of it itself
        work = (second / "ridge.log").read_text(encoding="utf-8")
        for expected in ("this is the second copy", "--work", "the stick asks for the copy", "copy: using the built-in plan",
                         "alive: ", "job: ended in state 2", "leaving: the work is in state 2"):
            self.assertIn(expected, work)
        self.check_copies(second)
        for name in ("report.txt", "files.tsv", "registry.txt", "tree.txt", "windows.txt"):
            self.assertTrue((second / name).exists(), name)
        self.assertEqual(support.tree_state(self.unit.root, skip=self.stick), self.before)   # the unit is as it was

    def test_what_the_car_hands_a_program_is_not_taken_for_options(self):
        code, log, out = self.unit.start()
        self.assertIn('0x00000003 0x48410002 "" "" 0:3:1:0:0x19:2', log)
        self.assertIn("job: ended in state 2", log)

    def test_without_a_stick_nothing_is_read_and_nothing_is_written_outside_the_programs_own_folder(self):
        """Until version 0.10: nothing was done and nothing written anywhere. From version 0.10 a start without a stick does
        the work that is built in for it (tests/test_standin_home.py); what stands from the old rule is that it gathers
        nothing, and that nothing outside its own data folder is made, changed or removed."""
        unit = support.Unit()
        self.addCleanup(unit.close)
        typical(unit)
        before = support.tree_state(unit.root)
        code, log, out = unit.start()
        self.assertEqual(code, 0, log)
        self.assertIn("the program is at home", log)
        self.assertNotIn("job: copy", log)
        self.assertNotIn("report:", log)
        after = support.tree_state(unit.root)
        self.assertEqual({name: state for name, state in after.items() if "\\data\\" not in "\\" + name + "\\"}, before)
        made = {p.name for p in unit.root.rglob("*") if p.is_file()} - {Path(name).name for name in before}
        self.assertLessEqual(made, {"home.txt", "home.2.txt", "proving.txt", "proven.txt", "status.txt", "at-home.txt", "ridge.log", "files.tsv",
                                    "ended.txt", "facing.txt", "second.txt", "second.2.txt", "phone.txt", "phone.2.txt"})

    def test_a_stick_that_says_nothing_gets_nothing_but_what_the_unit_held_for_it(self):
        """From version 1.0. Until then every stick with the folder RIDGE and no word for the copy got the report of the unit
        and its lists, which hold the car's own identity (in our car's: its VIN in the registry and in the tree of files),
        and the public install guide tells strangers to make exactly such a stick for their logs and to send on what it
        brings (the first reader of the public pages, 2026-12-31). Now the report is asked for in so many words
        (RIDGE\\unit.txt: the test below), and a stick that says nothing gets no file of that kind at all."""
        unit = support.Unit()
        self.addCleanup(unit.close)
        typical(unit)
        stick = unit.stick(unit=False)
        self.assertEqual(sorted(p.name for p in (stick / "RIDGE").iterdir()), [])        # the folder, and nothing in it
        code, log, _ = unit.start()
        self.assertEqual(code, 0, log)
        self.assertNotIn("VIOLATION", log, log)
        self.assertIn("the stick has neither RIDGE\\auto.txt nor RIDGE\\unit.txt: it asks for nothing but what the unit held for it", log)
        for never in ("job:", "report:", "the stick asks for"):
            self.assertNotIn(never, log)
        written = sorted(p for p in (stick / "RIDGE" / "out").rglob("*") if p.is_file())
        self.assertLessEqual({p.name for p in written}, {"ridge.log", "handing.txt", "work.txt", "ended.txt"})   # the two starts' logs and their words
        # Nothing that was read from the unit lies on the stick: its three small words are the program's own text, and its
        # logs name none of the made-up unit's programs, which a report or a list of windows would. (The first form of this
        # check was handed an empty text in the log's place and looked at nothing: the eighth reader of 2026-12-31, 1.3.)
        for path in written:
            data = path.read_bytes()
            if path.name == "ridge.log":
                for of_the_unit in (b"udevice.exe", b"HMIManager.exe", b"report.txt written", b"tree.txt written", b"registry.txt written"):
                    self.assertNotIn(of_the_unit, data, path)
            else:
                self.assertIn(data, (b"took the work on\r\n", b"started\r\n", b"done\r\n"), path)
        work = [p.parent for p in written if p.name == "work.txt"]
        self.assertEqual(len(work), 1)
        self.assertEqual(sorted(p.name for p in work[0].iterdir()), ["ended.txt", "ridge.log", "work.txt"])
        self.assertEqual((work[0] / "ended.txt").read_bytes(), b"done\r\n")
        # A start after it with the same stick has nothing to do, and still writes no report.
        code, log, _ = unit.start()
        self.assertEqual(code, 0, log)
        self.assertIn("the work is done and on this stick: nothing is started", log)
        self.assertEqual({p.name for p in (stick / "RIDGE" / "out").rglob("*") if p.is_file()} - {"ridge.log", "handing.txt", "work.txt", "ended.txt"}, set())

    def test_without_auto_txt_the_stick_gets_the_report_and_the_lists_and_no_copy(self):
        unit = support.Unit()
        self.addCleanup(unit.close)
        typical(unit)
        unit.stick()
        code, log, out = unit.start()
        self.assertNotIn("VIOLATION", log, log)
        self.assertIn("the stick asks for the report and the lists only: it has RIDGE\\unit.txt and no RIDGE\\auto.txt", log)
        self.assertIn("job: ended in state 2", log)
        self.assertEqual(sorted(p.name for p in out.iterdir()),
                         ["ended.txt", "registry.txt", "report.txt", "ridge.log", "tree.txt", "windows.txt", "work.txt"])
        self.assertEqual((out / "ended.txt").read_bytes(), b"done\r\n")

    def test_work_that_is_done_is_not_done_again_by_itself(self):
        # Whatever starts the program again, with the same stick in: the work is on the stick. That
        # holds whatever number RIDGE\again.txt has: the number is for tries that did not reach their end.
        (self.stick / "RIDGE" / "plan.txt").write_text("file \\SD2\\APL\\DiPO.exe\n", encoding="utf-8")
        code, log, out = self.unit.start()
        self.assertIn("job: ended in state 2", log)
        self.assertEqual((out / "ended.txt").read_bytes(), b"done\r\n")
        for touch in range(3):
            if touch == 2:
                (self.stick / "RIDGE" / "again.txt").write_text("5")
            code, log, again = self.unit.start()
            self.assertEqual(code, 0, log)
            self.assertIn("this stick holds %d earlier starts without work and 1 with, and allows %d with" % (touch + 1, 5 if touch == 2 else 1), log)
            self.assertIn("the work is done and on this stick: nothing is started", log)
            self.assertNotIn("a second copy", log)
            self.assertNotIn("job:", log)
            self.assertEqual([p.name for p in again.iterdir()], ["ridge.log"])
        self.assertEqual(sum((p / "work.txt").exists() for p in (self.stick / "RIDGE" / "out").iterdir()), 1)

    def test_with_the_sticks_word_for_it_work_that_is_done_is_done_anew_as_often_as_the_stick_allows(self):
        # Decision D-104 (version 0.8.3): a stick that stays in the car, and a piece of work, with its phone session, at
        # every drive. RIDGE\anew.txt is the stick's word for it; RIDGE\again.txt says how many pieces of work in all.
        (self.stick / "RIDGE" / "plan.txt").write_text("file \\SD2\\APL\\DiPO.exe\n", encoding="utf-8")
        (self.stick / "RIDGE" / "again.txt").write_text("3")
        (self.stick / "RIDGE" / "anew.txt").write_text("Work that is done may be done anew.\r\n")
        for piece in range(3):
            code, log, out = self.unit.start()
            self.assertEqual(code, 0, log)
            self.assertIn("the stick holds RIDGE\\anew.txt: work that is done may be done anew (this would be piece %d of the 3 the stick allows)"
                          % (piece + 1), log)
            self.assertIn("job: ended in state 2", log)
            self.assertNotIn("did not reach its end", log)            # the piece before was done: this one is a whole one
            self.assertNotIn("nothing is started", log)
        work = [p for p in (self.stick / "RIDGE" / "out").iterdir() if (p / "work.txt").exists()]
        self.assertEqual(len(work), 3)
        self.assertEqual({(p / "ended.txt").read_bytes() for p in work}, {b"done\r\n"})
        code, log, out = self.unit.start()                            # the fourth touch: the stick allowed three
        self.assertIn("the work this stick allows has been done or tried: nothing is started", log)
        self.assertNotIn("job:", log)

    def test_work_that_is_done_anew_has_the_sticks_later_plan_when_there_is_one(self):
        # The first piece of work with a stick reads what the stick's plan.txt says; every piece after one that was done has
        # RIDGE\\later-plan.txt for its plan, when the stick holds it (version 0.8.3: the first drive gathers, the later ones
        # only keep the phone's picture).
        (self.stick / "RIDGE" / "plan.txt").write_text("file \\SD2\\APL\\DiPO.exe\nfile \\SD2\\APL\\DipoClient.dll\n", encoding="utf-8")
        (self.stick / "RIDGE" / "later-plan.txt").write_text("file \\SD2\\APL\\Qt5Core.dll\n", encoding="utf-8")
        (self.stick / "RIDGE" / "again.txt").write_text("3")
        (self.stick / "RIDGE" / "anew.txt").write_text("x")
        copied = []
        for piece in range(3):
            code, log, out = self.unit.start()
            self.assertEqual(code, 0, log)
            self.assertIn("job: ended in state 2", log)
            self.assertEqual("this piece has RIDGE\\later-plan.txt for its plan" in log, piece > 0, log)
            copied.append(sorted(p.name for p in out.rglob("*") if p.is_file() and p.suffix in (".exe", ".dll")))
        self.assertEqual(copied, [["DiPO.exe", "DipoClient.dll"], ["Qt5Core.dll"], ["Qt5Core.dll"]])

    def test_without_a_later_plan_work_that_is_done_anew_has_the_sticks_own_plan(self):
        (self.stick / "RIDGE" / "plan.txt").write_text("file \\SD2\\APL\\DiPO.exe\n", encoding="utf-8")
        (self.stick / "RIDGE" / "again.txt").write_text("2")
        (self.stick / "RIDGE" / "anew.txt").write_text("x")
        for piece in range(2):
            code, log, out = self.unit.start()
            self.assertIn("job: ended in state 2", log)
            self.assertNotIn("later-plan.txt", log)
            self.assertEqual(sorted(p.name for p in out.rglob("*.exe")), ["DiPO.exe"])

    def test_starts_that_took_the_work_on_are_not_starts_that_had_nothing_to_do(self):
        # Every piece of work leaves the folder of the start that took it on, which holds no work itself. Until version
        # 0.8.3 forty such folders were the end of a stick: nothing was started any more.
        (self.stick / "RIDGE" / "plan.txt").write_text("file \\SD2\\APL\\DiPO.exe\n", encoding="utf-8")
        (self.stick / "RIDGE" / "again.txt").write_text("60")
        (self.stick / "RIDGE" / "anew.txt").write_text("x")
        out = self.stick / "RIDGE" / "out"
        for n in range(45):
            for folder, names in ((f"20260101-00{n:02d}00", ("ridge.log", "handing.txt")),
                                  (f"20260101-00{n:02d}01", ("ridge.log", "work.txt", "ended.txt"))):
                (out / folder).mkdir(parents=True)
                for name in names:
                    (out / folder / name).write_text("done\r\n" if name == "ended.txt" else "x")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.assertIn("this stick holds 45 earlier starts without work and 45 with, and allows 60 with", log)
        self.assertIn("job: ended in state 2", log)

    def test_a_piece_of_work_that_ended_without_being_done_may_be_tried_again_as_often_as_the_stick_allows(self):
        # A plan of which nothing exists on this unit ends the work as failed: it reached an end, but it is not done.
        (self.stick / "RIDGE" / "plan.txt").write_text("file \\Windows\\nothing-of-that-name\n", encoding="utf-8")
        (self.stick / "RIDGE" / "again.txt").write_text("2")
        for touch in range(2):
            code, log, out = self.unit.start()
            self.assertIn("job: ended in state 3", log)
            self.assertEqual((out / "ended.txt").read_bytes(), b"failed\r\n")
            self.assertNotIn("did not reach its end", log)                  # it did reach one: the next try is a whole one
        code, log, out = self.unit.start()
        self.assertIn("the work this stick allows has been done or tried: nothing is started", log)
        self.assertNotIn("job:", log)

    def test_whatever_keeps_starting_it_cannot_fill_the_stick_with_folders_and_the_work_is_still_done(self):
        (self.stick / "RIDGE" / "plan.txt").write_text("file \\SD2\\APL\\DiPO.exe\n", encoding="utf-8")
        outs = self.stick / "RIDGE" / "out"
        for i in range(20):                                             # twenty starts that did no work
            (outs / f"20261225-1200{i:02d}").mkdir(parents=True)
            (outs / f"20261225-1200{i:02d}" / "ridge.log").write_text("x")
        code, log, out = self.unit.start()
        self.assertEqual(code, 0, log)
        self.assertEqual(len(list(outs.iterdir())), 22)                 # a start that takes the work on is still written down, and so is the work
        self.assertEqual((out / "ended.txt").read_bytes(), b"done\r\n")
        self.assertIn("this stick holds 20 earlier starts without work and 0 with", log)
        code, log, out = self.unit.start()                              # a start that has nothing to do now leaves nothing at all
        self.assertEqual(code, 0, log)
        self.assertEqual(len(list(outs.iterdir())), 22)
        self.assertNotIn("output folder", log)

    def test_after_forty_starts_without_work_nothing_is_started(self):
        (self.stick / "RIDGE" / "plan.txt").write_text("file \\SD2\\APL\\DiPO.exe\n", encoding="utf-8")
        outs = self.stick / "RIDGE" / "out"
        for i in range(40):
            (outs / f"20261225-12{i:02d}00").mkdir(parents=True)
            (outs / f"20261225-12{i:02d}00" / "ridge.log").write_text("x")
        code, log, out = self.unit.start()
        self.assertEqual(code, 0, log)
        self.assertIsNone(out)
        self.assertNotIn("Ridgelauncher", log)                          # not a word, nothing made, nothing started
        self.assertEqual(len(list(outs.iterdir())), 40)

    def test_if_the_call_that_starts_the_second_copy_never_comes_back_the_first_does_the_work(self):
        # That call has never run on a unit, and is said to wait for ever when a program makes it from
        # its first thread. It is made from a thread of its own, and the first thread goes on by the clock.
        self.unit.line("hangsecond")
        (self.stick / "RIDGE" / "plan.txt").write_text("file \\SD2\\APL\\DiPO.exe\n", encoding="utf-8")
        code, log, out = self.unit.start(timeout=60)
        self.assertEqual(code, 0, log)
        for expected in ("starting a second copy of this program", "the call that starts a second copy has not come back in 5000 ms",
                         "doing the work in the program the interface started", "job: ended in state 2"):
            self.assertIn(expected, log)
        self.assertEqual((out / "ended.txt").read_bytes(), b"done\r\n")
        self.assertTrue((out / "handing.txt").exists() and (out / "work.txt").exists())

    def test_a_start_that_took_the_work_on_and_left_no_work_counts_as_a_try(self):
        # The unit went down in the hand-over, or in the second copy's first moments: the stick shows a
        # start with its word that it took the work on, and no piece of work. That is a try. The next
        # start does not hand over again, does the work itself, and keeps to files; and it is the last.
        (self.stick / "RIDGE" / "plan.txt").write_text("file \\SD2\\APL\\DiPO.exe\nmap\nwindows\nown DiPO.exe\n", encoding="utf-8")
        cut = self.stick / "RIDGE" / "out" / "20261225-120000"
        cut.mkdir(parents=True)
        (cut / "ridge.log").write_text("x")
        (cut / "handing.txt").write_text("took the work on\r\n")
        code, log, out = self.unit.start()                              # one try is what a stick allows without again.txt
        self.assertIn("1 earlier starts took the work on and have no piece of work to show for it", log)
        self.assertIn("the work this stick allows has been done or tried: nothing is started", log)
        self.assertNotIn("job:", log)
        (self.stick / "RIDGE" / "again.txt").write_text("2")
        code, log, out = self.unit.start()
        self.assertNotIn("a second copy", log)                          # no hand-over this time
        self.assertIn("this one does the work itself", log)
        self.assertIn("which ended in its first moments, did not reach its end", log)
        self.assertEqual([r[0] for r in support.rows(out)], ["ok"] + ["left-out-after-a-cut-run"] * 3)
        self.assertIn("(left out: the piece of work before this one on the stick was cut short)", (out / "report.txt").read_text(encoding="utf-8"))
        self.assertNotIn("the first call into the window system", log)
        self.assertEqual(sorted(p.name for p in out.iterdir())[:2], ["ended.txt", "files"])
        self.assertTrue((out / "handing.txt").exists() and (out / "work.txt").exists())
        code, log, out = self.unit.start()
        self.assertIn("the work is done and on this stick: nothing is started", log)

    def test_a_second_touch_on_the_tile_while_the_work_runs_starts_nothing_and_leaves_a_word(self):
        import subprocess
        self.unit.line("hang never.bin")                                                     # the work stays busy for as long as the test needs
        self.unit.file("\\Windows\\never.bin", b"x")
        (self.stick / "RIDGE" / "plan.txt").write_text("file \\SD2\\APL\\DiPO.exe\nfile \\Windows\\never.bin\n", encoding="utf-8")
        (self.unit.folder / "standin.txt").write_text("\n".join(self.unit.lines) + "\n", encoding="utf-8")
        first = subprocess.Popen([str(support.STANDIN), "--unit", str(self.unit.folder), "--hung-ms", "3000",
                                  *support.Unit.AS_THE_CAR_STARTS_IT], stdout=subprocess.PIPE)
        seen = []
        try:
            for raw in first.stdout:
                seen.append(raw.decode("utf-8", "replace"))
                if "copy: file \\Windows\\never.bin" in seen[-1]:
                    break
            folders = sorted(p.name for p in (self.stick / "RIDGE" / "out").iterdir())
            self.assertEqual(len(folders), 2, folders)                                       # the first copy's and the second's
            code, log, _ = self.unit.start()                                                 # the second touch
            self.assertEqual(code, 0, log)
            self.assertIn("a copy of this program is at work: nothing is started", log)
            self.assertIn("leaving, code 0", log)
            after = sorted(p.name for p in (self.stick / "RIDGE" / "out").iterdir())
            self.assertEqual(len(after), 3, after)                                           # every start leaves a folder with its log
            own = next(name for name in after if name not in folders)
            self.assertEqual([p.name for p in (self.stick / "RIDGE" / "out" / own).iterdir()], ["ridge.log"])
        finally:
            rest = first.communicate(timeout=120)[0].decode("utf-8", "replace")             # the work is given up: it never comes back
        whole = "".join(seen) + rest
        self.assertIn("the work has shown no sign of life for 3000 ms; asking it to stop", whole)
        self.assertIn("leaving without it", whole)
        self.assertNotIn("VIOLATION", whole)


class TheStick(Standin):
    def test_it_is_found_whatever_it_is_called_and_never_on_the_programs_own_volume(self):
        typical(self.unit)
        self.unit.dir("\\HDD3\\RIDGE")                       # a folder of that name in the unit's own storage is not a stick
        self.unit.dir("\\SD2\\RIDGE.old")
        before = support.tree_state(self.unit.root)
        code, log, out = self.run_unit("--job", "copy", state=FAILED)
        self.assertEqual(code, 1)
        self.assertIn("stick (none)", log)
        self.assertIn("Minnepinnen er ikke tilkoblet", log)
        self.assertIsNone(out)
        self.assertEqual(support.tree_state(self.unit.root), before)                # not a byte written anywhere
        self.assertFalse(self.unit.real("\\HDD3\\Qt\\0x48410002\\data").exists())

        stick = self.unit.stick(name="Storage Card2", plan="file \\SD2\\APL\\DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("stick \\Storage Card2", log)
        self.assertTrue(str(out).startswith(str(stick)))
        self.assertEqual([r[0] for r in self.check_copies(out)], ["ok"])

    def test_without_one_the_report_goes_to_the_programs_own_folder_only_when_the_unit_says_there_is_room(self):
        typical(self.unit)
        own = self.unit.real("\\HDD3\\Qt\\0x48410002\\data")
        cases = (("mute \\HDD3", FAILED, "For lite ledig plass i enheten", None),
                 ("volume \\HDD3 1000000000 4000000", FAILED, "For lite ledig plass i enheten", None),
                 ("volume \\HDD3 1000000000 20000000", DONE, "lagret i appens egen mappe", "Not written in this run"),
                 ("volume \\HDD3 1000000000 200000000", DONE, "lagret i appens egen mappe", "[HKEY_LOCAL_MACHINE"))
        for line, state, sentence, registry in cases:
            with self.subTest(line):
                self.unit.lines = [l for l in self.unit.lines if not l.startswith(("mute", "volume"))] + [line]
                code, log, out = self.run_unit("--job", "report", state=state)
                self.assertIn(sentence, log)
                if registry is None:
                    self.assertFalse((own / "out" / "latest" / "report.txt").exists())
                    self.assertFalse((own / "out" / "latest" / "ridge.log").exists())
                else:
                    self.assertEqual(out, own / "out" / "latest")
                    self.assertGreater((out / "report.txt").stat().st_size, 1000)
                    self.assertIn(registry, (out / "registry.txt").read_text(encoding="utf-8"))

    def test_a_full_stick_ends_the_copy_as_stopped_with_what_fitted(self):
        # The program keeps 16 MB free. With small files the room that is left sinks until not
        # even a small one fits: that is a full stick, and the copy ends there.
        for i in range(40):
            self.unit.file(f"\\Windows\\small\\f{i:02}.bin", os.urandom(30_000))
        self.unit.stick(plan="tree \\Windows\\small\n", free=16 * 1024 * 1024 + 400_000)
        code, log, out = self.run_unit("--job", "copy", state=STOPPED)
        self.assertEqual(code, 3)
        self.assertIn("Minnepinnen er full", log)
        rows = self.check_copies(out)
        copied = [r for r in rows if r[0] == "ok"]
        self.assertGreater(len(copied), 5)
        self.assertLess(len(copied), 14)
        self.assertEqual(len([r for r in rows if r[0] == "no-room"]), 1)     # the one that did not fit; the rest were not tried
        self.assertFalse((out / "registry.txt").exists())          # nothing more is started on a full stick

    def test_many_things_too_large_are_each_left_out_and_counted(self):
        for i in range(40):
            self.unit.file(f"\\Windows\\big\\f{i:02}.bin", os.urandom(300_000))
        self.unit.stick(plan="tree \\Windows\\big\n", free=16 * 1024 * 1024 + 3_000_000)
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        left = len([r for r in rows if r[0] == "no-room"])
        self.assertEqual(len([r for r in rows if r[0] == "ok"]) + left, 40)
        self.assertGreater(left, 25)
        self.assertIn(f"Ferdig, men {left} ting fikk ikke plass", log)

    def test_one_thing_too_large_is_left_out_and_the_rest_goes_on(self):
        self.unit.file("\\Windows\\huge.bin", os.urandom(6_000_000))
        self.unit.file("\\Windows\\small.bin", os.urandom(1_000))
        self.unit.file("\\Windows\\z-last.bin", os.urandom(2_000))
        self.unit.stick(plan="tree \\Windows\n", free=16 * 1024 * 1024 + 4_000_000)
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual({r[4]: r[0] for r in rows}, {"\\Windows\\huge.bin": "no-room", "\\Windows\\small.bin": "ok",
                                                      "\\Windows\\z-last.bin": "ok"})
        self.assertIn("Ferdig, men 1 ting fikk ikke plass", log)

    def test_a_stick_pulled_out_in_the_middle_ends_the_copy_as_stopped(self):
        for i in range(60):
            self.unit.file(f"\\Windows\\many\\f{i:02}.bin", os.urandom(20_000))
        self.unit.stick(plan="tree \\Windows\\many\n")
        self.unit.line("away 60 0")
        code, log, out = self.run_unit("--job", "copy", state=STOPPED)
        self.assertEqual(code, 3)
        self.assertIn("Kan ikke skrive til minnepinnen lenger", log)
        self.assertNotIn("Ferdig", log)

    def test_when_the_list_cannot_be_written_the_copy_ends_at_once(self):
        for i in range(30):
            self.unit.file(f"\\Windows\\many\\f{i:02}.bin", os.urandom(5_000))
        self.unit.stick(plan="tree \\Windows\\many\n")
        self.unit.line("fail files.tsv 3")
        code, log, out = self.run_unit("--job", "copy", state=STOPPED)
        self.assertIn("Kan ikke skrive til minnepinnen lenger", log)
        self.assertLess(len(list((out / "files" / "Windows" / "many").iterdir())), 8)      # it did not go on copying without its list

    def test_a_stick_taken_out_and_put_back_gets_a_new_folder_with_a_whole_log(self):
        self.unit.file("\\Windows\\a.bin", os.urandom(4_000))
        stick = self.unit.stick(plan="file \\Windows\\a.bin\n")
        self.unit.line("away 7 0")          # gone a few log lines after the start
        self.unit.line("back 1")            # and there again when the work looks for it
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        folders = sorted((stick / "RIDGE" / "out").iterdir())
        self.assertEqual(len(folders), 2, log)
        self.assertEqual(out, folders[1])
        text = (out / "ridge.log").read_text(encoding="utf-8")
        for expected in ("Ridgelauncher 1.", "job: copy asked for", "job: copy started", "job: ended in state 2"):
            self.assertIn(expected, text)
        self.assertEqual([r[0] for r in self.check_copies(out)], ["ok"])


class Memory(Standin):
    def test_a_program_whose_stretch_cannot_be_established_is_not_read_at_all(self):
        # No header in memory, and the system says nothing about how far it reaches. Nothing is
        # ever read "on, until nothing more is there": what lies behind a program is not known.
        self.unit.program(0x0B000001, "quiet.exe", readable=[(0x13000, 0x30000)])          # first three pages closed, no header, no extent
        self.unit.library(0x0B000001, "lib.dll", 0x40100000, 0x4000)
        self.unit.stick(plan="memory quiet.exe\nloaded all\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([(r[0], r[4]) for r in rows],
                         [("size-unknown", "memory quiet.exe in 0b000001 at 10000"),
                          ("size-unknown", "loaded quiet.exe in 0b000001 at 10000"),
                          ("memory", "lib.dll in 0b000001 at 40100000 for 4000")])
        self.assertIn("copy: 1 written whole", log)

    def test_when_the_systems_word_on_extent_is_not_to_be_trusted_a_program_is_its_leading_stretch(self):
        # The system's answer about how far this program itself reaches does not fit its own
        # header, so that answer is not used for others. What is taken of a program without a
        # header is then the pages from its base that are in use and cannot be written, with
        # set-aside pages between them passed over, up to the first page that is free.
        self.unit.line("selfextent 30000")
        self.unit.program(0x0B000009, "rom.exe", readable=[(0x10000, 0x18000), (0x1A000, 0x20000)], extent=0x20000)
        self.unit.stick(plan="memory rom.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([(r[0], r[1], r[3], r[4]) for r in rows],
                         [("memory", str(0x10000), "2-pages-unreadable,2-of-them-not-touched", "rom.exe in 0b000009 at 10000 for 10000")])
        self.assertIn("its answers about how far a program reaches are not used", log)
        self.assertIn("its leading stretch of pages in use that cannot be written: 65536 bytes", log)

    def test_what_this_run_has_copied_as_a_file_is_not_read_out_of_memory(self):
        self.unit.file("\\SD2\\APL\\filed.dll", b"f" * 5000)
        self.unit.program(0x0B000020, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B000020, "filed.dll", 0x40100000, 0x4000)
        self.unit.stick(plan="file \\SD2\\APL\\filed.dll\nmemory FILED.DLL\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in self.check_copies(out)], ["ok", "have-the-file"])
        self.assertNotIn("copy: opening", log)                      # no program was touched for it

    def test_a_handle_that_reads_something_else_than_it_should_is_not_read_through(self):
        # Before anything is read from a program, one page of the system's main library is read
        # through its handle and compared with the same page here.
        self.unit.program(0x0B000021, "odd.exe", readable=[(0x10000, 0x14000)], header=0x4000, flags="noproof")
        self.unit.library(0x0B000021, "lib.dll", 0x40100000, 0x4000)
        self.unit.program(0x0B000022, "sound.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B000022, "lib.dll", 0x40100000, 0x4000)
        self.unit.stick(plan="memory odd.exe\nmemory lib.dll\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([(r[0], r[4]) for r in rows],
                         [("proof-read-failed", "memory odd.exe in 0b000021"), ("proof-read-failed", "memory lib.dll in 0b000021"),
                          ("memory", "lib.dll in 0b000022 at 40100000 for 4000")])      # taken from the next program that has it
        self.assertIn("the proof read through odd.exe did not match", log)

    def test_the_kernel_is_never_opened_and_a_host_of_drivers_never_read_whoever_asks(self):
        self.unit.program(0x00400002, "NK.EXE", base=0x80000000, readable=[(0x80000000, 0x80010000)])
        self.unit.library(0x00400002, "k.coredll.dll", 0x80100000, 0x4000)
        for ident, name in ((0x0B000023, "udevice.exe"), (0x0B000024, "servicesd.exe"), (0x0B000025, "WatchDog.exe")):
            self.unit.program(ident, name, readable=[(0x10000, 0x14000)], header=0x4000)
            self.unit.library(ident, "driver.dll", 0x40100000, 0x4000)
        self.unit.program(0x0B000026, "plain.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B000026, "driver.dll", 0x40100000, 0x4000)
        self.unit.stick(plan="map\nmemory NK.EXE\nmemory udevice.exe\nmemory k.coredll.dll\nmemory driver.dll\nloaded all\nloaded servicesd.exe\n"
                             "range WatchDog.exe 10000 11000\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)          # run_unit fails the test on any VIOLATION or HARM
        rows = self.check_copies(out)
        self.assertEqual(sorted(r[4].split(" at ")[0] for r in rows if r[0] == "memory"), ["driver.dll in 0b000026", "plain.exe in 0b000026"])
        self.assertEqual(sum(r[0] == "left-alone" for r in rows), 2 + 4 + 1 + 1)   # two by name, four in the sweep, one loaded, one range
        self.assertEqual([r[0] for r in rows if "k.coredll.dll" in r[4]], ["not-loaded"])
        self.assertNotIn("copy: opening NK.EXE", log)

    def test_a_library_that_is_not_listed_at_the_start_of_a_page_is_not_read(self):
        # Pages are asked about and read whole. An image said to begin in the middle of one would
        # have its last read run into a page nobody asked about.
        self.unit.program(0x0B00002A, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B00002A, "odd.dll", 0x40100800, 0x4000, readable=[(0x40100000, 0x40106000)])
        self.unit.library(0x0B00002A, "even.dll", 0x40200000, 0x3800)           # a size that is not whole pages is widened
        self.unit.stick(plan="memory odd.dll\nmemory even.dll\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([(r[0], r[4]) for r in rows],
                         [("size-not-believed", "memory odd.dll in 0b00002a at 40100800"), ("memory", "even.dll in 0b00002a at 40200000 for 4000")])

    def test_every_page_is_asked_about_by_itself_whatever_stretch_the_answer_names(self):
        # What the unit puts in the size of its answer is not known. If it names everything that was
        # set aside together, the pages in between that are not in use must still not be touched.
        self.unit.line("lumped")
        self.unit.program(0x0B00002B, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B00002B, "lib.dll", 0x40100000, 0x10000, readable=[(0x40100000, 0x40103000), (0x40106000, 0x40110000)])
        self.unit.unused(0x0B00002B, 0x40103000, 0x40106000)
        self.unit.stick(plan="memory lib.dll\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)      # a touch of a page that is set aside would end the test as HARM
        self.assertEqual([(r[0], r[3]) for r in self.check_copies(out)], [("memory", "3-pages-unreadable,3-of-them-not-touched")])

    def test_answers_that_come_in_a_form_the_program_does_not_know_are_not_gone_by(self):
        # An answer that is there and looks odd means this program reads the unit's answers wrongly.
        # That is not the same as no answer: nothing is read, by trial or otherwise.
        self.unit.line("oddquery")
        self.unit.program(0x0B00002C, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B00002C, "lib.dll", 0x40100000, 0x4000)
        self.unit.file("\\Windows\\x", b"x")
        self.unit.stick(plan="file \\Windows\\x\nmemory lib.dll\nmap\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in support.rows(out)], ["ok", "answers-not-trusted", "map"])
        self.assertIn("answered about in a form this program cannot read", log)
        self.assertIn("an answer about", log)
        self.assertFalse((out / "memory").exists())

    def test_a_library_listed_without_a_size_at_a_place_no_library_can_lie_is_not_even_asked_about(self):
        self.unit.program(0x0B00002D, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B00002D, "far.dll", 0x70000000, 0, readable=[(0x70000000, 0x70004000)])
        self.unit.library(0x0B00002D, "odd.dll", 0x40100800, 0, readable=[(0x40100000, 0x40104000)])
        self.unit.stick(plan="memory far.dll\nmemory odd.dll\nloaded p.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)      # a read above 60000000 would end the test as a VIOLATION
        rows = self.check_copies(out)
        self.assertEqual([r[0] for r in rows if "far.dll" in r[4] or "odd.dll" in r[4]], ["size-not-believed"] * 4)

    def test_a_file_that_came_short_does_not_stand_in_for_the_memory_image(self):
        self.unit.file("\\SD2\\APL\\short.dll", b"s" * 5000)
        self.unit.line("readend short.dll 100")
        self.unit.program(0x0B00002E, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B00002E, "short.dll", 0x40100000, 0x4000)
        self.unit.stick(plan="file \\SD2\\APL\\short.dll\nmemory short.dll\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = support.rows(out)
        self.assertEqual([(r[0], r[1]) for r in rows], [("ok", "100"), ("memory", str(0x4000))])   # the file gave 100 bytes: the image is taken as well

    def test_a_view_of_a_file_inside_an_image_is_not_read(self):
        self.unit.program(0x0B000027, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B000027, "lib.dll", 0x40100000, 0x8000)
        self.unit.line("view b000027 40102000 40104000")
        self.unit.stick(plan="memory lib.dll\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = support.rows(out)
        self.assertEqual([(r[0], r[3]) for r in rows], [("memory", "2-pages-unreadable,2-of-them-not-touched")])
        data = next((out / "memory").iterdir()).read_bytes()
        self.assertEqual(data[0x2000:0x4000], bytes(0x2000))

    def test_when_the_system_answers_nothing_only_libraries_are_read_and_by_trial(self):
        self.unit.line("noquery")
        self.unit.program(0x0B000028, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B000028, "lib.dll", 0x40100000, 0x8000, readable=[(0x40100000, 0x40106000)])
        self.unit.stick(plan="memory lib.dll\nmemory p.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = support.rows(out)
        self.assertEqual([(r[0], r[3]) for r in rows], [("memory", "2-pages-unreadable,by-trial"), ("size-unknown", "")])
        self.assertIn("the system answers no question about memory", log)

    def test_when_this_program_cannot_find_itself_nothing_of_another_program_is_read(self):
        # The system's answers are first tried on this program itself, where the truth is known.
        self.unit.line("noself")
        self.unit.program(0x0B000029, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B000029, "lib.dll", 0x40100000, 0x4000)
        self.unit.stick(plan="memory lib.dll\nloaded all\nfile \\Windows\\x\n")
        self.unit.file("\\Windows\\x", b"x")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in support.rows(out)], ["answers-not-trusted", "answers-not-trusted", "ok"])
        self.assertFalse((out / "memory").exists())

    def test_what_cannot_be_read_at_all_leaves_a_line_and_no_file(self):
        self.unit.program(0x0B000002, "shut.exe", readable=[], extent=0x20000)
        self.unit.library(0x0B000002, "shut.dll", 0x40100000, 0x8000, readable=None)
        self.unit.stick(plan="memory shut.exe\nmemory shut.dll\nfile \\Windows\\x\n")
        self.unit.file("\\Windows\\x", b"x")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([r[0] for r in rows], ["not-readable", "not-readable", "ok"])
        self.assertFalse((out / "memory").exists())

    def test_holes_are_zeros_and_counted_and_a_library_that_is_mostly_holes_does_not_count_as_copied(self):
        self.unit.program(0x0B000003, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0B000003, "holes.dll", 0x40100000, 0x10000, readable=[(0x40101000, 0x40103000), (0x40108000, 0x4010F000)])
        self.unit.library(0x0B000003, "mostly-shut.dll", 0x40200000, 0x10000, readable=[(0x40203000, 0x40204000)])
        self.unit.stick(plan="loaded p.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        notes = {r[4].split(" in ")[0]: r[3] for r in rows if r[0] == "memory"}
        # The made-up system says which pages are not in use, so they are left alone and not even tried.
        self.assertEqual(notes, {"p.exe": "0-pages-unreadable", "holes.dll": "7-pages-unreadable,7-of-them-not-touched",
                                 "mostly-shut.dll": "15-pages-unreadable,15-of-them-not-touched"})
        self.assertIn("copy: 2 written whole", log)                  # the third is on the stick, with its holes, but is not called copied

    def test_a_guess_that_fell_short_says_so(self):
        self.unit.program(0x0B000004, "long.exe", readable=[(0x10000, 0x90000)], header=0x20000)   # its header understates it
        self.unit.stick(plan="memory long.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([(r[0], r[1], r[3]) for r in rows], [("memory", str(0x20000), "0-pages-unreadable,more-follows")])


class WhatAProgramHoldsOfItsOwn(Standin):
    """The plan word "own": what a program may write and shares with no one, outside its libraries."""

    P = 0x0D000001

    def a_program(self, *more: tuple[int, int]) -> None:
        # Its image reaches from 10000 to 30000 and is the system's to give back; the rest is its own.
        self.unit.program(self.P, "p.exe", readable=[(0x11000, 0x30000), *more], extent=0x20000)
        self.unit.library(self.P, "lib.dll", 0x40100000, 0x4000)

    def own_rows(self, out: Path) -> list[tuple[str, str]]:
        return [(r[0], r[4]) for r in self.check_copies(out) if ".own" in r[4] or r[4].startswith("own ")]

    def test_every_stretch_it_may_write_is_taken_and_its_image_and_its_libraries_are_not(self):
        self.a_program((0x40000, 0x43000), (0x50000, 0x51000), (0x60000, 0x62000))
        self.unit.guard(self.P, 0x51000, 0x52000)                       # the guard below a stack: reading it would be HARM
        self.unit.unused(self.P, 0x52000, 0x60000)                      # set aside and not in use: never touched
        self.unit.stick(plan="own p.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.own_rows(out), [("memory", "p.exe.own in 0d000001 at 40000 for 3000"),
                                              ("memory", "p.exe.own in 0d000001 at 50000 for 1000"),
                                              ("memory", "p.exe.own in 0d000001 at 60000 for 2000")])
        self.assertIn("copy: of its own, p.exe gave 3 stretches of 24 kB; 0 were larger than 8 MB and 0 came after the total was reached", log)
        # One folder for the program, and in it names of eight digits and three letters, capitals: names the unit's
        # file system needs no second, numbered name for, of which it has only 999 for names that begin alike (T-0012).
        self.assertEqual([f.name for f in (out / "memory").iterdir()], ["p.exe.own-0d000001"])
        names = sorted(f.name for f in (out / "memory" / "p.exe.own-0d000001").iterdir())
        self.assertEqual(names, ["00040000.BIN", "00050000.BIN", "00060000.BIN"])
        self.assertEqual([f.stat().st_size for f in sorted((out / "memory" / "p.exe.own-0d000001").iterdir())], [0x3000, 0x1000, 0x2000])

    def test_the_name_of_a_stretch_is_its_address_in_eight_digits_with_capitals_for_its_letters(self):
        # A name of eight capitals or digits and three capitals is one the unit's file system stores as it is,
        # with no second, numbered name beside it. Small letters would make it a long name again.
        self.a_program((0xAB000, 0xAD000), (0xFEDC000, 0xFEDD000))
        self.unit.stick(plan="own p.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        names = sorted(f.name for f in (out / "memory" / "p.exe.own-0d000001").iterdir())
        self.assertEqual(names, ["000AB000.BIN", "0FEDC000.BIN"])
        self.check_copies(out)

    def test_a_second_reading_of_the_same_program_in_one_plan_gets_a_name_of_its_own(self):
        self.a_program((0x40000, 0x43000), (0x50000, 0x51000))
        self.unit.stick(plan="own p.exe\nown p.exe\nown p.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.own_rows(out), [("memory", "p.exe.own in 0d000001 at 40000 for 3000"),
                                              ("memory", "p.exe.own in 0d000001 at 50000 for 1000"),
                                              ("memory", "p.exe.own.2 in 0d000001 at 40000 for 3000"),
                                              ("memory", "p.exe.own.2 in 0d000001 at 50000 for 1000"),
                                              ("memory", "p.exe.own.3 in 0d000001 at 40000 for 3000"),
                                              ("memory", "p.exe.own.3 in 0d000001 at 50000 for 1000")])
        # A folder for each reading, and its stretches in it.
        self.assertEqual(sorted(f.name for f in (out / "memory").iterdir()), ["p.exe.own-0d000001", "p.exe.own.2-0d000001", "p.exe.own.3-0d000001"])
        self.assertEqual(len([f for f in (out / "memory").rglob("*") if f.is_file()]), 6)

    def test_a_stretch_the_system_answers_for_in_pieces_is_one_image(self):
        self.a_program((0x100000, 0x140000))                            # the made-up system answers for at most 18000 at a time
        self.unit.stick(plan="own p.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.own_rows(out), [("memory", "p.exe.own in 0d000001 at 100000 for 40000")])

    def test_a_stretch_over_the_limit_is_left_out_and_named_and_so_is_what_comes_after_the_total(self):
        megabyte = 0x100000
        stretches = [(0x200000, 0x200000 + 2 * megabyte)]               # two megabytes: over a limit of one
        stretches += [(0x1000000 + k * 0x200000, 0x1000000 + k * 0x200000 + megabyte) for k in range(9)]   # nine of one megabyte
        self.a_program(*stretches)
        self.unit.stick(plan="own p.exe 1\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.own_rows(out)
        self.assertEqual(rows[0], ("too-large", "p.exe.own in 0d000001 at 200000 for 200000"))
        self.assertEqual([r[0] for r in rows[1:]], ["memory"] * 8 + ["over-the-total"])
        self.assertEqual(rows[-1][1], "p.exe.own in 0d000001 at 2000000 for 100000")
        self.assertEqual(len([f for f in (out / "memory").rglob("*") if f.is_file()]), 8)
        self.assertIn("gave 8 stretches of 8192 kB; 1 were larger than 1 MB and 1 came after the total was reached", log)

    def test_a_program_that_is_never_read_is_left_alone_and_one_that_is_not_running_is_said_so(self):
        self.unit.program(0x0D000002, "udevice.exe", readable=[(0x10000, 0x14000), (0x40000, 0x42000)], header=0x4000)
        self.unit.stick(plan="own udevice.exe\nown nosuch.exe\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.own_rows(out), [("left-alone", "own udevice.exe in 0d000002: this program is never read"),
                                              ("not-running", "own nosuch.exe")])
        self.assertFalse((out / "memory").exists())

    def test_a_program_with_nothing_of_its_own_says_so(self):
        self.a_program()
        self.unit.stick(plan="own p.exe\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.own_rows(out), [("nothing-there", "own p.exe in 0d000001")])

    def test_a_line_that_is_not_understood_is_not_acted_on(self):
        self.a_program((0x40000, 0x41000))
        self.unit.stick(plan="own\nown p.exe 65\nown p.exe 4 more\nown p.exe x\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual([r[0] for r in support.rows(out)], ["unknown-line", "bad-line", "bad-line", "bad-line"])
        self.assertFalse((out / "memory").exists())


class WhatTheTestersFound(Standin):
    """One case for each defect that the testers of 2026-12-25 showed with a made-up unit."""

    def test_a_write_that_fails_once_does_not_leave_a_wrong_file_called_whole(self):
        # Readable, then closed, then readable: the zeros for the closed stretch are written late, and one of those writes fails.
        self.unit.program(0x0C000001, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0C000001, "gap.dll", 0x40100000, 0x30000, readable=[(0x40100000, 0x40108000), (0x40120000, 0x40130000)])
        self.unit.stick(plan="memory gap.dll\n")
        self.unit.line("flaky gap.dll-0c000001-at-40100000-for-30000.bin 3")
        code, log, out = self.run_unit("--job", "copy")
        rows = support.rows(out)
        self.assertEqual([r[0] for r in rows], ["memory-write-error"])
        self.assertIn("job: ended in state 3", log)                 # nothing was copied whole: not done
        self.assertNotIn("Ferdig", log)

    def test_a_program_that_ends_while_it_is_read_is_said_to_have_ended_and_the_next_one_is_tried(self):
        self.unit.program(0x0C000002, "first.exe", readable=[(0x10000, 0x14000)], header=0x4000, flags="ends 6")
        self.unit.library(0x0C000002, "shared.dll", 0x40100000, 0x10000)
        self.unit.program(0x0C000003, "second.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0C000003, "shared.dll", 0x40100000, 0x10000)
        self.unit.stick(plan="memory shared.dll\nloaded all\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = support.rows(out)
        named = [(r[0], r[4].split(" at ")[0]) for r in rows if "shared.dll" in r[4]]
        self.assertEqual(named[:2], [("memory-program-ended", "shared.dll in 0c000002"), ("memory", "shared.dll in 0c000003")])
        whole = out / "memory" / "shared.dll-0c000003-at-40100000-for-10000.bin"
        self.assertEqual(whole.read_bytes(), self.unit.image(0x0C000003, 0x40100000, 0x10000)[0])

    def test_when_nothing_fits_the_sentence_names_the_stick_and_not_the_plan(self):
        self.unit.file("\\Windows\\a.bin", os.urandom(900_000))
        self.unit.file("\\Windows\\b.bin", os.urandom(800_000))
        self.unit.stick(plan="tree \\Windows\n", free=16 * 1024 * 1024 + 500_000)
        code, log, out = self.run_unit("--job", "copy", state=FAILED)
        self.assertIn("Ingenting fikk plass på minnepinnen", log)
        self.assertNotIn("finnes ikke", log)

    def test_a_range_is_read_from_the_first_program_of_that_name_that_can_be_opened(self):
        self.unit.program(0x0C000004, "twin.exe", readable=[(0x10000, 0x13000)], flags="closed")
        self.unit.program(0x0C000005, "twin.exe", readable=[(0x10000, 0x13000)])
        self.unit.stick(plan="range twin.exe 10000 13000\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([(r[0], r[4].split(" at ")[0]) for r in rows],
                         [("cannot-open-process", "memory twin.exe in 0c000004"), ("memory", "twin.exe in 0c000005")])

    def test_a_library_listed_without_a_size_is_not_guessed_at(self):
        # Whether the unit gives a library's size is not known. If it does not, and the library
        # has no header in memory that gives one, nothing of it is read: its end is not known.
        self.unit.program(0x0C000006, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.library(0x0C000006, "nosize.dll", 0x40100000, 0, readable=[(0x40100000, 0x40180000)])
        self.unit.stick(plan="memory nosize.dll\nloaded all\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([(r[0], r[4]) for r in rows],
                         [("size-not-believed", "memory nosize.dll in 0c000006 at 40100000"),
                          ("memory", "p.exe in 0c000006 at 10000 for 4000"),
                          ("size-not-believed", "memory nosize.dll in 0c000006 at 40100000")])
        self.assertEqual([f.name for f in (out / "memory").iterdir()], ["p.exe-0c000006-at-10000-for-4000.bin"])

    def test_a_line_that_is_not_understood_counts_as_failed(self):
        self.unit.file("\\Windows\\x", b"x")
        self.unit.stick(plan="file \\Windows\\x\nfetch \\Windows\\x\nfile\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in support.rows(out)], ["ok", "unknown-line", "unknown-line"])
        self.assertRegex(log, r"job: ended in state 2: \d+ written, 2 failed")

    def test_without_the_list_of_programs_the_lines_say_so(self):
        self.unit.program(0x0C000007, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.file("\\Windows\\x", b"x")
        self.unit.line("noprograms")
        self.unit.stick(plan="memory p.exe\nrange p.exe 10000 11000\nloaded all\nfile \\Windows\\x\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in support.rows(out)], ["no-list-of-programs"] * 3 + ["ok"])

    def test_a_small_program_in_the_system_image_is_taken_by_the_sweep(self):
        self.unit.program(0x0C000008, "small.exe", readable=[(0x11000, 0x15000)], extent=0x5000)     # no header, five pages
        self.unit.library(0x0C000008, "coredll.dll", 0x40000000, 0x3000)
        self.unit.stick(plan="loaded all\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.check_copies(out)
        self.assertEqual([(r[0], r[4]) for r in rows], [("memory", "small.exe in 0c000008 at 10000 for 5000"),
                                                        ("memory", "coredll.dll in 0c000008 at 40000000 for 3000")])

    def test_a_tab_in_a_plan_line_is_a_space(self):
        self.unit.file("\\Windows\\x", b"x")
        self.unit.program(0x0C000009, "p.exe", readable=[(0x10000, 0x14000)], header=0x4000)
        self.unit.stick(plan="file\t\\Windows\\x\nmemory\tp.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in self.check_copies(out)], ["ok", "memory"])

    def test_when_the_system_does_not_say_where_the_program_is_stored_nothing_is_written_in_the_unit(self):
        self.unit.line('self ""')
        before = support.tree_state(self.unit.root)
        code, log, out = self.run_unit("--job", "report", state=FAILED)
        self.assertIn("Kan ikke lagre", log)
        self.assertIsNone(out)
        self.assertEqual(support.tree_state(self.unit.root), before)


class MemoryThatProgramsShare(Standin):
    """"shared PROGRAM FIRST LAST" (version 0.7.0): a piece of the memory the car's programs share with each other,
    read through one program's handle. It lies above where programs and libraries lie, where no other line reads;
    the line reads there and nowhere else, and never where the system says that nothing is in use. The made-up
    unit breaks the run with VIOLATION for a read there that the system's answer did not allow."""

    HMI = 0x0A000011
    AT, END = 0x60510000, 0x60515000

    def a_unit(self, piece: bool = True, silent: bool = False) -> None:
        self.unit.program(self.HMI, "HMIManager.exe", readable=[(0x11000, 0x30000)], extent=0x20000)
        self.unit.library(self.HMI, "coredll.dll", 0x40000000, 0x3000)
        if piece:
            self.unit.mapped(self.HMI, self.AT, self.END, silent=silent)
            self.unit.plant(self.HMI, self.AT + 0x84, 26)              # a number in it, as the car's table has its count of servers

    def test_a_piece_of_shared_memory_is_read_whole_through_the_named_program(self):
        self.a_unit()
        self.unit.stick(plan="shared HMIManager.exe 60510000 60515000\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = support.rows(out)
        self.assertEqual([(r[0], r[3], r[4]) for r in rows], [("memory", "0-pages-unreadable", "HMIManager.exe.shared in 0a000011 at 60510000 for 5000")])
        copy = out / "memory" / "HMIManager.exe.shared-0a000011-at-60510000-for-5000.bin"
        self.assertEqual(copy.read_bytes(), self.unit.image(self.HMI, self.AT, 0x5000)[0])
        self.assertEqual(copy.read_bytes()[0x84:0x88], (26).to_bytes(4, "little"))
        self.assertIn("copy: reading HMIManager.exe.shared in 0a000011: 60510000 for 5000, shared-as-asked", log)
        self.assertNotIn("VIOLATION", log)
        self.assertNotIn("HARM", log)

    def test_every_copy_of_the_same_piece_after_the_first_has_its_number_in_its_name(self):
        # A plan reads the table before a phone session, during it and after: three copies, none passed over as copied already.
        self.a_unit()
        self.unit.stick(plan="shared HMIManager.exe 60510000 60515000\n" * 3)
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[4] for r in support.rows(out)], ["HMIManager.exe.shared in 0a000011 at 60510000 for 5000",
                                                             "HMIManager.exe.shared.2 in 0a000011 at 60510000 for 5000",
                                                             "HMIManager.exe.shared.3 in 0a000011 at 60510000 for 5000"])
        self.assertEqual(sorted(p.name for p in (out / "memory").iterdir()), ["HMIManager.exe.shared-0a000011-at-60510000-for-5000.bin",
                                                                              "HMIManager.exe.shared.2-0a000011-at-60510000-for-5000.bin",
                                                                              "HMIManager.exe.shared.3-0a000011-at-60510000-for-5000.bin"])

    def test_a_range_that_is_not_whole_pages_is_widened_to_them(self):
        self.a_unit()
        self.unit.stick(plan="shared HMIManager.exe 60510004 605143c8\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[4] for r in support.rows(out)], ["HMIManager.exe.shared in 0a000011 at 60510000 for 5000"])

    def test_it_reads_nowhere_but_in_the_part_kept_for_shared_memory_and_no_more_than_a_megabyte(self):
        self.a_unit()
        for line in ("shared HMIManager.exe 11000 12000", "shared HMIManager.exe 40000000 40001000", "shared HMIManager.exe 5ffff000 60001000",
                     "shared HMIManager.exe 6ffff000 70001000", "shared HMIManager.exe 70000000 70001000", "shared HMIManager.exe 60000000 60101000",
                     "shared HMIManager.exe 60515000 60510000", "shared HMIManager.exe 60510000", "shared 60510000 60515000",
                     "shared HMIManager.exe 60510000 60515000 more"):
            with self.subTest(line=line):
                self.setUp()
                self.a_unit()
                self.unit.stick(plan=line + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual([r[0] for r in support.rows(out)], ["bad-range"], support.rows(out))
                self.assertNotIn("is read in", log)
                self.unit.close()

    def test_where_the_system_says_nothing_is_in_use_nothing_is_read(self):
        self.a_unit(piece=False)
        self.unit.stick(plan="shared HMIManager.exe 60510000 60515000\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual([r[0] for r in support.rows(out)], ["memory"])                 # a chosen range is a question, and "nothing there" is an answer
        self.assertEqual(support.rows(out)[0][3], "5-pages-unreadable,5-of-them-not-touched")
        self.assertNotIn("is read in", log)                            # not one read was made: the made-up unit would have called it a violation
        self.assertNotIn("VIOLATION", log)

    def test_where_the_system_gives_no_answer_about_the_pages_the_read_is_tried(self):
        self.a_unit(silent=True)
        self.unit.stick(plan="shared HMIManager.exe 60510000 60515000\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(support.rows(out)[0][3], "0-pages-unreadable,by-trial")
        copy = out / "memory" / "HMIManager.exe.shared-0a000011-at-60510000-for-5000.bin"
        self.assertEqual(copy.read_bytes(), self.unit.image(self.HMI, self.AT, 0x5000)[0])
        self.assertNotIn("VIOLATION", log)

    def test_a_read_that_is_tried_where_nothing_lies_fails_and_harms_nothing(self):
        self.a_unit(piece=False)
        self.unit.line("mapped-quiet")
        self.unit.stick(plan="shared HMIManager.exe 60510000 60515000\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(support.rows(out)[0][3], "5-pages-unreadable,by-trial")
        self.assertNotIn("VIOLATION", log)
        self.assertNotIn("HARM", log)

    def test_views_of_files_elsewhere_are_still_not_touched_by_any_line(self):
        # The line's leave to read a view holds for that line and that part of the addresses only.
        self.a_unit()
        self.unit.program(0x0C000031, "v.exe", readable=[(0x11000, 0x30000)], extent=0x20000)
        self.unit.line("view c000031 20000 21000")
        self.unit.stick(plan="shared HMIManager.exe 60510000 60515000\nrange v.exe 20000 21000\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertNotIn("HARM", log)
        self.assertEqual(support.rows(out)[1][3], "1-pages-unreadable,1-of-them-not-touched")

    def test_the_systems_own_program_and_hosts_of_drivers_are_not_read_so_either(self):
        self.unit.program(0x00400002, "NK.EXE", flags="closed")
        self.unit.program(0x0A000013, "udevice.exe", readable=[(0x11000, 0x18000)])
        self.unit.mapped(0x0A000013, self.AT, self.END)
        self.unit.stick(plan="shared NK.EXE 60510000 60515000\nshared udevice.exe 60510000 60515000\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual([r[0] for r in support.rows(out)], ["left-alone", "left-alone"])
        self.assertNotIn("is read in", log)
        self.assertNotIn("VIOLATION", log)

    def test_the_map_asks_about_the_part_kept_for_shared_memory_too(self):
        self.a_unit()
        self.unit.stick(plan="map\n")
        code, log, out = self.run_unit("--job", "copy")
        memory_map = (out / "memory-map.tsv").read_text(encoding="utf-8")
        self.assertIn("0a000011\tHMIManager.exe\t60510000\t60510000\t5000\t1000\t4\t0\t40000", memory_map)
        self.assertIn("copy: map of HMIManager.exe: 9 rows", log)
        self.assertNotIn("is read in", log)                            # questions only


if __name__ == "__main__":
    unittest.main()
