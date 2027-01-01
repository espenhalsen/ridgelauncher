# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The second keeper (src/second.c): what the program does to the car's phone program for the driver display, rule by rule.

It runs here as it is built for the unit, in a test program of its own (tests/second_harness.c), against a made-up phone
program: its code with the build's checksum, the phone link's library with every stretch the keeper proves, memory that can
be set aside in it, and INSIDE it the piece's own logic (src/inside/piece.c) on a made-up library. A made-up phone connects,
asks, sets up and sends. So the keeper's filling of the piece's table, the piece, and the keeper's reading of what the piece
leaves are tried together.

The test program holds the keeper to its rules by itself: any write into the phone program that is not inside the block it
set aside, one of the three pointers, or the switch of an older piece that a record names; any pointer written with or over
something else than the known addresses; a pointer led while the record does not say so; a piece that does not lie as the
build made it or is not handed the phone program's own word about the session; and the driver display's plane led to a
picture of a face that is gone, to one the living face has not drawn, or to one drawn before the phone was plugged in, print
a line with VIOLATION. The made-up library lays its stack as the real one's own instructions leave it (tests/piece_world.inc).

What this cannot show: the piece's entries in the unit's own instructions, and that the car's library does what was read of
it (the design, docs/plans/2026-12-29-version-0.9-design.md, sections 6 and 7).

    python -m unittest app.tests.test_second
"""
from __future__ import annotations

import json
import re
import subprocess
import unittest
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
BUILT = HERE.parent.parent / "build" / "app"
PROGRAM = BUILT / "second" / "second-test.exe"
IMAGE = BUILT / "piece" / "piece.image.inc"

FIRST = {"features": 8, "widthPixels": 748, "heightPixels": 856}
NUMBER = "52494447-4500-4000-8000-00000000d15b"
NAMES = ["altScreen", "viewAreas"]
PROGRAM_ID = 0x0D000001
A_PHONE = ("phone", "pictures=12", "wait=350")          # a phone connects, sends on the second stream if it has one, and stays a while


def image(name: str) -> int:
    """A number of the piece as the build made it."""
    return int(re.search(rf"#define PIECE_IMAGE_{name} (0x[0-9a-f]+)u", IMAGE.read_text()).group(1), 16)


def piece_sum() -> int:
    return image("SUM")


# An earlier build's piece, as the test program's word "older" lays it: a block of its own where memory is set aside first.
OLD_BLOCK = 0x30400000
OLD_SWITCH, OLD_PROPERTY, OLD_MADE, OLD_SETUP = OLD_BLOCK + 0x2008, OLD_BLOCK + 0x40, OLD_BLOCK + 0x80, OLD_BLOCK + 0xC0
OLD_PIECE = 0x12345678
BLOCK = 0x30400000                                      # where this program's own block lies when there is no older one


def record(turn: int = 1, program: int = PROGRAM_ID, block: int = 0, piece: int | None = None, led: int = 0, reached: int = 0,
           held_for: int | None = None, fails: int = 0, way: int = 1, pointers: tuple = (0, 0, 0), switch: int = 0, telling: int = 0,
           tripped: int = 0) -> str:
    """A record as an earlier start of the program would have left it, as the word the test program takes."""
    piece = piece_sum() if piece is None else piece
    held_for = piece_sum() if held_for is None else held_for
    text = (f"ridge second 1\nturn {turn:x}\nprogram {program:x}\nblock {block:x}\npiece {piece:x}\nled {led:x}\nproperty {pointers[0]:x}\n"
            f"made {pointers[1]:x}\nsetup {pointers[2]:x}\nswitch {switch:x}\nreached {reached:x}\nfor {held_for:x}\nfails {fails:x}\nway {way:x}\n"
            f"telling {telling:x}\ntripped {tripped:x}\n")
    text += f"sum {zlib.crc32(text.encode()):x}\n"
    return "record=" + text.replace("\n", "_").replace(" ", "~")


OLDER = record(block=OLD_BLOCK, piece=OLD_PIECE, held_for=OLD_PIECE, led=1, pointers=(OLD_PROPERTY, OLD_MADE, OLD_SETUP), switch=OLD_SWITCH)


class Run:
    def __init__(self, *words: str) -> None:
        done = subprocess.run([str(PROGRAM), *words], capture_output=True, text=True, timeout=120)
        self.code, self.text = done.returncode, done.stdout
        self.lines = self.text.splitlines()
        self.log = [line[len("log: second: "):] for line in self.lines if line.startswith("log: second: ")]
        self.status = self.words_of("status:")
        self.table = self.words_of("table:")
        self.tables = [{name: int(value) for name, value in re.findall(r"(\w+)=(\d+)", line)} for line in self.lines if line.startswith("table:")]
        self.pointers = dict(re.findall(r"(\w+)=(\w+)", self.last("pointers:")))
        self.answers = [json.loads(line.split(": ", 2)[2]) for line in self.lines if line.startswith("phone: answer: ")]
        self.first_replies = [json.loads(line.split(": ", 2)[2]) for line in self.lines if line.startswith("phone: reply to the first set-up: ")]
        self.replies = [json.loads(line.split(": ", 2)[2]) for line in self.lines if line.startswith("phone: reply to the set-up with streams: ")]
        self.commands = [json.loads(line.split(": ", 1)[1]) for line in self.lines if line.startswith("command: ")]

    def last(self, start: str) -> str:
        return next((line for line in reversed(self.lines) if line.startswith(start)), "")

    def words_of(self, start: str) -> dict[str, int]:
        return {name: int(value) for name, value in re.findall(r"(\w+)=(\d+)", self.last(start))}

    def said(self, what: str) -> int:
        return int(self.last(what + ": ").split(": ")[-1])

    def logged(self, part: str) -> list[str]:
        return [line for line in self.log if part in line]

    def record(self) -> dict[str, int]:
        """The newest of the record's two files, as the run left it."""
        found = []
        for name in ("record second.txt:", "record second.2.txt:"):
            fields = dict(re.findall(r"(\w+) ([0-9a-f]+)", self.last(name).split(":", 1)[1].replace("ridge second 1", "")))
            if fields:
                found.append({key: int(value, 16) for key, value in fields.items()})
        return max(found, key=lambda fields: fields["turn"]) if found else {}


class Second(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not PROGRAM.exists():
            raise unittest.SkipTest("build first: python app/build.py piece")

    def run_second(self, *words: str, violations: int = 0) -> Run:
        run = Run(*words)
        self.assertEqual(run.said("violations"), violations, run.text)
        self.assertEqual(run.code, 1 if violations else 0, run.text)
        self.assertEqual(run.said("objects the piece made and did not let go of"), 0, run.text)
        return run

    def assert_untouched(self, run: Run) -> None:
        """Nothing at all was written into the phone program, and the phone was told and sent what the car tells it."""
        self.assertEqual((run.said("memory set aside, times"), run.said("writes into the block"), run.said("writes of a pointer")), (0, 0, 0), run.text)
        for answer in run.answers:
            self.assertEqual(answer, {"deviceID": 53595, "displays": [FIRST]})
        for reply in run.first_replies + run.replies:
            self.assertEqual(reply, {})


class TheProof(Second):
    """Rule 2: only the one build of the phone program and the one library, proven before anything is written."""

    def test_everything_that_does_not_stand_as_it_was_read_means_that_nothing_is_written(self):
        for word, says in (("build=other", "ANOTHER BUILD"), ("size=other", "its size"), ("slot=other", "does not lead into it"),
                           ("stretch=1", "another checksum"), ("stretch=3", "another checksum"), ("stretch=13", "another checksum"),
                           ("stretch=24", "another checksum"), ("stretch=41", "another checksum"), ("table=1", "the table for a dictionary's keys"),
                           ("table=2", "the table for a dictionary's values or for a list"), ("table=3", "the table for a dictionary's values or for a list"),
                           ("name=1", "one of its own names"), ("name=17", "one of its own names"), ("net=outside", "a function of the network"),
                           ("system=other", "a function of the system holds other instructions")):
            with self.subTest(word=word):
                run = self.run_second(word, "start=3", "ready", *A_PHONE, "unplug", "end")
                self.assertTrue(run.logged(says), run.text)
                self.assertTrue(run.logged("NOTHING IS WRITTEN"), run.text)
                self.assert_untouched(run)

    def test_every_stretch_of_the_library_is_one_whose_change_is_seen(self):
        """Each of the forty-one, one after the other: a single bit of its first byte."""
        for stretch in range(1, 42):
            run = Run(f"stretch={stretch}", "start=1", "ready", "end")
            self.assertTrue(run.logged("another checksum"), (stretch, run.text))
            self.assertEqual(run.said("memory set aside, times"), 0, stretch)
        run = Run("stretch=42", "start=1", "ready", "end")                      # there is no forty-second: the library stands
        self.assertEqual(run.said("memory set aside, times"), 1)
        self.assertTrue(run.logged("41 stretches of instructions"))

    def test_a_library_that_is_not_loaded_yet_is_looked_for_again_and_nothing_is_written_meanwhile(self):
        run = self.run_second("nolibrary", "start=3", "wait=200", "end")
        self.assert_untouched(run)
        self.assertEqual(run.status["placed"], 0)

    def test_no_phone_program_and_nothing_is_done(self):
        run = self.run_second("noprogram", "start=3", "wait=200", "end")
        self.assert_untouched(run)


class TheBlock(Second):
    """Rule 3: memory set aside once; the piece written whole, read back, and the unit told, before any pointer leads to it."""

    def test_the_piece_is_placed_once_as_the_build_made_it_with_its_switch_at_nought(self):
        run = self.run_second("start=1", "ready", "end")
        self.assertEqual((run.said("memory set aside, times"), run.said("the unit told of changed instructions, times")), (1, 1))
        self.assertIn("the phone program: the piece lies as the build made it, moved to its place; words moved: 11", run.lines)
        self.assertTrue(run.logged("the piece is placed in the phone program at 30400000"))
        rec = run.record()
        self.assertEqual((rec["program"], rec["block"], rec["piece"], rec["led"]), (PROGRAM_ID, 0x30400000, piece_sum(), 0))

    def test_when_no_memory_can_be_set_aside_nothing_is_led(self):
        run = self.run_second("noaside", "start=3", "ready", *A_PHONE, "unplug", "end")
        self.assertTrue(run.logged("no memory could be set aside"))
        self.assertEqual((run.status["placed"], run.said("writes of a pointer"), run.said("writes into the block")), (0xFFFFFFFF, 0, 0))   # "it could not be"

    def test_a_piece_that_does_not_read_back_as_written_gets_no_pointer(self):
        run = self.run_second("readback=other", "start=3", "ready", *A_PHONE, "unplug", "end")
        self.assertTrue(run.logged("could not be written into the phone program whole"))
        self.assertEqual((run.said("writes of a pointer"), run.said("the unit told of changed instructions, times")), (0, 0))
        self.assertEqual(run.answers, [{"deviceID": 53595, "displays": [FIRST]}])

    def test_without_a_record_nothing_is_written_into_the_block(self):
        run = self.run_second("record=fails", "start=3", "ready", *A_PHONE, "unplug", "end")
        self.assertTrue(run.logged("the record cannot be written"))
        self.assertEqual((run.said("writes into the block"), run.said("writes of a pointer")), (0, 0))

    def test_a_later_start_uses_the_same_block_again_from_nought(self):
        run = self.run_second("start=1", "ready", "end", "start=1", "ready", "end")
        self.assertEqual((run.said("memory set aside, times"), run.said("the unit told of changed instructions, times")), (1, 1))
        self.assertTrue(run.logged("from a start before this one: used again"))

    def test_a_record_of_this_builds_piece_whose_place_does_not_hold_it_is_of_a_phone_program_that_is_gone(self):
        """From version 0.10 (the reader of 2026-12-31, finding 2). The record lies in storage and outlives a start of the unit;
        in a car that is switched off with the phone in it says "led" at every such start. A phone program with the number on
        record, in which the place on record does not read as this build's piece, is another phone program: the record is
        dropped, NOTHING is written by its addresses, and the piece is placed as in any new phone program."""
        run = self.run_second(record(block=0x30500000, reached=1, led=1, pointers=(0x30500040, 0x30500080, 0x305000C0), switch=0x30502008),
                              "start=1", "ready", "show", "end")
        self.assertTrue(run.logged("the record names this program's own piece at 30500000, and what lies there in this phone program is not that piece"))
        self.assertFalse(run.logged("could not be set to nought"))
        self.assertEqual(run.said("memory set aside, times"), 1)
        self.assertEqual((run.record()["block"], run.record()["reached"]), (0x30400000, 1))        # what has held stays on record: it held for this piece

    def test_restore_drops_such_a_record_and_writes_nothing(self):
        run = self.run_second(record(block=0x30500000, led=1, pointers=(0x30500040, 0x30500080, 0x305000C0), switch=0x30502008), "link", "wayback", "show")
        self.assertIn("second_way_back answers: 1", run.lines)
        self.assertTrue(run.logged("the record is of a phone program that is gone, and is dropped; nothing is written by it"))
        self.assertEqual((run.said("writes of a pointer"), run.said("writes into the block"), run.said("on record")), (0, 0, 0))
        self.assertEqual((run.record()["block"], run.record()["led"], run.record()["switch"]), (0, 0, 0))

    def test_a_block_on_record_that_cannot_be_read_just_now_is_not_taken_for_gone(self):
        """Not known is not "not ours": no second block is set aside over one that may hold the piece, and it is looked at again."""
        run = self.run_second("start=1", "ready", "end", "blockreads=refused", "start=1", "wait=300", "blockreads=taken", "wait=1300", "end")
        self.assertEqual(run.said("memory set aside, times"), 1)
        self.assertFalse(run.logged("another block is set aside"))
        self.assertTrue(run.logged("from a start before this one: used again"))

    def test_the_record_of_another_phone_program_is_about_nothing_here(self):
        run = self.run_second(record(program=0x0C000001, block=0x30400000, led=1, reached=3), "start=1", "ready", "end")
        rec = run.record()
        self.assertEqual((rec["program"], rec["led"], rec["reached"]), (PROGRAM_ID, 0, 3))       # what has held is kept: it is about the piece


class ThePointers(Second):
    """Rule 4: three pointers, each written only over the library's own address and put back only over ours."""

    def test_they_are_led_for_every_phone_and_put_back_at_the_end_with_a_phone_there(self):
        run = self.run_second("start=1", "ready", "phone", "wait=150", "show", "end")
        shown = [line for line in run.lines if line.startswith("pointers:")]
        self.assertEqual(shown[0], "pointers: property=piece session=piece setup=piece")
        self.assertEqual(shown[-1], "pointers: property=library session=library setup=library")
        self.assertEqual((run.said("on record"), run.record()["led"]), (0, 0))
        self.assertTrue(run.logged("the way back: the piece passes everything on"))
        self.assertEqual(run.table["level"], 0)

    def test_pointers_that_are_filled_a_moment_after_the_object_is_there_are_led_then(self):
        run = self.run_second("start=1", "ready", "link=slow", "session", "info", "streams", "wait=200", "end")
        self.assertTrue(run.logged("the two pointers were led to the piece"))
        self.assertTrue(run.logged("STEP A HELD"))

    def test_a_pointer_that_holds_something_else_is_left_and_the_part_stands_down(self):
        for word, which in (("foreign=property", "a single value"), ("foreign=session", "a new session")):
            with self.subTest(word=word):
                run = self.run_second(word, "start=3", "ready", "link", "wait=1300", "end")     # (the test program never calls a pointer that is not led)
                self.assertTrue(run.logged(f"the phone link's pointer for {which}"), run.text)
                self.assertEqual((run.said("writes of a pointer"), run.status["stood_down"]), (0, 1))

    def test_a_pointer_that_someone_else_writes_between_the_look_and_the_write_is_not_written_over(self):
        """The keeper looks, and reads the word once more right before it writes: the second reading is the one that counts.
        (The test program calls a write over anything but the two known addresses a violation.)"""
        run = self.run_second("drift=2", "start=1", "ready", "link", "wait=1300", "end")
        self.assertIn("phone: someone else writes the phone link's pointer for a new session", run.lines)
        self.assertEqual((run.said("writes of a pointer"), run.status["stood_down"]), (0, 1))
        self.assertTrue(run.logged("the phone link's pointer for a new session"))

    def test_a_session_that_was_there_before_the_pointers_were_led_is_left_alone_whole(self):
        run = self.run_second(record(reached=3), "link", "session=early", "start=3", "wait=250", "info", "streams", "wait=200", "show", "end")
        self.assertTrue(run.logged("its session was there already, and is left alone whole"))
        self.assertEqual(run.answers, [{"deviceID": 53595, "displays": [FIRST]}])                  # told of no second screen
        self.assertEqual(run.replies, [{}])
        self.assertEqual(run.last("pointers:"), "pointers: property=library session=library setup=library")
        self.assertEqual(run.said("reader threads made"), 0)

    def test_writes_that_are_refused_at_the_end_leave_the_pointers_on_record_for_the_plans_restore(self):
        run = self.run_second("start=1", "ready", "phone", "wait=150", "writes=refused", "end", "show", "writes=taken", "wayback", "show")
        shown = [line for line in run.lines if line.startswith("pointers:")]
        self.assertEqual(shown[0], "pointers: property=piece session=piece setup=piece")           # after the end that could not write
        self.assertTrue(run.logged("the pointers could not be put back, and stay on record"))
        self.assertIn("second_way_back answers: 1", run.lines)
        self.assertEqual(shown[-1], "pointers: property=library session=library setup=library")
        self.assertEqual(run.said("on record"), 0)

    def test_restore_with_nothing_on_record_touches_nothing(self):
        run = self.run_second("wayback")
        self.assertIn("second_way_back answers: 1", run.lines)
        self.assert_untouched(run)


class TheRecordAndTheWayBack(Second):
    """Rules 7 and 8: what was written is on record, and the way back is made from the record alone."""

    def test_what_is_written_into_each_pointer_and_where_the_switch_lies_is_on_record(self):
        # (That it is there BEFORE a pointer is led is the test program's own rule: a pointer led otherwise is a violation.)
        run = self.run_second("start=1", "ready", "phone", "wait=150", "show")
        rec = next(table for table in [run.record()])
        self.assertEqual((rec["led"], rec["property"], rec["made"], rec["setup"]),
                         (1, BLOCK + image("ENTRY_PROPERTY"), BLOCK + image("ENTRY_SESSION"), BLOCK + image("ENTRY_SETUP")))
        self.assertEqual(rec["switch"], BLOCK + image("TABLE") + 8)

    def test_restore_makes_the_way_back_of_another_builds_piece_from_the_record(self):
        """A piece this build does not take for its own: its switch is set to nought at the place on record, and each pointer is
        put back where it holds exactly what the record says was written."""
        run = self.run_second("older=led", OLDER, "link", "session", "show", "wayback", "show")
        shown = [line for line in run.lines if line.startswith("pointers:")]
        self.assertEqual(shown[0], "pointers: property=older session=older setup=older")
        self.assertEqual(shown[-1], "pointers: property=library session=library setup=library")
        self.assertIn("second_way_back answers: 1", run.lines)
        self.assertEqual((run.said("the older piece's switch"), run.said("writes of the older piece's switch"), run.said("on record")), (0, 1, 0))
        self.assertEqual(run.said("memory set aside, times"), 0)                                   # nothing was placed for it

    def test_a_keeper_that_finds_another_builds_piece_led_makes_its_way_back_before_it_places_its_own(self):
        run = self.run_second("older=led", OLDER, "link", "session", "start=3", "ready", "wait=200", "show", "end")
        self.assertTrue(run.logged("holds another piece than this program's"))
        self.assertEqual((run.said("the older piece's switch"), run.said("memory set aside, times")), (0, 1))
        shown = [line for line in run.lines if line.startswith("pointers:")]
        self.assertEqual(shown[0], "pointers: property=piece session=piece setup=library")        # the phone link's two led to the new piece; the session was there before
        self.assertEqual(shown[-1], "pointers: property=library session=library setup=library")
        self.assertEqual(run.record()["block"], OLD_BLOCK + 0x200000)                              # written over the old one's place only when nothing of it was led any more

    def test_while_the_older_pieces_pointers_cannot_be_put_back_no_other_piece_is_placed(self):
        run = self.run_second("older=led", OLDER, "link", "session", "writes=refused", "start=3", "wait=300", "show", "end")
        self.assertTrue(run.logged("no other piece is placed until they are"))
        self.assertEqual(run.last("pointers:"), "pointers: property=older session=older setup=older")
        self.assertEqual((run.said("memory set aside, times"), run.record()["block"], run.record()["led"]), (0, OLD_BLOCK, 1))   # the record stands
        self.assertTrue(run.logged("the pointers could not be put back, and stay on record"))
        # And it is tried again: as soon as the writes are taken the way back is made, and only then is this program's own piece placed.
        run = self.run_second("older=led", OLDER, "link", "session", "writes=refused", "start=3", "wait=300", "writes=taken", "wait=1300", "show", "end")
        self.assertEqual([line for line in run.lines if line.startswith("pointers:")][0], "pointers: property=piece session=piece setup=library")
        self.assertEqual((run.said("memory set aside, times"), run.said("the older piece's switch")), (1, 0))

    def test_what_stands_at_the_place_of_the_switch_is_written_only_if_it_is_a_step(self):
        run = self.run_second("older=noswitch", OLDER, "link", "wayback", "show")
        self.assertIn("second_way_back answers: 0", run.lines)
        self.assertTrue(run.logged("could not be set to nought"))
        self.assertEqual((run.said("the older piece's switch"), run.said("writes of the older piece's switch"), run.said("on record")), (0x12345, 0, 1))

    def test_and_only_where_a_pieces_table_stands_around_it(self):
        """From version 0.10 (the reader of 2026-12-31, finding 2): a word that holds a step, with no piece's mark two words in
        front of it, is no switch of ours whatever the record says. It is not written, and the switch is taken off the record:
        the phone program the record was written for is gone."""
        run = self.run_second("older=nomark", OLDER, "link", "wayback", "show")
        self.assertIn("second_way_back answers: 1", run.lines)
        self.assertTrue(run.logged("no piece's table stands at the switch on record"))
        self.assertEqual((run.said("the older piece's switch"), run.said("writes of the older piece's switch"), run.said("on record")), (2, 0, 0))

    def test_a_pointer_that_holds_neither_the_librarys_own_nor_what_was_written_is_left_and_the_record_stands(self):
        run = self.run_second("older", "foreign=property", OLDER, "link", "wayback", "show")
        self.assertIn("second_way_back answers: 0", run.lines)
        self.assertTrue(run.logged("is neither the library's own"))
        self.assertEqual((run.said("writes of a pointer"), run.said("on record"), run.record()["led"]), (0, 1, 1))
        self.assertEqual(run.said("the older piece's switch"), 0)                                  # switched off all the same


class TheSteps(Second):
    """Rule 5: the switch is raised a step at a time, and only when the step before has held."""

    def test_the_first_phone_is_counted_and_the_second_is_told_and_its_stream_cleared(self):
        # The second phone sends in two parts: the pictures of the first are counted, and when that has held the switch goes up
        # and the pictures of the second part are cleared.
        run = self.run_second("start=3", "ready", *A_PHONE, "unplug", "wait=80", "phone", "pictures=8", "wait=350", "pictures=12", "wait=350",
                              "unplug", "wait=60", "end")
        self.assertEqual(run.answers[0], {"deviceID": 53595, "displays": [FIRST]})                 # the first phone: as the car tells it
        self.assertEqual((run.first_replies[0], run.replies[0]), ({}, {}))
        second = run.answers[1]
        self.assertEqual((len(second["displays"]), second["displays"][0], second["extendedFeatures"]), (2, FIRST, NAMES))
        self.assertEqual((second["displays"][1]["uuid"], second["displays"][1]["heightPixels"]), (NUMBER, 384))
        self.assertEqual((run.first_replies[1], run.replies[1]), ({"enabledFeatures": NAMES}, {"streams": [{"type": 111, "dataPort": 49300}]}))
        order = [next(i for i, line in enumerate(run.log) if part in line) for part in ("STEP A HELD", "STEPS B AND C HELD", "STEP D HELD")]
        self.assertEqual(order, sorted(order))
        self.assertEqual((run.status["reached"], run.record()["reached"], run.record()["fails"]), (3, 3, 0))
        self.assertGreaterEqual(run.status["cleared"], 5)
        self.assertEqual((run.table["count_bad"], run.status["lost"]), (0, 0))
        self.assertEqual(run.commands, [{"type": "showUI", "params": {"uuid": NUMBER, "url": "maps:/car/instrumentcluster?showETA=yes&maneuverLayout=topAligned"}}])

    def test_a_phone_that_is_there_is_told_nothing_new_when_its_step_has_held(self):
        """The step that declares is taken only while no session is there: the phone that was counted stays as it was."""
        run = self.run_second("start=3", "ready", "phone", "wait=350", "show", "unplug", "wait=80", "show", "end")
        self.assertTrue(run.logged("STEP A HELD"))
        self.assertEqual([table["level"] for table in run.tables[:2]], [1, 2])   # with the first phone still there; and once it is gone

    def test_a_phone_that_asks_about_the_unit_only_before_its_session_does_not_hold_the_first_step(self):
        """Then the list of screens is never seen, and the method has nothing to add to: the piece goes no further."""
        run = self.run_second("start=3", "ready", "link", "info", "session", "streams", "wait=300", "unplug", "wait=60", "end")
        self.assertTrue(run.logged("step A did NOT hold"))
        self.assertFalse(run.logged("STEP A HELD"))
        self.assertEqual((run.status["reached"], run.table["level"]), (0, 0))

    def test_what_has_held_is_remembered_and_the_next_start_begins_from_there(self):
        run = self.run_second(record(reached=3), "start=3", "ready", *A_PHONE, "unplug", "end")
        self.assertEqual(len(run.answers[0]["displays"]), 2)                                       # the first phone of this start is told at once
        self.assertGreaterEqual(run.status["cleared"], 10)                                         # and cleared from its first picture
        self.assertFalse(run.logged("STEP A HELD"))                                                # nothing to hold again

    def test_what_held_for_another_piece_has_not_held_for_this_one(self):
        run = self.run_second(record(reached=3, held_for=0x1234), "start=3", "ready", *A_PHONE, "unplug", "end")
        self.assertEqual(run.answers[0], {"deviceID": 53595, "displays": [FIRST]})
        self.assertTrue(run.logged("the highest step that has held is 0"))

    def test_the_stick_says_how_far(self):
        one = self.run_second("start=1", "ready", *A_PHONE, "unplug", "wait=80", *A_PHONE, "unplug", "end")
        self.assertEqual([len(answer["displays"]) for answer in one.answers], [1, 1])              # counted twice, never told
        self.assertEqual((one.status["reached"], one.said("reader threads made")), (1, 0))
        two = self.run_second("start=2", "ready", *A_PHONE, "unplug", "wait=80", *A_PHONE, "unplug", "end")
        self.assertEqual([len(answer["displays"]) for answer in two.answers], [1, 2])
        self.assertEqual((two.status["reached"], two.status["cleared"], two.table["count_cleared"]), (2, 0, 0))   # taken in and counted, not cleared
        self.assertGreater(two.table["count_pictures"], 0)

    def test_a_phone_that_stays_and_does_not_ask_for_the_stream_leaves_the_way_of_declaring_as_it_is(self):
        """From version 0.10 (the reader of 2026-12-31, finding 7). Until then one such phone set the other published way for
        every phone after it, and a second ended the second screen for the build: a way that has never run in a car would
        have gone live by itself. Every phone is told the same now, however many did not ask."""
        words = ("phone", "wait=550", "unplug", "wait=80")
        run = self.run_second(record(reached=1), "streams=never", "start=3", "ready", *words, *words, *words, "end")
        self.assertEqual([len(answer["displays"]) for answer in run.answers], [2, 2, 2])
        for answer in run.answers:
            self.assertEqual((answer["displays"][1]["heightPixels"], "type" in answer["displays"][1]), (384, False))   # the first way, each time
        self.assertEqual(len(run.logged("has NOT asked for its stream: the way of declaring is left as it is")), 3)
        self.assertFalse(run.logged("the other published way of declaring is used"))
        self.assertEqual((run.record()["way"], run.record()["reached"], run.record()["fails"]), (1, 1, 0))   # they stayed: nothing counts against the step

    def test_a_record_that_says_the_other_way_is_used_as_it_stands(self):
        """A record from before version 0.10 may say way 2: that phone is told the other published way, as the record says."""
        run = self.run_second(record(reached=1, way=2), "streams=never", "start=3", "ready", "phone", "wait=550", "unplug", "wait=80", "end")
        other = run.answers[0]["displays"][1]
        self.assertEqual((other["heightPixels"], other["type"], other["features"], other["primaryInputDevice"]), (480, 111, 10, 1))
        self.assertEqual(other["initialURL"], "maps:/car/instrumentcluster?showCompass=no&showETA=yes&showSpeedLimit=user")
        self.assertEqual(run.record()["way"], 2)

    def test_whether_a_phone_asked_for_the_stream_is_judged_when_it_has_stayed_and_taken_back_if_it_asks_later(self):
        run = self.run_second(record(reached=1), "streams=never", "start=3", "ready", "phone", "wait=200", "show", "wait=350", "show",
                              "streams=always", "streams", "wait=100", "show", "end")
        ways = [int(re.search(r" way ([0-9a-f]+)", line)[1]) for line in run.lines if line.startswith("record second") and "turn" in line]
        self.assertEqual(run.logged("its set-up with streams did not ask for the stream")[0].count("judged"), 1)
        self.assertTrue(run.logged("has NOT asked for its stream"))
        self.assertTrue(run.logged("has asked for the second screen's stream after all"))
        self.assertEqual(run.record()["way"], 1)                                                   # as it was
        self.assertEqual(set(ways), {1})                                                           # and all the while (from version 0.10)

    def test_what_the_record_holds_against_the_second_screen_is_said_and_the_drivers_word_sets_it_to_nought(self):
        """From version 0.10 (the reader of 2026-12-31, finding 6). Until then two phones in a row that did not stay, or a piece
        that switched itself off, ended the second screen for the life of the build and nothing said so. The second keeper now
        says it where the program's page can read it, and the driver's turning the switch on again sets all of it to nought."""
        for held, reason in ((dict(fails=2), 1), (dict(tripped=8), 2), (dict(way=3), 3)):
            with self.subTest(held=held):
                run = self.run_second(record(reached=1, **held), "start=3", "wait=150", "show", "end", "forgiven", "start=3", "wait=150", "show", "end")
                ended = [int(found) for found in re.findall(r"(?m)^held against the second screen now: (\d+)", run.text)]
                self.assertEqual(ended[0], reason)                                             # said by the keeper that found it on record
                self.assertIn("second_forgiven answers: 1", run.lines)
                self.assertTrue(run.logged("the driver has switched the map in the driver display on again"))
                self.assertEqual(ended[-1], 0)
                rec = run.record()
                self.assertEqual((rec["fails"], rec["tripped"], rec["way"], rec["reached"]), (0, 0, 1, 1))   # what has held stays

    def test_the_drivers_word_is_taken_only_while_no_second_keeper_runs(self):
        run = self.run_second(record(reached=1, fails=2), "start=3", "wait=100", "forgiven", "end")
        self.assertIn("second_forgiven answers: 0", run.lines)
        self.assertEqual(run.record()["fails"], 2)

    def test_a_keeper_that_stood_down_for_writes_into_a_phone_program_that_has_ended_writes_again_into_the_new_one(self):
        """From version 0.10 (the reader of 2026-12-31, finding 3). The keeper's clock is written into the piece's table four
        times a second, and a phone program that has ended refuses every write: three refusals came before the list of
        programs said that it was gone, and the keeper stood down for the rest of its start, the new phone program too."""
        # (The phone program is away for longer than the two seconds between the keeper's looks at the list of programs.)
        run = self.run_second("start=1", "ready", "writes=refused", "wait=900", "show", "programgone", "wait=2600", "writes=taken", "programback", "wait=1500",
                              "show", "end")
        self.assertTrue(run.logged("was refused, the last of 3 in a row"))
        self.assertTrue(run.logged("the writes that were refused were into a phone program that has ended: this start writes again"))
        stood = [int(found) for found in re.findall(r"(?m)^stood down now: (\d+)", run.text)]
        self.assertEqual((stood[0], stood[1]), (1, 0))                                         # down for the old phone program, at work in the new one
        self.assertEqual(len(run.logged("the piece may go to step 1 from now on")), 2)         # and the piece is at work in the new one

    def test_a_phone_that_was_told_and_is_gone_before_it_has_stayed_counts_and_after_two_in_a_row_none_is_told(self):
        for gone in (("link", "session", "info", "wait=30", "unplug", "wait=80"),                  # gone before any set-up with streams
                     ("phone", "wait=150", "unplug", "wait=80")):                                 # came up, and gone before it had stayed
            with self.subTest(gone=gone[0]):
                run = self.run_second(record(reached=1), "start=3", "ready", *gone, *gone, *A_PHONE, "unplug", "end")
                self.assertEqual([len(answer["displays"]) for answer in run.answers], [2, 2, 1])
                self.assertEqual(len(run.logged("did not stay: its phone link ended")), 2)
                self.assertTrue(run.logged("the second screen is declared no more"))
                self.assertEqual((run.record()["fails"], run.record()["telling"]), (2, 0))

    def test_a_phone_that_the_driver_was_asked_to_take_out_does_not_count(self):
        """From version 1.0 (test T-0023, 13:37:55). A phone in the cable when the car starts can be told the car's own size
        before the keeper of the full height is ready, and of the second screen all the same; the page asks the driver to
        take it out and put it in again, and its link ends within seconds of the telling. Two drives in a row that begin
        so would have ended the second screen. The line that leads the keepers says at every look that the driver is being
        asked; a phone that goes within a while of that is not counted, and the next one is told again."""
        asked = ("phone", "wait=100", "askedout", "unplug", "wait=80")
        # (The fourth stays well past the time a phone has to stay, 400 ms here, and past the 300 ms an asking lasts.)
        run = self.run_second(record(reached=1), "start=3", "ready", *asked, *asked, *asked, "phone", "pictures=12", "wait=550", "unplug", "end")
        self.assertEqual([len(answer["displays"]) for answer in run.answers], [2, 2, 2, 2])       # every one was told of the second screen
        self.assertEqual(len(run.logged("did not stay: its phone link ended")), 3)
        self.assertEqual(len(run.logged("NOT counted against the step: the driver was asked to take this phone out")), 3)
        self.assertFalse(run.logged("the second screen is declared no more"))
        self.assertFalse(run.logged("Counted against the step"))
        self.assertEqual((run.record()["fails"], run.record()["telling"]), (0, 0))

    def test_what_the_record_held_before_stands_and_an_asking_that_is_old_excuses_nothing(self):
        # One that did not stay is on record already: a phone taken out as asked neither adds to it nor takes it away.
        run = self.run_second(record(reached=1, fails=1), "start=3", "ready", "phone", "wait=100", "askedout", "unplug", "wait=80", "show", "end")
        self.assertTrue(run.logged("NOT counted against the step"))
        self.assertTrue(run.logged("1 in a row stand as they were"))
        self.assertEqual((run.record()["fails"], run.record()["telling"]), (1, 0))
        # An asking from longer ago than the time for it (here 50 ms) says nothing about a phone that goes now.
        run = self.run_second(record(reached=1), "askedfor=50", "start=3", "ready", "phone", "askedout", "wait=200", "unplug", "wait=80", "show", "end")
        self.assertFalse(run.logged("NOT counted against the step"))
        self.assertEqual(len(run.logged("did not stay: its phone link ended")), 1)
        self.assertEqual(run.record()["fails"], 1)
        # And with nobody asking, everything is as it was: the test above this one.

    def test_only_a_phone_that_was_taken_out_is_excused_and_only_by_an_asking_said_during_its_own_link(self):
        """The eighth reader of 2026-12-31, defect 1.1 and doubt 2.1. The first form of the excuse was asked for every way a
        telling can fail, and held for fifteen seconds whatever happened in them."""
        # The car's phone program ends while the driver is being asked: that is no phone taken out, and it counts.
        run = self.run_second(record(reached=1), "askedfor=5000", "start=3", "ready", "phone", "wait=100", "askedout", "programgone", "wait=2600", "end")
        self.assertEqual(len(run.logged("did not stay: the phone program ended")), 1)
        self.assertFalse(run.logged("NOT counted against the step"))
        self.assertEqual(run.record()["fails"], 1)
        # The cable stays in and the phone's picture is not up when it should have stayed: counted, whoever was asked what.
        run = self.run_second(record(reached=1), "askedfor=5000", "start=3", "ready", "link", "session", "info", "askedout", "wait=600", "show", "end")
        self.assertEqual(len(run.logged("did not stay: its picture is not up when it should have stayed")), 1)
        self.assertFalse(run.logged("NOT counted against the step"))
        self.assertEqual(run.record()["fails"], 1)
        # The driver was asked during the first phone's link, and takes it out: not counted. The phone comes back and goes
        # again while that asking is still young, with nobody asking anew: the second is counted.
        run = self.run_second(record(reached=1), "askedfor=5000", "start=3", "ready", "phone", "wait=100", "askedout", "unplug", "wait=80",
                              "phone", "wait=100", "unplug", "wait=80", "show", "end")
        self.assertEqual(len(run.logged("NOT counted against the step")), 1)
        self.assertEqual(len(run.logged("Counted against the step: 1 in a row")), 1)
        self.assertEqual(run.record()["fails"], 1)

    def test_the_line_that_leads_the_keepers_says_so_when_the_page_does(self):
        """Kept by reading: the page asks for the cable when the keeper of the full height says that the phone at hand was
        told the car's own size (src/face.c), and the line that leads both keepers tells the second keeper at the same four
        things (src/copy.c), and at one more: that keeper has not stood down. (One that has tells every phone the car's own
        size to the end of the work; the excuse would then hold for every phone: the eighth reader of 2026-12-31, defect
        1.2.) No test runs the line with such a phone: the made-up unit's phone program is not one the second keeper tells
        anything."""
        face = (HERE.parent / "src" / "face.c").read_text(encoding="utf-8")
        copy = (HERE.parent / "src" / "copy.c").read_text(encoding="utf-8")
        self.assertIn("else if (have_keeper && home.set.full && session >= 2 && told_height > 0 && told_height <= 480) home.says = SAYS_CABLE;", face)
        self.assertIn("if (set.full && fresh && session_heard >= 2 && phone.told_height > 0 && phone.told_height <= 480 && !phone.stood_down && "
                      "second_running())\n                second_asked_out();", copy)
        self.assertEqual(copy.count("second_asked_out()"), 1)

    def test_a_phone_whose_picture_comes_up_and_goes_again_counts(self):
        run = self.run_second(record(reached=1), "start=3", "ready", "phone", "wait=100", "down", "wait=150", "show", "end")
        self.assertEqual(len(run.logged("did not stay: its picture came up and went again")), 1)
        self.assertEqual(run.record()["fails"], 1)

    def test_a_phone_that_stays_takes_the_count_back_to_nought(self):
        run = self.run_second(record(reached=1, fails=1), "start=3", "ready", "phone", "wait=550", "show", "unplug", "end")
        self.assertTrue(run.logged("has stayed 0 s with its picture up"))                         # (the test program's times are short)
        self.assertEqual((run.record()["fails"], run.record()["telling"]), (0, 0))

    def test_the_telling_is_on_record_until_the_phone_has_stayed_and_a_start_that_finds_it_standing_counts_one(self):
        run = self.run_second(record(reached=1), "start=3", "ready", "phone", "wait=100", "show")
        self.assertEqual(run.record()["telling"], 1)                                               # while it is not known to have gone well
        run = self.run_second(record(reached=1, telling=1), "start=3", "ready", "show", "end")
        self.assertTrue(run.logged("ended while a phone that had been told of the second screen had not yet stayed"))
        self.assertEqual((run.record()["fails"], run.record()["telling"]), (1, 0))

    def test_an_end_in_order_while_a_phone_has_not_yet_stayed_counts_nothing(self):
        run = self.run_second(record(reached=1), "start=3", "ready", "phone", "wait=100", "end")
        self.assertEqual((run.record()["fails"], run.record()["telling"]), (0, 0))

    def test_a_phone_program_that_ends_while_a_phone_was_told_counts(self):
        run = self.run_second(record(reached=1), "start=3", "ready", "phone", "wait=100", "programgone", "wait=2600", "end")
        self.assertEqual(len(run.logged("did not stay: the phone program ended")), 1)
        self.assertEqual(run.record()["fails"], 1)

    def test_a_piece_that_switches_itself_off_is_left_off_and_the_way_back_is_made_at_once(self):
        run = self.run_second(record(reached=3), "keyfails", "start=3", "ready", "phone", "wait=250", "show", "end")
        self.assertTrue(run.logged("THE PIECE SWITCHED ITSELF OFF: the library did not make the stream's key"))
        self.assertEqual(run.replies, [{}])                                                        # no port was told
        shown = [line for line in run.lines if line.startswith("pointers:")]
        self.assertEqual(shown[0], "pointers: property=library session=library setup=library")     # put back while the phone is still there
        self.assertEqual((run.status["stood_down"], run.status["tripped"], run.table["level"]), (1, 4, 0))

    def test_a_piece_that_switched_itself_off_tells_no_phone_of_a_second_screen_in_a_later_start_either(self):
        run = self.run_second(record(reached=3), "keyfails", "start=3", "ready", "phone", "wait=250", "unplug", "wait=80", "end",
                              "start=3", "ready", "phone", "wait=250", "show", "unplug", "end")
        self.assertEqual(len(run.logged("THE PIECE SWITCHED ITSELF OFF: the library did not make the stream's key")), 1)   # said once
        self.assertTrue(run.logged("THIS PIECE SWITCHED ITSELF OFF in a start before this one"))
        self.assertEqual([len(answer["displays"]) for answer in run.answers], [2, 1])              # the later start counts, and tells nothing
        self.assertEqual((run.record()["tripped"], run.tables[-1]["level"]), (4, 0))

    def test_a_phone_whose_picture_is_up_with_no_set_up_with_streams_seen_is_said(self):
        run = self.run_second("start=3", "ready", "link", "session", "info", "up", "wait=550", "end")
        self.assertTrue(run.logged("step A did NOT hold: the phone's picture has been up"))
        self.assertEqual(run.status["reached"], 0)


class TheStream(Second):
    """Step D from outside: the clear messages are read out of the phone program in their row."""

    def test_every_cleared_picture_is_read_out_and_none_is_lost(self):
        run = self.run_second(record(reached=3), "start=3", "ready", "phone", "pictures=60", "wait=250", "unplug", "wait=60", "end")
        self.assertEqual((run.table["count_cleared"], run.status["cleared"], run.status["lost"], run.table["count_bad"]), (60, 60, 0, 0))
        self.assertTrue(run.logged("the second stream's settings record: 40 bytes"))
        self.assertTrue(run.logged("the first clear picture read out (message"))

    def test_a_picture_whose_check_does_not_hold_ends_the_clearing_and_is_said(self):
        run = self.run_second(record(reached=3), "start=3", "ready", "phone", "bad=4", "pictures=12", "wait=300", "unplug", "end")
        self.assertEqual((run.table["count_cleared"], run.table["count_bad"], run.table["clear_off"], run.status["bad"]), (3, 1, 1, 1))
        self.assertEqual(run.status["cleared"], 3)
        self.assertTrue(run.logged("1 whose check did not hold"))

    def test_when_no_picture_comes_the_phone_is_asked_for_a_whole_one_three_times_and_no_more(self):
        run = self.run_second(record(reached=3), "start=3", "ready", "phone", "wait=1500", "unplug", "end")
        self.assertEqual((run.said("commands for a whole picture"), run.table["count_asked"]), (3, 3))
        self.assertEqual(len(run.logged("the phone is asked for a whole one")), 3)
        self.assertEqual(run.commands[0], {"type": "forceKeyFrame", "params": {"uuid": NUMBER}})

    def test_a_reader_whose_session_is_gone_is_told_to_end_and_nothing_is_asked_of_the_phone(self):
        """The phone's session ends and the phone link's object stays: nothing else tells the reader. And an asking for a whole
        picture is handed to the piece only while the stream's own session is the phone link's, with its picture up."""
        run = self.run_second(record(reached=3), "start=5", "ready", "face", "phone", "pictures=10", "wait=150", "sessiongone", "wait=150",
                              "face=asks", "wait=400", "show", "unplug", "end")
        shown = run.tables[0]
        self.assertEqual((shown["end_generation"], shown["generation"], shown["readers"], shown["ask_whole"]), (1, 1, 0, 0))
        self.assertEqual((run.said("commands for a whole picture"), shown["count_unsent"]), (0, 0))   # it was never handed to the piece

    def test_nothing_is_asked_of_a_phone_whose_session_is_gone(self):
        """No picture has come, which is when the keeper asks for a whole one; but the stream's session is not the phone link's
        own any more, and nothing is handed to the piece for it."""
        run = self.run_second(record(reached=3), "start=3", "ready", "phone", "wait=30", "sessiongone", "wait=500", "show", "unplug", "end")
        shown = run.tables[0]
        self.assertEqual((shown["ask_whole"], shown["count_asked"], shown["count_unsent"]), (0, 0, 0))
        self.assertFalse(run.logged("the phone is asked for a whole one"))

    def test_the_piece_rests_when_the_keepers_clock_stands_still(self):
        """The keeper writes the clock into the piece's table at every look. Here its writes are refused: it stands down, its way
        back cannot be made, and the pointers stay led with the switch up. The piece passes everything on by itself."""
        run = self.run_second("alone=300", record(reached=3), "start=3", "ready", "phone", "pictures=6", "wait=150", "show", "writes=refused",
                              "wait=900", "info", "show", "writes=taken", "wait=2300", "end")
        before, after = run.tables[0], run.tables[1]
        self.assertLess(before["alive_age"], 250)                                                 # written all the while
        self.assertEqual((after["level"], after["readers"], after["stream_up"]), (3, 0, 0))       # the switch still up, the reader ended by itself
        self.assertEqual(after["count_property"], before["count_property"])                       # the phone's asking was passed on, uncounted
        self.assertGreater(after["count_alone"], 0)
        self.assertEqual(run.answers[-1], {"deviceID": 53595, "displays": [FIRST]})                # and nothing was added to the answer

    def test_when_the_phone_goes_its_reader_is_told_to_end_and_the_next_phone_gets_a_port_and_a_reader_of_its_own(self):
        run = self.run_second(record(reached=3), "start=3", "ready", *A_PHONE, "unplug", "wait=450", "show", *A_PHONE, "unplug", "wait=350", "end")
        self.assertEqual((run.tables[0]["readers"], run.tables[0]["end_generation"]), (0, 1))     # ended while no phone was there, by its own number
        self.assertEqual([reply["streams"][0]["dataPort"] for reply in run.replies], [49300, 49301])
        self.assertEqual((run.said("reader threads made"), run.said("reader threads ended"), run.said("sockets closed")), (2, 2, 4))
        self.assertEqual((run.table["count_cleared"], run.table["count_bad"], run.status["lost"]), (24, 0, 0))


class TheFace(Second):
    """Steps E and F from the second keeper's side: the clear messages are handed on to the face, and the driver display's
    plane follows the face's newest picture and goes back to the car's own when the face, the phone or the keeper goes."""

    FACE = (record(reached=3), "start=5", "ready", "face", "phone", "pictures=30", "wait=250")

    def test_every_clear_message_reaches_the_face_in_its_row_and_the_plane_follows_its_pictures(self):
        run = self.run_second(*self.FACE, "show", "unplug", "wait=60", "end")
        self.assertEqual((run.said("the face read pictures"), run.said("the face read settings"), run.said("the face read out of row")), (30, 1, 0))
        self.assertTrue(run.logged("STEP F: the driver display's plane is led to the face's picture"))
        self.assertTrue(run.logged("plane 2 is shown on the second"))
        self.assertGreaterEqual(run.said("plane led, times"), 2)
        self.assertEqual(run.status["plane"], 0)                              # at the end: the car's own again
        self.assertIn("plane: the car's own", run.lines)
        self.assertTrue(run.logged("the driver display's plane is asked back for the car (the phone is gone): nothing of this program's stands in it now"))

    def test_the_plane_stays_led_a_moment_after_the_phone_has_gone_and_no_longer(self):
        """From version 0.10: the face lets what it shows go out when the phone has gone (second_face.c, rule 6), and the plane
        stays led for that long. A face that goes on saying it has a picture gets that moment and no more."""
        run = self.run_second(*self.FACE, "leave=400", "unplug", "wait=120", "show", "wait=500", "show", "end")
        planes = [line for line in run.lines if line.startswith("plane now:")]
        self.assertEqual(planes[:2], ["plane now: led", "plane now: the car's own"])   # 120 ms after the phone went: still led; back when the moment was over
        self.assertTrue(run.logged("the driver display's plane is asked back for the car (the phone is gone): nothing of this program's stands in it now"))

    def test_when_the_face_is_gone_the_plane_goes_back_and_a_face_that_has_drawn_nothing_gets_no_plane(self):
        """What a face said stays in the meeting place when the car ends it. A new face that begins to count has drawn nothing
        yet: the plane is not led to what the old one said. (The test program takes that for a violation.)"""
        run = self.run_second(*self.FACE, "face=gone", "wait=500", "face", "wait=300", "pictures=10", "wait=200", "unplug", "end")
        self.assertTrue(run.logged("asked back for the car (the face is gone, and its memory with it): nothing of this program's stands in it now"))
        self.assertIn("plane: the car's own", run.lines)
        self.assertGreaterEqual(run.said("plane put back, times"), 2)          # when the first face went, and again at the end
        self.assertEqual(run.said("the face read pictures"), 40)               # the new face draws the ten that came after it began, and is led to those

    def test_a_new_phone_is_not_shown_the_picture_drawn_for_the_phone_before_it(self):
        run = self.run_second(*self.FACE, "unplug", "wait=80", "link", "session", "wait=250", "show", "end")   # (a violation if it is)
        self.assertEqual(run.said("plane put back, times"), 1)
        self.assertIn("plane: the car's own", run.lines)

    def test_a_plane_that_cannot_be_put_back_is_asked_for_again_and_the_face_is_told_that_its_memory_is_still_read(self):
        run = self.run_second(*self.FACE, "planeback=refused", "unplug", "wait=450", "end")
        self.assertEqual((run.status["plane"], run.said("on record"), run.said("plane put back, times")), (1, 1, 0))
        self.assertGreaterEqual(run.said("plane asked back, times"), 4)        # again and again
        self.assertEqual(len(run.logged("it could NOT be put back now")), 2)   # said once while the keeper ran, and once at its end
        run = self.run_second(*self.FACE, "planeback=refused", "unplug", "wait=250", "planeback=taken", "wait=250", "end")
        self.assertEqual((run.status["plane"], run.said("on record"), run.said("plane put back, times")), (0, 0, 1))

    def test_the_plane_goes_by_its_record_also_when_this_start_never_led_it(self):
        """A start before this one left the plane led. Its way back is asked for at once, and again while it cannot be made; the
        status says all the while that this program's address may stand in the plane."""
        run = self.run_second("plane=left", "planeback=refused", record(reached=3), "start=5", "wait=350", "end")
        self.assertEqual((run.status["plane"], run.said("on record"), run.said("plane led, times")), (1, 1, 0))
        self.assertGreaterEqual(run.said("plane asked back, times"), 3)
        run = self.run_second("plane=left", record(reached=3), "start=5", "wait=150", "end")
        self.assertEqual((run.status["plane"], run.said("plane put back, times"), run.said("on record")), (0, 1, 0))
        self.assertIn("plane: the car's own", run.lines)

    def test_a_plane_that_its_part_gives_up_with_ours_still_in_it_is_asked_back_at_once(self):
        run = self.run_second(*self.FACE, "plane=givesup", "pictures=5", "wait=200", "show", "unplug", "end")
        self.assertEqual((run.said("plane put back, times"), run.status["plane"]), (1, 2))        # the car's own, and left alone by this start
        self.assertTrue(run.logged("asked back for the car (it is left alone by this start)"))

    def test_the_plane_goes_back_when_the_phone_program_can_no_longer_be_looked_at(self):
        run = self.run_second(*self.FACE, "programgone", "wait=3000", "show", "end")
        self.assertTrue(run.logged("asked back for the car (the phone is gone)"))
        self.assertIn("plane: the car's own", run.lines)

    def test_a_meeting_place_that_cannot_be_had_is_said_and_the_steps_before_it_go_on(self):
        run = self.run_second("nomeeting", record(reached=3), "start=5", "ready", "phone", "pictures=20", "wait=250", "unplug", "end")
        self.assertTrue(run.logged("the meeting place with the face could not be had"))
        self.assertEqual((run.status["cleared"], run.said("plane led, times")), (20, 0))

    def test_the_keepers_end_puts_the_plane_back_with_the_phone_and_the_face_still_there(self):
        run = self.run_second(*self.FACE, "end")
        self.assertIn("plane: the car's own", run.lines)
        self.assertEqual(run.said("on record"), 0)

    def test_the_stick_says_whether_the_face_is_handed_anything_and_whether_the_plane_is_led(self):
        three = self.run_second(record(reached=3), "start=3", "ready", "face", "phone", "pictures=20", "wait=250", "unplug", "end")
        self.assertEqual((three.said("the face read pictures"), three.said("plane led, times")), (0, 0))
        four = self.run_second(record(reached=3), "start=4", "ready", "face", "phone", "pictures=20", "wait=250", "unplug", "end")
        self.assertEqual((four.said("the face read pictures"), four.said("plane led, times")), (20, 0))

    def test_a_plane_that_is_not_as_the_car_sets_it_up_is_left_alone_and_the_stream_goes_on(self):
        run = self.run_second("plane=refuses", *self.FACE, "unplug", "end")
        self.assertEqual((run.said("plane led, times"), run.said("the face read pictures")), (0, 30))
        self.assertIn("plane: the car's own", run.lines)

    def test_the_face_can_ask_for_a_whole_picture(self):
        run = self.run_second(*self.FACE, "face=asks", "wait=400", "unplug", "end")
        self.assertEqual(run.said("commands for a whole picture"), 1)

    def test_the_faces_askings_in_vain_have_an_end(self):
        """Twenty askings after which its decoder has taken nothing, and no more are handed to the phone until it has."""
        asks = ("face=asks", "wait=300") * 23
        run = self.run_second(*self.FACE, *asks, "show", "face=takes", "face=asks", "wait=400", "unplug", "end")
        self.assertEqual(len(run.logged("has asked for a whole picture 20 times and its decoder has taken none since")), 1)
        self.assertEqual(run.tables[0]["count_asked"], 20)                     # not twenty-three
        self.assertEqual(run.said("commands for a whole picture"), 21)         # and again once its decoder had taken one

    def test_the_keeper_counts_for_the_face_in_every_turn(self):
        """Also while the phone program cannot be looked at: a face that sees the keeper's count stand still takes it for gone."""
        run = self.run_second(record(reached=3), "noprogram", "start=5", "wait=600", "end")
        self.assertTrue(run.logged("the second keeper ends"))
        self.assertGreaterEqual(run.said("the keeper's count for the face"), 2)


if __name__ == "__main__":
    unittest.main()
