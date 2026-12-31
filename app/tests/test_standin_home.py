# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The program with no stick in the car (from version 0.10): "at home".

Until version 0.10 a start that found no stick did nothing and wrote nothing. From this version it does by itself what the
stick's plans told the versions before to do (docs/plans/2026-12-31-version-0.10-design.md, sections 3 to 5): the start the
car made judges the record of starts, proves the guard against the program's own faults once for each installing, starts a
working copy, and shows the page; the working copy carries out the plan that is built in (restore, home, restore), into a
folder of its own in the hold. Run here against the made-up unit (tests/standin.c), as every start is.

What is tried:
  - the start itself, and that nothing outside the program's own data folder is touched by it;
  - the guard against a start that takes the unit down again and again (src/home.c): the record of starts, what counts, the
    rest after two in a row, the driver's word that ends it;
  - the settings: both off, one off, a switch turned on the page;
  - the page: which sentence it says, as one number, and the tile's two lines;
  - a stick with a folder RIDGE that is put in while the program runs so: the work ends, and the stick gets what the unit holds;
  - the logs' bound: the folders of starts without a stick are trimmed, and no other folder of the hold is.

What this cannot show: that the car starts the program by itself about a minute after the unit's own start (verified in the
logs of T-0021 and T-0022), that the car takes an asking for the large view that no touch began, and what a unit that goes
down looks like to the program (the tests write the record such a start would have left).

    python -m unittest app.tests.test_standin_home
"""
from __future__ import annotations

import json
import re
import shutil
import sys
import unittest
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402

FAST = ("--wait-ms", "30", "--look-ms", "20", "--beat-ms", "300", "--healthy-ms", "50")
AREA = "8 320 748 576"            # where the car lets the app draw when its tile is large (test T-0011)
QML = ("main.qml", "Home.qml", "Tokens.js")
DATA = "\\HDD3\\Qt\\0x48410002\\data"
LONG_AGO = 4_000_000_000          # a count of milliseconds no PC's count has reached: a record with it is of an earlier stretch of the unit being up
SAYS = {"connect": 0, "map next": 1, "cable": 2, "off": 3, "paused": 4, "unknown car": 5, "connected": 6, "stick": 7}


def a_record(head: str, **fields: int) -> bytes:
    """A record as the program writes its small records (src/home.c): the head, a count, the fields, and the checksum."""
    text = head + "\n" + "".join(f"{name} {value}\n" for name, value in fields.items())
    return (text + f"end {zlib.crc32(text.encode()):08x}\n").encode()


def read_record(path: Path) -> dict:
    text = path.read_text()
    return {name: int(value) for name, value in re.findall(r"(?m)^(\w+) (\d+)$", text)}


class Home(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not support.STANDIN.exists():
            raise unittest.SkipTest("build first: python app/build.py standin")

    def setUp(self):
        self.unit = support.Unit()
        self.addCleanup(self.unit.close)
        self.data = self.unit.real(DATA)

    def a_car(self, *car: str, qt: bool = True) -> None:
        """A unit with no stick, the program's picture beside the program, and a car that does what the lines say."""
        for name in QML:
            shutil.copyfile(support.STANDIN.parent / name, self.unit.real(self.unit.APP) / name)
        if qt:
            self.unit.line("qt")
        for line in car or ("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 60"):
            self.unit.line("car " + line)

    def starts(self, failed: int, safe: int, ticks: int = LONG_AGO, unit: int = 0, gone: int = 0) -> None:
        """The record of starts as an earlier start left it."""
        self.data.mkdir(parents=True, exist_ok=True)
        (self.data / "home.txt").write_bytes(a_record("ridge home 1", count=1, failed=failed, unit=unit, ticks=ticks, safe=safe, gone=gone))

    def settings(self, full: int, map_: int, ended: int = 0) -> None:
        self.data.mkdir(parents=True, exist_ok=True)
        (self.data / "settings.txt").write_bytes(a_record("ridge settings 1", count=1, full=full, map=map_, ended=ended))

    def proven(self) -> None:
        self.data.mkdir(parents=True, exist_ok=True)
        (self.data / "proving.txt").write_text("a made fault began here\r\n")
        (self.data / "proven.txt").write_text("the guard held\r\n")

    def newest(self, name: str) -> dict:
        """The newest whole one of a record's two files."""
        found = [read_record(self.data / f) for f in (name + ".txt", name + ".2.txt") if (self.data / f).exists()]
        return max(found, key=lambda record: record.get("count", 0)) if found else {}

    def pictures(self, log: str) -> list[dict]:
        return [json.loads(line) for line in re.findall(r"stand-in: qt: context ridgeData = (\{.*?\})\r?\n", log)]

    def lists(self) -> str:
        """What the working copies' plans wrote in their lists, in the hold."""
        return "".join(p.read_text(encoding="utf-8", errors="replace") for p in sorted((self.data / "hold").glob("*/files.tsv")))

    def start(self, *more: str, timeout: int = 120) -> str:
        code, log, _ = self.unit.start(*FAST, *more, timeout=timeout)
        self.assertEqual(code, 0, log)
        self.assertNotIn("VIOLATION", log)
        self.assertNotIn("HARM", log)
        return log


class TheStart(Home):
    def test_a_start_without_a_stick_shows_the_page_and_starts_the_work(self):
        self.a_car()
        before = support.tree_state(self.unit.root)
        log = self.start()
        self.assertIn("started by the car's interface with no stick in the car: the program is at home", log)
        self.assertIn("stand-in: a working copy of the program without a stick is started", log)
        self.assertIn("this is the working copy of a program without a stick", log)
        self.assertIn("copy: home: no stick is in the car", log)
        self.assertLess(log.index("copy: restore"), log.index("copy: home"))            # the way back of whatever an earlier start left comes first
        lists = self.lists()
        for line in ("home: begun", "home: keep: stage 7", "home: second: step 5", "home: ended (asked to stop)"):
            self.assertIn(line, lists)
        shown = self.pictures(log)
        self.assertTrue(shown and all(p["home"] == 1 for p in shown))
        self.assertEqual(shown[-1]["says"], SAYS["connect"])
        self.assertEqual((shown[-1]["sfull"], shown[-1]["smap"]), (1, 1))               # no settings yet: both on
        self.assertIn("stand-in: qt: tile texts [Koble til telefonen]", log)
        # Nothing outside the program's own data folder is made, changed or removed.
        after = support.tree_state(self.unit.root)
        outside = {name: state for name, state in after.items() if "\\data\\" not in "\\" + name + "\\"}
        self.assertEqual(outside, before)

    def test_the_page_is_shown_at_a_touch_though_the_car_says_twice_that_the_tile_will_change(self):
        """Seen by the third reader of 2026-12-31 in the logs of T-0022 and T-0014: at a start by a touch the car says "will
        change" twice for one "has changed" (0 to 3, then 3 to 3). The second word made the state before read as the large
        tile already, and nothing was shown there until the tile had been made small and large again, seconds later."""
        self.a_car("qml ready", f"will 3 {AREA}", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 60")
        self.proven()
        log = self.start()
        self.assertEqual(log.count("face: the tile will change from 0 to 3"), 2, log)   # said twice, and one change: still from where it began
        self.assertIn("face: the tile has changed from 0 to 3", log)
        self.assertEqual(self.pictures(log)[-1]["shown"], 1, log)
        self.assertIn('face: answered "has changed" with 0', log)                       # as for any coming into the large tile, once it is drawn

    def test_the_work_gathers_nothing(self):
        """A car that is only driven: no report, no lists, no copy of anything."""
        self.a_car()
        self.start()
        names = sorted({p.name for p in (self.data / "hold").rglob("*") if p.is_file()})
        self.assertEqual(names, ["at-home.txt", "ended.txt", "faced.txt", "faceleft.txt", "facing.txt", "files.tsv", "ridge.log"])

    def test_the_guard_against_the_programs_own_faults_is_proven_once_for_each_installing(self):
        self.a_car()
        first = self.start()
        self.assertIn("before the first face without a stick the guard is proven", first)
        self.assertIn("stand-in: a copy of the program that faults on purpose is started", first)
        self.assertTrue((self.data / "proven.txt").exists())
        second = self.start()
        self.assertNotIn("faults on purpose", second)
        self.assertIn("the program is at home", second)
        self.assertIn("stand-in: qt: view shown", second)                               # and the page is shown, by the word the first start left
        self.assertIn("a working copy of the program without a stick is started", second)

    def test_a_proof_that_did_not_come_to_its_end_is_the_last(self):
        self.a_car()
        self.data.mkdir(parents=True)
        (self.data / "proving.txt").write_text("a made fault began here\r\n")
        log = self.start()
        self.assertIn("an earlier proof of the guard without a stick did not come to its end", log)
        self.assertIn("no face is shown, and nothing is done", log)
        self.assertNotIn("a working copy of the program without a stick is started", log)
        self.assertNotIn("stand-in: qt: view shown", log)

    def test_without_the_cars_qt_the_work_is_done_all_the_same(self):
        """The page is one thing and the work another: a start whose face cannot be shown has started the working copy."""
        self.a_car(qt=False)
        log = self.start()
        self.assertIn("no face was shown", log)
        self.assertIn("home: keep: stage 7", self.lists())


class TheGuard(Home):
    """A program that the car starts by itself at every drive must not be able to take the unit down at every drive."""

    def test_the_first_start_writes_a_record_that_is_not_yet_lived_through(self):
        """Seen where the start does not come to its end in order: something inside the car's library faults under the face, and
        the program ends itself there. (A start that ends in order says that its moment is lived through: the tests below.)"""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 40", "fault")
        self.proven()
        self.settings(0, 0)
        code, log, _ = self.unit.start(*FAST, "--wait-ms", "2000")                      # (the risky minute is twelve seconds here)
        self.assertEqual(code, 3, log)                                                  # the program ended itself
        self.assertIn("home: no record of earlier starts without a stick", log)
        record = self.newest("home")
        self.assertEqual((record["failed"], record["safe"]), (0, 0))
        self.assertGreater(record["ticks"], 0)

    def test_a_working_copy_that_ends_in_order_before_its_minute_says_that_the_moment_is_lived_through(self):
        self.a_car()
        log = self.start("--home-longest-ms", "2500", "--wait-ms", "2000")              # (the risky minute is twelve seconds; the working copy outlives the face)
        self.assertNotIn("its risky moment is lived through", log)                      # a working copy was left behind: the record is that copy's to write
        self.assertIn("home: ended (asked to stop)", self.lists())
        self.assertEqual((self.newest("home")["failed"], self.newest("home")["safe"]), (0, 1))

    def test_a_working_copy_that_ends_out_of_order_twice_makes_the_program_rest_and_one_more_makes_the_way_back(self):
        """The second reader of 2026-12-31, finding B4. A working copy that ends on a fault of its own does not take the unit
        down, so no start counted it, and it was started anew four times by every face. Now each such ending counts as a start
        that failed; after two in a row the program rests, and one more working copy only puts back what was changed."""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 50 60")    # the face lives three seconds
        self.proven()
        code, log, _ = self.unit.start(*FAST, "--home-fault-look", "3", "--home-again-ms", "300", "--home-longest-ms", "4000")
        self.assertEqual(code, 0, log)
        self.assertEqual(log.count("copy: home: (for the tests) a fault on purpose at look 3"), 2, log)
        self.assertIn("counted as a start that failed, 1 in a row", log)
        self.assertIn("counted as a start that failed, 2 in a row", log)
        self.assertIn("home: the program rests until the driver asks it to start again: one more working copy is started, which only puts back what "
                      "was changed", log)
        self.assertIn("the record of starts says that the program rests (2 failed in a row): this copy puts back what was changed and does nothing else", log)
        self.assertEqual(log.count(": a working copy is started"), 3, log)              # the first, the one after it, and the one for the way back
        # That last one is handed the word for it, in front, where the program's own words are read (the fourth reader of
        # 2026-12-31, finding 3: behind the car's five words nothing is read), and its ending is nothing to count.
        self.assertIn("stand-in: a working copy of the program without a stick is started, with the word to make the way back and nothing else", log)
        self.assertIn("home: the working copy that only made the way back has ended", log)
        self.assertNotIn("3 in a row", log)
        # Each is judged when it has been gone for a while (five seconds in a car; here the 300 ms given), never at the first look
        # that misses it: a unit that is going down takes its programs one after another.
        gone = [float(m) for m in re.findall(r"(?m)^ *(\d+\.\d+)  home: the working copy is gone", log)]
        faults = [float(m) for m in re.findall(r"(?m)^ *(\d+\.\d+)  copy: home: \(for the tests\) a fault on purpose", log)]
        self.assertEqual((len(gone), len(faults)), (2, 2), log)
        self.assertEqual((self.newest("home")["failed"], self.newest("home")["safe"]), (2, 1))
        self.assertEqual(self.pictures(log)[-1]["says"], SAYS["paused"])
        self.assertEqual(self.lists().count("home: begun"), 2)                          # the third copy's plan has no line "home"
        log = self.start()                                                              # the start after it rests, and starts nothing
        self.assertIn("home: 2 failed starts in a row now: the program rests", log)
        self.assertNotIn("a working copy is started", log)

    def test_a_working_copy_that_goes_a_moment_before_the_face_does_is_not_counted_by_it(self):
        """When the unit goes down its programs go one after another. A face that outlives the working copy by a moment must not
        count a failed start that was none: a copy that is gone is judged when it has been gone for a while (five seconds in a
        car; three here), and a face on its way out says nothing of one that went in these last moments."""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 16 60")    # the face lives about a second
        self.proven()
        code, log, _ = self.unit.start(*FAST, "--wait-ms", "2000", "--home-fault-look", "1", "--home-again-ms", "3000")
        self.assertEqual(code, 0, log)
        self.assertIn("copy: home: (for the tests) a fault on purpose at look 1", log)
        self.assertNotIn("counted as a start that failed", log)
        self.assertNotIn("the working copy has ended in order", log)
        self.assertNotIn("its risky moment is lived through", log)                      # nor does the face speak for a copy it knew
        self.assertEqual((self.newest("home")["failed"], self.newest("home")["safe"]), (0, 0))

    def test_the_working_copy_that_follows_a_counted_ending_begins_with_a_risky_moment_of_its_own(self):
        """The third reader of 2026-12-31, finding 1: the first line of the copy that follows is the way back for what the copy
        that went left changed, the first thing written into the car's phone program after the fault. Its start is written
        as a risky moment before it is started. Here it goes out of order as well, in the face's last moments, and nobody
        judges it: the record says one failed start and "not lived through", and a start that finds it so in a later stretch
        of the unit being up counts two and rests."""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 16 60")    # the face lives about a second
        self.proven()
        code, log, _ = self.unit.start(*FAST, "--wait-ms", "2000", "--home-fault-look", "1", "--home-again-ms", "600")
        self.assertEqual(code, 0, log)
        self.assertEqual(log.count("counted as a start that failed, 1 in a row"), 1, log)
        self.assertNotIn("counted as a start that failed, 2 in a row", log)             # the second copy went in the face's last moments
        left = self.newest("home")
        self.assertEqual((left["failed"], left["safe"], left["gone"]), (1, 0, 2))       # one counted; the second said by the copy itself, and not counted yet
        self.assertNotIn("its risky moment is lived through", log)
        # The start after it counts that second one, in this same stretch of the unit being up as in any later one: two in a
        # row, and the program rests.
        log = self.start("--home-longest-ms", "200")
        self.assertIn("home: the record of the start before this one: 1 failed in a row; its last risky moment was not lived through, in this stretch", log)
        self.assertIn("home: 2 failed starts in a row now: the program rests", log)

    def test_a_counted_ending_is_counted_once_whether_the_face_stays_or_leaves(self):
        """The fourth reader of 2026-12-31, finding 1. One working copy goes out of order and the car ends the face soon after
        (both switches are turned off here before the copy is judged, so that no working copy follows it). The record says one
        failed start, written as over: left "not lived through", it was counted once more by the next drive's start, and one
        fault of a working copy rested the program with the unit never having gone down."""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 3 60", "qml fulloff", "qml mapoff", "ticks 14 60")
        self.proven()
        code, log, _ = self.unit.start(*FAST, "--wait-ms", "2000", "--home-fault-look", "1", "--home-again-ms", "500")
        self.assertEqual(code, 0, log)
        self.assertEqual(log.count("counted as a start that failed, 1 in a row"), 1, log)
        self.assertEqual(log.count(": a working copy is started"), 1, log)              # none follows: both switches are off
        self.assertEqual((self.newest("home")["failed"], self.newest("home")["safe"], self.newest("home")["gone"]), (1, 1, 1))
        # A start in a later stretch of the unit being up takes the count as it stands: one, and the work goes on.
        record = self.newest("home")
        self.starts(failed=record["failed"], safe=record["safe"], gone=record["gone"])
        (self.data / "home.2.txt").unlink(missing_ok=True)
        self.settings(1, 1)
        log = self.start("--home-longest-ms", "200")
        self.assertIn("home: 1 failed starts in a row now", log)
        self.assertNotIn("the program rests", log)

    def test_a_record_of_starts_that_can_neither_be_read_nor_written_makes_the_program_rest(self):
        """The second reader of 2026-12-31, finding B5, and the fourth, finding 7: the guard is this record, and a program that
        cannot read or write it would never count a start that takes the unit down. (Its two files are made folders here:
        there, and neither to be read nor written. A record that is not there and cannot be written rests the program by the
        line beside this one, which is kept by reading.)"""
        self.a_car()
        self.proven()
        for name in ("home.txt", "home.2.txt"):
            (self.data / name).mkdir(parents=True)
        log = self.start()
        self.assertIn("home: the record of starts is there and cannot be read: the program rests, and starts no working copy", log)
        self.assertNotIn("a working copy is started", log)
        self.assertEqual(self.pictures(log)[-1]["says"], SAYS["paused"])

    def test_a_working_copy_that_came_to_its_end_by_itself_is_not_counted(self):
        """Its own record says that it ended in order (here: asked to stop, which a car never does; in a car: a stick ended it)."""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 50 60")
        self.proven()
        code, log, _ = self.unit.start(*FAST, "--home-fault-look", "40", "--home-again-ms", "300", "--home-longest-ms", "800")
        self.assertEqual(code, 0, log)
        self.assertNotIn("a fault on purpose", log)                                     # each copy is asked to stop before its fortieth look
        self.assertNotIn("counted as a start that failed", log)                         # an end by itself is an end in order
        self.assertIn("home: the working copy has ended in order", log)

    def test_a_start_that_ends_in_order_and_leaves_no_working_copy_has_lived_through_its_moment(self):
        """The second reader of 2026-12-31, finding D1. A start with both switches off starts no working copy; the car ends its
        face before the minute is over. Nothing went down: left as "not lived through", the record made the next start, in the
        next stretch of the unit being up, count a failed start that never was."""
        self.a_car()
        self.settings(full=0, map_=0)
        log = self.start("--wait-ms", "2000")                                           # (the risky minute is twelve seconds: the face ends long before it)
        self.assertNotIn("a working copy is started", log)
        self.assertIn("home: this start ends in order, with the unit up and no working copy left behind: its risky moment is lived through", log)
        self.assertEqual((self.newest("home")["failed"], self.newest("home")["safe"]), (0, 1))
        log = self.start("--wait-ms", "2000")
        self.assertIn("home: 0 failed starts in a row now", log)

    def test_a_program_that_rests_and_is_left_in_order_does_not_climb_to_showing_nothing(self):
        """The same finding: a program that rests starts no working copy, so each of its starts was left "not lived through", and
        it went from two failed starts to four by itself."""
        self.a_car()
        self.starts(failed=2, safe=1)
        for _ in range(3):
            log = self.start("--wait-ms", "2000")
            self.assertIn("home: 2 failed starts in a row now", log)
            self.assertEqual((self.newest("home")["failed"], self.newest("home")["safe"]), (2, 1))

    def test_a_risky_moment_that_is_lived_through_is_said_so(self):
        """A minute after the start (here six looks of 30 ms), by the working copy."""
        self.a_car()
        self.start()
        self.assertEqual(self.newest("home")["safe"], 1)

    def test_a_start_after_which_the_unit_went_down_within_its_risky_minute_counts_and_one_is_not_enough_to_rest(self):
        self.a_car()
        self.starts(failed=0, safe=0)
        log = self.start()
        self.assertIn("its last risky moment was not lived through, in an earlier stretch of the unit being up", log)
        self.assertIn("home: 1 failed starts in a row now", log)
        self.assertIn("a working copy of the program without a stick is started", log)

    def test_two_in_a_row_and_the_program_rests(self):
        self.a_car()
        self.proven()
        self.starts(failed=1, safe=0)
        log = self.start()
        self.assertIn("home: 2 failed starts in a row now: the program rests", log)
        self.assertNotIn("a working copy of the program without a stick is started", log)
        self.assertFalse((self.data / "status.txt").exists())                           # no working copy ran
        shown = self.pictures(log)
        self.assertEqual(shown[-1]["says"], SAYS["paused"])
        self.assertIn("stand-in: qt: tile texts [Ridge er satt p", log)                 # the tile's own two lines say the same
        self.assertEqual(self.newest("home")["failed"], 2)                              # and it stays so: only the driver's word ends the rest

    def test_a_stretch_that_ended_clean_sets_the_count_to_nought_at_the_start_after_it(self):
        """One failed start was counted, and the stretch of the unit being up that followed ended clean: its last risky moment
        was lived through, and no working copy went out of order in it. The start that finds it so forgets the count."""
        self.a_car()
        self.starts(failed=1, safe=1)
        log = self.start("--home-longest-ms", "100")
        self.assertIn("home: 0 failed starts in a row now", log)
        self.assertEqual(self.newest("home")["failed"], 0)

    def test_a_minute_that_is_lived_through_leaves_the_count_as_it_is(self):
        """The fifth reader of 2026-12-31, finding 1. Until the fifth form of the rule, "lived through" set a count under two to
        nought a minute after every start: the count that the drive's own start had just taken over was forgotten before
        the phone was connected, and a unit that went down at every drive when the phone came, later than that minute, was
        counted one each time and never two. Here: one failed start is counted (the record is of this same stretch, so it
        is not counted once more), the start lives through its minute (six looks of 30 ms), and the count is still one."""
        self.a_car()
        self.starts(failed=1, safe=0, ticks=1)
        log = self.start()
        self.assertIn("home: 1 failed starts in a row now", log)
        self.assertEqual((self.newest("home")["failed"], self.newest("home")["safe"]), (1, 1))

    def test_a_unit_that_goes_down_within_a_minute_of_a_phone_at_two_drives_in_a_row_rests_the_program(self):
        """The same finding, as the car would make it: the reader's sequence B. Drive one left "not lived through" (a phone had
        come, and the unit went down within the minute). Drive two's start counts one; it lives through its own minute, a
        phone comes, and the unit goes down again: the record that drive leaves is one failed start, not lived through.
        Drive three's start counts two, and the program rests. (The record that each drive leaves is written by hand here: a
        made-up unit is never switched off.)"""
        self.a_car()
        self.starts(failed=0, safe=0)                                                   # what drive one left
        log = self.start()                                                              # drive two: its start, and its minute lived through
        self.assertIn("home: 1 failed starts in a row now", log)
        left = self.newest("home")
        self.assertEqual((left["failed"], left["safe"]), (1, 1))                        # the count stands though the minute was lived through
        (self.data / "home.2.txt").unlink(missing_ok=True)
        self.starts(failed=left["failed"], safe=0)                                      # ... and then a phone came, and the unit went down within the minute
        log = self.start()                                                              # drive three
        self.assertIn("home: 2 failed starts in a row now: the program rests", log)
        self.assertNotIn("a working copy is started", log)

    def test_a_count_with_a_working_copy_gone_in_the_stretch_before_is_taken_as_it_stands(self):
        """The record of a working copy that went out of order: counted, and written as over with its own word for it ("gone 1":
        src/home.c, home_failed_now). The start that finds it does not set the count to nought, as it does after a clean
        stretch (the third reader of 2026-12-31, finding 1: a working copy that faulted at every drive was then never
        counted twice)."""
        self.a_car()
        self.starts(failed=1, safe=1, gone=1)
        log = self.start("--home-longest-ms", "100", "--wait-ms", "2000")
        self.assertIn("home: the record of the start before this one: 1 failed in a row; its last risky moment was lived through", log)
        self.assertIn("home: 1 failed starts in a row now", log)
        self.assertEqual(self.newest("home")["gone"], 0)                                # a new stretch: nothing has gone in it yet

    def test_a_working_copys_last_word_is_counted_by_the_start_that_finds_it_in_whichever_stretch(self):
        """The fifth reader of 2026-12-31, finding 2: the faulting copy's own word ("gone 2") was counted only by a start in a
        later stretch of the unit being up; a start in the same stretch (the driver touches the tile again) wrote its own
        moment over it, and nobody counted it."""
        for ticks, where in ((1, "this same stretch"), (LONG_AGO, "an earlier stretch")):
            with self.subTest(where):
                self.setUp()
                self.a_car()
                self.starts(failed=0, safe=0, ticks=ticks, gone=2)
                log = self.start("--home-longest-ms", "100", "--wait-ms", "2000")
                self.assertIn("home: 1 failed starts in a row now", log)
                self.assertEqual(self.newest("home")["gone"], 1 if ticks == 1 else 0)   # counted; and in the same stretch, remembered as of it

    def test_one_working_copy_that_went_out_of_order_in_the_drive_before_and_one_in_this_drive_rest_the_program(self):
        """The same finding, the whole of it: the count of the drive before stands, one more working copy goes out of order,
        and that is two in a row."""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 50 60")    # the face lives three seconds
        self.proven()
        self.starts(failed=1, safe=1, gone=1)
        code, log, _ = self.unit.start(*FAST, "--home-fault-look", "3", "--home-again-ms", "300", "--home-longest-ms", "4000")
        self.assertEqual(code, 0, log)
        self.assertEqual(log.count("copy: home: (for the tests) a fault on purpose at look 3"), 1, log)
        self.assertIn("counted as a start that failed, 2 in a row", log)
        self.assertIn("home: the program rests until the driver asks it to start again: one more working copy is started", log)
        self.assertEqual((self.newest("home")["failed"], self.newest("home")["safe"]), (2, 1))
        self.assertEqual(self.pictures(log)[-1]["says"], SAYS["paused"])

    def test_a_working_copy_that_ends_on_a_fault_says_so_itself_when_no_face_is_there_to_count_it(self):
        """The fourth reader of 2026-12-31, finding 6. The copy has lived through its minute (the record says "lived through"),
        and faults later; no face is alive to see it go (here: the car has no Qt, so none was ever shown). Its last word is
        "a risky moment begins", so that the start that finds it in a later stretch of the unit being up counts it."""
        self.a_car(qt=False)
        self.proven()
        code, log, _ = self.unit.start(*FAST, "--home-fault-look", "14")                # the minute is six looks here
        self.assertEqual(code, 0, log)
        self.assertIn("copy: home: (for the tests) a fault on purpose at look 14", log)
        self.assertNotIn("counted as a start that failed", log)
        left = self.newest("home")
        self.assertEqual((left["failed"], left["safe"], left["gone"]), (0, 0, 2))       # said by the copy, and counted by nobody yet

    def test_beside_a_working_copy_that_went_without_a_word_nothing_is_counted_and_nothing_is_started(self):
        """A working copy that was there and is gone, with neither its own last word in the record of starts nor its own record
        of the work saying that it ended, may have been taken by a unit that is going down, which takes its programs one
        after another. A face that outlives it by seconds counts nothing and starts nothing: a working copy started then
        would have its start written down as a risky moment, the unit would be down within the minute, and two drives
        that ended as drives do would rest the program (the sixth reader of 2026-12-31, finding 1). The record stays as the
        copy left it: lived through. (Here the copy faults after its minute and, by a word for the tests, leaves its last
        word out; the face ends between the first asking, a second after the copy went, and the second, two seconds after.)"""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 36 60")    # the face lives a little over two seconds
        self.proven()
        code, log, _ = self.unit.start(*FAST, "--home-fault-look", "12", "--home-fault-silent", "--home-again-ms", "1000", "--home-longest-ms", "4000")
        self.assertEqual(code, 0, log)
        self.assertIn("home: the working copy is gone without a word of its own: nothing is counted and nothing is started now", log)
        self.assertNotIn("counted as a start that failed", log)
        self.assertEqual(log.count(": a working copy is started"), 1, log)
        left = self.newest("home")
        self.assertEqual((left["failed"], left["safe"], left["gone"]), (0, 1, 0))       # what the next start finds: a clean stretch

    def test_a_working_copy_that_went_without_a_word_is_counted_when_the_face_still_lives_long_after(self):
        """The same reader, finding 3: a copy can go without a word and with no unit going down (a fault inside the function that
        is told of faults; its one try at the word meeting a file in use). A face that still lives half a minute after the
        first asking was not in a unit that was going down: the copy is counted then, as any other that went out of order,
        and only then is the next one started. (Half a minute is 300 ms here.)"""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 66 60")    # the face lives four seconds
        self.proven()
        code, log, _ = self.unit.start(*FAST, "--home-fault-look", "3", "--home-fault-silent", "--home-again-ms", "300", "--home-longest-ms", "5000")
        self.assertEqual(code, 0, log)
        self.assertIn("home: the working copy is gone without a word of its own: nothing is counted and nothing is started now", log)
        self.assertIn("home: the working copy that went without a word is still gone, and this start still lives: the unit was not going down", log)
        self.assertIn("counted as a start that failed, 1 in a row", log)
        self.assertIn("counted as a start that failed, 2 in a row", log)
        self.assertIn("home: the program rests until the driver asks it to start again: one more working copy is started", log)
        self.assertEqual((self.newest("home")["failed"], self.newest("home")["safe"]), (2, 1))

    def test_a_start_that_counts_a_working_copys_last_word_to_two_has_the_way_back_made_in_the_same_stretch(self):
        """The sixth reader of 2026-12-31, finding 2. One failed start stands; the working copy faults with no face alive, and its
        last word says so. The driver touches the tile in the same stretch of the unit being up: the start counts the word,
        that is two, and the program rests. What that copy changed stands in the car's phone program with no keeper beside
        it: the one working copy that only puts back what was changed is started all the same. (In a later stretch nothing
        is left to put back, and none is started.)"""
        for ticks, same in ((1, True), (LONG_AGO, False)):
            with self.subTest("this same stretch" if same else "a later stretch"):
                self.setUp()
                self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 16 60")
                self.proven()
                self.starts(failed=1, safe=0, ticks=ticks, gone=2)
                log = self.start("--home-longest-ms", "300")
                self.assertIn("home: a working copy said as its last word that it was ending on a fault of its own, and nobody had counted it: counted here", log)
                self.assertIn("home: 2 failed starts in a row now: the program rests", log)
                self.assertEqual(self.pictures(log)[-1]["says"], SAYS["paused"])
                back = "stand-in: a working copy of the program without a stick is started, with the word to make the way back and nothing else"
                self.assertEqual(log.count(back), 1 if same else 0, log)
                self.assertEqual(log.count(": a working copy is started"), 1 if same else 0, log)
                self.assertNotIn("home: begun", self.lists())                           # no line "home" was carried out: nothing is begun by a program that rests

    def test_a_working_copy_that_never_came_is_counted(self):
        """The system says yes to the start, and no copy ever shows its mark: counted, when it has been so for as long as lies
        between two working copies (half a minute in a car; 300 ms here)."""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 30 60")
        self.proven()
        self.unit.line("deadsecond")
        code, log, _ = self.unit.start(*FAST, "--home-again-ms", "300")
        self.assertEqual(code, 0, log)
        self.assertIn("counted as a start that failed, 1 in a row", log)
        self.assertIn("counted as a start that failed, 2 in a row", log)
        self.assertIn("home: the program rests until the driver asks it to start again", log)
        self.assertEqual(self.pictures(log)[-1]["says"], SAYS["paused"])

    def test_a_record_of_this_same_stretch_of_the_unit_being_up_counts_nothing(self):
        """The program ended and is started again while the unit stays up (a second touch of the tile): no unit went down."""
        self.a_car()
        self.starts(failed=1, safe=0, ticks=1)                                          # written when the unit's count stood at 1 ms: before now, in this stretch
        log = self.start("--home-longest-ms", "100")
        self.assertIn("in this stretch of the unit being up", log)
        self.assertIn("home: 1 failed starts in a row now", log)

    def test_the_drivers_word_ends_the_rest_and_the_work_begins_at_once(self):
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 40", "qml again", "ticks 8 60")
        self.proven()
        self.starts(failed=2, safe=0)
        log = self.start()
        self.assertIn("home: the driver asks the program to start again: the count of failed starts is at nought", log)
        self.assertIn("a working copy of the program without a stick is started", log)
        says = [p["says"] for p in self.pictures(log)]
        self.assertEqual(says[0], SAYS["paused"])
        self.assertEqual(says[-1], SAYS["connect"])
        self.assertEqual(self.newest("home")["failed"], 0)

    def test_a_record_whose_checksum_does_not_hold_is_no_record(self):
        """What it says is not taken: not its three failed starts, and not "no failed starts" either. A record that is there and
        cannot be read makes the program rest, and nothing is written over it (the fourth reader of 2026-12-31, finding 7);
        the page's button writes the record anew."""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 4 60", "qml again", "ticks 8 60")
        self.proven()
        whole = a_record("ridge home 1", count=1, failed=0, unit=0, ticks=LONG_AGO, safe=1)
        self.data.mkdir(parents=True, exist_ok=True)
        (self.data / "home.txt").write_bytes(whole.replace(b"failed 0", b"failed 3"))   # every line in its place, and not what was written
        log = self.start("--home-longest-ms", "300")
        self.assertIn("home: the record of starts is there and cannot be read: the program rests, and starts no working copy", log)
        self.assertNotIn("3 failed", log)
        says = [p["says"] for p in self.pictures(log)]
        self.assertIn(SAYS["paused"], says)
        # The driver's "Start igjen": the record is written anew, and the work begins.
        self.assertIn("home: the driver asks the program to start again: the count of failed starts is at nought", log)
        self.assertIn("a working copy of the program without a stick is started", log)
        self.assertEqual(self.newest("home")["failed"], 0)

    def test_a_record_that_cannot_be_read_is_no_record_and_a_torn_writing_leaves_the_one_before(self):
        self.a_car()
        self.proven()
        self.starts(failed=2, safe=0)
        (self.data / "home.2.txt").write_bytes(a_record("ridge home 1", count=9, failed=0, unit=0, ticks=5, safe=1)[:-9])   # newer, and cut short
        log = self.start()
        self.assertIn("the program rests", log)                                         # the whole one before it stands


class TheSettings(Home):
    def test_with_both_switches_off_no_work_is_started_and_the_page_says_so(self):
        self.a_car()
        self.proven()
        self.settings(0, 0)
        log = self.start()
        self.assertIn("home: the settings say: full height off, the map in the driver display off", log)
        self.assertNotIn("a working copy of the program without a stick is started", log)
        self.assertEqual(self.pictures(log)[-1]["says"], SAYS["off"])

    def test_each_switch_begins_its_own_keeper_and_no_other(self):
        for full, map_, has, has_not in ((1, 0, "home: keep: stage 7", "home: second: step"), (0, 1, "home: second: step 5", "home: keep: stage")):
            with self.subTest(full=full, map=map_):
                self.setUp()
                self.a_car()
                self.proven()
                self.settings(full, map_)
                self.start()
                lists = self.lists()
                self.assertIn(has, lists)
                self.assertNotIn(has_not, lists)

    def test_a_switch_turned_on_the_page_is_written_at_once_and_acted_on_within_a_look(self):
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 4 60", "qml mapoff", "ticks 8 60")
        self.proven()
        log = self.start()
        self.assertIn("home: the driver has switched the map in the driver display off", log)
        record = self.newest("settings")
        self.assertEqual((record["full"], record["map"], record["ended"]), (1, 0, 0))
        self.assertIn("copy: home: the map in the driver display is switched off: the second keeper is ended, with its way back", log)
        lists = self.lists()
        self.assertLess(lists.index("home: second: step 5"), lists.index("home: second: off"))
        self.assertEqual(self.pictures(log)[-1]["smap"], 0)

    def test_a_switch_turned_on_starts_the_work_that_was_not_running(self):
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 40", "qml fullon", "ticks 8 60")
        self.proven()
        self.settings(0, 0)
        log = self.start()
        self.assertIn("home: the driver has switched the full height on", log)
        self.assertIn("home: no working copy lives, and the settings ask for one: a working copy is started", log)
        self.assertIn("home: keep: stage 7", self.lists())
        self.assertNotIn("home: second: step", self.lists())

    def test_a_map_that_the_record_holds_something_against_is_switched_off_by_the_program_and_the_drivers_word_tries_anew(self):
        """Two phones in a row that were told of the second screen and did not stay (src/second.c, rule 5): until version 0.10
        that ended the map for the life of the build and nothing said so. Now the switch goes to off by the program's own
        hand, the page can say why, and the driver's turning it on again sets the count to nought."""
        import test_second
        held = test_second.record(reached=1, fails=2)[len("record="):].replace("_", "\n").replace("~", " ")
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 30 60", "qml mapon", "ticks 14 60")   # (the page reads the settings anew every second)
        self.proven()
        self.data.mkdir(parents=True, exist_ok=True)
        (self.data / "second.txt").write_text(held, newline="\n")
        log = self.start("--home-longest-ms", "4000")                                   # (the work outlives the driver's turning of the switch)
        self.assertIn("copy: home: the second keeper's record says that no phone is told of a second screen any more (reason 1)", log)
        shown = self.pictures(log)
        self.assertTrue(any((p["smap"], p["sended"]) == (0, 1) for p in shown), [(p["smap"], p["sended"]) for p in shown])
        # The driver turns it on again.
        self.assertIn("home: the driver has switched the map in the driver display on", log)
        self.assertIn("second: the driver has switched the map in the driver display on again: what the record held against the second screen is set to nought", log)
        record = self.newest("settings")
        self.assertEqual((record["map"], record["ended"]), (1, 0))
        lists = self.lists()
        self.assertEqual(lists.count("home: second: step 5"), 2)                        # begun, ended by the program, and begun anew at the driver's word

    def test_the_drivers_word_to_try_anew_is_heard_by_work_that_the_turn_itself_starts(self):
        """The second reader of 2026-12-31, finding B2. With both switches off no work runs; the driver's turning the map on
        starts work that never saw the map switched off by the program, and until the word stood in the settings themselves
        ("ended 2") that work switched the map off again two seconds after the driver had switched it on."""
        import test_second
        held = test_second.record(reached=1, fails=2)[len("record="):].replace("_", "\n").replace("~", " ")
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 40", "qml mapon", "ticks 20 60")
        self.proven()
        self.settings(0, 0, ended=1)
        (self.data / "second.txt").write_text(held, newline="\n")
        log = self.start("--home-longest-ms", "3000")
        self.assertIn("home: the driver has switched the map in the driver display on", log)
        self.assertIn("copy: home: the driver has switched the map on again after this program had switched it off", log)
        self.assertIn("second: the driver has switched the map in the driver display on again: what the record held against the second screen is set to nought", log)
        self.assertNotIn("the second keeper's record says that no phone is told of a second screen any more", log)   # it is not switched off again
        record = self.newest("settings")
        self.assertEqual((record["full"], record["map"], record["ended"]), (0, 1, 0))   # acted on, and taken away
        self.assertEqual(self.lists().count("home: second: step 5"), 1)

    def test_a_map_switched_on_again_and_off_before_any_work_has_acted_on_it_is_what_it_was(self):
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 40", "qml mapon", "ticks 2 40", "qml mapoff", "ticks 4 40")
        self.proven()
        self.starts(failed=2, safe=1)                                                   # the program rests: no work is started by a switch
        self.settings(1, 0, ended=1)
        log = self.start()
        self.assertNotIn("a working copy is started", log)
        shown = [(p["smap"], p["sended"]) for p in self.pictures(log)]
        self.assertIn((1, 0), shown)                                                    # on, by the driver ("ended 2" in the file)
        self.assertEqual(shown[-1], (0, 1))                                             # off again: switched off by the program, as it was
        record = self.newest("settings")
        self.assertEqual((record["map"], record["ended"]), (0, 1))

    def test_with_only_the_map_on_a_car_whose_phone_program_is_not_known_is_told_so_and_not_promised_a_map(self):
        """The second reader of 2026-12-31, finding D2. The made-up unit's phone program has a library that is not, stretch by
        stretch, the one this program knows: the second keeper writes nothing. With full height off nobody else says what
        car this is, and until the second keeper had a word of its own for it the page promised the map "next time", at
        every drive."""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 40 60")
        support.PhoneProgram(self.unit)
        self.proven()
        self.settings(0, 1)
        log = self.start("--home-longest-ms", "3000")
        self.assertIn("NOTHING IS WRITTEN, and the second screen is left alone", log)
        shown = self.pictures(log)
        self.assertEqual((shown[-1]["says"], shown[-1]["sdown"]), (SAYS["unknown car"], 0), [(p["says"], p["sdown"]) for p in shown])
        self.assertIn("stand-in: qt: tile texts [Ridge kjenner ikke bilen]", log)

    def test_a_switch_turned_while_the_settings_cannot_be_read_writes_nothing(self):
        """The third reader of 2026-12-31, finding 3a: settings that are there and cannot be read at the moment of a turn must not
        be written anew as "both on" with the one turn in them. (The two files are made folders here.)"""
        self.a_car("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 40", "qml mapoff", "ticks 6 60")
        self.proven()
        for name in ("settings.txt", "settings.2.txt"):
            (self.data / name).mkdir(parents=True)
        log = self.start()
        self.assertIn("home: the driver turned a switch, and the settings cannot be read now: nothing is written", log)
        self.assertNotIn("home: the driver has switched", log)
        shown = self.pictures(log)
        self.assertEqual((shown[-1]["smap"], shown[-1]["sturn"]), (1, 1))               # the turn was heard, and the page shows what holds

    def test_settings_that_cannot_be_read_are_what_the_program_is_installed_for(self):
        self.a_car()
        self.proven()
        self.data.mkdir(parents=True, exist_ok=True)
        (self.data / "settings.txt").write_bytes(b"full 0\nmap 0\n")                    # no head, no checksum: not a record
        log = self.start()
        self.assertIn("home: the settings say: full height on, the map in the driver display on", log)


class TheStick(Home):
    def test_a_stick_that_is_put_in_ends_the_work_and_gets_everything_the_unit_holds(self):
        """The way the logs come out of a car that is driven without a stick."""
        self.a_car()
        self.proven()
        stick = self.unit.stick()
        self.unit.line("arrives 4")            # not there when a program starts; there from its fourth look at the top folder
        log = self.start("--home-longest-ms", "20000")
        self.assertIn("copy: home: a stick with a folder RIDGE has been there at 3 looks in a row: this work ends here", log)
        self.assertIn("a stick with a folder RIDGE is in the car: what the unit holds is brought out to it", log)
        lists = self.lists() if (self.data / "hold").exists() else ""
        held = sorted(p.relative_to(stick) for p in (stick / "RIDGE" / "out").rglob("*") if p.is_file())
        names = {p.name for p in held}
        self.assertIn("held.tsv", names)
        self.assertIn("at-home.txt", names)                                             # the folders of the starts without a stick, whole
        self.assertTrue(any(p.name == "files.tsv" and "held" in p.parts for p in held), held)
        brought = "".join(p.read_text(encoding="utf-8", errors="replace") for p in (stick / "RIDGE" / "out").rglob("files.tsv"))
        self.assertIn("home: ended (a stick with a folder RIDGE is in the car)", brought + lists)

    def test_no_plan_of_a_sticks_can_hold_the_line_that_is_built_in(self):
        self.a_car()
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
        stick = self.unit.stick(auto=True, plan="home\nfile \\SD\\PartNumber\\PartNumber3.bin\nreport\n")
        log = self.start()
        self.assertNotIn("copy: home: no stick is in the car", log)
        lists = "".join(p.read_text(encoding="utf-8", errors="replace") for p in (stick / "RIDGE" / "out").rglob("files.tsv"))
        self.assertIn("unknown-line\t\t\t\thome", lists)

    def test_with_the_stick_in_the_stick_rules_as_before(self):
        """Nothing of this part is reached by a start that finds a stick."""
        self.a_car()
        self.unit.stick()
        log = self.start()
        self.assertNotIn("the program is at home", log)
        self.assertIn("started by the car's interface; this stick holds", log)
        self.assertFalse((self.data / "home.txt").exists())


class TheLogs(Home):
    def test_the_folders_of_starts_without_a_stick_are_trimmed_and_no_other_folder_of_the_hold_is(self):
        self.a_car()
        self.proven()
        hold = self.data / "hold"
        for i in range(24):                    # older starts without a stick: more than are kept
            folder = hold / f"20260101-0000{i:02d}"
            folder.mkdir(parents=True)
            (folder / "at-home.txt").write_text("a run without a stick\r\n")
            (folder / "ridge.log").write_text("x" * 100)
        waiting = hold / "20250101-000000"     # a stick's own work that waits for its stick: older than all of them
        waiting.mkdir()
        (waiting / "ridge.log").write_text("held for a stick")
        log = self.start()
        self.assertRegex(log, r"\d+ folders of earlier starts without a stick were removed")
        left = sorted(p.name for p in hold.iterdir())
        self.assertIn("20250101-000000", left)                                          # never touched: it is not a start without a stick
        self.assertEqual((waiting / "ridge.log").read_text(), "held for a stick")
        self.assertNotIn("20260101-000000", left)                                       # the oldest went first
        self.assertIn("20260101-000023", left)
        self.assertLessEqual(len([name for name in left if (hold / name / "at-home.txt").exists()]), 22)   # twenty kept, and this start's two


if __name__ == "__main__":
    unittest.main()
