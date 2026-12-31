# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The keeper of the phone picture (src/phone.c, src/ring.c) against the made-up car.

The keeper is the part of version 0.8 that writes into the car's phone program. It lives in the
program that carries out the plan, begun by the plan's line "keep N" and ended by "keep off",
"restore" or the end of the work. Here it runs against the made-up car of tests/standin.c: a phone
program that behaves as the car's own code was read to behave, with its queue of calls, a home
screen, a phone, the video ring and the car's own player (tests/test_standin_phone_model.py shows
that made-up car by itself).

The keeper and the made-up car were written by two hands from the same notes of the car's code,
neither seeing the other's work: where the two do not meet, one of them has misread, and the test
that finds it says which reading the notes support.

One class of tests for each rule of the keeper (the head comment of src/phone.c), and one for each
stage of the course (the design of version 0.8, sections 5 and 6). What this shows: that the
keeper does its steps in the order and under the conditions its rules say, against a car that
behaves as the notes say. What it cannot show: that the car does.

    python -m unittest tests.test_standin_keeper        (from app/)
"""
from __future__ import annotations

import re
import sys
import threading
import time
import unittest
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402
from test_standin import DONE  # noqa: E402
from test_standin_phone_model import Model  # noqa: E402

P = support.PhoneProgram.ID
#: The ten fixed addresses the keeper's rule 2 wants in the phone program's code (src/phone.h).
FIXED = (0xC2ADC, 0xD038C, 0xD0390, 0xD0398, 0xD03A8, 0xD03AC, 0xD03B9, 0xD03BC, 0xD03ED, 0xBF124)
BUILD = 0x4971FD1F
CAR, OURS = (748, 480, 134, 86, 8, 60), (748, 856, 134, 153, 8, 60)
WORD = "changes in memory are asked for\r\n"


#: The keeper's and the face's meeting place (src/phone.c, Meeting): where each word of it lies.
MEETING = "RIDGE_PHONE_1"
M_MARK, M_FACE_COUNT, M_FACE_LARGE, M_FACE_PRESSES, M_FACE_DECODED, M_FACE_DRAWN, M_KEEPER_COUNT, M_STATUS = 0, 4, 8, 0xC, 0x10, 0x14, 0x18, 0x1C
#: The words of the keeper's status as they follow each other from M_STATUS on (src/phone.h, PhoneStatus).
STATUS = ("stage", "build", "sum", "session", "word", "owner", "phase", "size_ours", "told_width", "told_height", "stood_down", "calls",
          "calls_failed", "pictures", "keys", "lost", "width", "height", "hidden", "ring")
IDLE, COMING, WAITING, OURS_PHASE, LENT = range(5)
#: Behind the status: a press from the keeper to the face (its count, the finger, the time), and the face's answer.
M_NOTICE_COUNT = M_STATUS + 4 * len(STATUS)
M_NOTICE_FINGER, M_NOTICE_TIME, M_NOTICED_COUNT, M_NOTICED_ANSWER = M_NOTICE_COUNT + 4, M_NOTICE_COUNT + 8, M_NOTICE_COUNT + 12, M_NOTICE_COUNT + 16


def the_code(fixed: tuple = FIXED, checksum: int = BUILD) -> bytes:
    return support.made_up_code(fixed=fixed, sum_wanted=checksum)


class Kept(Model):
    """A made-up unit whose plan begins the keeper, waits, and ends it."""

    RECORD = "\\HDD3\\Qt\\0x48410002\\data\\phone.txt"   # the keeper's record of what does not heal by itself (rule 6)

    def setUp(self):
        super().setUp()
        self.peeked = None          # a test that makes a second unit (a subtest) begins its askings anew

    def phone_program(self, **how) -> support.PhoneProgram:
        self.phone = support.PhoneProgram(self.unit, **how)
        return self.phone

    def car(self, count: int = 40, home: dict | bool = True, phone: dict | bool = True, player: dict | bool = True, places: bool = True,
            every: int = 33, **how) -> support.PhoneProgram:
        """The whole made-up car: the phone program, and with it the home screen, the phone, the car's own player, and what a phone
        draws at each of the two sizes. Every place the keeper may write is named to the stand-in, and nothing else is."""
        made = self.phone_program(**how)
        if places:
            made.places()
        if home is not False:
            made.home(**(home if isinstance(home, dict) else {}))
        if phone is not False:
            made.phone(**(phone if isinstance(phone, dict) else {}))
        if player is not False:
            self.unit.player(**(player if isinstance(player, dict) else {}))
        for size in (OURS, CAR):
            self.unit.pictures(size[0], size[1], support.stream_of(size[0], size[1], count=count), every=every)
        return made

    def face(self, start: int, end: int, large: bool = True) -> None:
        """The face's part, played by the stand-in: from `start` to `end` (ms) its count goes on and it says whether its large
        view is up. A face that begins where another ends is the same face going on. The keeper takes a face whose count has
        stood still for two seconds to be gone."""
        self.unit.face(start, end, large=large)

    def presses(self, ms: int, count: int) -> None:
        self.unit.at(ms, "own", MEETING, f"{M_FACE_PRESSES:x}", str(count))

    def status_at(self, ms: int, *names: str, hand: int = 3) -> None:
        """At that time the words of the keeper's status with these names are read out of the meeting place, as the face reads them."""
        if not getattr(self, "peeked", None):
            self.peeked = []
            self.unit.hand(hand, ms, "open", "memory", MEETING, 0x100)
            self.unit.hand(hand, ms, "view", MEETING, "read")
        for name in names:
            self.unit.hand(hand, ms, "peek", MEETING, name if isinstance(name, int) else M_STATUS + 4 * STATUS.index(name))
        self.peeked.append(names)

    def status(self, log: str, hand: int = 3) -> list[dict[str, int]]:
        """What each asking of status_at read, in order."""
        read = [int(m.group(1), 16) for line in self.tried(log, hand) for m in [re.fullmatch(rf"peek {MEETING} [0-9a-f]+: ([0-9a-f]+)", line)] if m]
        out, at = [], 0
        for names in self.peeked:
            out.append(dict(zip(names, read[at:at + len(names)])))
            at += len(names)
        return out

    def keep(self, stage, ms: int, before: str = "", after: str = "keep off\n", word: bool = True, args: tuple = ()) -> str:
        """Carry out: `before`, "keep STAGE", a wait of so many ms, `after`. The log of the run."""
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
        stick = self.unit.stick(plan=f"file \\SD\\PartNumber\\PartNumber3.bin\n{before}keep {stage}\npause {max(1, -(-ms // 100))}\n{after}")
        if word:
            (stick / "RIDGE" / "write.txt").write_text(WORD)
        code, log, out = self.unit.run("--job", "copy", "--wait-ms", "100", *args)
        self.code, self.out = code, out
        return log

    def kept(self, stage, ms: int, **how) -> str:
        """The same, for a run in which nothing may break a rule and the work ends as done."""
        log = self.keep(stage, ms, **how)
        self.assertNotIn("VIOLATION", log, log)
        self.assertNotIn("HARM", log, log)
        self.assertIn(f"job: ended in state {DONE}", log, log)
        return log

    @staticmethod
    def own(log: str, who: str = "phone") -> list[str]:
        """What the program itself wrote into its log under that name ("phone", "ring", "keep"), line by line."""
        found = []
        for line in log.splitlines():
            m = re.match(rf"\s*\d+\.\d+\s+{who}: (.*)$", line)
            if m:
                found.append(m.group(1).rstrip())
        return found

    @staticmethod
    def writes(log: str) -> list[tuple[int, int, int]]:
        """(address, value, bytes) of every write into the made-up phone program that the stand-in saw, in order."""
        found = re.findall(r"stand-in: a (word|byte) is written into DiPO\.exe \([0-9a-f]+\) at ([0-9a-f]+): ([0-9a-f]+)", log)
        return [(int(at, 16), int(value, 16), 4 if kind == "word" else 1) for kind, at, value in found]

    def rows(self) -> list[list[str]]:
        return support.rows(self.out) if self.out else []

    RECORDS = (RECORD, RECORD.replace("phone.txt", "phone.2.txt"))   # the record's two files, written in turn

    @staticmethod
    def record_text(turn: int, program: int = P, size: int = 0, areas: int = 0, call: int = 0, screen: int = 0, told: int = 0,
                    area_then: tuple = (0, 0, 0, 0), thread_then: tuple = (0, 0, 0, 0), lent: int = 0) -> bytes:
        """The keeper's record as it writes it. area_then, thread_then: what the car had in the two areas for touches when the
        program wrote its own over them (from version 0.8.2: the car's own area is not one set of numbers). lent: the home
        screen's own word over which the program noted "the phone" for a borrowing, and one (from version 0.8.3, stage 7)."""
        text = (f"ridge phone 4\nturn {turn:x}\nprogram {program:x}\nsize {size:x}\nareas {areas:x}\ncall {call:x}\nscreen {screen:x}\ntold {told:x}\n"
                f"lent {lent:x}\n")
        text += "".join(f"a{i} {v:x}\n" for i, v in enumerate(area_then)) + "".join(f"t{i} {v:x}\n" for i, v in enumerate(thread_then))
        return (text + f"sum {zlib.crc32(text.encode('ascii')):x}\n").encode("ascii")

    def record_whole(self) -> dict[str, int] | None:
        """Everything the newest whole file of the keeper's record says; None when there is no whole file."""
        best = None
        for name in self.RECORDS:
            path = self.unit.real(name)
            if not path.exists():
                continue
            text = path.read_text(encoding="ascii", errors="replace")
            whole, _, last = text.rpartition("sum ")
            if not text.startswith("ridge phone 4\n") or not last.strip() or int(last, 16) != zlib.crc32(whole.encode("ascii")):
                continue                                       # a file that does not hold its own checksum is no record
            fields = {k: int(v, 16) for k, v in (line.split(" ", 1) for line in whole.splitlines()[1:])}
            if best is None or fields["turn"] > best["turn"]:
                best = fields
        return best

    def record(self) -> dict[str, int] | None:
        """What the keeper's record says is still changed: the size, the areas, an open call, and by which program."""
        whole = self.record_whole()
        if whole is None:
            return None
        self.assertEqual(whole["screen"], 0, whole)            # where a test asks for the record, the phone does not have the screen for us
        self.assertEqual(whole["lent"], 0, whole)              # and nothing stands noted for a borrowing
        return {name: whole[name] for name in ("program", "size", "areas", "call")}

    def leave_record(self, **what) -> None:
        """A record as an earlier life of the program left it."""
        self.unit.file(self.RECORD, self.record_text(1, **what))

    # What the made-up car's own programs say, for the lines a test of the method leans on.
    PAGE_ASKED = "ASKS THE HOME SCREEN FOR THE CAR'S OWN PHONE PAGE"
    PHONE_ASKED = "ASKS THE PHONE FOR ITS SCREEN"
    VIDEO_ASKED = "asks the home screen for the video's set-up"

    def ends(self, log: str) -> dict[str, list[int]]:
        """The counts the made-up car gives at its end, by who gave them."""
        out = {}
        for who in ("ring", "player", "phone-program", "caller", "home", "phone", f"server {self.phone.row} (DIPO)"):
            lines = self.said(log, who)
            if lines:
                out[who.split(" ")[0]] = [int(n) for n in re.findall(r"\d+", lines[-1])]
        return out


class TheSticksWord(Kept):
    """Rule 1: the keeper is begun by the plan's line, and only with the stick's word for changes."""

    def test_the_line_begins_it_and_keep_off_ends_it(self):
        self.phone_program()
        log = self.kept(1, 600)
        own = self.own(log)
        self.assertEqual(own[0], "the keeper begins; the stick allows stage 1")
        self.assertEqual(own[-1], "the keeper ends: everything is put back")
        rows = [row[-1] for row in self.rows()]
        self.assertIn("keep: stage 1", rows)
        self.assertIn("keep: off", rows)

    def test_without_the_sticks_word_the_phone_program_is_left_alone(self):
        self.car()
        log = self.kept(3, 400, word=False)
        self.assertIn("keep: the stick does not hold RIDGE\\write.txt: the phone program is left alone", log)
        self.assertEqual(self.own(log), [])
        self.assertEqual(self.writes(log), [])
        self.assertTrue(any(row[0] == "not-allowed" and row[-1].startswith("keep 3") for row in self.rows()), self.rows())
        self.assertNotIn("the program opens", log)

    def test_a_stage_is_a_number_from_one_to_seven_and_nothing_else(self):
        for bad in ("0", "8", "12", "two", "3 4", "3x", ""):
            with self.subTest(bad=bad):
                self.setUp()
                self.phone_program()
                log = self.keep(bad, 300)
                self.assertNotIn("VIOLATION", log)
                self.assertEqual(self.own(log), [], bad)
                self.assertTrue(any(row[0] == "unknown-line" for row in self.rows()), self.rows())
                self.unit.close()

    def test_restore_ends_it(self):
        self.phone_program()
        log = self.kept(1, 500, after="restore\n")
        self.assertEqual(self.own(log)[-1], "the keeper ends: everything is put back")
        self.assertTrue(any(row[-1] == "keep: ended at the way back" for row in self.rows()), self.rows())

    def test_the_end_of_the_plan_ends_a_keeper_that_no_line_ended(self):
        self.car()
        self.face(900, 6000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 3400, after="")
        self.assertIn("copy: the plan has come to its end with the keeper of the phone picture at work: it is ended now, with its way back", log)
        own = self.own(log)
        self.assertIn("waiting -> ours: the phone program took the word", own, log)
        self.assertIn("the screen is given back to the car", own, log)
        self.assertEqual(own[-1], "the keeper ends: everything is put back", log)
        self.assertIn("keep: ended with the plan", [row[-1] for row in self.rows()])

    def test_a_second_line_begins_it_anew_at_the_other_stage(self):
        self.car()
        log = self.kept(1, 400, after="keep 2\npause 4\nkeep off\n")
        begins = [line for line in self.own(log) if line.startswith("the keeper begins")]
        self.assertEqual(begins, ["the keeper begins; the stick allows stage 1", "the keeper begins; the stick allows stage 2"])


class TheBuild(Kept):
    """Rule 2: only the one build of the phone program, known by the checksum of its code as it runs."""

    def test_the_build_the_places_are_known_for(self):
        self.phone_program()
        log = self.kept(1, 600)
        self.assertIn("the phone program is 0d000001", self.own(log))
        self.assertIn("its code has the checksum 4971fd1f and uses every place this program knows: the build the places are known for", self.own(log))

    def test_another_build_is_never_written_to_whatever_the_stage(self):
        for checksum in (BUILD ^ 1, 0x0F5D5C05):
            with self.subTest(checksum=f"{checksum:08x}"):
                self.setUp()
                self.car(code=the_code(checksum=checksum), session=4, owner=0)
                self.face(900, 3000)
                log = self.kept(6, 1500)
                self.assertIn(f"its code has the checksum {checksum:08x}: ANOTHER BUILD than the one the places are known for (4971fd1f): "
                              "NOTHING IS WRITTEN to this program", self.own(log))
                self.assertEqual(self.writes(log), [])
                self.assertEqual(self.own(log, "ring"), [])                  # not even the ring is opened
                self.assertNotIn("the program has made a call", log)
                self.assertNotIn("the program opens", log)
                self.unit.close()

    def test_code_that_does_not_use_one_of_the_places_is_another_program(self):
        for missing in (0xC2ADC, 0xD03A8, 0xBF124):
            with self.subTest(missing=f"{missing:x}"):
                self.setUp()
                self.car(code=the_code(fixed=tuple(a for a in FIXED if a != missing)))
                log = self.kept(6, 700)
                self.assertIn(f"its code has the checksum 4971fd1f and does not use the address {missing:x}: NOTHING IS WRITTEN to this program",
                              self.own(log))
                self.assertEqual(self.writes(log), [])
                self.unit.close()

    def test_code_that_cannot_be_read_is_code_that_is_not_known(self):
        self.car(code=False)       # the made-up program's code pages hold the formula: no code this program knows
        log = self.kept(6, 700)
        self.assertTrue(any("ANOTHER BUILD" in line or "does not use the address" in line for line in self.own(log)), log)
        self.assertEqual(self.writes(log), [])

    def test_without_a_phone_program_the_keeper_waits_and_writes_nothing(self):
        log = self.kept(3, 700)
        own = [line for line in self.own(log) if not line.startswith("counted")]
        self.assertEqual(own, ["the keeper begins; the stick allows stage 3", "the keeper ends: everything is put back"])


class StageOne(Kept):
    """Stage 1 reads: the build, the places, the ring. Not one write."""

    def test_nothing_is_written_and_the_ring_is_opened_for_reading_only(self):
        self.car()
        log = self.kept(1, 900)
        self.assertEqual(self.writes(log), [])
        self.assertIn("the video ring is open for reading only; the writer is at 0", self.own(log, "ring"))
        self.assertIn("stand-in: unit: the program has a view of DIPOQUEUEMEM that it can only read", log)
        self.assertNotIn("MADE", log)
        self.assertNotIn("the program opens the lock", log)          # not the ring's lock, not its event: stage 1 only reads
        self.assertNotIn("the program opens the event", log)
        self.assertIsNone(self.record())                             # and nothing is put on record

    def test_the_pictures_of_a_session_are_counted_and_their_size_said(self):
        self.car(count=6)
        self.unit.at(1000, "phone", "connects")
        self.unit.at(1600, "home", "says", "3")
        self.status_at(3200, "stage", "build", "session", "pictures", "keys", "width", "height", "hidden", "ring", "size_ours")
        log = self.kept(1, 3000)
        self.assertEqual(self.writes(log), [])
        self.assertIn("the pictures are 748 by 480 (coded 752 by 480, profile 66, level 31)", self.own(log, "ring"))
        self.assertNotIn("LARGE", log)
        self.assertEqual(self.status(log)[0], {"stage": 1, "build": 1, "session": 4, "pictures": 6, "keys": 1, "width": 748, "height": 480,
                                                "hidden": 0, "ring": 1, "size_ours": 0}, log)
        self.assertEqual(self.ends(log)["player"][:2], [6, 0])       # the car's own player had every picture
        self.assertIn(self.PAGE_ASKED, log)                          # and the car's own phone page came up as the car has it


class StageTwo(Kept):
    """Stage 2: the next phone is told the large size, and the guard keeps large pictures from the car's own player."""

    SIX_AT, RECORD_AT = support.PhoneProgram.NUMBERS + 0x60, support.PhoneProgram.RECORD

    def test_before_any_phone_the_six_numbers_are_made_ours_word_by_word(self):
        self.car()
        log = self.kept(2, 900)
        at = self.SIX_AT
        self.assertEqual(self.writes(log), [(at + 4, 856, 4), (at + 12, 153, 4), (at + 4, 480, 4), (at + 12, 86, 4)], log)
        own = self.own(log)
        self.assertIn("the next phone is told 748 by 856 (134 by 153 mm); the six numbers written", own)
        self.assertIn("the next phone is told 748 by 480 (134 by 86 mm); the six numbers written", own)
        self.assertEqual(own[-1], "the keeper ends: everything is put back")
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_a_phone_that_comes_is_told_the_large_size_and_the_cars_player_gets_none_of_its_pictures(self):
        self.car(count=30)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(1800, "home", "says", "3")          # the car's own phone page: the keeper of stage 2 asks for nothing itself
        self.status_at(3600, "session", "told_width", "told_height", "size_ours", "pictures", "width", "height", "hidden", "phase")
        log = self.kept(2, 3400)
        self.assertIn("IS TOLD 748 by 856 (134 by 153 mm)", "\n".join(self.said(log, "phone")), log)
        self.assertIn("the pictures are 748 by 856 (coded 752 by 864, profile 66, level 31)", self.own(log, "ring"))
        self.assertNotIn("LARGE", log)                               # no large picture reached the car's player
        self.assertEqual(self.ends(log)["player"][0], 0, log)
        self.assertNotIn(self.VIDEO_ASKED, log)                      # so it never loaded the stream, and the car set no view up for it
        status = self.status(log)[0]
        self.assertEqual({k: status[k] for k in ("session", "told_width", "told_height", "size_ours", "pictures", "width", "height", "phase")},
                         {"session": 4, "told_width": 748, "told_height": 856, "size_ours": 1, "pictures": 30, "width": 748, "height": 856,
                          "phase": IDLE}, log)
        self.assertEqual(status["hidden"], 30, log)
        self.assertNotIn("the program has made a call", log)         # stage 2 calls nothing

    def test_the_guard_holds_when_the_writer_lets_go_between_a_pictures_two_records(self):
        self.car(count=30)
        self.unit.writer(apart=True)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(1800, "home", "says", "3")
        log = self.kept(2, 3400)
        self.assertNotIn("LARGE", log, log)
        self.assertEqual(self.ends(log)["player"][0], 0, log)

    def test_pictures_of_the_cars_own_size_are_the_cars_players(self):
        self.car(count=20, session=4, owner=0, records=(CAR,))      # a phone that was there before the keeper: told the car's size
        self.unit.at(1500, "home", "says", "3")
        self.status_at(3200, "told_height", "size_ours", "hidden", "pictures")
        log = self.kept(2, 3000)
        self.assertEqual(self.ends(log)["player"][:2], [20, 0], log)
        self.assertEqual(self.status(log)[0], {"told_height": 480, "size_ours": 0, "hidden": 0, "pictures": 20}, log)
        self.assertEqual(self.writes(log), [], log)                  # nothing is changed under a phone that is connected

    def test_with_a_phone_there_the_size_waits_for_the_phone_to_go(self):
        self.car(session=4, owner=0, records=(CAR,))
        self.unit.at(1500, "phone", "goes")
        self.unit.at(2500, "phone", "connects")
        log = self.kept(2, 3400)
        own = self.own(log)
        self.assertIn("the next phone is told 748 by 856 (134 by 153 mm); the six numbers written; the first record of the list written", own, log)
        told = [line for line in self.said(log, "phone") if line.startswith("IS TOLD")]
        self.assertEqual(len(told), 1, log)
        self.assertIn("IS TOLD 748 by 856", told[0])
        self.assertIn("which an earlier session made", told[0])     # told from the list's first record, which this program wrote
        first = self.writes(log)[:4]
        self.assertEqual(sorted(first), sorted([(self.SIX_AT + 4, 856, 4), (self.SIX_AT + 12, 153, 4), (self.RECORD_AT + 0x1C, 856, 4),
                                                (self.RECORD_AT + 0x24, 153, 4)]), log)
        self.assertGreater(log.index("phone: goes"), 0)
        self.assertLess(log.index("stand-in: phone: goes"), log.index("the six numbers written; the first record"), log)

    def test_at_the_end_everything_is_put_back_though_a_phone_is_there_and_the_next_phone_is_told_the_cars_size(self):
        self.car()
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3300, "phone", "goes")
        self.unit.at(3800, "phone", "connects")
        log = self.kept(2, 1800, after="keep off\npause 20\n")
        own = self.own(log)
        self.assertIn("the next phone is told 748 by 480 (134 by 86 mm); the six numbers written; the first record of the list written", own, log)
        self.assertEqual(own[-1], "the keeper ends: everything is put back")
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})
        told = [line for line in self.said(log, "phone") if line.startswith("IS TOLD")]
        self.assertEqual([line.split(" (")[0] for line in told], ["IS TOLD 748 by 856", "IS TOLD 748 by 480"], log)

    def test_a_player_that_is_more_urgent_than_the_guard_gets_the_pictures(self):
        """The guard works by being let through before the player. This shows what it rests on: a player that waits more
        urgently than the guard (the guard's number is 100) is handed the large pictures."""
        self.car(count=10, player={"urgency": 50})
        self.unit.at(1200, "phone", "connects")
        self.unit.at(1800, "home", "says", "3")
        log = self.keep(2, 3000)
        self.assertIn("HANDED A LARGE PICTURE", log, log)


class StageThree(Kept):
    """Stage 3: with the program's large view in front, the phone is asked for its screen as the car's home screen would ask,
    and the car is not asked for its own phone page. The method, step by step."""

    OWNER, ASK, WORD_AT = support.PhoneProgram.SCREEN + 0x1C, 0xD03B9, 0xC2ADC

    def taken(self, stage: int = 3, ms: int = 4200, **how) -> str:
        self.car(**how)
        self.face(900, ms + 1500)
        self.unit.at(1200, "phone", "connects")
        return self.kept(stage, ms)

    def test_the_take(self):
        self.status_at(3900, "phase", "owner", "word", "calls", "calls_failed", "pictures", "hidden", "told_height")
        log = self.taken()
        own = self.own(log)
        for line in ("idle -> waiting: the large view is up and a phone is there",
                     "the phone program is row 18 of the table of servers; its queue of calls is open",
                     "the phone is asked for its screen (try 1); the home screen's word is 6 again (2)",
                     "waiting -> ours: the phone program took the word"):
            self.assertIn(line, own, log)
        # What is written for it, in order: the owner word and the byte that has the phone asked, under the queue's lock and
        # before the call; and the home screen's own word back after the phone program has taken ours.
        writes = [w for w in self.writes(log) if w[0] in (self.OWNER, self.ASK, self.WORD_AT)]
        self.assertEqual(writes[:3], [(self.OWNER, 3, 4), (self.ASK, 1, 1), (self.WORD_AT, 6, 4)], log)
        take = log.index("a word is written into DiPO.exe (0d000001) at %x: 00000003" % self.OWNER)
        self.assertLess(take, log.index("caller: the program has made a call: function 0 with the word 3"), log)
        # What the car's own programs did with it.
        self.assertIn("phone-program: its screen object does nothing at all: the owner word is 3, the phone has the screen", log)
        self.assertIn(self.PHONE_ASKED, log)
        self.assertIn("phone: takes the screen", log)
        self.assertIn("the phone reports that it has the screen, and the owner word is 3 already: the home screen is told nothing", log)
        self.assertNotIn(self.PAGE_ASKED, log)                       # the one line the method is there to keep away
        self.assertNotIn(self.VIDEO_ASKED, log)
        self.assertNotIn("LARGE", log)
        self.assertEqual(self.status(log)[0], {"phase": OURS_PHASE, "owner": 3, "word": 6, "calls": 1, "calls_failed": 0, "pictures": 40,
                                                "hidden": 40, "told_height": 856}, log)

    def test_the_call_is_made_by_the_callers_rules_and_the_phone_program_is_never_left_waiting(self):
        log = self.taken()
        caller = self.said(log, "caller")
        self.assertEqual(caller[0], "the program has made a call: function 0 with the word 3 (the phone's page)")
        self.assertRegex(caller[1], r"^the program has fetched its answer \(the state was 4\) and made the state nought, \d+ ms after the phone program answered$")
        self.assertEqual(caller[2], "the program has set the phone program's event again: its event thread is let go")
        self.assertEqual(caller[-1], "the program made 2 calls")      # the take, and the giving back at the end
        server = self.said(log, "server 18 (DIPO)")
        self.assertEqual(server[-1], "served 2 calls, with 0 errors; the state of its queue is 0")
        self.assertNotIn("LPCError", log)
        self.assertNotIn("WIPED", log)

    def test_at_the_end_the_screen_is_given_back_and_everything_is_put_back(self):
        log = self.taken()
        own = self.own(log)
        last = [line for line in own if not line.startswith(("counted since", "a phone that was told the large size is still there"))]
        self.assertEqual(last[-3:], ["the screen is given back to the car",
                                     "the next phone is told 748 by 480 (134 by 86 mm); the six numbers written; the first record of the list written",
                                     "the keeper ends: everything is put back"], log)
        self.assertIn("counted since the keeper began: 2 calls made, 0 of them not answered as done; 0 presses handed to the face, 0 let go; the face "
                      "gave the notice of 0, and the car's library answered the last with 0", own, log)
        self.assertIn("phone-program: the owner word is made 0 (it was 3): the car takes the screen", log)
        self.assertIn("phone: is sent a change: the car takes the screen", log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})
        self.assertEqual(self.ends(log)["phone-program"][2], 0)      # the car's own phone page was asked for nought times

    def test_a_phone_that_was_told_the_cars_size_is_not_asked(self):
        self.car(session=4, owner=0, records=(CAR,))
        self.face(900, 4500)
        self.status_at(2800, "phase", "told_height", "calls")
        log = self.kept(3, 3000)
        self.assertIn("the phone that is there was told 748 by 480, not the large size: the screen is not asked for until it has been plugged in anew",
                      self.own(log), log)
        self.assertNotIn("the program has made a call", log)
        self.assertNotIn(self.PHONE_ASKED, log)
        self.assertEqual(self.writes(log), [], log)
        self.assertEqual(self.status(log)[0], {"phase": WAITING, "told_height": 480, "calls": 0}, log)

    def test_plugged_in_anew_it_is_told_the_large_size_and_asked(self):
        self.car(session=4, owner=0, records=(CAR,))
        self.face(900, 7000)
        self.unit.at(1500, "phone", "goes")
        self.unit.at(2300, "phone", "connects")
        log = self.kept(3, 5200)
        told = [line for line in self.said(log, "phone") if line.startswith("IS TOLD")]
        self.assertIn("IS TOLD 748 by 856", told[0], log)
        self.assertIn("waiting -> ours: the phone program took the word", self.own(log), log)
        self.assertNotIn(self.PAGE_ASKED, log)

    def test_without_the_large_view_nothing_is_asked(self):
        self.car()
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 3000)                                     # no face at all
        self.assertNotIn("the program has made a call", log)
        self.assertNotIn(self.PHONE_ASKED, log)
        self.car_writes = [w for w in self.writes(log) if w[0] in (self.OWNER, self.ASK, self.WORD_AT)]
        self.assertEqual(self.car_writes, [], log)

    def test_the_large_view_left_gives_the_screen_back(self):
        self.car()
        self.face(900, 3500)
        self.face(3500, 7000, large=False)                           # the same face lives on, in its tile
        self.unit.at(1200, "phone", "connects")
        self.status_at(5000, "phase", "owner")
        log = self.kept(3, 5200)
        own = self.own(log)
        self.assertIn("the screen is given back to the car", own, log)
        self.assertIn("ours -> idle: the large view is left", own, log)
        self.assertLess(own.index("ours -> idle: the large view is left"), len(own) - 3, log)   # long before the end
        self.assertEqual(self.status(log)[0], {"phase": IDLE, "owner": 0}, log)

    def test_a_face_that_is_gone_is_a_large_view_that_is_left(self):
        """The car ends the face (verified in test T-0016): its count stands still, and after two seconds the keeper takes the
        large view to be left."""
        self.car()
        self.face(900, 3000)                                         # and then nothing more is heard of it
        self.unit.at(1200, "phone", "connects")
        self.status_at(5800, "phase", "owner")
        log = self.kept(3, 6000)
        own = self.own(log)
        self.assertIn("ours -> idle: the large view is left", own, log)
        self.assertIn("the screen is given back to the car", own, log)
        self.assertEqual(self.status(log)[0], {"phase": IDLE, "owner": 0}, log)

    def test_the_phone_going_ends_it_and_the_next_one_is_asked_again(self):
        self.car()
        self.face(900, 9000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "phone", "goes")
        self.unit.at(4400, "phone", "connects")
        log = self.kept(3, 7400)
        own = self.own(log)
        self.assertIn("ours -> idle: no phone", own, log)
        self.assertEqual(sum(1 for line in own if line == "waiting -> ours: the phone program took the word"), 2, log)
        self.assertNotIn(self.PAGE_ASKED, log)
        self.assertNotIn("LARGE", log)

    def test_the_home_screens_new_word_takes_the_screen_for_the_car_and_the_keeper_asks_again_when_it_may(self):
        self.car()
        self.face(900, 8000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "home", "says", "2")                      # the car's media page says it is in front
        log = self.kept(3, 6400)
        own = self.own(log)
        self.assertIn("ours -> waiting: the car has taken the screen", own, log)
        self.assertIn("phone-program: the owner word is made 0 (it was 3): the car takes the screen", log)
        self.assertEqual(sum(1 for line in own if line.startswith("the phone is asked for its screen (try 1); the home screen's word is")), 2, log)
        self.assertIn("the phone is asked for its screen (try 1); the home screen's word is 2 again (2)", own, log)

    def test_a_phone_that_does_not_take_the_screen_is_asked_three_times_and_then_left(self):
        self.car(phone={"deaf": True})
        self.face(900, 9000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 7500)
        asked = [line for line in self.own(log) if line.startswith("the phone is asked for its screen")]
        self.assertGreaterEqual(len(asked), 1, log)
        self.assertLessEqual(self.ends(log)["phone"][1], 3, log)     # asked three times at most in this time


class NamedPlaces(Kept):
    """Rule 3: only named places, only over known values; one byte or one whole word at a time; and standing down is the way
    back made, and then nothing."""

    PP = support.PhoneProgram
    SIX, RECORD_AT = PP.NUMBERS + 0x60, PP.RECORD
    #: Every address the keeper may write in the made-up phone program as it is laid out here, with a phone that connects in
    #: this start (its record is the first new thing on the heap, its touch thread the second).
    FIRST_RECORD, TOUCH_THREAD = PP.HEAP[0], PP.HEAP[0] + 0x68

    def allowed(self) -> set[int]:
        pp = self.PP
        return ({0xC2ADC, 0xD0398, 0xD03B9, 0xD03BC, pp.SCREEN + 0x1C, self.SIX + 4, self.SIX + 12, self.FIRST_RECORD + 0x1C,
                 self.FIRST_RECORD + 0x24, pp.INPUT + 0x10, pp.INPUT + 0x18, pp.INPUT + 0x38, pp.INPUT + 0x40,
                 self.TOUCH_THREAD + 0xF4, self.TOUCH_THREAD + 0xFC})

    def test_every_write_of_a_whole_session_is_at_a_place_the_design_names(self):
        self.car()
        self.face(900, 6000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(6, 4400)
        writes = self.writes(log)
        self.assertGreater(len(writes), 8, log)
        self.assertEqual({hex(at) for at, _, _ in writes} - {hex(at) for at in self.allowed()}, set(), log)
        self.assertEqual({size for at, _, size in writes if at in (0xD03B9, 0xD03BC)}, {1})          # the two bytes as bytes
        self.assertEqual({size for at, _, size in writes if at not in (0xD03B9, 0xD03BC)}, {4})      # everything else one whole word

    def test_six_numbers_this_program_does_not_know_stand_it_down_before_anything_is_written(self):
        for numbers in ((748, 500, 134, 90, 8, 60), (748, 848, 134, 152, 8, 60), (800, 480, 134, 86, 8, 60), (748, 480, 134, 86, 8, 30)):
            with self.subTest(numbers=numbers):
                self.setUp()
                self.car(numbers=numbers)
                self.face(900, 4000)
                self.unit.at(1500, "phone", "connects")
                self.status_at(2800, "stood_down", "phase", "size_ours")
                log = self.kept(6, 3000)
                self.assertIn("the six numbers a phone is told (at %x) holds something this program does not know: it is left alone, and NOTHING MORE IS "
                              "WRITTEN by this start but the way back" % self.SIX, self.own(log), log)
                self.assertEqual(self.writes(log), [], log)
                self.assertNotIn("the program has made a call", log)
                self.assertEqual(self.status(log)[0], {"stood_down": 1, "phase": IDLE, "size_ours": 0}, log)
                self.assertIn("stood down: the way back is made now, and everything is put back", self.own(log), log)
                self.unit.close()

    def test_a_first_record_this_program_does_not_know_stands_it_down_with_the_six_numbers_unwritten(self):
        self.car(records=((748, 848, 134, 152, 8, 60),))             # what a plan line of version 0.7 leaves in the list
        log = self.kept(2, 1200)
        self.assertIn("the first record of what a phone is told (at %x) holds something this program does not know: it is left alone, and NOTHING "
                      "MORE IS WRITTEN by this start but the way back" % (self.RECORD_AT + 0x18), self.own(log), log)
        self.assertEqual(self.writes(log), [], log)                  # both places were looked at before either was written
        self.assertEqual(self.record(), None)

    def test_standing_down_in_the_middle_gives_the_screen_back_and_puts_back_what_was_written(self):
        """At stage 6 the areas for touches are made ours once the phone draws for the program. Here the unit refuses every
        write at them: after three in a row the keeper stands down, with the screen taken and the size told. (Until version
        0.8.2 an area that held other numbers than the one set this program knew made it stand down in the same way; such
        numbers are the car's own now: StageSix has the tests of that.)"""
        made = self.car(places=False)
        made.places(*[name for name in made.PLACES if not name.startswith(("area ", "thread "))])
        self.face(900, 7000)
        self.unit.at(1200, "phone", "connects")
        self.status_at(5400, "stood_down", "phase", "owner", "size_ours")   # (the giving back comes a second and a half after the take)
        log = self.keep(6, 5600)
        # Four writes are refused: the first, at the input object's area; then the touch thread's own copy, which the unit lets
        # be written, ends that row of one; and then three in a row at the input object's area, at three looks.
        self.assertEqual(log.count("VIOLATION"), 4, log)
        self.assertNotIn("HARM", log, log)
        self.assertIn(f"job: ended in state {DONE}", log, log)
        own = self.own(log)
        self.assertIn("the areas for touches are ours (-1, 2); the car had 10, 424, 748, 480 there", own, log)
        at = next(i for i, line in enumerate(own) if line.startswith("a write at %x was refused, the last of 3 in a row" % (self.PP.INPUT + 0x10)))
        self.assertTrue(own[at].endswith("NOTHING MORE IS WRITTEN by this start but the way back"), own[at])
        self.assertEqual(own[at + 1:at + 5], ["the screen is given back to the car",
                                              "the areas for touches are the car's own (1, 2): 10, 424, 748, 480",
                                              "the next phone is told 748 by 480 (134 by 86 mm); the six numbers written; the first record of the list written",
                                              "stood down: the way back is made now, and everything is put back"], log)
        self.assertEqual(self.status(log)[0], {"stood_down": 1, "phase": IDLE, "owner": 0, "size_ours": 0}, log)
        # After the way back: nothing. The guard is gone too, so the large pictures of this phone are the car's player's.
        after = log.index("stood down: the way back is made now")
        self.assertEqual(self.writes(log[after:]), [], log)
        self.assertNotIn("the program has made a call", log[after:])
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_a_write_that_is_refused_is_asked_for_three_times_and_no_more(self):
        self.car(places=False)                                       # the made-up unit expects no write, and refuses every one
        log = self.keep(2, 2500)
        self.assertEqual(log.count("VIOLATION"), 3, log)
        self.assertTrue(any(line.startswith("a write at %x was refused, the last of 3 in a row" % (self.SIX + 4)) for line in self.own(log)), log)
        self.assertEqual(self.writes(log), [])

    def test_places_that_cannot_be_read_are_looked_at_more_and_more_seldom(self):
        self.car()
        self.unit.plant(P, self.PP.CLIENT_AT, 0x47250100)            # the client's pointer leads into a library: not followed
        log = self.kept(3, 7200)
        own = self.own(log)
        self.assertIn("its places could not be read for two seconds: looked at again in 4 s", own, log)
        self.assertEqual(sum(1 for line in own if line.startswith("the phone program is 0d000001")), 2, log)   # opened twice in seven seconds
        self.assertEqual(self.writes(log), [])


class SharedMemory(Kept):
    """Rule 4: the ring and the queue are found in the phone program's memory before they are opened by name, and nothing of
    the car's is ever made by this program."""

    def test_without_a_ring_in_the_phone_programs_memory_no_ring_is_asked_for_and_no_screen(self):
        self.car(ring=False)
        self.face(900, 5000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 3600)
        self.assertNotIn("DIPOQUEUEMEM", log)
        self.assertNotIn("MADE", log)
        self.assertIn("the video ring is not guarded: the screen is not asked for", self.own(log), log)
        self.assertNotIn("the program has made a call", log)

    def test_a_piece_of_the_rings_size_without_its_mark_is_not_opened(self):
        self.car()
        self.unit.put("DIPOQUEUEMEM", 0, 0x11435613)
        log = self.kept(2, 1500)
        self.assertNotIn("the program opens the piece of shared memory DIPOQUEUEMEM", log)
        self.assertEqual(self.own(log, "ring"), [])
        self.assertNotIn("MADE", log)

    def test_a_table_without_the_phone_program_means_no_call(self):
        self.car()
        self.unit.put(self.phone.table, 0x288C + 4 * self.phone.row, 0x0E0F0001)     # that row is another program's
        self.face(900, 5000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 3600)
        self.assertTrue(any(line.startswith("the table of servers (0) or the phone program's queue of calls") for line in self.own(log)), log)
        self.assertNotIn("the program has made a call", log)
        self.assertNotIn("the program opens the piece of shared memory UI_FUNCDB_QUEUE", log)
        self.assertEqual([w for w in self.writes(log) if w[0] == support.PhoneProgram.SCREEN + 0x1C], [], log)

    def test_a_queue_whose_room_word_is_not_the_known_one_means_no_call(self):
        self.car()
        self.unit.put(self.phone.queue, 4, 0x10000)
        self.face(900, 5000)
        self.unit.at(1200, "phone", "connects")
        log = self.keep(3, 3600)
        self.assertNotIn("the program has made a call", log)
        self.assertNotIn("the program opens the piece of shared memory UI_FUNCDB_QUEUE", log)


class Calls(Kept):
    """Rule 5: a call only into a queue that is free and has stood still, under its lock; function nought; the phone program
    never left waiting; only a state of this program's own made nought."""

    OWNER, ASK = support.PhoneProgram.SCREEN + 0x1C, 0xD03B9

    def a_take(self, ms: int = 4600, stage: int = 3, **how) -> None:
        self.car(**how)
        self.face(900, ms + 2000)
        self.unit.at(1200, "phone", "connects")

    def test_a_call_that_an_earlier_life_left_standing_is_closed_first(self):
        """An entry of this program's shape that stands answered: an earlier life of the program ended before its last part, and
        the phone program has stood in its wait since, acting on nothing."""
        self.a_take(waits=True)
        self.unit.put(self.phone.queue, support.PhoneProgram.Q_STATE, 4)      # its answer stands; the number in the entry is nought
        log = self.kept(3, 4600)
        own = self.own(log)
        self.assertIn("a call of this program's from an earlier life stood in the queue: it is closed, and the phone program is let go", own, log)
        self.assertIn("waiting -> ours: the phone program took the word", own, log)       # and after it the take goes as always
        self.assertNotIn("sits in its wait", self.said(log, "server 18 (DIPO)")[-1], log)

    def test_a_queue_whose_lock_a_program_of_the_cars_holds_is_not_written_into(self):
        self.a_take()
        self.unit.holds(self.phone.lock, 2000, 2200)                 # from before the take would come, for two seconds
        log = self.kept(3, 6500)
        own = self.own(log)
        self.assertIn("the phone program's queue of calls was not free for half a second: no call was made (try 1)", own, log)
        busy = own.index("the phone program's queue of calls was not free for half a second: no call was made (try 1)")
        before = log[:log.index("no call was made (try 1)")]
        self.assertNotIn("the program has made a call", before)
        self.assertEqual([w for w in self.writes(before) if w[0] in (self.OWNER, self.ASK)], [], log)   # the check under the lock never ran
        self.assertIn("waiting -> ours: the phone program took the word", own[busy:], log)             # and when the lock was let go, the take

    def test_a_lock_that_a_dead_thread_left_is_taken_over(self):
        self.a_take()
        self.unit.holds(self.phone.lock, 1500, 300, dies=True)
        log = self.kept(3, 4600)
        self.assertIn("waiting -> ours: the phone program took the word", self.own(log), log)
        self.assertIn("has ended without letting go", log)

    def test_the_home_screen_calling_in_the_same_moment(self):
        """The home screen fills the same queue in three steps with the lock let go between them. At each moment of the keeper's
        call, the home screen says a word of its own: the car's own programs are never left standing, and the car's own phone
        page is never asked for."""
        for moment, word in (("lock", 2), ("called", 2), ("answered", 2), ("lock", 6), ("answered", 6)):
            with self.subTest(moment=moment, word=word):
                self.setUp()
                self.a_take(home={"gaps": (0, 50)})
                self.unit.when(moment, "home", "says", word)
                log = self.keep(3, 6500)
                self.assertNotIn("VIOLATION", log, log)
                self.assertNotIn("HARM", log, log)
                self.assertNotIn(self.PAGE_ASKED, log, log)
                self.assertNotIn("sits in its wait", self.said(log, "server 18 (DIPO)")[-1], log)
                self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0}, log)
                self.unit.close()

    def test_the_camera_coming_on_the_keepers_call_does_not_bring_the_cars_phone_page_up(self):
        for moment in ("called", "answered"):
            with self.subTest(moment=moment):
                self.setUp()
                self.a_take(home={"gaps": (0, 50)})
                self.unit.when(moment, "home", "says", 0)
                log = self.keep(3, 6500)
                self.assertNotIn("VIOLATION", log, log)
                self.assertNotIn(self.PAGE_ASKED, log, log)
                self.unit.close()


class TheRecord(Kept):
    """Rule 6 and rule 7: what does not heal by itself is on record, and whoever is left makes the way back from it."""

    PP = support.PhoneProgram
    SIX = PP.NUMBERS + 0x60

    def restored(self, **record) -> str:
        self.leave_record(**record)
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
        stick = self.unit.stick(plan="file \\SD\\PartNumber\\PartNumber3.bin\nrestore\n")
        (stick / "RIDGE" / "write.txt").write_text(WORD)
        code, log, out = self.unit.run("--job", "copy", "--wait-ms", "100")
        self.out = out
        self.assertNotIn("VIOLATION", log, log)
        return log

    def test_a_later_start_puts_back_what_an_earlier_life_left(self):
        self.car(numbers=OURS, records=(OURS,))                      # as a keeper that was ended from outside left them
        log = self.restored(size=1)
        own = self.own(log)
        self.assertIn("on record from before: the size 1, the areas for touches 0, a call open 0, the screen 0, a borrowing 0, for the phone "
                      "program 0d000001", own, log)
        self.assertIn("the next phone is told 748 by 480 (134 by 86 mm); the six numbers written; the first record of the list written", own, log)
        self.assertEqual(sorted(self.writes(log)), sorted([(self.SIX + 4, 480, 4), (self.SIX + 12, 86, 4), (self.PP.RECORD + 0x1C, 480, 4),
                                                            (self.PP.RECORD + 0x24, 86, 4)]), log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})
        self.assertNotIn("left-on-record", "\n".join(row[0] for row in self.rows()))

    def test_the_areas_for_touches_are_put_back_from_the_record(self):
        self.car(area=(10, 56, 748, 856))
        log = self.restored(areas=1)
        self.assertIn("the areas for touches are the car's own (2, 1): 10, 424, 748, 480", self.own(log), log)   # nothing noted: what the phone program begins with
        self.assertEqual(sorted(self.writes(log)), sorted([(self.PP.INPUT + 0x10, 424, 4), (self.PP.INPUT + 0x18, 480, 4)]), log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_the_areas_go_back_to_what_the_record_says_the_car_had_there(self):
        # An earlier life wrote the program's own area over 10, 414, 748, 480 (what the car had in test T-0019) and ended without
        # its way back. The record has the car's numbers, and those are what goes back, not the ones the phone program begins with.
        self.car(area=(10, 56, 748, 856), touch_thread=True)
        log = self.restored(areas=1, area_then=(10, 414, 748, 480), thread_then=(10, 414, 748, 480))
        self.assertIn("the areas for touches are the car's own (2, 2): 10, 414, 748, 480", self.own(log), log)
        self.assertEqual(sorted(self.writes(log)), sorted([(self.PP.INPUT + 0x10, 414, 4), (self.PP.INPUT + 0x18, 480, 4),
                                                            (self.PP.TOUCH + 0xF4, 414, 4), (self.PP.TOUCH + 0xFC, 480, 4)]), log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})
        self.assertEqual([self.record_whole()[name] for name in ("a0", "a1", "a2", "a3", "t0", "t1", "t2", "t3")], [0] * 8)

    def test_a_record_of_another_phone_program_is_dropped_and_nothing_is_written(self):
        self.car(numbers=OURS)
        log = self.restored(program=0x0D0000FF, size=1, areas=1)
        self.assertIn("that phone program is gone: what was changed in it went with it", self.own(log), log)
        self.assertEqual(self.writes(log), [])
        self.assertEqual(self.record_whole()["size"], 0)

    def test_a_later_start_puts_the_home_screens_word_back_where_an_earlier_life_left_the_phone_noted_for_a_borrowing(self):
        # A keeper at stage 7 was ended from outside while the camera showed: the phone program has "the phone" noted, the
        # screen is lent, and the home screen has said nothing since (the mark for touches is not set). The record names the
        # home screen's own word (the camera's, nought: on record as one), and the way back notes it again.
        self.car(numbers=OURS, records=(OURS,), session=4, owner=2, word=3, own_word=0, touches=0)
        log = self.restored(size=1, lent=1)
        own = self.own(log)
        self.assertIn("on record from before: the size 1, the areas for touches 0, a call open 0, the screen 0, a borrowing 1, for the phone "
                      "program 0d000001", own, log)
        self.assertIn("the home screen's own word 0 is noted again where this program's \"the phone\" stood for a borrowing", own, log)
        self.assertIn((0xC2ADC, 0, 4), self.writes(log), log)
        self.assertNotIn("the program has made a call", log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_a_borrowing_is_on_record_by_itself(self):
        # Nothing else on record: the record is not empty for that, and the line "restore" makes the way back.
        self.car(session=4, owner=2, word=3, own_word=0, touches=0)
        log = self.restored(lent=1)
        self.assertIn("on record from before: the size 0, the areas for touches 0, a call open 0, the screen 0, a borrowing 1, for the phone "
                      "program 0d000001", self.own(log), log)
        self.assertEqual(self.writes(log), [(0xC2ADC, 0, 4)], log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})
        self.assertNotIn("left-on-record", "\n".join(row[0] for row in self.rows()))

    def test_a_later_start_says_the_home_screens_word_again_when_it_was_taken_for_nothing_new_in_an_earlier_life(self):
        # The same, and the home screen has said "the phone" since: the mark for touches is set, and the screen is still lent.
        # The word is said again for it, as something new, and the phone program gives back what was borrowed.
        self.car(numbers=OURS, records=(OURS,), session=4, owner=2, word=3, own_word=0, touches=1)
        log = self.restored(size=1, lent=1)
        own = self.own(log)
        self.assertTrue(any(line.startswith("the home screen's \"the phone\" at the end of a borrowing is said again for it") for line in own), log)
        self.assertIn("phone-program: handles the word 3 (the phone's page): it has noted 0, the owner word is 2, the session word 4", log)
        self.assertIn("phone-program: the owner word is made 0 (it was 2)", log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_a_borrowing_on_record_is_dropped_where_another_word_stands_noted(self):
        # The home screen has said something new since (the phone program notes every such word itself): nothing of this
        # program's stands there, and nothing is written.
        self.car(numbers=OURS, records=(OURS,), session=4, owner=0, word=6)
        log = self.restored(size=1, lent=1)
        self.assertEqual([w for w in self.writes(log) if w[0] == 0xC2ADC], [], log)
        self.assertNotIn("the program has made a call", log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_what_holds_the_cars_own_numbers_already_is_not_written(self):
        self.car()
        log = self.restored(size=1, areas=1)
        self.assertEqual(self.writes(log), [])
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_a_record_that_does_not_hold_its_own_checksum_is_no_record(self):
        self.car(numbers=OURS)
        self.unit.file(self.RECORD, b"ridge phone 4\nturn 1\nprogram d000001\nsize 1\nareas 0\ncall 0\nscreen 0\ntold 0\nlent 0\na0 0\na1 0\na2 0\na3 0\nt0 0\nt1 0\nt2 0\nt3 0\nsum 12345678\n")
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
        stick = self.unit.stick(plan="file \\SD\\PartNumber\\PartNumber3.bin\nrestore\n")
        (stick / "RIDGE" / "write.txt").write_text(WORD)
        code, log, out = self.unit.run("--job", "copy", "--wait-ms", "100")
        self.assertEqual(self.writes(log), [])
        self.assertEqual(self.own(log), [])

    def test_a_record_of_a_form_before_this_version_is_no_record(self):
        # The record of versions 0.8.0 and 0.8.1 had no place for what the car had in the areas for touches, and that of
        # version 0.8.2 none for a borrowing. Every version has its own folder in the unit, so such a file cannot lie in this
        # one's; if one did, whole as it is, it is no record: a way back that took from it what it does not hold would have
        # nothing to take.
        for text in ("ridge phone 2\nturn 1\nprogram d000001\nsize 1\nareas 1\ncall 0\nscreen 0\ntold 0\n",
                     "ridge phone 3\nturn 1\nprogram d000001\nsize 1\nareas 1\ncall 0\nscreen 0\ntold 0\na0 a\na1 1a8\na2 2ec\na3 1e0\n"
                     "t0 a\nt1 1a8\nt2 2ec\nt3 1e0\n"):
            with self.subTest(form=text[:13]):
                self.setUp()
                self.car(numbers=OURS, area=(10, 56, 748, 856))
                self.unit.file(self.RECORD, (text + f"sum {zlib.crc32(text.encode('ascii')):x}\n").encode("ascii"))
                self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
                stick = self.unit.stick(plan="file \\SD\\PartNumber\\PartNumber3.bin\nrestore\n")
                (stick / "RIDGE" / "write.txt").write_text(WORD)
                code, log, out = self.unit.run("--job", "copy", "--wait-ms", "100")
                self.assertEqual(self.writes(log), [])
                self.assertEqual(self.own(log), [])
                self.unit.close()

    def test_the_screen_is_given_back_from_the_record_only_when_the_phone_has_it_for_this_program(self):
        # The phone has the screen and the home screen's last word is "other": that is how this program leaves it.
        self.car(numbers=OURS, records=(OURS,), session=4, owner=3, word=6)
        log = self.restored(size=1, screen=1)
        self.assertIn("the screen is given back to the car", self.own(log), log)
        self.assertIn("phone-program: the owner word is made 0 (it was 3): the car takes the screen", log)

    def test_the_cars_own_phone_page_is_left_alone_by_the_way_back(self):
        # The phone has the screen and the home screen's last word is "the phone": the car's own page is in front.
        self.car(numbers=OURS, records=(OURS,), session=4, owner=3, word=3)
        log = self.restored(size=1)
        self.assertNotIn("the program has made a call", log)
        self.assertNotIn("the screen is given back", "\n".join(self.own(log)))
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})


class OneAtATime(Kept):
    """Rule 8."""

    def test_a_keeper_that_does_not_get_the_lock_ends_at_once_and_writes_nothing(self):
        self.car()
        self.hand(100, "open", "lock", "RIDGE_KEEPER_1")
        self.hand(100, "take", "RIDGE_KEEPER_1", 100)                # another copy of the program has it,
        self.hand(110, "sleep", 4000)                                # and lives on: a lock that a dead thread left would be taken over
        log = self.keep(3, 1200)
        self.assertNotIn("VIOLATION", log, log)
        self.assertIn("another copy of this program keeps the phone picture already: this one does not, and ends", self.own(log), log)
        self.assertEqual(self.writes(log), [])
        self.assertTrue(any(row[0] == "failed" and row[-1].startswith("keep 3") for row in self.rows()), self.rows())


class StageSix(Kept):
    """Stage 6: while the phone draws for the program, the areas for touches are the large view's, and a press in the picture
    is handed on through the car's own library for it."""

    PP = support.PhoneProgram

    def drawing(self, ms: int, stage: int = 6, library: str | None = "touch-library", after: str = "keep off\n", **car) -> str:
        self.car(**car)
        if library:
            self.unit.line(library)
        self.face(900, ms + 2000)
        self.unit.at(1200, "phone", "connects")
        return self.kept(stage, ms, after=after)

    def touches(self, log: str) -> list[str]:
        return re.findall(r"stand-in: phone: is sent a touch (.+?)\r?\n", log)

    def test_the_areas_are_ours_while_the_phone_draws_for_the_program_and_the_cars_own_after(self):
        log = self.drawing(4200)
        own = self.own(log)
        self.assertIn("the areas for touches are ours (2, 2); the car had 10, 424, 748, 480 there", own, log)
        self.assertIn("the areas for touches are the car's own (2, 2): 10, 424, 748, 480", own, log)
        self.assertLess(own.index("waiting -> ours: the phone program took the word"),
                        own.index("the areas for touches are ours (2, 2); the car had 10, 424, 748, 480 there"))
        area = [(at, value) for at, value, _ in self.writes(log) if at in (self.PP.INPUT + 0x10, self.PP.INPUT + 0x18)]
        self.assertEqual(area, [(self.PP.INPUT + 0x10, 56), (self.PP.INPUT + 0x18, 856), (self.PP.INPUT + 0x10, 424), (self.PP.INPUT + 0x18, 480)], log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_the_cars_own_area_is_whatever_its_home_screen_told_and_goes_back_as_it_was(self):
        """Test T-0019: the car's area for touches was 10, 414, 748, 480, where every copy before had held 10, 424, 748, 480.
        Version 0.8.1 knew the second alone, took the first for something it did not know, and stood down at its first take:
        the picture was gone for the session. Whatever stands there and can be an area of the screen is the car's own; it is
        noted before the program's own is written, and it is what goes back."""
        self.status_at(3900, "phase", "stood_down")
        log = self.drawing(4200, area=(10, 414, 748, 480))
        own = self.own(log)
        self.assertIn("the areas for touches are ours (2, 2); the car had 10, 414, 748, 480 there", own, log)
        self.assertIn("the areas for touches are the car's own (2, 2): 10, 414, 748, 480", own, log)
        self.assertFalse(any("NOTHING MORE IS WRITTEN" in line for line in own), log)
        self.assertEqual(self.status(log)[0], {"phase": 3, "stood_down": 0}, log)       # the phone draws for the program
        area = [(at, value) for at, value, _ in self.writes(log) if at in (self.PP.INPUT + 0x10, self.PP.INPUT + 0x18)]
        self.assertEqual(area, [(self.PP.INPUT + 0x10, 56), (self.PP.INPUT + 0x18, 856), (self.PP.INPUT + 0x10, 414), (self.PP.INPUT + 0x18, 480)], log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})
        self.assertEqual([self.record_whole()[name] for name in ("a0", "a1", "a2", "a3", "t0", "t1", "t2", "t3")], [0] * 8)

    def test_an_area_the_home_screen_tells_anew_is_noted_and_is_the_one_that_goes_back(self):
        # While the phone draws for the program the home screen tells the phone program where its video panel lies, once more
        # and with another top. The keeper notes that as the car's own, writes the program's own again, and at the end puts back
        # what the car said last. The touch thread's own copy, which the home screen did not touch, gets back what it held.
        self.unit.at(3600, "home", "area", 10, 404, 748, 480)
        log = self.drawing(5200, area=(10, 414, 748, 480))
        own = self.own(log)
        self.assertIn("the areas for touches are ours (2, 2); the car had 10, 414, 748, 480 there", own, log)
        self.assertIn("the areas for touches are ours (2, 1); the car had 10, 404, 748, 480 there", own, log)
        self.assertIn("the areas for touches are the car's own (2, 2): 10, 404, 748, 480", own, log)
        self.assertFalse(any("NOTHING MORE IS WRITTEN" in line for line in own), log)
        tops = [value for at, value, _ in self.writes(log) if at == self.PP.INPUT + 0x10]
        self.assertEqual(tops, [56, 56, 404], log)                   # the program's own, its own again over the car's new one, the car's new one back
        thread = int(re.search(r"phone-program: makes its touch thread at ([0-9a-f]+),", log).group(1), 16)
        others = [(at - thread, value) for at, value, _ in self.writes(log) if thread + 0xF0 <= at <= thread + 0xFC]
        self.assertEqual(others, [(0xF4, 56), (0xFC, 856), (0xF4, 414), (0xFC, 480)], log)   # the thread's own copy: ours, and back to what it held
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_the_same_area_told_again_is_written_over_again_and_nothing_new_is_noted(self):
        # The home screen tells the phone program the area it told before, while the phone draws for the program: the place
        # holds the noted numbers once more. Nothing is new to note; the program's own area is written again, and at the end the
        # same numbers go back. (The rule trial of version 0.8.2 found this course without a test.)
        self.unit.at(3600, "home", "area", 10, 414, 748, 480)
        log = self.drawing(5200, area=(10, 414, 748, 480))
        own = self.own(log)
        self.assertEqual([line for line in own if line.startswith("the areas for touches are ours")],
                         ["the areas for touches are ours (2, 2); the car had 10, 414, 748, 480 there",
                          "the areas for touches are ours (2, 1); the car had 10, 414, 748, 480 there"], log)
        self.assertFalse(any("NOTHING MORE IS WRITTEN" in line or "can be no area" in line for line in own), log)
        tops = [value for at, value, _ in self.writes(log) if at == self.PP.INPUT + 0x10]
        self.assertEqual(tops, [56, 56, 414], log)                   # the program's own, its own again over the same numbers, and those back
        self.assertIn("the areas for touches are the car's own (2, 2): 10, 414, 748, 480", own, log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_numbers_that_can_be_no_area_are_left_alone_and_the_picture_stays_without_touches(self):
        # Four numbers that reach beyond the screen stand where the area for touches should: nothing is written there, no press is
        # handed on, and the keeper does not stand down for it: the phone goes on drawing for the program.
        self.unit.at(3600, "finger", 1, "down", 100, 500, "stamp", 5000)
        self.presses(3620, 1)
        self.status_at(3900, "phase", "stood_down")
        log = self.drawing(5000, area=(10, 424, 748, 4800))
        own = self.own(log)
        self.assertIn(f"an area for touches (at {self.PP.INPUT + 0xC:x}) holds 10, 424, 748, 4800, which can be no area of this screen: the areas are left "
                      "alone, and no press is handed on while it stands so", own, log)
        self.assertEqual(len([line for line in own if "which can be no area of this screen" in line]), 1, log)     # said once
        self.assertFalse(any("NOTHING MORE IS WRITTEN" in line for line in own), log)
        self.assertFalse(any("the areas for touches are" in line for line in own), log)
        self.assertEqual(self.status(log)[0], {"phase": 3, "stood_down": 0}, log)
        thread = int(re.search(r"phone-program: makes its touch thread at ([0-9a-f]+),", log).group(1), 16)
        self.assertEqual([w for w in self.writes(log) if self.PP.INPUT + 0xC <= w[0] <= self.PP.INPUT + 0x18 or thread + 0xF0 <= w[0] <= thread + 0xFC], [], log)
        self.assertTrue(any("0 presses handed to the face, 0 let go" in line for line in own), log)
        self.assertIn("waiting -> ours: the phone program took the word", own, log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_a_press_made_while_no_press_is_handed_on_is_not_handed_on_later_as_if_it_were_new(self):
        """The ninth reading's first doubt (9-U1), mended in version 0.8.3. The areas are the program's own; then the input
        object's area holds numbers that can be no area, for two seconds, and in that time the driver presses in the picture
        and lifts the finger. When the place holds an area again and presses are handed on once more, that press is old:
        handed on, it would have the phone act on a tap made seconds before, at whatever lies under that point now."""
        self.unit.at(3400, "home", "area", 10, 424, 748, 4800)
        self.unit.at(3700, "finger", 1, "down", 300, 200, "stamp", 6000)
        self.presses(3900, 1)
        self.unit.at(4000, "finger", 1, "up", 300, 200, "stamp", 6050)
        self.unit.at(5600, "home", "area", 10, 414, 748, 480)
        log = self.drawing(7400, area=(10, 414, 748, 480))
        own = self.own(log)
        self.assertEqual(len([line for line in own if "which can be no area of this screen" in line]), 1, log)
        self.assertEqual([line for line in own if line.startswith("the areas for touches are ours")],
                         ["the areas for touches are ours (2, 2); the car had 10, 414, 748, 480 there",
                          "the areas for touches are ours (2, 1); the car had 10, 414, 748, 480 there"], log)   # ours again after the second telling
        self.assertFalse(any(line.startswith("a press is handed to the face") for line in own), log)
        self.assertEqual(self.touches(log), [], log)
        self.assertTrue(any("0 presses handed to the face" in line for line in own), log)

    def test_an_area_smaller_than_a_panel_for_a_phones_picture_can_be_is_no_area(self):
        # The ninth reading, 9-N2: four small numbers inside the screen are no evidence that the place is an area for touches.
        log = self.drawing(4200, area=(10, 424, 748, 50))
        own = self.own(log)
        self.assertEqual(len([line for line in own if "holds 10, 424, 748, 50, which can be no area of this screen" in line]), 1, log)
        self.assertFalse(any("the areas for touches are" in line for line in own), log)
        self.assertFalse(any("NOTHING MORE IS WRITTEN" in line for line in own), log)

    def test_the_log_says_when_the_touch_thread_is_there_and_what_both_places_hold(self):
        # The ninth reading, 9-N4: a visit is read from the log, and the lines of the areas named the input object's numbers only.
        self.unit.at(3600, "home", "area", 10, 404, 748, 480)
        log = self.drawing(5200, area=(10, 414, 748, 480))
        own = [line.strip() for line in self.own(log)]
        thread = int(re.search(r"phone-program: makes its touch thread at ([0-9a-f]+),", log).group(1), 16)
        self.assertIn(f"the phone program has a touch thread (at {thread:x}); its own area for touches holds 10, 414, 748, 480, the input object's "
                      "10, 414, 748, 480", own, log)
        # At the end the input object gets back what the home screen told last, and the thread's own copy what it began with.
        at = own.index("the areas for touches are the car's own (2, 2): 10, 404, 748, 480")
        self.assertEqual(own[at + 1], "and the touch thread's own copy: 10, 414, 748, 480", log)

    def test_below_stage_six_the_areas_are_never_written(self):
        log = self.drawing(4200, stage=5)
        self.assertEqual([w for w in self.writes(log) if w[0] in (self.PP.INPUT + 0x10, self.PP.INPUT + 0x18)], [], log)

    def test_the_keeper_finds_the_press_and_hands_its_finger_and_time_to_the_face(self):
        self.unit.at(3600, "finger", 1, "down", 100, 500, "stamp", 5000)       # in the lower part, where the car's own view lies too
        self.presses(3620, 1)
        self.unit.at(3700, "finger", 1, "up", 100, 500, "stamp", 5050)
        self.status_at(3900, M_NOTICE_COUNT, M_NOTICE_FINGER, M_NOTICE_TIME)
        self.unit.at(4400, "finger", 1, "down", 300, 200, "stamp", 6000)       # in the upper part: only the large view reaches there
        self.presses(4420, 2)
        self.status_at(4700, M_NOTICE_COUNT, M_NOTICE_FINGER, M_NOTICE_TIME)
        log = self.drawing(5600)
        own = self.own(log)
        self.assertIn("a press is handed to the face: finger 1, kept with the time 5000", own, log)
        self.assertIn("a press is handed to the face: finger 1, kept with the time 6000", own, log)
        first, second = self.status(log)
        self.assertEqual(list(first.values()), [1, 1, 5000], log)
        self.assertEqual(list(second.values()), [2, 1, 6000], log)
        self.assertTrue(any("2 presses handed to the face, 0 let go; the face gave the notice of 0" in line for line in own), log)

    def test_the_keeper_itself_never_asks_the_cars_touch_library(self):
        """The notice is a call into a library of the car's: a fault in it ends the program it is given from. The keeper is the
        one that makes the way back, so it is the face that gives the notice (src/touch.c)."""
        self.unit.at(3600, "finger", 1, "down", 100, 500, "stamp", 5000)
        self.presses(3620, 1)
        log = self.drawing(5000)
        self.assertEqual(self.own(log, "touch"), [], log)             # nothing of touch.c ran in this program
        self.assertNotIn("stand-in: touch-library:", log.replace("stand-in: touch-library: its one object was made 0 times", ""))
        self.assertEqual(self.touches(log), [], log)                  # so nothing reached the phone: there was no face to give the notice

    def test_the_finger_and_time_the_keeper_found_are_the_ones_that_make_the_phone_program_pass_the_touch_on(self):
        """The face's part, played by a hand: the notice with the finger and the time the keeper found. The made-up phone program
        then passes its kept touch on, at the place on the panel less the large view's left and top."""
        self.unit.at(3600, "finger", 1, "down", 300, 200, "stamp", 6000)       # in the upper part of the picture
        self.presses(3620, 1)
        self.status_at(3800, M_NOTICE_COUNT, M_NOTICE_FINGER, M_NOTICE_TIME)
        self.hand(3850, "ipi", "make", which=2)
        self.hand(3860, "ipi", "notice", 1, 6000, which=2)
        self.unit.at(4000, "finger", 1, "up", 300, 200, "stamp", 6050)
        log = self.drawing(5200)
        self.assertEqual(list(self.status(log)[0].values()), [1, 1, 6000], log)
        touches = self.touches(log)
        self.assertIn("for the notice: down at 290,144", touches, log)
        self.assertIn("by the touch thread itself: up at 290,144", touches, log)

    def test_a_press_the_phone_program_kept_no_touch_for_is_let_go(self):
        self.presses(3620, 1)                                                    # the face tells of a press; the panel had none
        log = self.drawing(5800)
        self.assertEqual(self.touches(log), [])
        self.assertTrue(any("0 presses handed to the face, 1 let go" in line for line in self.own(log)), log)


class TheCamera(Kept):
    """The car borrows the screen (the camera, a call's own view): the phone program does that on the home screen's word and ends
    it on the home screen's next. Up to stage 6 the keeper writes nothing for it: it waits, and asks again when the car is done.
    From stage 7 the borrowing is looked after, so that its end does not bring the car's own phone page up (the design's section
    26; test T-0020)."""

    def a_camera(self, stage: int) -> str:
        self.car(count=120)
        self.face(900, 10000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "home", "says", 0)                        # the camera comes
        self.unit.at(5200, "home", "says", 6)                        # and goes
        return self.kept(stage, 8000)

    def test_the_camera_takes_the_screen_and_the_keeper_asks_again_when_it_is_gone(self):
        for stage in (3, 6):
            with self.subTest(stage=stage):
                self.setUp()
                log = self.a_camera(stage)
                own = self.own(log)
                self.assertIn("ours -> lent: the car has borrowed the screen", own, log)
                self.assertIn("phone-program: the owner word is made 2 (it was 3): the car borrows the screen, never to be asked for it back", log)
                self.assertIn("lent -> waiting: the car is done with the screen", own, log)
                self.assertEqual(sum(1 for line in own if line == "waiting -> ours: the phone program took the word"), 2, log)
                self.assertNotIn(self.PAGE_ASKED, log)
                # Nothing is written while the car has the screen: the last write before the camera's end is from before the camera came.
                came, went = log.index("stand-in: home: says 0"), log.index("stand-in: home: says 6")
                self.assertEqual([w for w in self.writes(log[came:went]) if w[0] in (0xC2ADC, support.PhoneProgram.INPUT + 0x38)], [], log)
                self.unit.close()

    def test_the_end_of_the_keeper_while_the_camera_is_up_leaves_the_home_screens_word_its_own(self):
        self.car(count=120)
        self.face(900, 8000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "home", "says", 0)
        self.hand(5200, "read", P, 0xC2ADC, which=4)                 # what the phone program has noted of the home screen, after the keeper
        log = self.kept(6, 3800, after="keep off\npause 14\n")
        self.assertIn("read d000001 c2adc: 1, 0", "\n".join(self.tried(log, 4)), log)      # the camera's own word, as the home screen said it
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    # ---- from stage 7: the borrowing is looked after ----

    TOLD = 'while the car has borrowed the screen, the phone program is told that it noted "the phone" last'
    OTHER_SAID = 'the home screen said "the phone" at the end of a borrowing, and the phone program took it for nothing new: "other" is said, ' \
                 "the car has the screen, and the phone is asked again"
    WORD_BACK = "the home screen's own word %u is noted again where this program's \"the phone\" stood for a borrowing"
    SAID_AGAIN = "the home screen's \"the phone\" at the end of a borrowing is said again for it"
    NOTHING_NEW = "phone-program: the word is the one it has noted: its screen object is not asked, and nothing is noted"
    TAKEN = "waiting -> ours: the phone program took the word"

    def a_camera_that_ends_on_the_phones_word(self, stage: int, ms: int = 9000, left: int | None = None, **how) -> str:
        """As the car made it in test T-0020, three times of three: when the camera goes, the home screen's word is "the phone",
        though the program's view is what is in front. left: when the program's large view is left (never, if not given)."""
        self.car(count=160)
        if left is None:
            self.face(900, ms + 3000)
        else:
            self.face(900, left)
            self.face(left, ms + 3000, large=False)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "home", "says", 0)                        # the camera comes
        self.unit.at(5200, "home", "says", 3)                        # and goes: "the phone"
        return self.kept(stage, ms, **how)

    def test_up_to_stage_6_the_phones_word_at_the_cameras_end_brings_the_cars_own_phone_page_up(self):
        # What the car did in T-0020, in the made-up car: nothing is written during the borrowing; the phone program takes the
        # word for something new and gives back what was borrowed; the phone reports that it has the screen; the report finds
        # the car the owner; and the home screen is asked for the car's own phone page, which ends the program's view.
        log = self.a_camera_that_ends_on_the_phones_word(6)
        self.assertIn("phone-program: the owner word is made 0 (it was 2): the car gives back what it borrowed", log)
        self.assertIn(self.PAGE_ASKED, log)
        self.assertEqual(self.own(log).count(self.TAKEN), 1, log)                       # and the keeper does not take under "the phone"
        self.assertFalse(any(line.startswith(self.TOLD) for line in self.own(log)), log)

    def test_at_stage_7_the_phones_word_at_the_cameras_end_is_nothing_new_and_the_phone_is_asked_again(self):
        # While the run lasts, a hand of the test's own looks at the keeper's record: it has to hold the borrowing (the
        # camera's word, nought, on record as one) for as long as the program's "the phone" stands noted (rule 6).
        on_record, over = [], threading.Event()

        def watch():
            while not over.is_set() and not on_record:
                for name in self.RECORDS:
                    try:
                        if b"\nlent 1\n" in self.unit.real(name).read_bytes():
                            on_record.append(name)
                    except OSError:
                        pass
                time.sleep(0.01)

        watcher = threading.Thread(target=watch)
        watcher.start()
        try:
            log = self.a_camera_that_ends_on_the_phones_word(7)
        finally:
            over.set()
            watcher.join()
        self.assertTrue(on_record, log)
        own = self.own(log)
        self.assertNotIn(self.PAGE_ASKED, log)
        self.assertIn("ours -> lent: the car has borrowed the screen", own, log)
        self.assertEqual(sum(1 for line in own if line.startswith(self.TOLD)), 1, log)
        self.assertIn(self.NOTHING_NEW, log)                                            # the home screen's "the phone"
        self.assertIn(self.OTHER_SAID, own, log)
        self.assertIn("phone-program: the owner word is made 0 (it was 2): the car takes the screen", log)
        self.assertNotIn("the car gives back what it borrowed", log)
        self.assertIn("lent -> waiting: the car is done with the screen", own, log)
        self.assertEqual(own.count(self.TAKEN), 2, log)                                 # before the camera, and after it
        # While the screen was lent, one word was written where the phone program notes the home screen's: "the phone".
        came, went = log.index("stand-in: home: says 0"), log.index("stand-in: home: says 3")
        self.assertEqual([w for w in self.writes(log[came:went]) if w[0] == 0xC2ADC], [(0xC2ADC, 3, 4)], log)
        # The take that follows is made no sooner than a second and a half after the car has the screen.
        said = [(float(at), text.rstrip()) for at, text in re.findall(r"(?m)^\s*(\d+\.\d+)\s+phone: (.*)$", log)]
        other_at = next(at for at, text in said if text == self.OTHER_SAID)
        self.assertGreaterEqual(max(at for at, text in said if text == self.TAKEN) - other_at, 1.4, log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})   # and nothing is left on record at the end

    def the_chooser_of_the_drive_modes(self, stage: int, left: int | None = None) -> str:
        """As the car made it in test T-0021, on its first drive: after a camera at stage 7 the home screen's own last word is
        "the phone", and it says that word again when something of its own that lay over the screen goes away (the chooser of
        the drive modes), with the program's view in front and the phone drawing for it."""
        self.car(count=260)
        if left is None:
            self.face(900, 16000)
        else:
            self.face(900, left)
            self.face(left, 16000, large=False)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "home", "says", 0)                        # the camera comes
        self.unit.at(5200, "home", "says", 3)                        # and goes: "the phone"
        self.unit.at(9000, "home", "says", 3)                        # the chooser closes: "the phone" once more
        return self.kept(stage, 15000)

    NOT_THE_PAGE = 'the home screen said "the phone" and this program\'s large view has stood for 3 s since: that is not the car\'s own phone page'

    def test_at_stage_7_the_phones_word_said_again_while_the_view_stands_is_not_taken_for_the_cars_own_page(self):
        """From version 0.10 (the cure of 2026-12-29; the owner's film of test T-0021: the picture was gone after the chooser of
        the drive modes, with the phone still drawing). Until then the keeper took that word for the car's own phone page, let
        the screen go, and never asked again under it. The car's own page and this program's large view are never in front
        together: after three seconds with the view standing, the word before it is noted again, and nothing else is done."""
        log = self.the_chooser_of_the_drive_modes(7)
        own = self.own(log)
        again = log.index("stand-in: home: says 3", log.index("stand-in: home: says 3") + 10)
        after = [line for line in self.own(log[again:])]
        self.assertTrue(any(line.startswith(self.NOT_THE_PAGE) for line in after), log)
        self.assertNotIn("ours -> idle: the home screen says the car's own phone page is in front: the screen is the car's", own, log)
        self.assertFalse([line for line in after if line.startswith("ours ->")], log)          # the phone goes on drawing for the program
        self.assertNotIn(self.PAGE_ASKED, log)
        # One word is written for it, where the phone program notes the home screen's word, over exactly "the phone".
        said = log.index("phone: " + self.NOT_THE_PAGE)
        self.assertEqual([w for w in self.writes(log[again:said + 400]) if w[0] == 0xC2ADC], [(0xC2ADC, 6, 4)], log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})       # and nothing is left on record at the end

    def test_at_stage_7_that_word_with_the_view_left_is_the_cars_own_page_as_before(self):
        """The driver has left the program's large view: the home screen's "the phone" is then what it says, and nothing is noted
        over it."""
        log = self.the_chooser_of_the_drive_modes(7, left=8000)
        self.assertFalse(any(line.startswith(self.NOT_THE_PAGE) for line in self.own(log)), log)

    def test_up_to_stage_6_that_word_is_taken_as_it_was(self):
        """Below stage 7 nothing is noted over the home screen's word: "the phone", said while the phone draws for the program
        and its large view stands, is the car's own phone page, and the screen is the car's from there."""
        self.car(count=200)
        self.face(900, 12000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(5000, "home", "says", 3)
        log = self.kept(6, 10000)
        own = self.own(log)
        self.assertIn("ours -> idle: the home screen says the car's own phone page is in front: the screen is the car's", own, log)
        self.assertFalse(any(line.startswith(self.NOT_THE_PAGE) for line in own), log)

    def test_at_stage_7_a_camera_that_ends_on_another_word_is_ended_by_that_word_as_before(self):
        # The home screen says "other" when the camera goes. The phone program has "the phone" noted (this program's), so the
        # word is something new to it, as it would have been without this program: the car takes the screen. Nothing of this
        # program's stands afterwards, and the keeper asks again.
        self.car(count=160)
        self.face(900, 12000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "home", "says", 0)
        self.unit.at(5200, "home", "says", 6)
        log = self.kept(7, 9000)
        own = self.own(log)
        self.assertNotIn(self.PAGE_ASKED, log)
        self.assertEqual(sum(1 for line in own if line.startswith(self.TOLD)), 1, log)
        self.assertIn("phone-program: handles the word 6 (other): it has noted 3, the owner word is 2, the session word 4", log)
        self.assertNotIn(self.OTHER_SAID, own, log)
        self.assertNotIn(self.NOTHING_NEW, log)
        self.assertEqual(own.count(self.TAKEN), 2, log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_at_stage_7_the_end_of_the_keeper_while_the_camera_is_up_leaves_the_home_screens_word_its_own(self):
        self.car(count=120)
        self.face(900, 9000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "home", "says", 0)
        self.hand(6200, "read", P, 0xC2ADC, which=4)                 # what the phone program has noted of the home screen, after the keeper
        log = self.kept(7, 4400, after="keep off\npause 20\n")
        own = self.own(log)
        self.assertEqual(sum(1 for line in own if line.startswith(self.TOLD)), 1, log)
        self.assertIn(self.WORD_BACK % 0, own, log)
        self.assertIn("read d000001 c2adc: 1, 0", "\n".join(self.tried(log, 4)), log)      # the camera's own word, as the home screen said it
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_at_stage_7_a_view_left_while_the_camera_is_up_has_the_home_screens_word_put_back_and_the_car_ends_the_borrowing(self):
        # The program's large view is left while the camera shows. The home screen's own word goes back at once; its "the phone"
        # afterwards is something new to the phone program, which does with it what it would have done without this program:
        # it gives back what was borrowed, and the car's own phone page is asked for.
        log = self.a_camera_that_ends_on_the_phones_word(7, ms=7500, left=4400)
        own = self.own(log)
        self.assertIn("lent -> idle: the large view is left", own, log)
        self.assertIn(self.WORD_BACK % 0, own, log)
        self.assertLess(log.index(self.WORD_BACK % 0), log.index("stand-in: home: says 3"), log)
        self.assertIn("phone-program: handles the word 3 (the phone's page): it has noted 0, the owner word is 2, the session word 4", log)
        self.assertIn("phone-program: the owner word is made 0 (it was 2): the car gives back what it borrowed", log)
        self.assertNotIn(self.OTHER_SAID, own, log)
        self.assertEqual(own.count(self.TAKEN), 1, log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_at_stage_7_a_view_left_right_after_the_phones_word_has_that_word_said_again_for_the_home_screen(self):
        # The home screen's "the phone" has been taken for nothing new, and before the keeper says "other" the program's view
        # is left (the car's own phone page came in front by another way). Then the word is the car's page's own: this program's
        # "the phone" is taken off, and the word is said again, as something new, so that the phone program gives back what was
        # borrowed and the page gets its picture.
        log = self.a_camera_that_ends_on_the_phones_word(7, ms=7500, left=5350)
        own = self.own(log)
        self.assertIn(self.NOTHING_NEW, log)
        self.assertTrue(any(line.startswith(self.SAID_AGAIN) for line in own), log)
        self.assertNotIn(self.OTHER_SAID, own, log)
        self.assertIn("phone-program: handles the word 3 (the phone's page): it has noted 0, the owner word is 2, the session word 4", log)
        self.assertIn("phone-program: the owner word is made 0 (it was 2): the car gives back what it borrowed", log)
        self.assertEqual(own.count(self.TAKEN), 1, log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_at_stage_7_a_second_word_for_a_borrowing_has_the_phone_noted_over_it_as_well(self):
        # A call's own view comes while the camera shows: the home screen says a second word on which the car borrows. That
        # word is something new to the phone program and is noted; the keeper notes "the phone" over it again.
        self.car(count=160)
        self.face(900, 13000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "home", "says", 0)
        self.unit.at(4400, "home", "says", 1)
        self.unit.at(5600, "home", "says", 3)
        log = self.kept(7, 9500)
        own = self.own(log)
        told = [line for line in own if line.startswith(self.TOLD)]
        self.assertEqual(len(told), 2, log)
        self.assertIn("the home screen's word was 0", told[0])
        self.assertIn("the home screen's word was 1", told[1])
        self.assertNotIn(self.PAGE_ASKED, log)
        self.assertIn(self.OTHER_SAID, own, log)
        self.assertEqual(own.count(self.TAKEN), 2, log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_at_stage_7_the_phone_going_while_the_camera_is_up_leaves_the_home_screens_word_its_own(self):
        self.car(count=120)
        self.face(900, 9000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "home", "says", 0)
        self.unit.at(4400, "phone", "goes")
        self.hand(5600, "read", P, 0xC2ADC, which=4)
        log = self.kept(7, 6200)
        own = self.own(log)
        self.assertEqual(sum(1 for line in own if line.startswith(self.TOLD)), 1, log)
        self.assertIn(self.WORD_BACK % 0, own, log)
        self.assertIn("read d000001 c2adc: 1, 0", "\n".join(self.tried(log, 4)), log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_at_stage_7_a_borrowing_in_the_wait_is_left_to_the_car_for_a_phone_that_was_told_the_cars_own_size(self):
        # A phone that was connected before the keeper had told the large size draws at the car's own size, for the car's own
        # player, and this keeper never asks it for its screen. The car's own phone page is the one place where its picture
        # shows: at a camera's end the car is left to bring that page up, and nothing is written for the borrowing (the
        # tenth reading, 10-N3).
        self.car(count=160, session=4, owner=0, records=(CAR,))
        self.face(900, 12000)
        self.unit.at(2000, "home", "says", 0)
        self.unit.at(4000, "home", "says", 3)
        log = self.kept(7, 6500)
        own = self.own(log)
        self.assertFalse(any(line.startswith(self.TOLD) for line in own), log)
        self.assertNotIn("waiting -> lent: the car has borrowed the screen", own, log)
        self.assertEqual([w for w in self.writes(log) if w[0] == 0xC2ADC], [], log)
        self.assertIn(self.PAGE_ASKED, log)                          # the car's own course: the phone is asked, takes, and its page is brought up

    def test_at_stage_7_a_mark_for_touches_that_stands_when_the_camera_comes_is_cleared_and_not_taken_for_the_home_screens_word(self):
        # The keeper keeps the mark "touches are wanted" at one while the phone draws for it, and the phone program clears it
        # on the camera's word: the two can cross, and the mark then stands though the home screen has said nothing since.
        # (Here a hand sets it the moment the keeper has seen the borrowing.) It is cleared before "the phone" is noted. Left
        # standing, it would be taken for the home screen's word, and "other" said while the camera still shows.
        self.car(count=160)
        self.face(900, 13000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "home", "says", 0)
        self.unit.hand(4, 3000, "open", "memory", MEETING, 0x100)
        self.unit.hand(4, 3000, "view", MEETING, "read")
        self.unit.hand(4, 3600, "until", MEETING, M_STATUS + 4 * STATUS.index("phase"), LENT, 3000)
        self.unit.hand(4, 3600, "write", P, support.PhoneProgram.INPUT + 0x38, 4, 1)
        self.unit.at(6000, "home", "says", 3)
        log = self.kept(7, 9800)
        own = self.own(log)
        told = [line for line in own if line.startswith(self.TOLD)]
        self.assertEqual(len(told), 1, log)
        self.assertIn("the mark for touches stood, and was cleared", told[0])
        self.assertIn(self.OTHER_SAID, own, log)
        self.assertLess(log.index("stand-in: home: says 3"), log.index(self.OTHER_SAID), log)       # not before the home screen's word
        self.assertNotIn(self.PAGE_ASKED, log)
        self.assertEqual(own.count(self.TAKEN), 2, log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_at_stage_7_a_keeper_that_begins_puts_right_what_an_earlier_life_left_for_a_borrowing(self):
        # An earlier life of the program was ended from outside while the camera showed, with "the phone" noted for the
        # borrowing and on record. No line "restore" comes first: the keeper that begins makes that way back in its own
        # course, at its first look, and does not go on with a borrowing it did not see begin.
        self.car(session=4, owner=2, word=3, own_word=0, touches=0)
        self.leave_record(lent=1)
        self.hand(1500, "read", P, 0xC2ADC, which=4)                 # while the keeper still runs: its end would put the word back too
        log = self.kept(7, 3500)
        own = self.own(log)
        self.assertIn(self.WORD_BACK % 0, own, log)
        self.assertIn("read d000001 c2adc: 1, 0", "\n".join(self.tried(log, 4)), log)
        self.assertLess(log.index(self.WORD_BACK % 0), log.index("phone: the keeper ends"), log)
        self.assertEqual([w for w in self.writes(log) if w[0] == 0xC2ADC], [(0xC2ADC, 0, 4)], log)
        self.assertFalse(any(line.startswith(self.TOLD) for line in own), log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_at_stage_7_a_borrowing_that_begins_while_the_keeper_waits_for_the_screen_is_looked_after_as_well(self):
        # The camera comes before the keeper's first take. Its end on "the phone" would have the phone program ask the phone
        # for its screen with the car noted as the owner, and the phone's report would bring the car's own phone page up.
        self.car(count=160)
        self.face(900, 12000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(1700, "home", "says", 0)
        self.unit.at(4000, "home", "says", 3)
        log = self.kept(7, 8000)
        own = self.own(log)
        self.assertIn("waiting -> lent: the car has borrowed the screen", own, log)
        self.assertEqual(sum(1 for line in own if line.startswith(self.TOLD)), 1, log)
        self.assertNotIn(self.PAGE_ASKED, log)
        self.assertIn(self.OTHER_SAID, own, log)
        self.assertEqual(own.count(self.TAKEN), 1, log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})


class TheSecondReader(Kept):
    """What a reader who did not write the keeper found in it on 2026-12-29, each as a test (the lab journal of that day)."""

    OWNER, SIX = support.PhoneProgram.SCREEN + 0x1C, support.PhoneProgram.NUMBERS + 0x60

    def test_the_guard_stays_until_the_screen_has_been_given_back(self):
        self.car(count=240, every=20)                                # the phone goes on drawing to the very end
        self.face(900, 9000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 4200)
        self.assertNotIn("LARGE", log, log)
        self.assertEqual(self.ends(log)["player"][0], 0, log)

    def test_without_the_guard_the_large_size_is_not_told(self):
        self.car(ring=False)
        self.unit.at(1500, "phone", "connects")
        log = self.kept(2, 2600)
        self.assertEqual(self.writes(log), [], log)
        self.assertIn("IS TOLD 748 by 480", "\n".join(self.said(log, "phone")), log)

    def test_a_guard_that_cannot_make_itself_urgent_is_no_guard(self):
        self.car()
        self.unit.line("refuses urgency")
        self.unit.at(1500, "phone", "connects")
        log = self.keep(2, 2600)
        if "this line is not understood" in log:
            self.skipTest("the made-up unit cannot refuse a thread's urgency yet")
        self.assertIn("the guard is NOT in place", "\n".join(self.own(log, "ring")), log)
        self.assertEqual(self.writes(log), [], log)

    def test_a_keeper_begun_anew_with_a_phone_that_was_told_the_large_size_knows_it(self):
        self.car(count=240)
        self.face(900, 12000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 3400, after="keep 5\npause 40\nkeep off\n")
        own = self.own(log)
        self.assertIn("the phone that is there was told 748 by 856 (it was there before this keeper, and the record says a keeper told it so)", own, log)
        self.assertEqual(sum(1 for line in own if line == "waiting -> ours: the phone program took the word"), 2, log)
        self.assertNotIn("plugged in anew", "\n".join(own))
        self.assertNotIn("LARGE", log)

    def test_a_giving_back_that_does_not_come_off_is_tried_again_until_it_has(self):
        self.car(count=240)
        self.face(900, 3500)
        self.face(3500, 9000, large=False)                           # the large view is left at 3.5 s,
        self.unit.at(1200, "phone", "connects")
        self.unit.holds(self.phone.lock, 3300, 1500)                 # while a program of the car's has the queue's lock
        self.status_at(6500, "owner", "phase")
        log = self.kept(3, 7000)
        own = self.own(log)
        self.assertIn("the screen could not be given back now (the queue of calls was not free): it is tried again", own, log)
        self.assertIn("the screen is given back to the car", own, log)
        self.assertLess(own.index("the screen could not be given back now (the queue of calls was not free): it is tried again"),
                        own.index("the screen is given back to the car"))
        self.assertEqual(self.status(log)[0], {"owner": 0, "phase": IDLE}, log)

    def test_a_keeper_that_begins_gives_back_a_screen_an_earlier_life_left_out(self):
        self.car(numbers=OURS, records=(OURS,), session=4, owner=3, word=6)
        self.leave_record(size=1, screen=1, told=support.PhoneProgram.RECORD)
        self.status_at(3800, "owner")
        log = self.kept(3, 4200)                                     # no face: nobody has the large view up
        self.assertIn("the screen is given back to the car", self.own(log), log)
        self.assertEqual(self.status(log)[0], {"owner": 0}, log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_a_keeper_that_begins_with_the_large_view_up_goes_on_where_an_earlier_life_stood(self):
        self.car(numbers=OURS, records=(OURS,), session=4, owner=3, word=6, count=200)
        self.leave_record(size=1, screen=1, told=support.PhoneProgram.RECORD)   # the record names this session by the client's own record of it
        self.face(100, 6000)
        log = self.kept(3, 3000)
        own = self.own(log)
        self.assertIn("idle -> ours: the phone has the screen for this program already", own, log)
        self.assertEqual(self.said(log, "caller")[0], "the program has made a call: function 0 with the word 6 (other)", log)   # only the end's giving back

    def test_an_older_touch_is_not_taken_for_the_press(self):
        self.car(touch_thread=True)
        self.unit.line("touch-library")
        self.face(900, 8000)
        self.unit.at(1100, "finger", 1, "down", 100, 500, "stamp", 4000)       # a touch from before the phone drew for the program
        self.unit.at(1150, "finger", 1, "up", 100, 500, "stamp", 4050)
        self.unit.at(1200, "phone", "connects")
        self.presses(3600, 1)                                                   # the face tells of a press; the panel kept no new touch
        log = self.kept(6, 5600)
        own = self.own(log)
        self.assertFalse(any(line.startswith("a press is handed to the face") for line in own), log)
        self.assertTrue(any("0 presses handed to the face, 1 let go" in line for line in own), log)

    def test_the_way_back_keeps_its_record_when_it_cannot_look_into_the_library(self):
        self.car(numbers=OURS, records=(OURS,), library=False)       # the phone link's library is not the one the keeper knows
        self.leave_record(size=1)
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
        stick = self.unit.stick(plan="file \\SD\\PartNumber\\PartNumber3.bin\nrestore\n")
        (stick / "RIDGE" / "write.txt").write_text(WORD)
        code, log, out = self.unit.run("--job", "copy", "--wait-ms", "100")
        self.out = out
        self.assertNotIn("VIOLATION", log, log)
        self.assertEqual(self.record_whole()["size"], 1, log)        # the first record may still hold the large size: it stays on record
        self.assertTrue(any(row[0] == "left-on-record" for row in self.rows()), self.rows())

    def test_a_record_write_that_fails_leaves_the_record_before_it(self):
        # The record's two files are written in turn: the newest whole one counts, and a broken newer file does not hide it.
        self.car(numbers=OURS, records=(OURS,))
        self.unit.file(self.RECORDS[0], self.record_text(5, size=1))
        self.unit.file(self.RECORDS[1], b"ridge phone 4\nturn 6\nprogram d000001\nsize 0\n")      # cut short
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
        stick = self.unit.stick(plan="file \\SD\\PartNumber\\PartNumber3.bin\nrestore\n")
        (stick / "RIDGE" / "write.txt").write_text(WORD)
        code, log, out = self.unit.run("--job", "copy", "--wait-ms", "100")
        self.out = out
        self.assertIn("the next phone is told 748 by 480 (134 by 86 mm); the six numbers written; the first record of the list written", self.own(log), log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})


class TheSecondReading(Kept):
    """What a second reading of the rewritten keeper found on 2026-12-29 (the design's section 17), each as a test."""

    PP = support.PhoneProgram
    OWNER = PP.SCREEN + 0x1C
    M_FACE_ANEW = M_NOTICE_COUNT + 20                                # behind the words of a press: the face's asking for the stream anew

    def drawing(self, ms: int, stage: int = 3, count: int = 240, **how) -> None:
        self.car(count=count, **how)
        self.face(900, ms + 2500)
        self.unit.at(1200, "phone", "connects")

    def test_the_cars_own_phone_page_coming_in_front_is_left_its_picture(self):
        """The driver goes from the program's large view to the car's own phone page: the home screen says "the phone". The phone
        has the screen and keeps it, now for the car: nothing is given back."""
        self.drawing(5000)
        self.unit.at(3600, "home", "says", 3)
        self.status_at(4600, "phase", "owner", "word")
        log = self.kept(3, 5000)
        own = self.own(log)
        self.assertIn("ours -> idle: the home screen says the car's own phone page is in front: the screen is the car's", own, log)
        # The made-up face goes on saying that its large view is up: the keeper waits, and under that word it asks for nothing.
        self.assertEqual(self.status(log)[0], {"phase": WAITING, "owner": 3, "word": 3}, log)
        after = log[log.index("the home screen says the car's own phone page is in front"):]
        self.assertNotIn("the phone is asked for its screen", after, log)               # not then, and not at the keeper's end
        self.assertNotIn("the screen is given back", after, log)
        self.assertIn("counted since the keeper began: 1 calls made, 0 of them not answered as done", log)
        self.assertIn("phone-program: handled 2 words of the home screen's; asked the phone for its screen 1 times", log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_no_screen_is_asked_for_under_the_home_screens_word_for_the_phone_page(self):
        self.drawing(5000, word=3)                                   # the home screen's last word is "the phone", with the large view up
        log = self.kept(3, 5000)
        self.assertNotIn("the program has made a call", log, log)
        self.assertEqual([w for w in self.writes(log) if w[0] == self.OWNER], [], log)

    def test_the_face_asking_for_the_stream_anew_has_the_screen_given_back_and_asked_for_again(self):
        self.drawing(7000)
        self.unit.at(3600, "own", MEETING, f"{self.M_FACE_ANEW:x}", "1")
        log = self.kept(3, 7000)
        own = self.own(log)
        self.assertIn("ours -> waiting: the face asked for the stream to be begun anew", own, log)
        self.assertEqual(sum(1 for line in own if line == "waiting -> ours: the phone program took the word"), 2, log)
        self.assertEqual(sum(1 for line in self.said(log, "ring") if line.startswith("a stream begins")), 2, log)   # the phone began anew
        self.assertNotIn(self.PAGE_ASKED, log)

    def test_a_stream_that_stands_still_is_no_ground_to_give_the_screen_back(self):
        self.drawing(16500, count=20)                                # twenty pictures, and then a screen on which nothing moves
        log = self.kept(3, 16500)
        own = self.own(log)
        self.assertEqual(sum(1 for line in own if line == "waiting -> ours: the phone program took the word"), 1, log)
        self.assertNotIn("not one picture has come", "\n".join(own))

    def test_a_take_that_brings_no_picture_at_all_is_given_back_after_twelve_seconds(self):
        self.car(phone={"deaf": True})                               # the phone does not take the screen: no stream ever comes
        self.face(900, 20000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 16500)
        self.assertIn("ours -> waiting: not one picture has come in twelve seconds since the phone was asked", self.own(log), log)

    def test_a_record_that_names_another_session_does_not_make_this_phone_one_that_was_told_the_large_size(self):
        self.car(session=4, owner=0, records=(CAR,))                 # a phone that was told the car's own size
        self.leave_record(told=0x008C2500)                           # the record speaks of a session that is over (another record of the client's)
        self.face(900, 5000)
        log = self.kept(3, 3400)
        own = self.own(log)
        self.assertIn("the phone that is there was told 748 by 480 (the places as they stand; it was there before this keeper)", own, log)
        self.assertNotIn("the program has made a call", log)
        self.assertEqual(self.ends(log)["player"][1], 0, log)

    def test_the_guard_wakes_the_player_for_the_stop_word_past_the_other_guard(self):
        self.car(count=30)
        self.face(900, 6000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 4200)                                     # at the end the screen is given back and the stream taken down
        self.assertIn("stand-in: player: ends: the ring is empty and its stop word is set", log, log)
        self.assertNotIn("LARGE", log)

    def test_a_plan_that_begins_the_keeper_takes_away_the_marks_of_parts_that_ended_a_face(self):
        """A face that faulted inside a library of the car's leaves a mark, and every face after it leaves that part out
        (src/os.c). The marks are taken away by the plan's line that begins the keeper: the owner's word that it is tried anew."""
        data = self.RECORDS[0].rpartition("\\")[0]
        for part in ("decode", "draw", "touch"):
            self.unit.file(f"{data}\\trying-{part}.txt", b"began\r\n")
        self.car()
        log = self.kept(1, 1500)
        self.assertIn("the keeper begins; the stick allows stage 1", log)
        for part in ("decode", "draw", "touch"):
            self.assertEqual(self.unit.real(f"{data}\\trying-{part}.txt").read_bytes(), b"held\r\n", part)


class TheThirdReading(Kept):
    """What a third reading found on 2026-12-29 in what was changed after the second (the design's section 18), each as a test
    where the made-up car can show it."""

    M_FACE_ANEW = M_NOTICE_COUNT + 20

    def test_a_take_is_not_made_within_a_second_and_a_half_of_a_giving_back(self):
        """The face asks for the stream anew: the screen is given back and asked for again. The phone's own report that the car has
        the screen comes after the phone program has acted on "other"; with a phone that takes 300 ms over it, a take made at once
        would be undone by that report, and the phone's next report would bring the car's own phone page up."""
        self.car(count=240, phone={"after": 300})
        self.face(900, 12000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(4600, "own", MEETING, f"{self.M_FACE_ANEW:x}", "1")
        log = self.kept(3, 9000)
        own = self.own(log)
        self.assertIn("ours -> waiting: the face asked for the stream to be begun anew", own, log)
        self.assertEqual(sum(1 for line in own if line == "waiting -> ours: the phone program took the word"), 2, log)
        self.assertNotIn(self.PAGE_ASKED, log)
        times = {}
        for line in log.splitlines():
            m = re.match(r"\s*(\d+)\.(\d+)\s+phone: (the screen is given back to the car|the phone is asked for its screen \(try 1\))", line)
            if m:
                times.setdefault(m.group(3)[:14], []).append(int(m.group(1)) * 1000 + int(m.group(2)))
        gave, asked = times["the screen is "][0], times["the phone is a"][-1]
        self.assertGreaterEqual(asked - gave, 1500, log)

    def test_the_large_view_left_for_the_cars_own_phone_page_gives_nothing_back(self):
        """The driver goes from the large view to the car's own phone page: the face's word comes at once, the home screen's
        "phone" a moment later. The keeper waits a third of a second for that word before it gives the screen back, and with the
        word there the screen is the car's."""
        self.car(count=240)
        self.face(900, 4000)                                         # the large view is up until 4000
        self.face(4000, 9000, large=False)                           # and then left, with the face living on
        self.unit.at(1200, "phone", "connects")
        self.unit.at(4150, "home", "says", 3)
        log = self.kept(3, 6500)
        own = self.own(log)
        self.assertIn("ours -> idle: the home screen says the car's own phone page is in front: the screen is the car's", own, log)
        self.assertNotIn("the screen is given back to the car", own, log)
        self.assertNotIn("ours -> idle: the large view is left", own, log)
        self.assertIn("phone-program: handled 2 words of the home screen's; asked the phone for its screen 1 times", log)

    def test_the_keepers_end_says_when_a_phone_that_was_told_the_large_size_is_still_there(self):
        self.car()
        self.face(900, 6000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 3400)                                     # the plan ends the keeper with the phone connected
        own = self.own(log)
        self.assertIn("a phone that was told the large size is still there: nothing keeps its pictures from the car's own player from here on, until its "
                      "cable has been out or a keeper begins", own, log)
        self.assertEqual(own[-1], "the keeper ends: everything is put back", log)
        self.setUp()
        self.car()
        self.face(900, 6000)
        log = self.kept(3, 2000)                                     # and with no phone there, nothing of it is said
        self.assertNotIn("is still there", log)


class TheRuleTrial(Kept):
    """Conditions of the keeper's rules that the rule trial of 2026-12-29 took out without a test failing (each of the
    keeper's conditions is taken out once, in a copy of the tree: private/desk/2026-12-29/t18/mutate18_rules.py)."""

    PP = support.PhoneProgram

    def test_a_single_word_that_holds_something_unknown_is_left_alone_and_the_take_is_not_made(self):
        """Rule 3 for a single word of the course: who has the screen holds a number this program does not know."""
        self.car(owner=7)
        self.face(900, 6000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 4600)
        self.assertEqual([w for w in self.writes(log) if w[0] == self.PP.SCREEN + 0x1C], [], log)
        self.assertNotIn("waiting -> ours", "\n".join(self.own(log)), log)
        self.assertNotIn("PHONE-PROGRAM: ASKS THE PHONE", log.upper().replace("STAND-IN: ", ""), log)

    def test_a_byte_that_holds_something_unknown_is_left_alone_and_the_take_is_not_made(self):
        """The same for a byte: "but do not ask" holds five."""
        self.car()
        self.unit.plant(P, self.PP.BUT_DO_NOT, 5)
        self.face(900, 6000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 4600)
        self.assertEqual([w for w in self.writes(log) if w[0] == self.PP.BUT_DO_NOT], [], log)
        self.assertNotIn("waiting -> ours", "\n".join(self.own(log)), log)

    def test_at_stage_two_no_screen_is_asked_for_though_the_large_view_is_up(self):
        self.car()
        self.face(900, 6000)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(2, 4600)
        self.assertIn("IS TOLD 748 by 856", "\n".join(self.said(log, "phone")), log)     # the stage's own work is done
        self.assertNotIn("the program has made a call", log, log)
        self.assertEqual([w for w in self.writes(log) if w[0] in (self.PP.SCREEN + 0x1C, self.PP.ASK, self.PP.WORD)], [], log)
        self.assertNotIn("the program opens the piece of shared memory " + self.phone.queue, log, log)   # not even the queue is opened

    def test_without_the_phone_links_library_known_the_large_size_is_not_told(self):
        """The first record of the library's list cannot be reached then: what a phone that comes makes of the six numbers could
        not be put back."""
        self.car(library=False)
        self.unit.at(1500, "phone", "connects")
        log = self.kept(2, 2600)
        self.assertEqual(self.writes(log), [], log)
        self.assertIn("IS TOLD 748 by 480", "\n".join(self.said(log, "phone")), log)

    def test_the_home_screen_in_the_middle_of_a_call_of_its_own_is_waited_for(self):
        """Rule 5: a call only into a queue at rest. The home screen puts its number in under the lock, its word without it, and
        makes its call under the lock again; here with 400 ms between the steps, begun right before the keeper would ask. The
        keeper waits until that call is over, and both words are acted on. (The home screen has said "other" once before, so
        that the word that still lies in the queue behind its new number is the one the phone program has noted: nothing but
        the queue's own places says then that an entry is in the making.)"""
        self.car(count=240)
        self.face(900, 9000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(1600, "home", "says", 6)
        self.unit.at(2250, "home", "says", 2, "gaps", 400, 400)
        log = self.kept(3, 7000)
        own = self.own(log)
        self.assertIn("waiting -> ours: the phone program took the word", own, log)
        self.assertNotIn(self.PAGE_ASKED, log)
        home = self.said(log, "home")
        self.assertTrue(any(re.match(r"\d+ of its calls were answered; it lost 0 words; it gave up 0 calls", line) for line in home), home[-3:])
        # The keeper's own call came after the home screen's was over.
        lines = log.splitlines()
        answered = max(i for i, line in enumerate(lines) if "home: its call to server 18 (DIPO) is answered" in line and i < len(lines))
        first_call = next(i for i, line in enumerate(lines) if "phone: the phone is asked for its screen" in line)
        said_two = next(i for i, line in enumerate(lines) if "home: says 2 (media)" in line)
        after_two = next(i for i, line in enumerate(lines) if i > said_two and "home: its call to server 18 (DIPO) is answered" in line)
        self.assertGreater(first_call, after_two, log)
        self.assertGreaterEqual(answered, after_two)

    def test_the_cameras_word_in_line_at_a_keepers_first_take_is_waited_for(self):
        """A word of the home screen's is answered when it is put in line, and acted on when the home screen's round is over.
        Here the word is the rear camera's (nought), said right before the keeper's first take of its life, and the round stays
        open for 700 ms: for that long the queue is at rest with the home screen's number and the camera's word in it. The
        keeper has passed no word over yet, and nought is not taken for one: no call is made into that round; and with the
        camera's word noted afterwards, none is made under it."""
        self.car(count=240)
        self.face(900, 9000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(2200, "home", "says", 0, "open")
        self.unit.at(2900, "home", "ends")
        self.status_at(4800, "word", "phase")
        log = self.kept(3, 5200)
        self.assertNotIn("the program has made a call", log, log)
        self.assertNotIn(self.PAGE_ASKED, log)
        self.assertEqual(self.status(log)[0], {"word": 0, "phase": WAITING}, log)

    def test_with_a_phone_that_was_told_the_large_size_and_no_guard_to_be_had_nothing_is_asked_and_the_size_goes_back(self):
        """An earlier life told the phone that is there the large size, and this keeper cannot make its guard urgent: the screen
        is not asked for, and the size that is on record is put back (rule 4: never told large without the guard)."""
        self.car(numbers=OURS, records=(OURS,), session=4, owner=0, word=6)
        self.leave_record(size=1, told=support.PhoneProgram.RECORD)
        self.unit.line("refuses urgency")
        self.face(900, 9000)
        log = self.kept(3, 5200)
        self.assertIn("the guard is NOT in place", "\n".join(self.own(log, "ring")), log)
        self.assertNotIn("the program has made a call", log, log)
        self.assertIn("the video ring is not guarded: the screen is not asked for", self.own(log), log)
        self.assertIn("the next phone is told 748 by 480 (134 by 86 mm); the six numbers written; the first record of the list written", self.own(log), log)


class TheFourthReading(Kept):
    """What a fourth reading found on 2026-12-29 in the mendings made for the third (the design's section 19)."""

    OURS_COUNT, OURS_NOW = M_NOTICE_COUNT + 24, M_NOTICE_COUNT + 28

    def test_a_giving_back_that_the_phone_program_does_not_serve_is_tried_again_until_it_is(self):
        """The large view is left; the phone program is busy elsewhere for six seconds and serves no call. The keeper's "other" is
        taken back unserved, its own "phone" stays noted for three seconds and is then taken off, and the screen stays on record
        as out: it is given back again, once the phone program serves."""
        self.car(count=240)
        self.face(900, 3500)
        self.face(3500, 16000, large=False)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3700, "phone-program", "deaf", 6000)
        self.status_at(8200, "owner", "word")                        # after the keeper's own "phone" was taken off: the home screen's word again
        self.status_at(13500, "owner", "phase")
        log = self.kept(3, 14000)
        own = self.own(log)
        self.assertIn("the giving back of the screen has not been acted on yet (the call answered 0): it is looked after", own, log)
        self.assertIn("the screen is given back to the car", own, log)
        first, last = self.status(log)
        self.assertEqual(first, {"owner": 3, "word": 6}, log)        # the phone still has the screen, and the word is the home screen's own
        self.assertEqual(last, {"owner": 0, "phase": IDLE}, log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})
        self.assertEqual(own[-1], "the keeper ends: everything is put back", log)

    def test_the_keeper_tells_the_faces_reader_when_it_asks_the_phone_and_when_the_phone_draws_no_more(self):
        """What the face's reading of the ring goes by (the two words behind the face's asking): one more asking of the phone at
        each take, said before the call; and "what comes now is the program's" from then until the phone draws no more for it."""
        self.car(count=240)
        self.face(900, 4500)
        self.face(4500, 9000, large=False)
        self.unit.at(1200, "phone", "connects")
        self.status_at(2000, self.OURS_COUNT, self.OURS_NOW)         # before any take
        self.status_at(4000, self.OURS_COUNT, self.OURS_NOW, "phase")
        self.status_at(6500, self.OURS_COUNT, self.OURS_NOW, "phase")
        log = self.kept(3, 7000)
        before, during, after = self.status(log)
        self.assertEqual(list(before.values()), [0, 0], log)
        self.assertEqual(list(during.values()), [1, 1, OURS_PHASE], log)
        self.assertEqual(list(after.values()), [1, 0, IDLE], log)

    def test_after_the_car_has_taken_the_screen_by_itself_no_take_is_made_for_a_second_and_a_half(self):
        """The home screen says a new word and the car takes the screen: the phone's own report of that comes a moment later, and
        a take that it crossed would bring the car's own phone page up. The owner word has to have stood for a second and a half."""
        self.car(count=240)
        self.face(900, 12000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(4000, "home", "says", 2)
        log = self.kept(3, 8000)
        own = self.own(log)
        self.assertEqual(sum(1 for line in own if line == "waiting -> ours: the phone program took the word"), 2, log)
        self.assertNotIn(self.PAGE_ASKED, log)
        times = {}
        for line in log.splitlines():
            m = re.match(r"\s*(\d+)\.(\d+)\s+phone: (ours -> waiting: the car has taken the screen|the phone is asked for its screen \(try 1\))", line)
            if m:
                times.setdefault(m.group(3)[:6], []).append(int(m.group(1)) * 1000 + int(m.group(2)))
        self.assertGreaterEqual(times["the ph"][-1] - times["ours -"][0], 1400, log)


class TheFifthReading(Kept):
    """What a fifth reading found on 2026-12-29 in the mendings made for the fourth (the design's section 20)."""

    PP = support.PhoneProgram
    OURS_COUNT = M_NOTICE_COUNT + 24

    def restored(self, **record) -> str:
        """A plan of the one line "restore", with that on record from an earlier life of the program."""
        self.leave_record(**record)
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
        stick = self.unit.stick(plan="file \\SD\\PartNumber\\PartNumber3.bin\nrestore\n")
        (stick / "RIDGE" / "write.txt").write_text(WORD)
        code, log, out = self.unit.run("--job", "copy", "--wait-ms", "100")
        self.code, self.out = code, out
        self.assertNotIn("VIOLATION", log, log)
        self.assertNotIn("HARM", log, log)
        return log

    def test_the_way_back_gives_the_screen_back_though_the_queue_still_holds_this_programs_own_take(self):
        """An earlier life took the screen and ended: the queue still holds its entry (the number plain nought, the word "the
        phone"), and nobody has called the phone program since. That entry is this program's own, whichever life made it, and
        no word of the home screen's that has to be waited for."""
        self.car(numbers=OURS, records=(OURS,), session=4, owner=3, word=6)
        self.unit.put(self.phone.queue, self.PP.Q_DATA, 0, 3)
        log = self.restored(size=1, screen=1)
        self.assertIn("the screen is given back to the car", self.own(log), log)
        self.assertNotIn("is in line that the phone program has not acted on", log)
        self.assertIn("phone-program: the owner word is made 0 (it was 3): the car takes the screen", log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_a_part_that_has_stood_down_still_takes_its_own_noted_word_off(self):
        """Stage 6, and the unit refuses the writes at the areas for touches: after three the part stands down and makes its way
        back. The phone program serves nothing just then: the keeper's "other" is taken back unserved and its own "phone" stays
        noted. Three seconds later that word is taken off again, though the part writes nothing else (it is a part of the way
        back); the screen stays on record as out, and the keeper's end gives it back."""
        made = self.car(count=240, places=False)
        made.places(*[name for name in made.PLACES if not name.startswith(("area ", "thread "))])
        self.face(900, 20000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3700, "phone-program", "deaf", 5800)
        self.status_at(13200, "word", "owner", "stood_down")         # (the wait for an answer is some four seconds on a PC, two on the unit)
        log = self.keep(6, 13600)
        self.assertEqual(log.count("VIOLATION"), 4, log)             # one, which a write the unit lets through follows, and then three in a row
        self.assertNotIn("HARM", log, log)
        self.assertIn(f"job: ended in state {DONE}", log, log)
        own = self.own(log)
        self.assertTrue(any(line.startswith("stood down: the way back is made now") for line in own), log)
        self.assertIn("the giving back of the screen has not been acted on yet (the call answered 0): it is looked after", own, log)
        self.assertIn("the giving back was not acted on in three seconds: this program's own \"phone\" is taken off the home screen's word again "
                      "(6 put back); the screen stays on record as out", own, log)
        self.assertEqual(self.status(log)[0], {"word": 6, "owner": 3, "stood_down": 1}, log)   # its own "phone" is off; the phone still has the screen
        self.assertIn("the screen is given back to the car", own, log)
        self.assertEqual(own[-1], "the keeper ends: everything is put back", log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_the_keepers_own_noted_word_stays_its_own_while_it_cannot_be_taken_off(self):
        """The large view is left while the phone program serves nothing: the keeper's "other" is taken back unserved and its
        own "phone" stays noted. Three seconds later that word is to be taken off again, and the unit refuses the write, twice.
        The word is this program's own until it is seen gone: the screen stays on record as out through both, and is given
        back when the phone program serves again. (Forgotten at the first refusal, the word would have been taken for the
        home screen's own, the screen for the car's business, and the phone left with it.)"""
        self.car(count=400)
        self.unit.line(f"nowrite-at {P:x} c2adc 5 2 2")              # the word takes two writes (after the take, for the giving back) and refuses the two after
        self.face(900, 3700)
        self.face(3700, 30000, large=False)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(3600, "phone-program", "deaf", 5800)
        self.status_at(16800, "word", "owner")
        log = self.kept(3, 17200)
        own = self.own(log)
        self.assertIn("the giving back of the screen has not been acted on yet (the call answered 0): it is looked after", own, log)
        could_not = own.index("the giving back was not acted on in three seconds, and this program's own \"phone\" could not be taken off the home "
                              "screen's word (-1): it is tried again at every look; the screen stays on record as out")
        taken_off = own.index("the giving back was not acted on in three seconds: this program's own \"phone\" is taken off the home screen's word "
                              "again (6 put back); the screen stays on record as out")
        given = own.index("the screen is given back to the car")
        self.assertTrue(could_not < taken_off < given, log)
        self.assertFalse(any("NOTHING MORE IS WRITTEN" in line for line in own), log)      # two refusals in a row are not three
        self.assertEqual(self.status(log)[0], {"word": 6, "owner": 0}, log)
        self.assertEqual(own[-1], "the keeper ends: everything is put back", log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})

    def test_no_giving_back_within_a_second_and_a_half_of_a_take(self):
        """The large view is left a third of a second after the take. The phone's own report that it has the screen comes a
        moment after the take; "other" said before it would have that report find the car the owner, and the car's own phone
        page would be asked for."""
        self.car(count=240, phone={"after": 300})
        self.face(900, 2750)
        self.face(2750, 9000, large=False)
        self.unit.at(1200, "phone", "connects")
        log = self.kept(3, 7000)
        own = self.own(log)
        self.assertIn("the screen is given back to the car", own, log)
        self.assertNotIn(self.PAGE_ASKED, log)
        times = {}
        for line in log.splitlines():
            m = re.match(r"\s*(\d+)\.(\d+)\s+phone: (the screen is given back to the car|the phone is asked for its screen \(try 1\))", line)
            if m:
                times.setdefault(m.group(3)[:14], []).append(int(m.group(1)) * 1000 + int(m.group(2)))
        self.assertGreaterEqual(times["the screen is "][0] - times["the phone is a"][0], 1500, log)

    def test_at_an_end_the_giving_back_is_asked_again_when_nothing_could_be_said(self):
        """A program of the car's holds the queue's lock for a second and more at the keeper's end: the first asking finds the
        queue not free, and at an end nobody looks again but the end itself."""
        self.car(count=240)
        self.face(900, 9000)
        self.unit.at(1200, "phone", "connects")
        self.unit.holds(self.phone.lock, 4600, 1300)
        log = self.kept(3, 4000)
        own = self.own(log)
        self.assertIn("the screen could not be given back now (the queue of calls was not free): it is tried again", own, log)
        self.assertIn("the screen is given back to the car", own, log)
        self.assertEqual(own[-1], "the keeper ends: everything is put back", log)

    def test_a_screen_found_out_for_the_program_is_a_new_beginning_for_the_faces_pictures(self):
        """A keeper that begins with the large view up and the phone drawing for the program goes on where an earlier life stood,
        with no call. The face has missed pictures meanwhile: what it decoded before is old, and the keeper's count says so."""
        self.car(numbers=OURS, records=(OURS,), session=4, owner=3, word=6, count=200)
        self.leave_record(size=1, screen=1, told=support.PhoneProgram.RECORD)
        self.face(100, 6000)
        self.status_at(4200, self.OURS_COUNT, "phase")
        log = self.kept(3, 4600)
        self.assertIn("the phone has the screen for this program already", "\n".join(self.own(log)), log)
        self.assertEqual(list(self.status(log)[0].values()), [1, OURS_PHASE], log)


class TheSixthReading(Kept):
    """What a sixth reading found on 2026-12-29 in the mendings made for the fifth (the design's section 21)."""

    def test_the_way_back_of_the_same_life_knows_an_own_word_that_the_keepers_end_could_not_take_off(self):
        """The keeper is told to end while the phone program serves nothing, and the system refuses every write of the home
        screen's word: the "other" is not acted on, and neither the wait nor the end can take the keeper's own "phone" off.
        It stays this program's own. The plan's "restore" comes in the same life of the program, with the phone program
        serving and the word writable again. The "phone" it finds noted is still this program's own and not the home
        screen's: "other" is said, and "the phone" is not written back over it as the home screen's word."""
        self.car(count=400)
        self.unit.line(f"nowrite-at {P:x} c2adc 5 999 2")            # the word takes two writes (after the take, for the giving back) and none after them ...
        self.unit.at(19000, "system", "writes")                      # ... until the system takes every write again
        self.face(900, 40000)
        self.unit.at(1200, "phone", "connects")
        self.unit.at(5500, "phone-program", "deaf", 6500)
        log = self.keep(3, 6000, after="keep off\npause 60\nrestore\n")
        self.assertNotIn("VIOLATION", log, log)
        self.assertNotIn("HARM", log, log)
        own = self.own(log)
        left = own.index("the keeper ends: something is left on record for the next way back")
        self.assertIn("the giving back was not acted on in three seconds, and this program's own \"phone\" could not be taken off the home screen's "
                      "word (-1): it is tried again at every look; the screen stays on record as out", own[:left], log)
        self.assertIn("the screen is given back to the car", own[left:], log)
        # This program wrote the home screen's word twice and never again: its own word back after the take, "the phone" for the giving back.
        self.assertEqual([w for w in self.writes(log) if w[0] == 0xC2ADC], [(0xC2ADC, 6, 4), (0xC2ADC, 3, 4)], log)
        self.assertEqual(self.record(), {"program": P, "size": 0, "areas": 0, "call": 0})


if __name__ == "__main__":
    unittest.main()
