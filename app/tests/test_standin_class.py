# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""A change line that says which class its numbers are part of (src/change.inc, rule 3, the last paragraph; from
version 0.7.1), against the made-up unit.

The home screen program of the car keeps some 240 MB of its own in use, 200 MB of it in two stretches that are in use
from end to end, and what it draws is made of small objects of the interface engine's classes (its maps, T-0011 to
T-0016; docs/vehicle/phone-picture.md). A line that ends with "class LIBRARY OFFSET DISTANCE" looks for its numbers
only in runs of at most one megabyte, and a place counts only where the word DISTANCE bytes ahead of the first number
holds exactly the address of the table of functions that lies OFFSET bytes into that library.

The made-up home screen program here has what the car's maps show: its own file, the two long runs, and a stretch in
use to its last page with the object the line is for. The same five numbers stand in an object of another class of the
same library and in a thing with no table of functions at all: neither is a place of the line.

The made-up unit holds the program to its rules from the other side, as in the other tests: a write anywhere the test
does not expect one, or into memory that is not shown to be the program's own, is a VIOLATION.

    python -m unittest discover -s app/tests -v
"""
from __future__ import annotations

import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402
from test_standin import DONE  # noqa: E402
from test_standin_change import Changing, run_of  # noqa: E402
from test_standin_planes import MOVE, Display  # noqa: E402

H = 0x0D000003                                     # the made-up home screen program
NAME = "HMIManager.exe"
ENGINE = (0x420A0000, 0x16C000)                    # where the interface engine's library lay in every run read, and how large it is
OFFSET = 0xE96DC                                   # how far into it the table of functions of the stand-in's class lies
TABLE = ENGINE[0] + OFFSET                         # so this is what an object of that class has as its first word
LAYOUT = ENGINE[0] + 0xE8F54                       # the table of another class of the same library (made up; any other address inside it)
SMALL = (1, 0, 0, 748, 480)                        # "visible", x, y, width and height of the stand-in, as T-0014 held them
LARGE = (1, 0, 0xFFFFFEA2, 748, 848)               # and with y at -350 and the full height
LINE = "change HMIManager.exe find 1,0,0,748,480 places 1-2 put 1,0,0xFFFFFEA2,748,848"
CLASS = " class EBLib.dll e96dc c"
KNOW = "know HMIManager.exe"
STRETCH = (0x1D500000, 0x1D50F000)                 # the stretch the stand-in lay in then: fifteen pages, in use to the last
OBJECT = 0x1D5083B0                                # where the stand-in lay
AT = OBJECT + 0xC                                  # and its five numbers
Y, HEIGHT = AT + 8, AT + 16                        # the two words the line changes
OF_ANOTHER_CLASS = 0x1D502000                      # an object of another class with the same five numbers
OF_NO_CLASS = 0x1D504100                           # the same five numbers with nothing in front of them
LONG = ((0x03A80000, 0x06280000), (0x0C1B0000, 0x16130000))   # the two runs in use from end to end, as the car's maps show them
PASSED = sum(end - start for start, end in LONG) // support.PAGE
MB = 0x100000
THE_PLACES = "change: the 5 numbers stand at %d places in what HMIManager.exe holds of its own"
ELSEWHERE = ("change: those are the places where the numbers are part of an object of the line's class; at %d more places they stand in "
             "something else, which is no place of the line and is left alone")
PASSED_OVER = "change: %d pages in %d runs of more than 1024 kB were passed over and not looked through"
NOT_OF_THE_CLASS = "the word named does not hold the address of the table of functions of the line's class"


class HomeScreen(Changing):
    """The made-up home screen program, and what the tests below ask of a run."""

    def home(self, full: bool = True, long_runs: bool = False, table: int | None = TABLE, declare: bool = True, others: bool = True,
             engine: bool = True, more: tuple[tuple[int, int], ...] = ()) -> None:
        """Its own file from 10000 to 30000 (the page with its header is not in memory, as on the unit), the engine's
        library, and the stretch with the stand-in.
        full: that stretch is in use to its last page, as in the car; otherwise two more pages of it are only set aside.
        long_runs: the two runs of 40 and 159.5 MB that are in use from end to end.
        table: what the stand-in's first word holds. declare: the made-up unit is told that an object lies there.
        others: the same five numbers in an object of another class, and with nothing in front of them.
        more: further addresses in use."""
        self.unit.program(H, NAME, readable=[(0x11000, 0x30000), STRETCH, *(LONG if long_runs else ()), *more], extent=0x20000)
        self.unit.library(H, "lib.dll", 0x40100000, 0x4000)
        if engine:
            self.unit.library(H, "EBLib.dll", *ENGINE)
        self.unit.alloc(H, STRETCH[0], STRETCH[1] + (0 if full else 0x2000))
        self.unit.plant(H, AT, *SMALL)
        if table is not None:
            self.unit.plant(H, OBJECT, table)
        if declare:
            self.unit.line(f"object {H:x} {OBJECT:x}")
        if others:
            self.unit.plant(H, OF_ANOTHER_CLASS, LAYOUT)
            self.unit.plant(H, OF_ANOTHER_CLASS + 0xC, *SMALL)
            self.unit.plant(H, OF_NO_CLASS, *SMALL)

    def expect_the_two(self, at: int = AT) -> None:
        for word in (at + 8, at + 16):             # y and the height, and no other word
            self.unit.expects_writes(H, word, word + 4)

    def one_more(self, where: int, table: int = TABLE, declare: bool = True) -> None:
        """One more object with the five numbers, in the stand-in's stretch."""
        self.unit.plant(H, where, table)
        self.unit.plant(H, where + 0xC, *SMALL)
        if declare:
            self.unit.line(f"object {H:x} {where:x}")

    def written_in(self, log: str) -> list[tuple[int, int]]:
        return self.written(log, NAME)

    def rows_of(self, out: Path, *first: str) -> list[tuple[str, str]]:
        return [(r[0], r[4]) for r in support.rows(out) if r[4].split(" ")[0].rstrip(":") in first]

    def refused(self, plan: str, why: str, row: str = "not-carried-out", timeout: int = 180) -> str:
        self.stick(plan)
        code, log, out = self.run_unit("--job", "copy", timeout=timeout)
        self.assertEqual(self.rows_of(out, "change")[-1][0], row, log)
        self.assertEqual(self.written_in(log), [])
        self.assertIn(why, log)
        return log


class NumbersOfOneClass(HomeScreen):
    """What the line is for: the two words of the one object of its class, and nothing else."""

    def test_the_two_words_of_the_object_of_the_class_are_changed_and_nothing_else(self):
        self.home()
        self.expect_the_two()
        self.stick(f"{KNOW}\n{LINE}{CLASS}\nown HMIManager.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_of(out, "change"), [("changed", LINE + CLASS)])
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848)])
        self.assertEqual(self.words(out, "HMIManager.exe.own", AT, 5), LARGE)
        # The same numbers in the object of another class and in the thing with no table stand as they stood.
        self.assertEqual(self.words(out, "HMIManager.exe.own", OF_ANOTHER_CLASS + 0xC, 5), SMALL)
        self.assertEqual(self.words(out, "HMIManager.exe.own", OF_NO_CLASS, 5), SMALL)
        self.assertEqual(self.words(out, "HMIManager.exe.own", OBJECT, 1), (TABLE,))
        self.assertIn("change: 2 words changed at 1 places in HMIManager.exe (0d000003)", log)

    def test_the_count_of_places_is_the_count_of_the_class_and_the_log_says_how_many_stand_elsewhere(self):
        self.home()
        self.expect_the_two()
        self.stick(f"{KNOW}\n{LINE}{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn(THE_PLACES % 1, log)
        self.assertIn(ELSEWHERE % 2, log)
        self.assertIn(PASSED_OVER % (0, 0), log)
        self.assertIn("change: the line's class is the one whose table of functions lies e96dc bytes into EBLib.dll, which HMIManager.exe has "
                      "loaded at 420a0000 (16c000 bytes): a place counts only where 421896dc stands c bytes ahead of its first number", log)

    def test_the_same_line_without_the_class_finds_three_places_and_is_refused(self):
        self.home()
        log = self.refused(f"{KNOW}\n{LINE}\n", THE_PLACES % 3, row="found-at-another-number-of-places")
        self.assertNotIn("the line's class", log)

    def test_two_objects_of_the_class_are_both_changed_where_the_line_allows_two_places(self):
        self.home()
        self.one_more(0x1D50A000)
        self.expect_the_two()
        self.expect_the_two(0x1D50A00C)
        self.stick(f"{KNOW}\n{LINE}{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848), (0x1D50A014, 0xFFFFFEA2), (0x1D50A01C, 848)])
        self.assertIn(THE_PLACES % 2, log)

    def test_three_objects_of_the_class_are_more_than_the_line_allows_and_nothing_is_written(self):
        self.home()
        self.one_more(0x1D50A000)
        self.one_more(0x1D50C000)
        log = self.refused(f"{KNOW}\n{LINE}{CLASS}\n", THE_PLACES % 3, row="found-at-another-number-of-places")
        self.assertIn(ELSEWHERE % 2, log)

    def test_the_same_line_a_second_time_finds_what_it_put_and_writes_nothing(self):
        self.home()
        self.expect_the_two()
        self.stick(f"{KNOW}\n{LINE}{CLASS}\n{LINE}{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_of(out, "change"), [("changed", LINE + CLASS), ("as-wanted-already", LINE + CLASS)])
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848)])
        self.assertIn("change: the numbers the line is to put stand at 1 places already, and the ones it expects at none: nothing is written", log)
        # What a search met is counted anew for every search: both lines say two, not two and four.
        self.assertEqual(log.count(ELSEWHERE % 2), 2)
        self.assertNotIn(ELSEWHERE % 4, log)

    def test_what_another_class_holds_as_wanted_already_does_not_count_for_the_line(self):
        # The numbers the line is to put stand in an object of another class, and the ones it expects nowhere: that is
        # not the line's work found done, it is a line with no place.
        self.home(table=LAYOUT, others=False)
        self.unit.plant(H, AT, *LARGE)
        log = self.refused(f"{KNOW}\n{LINE}{CLASS}\n", THE_PLACES % 0, row="found-at-another-number-of-places")
        self.assertNotIn("stand at 1 places already", log)


class WhichStretch(HomeScreen):
    """Rule 4 for such a line. In a stretch that shows nothing, the word of the class is the proof of the last way."""

    def test_in_a_stretch_in_use_to_its_last_page_the_line_is_carried_out_after_a_look_through_the_program(self):
        self.home()
        self.expect_the_two()
        self.stick(f"{KNOW}\n{LINE}{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848)])
        self.assertIn("the numbers at 1d5083bc are part of an object of EBLib.dll: c bytes ahead of them stands 421896dc, an address inside "
                      "that library as the program has it loaded (420a0000, 16c000 bytes): the stretch is taken to hold what the program makes "
                      "while it runs (rule 4, the last way); it is the address of the table of functions of the line's class, and no other would do", log)
        self.assertEqual(log.count("are part of an object of EBLib.dll"), 1)   # said once for the place, not for each of its five words
        self.assertEqual(self.stretches(), {Y: STRETCH[0], HEIGHT: STRETCH[0]})
        self.assertEqual(self.runs(), {word: run_of(SMALL, LARGE, AT) for word in (Y, HEIGHT)})

    def test_without_the_look_it_is_refused_there(self):
        self.home()
        self.refused(f"{LINE}{CLASS}\n", "no look through the program has seen this stretch in this run")

    def test_in_a_stretch_that_shows_itself_it_is_carried_out_without_a_look(self):
        self.home(full=False, declare=False)
        self.expect_the_two()
        self.stick(f"{LINE}{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848)])
        self.assertIn(ELSEWHERE % 2, log)
        self.assertNotIn("rule 4, the last way", log)

    def test_in_a_stretch_that_shows_nothing_any_other_address_inside_the_library_is_no_proof(self):
        # The word in front is the class's when the line looks for its places and when it looks at them again, and holds
        # the address of another class's table by the time the stretch is asked about (the fourth read of the word):
        # an address inside the library, which would do for a line with "object", and does not for a line with "class".
        self.home()
        self.unit.line(f"drift {H:x} {OBJECT:x} {LAYOUT} 4")
        log = self.refused(f"{KNOW}\n{LINE}{CLASS}\n", NOT_OF_THE_CLASS)
        self.assertNotIn("rule 4, the last way", log)
        self.assertEqual(self.record(), [])


class WhatASearchLooksThrough(HomeScreen):
    """A run of pages in use that is longer than one megabyte is passed over, and the log says how much that was."""

    def test_with_more_in_long_runs_than_a_search_reads_the_line_is_carried_out_and_says_what_it_passed_over(self):
        self.home(long_runs=True)
        self.expect_the_two()
        self.stick(f"{KNOW}\n{LINE}{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848)])
        self.assertEqual(PASSED, 51072)
        self.assertIn(PASSED_OVER % (PASSED, 2) + ": the count of places is the count of what was looked through", log)
        self.assertIn(THE_PLACES % 1, log)
        self.assertNotIn("THE SEARCH WAS NOT MADE WHOLE", log)

    def test_the_same_line_without_the_class_gives_the_search_up_as_the_version_before_did(self):
        self.home(long_runs=True)
        log = self.refused(f"{KNOW}\n{LINE}\n", "THE SEARCH WAS NOT MADE WHOLE", row="search-not-whole", timeout=600)
        self.assertNotIn("passed over", log)

    def test_the_same_numbers_with_the_word_of_the_class_in_front_inside_a_long_run_are_not_seen(self):
        self.home(long_runs=True)
        self.one_more(0x04000000, declare=False)                      # 5.5 MB into the first long run
        self.expect_the_two()                                          # and the made-up unit expects no write there
        self.stick(f"{KNOW}\n{LINE}{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848)])
        self.assertIn(THE_PLACES % 1, log)
        self.assertIn(ELSEWHERE % 2, log)

    def test_a_run_of_one_megabyte_is_read_and_one_of_a_page_more_is_not(self):
        for pages_more, places in ((0, 1), (1, 0)):
            with self.subTest(pages_more=pages_more):
                self.setUp()
                end = 0x20000000 + MB + pages_more * support.PAGE
                self.home(others=False, table=None, declare=False, more=((0x20000000, end),))
                self.unit.plant(H, AT, 7, 7, 7, 7, 7)                  # nothing at the usual place this time
                self.unit.alloc(H, 0x20000000, end + 0x2000)           # a stretch that shows itself: one megabyte in use, or a page more
                self.unit.plant(H, 0x20080000, TABLE)
                self.unit.plant(H, 0x2008000C, *SMALL)
                if places:
                    self.expect_the_two(0x2008000C)
                self.stick(f"{LINE}{CLASS}\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertIn(THE_PLACES % places, log)
                self.assertIn(PASSED_OVER % ((257, 1) if pages_more else (0, 0)), log)
                self.assertEqual(self.written_in(log), [(0x20080014, 0xFFFFFEA2), (0x2008001C, 848)] if places else [])
                self.assertEqual(self.rows_of(out, "change")[0][0], "changed" if places else "found-at-another-number-of-places")
                self.unit.close()

    def test_a_run_ends_where_the_stretch_does(self):
        # Two stretches that lie against each other, each three quarters of a megabyte in use: one and a half megabytes
        # of pages in use that follow on each other, and two runs, both read. The object lies in the second.
        first, second = (0x21000000, 0x210C0000), (0x210C0000, 0x21180000)
        self.home(others=False, table=None, declare=False, more=(first, second))
        self.unit.plant(H, AT, 7, 7, 7, 7, 7)
        self.unit.alloc(H, *first)                                     # in use to its last page
        self.unit.alloc(H, second[0], second[1] + 0x2000)              # shows itself
        self.unit.plant(H, 0x21100000, TABLE)
        self.unit.plant(H, 0x2110000C, *SMALL)
        self.expect_the_two(0x2110000C)
        self.stick(f"{LINE}{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(0x21100014, 0xFFFFFEA2), (0x2110001C, 848)])
        self.assertIn(PASSED_OVER % (0, 0), log)

    def test_where_the_system_gives_no_answer_behind_a_run_the_search_is_not_whole(self):
        self.home()
        self.unit.line(f"silent-at {H:x} {STRETCH[1]:x} {STRETCH[1] + 0x1000:x}")   # the page right behind the stand-in's stretch
        log = self.refused(f"{KNOW}\n{LINE}{CLASS}\n", "THE SEARCH WAS NOT MADE WHOLE", row="search-not-whole")
        self.assertIn(f"change: the system gave no answer about its addresses from {STRETCH[1]:x} on", log)
        self.assertIn(THE_PLACES % 0, log)                             # nothing of a run whose end is not known is read


class WhatMakesAPlace(HomeScreen):
    """A place counts only by its class: the word in front, in a page in use of the same stretch that the program can
    write, holding exactly that one address."""

    def test_the_word_of_the_class_in_another_stretch_than_the_numbers_makes_no_place(self):
        # The numbers stand four bytes into their stretch; twelve bytes ahead of them is the last page of the stretch
        # before, and there the address of the class's table stands.
        before, own = (0x22000000, 0x22010000), (0x22010000, 0x22020000)
        self.home(others=False, table=None, declare=False, more=(before, own))
        self.unit.plant(H, AT, 7, 7, 7, 7, 7)
        self.unit.alloc(H, *before)
        self.unit.alloc(H, own[0], own[1] + 0x2000)
        self.unit.plant(H, 0x22010004, *SMALL)
        self.unit.plant(H, 0x22010004 - 0xC, TABLE)
        log = self.refused(f"{KNOW}\n{LINE}{CLASS}\n", THE_PLACES % 0, row="found-at-another-number-of-places")
        self.assertIn(ELSEWHERE % 1, log)

    def test_a_word_of_the_class_in_a_page_the_program_cannot_write_makes_no_place(self):
        # The numbers stand at the start of a page and the word twelve bytes ahead of them at the end of the page before,
        # which the system calls one the program cannot write from the second question about it (the first is the
        # search's, before it reads the page; the second asks where the word of the class stands).
        self.home(others=False, table=None, declare=False)
        self.unit.plant(H, AT, 7, 7, 7, 7, 7)
        self.unit.plant(H, 0x1D50A004, *SMALL)
        self.unit.plant(H, 0x1D509FF8, TABLE)
        self.unit.line(f"closes {H:x} 1d509000 2")
        log = self.refused(f"{KNOW}\n{LINE}{CLASS}\n", THE_PLACES % 0, row="found-at-another-number-of-places")
        self.assertIn(ELSEWHERE % 1, log)

    def test_numbers_in_a_page_the_program_cannot_write_make_no_place(self):
        # The same two pages the other way round: the page the numbers begin in is called one the program cannot write
        # from the second question about it, which is the one that asks whether the numbers there are a place.
        self.home(others=False, table=None, declare=False)
        self.unit.plant(H, AT, 7, 7, 7, 7, 7)
        self.unit.plant(H, 0x1D50A004, *SMALL)
        self.unit.plant(H, 0x1D509FF8, TABLE)
        self.unit.line(f"closes {H:x} 1d50a000 2")
        log = self.refused(f"{KNOW}\n{LINE}{CLASS}\n", THE_PLACES % 0, row="found-at-another-number-of-places")
        self.assertIn(ELSEWHERE % 1, log)

    def test_a_word_of_the_class_that_cannot_be_read_leaves_the_search_not_whole(self):
        # The page is read by the search; the read of the one word, right after, fails.
        self.home()
        self.unit.line(f"noread-at {H:x} {OBJECT:x} {OBJECT + 4:x} 2")
        log = self.refused(f"{KNOW}\n{LINE}{CLASS}\n", "change: at 1 places it could not be asked or read what the numbers are part of",
                           row="search-not-whole")
        self.assertIn(THE_PLACES % 0 + "; THE SEARCH WAS NOT MADE WHOLE", log)

    def test_a_page_the_system_no_longer_answers_about_leaves_the_search_not_whole(self):
        # The first question about the stand-in's page is the search's, before it reads the page; from the second on
        # the system gives no answer about it.
        self.home()
        self.unit.line(f"silent-from {H:x} {OBJECT & ~0xFFF:x} 2")
        log = self.refused(f"{KNOW}\n{LINE}{CLASS}\n", "change: at 1 places it could not be asked or read what the numbers are part of",
                           row="search-not-whole")
        self.assertIn("THE SEARCH WAS NOT MADE WHOLE", log)

    def test_the_word_of_the_class_is_looked_at_again_before_anything_goes_on_record_and_right_before_the_writes(self):
        # The word in front of the numbers is read nine times before the first write in a stretch that shows nothing:
        # with its page by the search (1), by the search for the place's class (2), once more before anything goes on
        # record (3), for each of the five numbers when their stretch is asked about (4 to 8), and with the last look at
        # the place (9). A tenth read there is not. Why the word bears nothing out is said once for a place, at its
        # first number; at a later number the log says what follows from it: the stretch shows nothing.
        gone = "change: at 1d5083bc the numbers are no longer part of an object of the line's class"
        shows_nothing = "no page of its stretch is only set aside, so that it cannot be told from a view of a file: nothing is written there"
        for read, said, row in ((2, THE_PLACES % 0, "found-at-another-number-of-places"),
                                (3, gone + ": nothing is written", "not-carried-out"),
                                (4, NOT_OF_THE_CLASS, "not-carried-out"),
                                (5, shows_nothing, "not-carried-out"),
                                (8, shows_nothing, "not-carried-out"),
                                (9, gone + ", or that can no longer be asked or read: nothing more is written", "not-carried-out")):
            with self.subTest(read=read):
                self.setUp()
                self.home()
                self.unit.line(f"drift {H:x} {OBJECT:x} {LAYOUT} {read}")   # the home screen makes another thing there just then
                self.refused(f"{KNOW}\n{LINE}{CLASS}\n", said, row=row)
                self.assertEqual(self.record(), [])                   # where it was on record by then, it is off it again
                self.unit.close()

    def test_a_word_of_the_class_that_changes_after_the_last_look_is_the_home_screens_own_business(self):
        # The control for the test above: there is no tenth read of the word before the writes.
        self.home()
        self.expect_the_two()
        self.unit.line(f"drift {H:x} {OBJECT:x} {LAYOUT} 10")
        self.stick(f"{KNOW}\n{LINE}{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848)])

    def test_in_a_stretch_that_shows_itself_the_word_is_looked_at_again_as_well(self):
        # There the stretch needs no proof from the word, and the word is read four times: with its page (1), for the
        # place's class (2), before anything goes on record (3) and with the last look (4).
        gone = "change: at 1d5083bc the numbers are no longer part of an object of the line's class"
        for read, said in ((3, gone + ": nothing is written"), (4, gone + ", or that can no longer be asked or read: nothing more is written")):
            with self.subTest(read=read):
                self.setUp()
                self.home(full=False, declare=False)
                self.unit.line(f"drift {H:x} {OBJECT:x} {LAYOUT} {read}")
                self.refused(f"{LINE}{CLASS}\n", said)
                self.assertEqual(self.record(), [])
                self.unit.close()

    def test_a_word_of_the_class_that_cannot_be_read_at_the_later_looks_stops_the_line(self):
        for read, said in ((3, "change: at 1d5083bc it can no longer be asked or read what the numbers are part of: nothing is written"),
                           (4, "or that can no longer be asked or read: nothing more is written")):
            with self.subTest(read=read):
                self.setUp()
                self.home(full=False, declare=False)
                self.unit.line(f"noread-at {H:x} {OBJECT:x} {OBJECT + 4:x} {read}")
                self.refused(f"{LINE}{CLASS}\n", said)
                self.assertEqual(self.record(), [])
                self.unit.close()


class TheLibraryOfTheClass(HomeScreen):
    """The library has to be among those the system lists for the program, where libraries lie, and as large as the
    line says. Otherwise nothing is read and nothing is written."""

    def not_found(self, tail: str, why: str) -> None:
        log = self.refused(f"{KNOW}\n{LINE}{tail}\n", "change: the line names a class of ", row="class-not-found")
        self.assertIn(why + ": nothing is read and nothing is written", log)
        self.assertNotIn("the 5 numbers stand at", log)               # no search was made

    def test_a_library_the_program_has_not_loaded(self):
        self.home(engine=False)
        self.not_found(CLASS, "EBLib.dll, and that library is not among the libraries the system lists for the program")

    def test_another_name_than_any_library_it_has(self):
        self.home()
        self.not_found(" class Other.dll e96dc c", "Other.dll, and that library is not among the libraries the system lists for the program")

    def test_a_table_of_functions_that_would_lie_beyond_the_library(self):
        self.home()
        for offset in (0x16C000, 0x16C004, 0x1000000):
            with self.subTest(offset=hex(offset)):
                self.not_found(f" class EBLib.dll {offset:x} c", "the library is not as large as the line says its table of functions lies into it")

    def test_the_last_word_of_the_library_is_inside_it(self):
        self.home(table=ENGINE[0] + ENGINE[1] - 4)
        self.expect_the_two()
        self.stick(f"{KNOW}\n{LINE} class EBLib.dll {ENGINE[1] - 4:x} c\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848)])

    def test_something_of_that_name_that_does_not_lie_where_libraries_lie(self):
        self.home(engine=False)
        self.unit.library(H, "EBLib.dll", 0x30000000, 0x16C000, readable=None)
        self.unit.plant(H, OBJECT, 0x30000000 + OFFSET)
        self.not_found(CLASS, "EBLib.dll, and what the system lists under that name does not lie where libraries lie")

    def test_something_of_that_name_that_reaches_beyond_where_libraries_lie(self):
        self.home(engine=False)
        self.unit.library(H, "EBLib.dll", 0x5FF00000, 0x16C000, readable=None)   # its end would lie where memory shared between programs lies
        self.unit.plant(H, OBJECT, 0x5FF00000 + OFFSET)
        self.not_found(CLASS, "EBLib.dll, and what the system lists under that name does not lie where libraries lie")

    def test_the_library_is_known_without_regard_to_capitals(self):
        self.home()
        self.expect_the_two()
        self.stick(f"{KNOW}\n{LINE} class eblib.DLL E96DC C\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848)])


class LinesThatAreNotWhole(HomeScreen):
    def test_half_a_line_about_a_class_is_never_acted_on(self):
        for tail in (" class", " class EBLib.dll", " class EBLib.dll e96dc", " class EBLib.dll e96dc c more", " class EBLib.dll e96dc c 4",
                     " class EBLib.dll e96de c", " class EBLib.dll e96dd c", " class EBLib.dll 0 c", " class EBLib.dll e96dc a",
                     " class EBLib.dll e96dc 0", " class EBLib.dll e96dc 1004", " class EBLib.dll e96dc 2000", " class EBLib.dll e96dg c",
                     " class EBLib.dll e96dc g", " class EBLib.dll 0xe96dc c", " class EBLib.dll e96dc 0xc", " class EBLib.dll 1000e96dc c",
                     " class EBLib.dll e96dc -c", " class e96dc c", " classes EBLib.dll e96dc c", " class EBLib.dll,e96dc,c",
                     " class " + "L" * 40 + ".dll e96dc c",
                     " class EBL\u00f8b.dll e96dc c",
                     " class EBLib.dll 000e96dcc",                  # nine digits: no blank between the eight of OFFSET and DISTANCE
                     CLASS + CLASS, " object EBLib.dll c" + CLASS, CLASS + " object EBLib.dll c"):
            with self.subTest(tail=tail):
                self.setUp()
                self.home()
                self.stick(KNOW + "\n" + LINE + tail + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.rows_of(out, "change")[0][0], "bad-line", tail)
                self.assertEqual(self.written_in(log), [])
                self.unit.close()

    def test_a_line_that_names_an_address_cannot_name_a_class(self):
        self.home()
        self.stick(f"{KNOW}\nchange HMIManager.exe at {Y:x} expect 0 put 0xFFFFFEA2{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out, "change")[0][0], "bad-line")
        self.assertEqual(self.written_in(log), [])

    def test_the_farthest_a_word_of_the_class_may_stand_ahead_is_one_page(self):
        # In a stretch that shows itself: the made-up unit lets a stretch that shows nothing be written only within one
        # page of an object's first word, which is nearer than this.
        self.home(full=False, others=False, table=None, declare=False)
        self.unit.plant(H, AT, 7, 7, 7, 7, 7)
        self.unit.plant(H, 0x1D50A000, TABLE)
        self.unit.plant(H, 0x1D50B000, *SMALL)                        # exactly one page behind the word
        self.expect_the_two(0x1D50B000)
        self.stick(f"{LINE} class EBLib.dll e96dc 1000\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(0x1D50B008, 0xFFFFFEA2), (0x1D50B010, 848)])

    def test_what_a_line_said_of_its_class_does_not_stay_for_the_line_after_it(self):
        # A line with a class, and then the same numbers asked for without one: the second line counts all three places.
        self.home()
        self.expect_the_two()
        self.stick(f"{KNOW}\n{LINE}{CLASS}\nrestore\n{LINE}\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual([r[0] for r in self.rows_of(out, "change")], ["changed", "found-at-another-number-of-places"])
        self.assertIn(THE_PLACES % 3, log)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848), (HEIGHT, 480), (Y, 0)])


class TheWayBack(HomeScreen):
    """Rule 7 is as for every line: the record, the run a word was found in, and the stretch."""

    def later(self, *numbers: int, table: int | None = TABLE) -> None:
        """The home screen program in a later start of ours, with these five numbers where the stand-in's stood. The
        stretch showed itself in the run that changed them, which is what the record says."""
        self.home(table=table, declare=False, others=False)
        self.unit.plant(H, AT, *numbers)
        self.unit.shown(H, STRETCH[0])

    def on_record(self) -> None:
        run = run_of(SMALL, LARGE, AT)
        self.leave_record(1, (H, Y, 0, 0xFFFFFEA2, 0xFFFFFEA2, NAME, STRETCH[0], *run), (H, HEIGHT, 480, 848, 848, NAME, STRETCH[0], *run), runs=True)

    def test_restore_puts_the_two_words_back(self):
        self.home()
        self.expect_the_two()
        self.stick(f"{KNOW}\n{LINE}{CLASS}\nrestore\nown HMIManager.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848), (HEIGHT, 480), (Y, 0)])
        self.assertEqual(self.words(out, "HMIManager.exe.own", AT, 5), SMALL)
        self.assertEqual(self.record(), [])
        self.assertEqual(self.rows_of(out, "restore"), [("restored", "restore")])

    def test_a_later_start_puts_them_back_from_the_record(self):
        self.later(*LARGE)
        self.expect_the_two()
        self.on_record()
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(HEIGHT, 480), (Y, 0)])
        self.assertEqual(self.record(), [])

    def test_an_object_that_is_gone_is_left_alone_and_taken_off_the_record(self):
        # The home screen has made its stand-in anew at another address, with the numbers it always gives it, and what
        # lay at the old address holds something else by now, though the two words this program wrote still stand: each
        # of the three numbers the line left as they were, in turn. Nothing is written, anywhere.
        for k, other in ((0, 0), (1, 5), (3, 768)):
            with self.subTest(number=k):
                self.setUp()
                numbers = list(LARGE)
                numbers[k] = other
                self.later(*numbers)
                self.one_more(0x1D50A000, declare=False)              # the new stand-in: 1, 0, 0, 748, 480 behind its class's word
                self.on_record()
                self.stick("restore\nown HMIManager.exe\n")
                code, log, out = self.run_unit("--job", "copy", state=DONE)
                self.assertEqual(self.written_in(log), [])
                self.assertEqual(self.record(), [])
                self.assertEqual(log.count("no longer stand beside it: what it was part of is gone; it is left alone and is off the record"), 2)
                self.assertEqual(self.words(out, "HMIManager.exe.own", 0x1D50A00C, 5), SMALL)
                self.unit.close()

    def test_words_the_home_screen_has_set_back_itself_are_taken_off_the_record(self):
        self.later(*SMALL)
        self.on_record()
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [])
        self.assertEqual(self.record(), [])


class TheRectangleAlone(HomeScreen):
    """Another way to name the same object, which the copy of T-0014 asks for. Of the word in front of the rectangle
    ("visible") only the lowest byte means anything: in three of the four objects of the stand-in's class in that copy
    the other three bytes held what had lain in the memory before, also in objects that were part of the scene. A line
    that looks for the four numbers of the rectangle, with the word of the class sixteen bytes ahead of them, does not
    go by that word. It then counts every object of the class with that rectangle: in the copy there were two, the one
    the panel points to and one that hangs in nothing."""

    RECTANGLE = "change HMIManager.exe find 0,0,748,480 places 1-4 put 0,0xFFFFFEA2,748,848 class EBLib.dll e96dc 10"
    LEFT_OVER = 0x1D50D0D0                         # where the second one lay in the copy

    def as_in_the_copy(self, visible: int = 0x006E0001) -> None:
        self.home()
        self.unit.plant(H, AT, visible)                               # "visible", with something in its other three bytes
        self.one_more(self.LEFT_OVER)
        self.unit.plant(H, self.LEFT_OVER + 0xC, 0x00460001)

    def test_objects_whose_word_in_front_holds_leftovers_are_places_of_a_line_that_names_the_rectangle(self):
        self.as_in_the_copy()
        self.expect_the_two()
        self.expect_the_two(self.LEFT_OVER + 0xC)
        self.stick(f"{KNOW}\n{self.RECTANGLE}\nown HMIManager.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848), (self.LEFT_OVER + 0x14, 0xFFFFFEA2), (self.LEFT_OVER + 0x1C, 848)])
        self.assertIn("change: the 4 numbers stand at 2 places in what HMIManager.exe holds of its own", log)
        self.assertIn(ELSEWHERE % 2, log)                             # the object of another class, and the thing with no table
        self.assertIn("a place counts only where 421896dc stands 10 bytes ahead of its first number", log)
        self.assertEqual(self.words(out, "HMIManager.exe.own", AT, 5), (0x006E0001, 0, 0xFFFFFEA2, 748, 848))
        self.assertEqual(self.words(out, "HMIManager.exe.own", self.LEFT_OVER + 0xC, 5), (0x00460001, 0, 0xFFFFFEA2, 748, 848))
        self.assertEqual(self.words(out, "HMIManager.exe.own", OF_ANOTHER_CLASS + 0xC, 5), SMALL)
        self.assertEqual(self.runs(), {at + 4 + 4 * k: run_of((0, 0, 748, 480), (0, 0xFFFFFEA2, 748, 848), at + 4)
                                       for at in (AT, self.LEFT_OVER + 0xC) for k in (1, 3)})

    def test_the_line_with_the_five_numbers_finds_no_place_where_the_word_in_front_holds_leftovers(self):
        self.as_in_the_copy()
        log = self.refused(f"{KNOW}\n{LINE}{CLASS}\n", THE_PLACES % 0, row="found-at-another-number-of-places")
        self.assertIn(ELSEWHERE % 2, log)

    def test_restore_puts_all_four_words_back(self):
        self.as_in_the_copy()
        self.expect_the_two()
        self.expect_the_two(self.LEFT_OVER + 0xC)
        self.stick(f"{KNOW}\n{self.RECTANGLE}\nrestore\nown HMIManager.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written_in(log)[4:], [(self.LEFT_OVER + 0x1C, 480), (self.LEFT_OVER + 0x14, 0), (HEIGHT, 480), (Y, 0)])
        self.assertEqual(self.words(out, "HMIManager.exe.own", AT, 5), (0x006E0001, 0, 0, 748, 480))
        self.assertEqual(self.words(out, "HMIManager.exe.own", self.LEFT_OVER + 0xC, 5), (0x00460001, 0, 0, 748, 480))
        self.assertEqual(self.record(), [])

    def test_more_objects_with_that_rectangle_than_the_line_allows_and_nothing_is_written(self):
        self.as_in_the_copy()
        for where in (0x1D50A000, 0x1D50B000, 0x1D50C000):            # five in all
            self.one_more(where)
        self.refused(f"{KNOW}\n{self.RECTANGLE}\n", "change: the 4 numbers stand at 5 places", row="found-at-another-number-of-places")


class BehindTheMovedPlane(Display):
    """The visit's line stands behind "needs plane 4": its two words go back as soon as a reading finds the plane no
    longer standing where this program put it."""

    home = HomeScreen.home
    expect_the_two = HomeScreen.expect_the_two

    def test_the_two_words_go_back_when_the_plane_does(self):
        self.home()
        self.expect_the_two()
        self.display("display-sets 4 748 480 10 414 4")               # reads 1 and 2 are the move's, 3 the "needs" line's, 4 the reading's
        self.stick(f"{MOVE}\nneeds plane 4\n{KNOW}\n{LINE}{CLASS}\nplanes\npause 1\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log, NAME), [(Y, 0xFFFFFEA2), (HEIGHT, 848), (HEIGHT, 480), (Y, 0)])
        self.assertIn("change: the plane no longer stands where this program put it: the 2 words that were changed for it are put back now", log)
        self.assertLess(log.index("the 2 words that were changed for it are put back now"), log.index("copy: pause"))
        rows = [(r[0], r[4]) for r in support.rows(out)]
        self.assertIn(("restored", "restore: what was changed for the moved plane"), rows)
        self.assertIn(("nothing-to-restore", "restore"), rows)

    def test_while_the_plane_stands_moved_they_stay_until_restore(self):
        self.home()
        self.expect_the_two()
        self.display()
        self.stick(f"{MOVE}\nneeds plane 4\n{KNOW}\n{LINE}{CLASS}\nplanes\npause 1\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log, NAME), [(Y, 0xFFFFFEA2), (HEIGHT, 848), (HEIGHT, 480), (Y, 0)])
        self.assertNotIn("words that were changed for it are put back now", log)
        self.assertLess(log.index("copy: pause"), log.rindex("stand-in: a word is written into HMIManager.exe"))

    def test_where_no_plane_was_moved_the_line_changes_nothing(self):
        self.home()
        self.display(expects=False)
        self.stick(f"needs plane 4\n{KNOW}\n{LINE}{CLASS}\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.written(log, NAME), [])
        self.assertIn(("left-out", "change " + (LINE + CLASS)[len("change "):]), [(r[0], r[4]) for r in support.rows(out)])


class ManyStretches(HomeScreen):
    """The home screen program alone has more than a thousand stretches (831 to 1,074 in its maps), and the plan looks
    through two more programs. Until version 0.7.1 the program remembered 1,024 stretches for all of them together."""

    def test_a_program_with_more_than_a_thousand_stretches_is_remembered_whole(self):
        # 1,100 stretches of one page each, every one in use to its last page, in front of the stand-in's stretch: that
        # one is the last the look sees, and the line needs it remembered at the size it had.
        many = tuple((0x08000000 + k * 0x10000, 0x08000000 + k * 0x10000 + 0x1000) for k in range(1100))
        self.home(more=many)
        self.expect_the_two()
        self.stick(f"{KNOW}\n{LINE}{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        row = self.rows_of(out, "know")[0]
        self.assertEqual(row[0], "known", row)
        self.assertIn(": 0 stretches show themselves to be its own, 1101 say nothing, 1 are something else; 0 remembered in all", row[1])
        self.assertNotIn("THERE WAS NOT ROOM TO REMEMBER THEM ALL", log)
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848)])

    def test_three_programs_with_more_than_a_thousand_stretches_together_are_all_remembered(self):
        # As the visit's plan has it: two other programs are looked through before the home screen is.
        for ident, name, stretches in ((0x0D000004, "NEventWatcher.exe", 330), (0x0D000005, "DiPO.exe", 140)):
            spans = [(0x08000000 + k * 0x10000, 0x08000000 + k * 0x10000 + 0x1000) for k in range(stretches)]
            self.unit.program(ident, name, readable=[(0x11000, 0x30000), *spans], extent=0x20000)
            self.unit.library(ident, "lib.dll", 0x40100000, 0x4000)
        many = tuple((0x08000000 + k * 0x10000, 0x08000000 + k * 0x10000 + 0x1000) for k in range(1074))
        self.home(more=many)
        self.expect_the_two()
        self.stick(f"know NEventWatcher.exe\nknow DiPO.exe\n{KNOW}\n{LINE}{CLASS}\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in self.rows_of(out, "know")], ["known", "known", "known"])
        self.assertEqual(self.written_in(log), [(Y, 0xFFFFFEA2), (HEIGHT, 848)])


if __name__ == "__main__":
    unittest.main()
