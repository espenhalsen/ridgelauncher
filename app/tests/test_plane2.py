# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The driver display's plane led to a picture of our own and back (src/plane2.inc, from version 0.9), rule by rule.

The part runs here as it is built for the unit, in a test program of its own (tests/plane2_harness.c), against a made-up
display driver that holds it to its rules by itself: a call before the driver was asked its version, a register read that is
not plane 2's or one of the two for the outputs, a write that is not one of the two forms of rule A with a mask of all ones,
a write of an address the record does not name at that moment (as the car's own for that register or as one of this
program's), a write over a register that holds neither the car's own nor an address on record as this program's, and any
write while no whole record says that the plane may be led away, each print a line with VIOLATION.

What this cannot show: that plane 2 is the driver display's map in this car, whether the car's driver takes the two address
registers in one call, and what the car itself does to the plane (the design,
docs/plans/2026-12-29-version-0.9-design.md, section 7).

    python -m unittest app.tests.test_plane2
"""
from __future__ import annotations

import re
import subprocess
import unittest
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROGRAM = HERE.parent.parent / "build" / "app" / "plane2" / "plane2-test.exe"
CAR = (0x80700000, 0x8082C000)
OURS, OTHER = 0x90000000, 0x9012C000
SOMEONE = 0xA0000000


def record(there: int = 1, car: tuple = CAR, ours: tuple = (OURS,), turn: int = 1, spoil: bool = False, second: bool = False) -> str:
    """The record as an earlier start left it, in the first of its two files or in the second."""
    ours = tuple(ours) + (0,) * (4 - len(ours))
    text = f"ridge plane two 1\nturn {turn:x}\nthere {there:x}\ncar {car[0]:x} {car[1]:x}\nours {ours[0]:x} {ours[1]:x} {ours[2]:x} {ours[3]:x}\n"
    text += f"sum {zlib.crc32(text.encode()) ^ (1 if spoil else 0):x}\n"
    return ("record2=" if second else "record=") + text.replace("\n", "_").replace(" ", "~")


def lead(address: int) -> str:
    return f"lead={address:x}"


class Run:
    def __init__(self, *words: str) -> None:
        done = subprocess.run([str(PROGRAM), *words], capture_output=True, text=True, timeout=60)
        self.code, self.text = done.returncode, done.stdout
        self.lines = self.text.splitlines()
        self.log = [line[len("log: planes: "):] for line in self.lines if line.startswith("log: planes: ")]
        self.answers = [int(n) for n in re.findall(r"(?m)^lead [0-9a-f]+ answers: (-?\d+)$", self.text)]
        self.backs = [int(n) for n in re.findall(r"(?m)^back answers: (-?\d+)$", self.text)]
        # Every write the driver took: ("both" | "first" | "second", what the two registers held after it).
        self.calls = []
        for line in self.lines:
            both = re.match(r"driver: plane 2's two addresses are written in one call: now ([0-9a-f]+) and ([0-9a-f]+)$", line)
            one = re.match(r"driver: one address of plane 2 is written in a call of its own \(the (first|second)\): now ([0-9a-f]+) and ([0-9a-f]+)$", line)
            if both:
                self.calls.append(("both", (int(both[1], 16), int(both[2], 16))))
            if one:
                self.calls.append((one[1], (int(one[2], 16), int(one[3], 16))))
        self.plane = tuple(int(v, 16) for v in self.last("plane 2: ").split(": ")[1].split())
        said = re.match(r"record: turn ([0-9a-f]+) there ([0-9a-f]+) car ([0-9a-f]+) ([0-9a-f]+) ours ([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+)$", self.last("record:"))
        self.record = None
        if said:
            numbers = [int(v, 16) for v in said.groups()]
            self.record = {"turn": numbers[0], "there": numbers[1], "car": tuple(numbers[2:4]), "ours": [n for n in numbers[4:] if n]}
        self.record_writes = int(self.last("record written").split()[2])
        self.driver = self.last("driver: opened")
        self.on_record = [line.split(": ")[1] for line in self.lines if line.startswith("on record:")]

    def last(self, start: str) -> str:
        return next((line for line in reversed(self.lines) if line.startswith(start)), "")

    def said(self, words: str) -> int:
        return len([line for line in self.log if words in line])


class Plane(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not PROGRAM.exists():
            raise unittest.SkipTest("build first: python app/build.py piece")

    def run_plane(self, *words: str) -> Run:
        run = Run(*words)
        self.assertEqual(run.last("violations:"), "violations: 0", run.text)
        self.assertEqual(run.code, 0, run.text)
        return run


class Leading(Plane):
    def test_the_first_leading_puts_the_cars_two_and_our_own_on_record_and_then_writes_both_registers_in_one_call(self):
        run = self.run_plane(lead(OURS))
        self.assertEqual((run.answers, run.calls, run.plane), ([1], [("both", (OURS, OURS))], (OURS, OURS)))
        # (That the record came first is the made-up driver's own rule: a write without it is a violation.)
        self.assertEqual((run.record["there"], run.record["car"], run.record["ours"]), (1, CAR, [OURS]))
        self.assertEqual(run.said("on record, and led to a picture of this program's own"), 1)
        self.assertEqual(run.said("after the first write (both in one call) plane 2's two addresses hold"), 1)   # read back, and said

    def test_each_new_picture_is_one_write_and_the_same_picture_again_is_none(self):
        run = self.run_plane(lead(OURS), lead(OTHER), lead(OTHER), lead(OURS))
        self.assertEqual(run.answers, [1, 1, 1, 1])
        self.assertEqual(run.calls, [("both", (OURS, OURS)), ("both", (OTHER, OTHER)), ("both", (OURS, OURS))])
        # The face's second picture went on record before it was written, and the record was written for nothing else.
        self.assertEqual((run.record["ours"], run.record_writes), ([OURS, OTHER], 2))

    def test_a_plane_that_is_not_as_the_car_sets_it_up_is_left_alone_for_good(self):
        for word in ("size=other", "place=other", "line=other", "same", "close", "nought"):
            with self.subTest(word=word):
                run = self.run_plane(word, lead(OURS), lead(OURS))
                self.assertEqual((run.answers, run.calls), ([-1, -1], []))
                self.assertEqual(run.said("left alone"), 1)                      # said once
                self.assertIsNone(run.record)                                   # nothing was put on record: nothing was changed

    def test_a_plane_found_changed_at_a_later_look_has_ours_taken_out_and_is_left(self):
        # All twelve registers are read before the first write and at every sixty-fourth asking after it.
        words = [lead(OURS), lead(OTHER), "size=other"] + [lead(OURS if i % 2 == 0 else OTHER) for i in range(64)]
        run = self.run_plane(*words)
        self.assertEqual(run.answers, [1, 1] + [1] * 63 + [-1])
        self.assertEqual(run.plane, CAR)
        self.assertEqual(run.said("is not as the car sets it up"), 1)
        self.assertEqual([call[0] for call in run.calls[-2:]], ["first", "second"])   # ours out, one register a call

    def test_an_address_that_is_no_picture_of_the_units_memory_is_never_written(self):
        for bad in (0x90000800, 0x30000000, 0xC0000000, CAR[0], CAR[1], 0):
            with self.subTest(bad=f"{bad:x}"):
                run = self.run_plane(lead(bad))
                self.assertEqual((run.answers, run.plane, run.calls), ([-1], CAR, []))
                self.assertIsNone(run.record)                                   # asked before anything goes on record
        # After a good one: the car's own two go back, and the part gives the plane up for this start.
        run = self.run_plane(lead(OURS), "lead=90000800", lead(OURS))
        self.assertEqual((run.answers, run.plane), ([1, -1, -1], CAR))
        self.assertEqual(run.calls, [("both", (OURS, OURS)), ("first", (CAR[0], OURS)), ("second", CAR)])

    def test_without_a_record_nothing_is_written(self):
        run = self.run_plane("record=fails", lead(OURS), "record=works", lead(OURS))
        self.assertEqual((run.answers, run.calls, run.plane), ([-1, -1], [], CAR))

    def test_a_second_picture_that_cannot_be_put_on_record_is_not_written_and_ours_is_taken_out(self):
        run = self.run_plane(lead(OURS), "record=fails", lead(OTHER), "record=works", lead(OTHER))
        self.assertEqual((run.answers, run.plane), ([1, -1, -1], CAR))
        self.assertEqual(run.calls, [("both", (OURS, OURS)), ("first", (CAR[0], OURS)), ("second", CAR)])
        self.assertEqual(run.said("could not be put on record"), 1)

    def test_a_fifth_picture_within_one_leading_is_more_than_the_record_keeps(self):
        five = [0x90000000 + i * 0x200000 for i in range(5)]
        run = self.run_plane(*[lead(a) for a in five])
        self.assertEqual((run.answers, run.plane), ([1, 1, 1, 1, -1], CAR))
        self.assertEqual(run.said("a fifth picture"), 1)


class TheRecord(Plane):
    """Rule D: two files written in turn, and never over the newest whole one."""

    def test_the_two_files_are_written_in_turn(self):
        run = self.run_plane(lead(OURS), lead(OTHER), "back")
        self.assertEqual(run.record_writes, 3)
        self.assertIn("turn 3 there 0", run.last("file 1:"))                    # the newest
        self.assertIn(f"turn 2 there 1 car {CAR[0]:x} {CAR[1]:x} ours {OURS:x} {OTHER:x}", run.last("file 2:"))   # the one before it stands

    def test_two_records_that_cannot_be_read_mean_that_nothing_is_led_and_nothing_put_back(self):
        run = self.run_plane(record(spoil=True), record(spoil=True, second=True, turn=2), f"plane={OURS:x},{OURS:x}", lead(OTHER), "back", "onrecord")
        self.assertEqual((run.answers, run.backs, run.calls, run.on_record), ([-1], [0], [], ["1"]))   # it still counts as something on record
        self.assertEqual(run.said("NEITHER CAN BE READ"), 1)

    def test_one_record_cut_short_with_no_other_beside_it_counts_as_none(self):
        # The first writing ever made was cut short: nothing had been written to the plane then.
        for words in (("record=empty",), ("record2=empty",), (record(spoil=True),)):
            with self.subTest(words=words[0][:14]):
                run = self.run_plane(*words, "onrecord", lead(OURS))
                self.assertEqual((run.on_record, run.answers, run.plane), (["0"], [1], (OURS, OURS)))

    def test_the_record_before_stands_when_the_newest_was_cut_short(self):
        run = self.run_plane(record(turn=4, second=True), "record=empty", f"plane={OURS:x},{OURS:x}", "onrecord", "back")
        self.assertEqual((run.on_record, run.backs, run.plane), (["1"], [1], CAR))
        self.assertIn("turn 5 there 0", run.last("file 1:"))                    # written over the one that was cut short,
        self.assertIn("turn 4 there 1", run.last("file 2:"))                    # and not over the whole one

    def test_the_newest_of_two_whole_records_counts(self):
        run = self.run_plane(record(turn=3, there=0, ours=()), record(turn=2, second=True), "onrecord", "back")
        self.assertEqual((run.on_record, run.backs, run.calls), (["0"], [1], []))
        run = self.run_plane(record(turn=2, there=0, ours=()), record(turn=3, second=True), f"plane={OURS:x},{OURS:x}", "onrecord", "back")
        self.assertEqual((run.on_record, run.backs, run.plane), (["1"], [1], CAR))


class TheDriver(Plane):
    """Rule F, and the two forms of rule A."""

    def test_a_driver_that_does_not_speak_the_version_is_asked_nothing_more(self):
        run = self.run_plane("noversion", lead(OURS), lead(OURS))
        self.assertEqual((run.answers, run.calls), ([-1, -1], []))
        self.assertEqual(run.driver, "driver: opened 1 times, closed 1 times; 0 reads, 0 writes")
        self.assertEqual(run.said("does not speak the version"), 1)

    def test_what_the_driver_refuses_is_said_once_and_tried_again_half_a_second_later(self):
        for refused, taken, words in (("reads=refused", "reads=taken", "refused the read"), ("opens=refused", "opens=taken", "could not be opened")):
            with self.subTest(refused=refused):
                run = self.run_plane(refused, lead(OURS), lead(OURS), lead(OURS), "tick=499", lead(OURS), "tick=1", lead(OURS), taken, "tick=500", lead(OURS))
                self.assertEqual((run.answers, run.plane), ([0, 0, 0, 0, 0, 1], (OURS, OURS)))
                self.assertEqual(run.said(words), 1)
                # Two tries were made while it refused, not five: the others fell inside the half second.
                self.assertIn("opened 1 times" if refused.startswith("opens") else "opened 3 times", run.driver)

    def test_twenty_refusals_in_a_row_and_the_plane_is_left_for_this_start(self):
        run = self.run_plane("reads=refused", *([lead(OURS), "tick=500"] * 20), "reads=taken", lead(OURS))
        self.assertEqual(run.answers, [0] * 19 + [-1, -1])
        self.assertEqual(run.said("has said no 20 times in a row"), 1)

    def test_a_write_the_driver_refuses_is_tried_again_and_is_not_taken_for_the_car_setting_its_plane_back(self):
        run = self.run_plane(lead(OURS), "writes=refused", *([lead(OTHER), "tick=500"] * 13), "writes=taken", lead(OTHER))
        self.assertEqual((run.answers, run.plane), ([1] + [0] * 13 + [1], (OTHER, OTHER)))
        self.assertEqual((run.said("refused the write"), run.said("more than ten times")), (1, 0))
        # Refused from the very first write on, the registers hold the car's own with the record saying "led": that is no setting back by the car.
        run = self.run_plane("writes=refused", *([lead(OURS), "tick=500"] * 13))
        self.assertEqual((run.answers, run.plane, run.said("more than ten times")), ([0] * 13, CAR, 0))

    def test_a_first_write_that_is_refused_in_one_call_is_made_one_a_call(self):
        run = self.run_plane("twos=refused", lead(OURS), lead(OTHER))
        self.assertEqual((run.answers, run.plane), ([1, 1], (OTHER, OTHER)))
        self.assertEqual(run.calls, [("first", (OURS, CAR[1])), ("second", (OURS, OURS)), ("first", (OTHER, OURS)), ("second", (OTHER, OTHER))])
        self.assertEqual((run.said("refused plane 2's two addresses in one call"), run.said("after the first write (one a call)")), (1, 1))

    def test_a_first_write_that_is_taken_half_is_seen_at_the_reading_back_and_made_one_a_call(self):
        run = self.run_plane("halfwrites", lead(OURS), lead(OTHER))
        self.assertEqual((run.answers, run.plane), ([1, 1], (OTHER, OTHER)))
        self.assertEqual(run.calls[0], ("both", (OURS, CAR[1])))                 # the driver took the first of the two only
        self.assertEqual([call[0] for call in run.calls[1:]], ["first", "second", "first", "second"])
        self.assertEqual(run.said("did not take the two in one call"), 1)

    def test_a_first_write_that_does_not_stand_in_either_form_leaves_the_plane_to_the_car(self):
        run = self.run_plane("deaf", lead(OURS), lead(OURS))
        self.assertEqual((run.answers, run.plane), ([-1, -1], CAR))
        self.assertEqual(run.said("that is not what was written"), 1)


class TheCarAndOthers(Plane):
    """Rule E: looked at before every write, and only what is ours is written over."""

    def test_when_the_car_sets_its_own_two_again_ours_are_written_again_and_it_is_counted(self):
        run = self.run_plane(lead(OURS), "car", lead(OTHER))
        self.assertEqual((run.answers, run.plane), ([1, 1], (OTHER, OTHER)))

    def test_more_than_ten_times_within_a_minute_and_the_plane_is_left_to_the_car(self):
        words = [lead(OURS)] + ["car", "tick=1000", lead(OURS)] * 11
        run = self.run_plane(*words)
        self.assertEqual(run.answers, [1] * 11 + [-1])
        self.assertEqual(run.plane, CAR)
        self.assertEqual(run.said("more than ten times within a minute"), 1)
        # Spread over more than a minute it is no such thing.
        words = [lead(OURS)] + ["car", "tick=7000", lead(OURS)] * 11
        self.assertEqual(self.run_plane(*words).answers, [1] * 12)

    def test_a_pair_that_is_neither_the_cars_nor_ours_means_someone_else_has_the_plane(self):
        run = self.run_plane(lead(OURS), f"other={SOMEONE:x}", lead(OTHER), lead(OTHER))
        self.assertEqual((run.answers, run.plane, run.calls), ([1, -1, -1], (SOMEONE, SOMEONE), [("both", (OURS, OURS))]))
        self.assertEqual(run.said("someone else has the plane"), 1)

    def test_one_register_of_someone_elses_beside_one_of_ours(self):
        # Ours is taken out of the one that holds it, in a call of its own; the other is not touched.
        run = self.run_plane(lead(OURS), f"first={SOMEONE:x}", lead(OTHER))
        self.assertEqual((run.answers, run.plane), ([1, -1], (SOMEONE, CAR[1])))
        self.assertEqual(run.calls, [("both", (OURS, OURS)), ("second", (SOMEONE, CAR[1]))])


class TheWayBack(Plane):
    def test_back_writes_each_register_that_holds_ours_to_the_cars_own_and_empties_the_record(self):
        run = self.run_plane(lead(OURS), "onrecord", "back", "onrecord", "back")
        self.assertEqual((run.backs, run.plane), ([1, 1], CAR))
        self.assertEqual(run.calls, [("both", (OURS, OURS)), ("first", (CAR[0], OURS)), ("second", CAR)])
        self.assertEqual(run.on_record, ["1", "0"])
        self.assertEqual((run.record["there"], run.record["ours"]), (0, []))

    def test_the_next_start_puts_back_what_a_start_before_it_left_led(self):
        run = self.run_plane(lead(OURS), "anew", "onrecord", "back", "onrecord")
        self.assertEqual((run.backs, run.plane, run.on_record), ([1], CAR, ["1", "0"]))
        # From a record alone, with the plane holding a picture that is gone: in both registers, or in one beside the car's own.
        for plane in ((OURS, OURS), (CAR[0], OURS), (OURS, CAR[1]), (OURS, OTHER)):
            with self.subTest(plane=plane):
                run = self.run_plane(record(ours=(OURS, OTHER)), f"plane={plane[0]:x},{plane[1]:x}", "back")
                self.assertEqual((run.backs, run.plane, run.record["there"]), ([1], CAR, 0))

    def test_a_plane_the_car_has_set_back_itself_needs_no_write_and_comes_off_the_record(self):
        run = self.run_plane(lead(OURS), "car", "back")
        self.assertEqual((run.backs, run.calls, run.record["there"]), ([1], [("both", (OURS, OURS))], 0))

    def test_a_way_back_that_the_driver_refuses_stays_on_record_and_is_made_at_the_next_asking(self):
        for refused, taken in (("writes=refused", "writes=taken"), ("reads=refused", "reads=taken"), ("opens=refused", "opens=taken")):
            with self.subTest(refused=refused):
                run = self.run_plane(lead(OURS), "anew" if refused.startswith("opens") else "onrecord", refused, "back", "back", "onrecord", taken, "back", "onrecord")
                self.assertEqual((run.backs, run.plane), ([0, 0, 1], CAR))
                self.assertEqual(run.on_record[-2:], ["1", "0"])
                self.assertEqual(run.said("PLANE 2 WAS NOT PUT BACK"), 1)        # said once, however often it is asked

    def test_a_pair_that_someone_else_wrote_is_left_on_the_way_back_too(self):
        for words in ((lead(OURS), f"other={SOMEONE:x}", "back"), (lead(OURS), f"other={SOMEONE:x}", lead(OTHER), "back"),
                      (record(), f"plane={SOMEONE:x},{SOMEONE + 0x200000:x}", "back")):
            with self.subTest(words=words[1]):
                run = self.run_plane(*words)
                self.assertEqual(run.backs, [1])
                self.assertEqual(run.plane[0], SOMEONE)                          # as it stood
                self.assertEqual([call for call in run.calls if call[0] != "both"], [])   # no register was written on the way back
                self.assertEqual((run.record["there"], run.said("which this program did not write")), (0, 1))

    def test_after_the_way_back_the_plane_can_be_led_again(self):
        run = self.run_plane(lead(OURS), "back", lead(OTHER))
        self.assertEqual((run.answers, run.plane, run.record["ours"]), ([1, 1], (OTHER, OTHER), [OTHER]))

    def test_which_plane_goes_to_which_output_is_read_and_nothing_else(self):
        run = self.run_plane("shown")
        self.assertIn("shown answers: 1, 4310 and 20", run.lines)
        self.assertEqual(run.calls, [])


if __name__ == "__main__":
    unittest.main()
