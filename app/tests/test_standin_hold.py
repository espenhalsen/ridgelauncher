# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Version 0.3 on a made-up unit: the program's own faults, and what it holds in the unit.

Three things came with version 0.3, and each of them does something no earlier version did on a
unit, so each is tried here against the stand-in before it goes near a car:

  - The program asks to be told of its own faults first, and ends itself when it is told of one.
    On the unit a fault that a program does not deal with restarts the whole head unit (T-0008).
  - While a phone session runs the unit cannot reach the stick. What the stick's RIDGE\\hold.txt
    asks for is read then, and held in the program's own data folder (decisions D-059, D-063).
  - What is held is moved to the stick when the stick is back, read back there and compared,
    and only then removed from the unit.

    python -m unittest discover -s app/tests -v
"""
from __future__ import annotations

import os
import contextlib
import ctypes
import re
import subprocess
import sys
import time
import unittest
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402

CORE = (0x40000000, 0x90000)
HMI, DIPO, PLAYER = 0x0A000011, 0x0A000010, 0x0A000012
FAST = ("--wait-ms", "30", "--look-ms", "20", "--beat-ms", "300")


def a_unit(unit: support.Unit, session_after: int | None = 6) -> None:
    """A unit with the phone program and a home screen. The libraries that carry the phone's picture
    are loaded in the home screen's program from the session_after-th list of programs on, or never."""
    unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)) * 3)
    unit.file("\\SD2\\APL\\DiPO.exe", os.urandom(50_001))
    unit.rom("\\Windows\\coredll.dll", 0x90000)
    unit.rom("\\Windows\\DipoSourceFilter.dll", 0x20000)
    unit.library(support.OWN_ID, "coredll.dll", *CORE)
    unit.program(0x00400002, "NK.EXE", flags="closed")
    unit.program(DIPO, "DiPO.exe", readable=[(0x10000, 0x50000)], header=0x40000)
    unit.library(DIPO, "coredll.dll", *CORE)
    unit.library(DIPO, "DipoClient.dll", 0x40200000, 0x30000)
    unit.program(HMI, "HMIManager.exe", readable=[(0x11000, 0x80000)], extent=0x70000)
    unit.library(HMI, "coredll.dll", *CORE)
    if session_after is not None:
        unit.library(HMI, "DipoSourceFilter.dll", 0x40400000, 0x20000, after=session_after)
        unit.library(HMI, "DTDVideoRenderer.dll", 0x40500000, 0x8000, after=session_after + 2)
        unit.library(DIPO, "DecoderFilterH264.dll", 0x40600000, 0x14000, after=session_after)


PLAN = "file \\SD\\PartNumber\\PartNumber3.bin\nreport\n"
HOLD = ("# what is read while a phone session runs\n"
        "wait DipoSourceFilter.dll 20\n"
        "wait DTDVideoRenderer.dll 20\n"
        "report\n"
        "memory DipoSourceFilter.dll\n"
        "memory DecoderFilterH264.dll\n"
        "memory DTDVideoRenderer.dll\n")


class Held(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not support.STANDIN.exists():
            raise unittest.SkipTest("build first: python app/build.py standin")

    def setUp(self):
        self.unit = support.Unit()
        self.addCleanup(self.unit.close)

    def stick(self, hold: str | None = HOLD, plan: str = PLAN, **more) -> Path:
        stick = self.unit.stick(auto=True, plan=plan, **more)
        if hold is not None:
            (stick / "RIDGE" / "hold.txt").write_text(hold, encoding="utf-8")
        return stick

    def clean(self, log: str) -> None:
        self.assertNotIn("VIOLATION", log, log)
        self.assertNotIn("HARM", log, log)

    def data(self) -> Path:
        return self.unit.real("\\HDD3\\Qt\\0x48410002\\data")

    def held_files(self) -> list[Path]:
        hold = self.data() / "hold"
        return sorted(p for p in hold.rglob("*") if p.is_file()) if hold.exists() else []

    def brought(self, stick: Path) -> dict[str, bytes]:
        """Every file below a "held" folder on the stick, by its path below that folder without the run's own folder."""
        found = {}
        for held in (stick / "RIDGE" / "out").glob("*/held"):
            for p in held.rglob("*"):
                if p.is_file():
                    found["/".join(p.relative_to(held).parts[1:])] = p.read_bytes()
        return found

    def image(self, program: int, base: int, size: int) -> bytes:
        return self.unit.image(program, base, size)[0]


class TheSessionPart(Held):
    """RIDGE\\hold.txt: what is read while a phone session runs, held in the unit, and brought out."""

    def test_what_a_session_loads_is_read_held_and_brought_out_and_the_unit_is_left_as_it_was(self):
        a_unit(self.unit)
        stick = self.stick()
        before = support.tree_state(self.unit.root, skip=stick)
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertEqual(code, 0, log)
        # The work for the stick first, to its end, with its word about the end on the stick.
        work = self.unit.outs[1]
        self.assertEqual((work / "ended.txt").read_bytes(), b"done\r\n")
        self.assertIn("copy: using a plan file", log)
        # Then the part for the hold: it waited, saw the libraries come, and read them.
        for expected in ("the stick holds RIDGE\\hold.txt", "job: hold started", "job: that is the program's own folder",
                         "copy: using the plan for the hold", "copy: wait DipoSourceFilter.dll 20",
                         "copy: DipoSourceFilter.dll is loaded in HMIManager.exe (0a000011) after",
                         "copy: DTDVideoRenderer.dll is loaded in HMIManager.exe (0a000011) after",
                         "leaving the hold: the work is in state 2"):
            self.assertIn(expected, log)
        self.assertLess(log.index("job: ended in state 2"), log.index("job: hold started"))
        # And it was all brought out: nothing is left in the unit, and the unit is as it was.
        self.assertIn("job: bringing out started", log)
        self.assertIn("bring: done; 0 files of 0 kB are still held", log)
        self.assertEqual(self.held_files(), [])
        self.assertEqual(support.tree_state(self.unit.root, skip=stick), before)
        got = self.brought(stick)
        self.assertEqual(got["ended.txt"], b"done\r\n")
        self.assertIn(b"job: hold started", got["ridge.log"])
        self.assertIn(b"Ridgelauncher 1.", got["ridge.log"])                       # the log in the hold tells the whole story
        self.assertEqual(got["memory/DipoSourceFilter.dll-0a000011-at-40400000-for-20000.bin"], self.image(HMI, 0x40400000, 0x20000))
        self.assertEqual(got["memory/DecoderFilterH264.dll-0a000010-at-40600000-for-14000.bin"], self.image(DIPO, 0x40600000, 0x14000))
        self.assertEqual(got["memory/DTDVideoRenderer.dll-0a000011-at-40500000-for-8000.bin"], self.image(HMI, 0x40500000, 0x8000))
        self.assertGreater(len(got["report.txt"]), 1000)
        # The list on the stick names every file that was moved, with the size and CRC-32 it was read back with.
        listed = [line.split("\t") for line in (out / "held.tsv").read_text(encoding="utf-8").splitlines()[1:]]
        self.assertEqual({row[0] for row in listed}, {"ok"})
        self.assertEqual(len(listed), len(got))
        for result, size, crc, why, source in listed:
            name = "/".join(source.split("\\hold\\", 1)[1].split("\\")[1:])
            self.assertEqual((int(size), int(crc, 16)), (len(got[name]), zlib.crc32(got[name])), source)

    def test_the_stick_goes_when_the_session_begins_and_what_was_read_waits_for_it(self):
        a_unit(self.unit)
        stick = self.stick()
        # As in the car: the stick is gone from the moment the session begins, and is there again at the
        # 40th listing of the top folder after that, which is how the program looks for it.
        self.unit.line("session 6")
        self.unit.line("again 40")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertIn("leaving the hold: the work is in state 2", log)
        self.assertRegex(log, r"\d+ files of \d+ kB are held in the unit; waiting for the stick for at most 60 s")
        self.assertIn("the stick is there again after", log)
        self.assertIn("bring: done; 0 files of 0 kB are still held", log)
        self.assertEqual(self.held_files(), [])
        got = self.brought(stick)
        self.assertEqual(got["memory/DipoSourceFilter.dll-0a000011-at-40400000-for-20000.bin"], self.image(HMI, 0x40400000, 0x20000))

    def test_a_session_that_begins_while_the_work_for_the_stick_runs_cuts_that_work_and_not_the_rest(self):
        a_unit(self.unit)
        for i in range(60):
            self.unit.file(f"\\SD\\many\\file{i:02}.bin", os.urandom(3000))
        stick = self.stick(plan="tree \\SD\\many\nreport\n")
        self.unit.line("away 90 0")                                                  # in the middle of the sixty files
        self.unit.line("again 30")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertRegex(log, r"job: ended in state 4: \d+ written")                # the work for the stick was cut short
        for expected in ("job: hold started", "copy: DipoSourceFilter.dll is loaded in HMIManager.exe",
                         "leaving the hold: the work is in state 2", "the stick is there again after",
                         "bring: done; 0 files of 0 kB are still held"):
            self.assertIn(expected, log)
        self.assertEqual(self.held_files(), [])
        got = self.brought(stick)
        self.assertEqual(got["memory/DipoSourceFilter.dll-0a000011-at-40400000-for-20000.bin"], self.image(HMI, 0x40400000, 0x20000))

    def test_after_work_for_the_stick_that_a_session_cut_short_the_session_part_changes_nothing(self):
        # A phone connected while the work before the phone still ran: the session was not set up from what that work
        # changed, so what is meant for such a session is not done to this one. It reads, waits and makes the way back.
        a_unit(self.unit)
        for i in range(60):
            self.unit.file(f"\\SD\\many\\file{i:02}.bin", os.urandom(3000))
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")              # no write is expected: one would be a VIOLATION
        stick = self.stick(plan="tree \\SD\\many\nreport\n",
                           hold="away 60\nplanes\nplane 4 from 748,480 to 748,848 top 64\nwait DipoSourceFilter.dll 20\n"
                                "memory DipoSourceFilter.dll\nstick 60\nrestore\nreport\n")
        (stick / "RIDGE" / "write.txt").write_text("")
        self.unit.line("away 90 0")                                   # in the middle of the sixty files
        self.unit.line("again 30")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertRegex(log, r"job: ended in state 4: \d+ written")
        self.assertIn("copy: the work before this one lost the stick before it was done", log)
        self.assertNotIn("the display driver writes", log)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual(rows[0][0], "not-there")
        self.assertIn(("left-out", "plane 4 from 748,480 to 748,848 top 64"), [(row[0], row[4]) for row in rows])
        self.assertEqual(len([row for row in rows if row[0] == "plane"]), 8)          # reading goes on
        self.assertIn("memory/DipoSourceFilter.dll-0a000011-at-40400000-for-20000.bin", got)

    def test_work_for_the_stick_that_was_done_leaves_the_session_part_free_to_change(self):
        a_unit(self.unit, session_after=1)
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")
        self.unit.line("display-writes 4")
        stick = self.stick(hold="away 60\nplane 4 from 748,480 to 748,848 top 64\nstick 60\nrestore\nreport\n")
        (stick / "RIDGE" / "write.txt").write_text("")
        self.unit.line("goes 8")
        self.unit.line("again 40")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertNotIn("copy: the work before this one lost the stick", log)
        self.assertIn("planes: plane 4 was shown 748 by 480 at 10,414 and is shown 748 by 848 at 10,64 now", log)
        self.assertIn("planes: plane 4 is put back: shown 748 by 480 at 10,414", log)

    def moved_through_a_session(self, *lines: str) -> Path:
        """A unit and a stick whose plan for the session moves a plane, waits for the stick to come back, and puts it back."""
        a_unit(self.unit, session_after=1)
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")
        self.unit.line("display-writes 4")
        stick = self.stick(hold="away 60\nplane 4 from 748,480 to 748,848 top 64\nstick 60\nrestore\nreport\n")
        (stick / "RIDGE" / "write.txt").write_text("")
        for line in lines:
            self.unit.line(line)
        return stick

    def test_the_part_for_a_session_lasts_longer_than_other_work_may(self):
        # A drive lasts longer than any other work of the program's. Until version 0.8.2 the part for the session was asked to
        # stop when the hour and a half of all work had run out, and what it had changed went back in the middle of a drive.
        self.moved_through_a_session("goes 8", "again 14")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000", "--longest-ms", "4000")
        self.clean(log)
        self.assertNotIn("asking it to stop", log)
        lasted = re.search(r"leaving the hold: the work is in state \d after (\d+) s", log)
        self.assertIsNotNone(lasted, log[-3000:])
        self.assertGreaterEqual(int(lasted.group(1)), 6, log)         # longer than other work may: the test is of nothing otherwise
        self.assertLess(log.index("copy: the stick is there again after"), log.index("planes: plane 4 is put back: shown 748 by 480 at 10,414"))

    def test_a_session_that_outlasts_its_own_longest_time_is_asked_to_stop_and_what_it_changed_is_put_back(self):
        # The part for the session has a longest time of its own (thirteen hours in the car). When it runs out the plan is asked
        # to stop in the middle of its wait for the stick, and the way back of what the plan changed is made all the same.
        self.moved_through_a_session("goes 8")                         # the stick never comes back
        code, log, out = self.unit.start(*FAST, "--back-ms", "500", "--hold-longest-ms", "8000")
        self.clean(log)
        self.assertIn("the work has run for 8 s; asking it to stop", log)
        self.assertIn("planes: plane 4 was shown 748 by 480 at 10,414 and is shown 748 by 848 at 10,64 now", log)
        self.assertLess(log.index("asking it to stop"), log.index("planes: plane 4 is put back: shown 748 by 480 at 10,414"))
        self.assertNotIn("copy: the stick did not come back", log)   # the line did not run out: the time of the whole part did

    def test_a_stick_that_shows_for_a_moment_while_the_session_lasts_does_not_end_it(self):
        # Until version 0.8.2 one look that found the stick ended the wait for the session's end, and the way back came with
        # it. In a drive of hours a port that shows the stick for a moment would have ended the phone's picture there.
        stick = self.moved_through_a_session("goes 8", "flash 8", "again 30")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertEqual(log.count("stand-in: the stick shows for a moment"), 1)
        seen = "copy: the stick was seen at 1 looks and is gone again: that is no cable taken out, and the line goes on waiting"
        self.assertEqual(log.count(seen), 1, log[-4000:])
        self.assertLess(log.index("copy: stick 60"), log.index(seen))
        self.assertLess(log.index(seen), log.index("copy: the stick is there again after"))
        self.assertLess(log.index(seen), log.index("planes: plane 4 is put back: shown 748 by 480 at 10,414"))   # the plane stayed moved
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows].count("stick-seen-for-a-moment"), 1)

    def test_a_start_that_only_brings_out_tells_the_picture_what_it_moved(self):
        """The record for the picture: a start with nothing to do but to bring out counts what it moves, and what is held goes to nought."""
        a_unit(self.unit)
        stick = self.stick()
        (stick / "RIDGE" / "face.txt").write_text("show where the work stands\r\n")
        self.unit.line("session 6")
        code, log, out = self.unit.start(*FAST, "--back-ms", "400")
        self.clean(log)
        held = self.held_files()
        self.assertGreaterEqual(len(held), 5)
        record = self.unit.real("\\HDD3\\Qt\\0x48410002\\data\\status.txt")
        self.assertIn(f"held {len(held)}\n", record.read_text())                    # the first start left saying how much it holds
        self.unit.lines = [line for line in self.unit.lines if not line.startswith("session ")]
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertEqual(code, 0, log)
        self.assertEqual(self.held_files(), [])
        text = record.read_text()
        self.assertIn("phase 6\n", text)
        self.assertIn(f"files {len(held)}\n", text)
        self.assertIn("held 0\n", text)

    def test_the_session_of_work_done_anew_has_the_sticks_later_plan_for_it_when_there_is_one(self):
        # The first piece of work with a stick reads, in its phone session, what RIDGE\\hold.txt says; the session of every
        # piece after one that was done has RIDGE\\later-hold.txt, when the stick holds it (version 0.8.3: the first drive
        # gathers, the later ones only keep the phone's picture). Here the later plan reads one file and nothing of any
        # other program's memory.
        a_unit(self.unit)
        stick = self.stick(again=3)
        (stick / "RIDGE" / "anew.txt").write_text("x")
        (stick / "RIDGE" / "later-hold.txt").write_text("file \\SD2\\APL\\DiPO.exe\nreport\n", encoding="utf-8")
        said = "this piece has RIDGE\\later-hold.txt for its phone session"
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertEqual(code, 0, log)
        self.assertNotIn(said, log)
        first = self.brought(stick)
        self.assertTrue(any(name.startswith("memory") for name in first), sorted(first))        # the stick's own session plan read memory
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertEqual(code, 0, log)
        self.assertIn(said, log)
        both = self.brought(stick)
        later = sorted(set(both) - set(first))
        self.assertTrue(later, sorted(both))
        self.assertFalse(any(name.startswith("memory") for name in later), later)                # the later one did not
        self.assertTrue(any(name.endswith("DiPO.exe") for name in later), later)

    def test_with_work_done_anew_what_an_earlier_session_left_in_the_unit_is_brought_out_before_the_new_one_begins(self):
        # A session that ended with the car turned off never came to its own bringing out (here: the stick did not come
        # back in the time the program waits for it). With a stick that lets the work be done anew (version 0.8.3), the
        # next start brings that out first and then does its own work, the part for a session with it: the hold is this
        # session's own when its faces count what lies there.
        a_unit(self.unit)
        stick = self.stick(again=3)
        (stick / "RIDGE" / "anew.txt").write_text("Work that is done may be done anew.\r\n")
        self.unit.line("session 6")
        code, log, out = self.unit.start(*FAST, "--back-ms", "400")
        self.clean(log)
        self.assertGreaterEqual(len(self.held_files()), 5)
        self.unit.lines = [line for line in self.unit.lines if not line.startswith("session ")]
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertEqual(code, 0, log)
        first = "are held in the unit from an earlier piece of work: they are brought out before this one begins"
        self.assertIn(first, log)
        order = [log.index(first), log.index("job: bringing out started"), log.index("job: copy started"), log.index("job: hold started")]
        self.assertEqual(order, sorted(order), log)                  # brought out; then the work anew; then its part for a session
        self.assertEqual(self.held_files(), [])                      # what both sessions read is on the stick now
        works = [p for p in (stick / "RIDGE" / "out").iterdir() if (p / "work.txt").exists()]
        self.assertEqual(len(works), 2)
        self.assertEqual({(p / "ended.txt").read_bytes() for p in works}, {b"done\r\n"})

    def test_a_stick_that_does_not_come_back_leaves_it_held_and_the_next_start_brings_it_out(self):
        a_unit(self.unit)
        stick = self.stick()
        self.unit.line("session 6")
        code, log, out = self.unit.start(*FAST, "--back-ms", "400")
        self.clean(log)
        self.assertIn("the stick did not come back: what is held stays in the unit until a start with the stick in", log)
        held = self.held_files()
        self.assertGreaterEqual(len(held), 5)                                       # three images, the report, the list, the log, the word
        self.assertFalse(any("held" in p.parts for p in (stick / "RIDGE" / "out").rglob("*")))
        # The stick is put in again, and the tile is touched: nothing is left to do but to bring out.
        self.unit.lines = [line for line in self.unit.lines if not line.startswith("session ")]
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertEqual(code, 0, log)
        for expected in ("files of", "are held in the program's own folder in the unit",
                         "no work is left to do with this stick; what is held in the unit is brought out to it",
                         "this is the second copy, started by the first to bring out what is held",
                         "job: bringing out started", "bring: done; 0 files of 0 kB are still held", "job: ended in state 2"):
            self.assertIn(expected, log)
        self.assertNotIn("job: copy", log)                                           # no work was done a second time
        self.assertEqual(self.held_files(), [])
        got = self.brought(stick)
        self.assertEqual(got["memory/DTDVideoRenderer.dll-0a000011-at-40500000-for-8000.bin"], self.image(HMI, 0x40500000, 0x8000))
        # A touch after that finds nothing held and nothing to do.
        code, log, out = self.unit.start(*FAST)
        self.assertIn("the work is done and on this stick: nothing is started", log)
        self.assertNotIn("held", log)

    def test_a_stick_line_stays_until_the_stick_is_back_and_what_follows_it_is_carried_out_then(self):
        # In the car a phone session takes the stick, and it is there again when the phone cable is taken out. A line
        # "stick" in the plan for the session is "until the phone is disconnected": what follows it comes after that.
        a_unit(self.unit)
        stick = self.stick(hold="wait DipoSourceFilter.dll 20\nmemory DipoSourceFilter.dll\nstick 60\nreport\n")
        self.unit.line("session 6")
        self.unit.line("again 40")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        back = re.search(r"copy: the stick is there again after \d+ s and (\d+) looks", log)
        self.assertIsNotNone(back, log[-3000:])
        self.assertGreaterEqual(int(back.group(1)), 20)                # it waited: the stick came back at the fortieth look for it
        self.assertLess(log.index("copy: stick 60"), log.index("copy: the stick is there again after"))
        self.assertLess(log.index("copy: the stick is there again after"), log.rindex("copy: report"))   # the report of the hold, not the plan's
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows][:3], ["there", "memory", "there"])
        self.assertRegex(rows[2][4], r"^stick: back after \d+ s$")
        self.assertGreater(len(got["report.txt"]), 1000)             # the line after it was carried out
        self.assertEqual(self.held_files(), [])

    def test_a_stick_line_does_not_wait_longer_than_it_says_and_what_follows_is_carried_out_all_the_same(self):
        a_unit(self.unit)
        stick = self.stick(hold="wait DipoSourceFilter.dll 20\nstick 1\nreport\n")
        self.unit.line("session 6")
        self.unit.line("again 400")                                    # long after the line has given up
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        gave_up = re.search(r"copy: the stick did not come back in (\d+) s and \d+ looks", log)
        self.assertIsNotNone(gave_up, log[-3000:])
        self.assertLess(int(gave_up.group(1)), 5)                      # the line said one second
        self.assertLess(log.index("copy: the stick did not come back in"), log.rindex("copy: report"))
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows][:2], ["there", "waited-in-vain"])
        self.assertGreater(len(got["report.txt"]), 1000)

    def test_a_stick_line_where_nothing_takes_the_stick_gives_it_a_short_while_and_goes_on(self):
        a_unit(self.unit, session_after=None)
        stick = self.stick(hold="stick 60\nreport\n")
        code, log, out = self.unit.start(*FAST, "--stick-go-ms", "300")
        self.clean(log)
        self.assertRegex(log, r"copy: the stick was there all the time, \d+ s and \d+ looks: nothing took it away")
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual(rows[0][0], "there")
        self.assertRegex(rows[0][4], r"^stick: never away after \d+ s$")

    def test_a_stick_line_that_finds_the_stick_there_gives_it_a_while_to_go_and_then_waits_for_it_to_come_back(self):
        # The line may begin a moment before the phone session has taken the stick. A stick that is there at that
        # moment is not a stick that is back: taken for one, the line would let what follows it, the way back of a
        # change, run before the session had begun.
        a_unit(self.unit, session_after=None)
        stick = self.stick(hold="stick 60\nreport\n")
        self.unit.line("goes 5")                                       # there at the line's first looks, gone a moment later
        self.unit.line("again 40")
        code, log, out = self.unit.start(*FAST, "--stick-go-ms", "20000", "--back-ms", "60000")
        self.clean(log)
        self.assertNotIn("nothing took it away", log)
        back = re.search(r"copy: the stick is there again after \d+ s and (\d+) looks", log)
        self.assertIsNotNone(back, log[-3000:])
        self.assertGreaterEqual(int(back.group(1)), 20)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertRegex(rows[0][4], r"^stick: back after \d+ s$")

    def test_a_stick_line_wants_a_number_of_seconds_and_nothing_else(self):
        a_unit(self.unit, session_after=None)
        stick = self.stick(hold="stick\nstick soon\nstick 5 6\naway\naway 5 6\nreport\n")
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows], ["unknown-line"] * 5)

    def test_an_away_line_stays_until_the_stick_is_gone_which_is_the_phone_being_connected(self):
        # The libraries for the phone's picture stay loaded once a session has loaded them (T-0012), so they tell
        # of the first session only. The stick goes at every one. Here the libraries are there from the start.
        a_unit(self.unit, session_after=1)
        stick = self.stick(hold="away 60\nwait DipoSourceFilter.dll 20\nmemory DipoSourceFilter.dll\nstick 60\nreport\n")
        self.unit.line("goes 8")                                       # the phone is connected a while into the wait
        self.unit.line("again 40")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        gone = re.search(r"copy: the stick is gone after \d+ s and (\d+) looks", log)
        self.assertIsNotNone(gone, log[-3000:])
        self.assertGreaterEqual(int(gone.group(1)), 5)                 # it waited for it: the stick went at the eighth look since the hold began
        self.assertLess(log.index("copy: away 60"), log.index("copy: the stick is gone after"))
        self.assertLess(log.index("copy: the stick is gone after"), log.index("copy: reading DipoSourceFilter.dll"))
        self.assertLess(log.index("copy: reading DipoSourceFilter.dll"), log.index("copy: the stick is there again after"))
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows][:4], ["there", "there", "memory", "there"])
        self.assertRegex(rows[0][4], r"^away: gone after \d+ s$")

    def test_a_stick_line_can_read_the_planes_of_the_display_all_through_a_session(self):
        a_unit(self.unit, session_after=1)
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")
        stick = self.stick(hold="away 60\nstick 60 planes 2\nreport\n")
        self.unit.line("goes 8")
        self.unit.line("again 40")                                     # the cable comes out a good while later
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        readings = [row for row in rows if row[4].startswith("plane 4: shown 748 by 480 at 10,414;")]
        self.assertGreaterEqual(len(readings), 2, rows)               # one at once, and at least one more while it waited
        self.assertEqual(len([row for row in rows if row[4].startswith("plane ")]), 8 * len(readings))
        self.assertNotIn("the display driver writes", log)             # reading, and nothing else
        self.assertEqual(log.count("stand-in: the display driver is opened"), log.count("stand-in: the display driver is closed"))
        self.assertIn("there", [row[0] for row in rows if row[4].startswith("stick: back")])

    def test_a_stick_line_that_can_read_no_plane_at_all_tries_three_times_and_waits_on(self):
        # A reading that gets no plane at all may be a driver that is busy for a moment; three of them in a row are not.
        a_unit(self.unit, session_after=1)                             # no display driver in this unit
        stick = self.stick(hold="away 60\nstick 60 planes 2\nreport\n")
        self.unit.line("goes 8")
        self.unit.line("again 40")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows].count("no-display-driver"), 3)
        self.assertIn("there", [row[0] for row in rows if row[4].startswith("stick: back")])

    def test_one_read_the_driver_refuses_ends_neither_the_readings_of_a_session_nor_the_watch_over_the_moved_plane(self):
        # One of the eight reads of one reading is refused, once. That reading gets seven planes and is a reading like any
        # other: the readings go on, over the same handle, and a later one still sees the car move the enlarged plane
        # outside the screen and takes this program's height out while the session runs.
        a_unit(self.unit, session_after=1)
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")
        self.unit.line("display-writes 4")
        self.unit.line("display-noread 31 5 1")                      # reads 1 and 2 are the move's; the fifth is plane 3 at the first reading
        self.unit.line("display-sets-place 4 414 5")                 # of plane 4: reads 1 and 2 the move's, 3 and 4 the first two readings'
        stick = self.stick(hold="away 60\nplane 4 from 748,480 to 748,848 top 64\nstick 60 planes 2\nrestore\nreport\n")
        (stick / "RIDGE" / "write.txt").write_text("")
        self.unit.line("goes 8")
        self.unit.line("again 40")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertIn("planes: the driver's answer for register 0 of plane 3 is not the one this file knows: the call was refused, error 31; 0 bytes came back", log)
        self.assertIn("planes: plane 3 could not be read, error 31", log)
        self.assertLess(log.index("planes: plane 3 could not be read"), log.index("this program's numbers are taken out of it now"))
        self.assertLess(log.index("this program's numbers are taken out of it now"), log.index("copy: the stick is there again after"))
        self.assertIn("planes: plane 4 is put back: shown 748 by 480 at 10,414", log)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows].count("not-read"), 1)
        self.assertEqual([row[0] for row in rows].count("outside-the-screen-now"), 1)
        # One plane the driver did not give is no reason to let the handle go: the driver is opened once for the plan.
        self.assertEqual(log.count("stand-in: the display driver is opened"), 1)
        self.assertEqual(log.count("stand-in: the display driver is closed"), 1)

    def test_a_stick_line_reads_no_planes_while_the_stick_is_there(self):
        # The planes are read while the stick is away, which is while a phone session lasts. Nothing takes the stick here.
        a_unit(self.unit, session_after=None)
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")
        stick = self.stick(hold="stick 60 planes 1\nreport\n")
        code, log, out = self.unit.start(*FAST, "--stick-go-ms", "300")
        self.clean(log)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertRegex(rows[0][4], r"^stick: never away after \d+ s$")
        self.assertEqual([row for row in rows if row[4].startswith("plane ")], [])
        self.assertNotIn("stand-in: the display driver is opened", log)

    def test_planes_behind_a_stick_line_want_a_number_too(self):
        a_unit(self.unit, session_after=None)
        stick = self.stick(hold="stick 5 planes\nstick 5 planes 0\nstick 5 planes 2 3\naway 5 planes 2\nreport\n")
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows], ["unknown-line"] * 4)

    def test_one_look_that_does_not_find_the_stick_is_not_a_stick_that_is_gone(self):
        # A hiccup of the port must not be taken for a phone being connected: the plan would go on to the way back
        # of a change before any phone had seen it.
        a_unit(self.unit, session_after=None)
        stick = self.stick(hold="away 2\nreport\n")
        self.unit.line("blink 3")                                      # the third look does not find it, once
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertNotIn("copy: the stick is gone after", log)
        self.assertRegex(log, r"copy: the stick did not go away in \d+ s and \d+ looks")
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual(rows[0][0], "waited-in-vain")

    def test_an_away_line_does_not_wait_longer_than_it_says_and_the_plan_ends_there(self):
        # No phone was connected in the time the plan gave it: nothing of what was meant for a session is carried out.
        a_unit(self.unit, session_after=None)
        stick = self.stick(hold="away 1\nwait DipoSourceFilter.dll 60\nreport\n")
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        gave_up = re.search(r"copy: the stick did not go away in (\d+) s and \d+ looks", log)
        self.assertIsNotNone(gave_up, log[-3000:])
        self.assertLess(int(gave_up.group(1)), 5)
        self.assertNotIn("copy: wait", log)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows], ["waited-in-vain"])
        self.assertRegex(rows[0][4], r"^away: still there after \d+ s; the plan ends here$")
        self.assertNotIn("report.txt", got)

    def test_a_plane_the_car_moves_outside_the_screen_during_a_session_has_this_programs_height_taken_out_at_once(self):
        # The plane stands enlarged, and the car sets its place anew and not its size. The readings of the "stick" line
        # see it, and this program's height is taken out while the session still runs, not when the cable is out.
        a_unit(self.unit, session_after=1)
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")
        self.unit.line("display-writes 4")
        self.unit.line("display-sets-place 4 414 4")                 # reads 1 and 2 are the move's, 3 the first reading's
        stick = self.stick(hold="away 60\nplane 4 from 748,480 to 748,848 top 64\nstick 60 planes 2\nrestore\nreport\n")
        (stick / "RIDGE" / "write.txt").write_text("")
        self.unit.line("goes 8")
        self.unit.line("again 40")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertIn("planes: plane 4 was shown 748 by 480 at 10,414 and is shown 748 by 848 at 10,64 now", log)
        self.assertLess(log.index("this program's numbers are taken out of it now"), log.index("copy: the stick is there again after"))
        self.assertIn("planes: plane 4 is put back: shown 748 by 480 at 10,414", log)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows].count("outside-the-screen-now"), 1)
        self.assertEqual(log.count("stand-in: the display driver is opened"), log.count("stand-in: the display driver is closed"))

    def test_a_session_that_is_over_before_the_plan_came_to_its_stick_line_ends_the_plan_and_the_way_back_is_made(self):
        # The phone cable is taken out while the plan still does what is meant for a running session. Until version
        # 0.7.0 the remaining lines were carried out all the same, on a unit with no session, and the way back came
        # when the "stick" line had waited in vain. Now the plan ends where it stands.
        a_unit(self.unit, session_after=1)
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")
        self.unit.line("display-writes 4")
        stick = self.stick(hold="away 60\nplane 4 from 748,480 to 748,848 top 64\npause 600\nwait Never.dll 30\nplanes\nstick 60 planes 2\nrestore\nreport\n")
        (stick / "RIDGE" / "write.txt").write_text("")
        self.unit.line("goes 8")
        self.unit.line("again 6")                                      # the cable comes out a moment into the pause
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertIn("planes: plane 4 was shown 748 by 480 at 10,414 and is shown 748 by 848 at 10,64 now", log)
        self.assertIn('copy: the stick is there again before the plan came to its line "stick": the phone session is over', log)
        self.assertIn('copy: the plan ended before its line "restore": the way back is made now', log)
        self.assertIn("planes: plane 4 is put back: shown 748 by 480 at 10,414", log)
        self.assertLess(log.index("copy: pause 600"), log.index("the phone session is over"))
        # The pause did not run its time out (here 18 s by the test's fast clock): it ended with the session.
        at = {what: float(re.search(r"^\s*(\d+\.\d+)\s+" + re.escape(what), log, re.M).group(1)) for what in ("copy: pause 600", "copy: the stick is there again before")}
        self.assertLess(at["copy: the stick is there again before"] - at["copy: pause 600"], 9.0)
        for never in ("copy: wait Never.dll", "copy: planes", "copy: stick 60", "copy: report"):
            self.assertNotIn(never, log[log.index("copy: using the plan for the hold"):])
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows].count("session-over"), 1)
        self.assertEqual(log.count("stand-in: the display driver is opened"), log.count("stand-in: the display driver is closed"))

    def test_a_wait_line_ends_with_the_session_too(self):
        a_unit(self.unit, session_after=None)
        stick = self.stick(hold="away 60\nwait Never.dll 600\nreport\nstick 60\n")
        self.unit.line("goes 8")
        self.unit.line("again 6")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertIn('copy: the stick is there again before the plan came to its line "stick": the phone session is over', log)
        self.assertNotIn("copy: report", log[log.index("copy: using the plan for the hold"):])
        self.assertNotIn("was not loaded in any program", log)        # the line did not wait its ten minutes out

    def test_a_stick_that_shows_for_a_moment_does_not_end_the_plan(self):
        # Nothing from the car says that the port stays quiet while a phone session is set up. A stick that is seen at one
        # look and gone at the next is no cable taken out: the plan goes on, and the sighting is written down.
        a_unit(self.unit, session_after=1)
        stick = self.stick(hold="away 60\npause 40\nreport\nstick 60\n")
        self.unit.line("goes 8")
        self.unit.line("flash 5")                                      # a moment into the pause
        self.unit.line("again 70")                                     # and the cable comes out while the "stick" line waits
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertEqual(log.count("stand-in: the stick shows for a moment"), 1)
        self.assertEqual(log.count("stand-in: the stick that showed for a moment is gone again"), 1)
        self.assertIn("copy: the stick was seen at 1 looks and is gone again: that is no session that is over, and the plan goes on", log)
        self.assertNotIn("the phone session is over", log)
        held = log[log.index("copy: using the plan for the hold"):]
        self.assertLess(held.index("copy: pause 40"), held.index("copy: the stick was seen at 1 looks"))
        self.assertLess(held.index("copy: the stick was seen at 1 looks"), held.index("copy: report"))   # the plan went on to its next line
        self.assertIn("copy: the stick is there again after", log)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows].count("stick-seen-for-a-moment"), 1)
        self.assertIn("report.txt", got)

    def test_a_session_that_is_over_between_two_lines_ends_the_plan_though_no_line_waits(self):
        # No "pause" and no "wait" in this plan: the look for the stick is made in front of every line as well.
        a_unit(self.unit, session_after=1)
        self.unit.line("display")
        stick = self.stick(hold="away 60\n" + "planes\n" * 12 + "report\nstick 60\n")
        self.unit.line("goes 8")
        self.unit.line("again 6")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertIn('copy: the stick is there again before the plan came to its line "stick": the phone session is over', log)
        held = log[log.index("copy: using the plan for the hold"):]
        self.assertLess(held.count("copy: planes"), 12)
        self.assertNotIn("copy: report", held)
        self.assertNotIn("copy: stick 60", held)

    def test_a_plan_that_ended_with_a_restore_line_still_ahead_has_its_way_back_made_though_an_earlier_one_was_carried_out(self):
        # The plan moves the plane, puts it back, and moves it once more; the session ends before its second "restore".
        a_unit(self.unit, session_after=1)
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")
        self.unit.line("display-writes 4")
        move = "plane 4 from 748,480 to 748,848 top 64"
        stick = self.stick(hold="away 60\n" + move + "\nrestore\n" + move + "\npause 600\nrestore\nstick 60\nreport\n")
        (stick / "RIDGE" / "write.txt").write_text("")
        self.unit.line("goes 8")
        self.unit.line("again 6")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        self.assertEqual(log.count("planes: plane 4 was shown 748 by 480 at 10,414 and is shown 748 by 848 at 10,64 now"), 2)
        self.assertIn('copy: the plan ended before its line "restore": the way back is made now', log)
        self.assertEqual(log.count("planes: plane 4 is put back: shown 748 by 480 at 10,414"), 2)
        self.assertLess(log.index("the phone session is over"), log.rindex("planes: plane 4 is put back"))
        self.assertFalse((self.data() / "planes.txt").exists() and b"plane 4" in (self.data() / "planes.txt").read_bytes())

    def test_what_was_changed_for_the_moved_plane_goes_back_while_the_session_still_runs_when_the_car_sets_the_plane_anew(self):
        # The readings of the "stick" line look at the plane this plan needed moved. The car puts the plane back to its own
        # size in the middle of the session: the numbers that were changed for the moved plane are put back at that
        # reading, and not when the cable comes out a long while later.
        change = "change Phone.exe find 748,480,134,86,8,60 places 1-4 put 748,480,135,87,8,60"
        stick = self.front_unit("away 60\nplane 4 from 748,480 to 748,848 top 64\nneeds plane 4\n" + change + "\nstick 60 planes 2\nrestore\nreport\n")
        (stick / "RIDGE" / "write.txt").write_text("")
        self.unit.line("display-writes 4")
        self.unit.line("display-sets 4 748 480 10 414 5")            # reads 1 and 2 are the move's, 3 the "needs" line's, 4 the first reading's
        self.unit.plant(self.PHONE, 0x40100, 748, 480, 134, 86, 8, 60)
        self.unit.expects_writes(self.PHONE, 0x40108, 0x40110)
        self.unit.line("again 60")
        code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
        self.clean(log)
        written = [int(v, 16) for v in re.findall(r"stand-in: a word is written into Phone.exe \(0d000001\) at 4010[8c]: ([0-9a-f]{8})", log)]
        self.assertEqual(written, [135, 87, 86, 134])
        self.assertIn("words that were changed for it are put back now", log)
        self.assertLess(log.index("words that were changed for it are put back now"), log.index("copy: the stick is there again after"))
        self.assertLess(log.rindex("stand-in: a word is written into Phone.exe"), log.index("copy: the stick is there again after"))
        self.assertIn("no later line of this plan changes memory or moves a plane", log)

    # ---- "stick SECONDS planes EVERY front NAME": a reading at the word of the program's face ----

    PHONE = 0x0D000001

    def front_unit(self, hold: str) -> Path:
        a_unit(self.unit, session_after=1)
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")
        # A program with a stretch of its own, as "own" copies it: in use to 44000, set aside to 46000.
        self.unit.program(self.PHONE, "Phone.exe", readable=[(0x11000, 0x30000), (0x40000, 0x44000)], extent=0x20000)
        self.unit.library(self.PHONE, "lib.dll", 0x40100000, 0x4000)
        self.unit.alloc(self.PHONE, 0x40000, 0x46000)
        stick = self.stick(hold=hold)
        self.unit.line("goes 8")
        return stick

    def front_word(self, state: int, hole: int, count: int, ahead_ms: int = 0) -> None:
        """The word a face of the program leaves for the work, as the program writes it, with the system's time of this moment
        (or a time that is ahead of it: a word left in an earlier life of the unit, whose clock stood further on then)."""
        ticks = (ctypes.windll.kernel32.GetTickCount() + ahead_ms) & 0xFFFFFFFF
        body = f"ridge front 1\nstate {state}\nhole {hole}\ncount {count}\nticks {ticks}\n".encode()
        path = self.data() / "front.txt"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(body + b"end %08x\n" % zlib.crc32(body))

    def held_log(self) -> str:
        logs = list((self.data() / "hold").glob("*/ridge.log")) if (self.data() / "hold").exists() else []
        return logs[0].read_text(encoding="utf-8", errors="replace") if logs else ""

    def wait_for(self, text: str, seconds: float = 60) -> None:
        until = time.time() + seconds
        while text not in self.held_log():
            self.assertLess(time.time(), until, "the log never said: " + text)
            time.sleep(0.05)

    def working(self) -> bool:
        # The mark of the working copy, by the made-up unit's own name for it (tests/standin.c): there while that copy lives.
        look = ctypes.windll.kernel32.OpenEventW
        look.restype = ctypes.c_void_p
        look.argtypes = [ctypes.c_uint, ctypes.c_int, ctypes.c_wchar_p]
        handle = look(0x00100000, 0, "RidgeLauncherWorking-%08x" % zlib.crc32(str(self.unit.folder).encode("utf-16-le")))
        if handle:
            close = ctypes.windll.kernel32.CloseHandle
            close.argtypes = [ctypes.c_void_p]
            close(handle)
        return bool(handle)

    @contextlib.contextmanager
    def started_while_the_test_goes_on(self):
        """The program started as the car starts it, while the test does things of its own: inside the "with" the working
        copy lives through its session, and when the "with" is left the test waits for that copy to end. What was printed
        is in self.printed afterwards."""
        (self.unit.folder / "standin.txt").write_text("\n".join(self.unit.lines) + "\n", encoding="utf-8")
        printed = self.unit.folder / "printed.txt"
        with open(printed, "wb") as out:
            running = subprocess.Popen([str(support.STANDIN), "--unit", str(self.unit.folder), "--stay-ms", "200", *FAST, "--back-ms", "60000",
                                        *self.unit.AS_THE_CAR_STARTS_IT], stdout=out, stderr=subprocess.STDOUT)
            try:
                yield
                # The start the car made has long ended; the working copy goes on until the stick is back and everything is brought out.
                until = time.time() + 170
                while self.working():
                    self.assertLess(time.time(), until, "the working copy never ended")
                    time.sleep(0.1)
                time.sleep(0.5)
            finally:
                if running.poll() is None:
                    running.kill()
                if self.working():
                    # The working copy is no child of this test: found by the made-up unit's folder in its start line, and ended.
                    subprocess.run(["powershell", "-NoProfile", "-Command",
                                    "Get-CimInstance Win32_Process -Filter \"Name='ridge-standin.exe'\" | Where-Object { $_.CommandLine -like '*"
                                    + self.unit.folder.name + "*' } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force }"],
                                   capture_output=True, timeout=60)
        self.printed = printed.read_text(encoding="utf-8", errors="replace")

    def test_at_a_word_from_the_face_the_planes_are_read_at_once_and_what_the_named_program_holds_is_copied_once(self):
        # The program's face, shown by another start during the session, says where it stands. The work cannot know
        # beforehand when that is; it looks for the word once a second. Here the test writes the face's words itself.
        stick = self.front_unit("away 60\nstick 600 planes 500 front Phone.exe\nreport\n")
        self.unit.line("again 80")                                     # the cable comes out a good while later
        with self.started_while_the_test_goes_on():
            self.wait_for("copy: stick 600 planes 500 front Phone.exe")
            self.wait_for("planes: plane 8 is shown")                  # the line's own first reading, with the stick gone
            self.front_word(5, 0, 1001)                                # the face: in its large view
            self.wait_for("copy: the program's face says that its tile is in state 5: the planes are read now")
            self.wait_for("Phone.exe.own")
            self.front_word(5, 1, 1002)                                # ... and now with a part of it left undrawn
            self.wait_for("copy: the program's face says that its tile is in state 5, with a part of its large view left undrawn")
            self.front_word(3, 0, 1003)                                # back in the tile
            self.wait_for("copy: the program's face says that its tile is in state 3: the planes are read now")
        log = self.printed
        self.clean(log)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[4] for row in rows if row[0] == "front"],
                         ["the face: its tile in state 5, hole 0", "the face: its tile in state 5, hole 1", "the face: its tile in state 3, hole 0"])
        # A reading of all eight planes behind each word, besides the line's own first one; and one copy of what the program holds.
        first = [i for i, row in enumerate(rows) if row[0] == "front"]
        for at in first:
            self.assertEqual([row[4][:8] for row in rows[at + 1:at + 9]], ["plane %d:" % n for n in range(1, 9)])
        self.assertEqual(len([name for name in got if name.startswith("memory/Phone.exe.own-0d000001/")]), 1)
        self.assertEqual(log.count("copy: reading Phone.exe.own"), 1)
        self.assertNotIn("the display driver writes", log)
        self.assertEqual(log.count("stand-in: the display driver is opened"), log.count("stand-in: the display driver is closed"))

    def test_a_word_the_face_wrote_in_this_session_before_the_line_began_is_acted_on_at_the_lines_first_look(self):
        # The driver opens the program's large view while the plan is still on its way to the "stick" line (in the car that
        # way takes a minute and more). That word is news for the line, though it stood there when the line began.
        stick = self.front_unit("away 60\npause 100\nstick 600 planes 500 front Phone.exe\nreport\n")
        self.unit.line("again 160")
        with self.started_while_the_test_goes_on():
            self.wait_for("copy: pause 100")
            self.front_word(5, 0, 2001)
            self.wait_for("copy: stick 600 planes 500 front Phone.exe")
            self.wait_for("copy: the program's face says that its tile is in state 5: the planes are read now")
            self.wait_for("Phone.exe.own")
        log = self.printed
        self.clean(log)
        self.assertLess(log.index("copy: pause 100"), log.index("copy: the program's face says that its tile is in state 5"))
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[4] for row in rows if row[0] == "front"], ["the face: its tile in state 5, hole 0"])
        self.assertEqual(len([name for name in got if name.startswith("memory/Phone.exe.own-0d000001/")]), 1)

    def test_a_word_of_the_face_that_stood_there_before_the_line_began_is_not_acted_on(self):
        # Left by a face of an earlier session, in this life of the unit or in an earlier one: the unit's clock begins at
        # nought with every start, so the word's own time may well be later than this session's (here: ten minutes ahead).
        for ahead in (0, 600000):
            with self.subTest(ahead_ms=ahead):
                self.setUp()
                stick = self.front_unit("away 60\nstick 60 planes 500 front Phone.exe\nreport\n")
                self.front_word(5, 1, 77, ahead_ms=ahead)
                self.unit.line("again 40")
                code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
                self.clean(log)
                self.assertNotIn("copy: the program's face says", log)
                self.assertNotIn("Phone.exe.own", log)
                self.assertIn("copy: the stick is there again after", log)
                self.unit.close()

    def test_the_word_front_may_stand_alone_or_with_two_names_and_no_more(self):
        for tail, good in (("front", True), ("front Phone.exe", True), ("front Phone.exe DiPO.exe", True), ("front A.exe B.exe C.exe", False),
                           ("front " + "x" * 90, False), ("frontal", False)):
            with self.subTest(tail=tail):
                self.setUp()
                stick = self.front_unit("away 60\nstick 60 planes 500 " + tail + "\nreport\n")
                self.unit.line("again 20")
                code, log, out = self.unit.start(*FAST, "--back-ms", "60000")
                got = self.brought(stick)
                rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
                self.assertEqual("unknown-line" in [row[0] for row in rows], not good, rows)
                self.unit.close()

    def test_no_session_in_the_time_given_is_said_and_nothing_of_another_program_is_read(self):
        a_unit(self.unit, session_after=None)
        stick = self.stick(hold="wait DipoSourceFilter.dll 1\nmemory DipoSourceFilter.dll\n")
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertRegex(log, r"copy: DipoSourceFilter.dll was not loaded in any program in \d+ s and \d+ looks")
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows], ["waited-in-vain", "not-loaded"])
        self.assertFalse(any(name.startswith("memory/") for name in got))
        self.assertEqual(self.held_files(), [])

    def test_without_hold_txt_nothing_is_made_in_the_unit(self):
        a_unit(self.unit)
        stick = self.stick(hold=None)
        before = support.tree_state(self.unit.root, skip=stick)
        folders = {str(p) for p in self.unit.root.rglob("*") if p.is_dir() and stick not in p.parents and p != stick}
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertNotIn("job: hold", log)
        self.assertNotIn("hold.txt", log)
        self.assertEqual(support.tree_state(self.unit.root, skip=stick), before)
        self.assertEqual({str(p) for p in self.unit.root.rglob("*") if p.is_dir() and stick not in p.parents and p != stick}, folders)

    def test_when_the_unit_does_not_say_there_is_room_nothing_is_held(self):
        a_unit(self.unit)
        stick = self.stick()
        self.unit.line('volume "\\HDD3" 100000000 1000000')                          # less free than the program asks for before it writes there
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertIn("job: no folder could be made in the hold: the system does not say there is room, or the hold is as full as it may be", log)
        self.assertEqual(self.held_files(), [])
        self.assertFalse((self.data() / "hold").exists())

    def test_after_a_run_that_was_cut_short_the_session_part_is_left_out(self):
        a_unit(self.unit)
        stick = self.stick(again=2)
        first = stick / "RIDGE" / "out" / "20260101-000000"
        first.mkdir(parents=True)
        (first / "ridge.log").write_text("x")
        (first / "handing.txt").write_text("took the work on\r\n")
        (first / "work.txt").write_text("started\r\n")                               # it began, and it left no word about an end
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertIn("did not reach its end: this one asks nothing about other programs or about windows", log)
        self.assertNotIn("job: hold", log)
        self.assertNotIn("hold.txt", log)
        self.assertEqual(self.held_files(), [])

    def test_a_wait_line_must_name_a_library_and_a_number_of_seconds(self):
        a_unit(self.unit)
        stick = self.stick(hold="wait\nwait DipoSourceFilter.dll\nwait DipoSourceFilter.dll soon\nreport\n")
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        got = self.brought(stick)
        rows = [line.split("\t") for line in got["files.tsv"].decode("utf-8").splitlines()[1:]]
        self.assertEqual([row[0] for row in rows], ["unknown-line", "unknown-line", "unknown-line"])


class TheGuard(Held):
    """A fault of the program's own ends the program, with a line, and nothing else."""

    def test_a_fault_in_the_work_ends_the_program_with_a_line_and_the_next_start_keeps_to_files(self):
        a_unit(self.unit)
        stick = self.stick(hold=None, plan="file \\SD2\\APL\\DiPO.exe\nfile \\SD\\PartNumber\\PartNumber3.bin\nmemory DipoClient.dll\n", again=2)
        self.unit.line("crash 3")                                                    # the third read of a file, in the middle of the first copy
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertIn("stand-in: a fault is made on purpose at read 3", log)
        self.assertRegex(log, r"FAULT of kind c0000005 at [0-9a-f]+: the program ends itself here")
        self.assertIn("stand-in: the program ends itself with code 3", log)
        self.assertNotIn("job: ended", log)                                          # the work never got that far
        work = self.unit.outs[1]
        self.assertEqual((work / "ended.txt").read_bytes(), b"cut short by a fault\r\n")
        on_stick = (work / "ridge.log").read_text(encoding="utf-8")
        self.assertIn("FAULT of kind c0000005", on_stick.rstrip().splitlines()[-1])  # the line is the last one on the stick
        # The mark was let go of: the next touch is not kept out, counts the cut run, and keeps to files.
        self.unit.lines = [line for line in self.unit.lines if not line.startswith("crash ")]
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertIn("did not reach its end: this one asks nothing about other programs or about windows", log)
        self.assertIn("job: ended in state 2", log)
        rows = [r[0] for r in support.rows(out)]
        self.assertIn("left-out-after-a-cut-run", rows)

    def test_every_start_says_whether_it_is_guarded(self):
        a_unit(self.unit)
        self.stick(hold=None)
        code, log, out = self.unit.start(*FAST)
        self.assertEqual(log.count("a fault of this program's own ends the program and nothing else: the system tells it first"), 2)
        self.assertNotIn("NOT GUARDED", log)


class TheShow(Held):
    """RIDGE\\show.txt: the attempt to show a number on the tile, by a start that has nothing else to do.

    The library the attempt goes through exists only on a unit, so what can be tried here is
    everything around it: when the attempt is made, what it leaves on the stick, and when it is
    not made any more."""

    def done(self, show: bool = True, hold: str | None = None) -> Path:
        a_unit(self.unit)
        stick = self.stick(hold=hold)
        if show:
            (stick / "RIDGE" / "show.txt").write_text("")
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertIn("job: ended in state 2", log)
        self.assertNotIn("show:", log)                                               # the start that does the work shows nothing
        return stick

    def test_the_attempt_is_made_after_the_work_three_times_at_most_and_says_where_it_stopped(self):
        stick = self.done()
        before = support.tree_state(self.unit.root, skip=stick)
        for attempt in (1, 2, 3):
            code, log, out = self.unit.start(*FAST)
            self.clean(log)
            self.assertEqual(code, 0, log)
            for expected in (f"this start tries to show a number on its tile (attempt {attempt} of at most 3 with this stick)",
                             "show: the car handed this program 5 words", "show: loading QtVictoriaIF.dll",
                             "show: the library is not there, or the system would not load it: nothing is tried",
                             "leaving, code 0"):
                self.assertIn(expected, log)
            self.assertNotIn("second copy", log)                                     # the start does it itself, and no work
            self.assertNotIn("job:", log)
            self.assertEqual(sorted(p.name for p in out.iterdir()), ["ridge.log", "showing.txt", "shown.txt"])
            self.assertEqual((out / "shown.txt").read_bytes(), b"the attempt stopped early; the log says where\r\n")
        code, log, out = self.unit.start(*FAST)
        self.assertIn("the work is done and on this stick: nothing is started", log)
        self.assertNotIn("show:", log)
        self.assertEqual(support.tree_state(self.unit.root, skip=stick), before)     # nothing in the unit was touched

    def test_an_attempt_that_did_not_come_to_its_end_is_the_last_one_with_that_stick(self):
        stick = self.done()
        cut = stick / "RIDGE" / "out" / "20260101-000000"
        cut.mkdir(parents=True)
        (cut / "ridge.log").write_text("x")
        (cut / "showing.txt").write_text("an attempt to show began here\r\n")       # and no word about its end
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertIn("an earlier attempt to show did not come to its end: no more are made with this stick", log)
        self.assertIn("the work is done and on this stick: nothing is started", log)
        self.assertNotIn("show:", log)

    def test_without_show_txt_no_attempt_is_made(self):
        self.done(show=False)
        code, log, out = self.unit.start(*FAST)
        self.assertIn("the work is done and on this stick: nothing is started", log)
        self.assertNotIn("show", log)

    def test_before_the_work_is_done_no_attempt_is_made(self):
        a_unit(self.unit)
        stick = self.stick(hold=None, again=2)
        (stick / "RIDGE" / "show.txt").write_text("")
        first = stick / "RIDGE" / "out" / "20260101-000000"
        first.mkdir(parents=True)
        (first / "ridge.log").write_text("x")
        (first / "handing.txt").write_text("took the work on\r\n")
        (first / "work.txt").write_text("started\r\n")                             # a piece of work that did not reach its end
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertNotIn("show:", log)
        self.assertIn("job: ended in state 2", log)                                  # the second try at the work, and nothing else

    def test_what_is_held_is_brought_out_before_any_attempt(self):
        a_unit(self.unit)
        stick = self.stick()
        (stick / "RIDGE" / "show.txt").write_text("")
        self.unit.line("session 6")
        code, log, out = self.unit.start(*FAST, "--back-ms", "400")
        self.clean(log)
        self.assertTrue(self.held_files())
        self.unit.lines = [line for line in self.unit.lines if not line.startswith("session ")]
        code, log, out = self.unit.start(*FAST)
        self.clean(log)
        self.assertIn("bring: done; 0 files of 0 kB are still held", log)
        self.assertNotIn("show:", log)                                               # this start had something else to do
        code, log, out = self.unit.start(*FAST)
        self.assertIn("this start tries to show a number on its tile (attempt 1 of at most 3 with this stick)", log)


if __name__ == "__main__":
    unittest.main()
