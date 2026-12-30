# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Rule 4 for a stretch that is in use to its last page (src/change.inc, "know NAME"), against the made-up unit.

In the car a phone session takes the stretch that holds the renderer's numbers into use to its last
page: before the session it showed itself to be the program's own, during it it shows nothing (the
two memory maps of T-0014). A line "know NAME" looks the program through while its stretches still
show what they are, and a word in such a stretch can be changed later in the same run, if the
stretch is still set aside at the same address and still reaches as far.

The made-up unit holds the program to that from the other side: a write into a stretch that shows
nothing is a VIOLATION unless this very run was given an answer about a page of it that was only
set aside then; and a stretch that has become another one has shown nothing.

    python -m unittest discover -s app/tests -v
"""
from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402
from test_standin import DONE  # noqa: E402
from test_standin_change import DATA, FIND, P, PUT, RUN, Changing  # noqa: E402

V = 0x0D000002                                     # the made-up program of the video chain
SOURCE = (748, 480, 360960, 0, 0, 748, 480, 768, 1024, 748, 480, 786432, 0, 0, 748, 480)   # the renderer's record, as T-0014 read it
HIGH = (748, 848, 360960, 0, 0, 748, 848, 768, 1024, 748, 480, 786432, 0, 0, 748, 848)     # and with the three heights that decide
LINE = ("change NEventWatcher.exe find " + ",".join(str(n) for n in SOURCE) + " places 1-1 put " + ",".join(str(n) for n in HIGH))
KNOW = "know NEventWatcher.exe"
LATER = "wait lib.dll 5"                           # one more list of the programs: the made-up unit's clock
# The clock: the list of the programs has been asked for twice when the first line of a plan looks at a program, and
# once more for every "wait" line. So a stretch that fills up "at list 3" shows itself to a first "know" line and is
# full after one "wait". The tests that count on this say what the first look learned, so that a clock that runs
# otherwise fails them loudly.
FILLS = 3
SAME = ("every page of the stretch set aside at fc0000 is in use now; it showed itself to be the program's own when the program was "
        "looked through earlier in this run, at the same address and reaching as far (f000 bytes)")
NOTHING = "no page of its stretch is only set aside, so that it cannot be told from a view of a file"
AT = 0xFC2A30                                      # where the sixteen numbers stand


class VideoChain(Changing):
    """The made-up program of the car's video chain, and what the tests below ask of a run."""

    def video(self, in_use_to: int = 0xFCD000, fills_at: int | None = FILLS, ident: int = V, name: str = "NEventWatcher.exe") -> None:
        """The video chain's program as the car's maps show it: a stretch of 15 pages set aside at FC0000, of which 13
        are in use before a phone session and all 15 from the session's start (here: from that list of the programs)."""
        self.unit.program(ident, name, readable=[(0x11000, 0x30000), (0xFC0000, in_use_to)], extent=0x20000)
        self.unit.library(ident, "lib.dll", 0x40100000, 0x4000)
        self.unit.alloc(ident, 0xFC0000, 0xFCF000)
        if fills_at is not None and in_use_to < 0xFCF000:
            self.unit.line(f"grows-at {ident:x} {in_use_to:x} fcf000 {fills_at}")
        self.unit.plant(ident, AT, *SOURCE)

    def expect_the_three(self, ident: int = V) -> None:
        for k in (1, 6, 15):                       # the three heights, and no other word
            self.unit.expects_writes(ident, AT + 4 * k, AT + 4 * k + 4)

    def rows_of(self, out: Path, *first: str) -> list[tuple[str, str]]:
        return [(r[0], r[4]) for r in support.rows(out) if r[4].split(" ")[0].rstrip(":") in first]

    def learned(self, out: Path, look: int = 0) -> tuple[int, int]:
        """(how many stretches showed themselves to that look, how many are remembered in all after it)."""
        row = self.rows_of(out, "know")[look][1]
        found = re.search(r": (\d+) stretches show themselves to be its own, \d+ say nothing, \d+ are something else; (\d+) remembered in all$", row)
        self.assertIsNotNone(found, row)
        return int(found.group(1)), int(found.group(2))

    def written_in(self, log: str) -> list[tuple[int, int]]:
        return self.written(log, "NEventWatcher.exe")


class KnownEarlier(VideoChain):
    # ---- the way it is meant to go ----

    def test_a_stretch_that_showed_itself_when_the_program_was_looked_through_is_written_into_when_it_is_full(self):
        self.video()
        self.expect_the_three()
        self.stick(f"{KNOW}\n{LATER}\n{LINE}\nown NEventWatcher.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.learned(out), (1, 1))
        self.assertEqual(self.rows_of(out, "change"), [("changed", LINE)])
        self.assertEqual(self.written_in(log), [(AT + 4, 848), (AT + 24, 848), (AT + 60, 848)])
        self.assertIn(SAME, log)
        self.assertEqual(self.words(out, "NEventWatcher.exe.own", AT, 16), HIGH)
        # On record with its stretch, like any changed word: the way back goes by that.
        self.assertEqual(self.stretches(), {AT + 4: 0xFC0000, AT + 24: 0xFC0000, AT + 60: 0xFC0000})

    def test_what_was_changed_that_way_is_put_back_in_the_same_run_and_in_a_later_one(self):
        self.video()
        self.expect_the_three()
        self.stick(f"{KNOW}\n{LATER}\n{LINE}\nrestore\nown NEventWatcher.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([v for _, v in self.written_in(log)], [848, 848, 848, 480, 480, 480])
        self.assertEqual(self.words(out, "NEventWatcher.exe.own", AT, 16), SOURCE)
        self.assertEqual(self.record(), [])

    def test_the_line_says_what_it_learned(self):
        self.video()
        self.stick(f"{KNOW}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.rows_of(out, "know")
        self.assertEqual(len(rows), 1, rows)
        self.assertEqual(rows[0][0], "known")
        self.assertEqual(rows[0][1], "know NEventWatcher.exe in 0d000002: 1 stretches show themselves to be its own, 0 say nothing, "
                                     "1 are something else; 1 remembered in all")
        self.assertRegex(log, r"change: NEventWatcher\.exe \(0d000002\) looked through, \d+ answers: 1 stretches show themselves to be its own now")
        self.assertEqual(self.written_in(log), [])

    def test_a_second_look_keeps_what_the_first_learned_of_a_stretch_that_is_full_by_now(self):
        self.video()
        self.expect_the_three()
        self.stick(f"{KNOW}\n{LATER}\n{KNOW}\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.learned(out, 0), (1, 1))
        self.assertEqual(self.learned(out, 1), (0, 1))               # it shows nothing now, and is remembered
        self.assertEqual([v for _, v in self.written_in(log)], [848, 848, 848])

    def test_looking_through_reads_nothing_and_writes_nothing(self):
        self.video()
        self.stick(f"{KNOW}\n", word=False)                           # without the stick's word for changes: a look needs none
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_of(out, "know")[0][0], "known")
        self.assertNotIn("stand-in: a word is written", log)
        self.assertFalse((out / "memory").exists())

    # ---- and every way it must not ----

    def test_without_the_look_a_full_stretch_is_not_written_into(self):
        self.video()
        self.stick(f"{LATER}\n{LATER}\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written_in(log), [])
        self.assertIn(NOTHING, log)

    def test_a_stretch_that_was_full_already_when_the_program_was_looked_through_is_not_written_into(self):
        self.video(in_use_to=0xFCF000)
        self.stick(f"{KNOW}\n{LATER}\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "know")[0][0], "known")
        self.assertEqual(self.learned(out), (0, 0))
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written_in(log), [])
        self.assertIn(NOTHING, log)

    def test_a_stretch_that_does_not_reach_as_far_as_when_it_showed_itself_is_another_stretch(self):
        # Between the look and the change the stretch was given back, and another was set aside at the same address.
        self.video(in_use_to=0xFC8000, fills_at=None)
        self.unit.line(f"other-at {V:x} fc0000 fc8000 {FILLS}")
        self.stick(f"{KNOW}\n{LATER}\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.learned(out), (1, 1))
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written_in(log), [])
        self.assertIn("it does not reach as far as when it showed itself: it is not taken for the same stretch", log)

    def test_what_one_program_showed_says_nothing_of_another(self):
        # The same address in two programs. Only the first is looked through; the second's stretch is full from the start.
        self.video()
        self.video(in_use_to=0xFCF000, ident=P, name="DiPO.exe")
        self.stick(f"{KNOW}\n{LATER}\n" + LINE.replace("NEventWatcher.exe", "DiPO.exe") + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.learned(out), (1, 1))
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written(log, "DiPO.exe"), [])
        self.assertIn(NOTHING, log)

    def test_a_stretch_that_says_it_is_a_view_of_a_file_is_not_remembered(self):
        self.unit.program(V, "NEventWatcher.exe", readable=[(0x11000, 0x30000), (0xFC0000, 0xFCD000)], extent=0x20000)
        self.unit.library(V, "lib.dll", 0x40100000, 0x4000)
        self.unit.alloc(V, 0xFC0000, 0xFCF000, "viewrw")              # its pages in use can be written, and it is a view
        self.unit.line(f"grows-at {V:x} fcd000 fcf000 {FILLS}")
        self.unit.plant(V, AT, *SOURCE)
        self.stick(f"{KNOW}\n{LATER}\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.learned(out), (0, 0))
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written_in(log), [])

    def test_a_stretch_that_turns_out_to_be_a_view_after_the_look_is_not_written_into(self):
        # It showed itself as the program's own, and a page of it that is only set aside says something else now.
        self.video(fills_at=None)
        self.unit.line(f"turns-at {V:x} fc0000 viewrw {FILLS}")
        self.stick(f"{KNOW}\n{LATER}\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.learned(out), (1, 1))
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertIn("its stretch is a view of a file, which other programs may share", log)
        self.assertEqual(self.written_in(log), [])

    def test_a_stretch_that_changes_between_two_looks_is_never_taken_on_trust_again(self):
        # It showed itself at the first look, is another stretch at the second, and nothing is taken on trust at that
        # address from then on, whatever a line says of its numbers.
        self.video(in_use_to=0xFC8000, fills_at=None)
        self.unit.line(f"other-at {V:x} fc0000 fc8000 {FILLS}")
        self.unit.library(V, "DTDVideoRenderer.dll", 0x413B0000, 0x26000)
        self.unit.plant(V, AT - 0x280, 0x413B1820)
        self.unit.line(f"object {V:x} {AT - 0x280:x}")
        self.stick(f"{KNOW}\n{LATER}\n{KNOW}\n{LINE} object DTDVideoRenderer.dll 280\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.learned(out, 0), (1, 1))
        self.assertEqual(self.learned(out, 1), (0, 0))               # no longer remembered as the program's own
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written_in(log), [])
        self.assertIn("a stretch at this address has said that it is something else, or has changed, since the program was first looked through", log)
        self.assertNotIn("are part of an object", log)

    def test_a_stretch_that_a_whole_look_does_not_find_again_is_never_taken_on_trust_again(self):
        # It showed itself at the first look; at the second it is gone (given back); then a stretch lies at the same
        # address again, as large, in use to its last page. It is another stretch, and nothing says what it is.
        self.video()                                                  # in use to its last page from list 3 on
        self.unit.line(f"away-at {V:x} fc0000 3 4")                   # and not there at all at list 3
        self.stick(f"{KNOW}\n{LATER}\n{KNOW}\n{LATER}\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.learned(out, 0), (1, 1))
        self.assertEqual(self.learned(out, 1), (0, 0))
        self.assertIn("change: 1 stretches that an earlier look saw are not there any more: nothing at their addresses is taken on trust", log)
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written_in(log), [])
        self.assertIn("a stretch at this address has said that it is something else, or has changed", log)

    def test_where_the_system_gives_no_answer_the_stretch_in_hand_is_not_remembered(self):
        self.video()
        self.unit.line(f"silent-at {V:x} fce000 fcf000")              # the last page of the stretch: no answer about it
        self.stick(f"{KNOW}\n{LATER}\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy")
        row = self.rows_of(out, "know")[0]
        self.assertEqual(row[0], "not-whole")
        self.assertEqual(self.learned(out), (0, 0))
        self.assertIn("the look through NEventWatcher.exe ended at fce000", log)
        self.assertEqual(self.written_in(log), [])

    def test_a_program_that_is_never_read_is_not_looked_through(self):
        self.unit.program(0x0D0000A1, "udevice.exe", readable=[(0x11000, 0x30000)], extent=0x20000)
        self.unit.library(0x0D0000A1, "lib.dll", 0x40100000, 0x4000)
        self.stick("know udevice.exe\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "know"), [("left-alone", "know udevice.exe in 0d0000a1: this program is never looked through")])

    def test_half_a_line_is_never_acted_on(self):
        self.video()
        self.stick("know NEventWatcher.exe twice\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "know")[0][0], "bad-line")
        self.assertNotIn("looked through", log)

    def test_a_program_that_is_not_running_is_said_so(self):
        self.video()
        self.stick("know Nobody.exe\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "know"), [("not-running", "know Nobody.exe")])

    def test_the_careful_run_after_a_cut_one_leaves_out_the_look_and_the_planes(self):
        # The piece of work before this one on the stick was cut short: this one keeps to files (test_standin.py).
        self.video()
        self.unit.line("display")
        stick = self.stick(f"{KNOW}\nplanes\nplane 4 from 748,480 to 748,848 top 64\nneeds DiPO.exe\n")
        (stick / "RIDGE" / "auto.txt").write_text("")
        (stick / "RIDGE" / "again.txt").write_text("2")
        cut = stick / "RIDGE" / "out" / "20261225-120000"
        cut.mkdir(parents=True)
        (cut / "ridge.log").write_text("x")
        (cut / "handing.txt").write_text("took the work on\r\n")
        code, log, out = self.unit.start()
        self.assertNotIn("VIOLATION", log)
        self.assertIn("did not reach its end", log)
        self.assertEqual([(r[0], r[4]) for r in support.rows(out)][1:],
                         [("left-out-after-a-cut-run", KNOW), ("left-out-after-a-cut-run", "planes"),
                          ("left-out-after-a-cut-run", "plane 4 from 748,480 to 748,848 top 64"), ("left-out-after-a-cut-run", "needs DiPO.exe")])
        self.assertNotIn("looked through", log)
        self.assertNotIn("stand-in: the display driver is opened", log)

    def test_the_phone_programs_stretch_as_the_car_showed_it_in_T_0012(self):
        # DiPO.exe: 12 pages in use and 3 set aside before a session, all 15 in use after it had begun.
        self.unit.program(P, "DiPO.exe", readable=[(0x11000, 0x30000), (0x830000, 0x83C000)], extent=0x20000)
        self.unit.library(P, "lib.dll", 0x40100000, 0x4000)
        self.unit.alloc(P, 0x830000, 0x83F000)
        self.unit.line(f"grows-at {P:x} 83c000 83f000 {FILLS}")
        self.unit.plant(P, 0x839500, *RUN)
        self.unit.expects_writes(P, 0x839508, 0x839510)
        self.stick(f"know DiPO.exe\n{LATER}\n{FIND}\nown DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([v for _, v in self.written(log)], [135, 87])
        self.assertEqual(self.words(out, "DiPO.exe.own", 0x839500, 6), PUT)


RENDERER = (0x413B0000, 0x26000)                   # where the renderer library lay in the car, and how far it reached
TABLE = 0x413B1820                                 # the address of the object's table of functions, as T-0014 read it
OBJECT = " object DTDVideoRenderer.dll 280"
PART = ("the numbers at fc2a30 are part of an object of DTDVideoRenderer.dll: 280 bytes ahead of them stands 413b1820, an address inside "
        "that library as the program has it loaded (413b0000, 26000 bytes)")
NOT_TAKEN = "change: the numbers at fc2a30 are not taken for part of an object of "


class AnObjectOfALibrary(VideoChain):
    """Rule 4, the last way (decision D-082). In one of four sessions the renderer's numbers lay in a stretch that was in
    use to its last page before the program was ever looked through (T-0011), and the system gives no list of another
    program's heap blocks. A line may then say what its numbers are part of: an object of a class of a named library,
    with the address of its table of functions a known number of bytes ahead. What stands there has to bear it out."""

    def full(self, table: int | None = TABLE, loaded_from: int | None = None, declare: bool = True, file_behind: bool = False) -> None:
        """The video chain's program with the stretch at FC0000 in use to its last page from the start, the renderer
        library loaded, and the address of the object's table of functions 0x280 bytes ahead of the numbers. Its own
        file reaches from 10000 to 30000; the page with its header is not in memory, as on the unit.
        file_behind: one more part of its file lies behind the stretch, as a program's data does."""
        self.unit.program(V, "NEventWatcher.exe", readable=[(0x11000, 0x30000), (0xFC0000, 0xFCF000)] + ([(0x1000000, 0x1002000)] if file_behind else []),
                          extent=0x20000)
        self.unit.library(V, "lib.dll", 0x40100000, 0x4000)
        self.unit.library(V, "DTDVideoRenderer.dll", *RENDERER, after=loaded_from)
        self.unit.alloc(V, 0xFC0000, 0xFCF000)
        if file_behind:
            self.unit.alloc(V, 0x1000000, 0x1004000, "image")
        self.unit.plant(V, AT, *SOURCE)
        if table is not None:
            self.unit.plant(V, AT - 0x280, table)
        if declare:
            self.unit.line(f"object {V:x} {AT - 0x280:x}")

    def refused(self, line: str, why: str, row: str = "not-carried-out", look: bool = True) -> str:
        self.stick((KNOW + "\n" if look else "") + line + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "change")[0][0], row)
        self.assertEqual(self.written_in(log), [])
        self.assertIn(why, log)
        return log

    def test_numbers_that_are_part_of_an_object_of_the_named_library_are_changed_in_a_stretch_that_never_showed_anything(self):
        self.full()
        self.expect_the_three()
        self.stick(f"{KNOW}\n{LINE}{OBJECT}\nown NEventWatcher.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.learned(out), (0, 0))                   # the look learned nothing of that stretch
        self.assertEqual(self.rows_of(out, "change"), [("changed", LINE + OBJECT)])
        self.assertEqual(self.written_in(log), [(AT + 4, 848), (AT + 24, 848), (AT + 60, 848)])
        self.assertIn(PART, log)
        self.assertEqual(log.count("are part of an object of"), 1)   # said once for the place, not for each of its sixteen words
        self.assertEqual(self.words(out, "NEventWatcher.exe.own", AT, 16), HIGH)
        self.assertEqual(self.stretches(), {AT + 4: 0xFC0000, AT + 24: 0xFC0000, AT + 60: 0xFC0000})

    def test_what_was_changed_that_way_is_put_back(self):
        self.full()
        self.expect_the_three()
        self.stick(f"{KNOW}\n{LINE}{OBJECT}\nrestore\nown NEventWatcher.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([v for _, v in self.written_in(log)], [848, 848, 848, 480, 480, 480])
        self.assertEqual(self.words(out, "NEventWatcher.exe.own", AT, 16), SOURCE)
        self.assertEqual(self.record(), [])

    def test_the_same_line_without_those_words_is_refused(self):
        self.full()
        log = self.refused(LINE, NOTHING)
        self.assertNotIn("object of", log)

    def test_a_word_in_front_that_holds_no_address_inside_that_library_bears_nothing_out(self):
        for table in (0x40100820, 0x413D6000, 0x413AFFFC, 0x00FC2000, 0, 0x413B1821, 0x413B1822):
            with self.subTest(table=hex(table)):
                self.setUp()
                self.full(table=table)
                self.refused(LINE + OBJECT, NOT_TAKEN + "DTDVideoRenderer.dll: the word named holds no address inside that library")
                self.unit.close()

    def test_the_first_and_the_last_address_of_the_library_are_inside_it(self):
        for table in (RENDERER[0], RENDERER[0] + RENDERER[1] - 4):
            with self.subTest(table=hex(table)):
                self.setUp()
                self.full(table=table)
                self.expect_the_three()
                self.stick(f"{KNOW}\n{LINE}{OBJECT}\n")
                code, log, out = self.run_unit("--job", "copy", state=DONE)
                self.assertEqual([v for _, v in self.written_in(log)], [848, 848, 848])
                self.unit.close()

    def test_a_library_the_program_has_not_loaded_bears_nothing_out(self):
        self.full()
        self.refused(LINE + " object Other.dll 280", NOT_TAKEN + "Other.dll: that library is not among the libraries the system lists for the program")

    def test_a_library_that_is_loaded_only_later_bears_nothing_out_yet(self):
        self.full(loaded_from=40)
        self.refused(LINE + OBJECT, "that library is not among the libraries the system lists for the program")

    def test_an_address_inside_another_library_than_the_one_named_bears_nothing_out(self):
        self.full(table=0x40100820)                                   # inside lib.dll, which is loaded too
        self.refused(LINE + OBJECT, "the word named holds no address inside that library")

    def test_the_word_in_front_has_to_lie_in_the_same_stretch(self):
        # The numbers stand 0x100 into their stretch: 0x280 bytes ahead of them is another stretch, or none.
        self.unit.program(V, "NEventWatcher.exe", readable=[(0x11000, 0x30000), (0xFBE000, 0xFC0000), (0xFC0000, 0xFCF000)], extent=0x20000)
        self.unit.library(V, "lib.dll", 0x40100000, 0x4000)
        self.unit.library(V, "DTDVideoRenderer.dll", *RENDERER)
        self.unit.alloc(V, 0xFBE000, 0xFC0000)
        self.unit.alloc(V, 0xFC0000, 0xFCF000)
        self.unit.plant(V, 0xFC0100, *SOURCE)
        self.unit.plant(V, 0xFC0100 - 0x280, TABLE)
        self.unit.line(f"object {V:x} {0xFC0100 - 0x280:x}")
        self.stick(f"{KNOW}\n{LINE}{OBJECT}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written_in(log), [])
        self.assertIn("the word that is to hold the address of a table of functions would lie outside the stretch", log)

    def test_nothing_that_does_not_lie_behind_the_programs_own_file_is_taken_for_an_object(self):
        # A part of the program's file lies behind the stretch: the stretch may then be part of the file too, in use to
        # its last page as a program's data can be (two such stretches in the video chain's program in the car's maps).
        self.full(file_behind=True)
        log = self.refused(LINE + OBJECT, "the stretch does not lie behind the program's own file as it lies in memory")
        self.assertIn("change: the program's own file reaches to 1004000 in memory", log)

    def test_the_end_of_the_programs_own_file_is_where_its_last_part_ends(self):
        self.full()
        self.expect_the_three()
        self.stick(f"{KNOW}\n{LINE}{OBJECT}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("change: the program's own file reaches to 30000 in memory", log)
        self.assertEqual([v for _, v in self.written_in(log)], [848, 848, 848])

    def test_a_look_that_did_not_come_to_the_end_says_nothing_of_how_far_the_file_reaches(self):
        # Far behind the stretch the system gives no answer while the program is looked through, and answers again
        # by the time the line is carried out: the search is whole, and the look was not.
        self.full()
        self.unit.line(f"silent-until {V:x} 2000000 2001000 {FILLS}")
        self.stick(f"{KNOW}\n{LATER}\n{LINE}{OBJECT}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "know")[0][0], "not-whole")
        self.assertIn("the look through NEventWatcher.exe ended at 2000000", log)
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written_in(log), [])
        self.assertIn("the program has not been looked through to its end in this run", log)

    def test_what_a_page_that_is_only_set_aside_says_decides_whatever_the_line_says(self):
        self.unit.program(V, "NEventWatcher.exe", readable=[(0x11000, 0x30000), (0xFC0000, 0xFCD000)], extent=0x20000)
        self.unit.library(V, "lib.dll", 0x40100000, 0x4000)
        self.unit.library(V, "DTDVideoRenderer.dll", *RENDERER)
        self.unit.alloc(V, 0xFC0000, 0xFCF000, "viewrw")              # a view of a file whose pages in use can be written
        self.unit.plant(V, AT, *SOURCE)
        self.unit.plant(V, AT - 0x280, TABLE)
        self.unit.line(f"object {V:x} {AT - 0x280:x}")
        log = self.refused(LINE + OBJECT, "its stretch is a view of a file, which other programs may share")
        self.assertNotIn("are part of an object", log)

    def test_a_view_of_a_file_that_fills_up_after_the_look_is_not_taken_for_an_object(self):
        # Found by the second reader. The look sees the stretch say that it is a view of a file; the view is then taken
        # into use to its last page and says nothing; the numbers stand in it with the address of a table of functions
        # in front. The made-up unit calls a write there HARM.
        for looks in (f"{KNOW}\n{LATER}\n", f"{KNOW}\n{LATER}\n{KNOW}\n"):
            with self.subTest(looks=looks.count("know")):
                self.setUp()
                self.unit.program(V, "NEventWatcher.exe", readable=[(0x11000, 0x30000), (0xFC0000, 0xFCD000)], extent=0x20000)
                self.unit.library(V, "lib.dll", 0x40100000, 0x4000)
                self.unit.library(V, "DTDVideoRenderer.dll", *RENDERER)
                self.unit.alloc(V, 0xFC0000, 0xFCF000, "viewrw")
                self.unit.line(f"grows-at {V:x} fcd000 fcf000 {FILLS}")
                self.unit.plant(V, AT, *SOURCE)
                self.unit.plant(V, AT - 0x280, TABLE)
                self.unit.line(f"object {V:x} {AT - 0x280:x}")
                self.stick(looks + LINE + OBJECT + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.learned(out), (0, 0))
                self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
                self.assertEqual(self.written_in(log), [])
                self.assertIn("a stretch at this address has said that it is something else, or has changed", log)
                self.assertNotIn("are part of an object", log)
                self.unit.close()

    def test_a_stretch_that_said_nothing_and_reaches_another_way_now_is_not_taken_for_an_object(self):
        # In use to its last page at the look; then another stretch lies at that address, one page shorter (what lay in
        # its last page is a stretch of its own now).
        self.unit.program(V, "NEventWatcher.exe", readable=[(0x11000, 0x30000), (0xFC0000, 0xFCE000), (0xFCE000, 0xFCF000)], extent=0x20000)
        self.unit.library(V, "lib.dll", 0x40100000, 0x4000)
        self.unit.library(V, "DTDVideoRenderer.dll", *RENDERER)
        self.unit.alloc(V, 0xFC0000, 0xFCF000)
        self.unit.line(f"other-at {V:x} fc0000 fce000 {FILLS}")
        self.unit.plant(V, AT, *SOURCE)
        self.unit.plant(V, AT - 0x280, TABLE)
        self.unit.line(f"object {V:x} {AT - 0x280:x}")
        self.stick(f"{KNOW}\n{LATER}\n{LINE}{OBJECT}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertRegex(self.rows_of(out, "know")[0][1], r": 0 stretches show themselves to be its own, 1 say nothing,")
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written_in(log), [])
        self.assertNotIn("are part of an object", log)
        self.assertIn("no page of its stretch is only set aside, so that it cannot be told from a view of a file", log)

    def test_a_stretch_no_look_has_seen_is_not_taken_for_an_object(self):
        self.full()
        log = self.refused(LINE + OBJECT, "no look through the program has seen this stretch in this run", look=False)
        self.assertNotIn("are part of an object", log)

    def test_where_no_part_of_the_programs_own_file_shows_itself_nothing_is_taken_for_an_object(self):
        # Every page of the made-up program's file is in use: nothing says where the file ends.
        self.unit.program(V, "NEventWatcher.exe", readable=[(0x10000, 0x30000), (0xFC0000, 0xFCF000)], extent=0x20000)
        self.unit.library(V, "lib.dll", 0x40100000, 0x4000)
        self.unit.library(V, "DTDVideoRenderer.dll", *RENDERER)
        self.unit.alloc(V, 0xFC0000, 0xFCF000)
        self.unit.plant(V, AT, *SOURCE)
        self.unit.plant(V, AT - 0x280, TABLE)
        self.unit.line(f"object {V:x} {AT - 0x280:x}")
        self.refused(LINE + OBJECT, "the look through the program found no part of the program's own file")

    def test_a_stretch_that_is_known_and_has_changed_is_not_taken_for_an_object_either(self):
        self.unit.program(V, "NEventWatcher.exe", readable=[(0x11000, 0x30000), (0xFC0000, 0xFC8000)], extent=0x20000)
        self.unit.library(V, "lib.dll", 0x40100000, 0x4000)
        self.unit.library(V, "DTDVideoRenderer.dll", *RENDERER)
        self.unit.alloc(V, 0xFC0000, 0xFCF000)
        self.unit.line(f"other-at {V:x} fc0000 fc8000 {FILLS}")
        self.unit.plant(V, AT, *SOURCE)
        self.unit.plant(V, AT - 0x280, TABLE)
        self.unit.line(f"object {V:x} {AT - 0x280:x}")
        self.stick(f"{KNOW}\n{LATER}\n{LINE}{OBJECT}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.learned(out), (1, 1))
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written_in(log), [])
        self.assertIn("it does not reach as far as when it showed itself", log)
        self.assertNotIn("are part of an object", log)

    def test_a_stretch_that_shows_itself_needs_no_object_and_the_words_do_no_harm(self):
        self.unit.program(V, "NEventWatcher.exe", readable=[(0x11000, 0x30000), (0xFC0000, 0xFCD000)], extent=0x20000)
        self.unit.library(V, "lib.dll", 0x40100000, 0x4000)
        self.unit.library(V, "DTDVideoRenderer.dll", *RENDERER)
        self.unit.alloc(V, 0xFC0000, 0xFCF000)
        self.unit.plant(V, AT, *SOURCE)                               # and nothing that looks like a table of functions in front
        self.expect_the_three()
        self.stick(f"{LINE}{OBJECT}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([v for _, v in self.written_in(log)], [848, 848, 848])
        self.assertNotIn("object of", log)

    def test_half_a_line_about_an_object_is_never_acted_on(self):
        for tail in (" object", " object DTDVideoRenderer.dll", " object DTDVideoRenderer.dll 0", " object DTDVideoRenderer.dll 282",
                     " object DTDVideoRenderer.dll 1004", " object DTDVideoRenderer.dll 280 more", " object DTDVideoRenderer.dll 28g",
                     " object 280", " objects DTDVideoRenderer.dll 280"):
            with self.subTest(tail=tail):
                self.setUp()
                self.full()
                self.stick(KNOW + "\n" + LINE + tail + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.rows_of(out, "change")[0][0], "bad-line")
                self.assertEqual(self.written_in(log), [])
                self.unit.close()

    def test_a_line_that_names_an_address_cannot_name_an_object(self):
        self.full()
        self.stick(f"change NEventWatcher.exe at {AT + 4:x} expect 480 put 848{OBJECT}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "change")[0][0], "bad-line")
        self.assertEqual(self.written_in(log), [])

    def test_of_two_places_one_without_the_word_in_front_keeps_the_whole_line_from_being_carried_out(self):
        self.full()
        self.unit.plant(V, AT + 0x4000, *SOURCE)                      # the same numbers once more, with nothing in front of them
        self.stick(KNOW + "\n" + LINE.replace("places 1-1", "places 1-2") + OBJECT + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "change")[0][0], "not-carried-out")
        self.assertEqual(self.written_in(log), [])
        self.assertIn(PART, log)                                      # the first place is borne out,
        self.assertIn("change: the numbers at fc6a30 are not taken for part of an object of DTDVideoRenderer.dll", log)   # the second is not

    def test_the_way_back_in_a_later_start_goes_by_the_record_and_needs_no_object(self):
        self.full(table=None, declare=False)                          # whatever stood in front is gone: the record is what counts
        self.unit.plant(V, AT, *HIGH)
        self.unit.shown(V, 0xFC0000)
        self.expect_the_three()
        self.leave_record(7, *((V, AT + 4 * k, 480, 848, 848, "NEventWatcher.exe", 0xFC0000) for k in (1, 6, 15)))
        self.stick("restore\nown NEventWatcher.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(sorted(v for _, v in self.written_in(log)), [480, 480, 480])
        self.assertEqual(self.words(out, "NEventWatcher.exe.own", AT, 16), SOURCE)


AREA = (10, 424, 748, 480)                         # the area of the phone picture, as the phone program counts touches against it
FULL = (10, 64, 748, 848)                          # and where an enlarged picture lies
STANDARD = (0x41E30000, 0x48000)                   # where the car's standard library lay in every start that was read
SYNC = 0x41E570A0                                  # the address of the table of functions of one of its classes, as the copies held it
TOUCH = ("change DiPO.exe find " + ",".join(map(str, AREA)) + " places 2-2 put " + ",".join(map(str, FULL)))
AHEAD = " object NStandardLib.dll 24"
BEHIND = " object NStandardLib.dll -10"
ONE, TWO = 0x7DD91C, 0x9283C0                      # the two places, as they lay in T-0014


class TwoThingsOfTwoShapes(Changing):
    """The phone program keeps the area of the phone picture at two places, in two things of different shapes
    (docs/vehicle/phone-picture.md): in the first an object of the car's standard library follows the four numbers,
    0x10 bytes behind the first of them; in the second such an object stands 0x24 bytes ahead of them. Both lie in
    stretches that never show what they are. A line may say both things, and each place has to bear out one."""

    def phone(self, behind_one: int | None = SYNC, ahead_two: int | None = SYNC, look_at: bool = True) -> None:
        self.unit.program(P, "DiPO.exe", readable=[(0x11000, 0x30000), (0x7D0000, 0x7DF000), (0x920000, 0x92F000)], extent=0x20000)
        self.unit.library(P, "lib.dll", 0x40100000, 0x4000)
        self.unit.library(P, "NStandardLib.dll", *STANDARD)
        self.unit.alloc(P, 0x7D0000, 0x7DF000)                        # in use to their last page, both of them
        self.unit.alloc(P, 0x920000, 0x92F000)
        self.unit.plant(P, ONE, *AREA)
        self.unit.plant(P, TWO, *AREA)
        if behind_one is not None:
            self.unit.plant(P, ONE + 0x10, behind_one)
            self.unit.line(f"object {P:x} {ONE + 0x10:x}")
        if ahead_two is not None:
            self.unit.plant(P, TWO - 0x24, ahead_two)
            self.unit.line(f"object {P:x} {TWO - 0x24:x}")
        for at in (ONE, TWO):
            self.unit.expects_writes(P, at + 4, at + 8)
            self.unit.expects_writes(P, at + 12, at + 16)

    def run_line(self, line: str, ok: bool = True):
        self.stick("know DiPO.exe\n" + line + "\nown DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE if ok else None)
        row = [r[0] for r in support.rows(out) if r[4].startswith("change ")][0]
        return row, log, out

    def test_each_place_bears_out_one_of_the_two_things_the_line_says(self):
        self.phone()
        row, log, out = self.run_line(TOUCH + AHEAD + BEHIND)
        self.assertEqual(row, "changed")
        self.assertEqual(self.written(log), [(ONE + 4, 64), (ONE + 12, 848), (TWO + 4, 64), (TWO + 12, 848)])
        self.assertIn("the numbers at 7dd91c are part of an object of NStandardLib.dll: 10 bytes behind the first of them stands 41e570a0", log)
        self.assertIn("the numbers at 9283c0 are part of an object of NStandardLib.dll: 24 bytes ahead of them stands 41e570a0", log)
        self.assertEqual(self.words(out, "DiPO.exe.own", ONE, 4), FULL)
        self.assertEqual(self.words(out, "DiPO.exe.own", TWO, 4), FULL)

    def test_the_order_the_two_things_are_said_in_does_not_matter(self):
        self.phone()
        row, log, out = self.run_line(TOUCH + BEHIND + AHEAD)
        self.assertEqual(row, "changed")
        self.assertEqual(len(self.written(log)), 4)

    def test_what_was_changed_so_is_put_back(self):
        self.phone()
        self.stick("know DiPO.exe\n" + TOUCH + AHEAD + BEHIND + "\nrestore\nown DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([v for _, v in self.written(log)], [64, 848, 64, 848, 480, 424, 480, 424])
        self.assertEqual(self.words(out, "DiPO.exe.own", ONE, 4), AREA)
        self.assertEqual(self.words(out, "DiPO.exe.own", TWO, 4), AREA)
        self.assertEqual(self.record(), [])

    def test_with_one_of_the_two_things_said_the_other_place_is_not_borne_out_and_nothing_is_written(self):
        for tail, place in ((AHEAD, "7dd91c"), (BEHIND, "9283c0")):
            with self.subTest(said=tail):
                self.setUp()
                self.phone()
                row, log, out = self.run_line(TOUCH + tail, ok=False)
                self.assertEqual(row, "not-carried-out")
                self.assertEqual(self.written(log), [])
                self.assertIn(f"change: the numbers at {place} are not taken for part of an object of NStandardLib.dll", log)
                self.unit.close()

    def test_a_place_that_bears_out_neither_keeps_the_whole_line_from_being_carried_out(self):
        for name, kwargs in (("nothing behind the first", dict(behind_one=None)), ("no address of the library behind the first", dict(behind_one=0x40100820)),
                             ("nothing ahead of the second", dict(ahead_two=None)), ("no address of the library ahead of the second", dict(ahead_two=0x41E78000))):
            with self.subTest(case=name):
                self.setUp()
                self.phone(**kwargs)
                row, log, out = self.run_line(TOUCH + AHEAD + BEHIND, ok=False)
                self.assertEqual(row, "not-carried-out")
                self.assertEqual(self.written(log), [])
                self.assertIn("(and what else the line says of them does not hold either)", log)
                self.unit.close()

    def test_half_a_line_about_two_things_is_never_acted_on(self):
        for tail in (AHEAD + BEHIND + AHEAD,                              # three
                     AHEAD + " object NStandardLib.dll -c",               # behind, and inside the line's own four numbers
                     AHEAD + " object NStandardLib.dll -",                # no distance
                     AHEAD + " object NStandardLib.dll --10", AHEAD + " object NStandardLib.dll -12",
                     AHEAD + " object", AHEAD + " object NStandardLib.dll", AHEAD + BEHIND + " more"):
            with self.subTest(tail=tail):
                self.setUp()
                self.phone()
                row, log, out = self.run_line(TOUCH + tail, ok=False)
                self.assertEqual(row, "bad-line")
                self.assertEqual(self.written(log), [])
                self.unit.close()

    def test_behind_begins_right_after_the_last_of_the_lines_numbers(self):
        # -10 is the first word behind the four numbers: allowed. With five numbers in the line it would lie inside them.
        self.phone()
        five = "change DiPO.exe find 10,424,748,480,1105555616 places 1-1 put 10,64,748,848,1105555616"
        row, log, out = self.run_line(five + " object NStandardLib.dll -10", ok=False)
        self.assertEqual(row, "bad-line")
        self.assertEqual(self.written(log), [])

    def test_a_word_behind_the_numbers_has_to_lie_in_the_same_stretch(self):
        # The four numbers are the last words of their stretch: 0x10 bytes behind the first of them another stretch
        # begins, and what stands there says nothing of the stretch the numbers lie in.
        self.unit.program(P, "DiPO.exe", readable=[(0x11000, 0x30000), (0x7D0000, 0x7DF000), (0x7DF000, 0x7E0000), (0x920000, 0x92F000)], extent=0x20000)
        self.unit.library(P, "lib.dll", 0x40100000, 0x4000)
        self.unit.library(P, "NStandardLib.dll", *STANDARD)
        self.unit.alloc(P, 0x7D0000, 0x7DF000)
        self.unit.alloc(P, 0x7DF000, 0x7E0000)
        self.unit.alloc(P, 0x920000, 0x92F000)
        last = 0x7DEFF0
        self.unit.plant(P, last, *AREA)
        self.unit.plant(P, last + 0x10, SYNC)                         # the first word of the next stretch
        self.unit.line(f"object {P:x} {last + 0x10:x}")
        self.unit.plant(P, TWO, *AREA)
        self.unit.plant(P, TWO - 0x24, SYNC)
        self.unit.line(f"object {P:x} {TWO - 0x24:x}")
        row, log, out = self.run_line(TOUCH + AHEAD + BEHIND, ok=False)
        self.assertEqual(row, "not-carried-out")
        self.assertEqual(self.written(log), [])
        self.assertIn("change: the numbers at 7deff0 are not taken for part of an object of NStandardLib.dll", log)

    def test_without_a_look_through_the_program_neither_thing_is_gone_by(self):
        self.phone()
        self.stick(TOUCH + AHEAD + BEHIND + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual([r[0] for r in support.rows(out) if r[4].startswith("change ")], ["not-carried-out"])
        self.assertEqual(self.written(log), [])


class OneChangeThatNeedsAnother(VideoChain):
    """A plan makes one change before a phone session and another during it that has sense only where the first was made.
    "needs NAME" stands between them: without a word that stands changed in that program, nothing after it changes
    anything; the way back is made whatever it found."""

    def both(self) -> None:
        self.a_phone_program(0x40100)                                 # DiPO.exe, with the six numbers
        self.video()
        self.expect_the_three()
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")

    def rows_about(self, out: Path) -> list[tuple[str, str]]:
        return [(r[0], r[4].split(":")[0] if r[4].startswith("needs") else r[4].split(" ")[0]) for r in support.rows(out)
                if r[4].split(" ")[0].rstrip(":") in ("change", "needs", "plane", "restore")]

    def test_where_the_first_change_stands_the_second_is_made(self):
        self.both()
        self.stick(f"{FIND}\n{KNOW}\n{LATER}\nneeds DiPO.exe\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_about(out), [("changed", "change"), ("there", "needs DiPO.exe"), ("changed", "change")])
        self.assertIn("change: 2 words stand on record as changed in DiPO.exe: the lines after this one are carried out", log)
        self.assertEqual([v for _, v in self.written_in(log)], [848, 848, 848])

    def test_where_the_first_change_was_not_made_nothing_after_it_changes_anything(self):
        self.both()
        self.unit.line("display-writes 4")                            # (the made-up unit would let the plane be moved)
        self.stick(f"{KNOW}\n{LATER}\nneeds DiPO.exe\n{LINE}\nplane 4 from 748,480 to 748,848 top 64\nplanes\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)   # and nothing of it counts as a failure
        self.assertEqual(self.rows_about(out)[:4], [("not-there", "needs DiPO.exe"), ("left-out", "change"), ("left-out", "plane"), ("plane", "plane")])
        self.assertEqual(self.written_in(log), [])
        self.assertNotIn("the display driver writes", log)
        self.assertIn("no word stands on record as changed in a running DiPO.exe", log)
        self.assertIn(("nothing-to-restore", "restore"), self.rows_about(out))   # the way back is still a line of the plan

    def test_words_that_were_put_back_do_not_count_as_standing(self):
        self.both()
        self.stick(f"{FIND}\nrestore\n{KNOW}\n{LATER}\nneeds DiPO.exe\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_about(out), [("changed", "change"), ("restored", "restore"), ("not-there", "needs DiPO.exe"), ("left-out", "change")])
        self.assertEqual(self.written_in(log), [])

    def test_words_changed_in_another_program_do_not_count(self):
        self.both()
        self.stick(f"{FIND}\n{KNOW}\n{LATER}\nneeds Other.exe\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_about(out)[1:], [("not-there", "needs Other.exe"), ("left-out", "change")])
        self.assertEqual(self.written_in(log), [])

    def test_half_a_line_bars_what_follows_as_well(self):
        self.both()
        for line in ("needs DiPO.exe now", "needs"):
            with self.subTest(line=line):
                self.setUp()
                self.both()
                self.stick(f"{FIND}\n{KNOW}\n{LATER}\n{line}\n{LINE}\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.written_in(log), [])
                self.assertEqual([r[0] for r in self.rows_about(out)], ["changed", "bad-line", "left-out"])
                self.unit.close()

    def test_a_line_whose_numbers_stand_as_wanted_already_has_nothing_to_do_and_fails_nothing(self):
        # A line may stand in a plan twice, so that a second try is made where the first came too early.
        self.both()
        self.stick(f"{KNOW}\n{LATER}\n{LINE}\n{LINE}\nown NEventWatcher.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in self.rows_of(out, "change")], ["changed", "as-wanted-already"])
        self.assertEqual([v for _, v in self.written_in(log)], [848, 848, 848])
        self.assertIn("change: the numbers the line is to put stand at 1 places already, and the ones it expects at none: nothing is written", log)
        self.assertEqual(self.words(out, "NEventWatcher.exe.own", AT, 16), HIGH)

    def test_numbers_that_stand_as_wanted_at_more_places_than_the_line_allows_are_a_refusal_as_before(self):
        self.both()
        self.unit.plant(V, AT, *HIGH)
        self.unit.plant(V, AT + 0x1000, *HIGH)
        self.stick(f"{KNOW}\n{LATER}\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "change")[0][0], "found-at-another-number-of-places")
        self.assertEqual(self.written_in(log), [])

    def test_numbers_that_stand_nowhere_are_a_refusal_as_before(self):
        self.both()
        self.unit.plant(V, AT + 4, 481)                               # neither what the line expects nor what it is to put
        self.stick(f"{KNOW}\n{LATER}\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "change")[0][0], "found-at-another-number-of-places")


class TheWayBackWhenAPlanEndsBeforeItsLine(Changing):
    """Found by the second reader: the way back was a line of the plan and nothing else, so that a plan that was stopped,
    or lost the stick, before that line left everything as it had changed it."""

    def test_a_plan_that_loses_the_stick_before_its_restore_line_still_makes_the_way_back(self):
        self.a_phone_program(0x40100)
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")
        self.unit.line("display-writes 4")
        for i in range(60):
            self.unit.file(f"\\Windows\\many\\f{i:02}.bin", bytes([i]) * 20_000)
        self.stick(FIND + "\nplane 4 from 748,480 to 748,848 top 64\ntree \\Windows\\many\nrestore\n")
        self.unit.line("away 90 0")                                    # the stick goes in the middle of the sixty files
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("Kan ikke skrive til minnepinnen lenger", log)
        self.assertIn('copy: the plan ended before its line "restore": the way back is made now', log)
        self.assertEqual([v for _, v in self.written(log)], [135, 87, 86, 134])
        self.assertIn("planes: plane 4 is put back: shown 748 by 480 at 10,414", log)
        self.assertEqual(self.record(), [])
        self.assertEqual(self.unit.real(DATA + "\\planes.txt").read_bytes().split(b"\r\n")[1][:5], b"end 0")

    def test_an_away_line_that_waits_in_vain_ends_the_plan_and_the_way_back_is_made_at_once(self):
        # No phone was connected. What stands changed is not left changed while the lines for a session wait and read in
        # vain, and nothing that is meant for a session is done without one.
        self.a_phone_program(0x40100)
        self.unit.line("display")
        self.unit.line("display-plane 4 748 480 10 414")
        self.stick(FIND + "\naway 1\nplane 4 from 748,480 to 748,848 top 64\nwait NoSuch.dll 60\nreport\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("no phone session began in the time the plan gave it, and the plan ends here", log)
        self.assertIn('copy: the plan ended before its line "restore": the way back is made now', log)
        for line in ("copy: plane", "copy: wait", "copy: report"):
            self.assertNotIn(line, log)
        self.assertEqual([v for _, v in self.written(log)], [135, 87, 86, 134])
        self.assertEqual(self.record(), [])
        self.assertNotIn("the display driver writes", log)

    def test_a_plan_without_such_a_line_is_not_given_one(self):
        self.a_phone_program(0x40100)
        for i in range(60):
            self.unit.file(f"\\Windows\\many\\f{i:02}.bin", bytes([i]) * 20_000)
        self.stick(FIND + "\ntree \\Windows\\many\nreport\n")
        self.unit.line("away 90 0")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("Kan ikke skrive til minnepinnen lenger", log)
        self.assertNotIn("copy: report", log)
        self.assertNotIn("the way back is made now", log)
        self.assertEqual([v for _, v in self.written(log)], [135, 87])

    def test_a_plan_that_came_to_its_restore_line_does_not_make_the_way_back_twice(self):
        self.a_phone_program(0x40100)
        for i in range(60):
            self.unit.file(f"\\Windows\\many\\f{i:02}.bin", bytes([i]) * 20_000)
        self.stick(FIND + "\nrestore\ntree \\Windows\\many\nreport\n")    # it ends in the tree, with one line left
        self.unit.line("away 90 0")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("Kan ikke skrive til minnepinnen lenger", log)
        self.assertNotIn("copy: report", log)                          # it did end before its last line
        self.assertNotIn("the way back is made now", log)
        self.assertEqual([v for _, v in self.written(log)], [135, 87, 86, 134])


class TheCopysInstructionWhereThePageIsNotOpened(Changing):
    """Rule 6 as the car taught it (T-0014): the unit did not open the page of the copy's instruction. The one write is
    then tried into the page as it stands, in the copy and nowhere else, and what the copy saw decides."""

    def proof(self, *lines: str) -> str:
        self.a_phone_program(0x40100)
        for line in lines:
            self.unit.line(line)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([v for _, v in self.written(log)], [135, 87])          # the numbers of the car's program are changed either way
        return log

    def test_a_system_that_takes_the_write_into_the_closed_page_proves_code(self):
        log = self.proof("noprotect 87", "code-takes-closed")
        order = ["(error 87); the one write is tried into the page as it stands",
                 "stand-in: a word is written into the copy that is to be changed, at its instruction: e30a0502",
                 "change: the copy's page was not opened, took the write as it stood and is what it was; the system said yes to telling the processor",
                 "stand-in: the copy that is to be changed ends with code 23",
                 "change: proven for memory that can be written: yes; for memory that cannot (code): yes"]
        at = 0
        for wanted in order:
            at = log.index(wanted, at)
        self.assertNotIn("opened for that write and closed again", log)

    def test_a_system_that_takes_neither_leaves_code_unproven_and_says_both_refusals(self):
        log = self.proof("noprotect 87")
        self.assertIn("(error 87); the one write is tried into the page as it stands", log)
        self.assertIn("change: the system did not take that write either, error 5", log)
        self.assertRegex(log, r"change: the system does not open the page of [0-9a-f]+ for writing, error 87: nothing is written")
        self.assertIn("change: the copy ended with code 21; its instruction was not written: it saw its numbers change, and not its instruction", log)
        self.assertIn("proven for memory that can be written: yes; for memory that cannot (code): NO", log)
        self.assertNotIn("is written into the copy that is to be changed, at its instruction", log)

    def test_a_write_into_the_closed_page_that_the_processor_is_not_told_of_does_not_prove_code(self):
        log = self.proof("noprotect 87", "code-takes-closed", "noflush")
        self.assertIn("took the write as it stood and is what it was; the system SAID NO to telling the processor", log)
        self.assertIn("proven for memory that can be written: yes; for memory that cannot (code): NO", log)


if __name__ == "__main__":
    unittest.main()
