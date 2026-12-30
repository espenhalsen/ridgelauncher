# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The made-up car that version 0.8 meets (tests/standin.c), by itself.

The keeper of the phone picture (src/phone.c, src/ring.c) meets the car's own programs where they
meet each other: named locks, events and pieces of shared memory, the ring that carries the video,
the queue of calls of the car's phone program. In the made-up unit all of that is made up too,
and it behaves: a phone program that handles the home screen's word as the car's own code was
read to handle it, a home screen that calls it in its own three steps, a phone, the car's player.

These tests show the made-up car alone. The program under test only waits (a plan with a
`pause`); what happens is what the description says the car's programs do, and, where a rule of
the stand-in is shown, what a "hand" does: a step a program could take with the system functions
of version 0.8, taken by the stand-in itself on a thread that counts as the program's.

What this shows: that the made-up car does what the reading of the car's own code says the car
does, and that the stand-in holds a program to the rules it says it holds it to. What it cannot
show: that the car does.

    python -m unittest tests.test_standin_phone_model        (from app/)
"""
from __future__ import annotations

import ctypes
import re
import struct
import subprocess
import sys
import tempfile
import time
import unittest
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402
from test_standin import DONE, Standin  # noqa: E402

P = 0x0D000001                      # the made-up phone program
RING = ("DIPOQUEUEMEM", "DIPOQUEUELOCK", "DIPOQUEUEEVENT")
RING_AT, RING_END = 0x60B30000, 0x60BA1000      # where the car's phone program had the ring in test T-0016
PUT, GOT, USED, READERS, STOP = 4, 8, 12, 16, 20
CAR, OURS = (748, 480), (748, 856)


class Model(Standin):
    """A made-up unit whose program only waits, and what its made-up car said meanwhile."""

    def waiting(self, ms: int, *args: str, plan: str = "") -> tuple[int, str, Path | None]:
        """Run the program with a plan that waits for so many ms (the program needs some 650 ms before it comes
        to its plan, so the made-up car has that much longer) and hand back how it ended, the log and the output."""
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
        self.unit.stick(plan=f"file \\SD\\PartNumber\\PartNumber3.bin\npause {max(1, -(-ms // 100))}\n" + plan)
        return self.unit.run("--job", "copy", "--wait-ms", "100", *args)

    def calm(self, ms: int, *args: str, plan: str = "") -> str:
        """The same, for a run in which nothing may break a rule."""
        code, log, out = self.waiting(ms, *args, plan=plan)
        self.assertNotIn("VIOLATION", log, log)
        self.assertNotIn("HARM", log, log)
        self.assertIn(f"job: ended in state {DONE}", log, log)
        self.out = out
        return log

    @staticmethod
    def said(log: str, who: str) -> list[str]:
        """What one of the made-up car's own said, line by line, without its name in front."""
        return [line[len("stand-in: " + who + ": "):].rstrip() for line in log.splitlines() if line.startswith("stand-in: " + who + ": ")]

    def tried(self, log: str, hand: int = 1) -> list[str]:
        return self.said(log, f"try {hand}")

    def violations(self, log: str) -> list[str]:
        return [line[len("stand-in: VIOLATION: "):].rstrip() for line in log.splitlines() if line.startswith("stand-in: VIOLATION: ")]

    def hand(self, ms: int, *words, which: int = 1) -> None:
        self.unit.hand(which, ms, *words)


# ---- layer 1: the system's side ----

class NamedThings(Model):
    """Locks, events and shared memory by name: the made-up unit's own, and never this PC's."""

    def test_a_thing_that_is_there_is_opened_and_the_last_error_says_it_was_there(self):
        self.unit.named("lock", "CAR_LOCK")
        self.unit.named("event", "CAR_EVENT")
        self.unit.named("memory", "CAR_MEMORY", 0x2000)
        self.hand(50, "open", "lock", "CAR_LOCK")
        self.hand(50, "open", "event", "CAR_EVENT")
        self.hand(50, "open", "memory", "CAR_MEMORY")
        log = self.calm(300)
        self.assertEqual(self.tried(log), ["open lock CAR_LOCK: a handle, last error 183", "open event CAR_EVENT: a handle, last error 183",
                                           "open memory CAR_MEMORY: a handle, last error 183"])
        self.assertEqual(self.said(log, "unit")[-3:], ["the program opens the lock CAR_LOCK, which was there", "the program opens the event CAR_EVENT, which was there",
                                                       "the program opens the piece of shared memory CAR_MEMORY, which was there"])
        self.assertNotIn("MADE", log)

    def test_a_name_the_unit_does_not_have_is_made_and_may_be_closed_and_nothing_else(self):
        for kind in ("lock", "event", "memory"):
            with self.subTest(kind=kind):
                self.setUp()
                self.hand(50, "open", kind, "NOT_THERE")
                self.hand(60, "close", "NOT_THERE")
                log = self.calm(300)
                self.assertEqual(self.tried(log), [f"open {kind} NOT_THERE: a handle, last error 0", "close NOT_THERE: 1"])
                word = "piece of shared memory" if kind == "memory" else kind
                self.assertIn(f"stand-in: unit: the {word} NOT_THERE is MADE by the unit: the program asked for it by a name the unit did not have", log)
                self.unit.close()

    def test_a_thing_the_unit_made_is_gone_with_its_last_handle_and_made_anew_at_the_next_asking(self):
        self.hand(50, "open", "event", "NOT_THERE")
        self.hand(60, "close", "NOT_THERE")
        self.hand(70, "open", "event", "NOT_THERE")
        self.hand(80, "close", "NOT_THERE")
        log = self.calm(300)
        self.assertEqual(log.count("NOT_THERE is MADE by the unit"), 2)
        self.assertEqual(self.tried(log)[2], "open event NOT_THERE: a handle, last error 0")

    def test_anything_done_with_a_thing_the_unit_made_is_a_violation(self):
        for kind, steps, hows in (("lock", [("take", "NOT_THERE", 10), ("release", "NOT_THERE")], ("took", "let go of")),
                                  ("event", [("wait", "NOT_THERE", 10)], ("waited on",)), ("event", [("set", "NOT_THERE")], ("set",)),
                                  ("event", [("reset", "NOT_THERE")], ("cleared",)), ("memory", [("view", "NOT_THERE", "write")], ("asked for a view of",))):
            with self.subTest(how=hows[0]):
                self.setUp()
                self.hand(50, "open", kind, "NOT_THERE")
                for step in steps:
                    self.hand(60, *step)
                self.hand(90, "close", "NOT_THERE")
                code, log, out = self.waiting(300)
                word = "piece of shared memory" if kind == "memory" else kind
                self.assertEqual(self.violations(log), [f"the program {how} the {word} NOT_THERE, which the unit had MADE because the program asked for it by "
                                                        "name: such a thing is closed and never used" for how in hows])
                self.unit.close()

    def test_a_thing_the_unit_made_that_is_still_held_when_the_program_ends_is_a_violation(self):
        self.hand(50, "open", "memory", "NOT_THERE", 0x100)
        code, log, out = self.waiting(300)
        self.assertEqual(self.violations(log), ["the program still held the piece of shared memory NOT_THERE when it ended, which the unit had MADE because the "
                                                "program asked for it by name"])

    def test_a_name_of_another_kind_of_thing_is_refused(self):
        self.unit.named("lock", "CAR_LOCK")
        self.hand(50, "open", "event", "CAR_LOCK")
        log = self.calm(300)
        self.assertEqual(self.tried(log), ["open event CAR_LOCK: NO HANDLE, last error 6"])

    def test_names_are_told_apart_by_their_case_as_the_unit_tells_them(self):
        self.unit.named("lock", "CAR_LOCK")
        self.hand(50, "open", "lock", "car_lock")
        self.hand(60, "close", "car_lock")
        log = self.calm(300)
        self.assertIn("the lock car_lock is MADE by the unit", log)

    def test_no_named_thing_of_this_pc_is_ever_reached(self):
        # This PC has an event and a lock by the very names the hand asks for, and a piece of shared memory by the
        # program's own name without the made-up unit's tag: the program sees none of them.
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.CreateEventW.restype = kernel.CreateMutexW.restype = kernel.CreateFileMappingW.restype = ctypes.c_void_p
        kernel.CreateFileMappingW.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_wchar_p]
        name = f"RIDGE_TEST_{zlib.crc32(str(self.unit.folder).encode()):08x}"
        held = [kernel.CreateEventW(None, 0, 0, "PC_" + name), kernel.CreateMutexW(None, 0, "PCL_" + name),
                kernel.CreateFileMappingW(ctypes.c_void_p(-1), None, 4, 0, 4096, name)]
        self.assertTrue(all(held))
        try:
            self.hand(50, "open", "event", "PC_" + name)
            self.hand(50, "open", "lock", "PCL_" + name)
            self.hand(50, "open", "memory", name, 0x1000)
            self.hand(60, "close", "PC_" + name)
            self.hand(60, "close", "PCL_" + name)
            log = self.calm(300)
        finally:
            for handle in held:
                kernel.CloseHandle(ctypes.c_void_p(handle))
        self.assertEqual(self.tried(log)[:3], [f"open event PC_{name}: a handle, last error 0", f"open lock PCL_{name}: a handle, last error 0",
                                                f"open memory {name}: a handle, last error 0"])
        self.assertEqual(log.count("is MADE by the unit"), 2)      # the two that are not the program's own names: made up, inside the stand-in


class TheProgramsOwnNames(Model):
    """A name that begins with RIDGE_ is the program's own: it may be made, and two copies of the program that are
    started against the same made-up unit share it. Underneath it is a named thing of this PC with the made-up unit's
    tag behind its name."""

    def test_the_programs_own_things_are_made_without_a_word_and_found_at_the_second_asking(self):
        self.hand(50, "open", "lock", "RIDGE_KEEPER")
        self.hand(50, "open", "event", "RIDGE_WORD")
        self.hand(50, "open", "memory", "RIDGE_FRONT", 0x1000)
        self.hand(60, "take", "RIDGE_KEEPER", 100)
        self.hand(60, "set", "RIDGE_WORD")
        self.hand(60, "wait", "RIDGE_WORD", 100)
        self.hand(60, "wait", "RIDGE_WORD", 20)
        self.hand(60, "view", "RIDGE_FRONT", "write")
        self.hand(60, "poke", "RIDGE_FRONT", 0x10, "0x1234")
        self.hand(60, "peek", "RIDGE_FRONT", 0x10)
        self.hand(70, "release", "RIDGE_KEEPER")
        self.hand(80, "open", "lock", "RIDGE_KEEPER", which=2)       # the table of the hands has one handle for a name: this is the second asking
        log = self.calm(300)
        self.assertEqual(self.tried(log), ["open lock RIDGE_KEEPER: a handle, last error 0", "open event RIDGE_WORD: a handle, last error 0",
                                           "open memory RIDGE_FRONT: a handle, last error 0", "take RIDGE_KEEPER: 0", "set RIDGE_WORD: 1",
                                           "wait RIDGE_WORD: 0", "wait RIDGE_WORD: 102", "view RIDGE_FRONT to write: a view", "poke RIDGE_FRONT 10 1234",
                                           "peek RIDGE_FRONT 10: 1234", "release RIDGE_KEEPER: 1"])
        self.assertEqual(self.tried(log, 2), ["open lock RIDGE_KEEPER: a handle, last error 183"])
        self.assertNotIn("MADE", log)
        self.assertNotIn("stand-in: unit: the program opens", log)    # nothing of the car's was opened

    def tag(self) -> str:
        return f"{zlib.crc32(str(self.unit.folder).encode('utf-16-le')):08x}"

    def test_on_this_pc_such_a_thing_carries_the_made_up_units_tag_and_never_the_bare_name(self):
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.OpenFileMappingW.restype = kernel.MapViewOfFile.restype = ctypes.c_void_p
        kernel.OpenFileMappingW.argtypes = [ctypes.c_uint32, ctypes.c_int, ctypes.c_wchar_p]
        kernel.MapViewOfFile.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_size_t]
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
        self.unit.stick(plan="file \\SD\\PartNumber\\PartNumber3.bin\npause 30\n")
        self.hand(50, "open", "memory", "RIDGE_FRONT", 0x1000)
        self.hand(50, "view", "RIDGE_FRONT", "write")
        self.hand(50, "poke", "RIDGE_FRONT", 0, "0x52494447")
        self.hand(2500, "peek", "RIDGE_FRONT", 4)
        (self.unit.folder / "standin.txt").write_text("\n".join(self.unit.lines) + "\n", encoding="utf-8")
        running = subprocess.Popen([str(support.STANDIN), "--unit", str(self.unit.folder), "--job", "copy", "--wait-ms", "100"], stdout=subprocess.PIPE)
        try:
            found, bare = None, None
            for _ in range(100):
                found = kernel.OpenFileMappingW(6, 0, f"RIDGE_FRONT-{self.tag()}")
                if found:
                    break
                time.sleep(0.02)
            bare = kernel.OpenFileMappingW(6, 0, "RIDGE_FRONT")
            self.assertTrue(found, "this PC has no shared memory by the name with the made-up unit's tag")
            self.assertFalse(bare, "this PC has shared memory by the bare name")
            view = kernel.MapViewOfFile(ctypes.c_void_p(found), 6, 0, 0, 8)
            self.assertTrue(view)
            for _ in range(100):
                if ctypes.c_uint32.from_address(view).value == 0x52494447:
                    break
                time.sleep(0.02)
            self.assertEqual(ctypes.c_uint32.from_address(view).value, 0x52494447)   # what the program wrote is seen from outside it
            ctypes.c_uint32.from_address(view + 4).value = 0x00C0FFEE                 # and what is written from outside, the program sees
            log = running.communicate(timeout=60)[0].decode("utf-8", "replace")
        finally:
            running.kill()
        self.assertIn("stand-in: try 1: peek RIDGE_FRONT 4: c0ffee", log)
        self.assertNotIn("VIOLATION", log)

    def test_two_copies_of_the_program_against_one_made_up_unit_share_it_and_the_first_asking_makes_it(self):
        # The first copy has the made-up car and runs the hands 1 to 4; any other copy runs the hands 5 to 8.
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
        self.unit.stick(plan="file \\SD\\PartNumber\\PartNumber3.bin\npause 30\n")
        self.hand(50, "open", "memory", "RIDGE_FRONT", 0x1000)
        self.hand(50, "open", "lock", "RIDGE_KEEPER")
        self.hand(50, "take", "RIDGE_KEEPER", 100)
        self.hand(50, "view", "RIDGE_FRONT", "write")
        self.hand(50, "poke", "RIDGE_FRONT", 0, 7)
        self.hand(2600, "peek", "RIDGE_FRONT", 4)
        self.hand(2600, "release", "RIDGE_KEEPER")
        self.hand(100, "open", "memory", "RIDGE_FRONT", 0x1000, which=5)
        self.hand(100, "open", "lock", "RIDGE_KEEPER", which=5)
        self.hand(100, "take", "RIDGE_KEEPER", 50, which=5)            # the first copy has it
        self.hand(100, "view", "RIDGE_FRONT", "read", which=5)
        self.hand(100, "peek", "RIDGE_FRONT", 0, which=5)
        self.hand(110, "unview", "RIDGE_FRONT", which=5)
        self.hand(110, "view", "RIDGE_FRONT", "write", which=5)
        self.hand(110, "poke", "RIDGE_FRONT", 4, 9, which=5)
        (self.unit.folder / "standin.txt").write_text("\n".join(self.unit.lines) + "\n", encoding="utf-8")
        command = [str(support.STANDIN), "--unit", str(self.unit.folder), "--job", "copy", "--wait-ms", "100"]
        first = subprocess.Popen(command, stdout=subprocess.PIPE)
        time.sleep(1.0)
        second = subprocess.Popen(command, stdout=subprocess.PIPE)
        try:
            one = first.communicate(timeout=60)[0].decode("utf-8", "replace")
            two = second.communicate(timeout=60)[0].decode("utf-8", "replace")
        finally:
            first.kill()
            second.kill()
        self.assertEqual(self.tried(one), ["open memory RIDGE_FRONT: a handle, last error 0", "open lock RIDGE_KEEPER: a handle, last error 0",
                                           "take RIDGE_KEEPER: 0", "view RIDGE_FRONT to write: a view", "poke RIDGE_FRONT 0 7", "peek RIDGE_FRONT 4: 9",
                                           "release RIDGE_KEEPER: 1"])
        self.assertEqual(self.tried(two, 5), ["open memory RIDGE_FRONT: a handle, last error 183", "open lock RIDGE_KEEPER: a handle, last error 183",
                                              "take RIDGE_KEEPER: 102", "view RIDGE_FRONT to read: a view", "peek RIDGE_FRONT 0: 7", "unview RIDGE_FRONT: 1",
                                              "view RIDGE_FRONT to write: a view", "poke RIDGE_FRONT 4 9"])
        self.assertEqual(self.tried(one, 5) + self.tried(two, 1), [])
        self.assertIn("stand-in: unit: the made-up car's own programs live with this copy of the program", one)
        self.assertNotIn("the made-up car's own programs live with this copy", two)
        self.assertNotIn("VIOLATION", one + two)

    def test_the_stand_in_itself_writes_into_such_a_piece_at_a_time_the_description_names(self):
        # A made-up face for a run in which only one copy of the program runs: the words another copy would write.
        self.unit.own("RIDGE_FRONT", 0x1000)
        self.unit.at(100, "own", "RIDGE_FRONT", "8", "1,0x356")
        self.unit.at(400, "own", "RIDGE_FRONT", "8", "0")
        self.hand(50, "open", "memory", "RIDGE_FRONT", 0x1000)
        self.hand(50, "view", "RIDGE_FRONT", "read")
        self.hand(60, "peek", "RIDGE_FRONT", 8)
        self.hand(250, "peek", "RIDGE_FRONT", 8)
        self.hand(250, "peek", "RIDGE_FRONT", 0xC)
        self.hand(550, "peek", "RIDGE_FRONT", 8)
        log = self.calm(700)
        self.assertEqual(self.tried(log), ["open memory RIDGE_FRONT: a handle, last error 183", "view RIDGE_FRONT to read: a view", "peek RIDGE_FRONT 8: 0",
                                           "peek RIDGE_FRONT 8: 1", "peek RIDGE_FRONT c: 356", "peek RIDGE_FRONT 8: 0"])
        self.assertEqual(self.said(log, "own"), ["2 words are written into the program's own shared memory RIDGE_FRONT, up to 10, as another copy of the program "
                                                 "would write them", "1 words are written into the program's own shared memory RIDGE_FRONT, up to c, as another "
                                                 "copy of the program would write them"])


class Waiting(Model):
    """What a wait on a lock or an event of the car's answers."""

    def test_a_lock_that_is_free_is_given_and_one_a_thread_of_the_cars_has_is_not(self):
        self.unit.named("lock", "CAR_LOCK")
        self.unit.holds("CAR_LOCK", 200, 300)
        self.hand(50, "open", "lock", "CAR_LOCK")
        self.hand(60, "take", "CAR_LOCK", 20)
        self.hand(70, "take", "CAR_LOCK", 20)           # once more, by the thread that has it
        self.hand(80, "release", "CAR_LOCK")
        self.hand(80, "release", "CAR_LOCK")
        self.hand(80, "release", "CAR_LOCK")            # it does not have it any more
        self.hand(300, "take", "CAR_LOCK", 20)          # a thread of the car's has it now
        self.hand(320, "take", "CAR_LOCK", 2000)        # and lets go within the time
        self.hand(600, "release", "CAR_LOCK")
        log = self.calm(800)
        self.assertEqual(self.tried(log)[1:], ["take CAR_LOCK: 0", "take CAR_LOCK: 0", "release CAR_LOCK: 1", "release CAR_LOCK: 1", "release CAR_LOCK: 0",
                                               "take CAR_LOCK: 102", "take CAR_LOCK: 0", "release CAR_LOCK: 1"])
        self.assertLess(log.index("unit: the thread of the car's lets go of the lock CAR_LOCK"), log.rindex("take CAR_LOCK: 0"))

    def test_a_lock_whose_holder_ended_without_letting_go_is_given_with_the_answer_that_says_so(self):
        self.unit.named("lock", "LEFT_LOCK", "left")
        self.unit.named("lock", "DYING_LOCK")
        self.unit.holds("DYING_LOCK", 0, 300, dies=True)
        self.hand(50, "open", "lock", "LEFT_LOCK")
        self.hand(50, "open", "lock", "DYING_LOCK")
        self.hand(60, "take", "LEFT_LOCK", 20)
        self.hand(70, "release", "LEFT_LOCK")
        self.hand(80, "take", "LEFT_LOCK", 20)           # let go in order since: an ordinary lock again
        self.hand(90, "release", "LEFT_LOCK")
        self.hand(100, "take", "DYING_LOCK", 2000)       # waiting when its holder ends
        self.hand(500, "release", "DYING_LOCK")
        log = self.calm(700)
        self.assertEqual(self.tried(log)[2:], ["take LEFT_LOCK: 80", "release LEFT_LOCK: 1", "take LEFT_LOCK: 0", "release LEFT_LOCK: 1", "take DYING_LOCK: 80",
                                               "release DYING_LOCK: 1"])
        self.assertEqual(log.count("stand-in: unit: the program is given the lock LEFT_LOCK, which a thread that has ended had not let go"), 1)
        self.assertIn("stand-in: unit: the thread of the car's that had the lock DYING_LOCK has ended without letting go", log)

    def test_an_event_that_is_set_lets_one_wait_through_and_is_clear_again(self):
        self.unit.named("event", "CAR_EVENT", "set")
        self.unit.named("event", "STAYS", "manual", "set")
        self.hand(50, "open", "event", "CAR_EVENT")
        self.hand(50, "open", "event", "STAYS")
        self.hand(60, "wait", "CAR_EVENT", 20)
        self.hand(60, "wait", "CAR_EVENT", 20)
        self.hand(60, "set", "CAR_EVENT")
        self.hand(60, "reset", "CAR_EVENT")
        self.hand(60, "wait", "CAR_EVENT", 20)
        self.hand(60, "wait", "STAYS", 20)
        self.hand(60, "wait", "STAYS", 20)               # one that is not cleared by a wait stays set
        log = self.calm(300)
        self.assertEqual(self.tried(log)[2:], ["wait CAR_EVENT: 0", "wait CAR_EVENT: 102", "set CAR_EVENT: 1", "reset CAR_EVENT: 1", "wait CAR_EVENT: 102",
                                               "wait STAYS: 0", "wait STAYS: 0"])

    def test_an_event_with_several_waiters_lets_the_most_urgent_one_through_and_only_one(self):
        # The unit's rule, which the keeper's guard of the ring rests on: three wait, the event is set once, and the one
        # with the smallest number has it, though it came last. The next setting goes to the next most urgent.
        self.unit.named("event", "CAR_EVENT")
        for which, urgency, begins in ((1, 251, 100), (2, 200, 130), (3, 100, 160)):
            self.hand(50, "open", "event", "CAR_EVENT", which=which)
            if urgency != 251:
                self.hand(60, "urgency", urgency, which=which)
            self.hand(begins, "wait", "CAR_EVENT", 600, which=which)
        self.hand(300, "set", "CAR_EVENT", which=4)
        self.hand(450, "set", "CAR_EVENT", which=4)
        log = self.calm(1000)
        self.assertEqual(self.tried(log, 3)[-1], "wait CAR_EVENT: 0")
        self.assertEqual(self.tried(log, 2)[-1], "wait CAR_EVENT: 0")
        self.assertEqual(self.tried(log, 1)[-1], "wait CAR_EVENT: 102")          # two settings, two waiters let through
        self.assertLess(log.index("try 3: wait CAR_EVENT: 0"), log.index("try 2: wait CAR_EVENT: 0"))
        self.assertLess(log.index("try 4: set CAR_EVENT: 1"), log.index("try 3: wait CAR_EVENT: 0"))
        self.assertEqual(self.said(log, "unit").count("a thread of the program sets its urgency to 100"), 1)

    def test_among_waiters_that_are_as_urgent_as_each_other_the_one_that_waited_first_is_let_through(self):
        self.unit.named("event", "CAR_EVENT")
        for which, begins in ((1, 160), (2, 100), (3, 130)):
            self.hand(50, "open", "event", "CAR_EVENT", which=which)
            self.hand(begins, "wait", "CAR_EVENT", 500, which=which)
        self.hand(300, "set", "CAR_EVENT", which=4)
        log = self.calm(900)
        self.assertEqual([self.tried(log, which)[-1] for which in (1, 2, 3)], ["wait CAR_EVENT: 102", "wait CAR_EVENT: 0", "wait CAR_EVENT: 102"])

    def test_a_lock_is_handed_to_the_most_urgent_of_those_that_wait_for_it(self):
        self.unit.named("lock", "CAR_LOCK")
        self.unit.holds("CAR_LOCK", 0, 300)
        for which, urgency, begins in ((1, 251, 100), (2, 90, 150)):
            self.hand(50, "open", "lock", "CAR_LOCK", which=which)
            if urgency != 251:
                self.hand(60, "urgency", urgency, which=which)
            self.hand(begins, "take", "CAR_LOCK", 2000, which=which)
            self.hand(begins + 1, "sleep", 100, which=which)
            self.hand(begins + 2, "release", "CAR_LOCK", which=which)
        code, log, out = self.waiting(900)
        self.assertLess(log.index("try 2: take CAR_LOCK: 0"), log.index("try 1: take CAR_LOCK: 0"))
        self.assertLess(log.index("try 2: release CAR_LOCK: 1"), log.index("try 1: take CAR_LOCK: 0"))

    def test_an_urgency_the_unit_does_not_have_is_refused(self):
        self.hand(50, "urgency", 256)
        self.hand(50, "urgency", 0)
        log = self.calm(300)
        self.assertEqual(self.tried(log), ["urgency 256: 0", "urgency 0: 1"])

    def test_an_event_of_the_cars_may_be_set_and_cleared_and_told_nothing_else(self):
        self.unit.named("event", "CAR_EVENT")
        self.hand(50, "open", "event", "CAR_EVENT")
        self.hand(60, "pulse", "CAR_EVENT")
        code, log, out = self.waiting(300)
        self.assertEqual(self.violations(log), ["an event of the car's was told something else than to be set or to be cleared: CAR_EVENT"])
        self.assertEqual(self.tried(log)[-1], "pulse CAR_EVENT: 0")


class LocksOfTheCar(Model):
    """What the stand-in holds a program to while it has a lock of the car's."""

    def test_a_lock_of_the_cars_still_held_when_the_program_ends_is_a_violation(self):
        self.unit.named("lock", "CAR_LOCK")
        self.hand(50, "open", "lock", "CAR_LOCK")
        self.hand(60, "take", "CAR_LOCK", 20)
        code, log, out = self.waiting(300)
        self.assertEqual(self.violations(log), ["the program still held the lock CAR_LOCK of the car's when it ended"])

    def test_closing_the_last_handle_to_a_lock_that_is_held_is_a_violation(self):
        self.unit.named("lock", "CAR_LOCK")
        self.hand(50, "open", "lock", "CAR_LOCK")
        self.hand(60, "take", "CAR_LOCK", 20)
        self.hand(70, "close", "CAR_LOCK")
        code, log, out = self.waiting(300)
        self.assertEqual(self.violations(log)[0], "the program closed its last handle to the lock CAR_LOCK while it still held the lock")

    def test_nothing_that_can_take_time_is_done_under_a_lock_of_the_cars(self):
        for step, how in ((("sleep", 5), "slept"), (("scribble",), "wrote to a file"), (("take", "OTHER_LOCK", 50), "waited for something")):
            with self.subTest(how=how):
                self.setUp()
                self.unit.named("lock", "CAR_LOCK")
                self.unit.named("lock", "OTHER_LOCK")
                self.hand(50, "open", "lock", "CAR_LOCK")
                self.hand(50, "open", "lock", "OTHER_LOCK")
                self.hand(60, "take", "CAR_LOCK", 20)
                self.hand(70, *step)
                if step[0] == "take":
                    self.hand(75, "release", "OTHER_LOCK")
                self.hand(80, "release", "CAR_LOCK")
                code, log, out = self.waiting(300)
                self.assertEqual(self.violations(log), [f"the program {how} while it held the lock CAR_LOCK of the car's: nothing that can take time is done under "
                                                        "such a lock"])
                self.unit.close()

    def test_the_same_steps_without_the_lock_are_nobodys_business(self):
        self.unit.named("lock", "CAR_LOCK")
        self.unit.named("lock", "OTHER_LOCK")
        self.hand(50, "open", "lock", "CAR_LOCK")
        self.hand(50, "open", "lock", "OTHER_LOCK")
        self.hand(60, "take", "CAR_LOCK", 20)
        self.hand(60, "take", "CAR_LOCK", 0)             # once more by the thread that has it: no waiting
        self.hand(60, "release", "CAR_LOCK")
        self.hand(60, "release", "CAR_LOCK")
        self.hand(70, "sleep", 5)
        self.hand(70, "scribble")
        self.hand(70, "take", "OTHER_LOCK", 50)
        self.hand(80, "release", "OTHER_LOCK")
        self.calm(300)


class SharedMemoryThatLives(Model):
    """A named piece has one memory: seen through a view, and through a made-up program's handle where that program
    has it."""

    AT, END = 0x60510000, 0x60512000

    def a_piece(self) -> None:
        self.unit.program(P, "DiPO.exe", readable=[(0x11000, 0x30000)], extent=0x20000)
        self.unit.library(P, "coredll.dll", 0x40000000, 0x3000)
        self.unit.named("memory", "CAR_MEMORY", 0x1800)
        self.unit.put("CAR_MEMORY", 0x10, 0x11223344, 7)
        self.unit.mapped(P, self.AT, self.END, named="CAR_MEMORY")
        self.hand(50, "open", "memory", "CAR_MEMORY")

    def test_what_the_description_puts_in_it_is_read_through_a_view_and_through_the_programs_handle(self):
        self.a_piece()
        self.hand(60, "view", "CAR_MEMORY", "read")
        self.hand(60, "peek", "CAR_MEMORY", 0x10)
        self.hand(60, "peek", "CAR_MEMORY", 0x14)
        self.hand(60, "read", P, self.AT + 0x10)
        self.hand(60, "read", P, self.AT + 0x1800)          # behind the piece, in its last page: noughts
        log = self.calm(300)
        self.assertEqual(self.tried(log)[2:], ["peek CAR_MEMORY 10: 11223344", "peek CAR_MEMORY 14: 7", f"read d000001 {self.AT + 0x10:x}: 1, 11223344",
                                               f"read d000001 {self.AT + 0x1800:x}: 1, 0"])

    def test_what_is_written_through_a_view_is_what_a_read_through_the_programs_handle_finds(self):
        self.a_piece()
        self.hand(60, "view", "CAR_MEMORY", "write")
        self.hand(60, "poke", "CAR_MEMORY", 0x20, "0xCAFE")
        self.hand(60, "read", P, self.AT + 0x20)
        self.hand(60, "unview", "CAR_MEMORY")
        self.hand(60, "close", "CAR_MEMORY")
        log = self.calm(300)
        self.assertEqual(self.tried(log)[-3:], [f"read d000001 {self.AT + 0x20:x}: 1, cafe", "unview CAR_MEMORY: 1", "close CAR_MEMORY: 1"])
        self.assertIn("stand-in: unit: the program has a view of CAR_MEMORY that it can read and write", log)
        self.assertIn("stand-in: unit: the program lets go of a view of CAR_MEMORY", log)

    def test_a_copy_of_the_piece_made_by_a_plan_holds_what_the_piece_held_then(self):
        self.a_piece()
        self.hand(60, "view", "CAR_MEMORY", "write")
        self.hand(60, "poke", "CAR_MEMORY", 0x20, "0xCAFE")
        log = self.calm(100, plan=f"shared DiPO.exe {self.AT:x} {self.END:x}\n")
        copy = (self.out / "memory" / f"DiPO.exe.shared-{P:08x}-at-{self.AT:x}-for-2000.bin").read_bytes()
        self.assertEqual(struct.unpack_from("<2I", copy, 0x10), (0x11223344, 7))
        self.assertEqual(struct.unpack_from("<I", copy, 0x20), (0xCAFE,))
        self.assertEqual(copy[0x24:], bytes(0x2000 - 0x24))

    def test_a_view_asked_for_to_read_cannot_be_written(self):
        self.a_piece()
        self.hand(60, "view", "CAR_MEMORY", "read")
        self.hand(70, "poke", "CAR_MEMORY", 0x20, "0xCAFE")
        self.hand(80, "peek", "CAR_MEMORY", 0x20)            # never reached
        code, log, out = self.waiting(300)
        self.assertEqual(self.tried(log)[-1], "poke CAR_MEMORY 20 cafe")
        self.assertIn("FAULT of kind c0000005", log)         # the program's own guard has it, as it would on the unit
        self.assertEqual(code, 3)

    def test_a_view_is_of_the_whole_piece_from_its_beginning_and_of_nothing_more(self):
        self.a_piece()
        self.hand(60, "view", "CAR_MEMORY", "write")
        log = self.calm(300)
        self.assertEqual(self.tried(log)[-1], "view CAR_MEMORY to write: a view")

    def test_a_write_through_the_programs_handle_lands_in_the_piece_where_the_test_names_the_place(self):
        self.a_piece()
        self.unit.place(P, self.AT + 0x30, 4)
        self.unit.expects_writes(P, self.AT, self.END)
        self.hand(60, "view", "CAR_MEMORY", "read")
        self.hand(60, "write", P, self.AT + 0x30, 4, "0xBEEF")
        self.hand(60, "peek", "CAR_MEMORY", 0x30)
        log = self.calm(300)
        self.assertEqual(self.tried(log)[-2:], [f"write d000001 {self.AT + 0x30:x}: 1", "peek CAR_MEMORY 30: beef"])
        self.assertIn(f"stand-in: a word is written into shared memory through DiPO.exe (0d000001) at {self.AT + 0x30:x}: beef", log)

    def test_a_write_through_the_programs_handle_into_shared_memory_that_no_place_names_stays_a_violation(self):
        self.a_piece()
        self.unit.expects_writes(P, self.AT, self.END)
        self.hand(60, "write", P, self.AT + 0x30, 4, "0xBEEF")
        code, log, out = self.waiting(300)
        self.assertEqual(self.violations(log), ["a write outside the part of the addresses a program has for itself: DiPO.exe"])


class BytesOfAFile(Model):
    """`bytes`: what a file holds stands in a made-up program's memory (the code of the phone program)."""

    def test_the_code_stands_where_the_line_puts_it_and_a_planted_word_stands_over_it(self):
        code = support.made_up_code()
        self.unit.program(P, "DiPO.exe", readable=[(0x11000, 0x46000)], extent=0xC6000)
        self.unit.library(P, "coredll.dll", 0x40000000, 0x3000)
        self.unit.bytes_at(P, support.PHONE_CODE_FROM, code)
        self.unit.plant(P, 0x20000, 0x12345678)
        self.hand(50, "read", P, support.PHONE_CODE_FROM)
        self.hand(50, "read", P, support.PHONE_CODE_TO - 4)
        self.hand(50, "read", P, 0x20000)
        self.hand(50, "read", P, support.PHONE_CODE_TO)                 # behind the file: the formula again
        log = self.calm(100, plan="range DiPO.exe 1e000 38000\n")
        words = struct.unpack(f"<{len(code) // 4}I", code)
        after = struct.unpack("<I", bytes(support.pattern(P, support.PHONE_CODE_TO + i) for i in range(4)))[0]
        self.assertEqual(self.tried(log), [f"read d000001 1e000: 1, {words[0]:x}", f"read d000001 37ffc: 1, {words[-1]:x}", "read d000001 20000: 1, 12345678",
                                           f"read d000001 38000: 1, {after:x}"])
        # The copy a plan makes of that stretch is the file with the planted word in it; the checksum the build is known
        # by is the one the code was made for until that word stood there.
        copy = support.memory_file(self.out, "DiPO.exe", P, 0x1E000, 0x1A000).read_bytes()
        self.assertEqual(copy, self.unit.image(P, 0x1E000, 0x1A000)[0])
        self.assertEqual(copy[:0x2000], code[:0x2000])
        self.assertEqual(struct.unpack_from("<I", copy, 0x2000)[0], 0x12345678)
        self.assertEqual(support.sum_of_words(code), support.PHONE_BUILD)
        self.assertNotEqual(support.sum_of_words(copy), support.PHONE_BUILD)


# ---- layer 1: the video ring ----

class TheRing(Model):
    """The ring through which the phone program hands the video on: its writer, and the car's own player as the reader
    that takes."""

    def a_ring(self, *sizes: tuple[int, int], player: bool = True, every: int = 30, count: int = 4, size: int = 200, **how) -> None:
        self.unit.program(P, "DiPO.exe", readable=[(0x11000, 0x30000)], extent=0x20000)
        self.unit.library(P, "coredll.dll", 0x40000000, 0x3000)
        self.unit.ring()
        self.unit.mapped(P, RING_AT, RING_END, named=RING[0])
        if player:
            self.unit.player(**how)
        self.streams = {}
        for w, h in sizes:
            self.streams[(w, h)] = support.stream_of(w, h, count, size=size)
            self.unit.pictures(w, h, self.streams[(w, h)], every=every)

    def open_ring(self, at: int = 50, which: int = 1, how: str = "write") -> None:
        self.hand(at, "open", "memory", RING[0], which=which)
        self.hand(at, "open", "lock", RING[1], which=which)
        self.hand(at, "open", "event", RING[2], which=which)
        self.hand(at, "view", RING[0], how, which=which)

    def peeks(self, log: str, hand: int = 1) -> list[int]:
        return [int(v, 16) for v in re.findall(rf"stand-in: try {hand}: peek {RING[0]} [0-9a-f]+: ([0-9a-f]+)", log)]

    @staticmethod
    def room(pictures: list[tuple[int, bytes]]) -> int:
        """What those pictures take in the ring: twelve bytes for each time, and each picture with its length, to whole words."""
        return sum(12 + 4 + (len(p) + 3 & ~3) for _, p in pictures)

    def test_the_ring_is_there_with_its_mark_and_nothing_in_it(self):
        self.a_ring()
        self.open_ring(how="read")
        for at in (0, PUT, GOT, USED, READERS, STOP):
            self.hand(60, "peek", RING[0], at)
        self.hand(60, "read", P, RING_AT)                      # and it is found in the phone program's memory, as the keeper finds it first
        log = self.calm(200)
        self.assertEqual(self.peeks(log), [support.RING_MARK, 0, 0, 0, 1, 0])
        self.assertIn(f"stand-in: try 1: read d000001 {RING_AT:x}: 1, {support.RING_MARK:x}", log)
        self.assertEqual(self.tried(log)[:3], [f"open memory {RING[0]}: a handle, last error 183", f"open lock {RING[1]}: a handle, last error 183",
                                               f"open event {RING[2]}: a handle, last error 183"])

    def test_the_writer_puts_each_picture_in_as_a_record_of_its_time_and_a_record_of_itself(self):
        # Shown by the program's own reading of a ring (src/ring.c, the PC build's --ring) over a copy of the made-up
        # ring that a plan line takes through the phone program's handle: it finds every picture, whole, with its time.
        if not support.PC.exists():
            self.skipTest("build first: python app/build.py pc")
        self.a_ring(OURS, player=False, count=6)
        self.unit.at(100, "stream", *OURS)
        log = self.calm(500, plan=f"shared DiPO.exe {RING_AT:x} {RING_END:x}\n")
        copy = (self.out / "memory" / f"DiPO.exe.shared-{P:08x}-at-{RING_AT:x}-for-71000.bin").read_bytes()
        drawn = self.streams[OURS]
        mark, put, got, used, readers, stop = struct.unpack_from("<6I", copy)
        self.assertEqual((mark, put, got, used, readers, stop), (support.RING_MARK, self.room(drawn), 0, self.room(drawn), 1, 0))
        with tempfile.TemporaryDirectory() as folder:
            (Path(folder) / "00.bin").write_bytes(copy)
            code, read, _ = support.run("--ring", folder, "--ring-from", "0")
        found = re.findall(r"ring: a picture of (\d+) bytes at ([0-9a-f]+), time (\d+) \d+, sum ([0-9a-f]{8}): lengths made start codes", read)
        self.assertEqual([(int(n), int(t), int(s, 16)) for n, _, t, s in found], [(len(p), t, support.sum_of(p)) for t, p in drawn])
        self.assertIn("its parameter set: 748 by 856", read)
        self.assertEqual(len(self.said(log, "ring")), 1 + 6 + 1)
        self.assertEqual(self.said(log, "ring")[0], "a stream begins: pictures of 748 by 856 from pictures-748x856.bin, one every 30 ms")
        self.assertEqual(self.said(log, "ring")[-1], "6 pictures were written and 0 left out")

    def test_what_waits_is_counted_up_by_the_writer_and_down_by_the_player(self):
        for player in (False, True):
            with self.subTest(player=player):
                self.setUp()
                self.a_ring(CAR, player=player)
                self.unit.at(100, "stream", *CAR)
                self.open_ring(how="read")
                for at in (PUT, GOT, USED, READERS):
                    self.hand(400, "peek", RING[0], at)
                log = self.calm(500)
                room = self.room(self.streams[CAR])
                self.assertEqual(self.peeks(log), [room, room, 0, 2] if player else [room, 0, room, 1])
                self.unit.close()

    def test_the_player_says_what_it_was_handed_and_loads_the_stream_at_its_first_picture(self):
        self.a_ring(CAR)
        self.unit.at(100, "stream", *CAR)
        log = self.calm(400)
        drawn = self.streams[CAR]
        self.assertEqual(self.said(log, "player"), ["has the ring open and waits on its event with urgency 251",
                                                    f"is handed picture 1: {len(drawn[0][1])} bytes, 748 by 480, time 1000", "loads the stream"]
                         + [f"is handed picture {i + 1}: {len(p)} bytes, 748 by 480, time {t}" for i, (t, p) in enumerate(drawn) if i]
                         + ["was handed 4 pictures, 0 of them large; the ring's event let it through 4 times; 0 times it found no record at its place"])
        self.assertNotIn("LARGE", log)

    def test_a_large_picture_handed_to_the_player_is_counted_and_said_loudly(self):
        self.a_ring(OURS, count=3)
        self.unit.at(100, "stream", *OURS)
        log = self.calm(400)
        self.assertEqual(log.count("stand-in: player: HANDED A LARGE PICTURE (748 by 856, picture "), 3)
        self.assertIn("HANDED A LARGE PICTURE (748 by 856, picture 1): the car's own player was to be handed none", log)
        self.assertIn("stand-in: player: was handed 3 pictures, 3 of them large;", log)
        self.assertIn("stand-in: player: loads the stream", log)      # as the car's own did in our visits

    def test_a_player_that_chokes_on_a_large_picture_loads_nothing_and_reads_nothing_more(self):
        self.a_ring(OURS, count=3, chokes=True)
        self.unit.at(100, "stream", *OURS)
        log = self.calm(400)
        self.assertIn("stand-in: player: cannot load a stream of pictures of that size: it reads nothing more", log)
        self.assertNotIn("loads the stream", log)
        self.assertIn("stand-in: player: was handed 1 pictures, 1 of them large;", log)

    def test_when_the_stream_is_taken_down_the_stop_word_is_set_and_the_player_ends_once_the_ring_is_empty(self):
        self.a_ring(CAR, OURS)
        self.unit.at(100, "stream", *CAR)
        self.unit.at(300, "stream", "ends")
        self.unit.at(400, "stream", *OURS)
        self.open_ring(how="read")
        self.hand(350, "peek", RING[0], STOP)
        self.hand(350, "peek", RING[0], READERS)
        self.hand(600, "peek", RING[0], STOP)
        log = self.calm(700)
        self.assertEqual(self.peeks(log), [1, 1, 0])
        self.assertLess(log.index("ring: the stream is taken down: nothing more is written, and the stop word is set"),
                        log.index("player: ends: the ring is empty and its stop word is set"))
        self.assertEqual(log.count("stand-in: player: loads the stream"), 2)      # each stream is loaded anew
        self.assertEqual(log.count("stand-in: player: has the ring open"), 2)

    def test_a_stream_of_a_size_no_pictures_are_prepared_for_is_not_handed_on(self):
        self.a_ring(CAR)
        self.unit.at(100, "stream", *OURS)
        log = self.calm(300)
        self.assertIn('stand-in: ring: no pictures are prepared for 748 by 856 (a "pictures" line): no stream is handed on', log)

    def test_when_the_ring_is_full_the_writer_waits_for_the_player_and_then_leaves_the_picture_out(self):
        # Five pictures of 100,000 bytes for a ring of 460,800 and a player that takes nothing: four go in.
        self.a_ring(OURS, count=5, size=100_000, every=10, stuck=True)
        self.unit.writer(full_wait=120)
        self.unit.at(100, "stream", *OURS)
        log = self.calm(600)
        self.assertEqual(log.count("stand-in: ring: picture "), 5)
        self.assertEqual(len(re.findall(r"ring: picture \d is written", log)), 4)
        self.assertIn("stand-in: ring: the writer waits: the ring is full (", log)
        waited = int(re.search(r"ring: picture 5 is DROPPED: the ring was full for (\d+) ms", log).group(1))
        self.assertGreaterEqual(waited, 120)
        self.assertIn("stand-in: ring: 4 pictures were written and 1 left out", log)
        self.assertIn("stand-in: player: was handed 0 pictures", log)

    def test_a_slow_player_keeps_the_writer_waiting_and_loses_nothing(self):
        self.a_ring(OURS, count=6, size=100_000, every=5, slow=40)
        self.unit.at(100, "stream", *OURS)
        log = self.calm(900)
        self.assertIn("stand-in: ring: 6 pictures were written and 0 left out", log)
        self.assertIn("stand-in: player: was handed 6 pictures", log)
        self.assertIn("stand-in: ring: the writer waits: the ring is full (", log)

    def test_a_writer_that_halts_leaves_a_length_in_the_ring_before_its_data(self):
        # The writer's place stands four bytes behind a picture's length, and what waits does not count the picture yet.
        self.a_ring(CAR, player=False, count=1)
        self.unit.writer(halts=300)
        self.unit.at(100, "stream", *CAR)
        self.open_ring(how="read")
        for when in (250, 550):
            self.hand(when, "peek", RING[0], PUT)
            self.hand(when, "peek", RING[0], USED)
        self.hand(550, "peek", RING[0], support.RING_HEAD + 12)
        log = self.calm(700)
        length = len(self.streams[CAR][0][1])
        self.assertEqual(self.peeks(log), [16, 12, self.room(self.streams[CAR]), self.room(self.streams[CAR]), length])


class TheRingsRule(TheRing):
    """What the stand-in holds a program to in the ring: it may change `got` and `used` and nothing else, and those only
    while it has the ring's lock."""

    def guard(self, urgency: int | None, rounds: int, at: int = 60) -> None:
        """A hand that does what the keeper's guard does: it waits on the ring's event and, under the lock, declares the
        ring empty (got made equal to put, used made nought)."""
        if urgency is not None:
            self.hand(at, "urgency", urgency)
        for _ in range(rounds):
            self.hand(at, "wait", RING[2], 1000)
            self.hand(at, "take", RING[1], 1000)
            self.hand(at, "carry", RING[0], PUT, GOT)
            self.hand(at, "poke", RING[0], USED, 0)
            self.hand(at, "release", RING[1])

    def test_a_waiter_more_urgent_than_the_player_is_let_through_first_and_the_player_is_handed_nothing(self):
        self.a_ring(OURS, count=3)
        self.unit.at(100, "stream", *OURS)
        self.open_ring()
        self.guard(100, 3)
        log = self.calm(500)
        self.assertIn("stand-in: player: was handed 0 pictures, 0 of them large; the ring's event let it through 0 times", log)
        self.assertNotIn("LARGE", log)
        self.assertEqual(log.count("stand-in: ring: the program has made got "), 3)
        self.assertIn("stand-in: ring: the program has made used 0 under the ring's lock (it was f4)", log)
        self.assertNotIn("loads the stream", log)

    def test_with_a_writer_that_sets_the_event_for_each_record_such_a_waiter_can_come_too_late_for_the_second(self):
        # Not known of the car's own writer, so the made-up one can be told to do it: the event is set for the record
        # of the time and again for the picture, a moment apart. A waiter that is slow over the first is not waiting
        # at the second, and the player is let through: here the hand sleeps a little under no lock to be that slow.
        self.a_ring(OURS, count=1)
        self.unit.writer(apart=True)
        self.unit.at(100, "stream", *OURS)
        self.open_ring()
        self.hand(60, "urgency", 100)
        self.hand(60, "wait", RING[2], 1000)
        self.hand(60, "sleep", 60)
        log = self.calm(400)
        self.assertEqual(self.tried(log)[-1], f"wait {RING[2]}: 0")
        self.assertIn("stand-in: player: HANDED A LARGE PICTURE", log)
        self.assertIn("the ring's event let it through 1 times", log)

    def test_a_waiter_no_more_urgent_than_the_player_comes_behind_it(self):
        # The player has waited since the stream began; the hand begins to wait later, as urgent as the player and no more.
        self.a_ring(OURS, count=1)
        self.unit.at(100, "stream", *OURS)
        self.unit.at(300, "stream", "ends")      # one more setting of the event: that one is the hand's
        self.open_ring()
        self.hand(60, "sleep", 100)
        self.guard(None, 1, at=180)
        log = self.calm(500)
        self.assertIn("stand-in: player: HANDED A LARGE PICTURE", log)
        self.assertIn("stand-in: player: was handed 1 pictures, 1 of them large", log)

    def test_got_and_used_changed_without_the_lock_are_a_violation_that_names_the_word(self):
        for at, word in ((GOT, "got"), (USED, "used")):
            with self.subTest(word=word):
                self.setUp()
                self.a_ring(CAR, player=False)
                self.open_ring()
                self.hand(60, "poke", RING[0], at, 16)
                self.unit.at(150, "stream", *CAR)       # the writer's next step finds it
                code, log, out = self.waiting(300)
                self.assertEqual(self.violations(log), [f"{word} of the video ring was changed while the program did not hold the ring's lock: it was 0 and is 10"])
                self.unit.close()

    def test_what_was_written_without_the_lock_is_found_when_the_lock_is_taken_and_when_the_program_ends(self):
        for takes in (True, False):
            with self.subTest(takes=takes):
                self.setUp()
                self.a_ring(player=False)
                self.open_ring()
                self.hand(60, "poke", RING[0], GOT, 16)
                if takes:
                    self.hand(70, "take", RING[1], 100)
                    self.hand(70, "poke", RING[0], USED, 0)       # the same number as before: nothing to say
                    self.hand(70, "release", RING[1])
                code, log, out = self.waiting(300)
                self.assertEqual(self.violations(log), ["got of the video ring was changed while the program did not hold the ring's lock: it was 0 and is 10"])
                self.unit.close()

    def test_any_other_word_of_the_ring_changed_is_a_violation_that_names_it_lock_or_no_lock(self):
        for at, word in ((0, "its mark"), (PUT, "put"), (READERS, "its count of readers"), (STOP, "its stop word"), (support.RING_HEAD + 0x40, "its data at 40")):
            for locked in (True, False):
                with self.subTest(word=word, locked=locked):
                    self.setUp()
                    self.a_ring(player=False)
                    self.open_ring()
                    if locked:
                        self.hand(60, "take", RING[1], 100)
                    self.hand(60, "peek", RING[0], at)
                    self.hand(60, "poke", RING[0], at, 5)
                    if locked:
                        self.hand(60, "release", RING[1])
                    code, log, out = self.waiting(300)
                    was = self.peeks(log)[0]
                    self.assertEqual(self.violations(log), [f"the program changed {word} of the video ring (it was {was:x} and is 5): it may change got and "
                                                            "used, and nothing else" if locked else
                                                            f"{word} of the video ring was changed while the program did not hold the ring's lock: it was {was:x} "
                                                            "and is 5"])
                    self.unit.close()

    def test_a_ring_declared_empty_at_a_place_that_is_no_record_makes_the_player_stray(self):
        # What the player then does in a car is not known; here it says so and reads nothing more.
        self.a_ring(CAR, count=2, every=150)
        self.unit.at(100, "stream", *CAR)
        self.open_ring()
        self.hand(180, "take", RING[1], 100)
        self.hand(180, "poke", RING[0], GOT, 8)         # in the middle of the first record
        self.hand(180, "release", RING[1])
        log = self.calm(500)
        self.assertIn("stand-in: player: FINDS NO RECORD of the phone program's at its place 8, though ", log)
        self.assertIn("1 times it found no record at its place", log)

    def test_a_write_through_the_phone_programs_handle_is_held_to_the_same_rule(self):
        self.a_ring(player=False)
        self.unit.place(P, RING_AT + GOT, 4)
        self.unit.place(P, RING_AT + PUT, 4)
        self.unit.expects_writes(P, RING_AT, RING_AT + 0x18)
        self.open_ring(how="read")
        self.hand(60, "take", RING[1], 100)
        self.hand(60, "write", P, RING_AT + GOT, 4, 16)
        self.hand(60, "release", RING[1])
        self.hand(70, "write", P, RING_AT + PUT, 4, 16)
        code, log, out = self.waiting(300)
        self.assertIn("stand-in: ring: the program has made got 10 under the ring's lock (it was 0)", log)
        self.assertEqual(self.violations(log), ["put of the video ring was changed while the program did not hold the ring's lock: it was 0 and is 10"])


# ---- layer 2: the phone program that behaves, the queue of calls, the home screen ----

PP = support.PhoneProgram
SCREEN, INPUT, CLIENT = PP.SCREEN, PP.INPUT, PP.CLIENT
OWNER, OWN_WORD, AS_IT_WAS = SCREEN + 0x1C, SCREEN + 0x58, SCREEN + 0x5C
TOUCHES, SPEECH = INPUT + 0x38, INPUT + 0x40
TAKES = "the car takes the screen"
BORROWS_FOR_GOOD = "the car borrows the screen, never to be asked for it back"
BORROWS = "the car borrows the screen until the user asks for it"
GIVES_BACK = "the car gives back what it borrowed"
ASKED = "stand-in: phone-program: ASKS THE PHONE FOR ITS SCREEN"
PAGE = "stand-in: phone-program: ASKS THE HOME SCREEN FOR THE CAR'S OWN PHONE PAGE"


class Car(Model):
    """A made-up unit with the car's phone program, and by default the home screen and a phone."""

    def a_car(self, home: bool = True, phone: bool = True, deaf: bool = False, steps: tuple | None = None, patience: int | None = None,
              gaps: tuple | None = None, **start) -> support.PhoneProgram:
        self.pp = PP(self.unit, **start)
        if home:
            self.pp.home(patience=patience, gaps=gaps)
        if phone:
            self.pp.phone(deaf=deaf, steps=steps)
        return self.pp

    def looks(self, at: int, *addresses: int, hand: int = 4) -> None:
        """A hand reads these words of the phone program's memory at that time, through a handle, as the keeper reads them."""
        for address in addresses:
            self.unit.hand(hand, at, "read", P, address)

    def looked(self, log: str, hand: int = 4) -> list[int]:
        return [int(v, 16) for v in re.findall(rf"stand-in: try {hand}: read d000001 [0-9a-f]+: 1, ([0-9a-f]+)", log)]

    def sent(self, log: str) -> list[str]:
        """Every change of who has the screen that was sent to the phone, in order."""
        return re.findall(r"stand-in: phone: is sent a change: (.+?)\r?\n", log)


class TheCallSystem(Car):
    """The table of servers and the queues, as they lie in shared memory."""

    def test_the_phone_program_is_found_in_the_table_by_its_process_number(self):
        self.a_car(row=18)
        self.pp.server(5, "NAVI", 0x0E777002)
        log = self.calm(100, plan=f"shared DiPO.exe {PP.TABLE_AT:x} {PP.TABLE_AT + 0x5000:x}\n")
        table = (self.out / "memory" / f"DiPO.exe.shared-{P:08x}-at-{PP.TABLE_AT:x}-for-5000.bin").read_bytes()
        size, = struct.unpack_from("<I", table, 0)
        at = 4                                                            # everything is counted from behind the size
        count, = struct.unpack_from("<I", table, at + 0x80)
        self.assertEqual((size, count), (17348, 26))                     # as many servers as the car had in test T-0016

        def wide(offset: int) -> str:
            return table[offset:offset + 128].decode("utf-16-le").split("\0", 1)[0]

        rows = [(wide(at + 0x88 + 128 * i), wide(at + 0x1488 + 128 * i), struct.unpack_from("<I", table, at + 0x2888 + 4 * i)[0]) for i in range(count)]
        self.assertEqual(rows[18], ("DIPO", "EVHANDLER_EVNAME_DIPO.EXE", P))
        self.assertEqual(rows[5], ("NAVI", "EVHANDLER_EVNAME_NAVI.EXE", 0x0E777002))
        self.assertEqual([i for i, row in enumerate(rows) if row[2] == P], [18])
        self.assertEqual(len({row[2] for row in rows}), 26)
        self.assertEqual(table[at + 0x2888 + 4 * 26:], bytes(len(table) - at - 0x2888 - 4 * 26))

    def test_the_row_is_not_fixed_and_everything_is_named_after_it(self):
        self.a_car(row=7, servers=12)
        self.pp.open_queue(50)
        self.hand(60, "peek", self.pp.queue, PP.Q_SIZE)
        self.hand(60, "peek", self.pp.queue, PP.Q_ROOM)
        self.hand(60, "peek", self.pp.queue, PP.Q_STATE)
        self.hand(60, "read", P, PP.TABLE_AT + 4 + 0x80)
        self.hand(60, "read", P, PP.TABLE_AT + 4 + 0x2888 + 4 * 7)
        self.hand(60, "read", P, PP.QUEUE_AT + PP.Q_ROOM)                 # and the queue is found in the phone program's memory first
        log = self.calm(200)
        self.assertEqual(self.tried(log), ["open memory UI_FUNCDB_QUEUE_FUNCTION_07: a handle, last error 183",
                                           "open lock UI_FUNCDB_QUEUE_SYNC_FUNCTION_07: a handle, last error 183",
                                           "open event UI_FUNCDB_SERVER_FUNCWAIT_07: a handle, last error 183",
                                           "open event EVHANDLER_EVNAME_DIPO.EXE: a handle, last error 183",
                                           "view UI_FUNCDB_QUEUE_FUNCTION_07 to write: a view",
                                           "peek UI_FUNCDB_QUEUE_FUNCTION_07 0: 10410", "peek UI_FUNCDB_QUEUE_FUNCTION_07 4: 10400",
                                           "peek UI_FUNCDB_QUEUE_FUNCTION_07 10: 0", f"read d000001 {PP.TABLE_AT + 0x84:x}: 1, c",
                                           f"read d000001 {PP.TABLE_AT + 4 + 0x2888 + 28:x}: 1, d000001", f"read d000001 {PP.QUEUE_AT + 4:x}: 1, 10400"])

    def test_every_servers_queue_is_there_by_its_name_and_none_is_the_programs_to_write(self):
        self.a_car()
        self.hand(50, "open", "memory", "UI_FUNCDB_QUEUE_FUNCTION_03")
        self.hand(50, "view", "UI_FUNCDB_QUEUE_FUNCTION_03", "write")
        self.hand(60, "peek", "UI_FUNCDB_QUEUE_FUNCTION_03", PP.Q_ROOM)
        self.hand(60, "poke", "UI_FUNCDB_QUEUE_FUNCTION_03", PP.Q_STATE, 1)
        code, log, out = self.waiting(200)
        self.assertIn("stand-in: try 1: peek UI_FUNCDB_QUEUE_FUNCTION_03 4: 10400", log)
        self.assertEqual(self.violations(log), ["the program wrote into UI_FUNCDB_QUEUE_FUNCTION_03, a piece of the car's shared memory it has no business writing: "
                                                "the word at 10 was 0 and is 1"])


class WhereTheCarPutThem(Car):
    """Where the ring, the queue and the phone link's library lie differs from one start of the car to the next: the
    helper's addresses are its own, and a test that wants others gives them."""

    def test_the_pieces_are_found_where_another_start_of_the_car_had_them(self):
        class AnotherStart(PP):
            RING_AT, QUEUE_AT, TABLE_AT = 0x60AF0000, 0x63C00000, 0x60510000       # as in our visit T-0017
            LIBRARY = 0x48120000

        self.pp = AnotherStart(self.unit, session=4, word=6, owner=0)
        self.pp.home()
        self.pp.phone()
        self.looks(100, AnotherStart.RING_AT, AnotherStart.QUEUE_AT + 4, AnotherStart.TABLE_AT + 0x84, 0xBF124)
        log = self.calm(250)
        self.assertEqual(self.looked(log), [support.RING_MARK, 0x10400, 26, AnotherStart.LIBRARY + 0x730E8])


class TheHomeScreensWord(Car):
    """What the phone program does with the home screen's word, by who has the screen: as the car's own code was read
    to do it. The session runs; the phone is one that does not take its screen when asked, so that what stands in
    memory afterwards is the handler's own doing."""

    #: By the word and the owner word: (the change sent to the phone, the owner word afterwards, the phone asked for its
    #: screen, the owner as it was when the car borrowed). Written out from the reader's notes, 1.3, for a session that
    #: did not begin with a borrow and a car that had the screen when it borrowed.
    BY_OWNER = {
        3: {0: (None, 0, True, 0), 1: (GIVES_BACK, 0, True, 3), 2: (GIVES_BACK, 0, True, 3), 3: (None, 3, False, 0), 4: (None, 4, False, 0)},
        0: {0: (BORROWS_FOR_GOOD, 2, False, 0), 1: (BORROWS_FOR_GOOD, 2, False, 0), 2: (None, 2, False, 0), 3: (BORROWS_FOR_GOOD, 2, False, 3),
            4: (BORROWS_FOR_GOOD, 2, False, 4)},
        4: {0: (BORROWS, 1, False, 0), 1: (None, 1, False, 0), 2: (BORROWS, 1, False, 0), 3: (BORROWS, 1, False, 3), 4: (BORROWS, 1, False, 4)},
        2: {0: (None, 0, False, 0), 1: (GIVES_BACK, 0, False, 0), 2: (GIVES_BACK, 0, False, 0), 3: (TAKES, 0, False, 0), 4: (TAKES, 0, False, 0)},
    }
    BY_OWNER[1], BY_OWNER[5], BY_OWNER[6] = BY_OWNER[0], BY_OWNER[4], BY_OWNER[2]
    MEDIA_IN_FRONT = {0: 1, 1: 0, 2: 1, 3: 0, 4: 1, 5: 1, 6: 0}           # the byte at d03f8, which stood at 1: set for 2, cleared for 1, 3 and 6

    def test_each_word_by_each_owner(self):
        for word in range(7):
            for owner in range(5):
                with self.subTest(word=word, owner=owner):
                    self.setUp()
                    noted = 6 if word == 2 else 2
                    self.a_car(deaf=True, session=4, word=noted, owner=owner, touches=0 if word == 3 else 1)
                    self.unit.plant(P, 0xD03F8, 1)
                    self.unit.at(100, "home", "says", word)
                    self.looks(500, PP.WORD, OWNER, OWN_WORD, AS_IT_WAS, TOUCHES, 0xD03F8, 0xD03B8)
                    log = self.calm(600)
                    change, owner_after, asked, as_it_was = self.BY_OWNER[word][owner]
                    self.assertEqual(self.sent(log), [change] if change else [])
                    self.assertEqual(self.looked(log), [word, owner_after, word, as_it_was, 1 if word == 3 else 0, self.MEDIA_IN_FRONT[word], 0])
                    self.assertEqual(log.count(ASKED), 1 if asked else 0)
                    self.assertNotIn(PAGE, log)                            # the home screen's word alone never brings up the car's own page
                    self.assertIn(f"stand-in: phone-program: handles the word {word} (", log)
                    self.unit.close()

    def test_a_word_equal_to_the_noted_one_skips_the_screen_object_and_the_noting_and_nothing_else(self):
        # "Other" while the phone has the screen would have the car take it. Noted already, it does not: the phone keeps the
        # screen. The mark that touches are wanted is cleared all the same.
        self.a_car(session=4, word=6, owner=3, own_word=3, touches=1)
        self.unit.at(100, "home", "says", 6)
        self.looks(400, PP.WORD, OWNER, OWN_WORD, TOUCHES)
        log = self.calm(500)
        self.assertEqual(self.sent(log), [])
        self.assertEqual(self.looked(log), [6, 3, 3, 0])                   # the screen object's own copy of the last word is not touched either
        self.assertIn("stand-in: phone-program: the word is the one it has noted: its screen object is not asked, and nothing is noted", log)

    def test_the_phone_is_asked_when_the_two_bytes_say_so_whoever_set_them(self):
        # The phone's page, noted already, with the phone as owner: the handler itself asks for nothing. The byte that asks,
        # set from outside, has the phone asked; and since the owner word says "the phone", the phone's report that it has
        # the screen brings no word to the home screen.
        self.a_car(session=4, word=3, owner=3, touches=0)
        self.unit.plant(P, 0xD03B8, 0x0100)                                # the byte at d03b9
        self.unit.at(100, "home", "says", 3)
        self.looks(450, 0xD03B8, OWNER, TOUCHES)
        log = self.calm(550)
        self.assertEqual(log.count(ASKED), 1)
        self.assertIn("stand-in: phone: takes the screen", log)
        self.assertIn("stand-in: phone-program: the phone reports that it has the screen, and the owner word is 3 already: the home screen is told nothing", log)
        self.assertNotIn(PAGE, log)
        self.assertEqual(self.looked(log), [0, 3, 1])                      # the byte that asks is cleared by the asking

    def test_without_the_byte_the_phones_page_with_the_phone_as_owner_asks_the_phone_for_nothing(self):
        self.a_car(session=4, word=6, owner=3, own_word=6)
        self.unit.at(100, "home", "says", 3)
        log = self.calm(450)
        self.assertNotIn(ASKED, log)
        self.assertIn("stand-in: phone-program: its screen object does nothing at all: the owner word is 3, the phone has the screen", log)

    def test_with_the_car_as_owner_the_phones_report_brings_up_the_cars_own_page(self):
        # The car's own way to the phone's page: the word 3 with the car as owner sets the byte, the phone is asked, takes
        # the screen and reports it; the owner word is 0 then, and the home screen is asked for the car's own phone page.
        self.a_car(session=4, word=6, owner=0)
        self.unit.at(100, "home", "says", 3)
        self.looks(450, OWNER)
        log = self.calm(550)
        self.assertEqual(log.count(ASKED), 1)
        self.assertEqual(log.count(PAGE), 1)
        self.assertIn("the phone reported that it has the screen while the owner word was 0", log)
        self.assertEqual(self.looked(log), [3])
        self.assertIn("asked the home screen for the car's own phone page 1 times", log)

    def test_the_byte_that_says_not_to_keeps_the_phone_from_being_asked_once(self):
        self.a_car(session=4, word=6, owner=0)
        self.unit.plant(P, 0xD03BC, 1)
        self.unit.at(100, "home", "says", 3)
        self.unit.at(300, "home", "says", 6)
        self.unit.at(500, "home", "says", 3)
        self.looks(250, 0xD03B8, 0xD03BC)
        log = self.calm(900)
        self.assertEqual(self.looked(log), [0, 0])                         # the byte that asks is cleared unasked, and the other at the end of the word
        self.assertEqual(log.count("stand-in: phone-program: does not ask the phone for its screen: the byte that says not to is set"), 1)
        self.assertEqual(log.count(ASKED), 1)                              # the second time the phone's page comes
        self.assertLess(log.index("does not ask the phone"), log.index(ASKED))

    def test_what_the_phone_is_to_open_is_said_and_forgotten(self):
        for what, words in ((0, "what was open last"), (1, "music"), (2, "what plays now")):
            with self.subTest(what=what):
                self.setUp()
                self.a_car(deaf=True, session=4, word=6, owner=0)
                self.unit.plant(P, PP.WHAT_TO_OPEN, what)
                self.unit.at(100, "home", "says", 3)
                self.looks(400, PP.WHAT_TO_OPEN)
                log = self.calm(500)
                self.assertIn(f"{ASKED}, to open {words}", log)
                self.assertIn(f"stand-in: phone: is asked for its screen, to open {words}", log)
                self.assertEqual(self.looked(log), [0])
                self.unit.close()

    def test_before_a_session_only_the_noted_word_and_the_screen_object_are_touched(self):
        # ... and the byte the screen object set stays set: at the first report of the phone that then connects, the phone
        # is asked for its screen, and the car's own page comes up as it does in a car whose phone page is in front.
        self.a_car(session=1, word=6, owner=0, touches=1)
        self.unit.at(100, "home", "says", 3)
        self.looks(300, PP.WORD, OWN_WORD, TOUCHES, 0xD03B8)
        self.unit.at(400, "phone", "connects")
        log = self.calm(900)
        self.assertEqual(self.looked(log), [3, 3, 1, 0x0100])
        self.assertIn("stand-in: phone-program: no phone session (the session word is 1): nothing more is done with the word", log)
        self.assertLess(log.index("phone: reports its modes: the car has the screen"), log.index(ASKED))
        self.assertEqual(log.count(PAGE), 1)

    def test_a_pop_up_is_dropped_by_the_screen_object_while_its_own_last_word_is_the_phones_page(self):
        self.a_car(session=4, word=6, owner=3, own_word=3, touches=1)
        self.unit.at(100, "home", "says", 5)
        self.looks(400, PP.WORD, OWNER, OWN_WORD, TOUCHES)
        log = self.calm(500)
        self.assertEqual(self.sent(log), [])
        self.assertEqual(self.looked(log), [5, 3, 3, 0])                   # noted all the same; the phone keeps the screen
        self.assertIn("stand-in: phone-program: its screen object drops the pop-up: its own copy of the last word is 3, and stays 3", log)

    def test_a_number_that_is_no_word_is_dropped_before_it_is_put_in_line(self):
        self.a_car(session=4, word=6, owner=3)
        self.unit.at(100, "home", "says", 7)
        self.looks(400, PP.WORD, OWNER)
        log = self.calm(500)
        self.assertIn("stand-in: phone-program: the number 7 is no word of the home screen's: dropped", log)
        self.assertNotIn("handles the word", log)
        self.assertEqual(self.looked(log), [6, 3])
        self.assertIn("stand-in: home: its call to server 18 (DIPO) is answered", log)      # answered all the same: "done" is not "handled"

    def test_the_phones_page_while_the_player_has_loaded_asks_for_the_videos_set_up_and_leaves_the_byte_that_says_not_to(self):
        self.a_car(deaf=True, session=4, word=6, owner=3)
        self.unit.plant(P, 0xD03EC, 0x0100)                                # the byte at d03ed
        self.unit.plant(P, 0xD03BC, 1)
        self.unit.at(100, "home", "says", 3)
        self.looks(400, 0xD03BC)
        log = self.calm(500)
        self.assertIn("stand-in: phone-program: asks the home screen for the video's set-up (the event requestVideoSetup): the word is the phone's page and the "
                      "car's player has loaded the stream", log)
        self.assertEqual(self.looked(log), [1])

    def test_a_session_that_began_with_a_borrow(self):
        # The mark at the screen object's +0x64: the phone's page ends the borrowing and asks the phone; "other" has the car take.
        for word, change, asked in ((3, GIVES_BACK, True), (6, TAKES, False)):
            with self.subTest(word=word):
                self.setUp()
                self.a_car(deaf=True, session=4, word=0, owner=2)
                self.unit.plant(P, SCREEN + 0x64, 1)
                self.unit.plant(P, AS_IT_WAS, 2)                           # an owner as it was that by itself would ask for nothing
                self.unit.at(100, "home", "says", word)
                self.looks(400, OWNER, SCREEN + 0x64)
                log = self.calm(500)
                self.assertEqual(self.sent(log), [change])
                self.assertEqual(self.looked(log), [0, 0])
                self.assertEqual(log.count(ASKED), 1 if asked else 0)
                self.unit.close()

    def test_the_request_in_force_stands_in_the_screen_object_as_the_programs_own_code_has_it(self):
        self.a_car(session=4, word=6, owner=3)
        self.unit.at(100, "home", "says", 0)
        self.looks(400, *range(SCREEN + 4, SCREEN + 0x1C, 4))
        log = self.calm(500)
        self.assertEqual(self.looked(log), [1, 3, 500, 0, 0, 1000])        # the main screen, borrow, user initiated; never to be asked back


class WhatThePhoneReports(Car):
    """A report of the phone about its modes: the one thing that can bring up the car's own phone page."""

    def test_the_phone_takes_the_screen_by_itself(self):
        for owner, page, after in ((0, True, 3), (1, True, 3), (2, False, 2), (3, False, 3), (4, False, 4)):
            with self.subTest(owner=owner):
                self.setUp()
                self.a_car(session=4, word=6, owner=owner)
                self.unit.at(100, "phone", "takes")
                self.looks(300, OWNER)
                log = self.calm(400)
                self.assertEqual(log.count(PAGE), 1 if page else 0)
                self.assertEqual(self.looked(log), [after])
                if owner == 2:
                    self.assertIn("the car has borrowed it for good (owner 2): an error is logged, and nothing is done", log)
                self.unit.close()

    def test_the_phone_gives_the_screen_back_by_itself(self):
        self.a_car(session=4, word=3, owner=3)
        self.unit.pictures(*CAR, support.stream_of(*CAR, 2))
        self.unit.at(200, "phone", "gives")
        self.looks(400, OWNER)
        log = self.calm(500)
        self.assertIn("stand-in: phone: gives the screen back by itself", log)
        self.assertIn("stand-in: phone-program: tells the home screen that the phone's page is not wanted (the event requestApplicationScreenChange with no): "
                      "the phone reported that the car has the screen", log)
        self.assertEqual(self.looked(log), [0])
        self.assertLess(log.index("phone: gives the screen back by itself"), log.index("ring: the stream is taken down"))

    def test_every_report_writes_the_mark_of_who_holds_speech_anew(self):
        # A 3 written there from outside stands until the phone's first report: that is how the keeper knows the phone has spoken.
        self.a_car(deaf=True, session=1, word=6, owner=0, speech_mark=3, steps=(30, 30, 200))
        self.pp.places("speech mark")
        self.unit.at(50, "phone", "connects")
        self.looks(200, PP.SESSION, SPEECH)
        self.looks(450, SPEECH)
        self.unit.at(500, "phone", "reports", 1)
        self.looks(600, SPEECH)
        self.unit.at(650, "phone", "reports", 2)
        self.looks(750, SPEECH)
        self.hand(760, "write", P, SPEECH, 4, 3)
        self.unit.at(800, "home", "says", 3)
        self.looks(1100, SPEECH, hand=3)
        log = self.calm(1200)
        self.assertEqual(self.looked(log), [4, 3, 0, 2, 1])                # nobody, then the phone (2), then the car (1)
        self.assertEqual(self.looked(log, hand=3), [3])                    # the home screen's word does not touch it


class ThePhone(Car):
    """The made-up phone: it connects, is told a size, takes the screen when asked, draws, and goes."""

    def test_the_first_phone_is_told_the_six_numbers_as_they_stand_when_it_connects(self):
        for numbers in (PP.CAR, PP.OURS):
            with self.subTest(numbers=numbers):
                self.setUp()
                self.a_car(numbers=numbers)
                self.unit.at(50, "phone", "connects")
                self.looks(300, PP.SESSION, CLIENT + 0x2C, PP.LIBRARY + 0xA24FC)
                log = self.calm(400)
                session, record, held = self.looked(log)
                self.assertEqual(session, 4)
                self.assertEqual(record, PP.HEAP[0])                       # a new record, made where the program makes its things
                self.assertNotEqual(held, 0)
                w, h, mw, mh, features, rate = numbers
                self.assertIn(f"stand-in: phone: IS TOLD {w} by {h} ({mw} by {mh} mm), {rate} pictures a second, features {features}: the first record of the "
                              f"library's list, at {record:x}, which is this session's own; the session word is 3", log)
                self.assertEqual(self.said(log, "phone")[0][:len("connects: the session word is 2;")], "connects: the session word is 2;")
                self.unit.close()

    def test_the_record_and_the_list_lie_in_memory_as_they_were_read(self):
        self.a_car(numbers=PP.OURS)
        self.unit.at(50, "phone", "connects")
        record = PP.HEAP[0]
        self.looks(300, PP.LIBRARY + 0xA24FC)
        self.looks(300, *range(record, record + 0x2C, 4), hand=3)
        log = self.calm(350, plan=f"range DiPO.exe {PP.HEAP[0]:x} {PP.HEAP[0] + 0x1000:x}\n")
        self.assertEqual(self.looked(log, hand=3), [0xD56, 2, 0, 8, 60, 0, 748, 856, 134, 153, 1])     # held twice: by the client and by the list
        heap = support.memory_file(self.out, "DiPO.exe", P, PP.HEAP[0], 0x1000).read_bytes()
        list_at, = self.looked(log)
        mark, held, count, block = struct.unpack_from("<2I", heap, list_at - PP.HEAP[0]) + struct.unpack_from("<2I", heap, list_at + 0x1C - PP.HEAP[0])
        self.assertEqual((mark, count), (0x156, 1))
        self.assertEqual(struct.unpack_from("<I", heap, block - PP.HEAP[0])[0], record)

    def test_every_later_phone_is_told_the_first_record_of_the_list_whatever_the_six_numbers_say(self):
        # An earlier session of this life of the phone program was told the large size; the six numbers are the car's again.
        self.a_car(numbers=PP.CAR, records=(PP.OURS,))
        self.unit.at(50, "phone", "connects")
        self.looks(300, CLIENT + 0x2C, PP.LIST + 0x1C, PP.LIST + 0x20)
        log = self.calm(400)
        self.assertIn(f"stand-in: phone: IS TOLD 748 by 856 (134 by 153 mm), 60 pictures a second, features 8: the first record of the library's list, at "
                      f"{PP.RECORD:x}, which an earlier session made; the session word is 3", log)
        record, count, block = self.looked(log)
        self.assertEqual((record, count), (PP.HEAP[0], 2))                 # this session's own record is made from the six numbers and added behind
        self.assertNotEqual(block, PP.BLOCK)                               # in a new, longer block: the old one is given back
        self.assertIn("from the six numbers 748, 480, 134, 86, 8, 60 and added to the library's list, which has 2 now", log)

    def test_the_first_record_written_before_the_telling_is_what_the_phone_is_told(self):
        # What the keeper's way back rests on: the record is reached through the library's list, cable in or out, and it is
        # read when the phone is told, not when it connects. The place is named by its way from the phone program's word.
        self.a_car(numbers=PP.CAR, records=(PP.OURS,), steps=(300, 30, 30))
        self.pp.places("told height", "told mm high")
        self.unit.at(50, "phone", "connects")
        self.hand(150, "write", P, PP.RECORD + 0x1C, 4, 480)
        self.hand(150, "write", P, PP.RECORD + 0x24, 4, 86)
        log = self.calm(600)
        self.assertEqual(self.tried(log), [f"write d000001 {PP.RECORD + 0x1C:x}: 1", f"write d000001 {PP.RECORD + 0x24:x}: 1"])
        self.assertIn("stand-in: phone: IS TOLD 748 by 480 (134 by 86 mm)", log)

    def test_the_six_numbers_written_while_a_record_is_in_the_list_change_nothing_for_the_next_phone(self):
        self.a_car(numbers=PP.CAR, records=(PP.CAR,))
        self.pp.places("height", "mm high")
        self.hand(50, "write", P, PP.NUMBERS + 0x64, 4, 856)
        self.hand(50, "write", P, PP.NUMBERS + 0x6C, 4, 153)
        self.unit.at(150, "phone", "connects")
        log = self.calm(500)
        self.assertIn("stand-in: phone: IS TOLD 748 by 480 (134 by 86 mm)", log)
        self.assertIn("from the six numbers 748, 856, 134, 153, 8, 60", log)

    def test_asked_for_its_screen_it_takes_it_reports_it_and_draws_pictures_of_the_told_size(self):
        self.a_car(numbers=PP.OURS)
        self.unit.player()
        self.unit.pictures(*OURS, support.stream_of(*OURS, 3), every=30)
        self.unit.pictures(*CAR, support.stream_of(*CAR, 3), every=30)
        self.unit.at(50, "phone", "connects")
        self.unit.at(300, "home", "says", 3)
        self.looks(700, 0xD03EC)
        log = self.calm(800)
        order = ["phone: is asked for its screen", "phone: takes the screen", "phone: reports its modes: the phone has the screen",
                 "ring: a stream begins: pictures of 748 by 856", "ring: picture 1 is written", "player: is handed picture 1", "player: loads the stream",
                 "phone-program: the car's player has loaded the stream: the byte that says so is 1",
                 "phone-program: asks the home screen for the video's set-up (the event requestVideoSetup): the car's player has loaded the stream"]
        places = [log.index("stand-in: " + line) for line in order]
        self.assertEqual(places, sorted(places))
        self.assertEqual(self.looked(log), [0x0100])
        self.assertEqual(log.count("HANDED A LARGE PICTURE"), 3)           # nothing keeps them from the player here

    def test_when_the_car_takes_the_screen_back_the_pictures_end_and_the_byte_is_cleared(self):
        # What test T-0016 saw from outside when another app came to the front: the word 6, the owner 0, the byte nought.
        self.a_car(session=4, word=3, owner=3)
        self.unit.player()
        self.unit.pictures(*CAR, support.stream_of(*CAR, 60), every=20)
        self.unit.at(300, "home", "says", 6)
        self.looks(250, PP.WORD, OWNER, 0xD03EC, TOUCHES)
        self.looks(700, PP.WORD, OWNER, 0xD03EC, TOUCHES, hand=3)
        log = self.calm(800)
        self.assertEqual(self.looked(log), [3, 3, 0x0100, 1])
        self.assertEqual(self.looked(log, hand=3), [6, 0, 0, 0])
        self.assertEqual(self.sent(log), [TAKES])
        written = len(re.findall(r"ring: picture \d+ is written", log))
        self.assertLess(written, 40)                                       # it stopped drawing
        self.assertIn("stand-in: player: ends: the ring is empty and its stop word is set", log)
        self.assertNotIn(PAGE, log)

    def test_a_phone_that_does_not_take_its_screen_leaves_everything_as_it_is(self):
        self.a_car(deaf=True, session=4, word=6, owner=0)
        self.unit.at(100, "home", "says", 3)
        self.looks(400, OWNER)
        log = self.calm(500)
        self.assertIn("stand-in: phone: does not take the screen (the description says it does not)", log)
        self.assertEqual(self.looked(log), [0])
        self.assertNotIn(PAGE, log)

    def test_when_the_cable_comes_out(self):
        # The session word, the owner (back to the car only from "the phone"), the client's word, the record in the list.
        for owner, after in ((3, 0), (4, 0), (2, 2), (1, 1), (0, 0)):
            with self.subTest(owner=owner):
                self.setUp()
                self.a_car(session=4, word=3, owner=owner, records=(PP.OURS,), touch_thread=True)
                self.unit.at(150, "phone", "goes")
                self.looks(100, CLIENT + 0x2C, PP.RECORD + 4, INPUT + 8)
                self.looks(400, PP.SESSION, OWNER, CLIENT + 0x2C, PP.RECORD + 4, PP.LIST + 0x1C, PP.RECORD + 0x1C, INPUT + 8, hand=3)
                log = self.calm(500)
                self.assertEqual(self.looked(log), [PP.RECORD, 2, PP.TOUCH])
                self.assertEqual(self.looked(log, hand=3), [1, after, 0, 1, 1, 856, 0])
                self.assertIn("(the event requestApplicationScreenChange with no): the session is over", log)
                self.unit.close()

    def test_a_second_session_in_the_same_life_of_the_phone_program(self):
        self.a_car(numbers=PP.OURS)
        self.unit.at(50, "phone", "connects")
        self.unit.at(300, "phone", "goes")
        self.unit.plant(P, 0, 0)                                           # (nothing: the six numbers are put back by a hand below)
        self.pp.places("height", "mm high")
        self.hand(350, "write", P, PP.NUMBERS + 0x64, 4, 480)
        self.hand(350, "write", P, PP.NUMBERS + 0x6C, 4, 86)
        self.unit.at(450, "phone", "connects")
        log = self.calm(800)
        told = re.findall(r"phone: IS TOLD (\d+) by (\d+)", log)
        self.assertEqual(told, [("748", "856"), ("748", "856")])           # the way back of the six numbers alone did not make the next phone small
        self.assertIn("which an earlier session made", log)
        self.assertIn("stand-in: phone: connected 2 times", log)

    def test_a_phone_that_is_there_from_the_start_draws_if_the_book_says_it_has_the_screen(self):
        self.a_car(session=4, word=3, owner=3, numbers=PP.CAR, records=(PP.OURS,))
        self.unit.pictures(*OURS, support.stream_of(*OURS, 2))
        log = self.calm(300)
        self.assertIn("stand-in: phone: is there from the start: the session word is 4, it was told 748 by 856, and the phone has the screen", log)
        self.assertIn("stand-in: ring: 2 pictures were written and 0 left out", log)


class TheQueueServed(Car):
    """How the phone program serves its queue of calls, and how the home screen calls: as the car's shared interface
    library was read to do both."""

    def peeks(self, log: str, hand: int = 1) -> list[int]:
        return [int(v, 16) for v in re.findall(rf"stand-in: try {hand}: peek UI_FUNCDB_QUEUE_FUNCTION_18 [0-9a-f]+: ([0-9a-f]+)", log)]

    def test_done_in_the_queue_is_not_handled_the_word_is_handled_only_when_the_server_is_let_go(self):
        # The home screen's call is answered as soon as the word is put in line; the server then sits in its wait, and the
        # word is handled when the round's end has set its event once more.
        self.a_car(session=4, word=6, owner=0)
        self.unit.at(100, "home", "says", 2, "open")
        self.looks(400, PP.WORD)
        self.unit.at(500, "home", "ends")
        self.looks(800, PP.WORD, hand=3)
        log = self.calm(900)
        self.assertEqual(self.looked(log), [6])                            # answered 300 ms ago, and nothing handled
        self.assertEqual(self.looked(log, hand=3), [2])
        order = ["home: its call to server 18 (DIPO) is answered", "try 4: read", "home: the round is over: the event of server 18 (DIPO) is set once more",
                 "server 18 (DIPO): its own event lets it through with the state at 0: the caller is done, and it goes back to its events",
                 "phone-program: handles the word 2 (media)"]
        places = [log.index("stand-in: " + line) for line in order]
        self.assertEqual(places, sorted(places))
        self.assertIn("stand-in: server 18 (DIPO): has answered: the state is 4; the unit-wide answer event is set, the lock let go, and it waits on its own "
                      "event with no time limit", log)

    def test_a_server_that_is_never_let_go_handles_nothing_more(self):
        self.a_car(session=4, word=6, owner=3)
        self.unit.at(100, "home", "says", 2, "open")
        self.unit.at(300, "phone", "gives")                                # a report of the phone is still handled: it does not come on that thread
        self.looks(600, PP.WORD, OWNER)
        log = self.calm(700)
        self.assertNotIn("handles the word", log)
        self.assertEqual(self.looked(log), [6, 0])
        self.assertIn("stand-in: server 18 (DIPO): served 1 calls, with 0 errors; the state of its queue is 0; its event thread sits in its wait after a call", log)

    def test_the_home_screens_three_steps(self):
        # The number under the lock with put and got made nought; the word without the lock; the call under the lock. Seen
        # in the queue between the steps, which the description sets 150 ms apart.
        self.a_car(session=4, word=6, owner=0, deaf=True)
        self.pp.open_queue(50)
        self.unit.put(self.pp.queue, PP.Q_PUT, 0x20, 0x10)                 # what an earlier call left: wiped without a look
        self.unit.at(100, "home", "says", 3, "gaps", 150, 150)
        for when in (175, 325, 800):
            for at in (PP.Q_PUT, PP.Q_GOT, PP.Q_STATE, PP.Q_DATA, PP.Q_DATA + 4):
                self.hand(when, "peek", self.pp.queue, at)
        log = self.calm(900)
        self.assertEqual(self.peeks(log), [4, 0, 0, 0x1E0000, 0,           # after the first step
                                           8, 0, 0, 0x1E0000, 3,           # after the second
                                           4, 4, 0, 0x8000, 3])             # after the call and the round's end ("the round is over" is number 8000)
        said = self.said(log, "home")
        self.assertEqual(said[:8], ["says 3 (the phone's page) to server 18 (DIPO)",
                                    "the number 1e0000 for server 18 (DIPO) goes into its queue under the lock; put and got were made nought without a look at the "
                                    "state, which is 0",
                                    "the number 3 that goes with it goes in WITHOUT the lock",
                                    "makes the call under the lock: the state is 1; the answer event is cleared, the server's event set and then its wake event",
                                    "its call to server 18 (DIPO) is answered: it makes the state nought",
                                    "the number 8000 for server 18 (DIPO) goes into its queue under the lock; put and got were made nought without a look at the "
                                    "state, which is 0",
                                    "makes the call under the lock: the state is 1; the answer event is cleared, the server's event set and then its wake event",
                                    "its call to server 18 (DIPO) is answered: it makes the state nought"])
        self.assertEqual(said[8], "the round is over: the event of server 18 (DIPO) is set once more")

    def test_a_call_made_in_the_callers_order_is_served_and_breaks_no_rule(self):
        self.a_car(session=4, word=6, owner=3, own_word=6)
        self.pp.open_queue(50)
        self.pp.call(200, 2)
        for at in (PP.Q_PUT, PP.Q_GOT, PP.Q_STATE):
            self.hand(600, "peek", self.pp.queue, at)
        log = self.calm(700)
        self.assertEqual(self.said(log, "caller"), ["the program has made a call: function 0 with the word 2 (media)",
                                                    self.said(log, "caller")[1],
                                                    "the program has set the phone program's event again: its event thread is let go",
                                                    "the program made 1 calls"])
        self.assertRegex(self.said(log, "caller")[1], r"^the program has fetched its answer \(the state was 4\) and made the state nought, \d+ ms after the phone "
                                                      r"program answered$")
        self.assertIn("stand-in: server 18 (DIPO): serves a call: the number 0, function 0: the call of the program's", log)
        self.assertLess(log.index("caller: the program has set the phone program's event again"), log.index("phone-program: handles the word 2 (media)"))
        self.assertEqual(self.sent(log), [TAKES])                          # "media" while the phone had the screen
        self.assertEqual(self.peeks(log), [0, 0, 0])                       # the function emptied the queue itself

    def test_the_methods_take_the_phone_is_asked_and_the_cars_own_page_is_not(self):
        # What the public method does, by a hand: under the queue's lock the owner is made "the phone" and the byte that
        # asks is set; then the word 3 is said. The phone takes the screen, and its report finds the owner 3 already.
        self.a_car(session=4, word=6, owner=0, touches=0)
        self.pp.places()
        self.pp.open_queue(50)
        self.pp.call(200, 3, under=self.pp.take_writes())
        self.looks(700, PP.WORD, OWNER, TOUCHES, 0xD03B8, 0xD03BC)
        log = self.calm(800)
        self.assertEqual(log.count(ASKED), 1)
        self.assertNotIn(PAGE, log)
        self.assertIn("stand-in: phone: takes the screen", log)
        self.assertEqual(self.looked(log), [3, 3, 1, 0, 0])
        self.assertIn("stand-in: a byte is written into DiPO.exe (0d000001) at d03b9: 01", log)
        self.assertIn("stand-in: a byte is written into DiPO.exe (0d000001) at d03bc: 00", log)
        self.assertIn(f"stand-in: a word is written into DiPO.exe (0d000001) at {OWNER:x}: 00000003", log)
        self.assertIn("asked the home screen for the car's own phone page 0 times", log)

    def test_the_same_word_without_the_owner_written_brings_up_the_cars_own_page(self):
        self.a_car(session=4, word=6, owner=0)
        self.pp.open_queue(50)
        self.pp.call(200, 3)
        log = self.calm(700)
        self.assertEqual(log.count(PAGE), 1)

    def test_giving_the_screen_back_needs_the_noted_word_made_another_first(self):
        # The keeper has put the home screen's own word back (6) after its take, so "other" would be nothing new: it makes the
        # noted word 3, says 6, and the car takes the screen.
        for noted_first, change in ((True, [TAKES]), (False, [])):
            with self.subTest(noted_first=noted_first):
                self.setUp()
                self.a_car(session=4, word=6, owner=3, own_word=3)
                self.pp.places("word")
                self.pp.open_queue(50)
                self.pp.call(200, 6, under=(("write", P, PP.WORD, 4, 3),) if noted_first else ())
                self.looks(600, OWNER)
                log = self.calm(700)
                self.assertEqual(self.sent(log), change)
                self.assertEqual(self.looked(log), [0 if noted_first else 3])
                self.unit.close()

    def test_a_function_that_is_not_the_word(self):
        self.a_car(session=4, word=6, owner=0)
        self.unit.at(100, "home", "area", 10, 56, 748, 856)
        self.looks(400, *range(INPUT + 0xC, INPUT + 0x1C, 4))
        log = self.calm(500)
        self.assertEqual(self.looked(log), [10, 56, 748, 856])
        self.assertIn("stand-in: phone-program: the home screen tells the video's area: 10, 56, 748 by 856: written into its input object", log)

    def test_the_server_as_a_caller_that_is_gone_left_it(self):
        # "waits": an earlier life of the program made a call, had it answered and ended. The server sits in its wait with
        # the state at 4, and the call is the program's own to finish: the state made nought, then the event set.
        self.a_car(session=4, word=6, owner=0, waits=True)
        self.unit.put(self.pp.queue, PP.Q_STATE, 4)
        self.pp.open_queue(50)
        self.hand(200, "take", self.pp.lock, 200)
        self.hand(200, "poke", self.pp.queue, PP.Q_STATE, 0)
        self.hand(200, "release", self.pp.lock)
        self.hand(200, "set", self.pp.event)
        log = self.calm(500)
        self.assertIn("stand-in: server 18 (DIPO): sits in its wait after a call, as the description says it was left: a call of the program's own, from an "
                      "earlier life of it", log)
        self.assertIn("stand-in: caller: the program has set the phone program's event again: its event thread is let go", log)
        self.assertIn("stand-in: server 18 (DIPO): its own event lets it through with the state at 0: the caller is done, and it goes back to its events", log)

    def test_a_program_that_ends_without_finishing_the_call_of_its_earlier_life_broke_the_rule(self):
        # The same start, and the program does nothing about it: the phone program still sits in its wait when the program
        # ends, as it would until the home screen's next call is lost on it.
        self.a_car(session=4, word=6, owner=0, waits=True, home=False)
        self.unit.put(self.pp.queue, PP.Q_STATE, 4)
        code, log, _ = self.waiting(300)
        self.assertEqual(self.violations(log), ["the phone program was left with a call of the program's in its queue when the program ended: the state is 4, and "
                                                "its event thread waits on its own event with no time limit: nothing it is told is handled"])

    def test_a_server_left_waiting_loses_the_home_screens_next_call_as_well(self):
        # ... if nobody finishes the call: the home screen finds the state at 4, makes it nought and gives its call up. Its
        # round's end then goes through, and that is what lets the server go.
        self.a_car(session=4, word=6, owner=0, waits="sits")
        self.unit.put(self.pp.queue, PP.Q_STATE, 4)
        self.unit.at(100, "home", "says", 0)
        log = self.calm(500)
        self.assertIn("stand-in: home: LPCError1: the state of the queue of server 18 (DIPO) was 4 when it came to call, not nought: it makes the state nought "
                      "and GIVES THE CALL UP: ITS WORD IS LOST", log)
        self.assertNotIn("handles the word 0", log)
        self.assertIn("stand-in: home: 1 of its calls were answered; it lost 1 words;", log)

    def test_a_lock_left_by_a_dead_thread_is_taken_twice_by_the_home_screen_and_kept_for_good(self):
        # Read in the home screen's own way of taking the lock: only a plain yes counts as taken. So after a caller has ended
        # while it held the queue's lock, the home screen's next call takes the lock twice and lets go once.
        self.a_car(session=4, word=6, owner=0, patience=60)
        self.unit.named("lock", self.pp.lock, "left")
        self.unit.at(100, "home", "says", 2)
        self.pp.open_queue(50)
        self.hand(300, "take", self.pp.lock, 100)
        log = self.calm(900)
        self.assertEqual(self.tried(log)[-1], f"take {self.pp.lock}: 102")
        self.assertIn("stand-in: home: LPCError3: the state of the queue of server 18 (DIPO) was 1 when it came for its answer, not 4", log)
        self.assertNotIn("handles the word", log)                          # the phone program never gets the lock again


class TheCallersPart(Car):
    """What the stand-in holds a second caller to, each rule broken once by a hand."""

    def a_caller(self, **start) -> None:
        self.a_car(session=4, word=6, owner=3, own_word=6, **start)
        self.pp.open_queue(50)

    def test_an_entry_written_while_the_state_is_not_nought(self):
        self.a_caller()
        self.pp.call(200, 2, fetch=False)
        self.hand(300, "take", self.pp.lock, 200)                          # the state is 4: the answer is not fetched
        self.hand(300, "poke", self.pp.queue, PP.Q_DATA + 4, 6)
        self.hand(300, "poke", self.pp.queue, PP.Q_STATE, 0)
        self.hand(300, "release", self.pp.lock)
        self.hand(300, "set", self.pp.event)
        code, log, out = self.waiting(600)
        self.assertEqual(self.violations(log), ["the program wrote an entry into the phone program's queue while its state was 4, not nought: a call was on its way"])

    def test_a_function_number_other_than_nought(self):
        self.a_caller()
        self.pp.call(200, 2, number=5)
        code, log, out = self.waiting(600)
        self.assertEqual(self.violations(log), ["the program made a call with the function number 5: it calls function nought and no other"])
        self.assertIn("stand-in: phone-program: function 5 of its table is called: nothing is made up for it", log)

    def test_a_function_number_outside_the_phone_programs_table(self):
        self.a_caller()
        self.pp.call(200, 2, number=24)
        code, log, out = self.waiting(600)
        self.assertIn("stand-in: phone-program: A FUNCTION NUMBER OUTSIDE ITS TABLE OF 24 IS CALLED (24)", log)
        self.assertEqual(len(self.violations(log)), 1)

    def test_an_entry_of_another_shape(self):
        self.a_caller()
        self.pp.call(200, 2, put=12)
        code, log, out = self.waiting(600)
        self.assertEqual(self.violations(log), ["the program made a call with an entry of another shape than one number and one word: put is c and got 0, not 8 and "
                                                "nought"])

    def test_a_state_made_nought_that_the_program_had_not_made_1(self):
        self.a_caller(waits="sits")                                        # someone else's call stands answered
        self.unit.put(self.pp.queue, PP.Q_STATE, 4)
        self.hand(200, "take", self.pp.lock, 200)
        self.hand(200, "poke", self.pp.queue, PP.Q_STATE, 0)
        self.hand(200, "release", self.pp.lock)
        code, log, out = self.waiting(500)
        self.assertEqual(self.violations(log), ["the program made the state of the phone program's queue nought, which it had not made 1 (it was 4): a call that is "
                                                "not the program's is broken by that"])

    def test_a_state_made_anything_but_1_and_nought(self):
        self.a_caller()
        self.hand(200, "take", self.pp.lock, 200)
        self.hand(200, "poke", self.pp.queue, PP.Q_STATE, 2)
        self.hand(200, "release", self.pp.lock)
        self.hand(250, "take", self.pp.lock, 200)
        self.hand(250, "poke", self.pp.queue, PP.Q_STATE, 0)
        self.hand(250, "release", self.pp.lock)
        code, log, out = self.waiting(500)
        self.assertEqual(self.violations(log)[0], "the program made the state of the phone program's queue 2 (it was 0): a caller makes it 1 from nought, and nought "
                                                  "again when it has its answer, and nothing else")

    def test_the_unit_wide_answer_event_touched_in_any_way(self):
        for steps, words in ((), ()), ((("wait", 10),), ("the program waited on the unit-wide answer event",)), \
                ((("set",),), ("the unit-wide answer event was set by the program",)), ((("reset",),), ("the unit-wide answer event was cleared by the program",)):
            with self.subTest(steps=steps):
                self.setUp()
                self.a_caller()
                self.hand(200, "open", "event", self.pp.answer)
                for step in steps:
                    self.hand(210, step[0], self.pp.answer, *step[1:])
                code, log, out = self.waiting(400)
                found = self.violations(log)
                self.assertEqual(found[0], "the unit-wide answer event was opened by the program: it is the home screen's, and a second caller never touches it: "
                                           "UI_FUNCDB_CLIENT_FUNCWAIT_NAME")
                self.assertEqual(len(found), 1 + len(words))
                for word in words:
                    self.assertTrue(found[1].startswith(word + ": it is the home screen's, and a second caller never touches it"), found[1])
                self.unit.close()

    def test_the_phone_program_left_with_a_call_in_its_queue_when_the_program_ends(self):
        self.a_caller()
        self.pp.call(200, 2, fetch=False)
        code, log, out = self.waiting(500)
        self.assertEqual(self.violations(log), ["the phone program was left with a call of the program's in its queue when the program ended: the state is 4, and "
                                                "its event thread waits on its own event with no time limit: nothing it is told is handled"])
        self.assertNotIn("handles the word", log)

    def test_the_phone_programs_event_not_set_again_after_the_call(self):
        self.a_caller()
        self.pp.call(200, 2, event=False)
        code, log, out = self.waiting(500)
        self.assertEqual(self.violations(log), ["the phone program was left waiting when the program ended: after its call the program did not set the phone "
                                                "program's event again"])
        self.assertNotIn("handles the word", log)

    def test_the_event_set_before_the_state_is_made_nought(self):
        # The order matters: with the state still at 4 the phone program takes the setting for a call.
        self.a_caller()
        self.pp.call(200, 2, fetch=False)
        self.hand(200, "until", self.pp.queue, PP.Q_STATE, "4,3", 1000)
        self.hand(200, "set", self.pp.event)
        code, log, out = self.waiting(500)
        self.assertEqual(self.violations(log)[0], "the program set the phone program's event while the state of its queue was still 4 after the program's own call: "
                                                  "the state is made nought first and the event set second, or the phone program takes the state for a call")
        self.assertIn("stand-in: server 18 (DIPO): LPCError1: the state of its queue was 4 when it came to serve, not 1: it makes the state nought and serves "
                      "nothing", log)
        self.assertIn("stand-in: caller: THE PROGRAM'S CALL IS WIPED", log)

    def test_the_queues_lock_still_held_when_the_program_ends(self):
        self.a_caller()
        self.hand(200, "take", self.pp.lock, 200)
        code, log, out = self.waiting(400)
        self.assertEqual(self.violations(log), [f"the program still held the lock {self.pp.lock} of the car's when it ended"])

    def test_a_write_into_the_queue_without_its_lock(self):
        for later in ("the end", "the home screen's next step", "the program's next taking of the lock"):
            with self.subTest(found_at=later):
                self.setUp()
                self.a_caller()
                self.hand(200, "poke", self.pp.queue, PP.Q_PUT, 8)
                if later.startswith("the home"):
                    self.unit.at(300, "home", "says", 6)
                if later.startswith("the program"):
                    self.hand(300, "take", self.pp.lock, 200)
                    self.hand(300, "release", self.pp.lock)
                code, log, out = self.waiting(500)
                self.assertEqual(self.violations(log), ["the queue of calls of the phone program was written while the program did not hold its lock: put was 4 and "
                                                        "is 8"])
                self.unit.close()

    def test_the_size_word_and_the_room_word_are_not_the_programs(self):
        self.a_caller()
        self.hand(200, "take", self.pp.lock, 200)
        self.hand(200, "poke", self.pp.queue, PP.Q_ROOM, 0x10000)
        self.hand(200, "release", self.pp.lock)
        code, log, out = self.waiting(400)
        self.assertEqual(self.violations(log), ["the program changed the size word or the room word of the phone program's queue"])

    def test_events_that_a_program_of_the_cars_waits_on(self):
        for step, name, words in ((("wait", 10), "event", "the program waited on an event that a program of the car's waits on: it would take that program's "
                                                          "waking away: UI_FUNCDB_SERVER_FUNCWAIT_18"),
                                  (("wait", 10), "wake", "the program waited on an event that a program of the car's waits on: it would take that program's "
                                                         "waking away: EVHANDLER_EVNAME_DIPO.EXE"),
                                  (("reset",), "event", "the program cleared an event that a program of the car's waits on: it is that program's own to clear: "
                                                        "UI_FUNCDB_SERVER_FUNCWAIT_18"),
                                  (("set",), "UI_FUNCDB_SERVER_FUNCWAIT_03", "the program set an event of another server of the car's than the phone program: "
                                                                             "UI_FUNCDB_SERVER_FUNCWAIT_03")):
            with self.subTest(step=step, name=name):
                self.setUp()
                self.a_caller()
                target = getattr(self.pp, name, name)
                if target == name:
                    self.hand(190, "open", "event", name)
                self.hand(200, step[0], target, *step[1:])
                code, log, out = self.waiting(400)
                self.assertEqual(self.violations(log), [words])
                self.unit.close()

    def test_a_call_that_is_taken_back_unserved_breaks_no_rule(self):
        self.a_caller()
        self.hand(200, "take", self.pp.lock, 200)
        self.hand(200, "poke", self.pp.queue, PP.Q_GOT, 0)
        self.hand(200, "poke", self.pp.queue, PP.Q_DATA, 0)
        self.hand(200, "poke", self.pp.queue, PP.Q_DATA + 4, 2)
        self.hand(200, "poke", self.pp.queue, PP.Q_PUT, 8)
        self.hand(200, "poke", self.pp.queue, PP.Q_STATE, 1)
        self.hand(200, "release", self.pp.lock)                            # and no event is set: the phone program is not woken
        self.hand(260, "take", self.pp.lock, 200)
        self.hand(260, "poke", self.pp.queue, PP.Q_STATE, 0)
        self.hand(260, "release", self.pp.lock)
        log = self.calm(500)
        self.assertIn("stand-in: caller: the program has taken its call back unserved (the state was 1) and made the state nought", log)

    def test_a_place_takes_only_the_numbers_its_line_gives(self):
        self.a_car(session=4, word=6, owner=0)
        self.unit.place(P, "[d03a8]+1c", 4, (0, 1, 2, 3, 4))
        self.unit.expects_writes(P, 0x7D0000, 0x7DF000)
        self.hand(200, "write", P, OWNER, 4, 3)
        self.hand(200, "write", P, OWNER, 4, 7)
        self.hand(200, "write", P, OWNER + 4, 4, 3)                        # and no line names this word
        code, log, out = self.waiting(400)
        self.assertEqual(self.tried(log), [f"write d000001 {OWNER:x}: 1", f"write d000001 {OWNER:x}: 0", f"write d000001 {OWNER + 4:x}: 0"])
        self.assertEqual(self.violations(log)[0], "a number written at a named place that the test's unit does not let stand there: DiPO.exe")
        self.assertEqual(len(self.violations(log)), 2)


class TheMomentsOfTheCall(Car):
    """The home screen fills the same queue beside the program, in three steps with the lock let go between them. What
    happens when its call falls on each moment of the program's own."""

    def a_caller(self, *moment, wiped: bool = True, **start) -> None:
        self.a_car(session=4, word=6, owner=0, deaf=True, **start)
        if moment:
            self.unit.when(*moment)
        self.pp.open_queue(50)
        if wiped:
            self.pp.call(200, 3, fetch=False)
            self.finish(600)
        else:
            self.pp.call(200, 3)

    def finish(self, at: int) -> None:
        """The caller's last part, made well after the call: where the home screen makes the state nought under the
        program's answer, the answer stands for a few millionths of a second, and whether a caller that looks every
        millisecond sees it is luck. A test must not rest on that, so here the hand does not look: it makes the
        state nought (which it is by then) under the lock and sets the phone program's event, as a caller does
        whose wait for its answer has run out."""
        self.hand(at, "take", self.pp.lock, 1000)
        self.hand(at, "poke", self.pp.queue, PP.Q_STATE, 0)
        self.hand(at, "release", self.pp.lock)
        self.hand(at, "set", self.pp.event)

    def test_while_the_program_holds_the_lock_the_home_screen_comes_first_and_the_server_runs_on_its_entry(self):
        # The home screen stands in line for the lock before the phone program is woken. It empties the queue under the
        # program's entry; the phone program then serves the state the program set, with what the home screen put in.
        # (The description gives the home screen 50 ms between its second step and its third, so that the phone program is
        # sure to have the lock in between; without that, which of the two has it first is the PC's own timing, as it is
        # the car's in the car.)
        self.a_caller("lock", "home", "says", 0, "gaps", 0, 50)
        log = self.calm(1200)
        order = ["home: says 0 (the rear camera) to server 18 (DIPO)", "caller: the program has made a call: function 0 with the word 3 (the phone's page)",
                 "home: the number 1e0000 for server 18 (DIPO) goes into its queue under the lock; put and got were made nought without a look at the state, "
                 "which is 1",
                 "server 18 (DIPO): serves a call: the number 1e0000, function 0: the call of the program's",
                 "phone-program: the word 0 (the rear camera) is put in line for its event thread",
                 "home: LPCError1: the state of the queue of server 18 (DIPO) was 4 when it came to call, not nought",
                 "caller: THE PROGRAM'S CALL IS WIPED: the home screen found the state not nought when it came to call, and made it nought",
                 "phone-program: handles the word 0 (the rear camera)"]
        places = [log.index("stand-in: " + line) for line in order]
        self.assertEqual(places, sorted(places))
        self.assertNotIn("handles the word 3", log)                        # the program's own word is gone
        self.assertNotIn("the program has fetched its answer", log)        # and its answer was made nought under it
        self.assertIn("stand-in: caller: the program has set the phone program's event again", log)

    def test_a_program_whose_answer_was_wiped_still_has_the_phone_program_to_let_go(self):
        # The home screen made the state nought under the program's answer and gave its own call up; its round is left open
        # here, so nothing lets the phone program go. It sits in its wait for the PROGRAM's call: a caller that takes "the
        # state is nought" to mean "nothing is owed" leaves it there, and the home screen's next call is lost on it.
        self.a_car(session=4, word=6, owner=0, deaf=True)
        self.unit.when("answered", "home", "says", 0, "open")
        self.pp.open_queue(50)
        self.pp.call(200, 3, fetch=False)
        code, log, _ = self.waiting(700)
        self.assertIn("stand-in: caller: THE PROGRAM'S CALL IS WIPED: the home screen found the state not nought when it came to call, and made it nought", log)
        self.assertEqual(self.violations(log), ["the phone program was left waiting when the program ended: after its call the program did not set the phone "
                                                "program's event again"])

    def test_right_after_the_program_lets_go_the_server_comes_first_and_the_home_screens_word_is_lost(self):
        self.a_caller("called", "home", "says", 0)
        log = self.calm(1200)
        order = ["caller: the program has made a call", "home: says 0 (the rear camera) to server 18 (DIPO)",
                 "server 18 (DIPO): serves a call: the number 0, function 0: the call of the program's",
                 "phone-program: the word 3 (the phone's page) is put in line for its event thread",
                 "home: the number 1e0000 for server 18 (DIPO) goes into its queue under the lock; put and got were made nought without a look at the state, "
                 "which is 4",
                 "home: LPCError1: the state of the queue of server 18 (DIPO) was 4 when it came to call, not nought: it makes the state nought and GIVES THE CALL "
                 "UP: ITS WORD IS LOST",
                 "phone-program: handles the word 3 (the phone's page)"]
        places = [log.index("stand-in: " + line) for line in order]
        self.assertEqual(places, sorted(places))
        self.assertNotIn("handles the word 0", log)                        # "the camera is on" never reaches the phone program
        self.assertIn("stand-in: home: 1 of its calls were answered; it lost 1 words;", log)

    def test_a_more_urgent_home_screen_gets_in_between_the_programs_letting_go_and_the_servers_taking(self):
        self.a_car(session=4, word=6, owner=0, deaf=True)
        self.unit.lines = [line.replace("home", "home urgency 100") if line == "home" else line for line in self.unit.lines]
        self.unit.when("called", "home", "says", 0, "gaps", 0, 50)
        self.pp.open_queue(50)
        self.pp.call(200, 3, fetch=False)
        self.finish(600)
        log = self.calm(1200)
        self.assertLess(log.index("home: the number 1e0000 for server 18 (DIPO) goes into its queue under the lock"),
                        log.index("server 18 (DIPO): serves a call: the number 1e0000, function 0: the call of the program's"))
        self.assertIn("stand-in: phone-program: the word 0 (the rear camera) is put in line for its event thread", log)

    def test_while_the_state_is_4_and_not_fetched_the_home_screens_call_is_given_up(self):
        self.a_caller("answered", "home", "says", 0)
        log = self.calm(1200)
        self.assertIn("stand-in: home: the number 1e0000 for server 18 (DIPO) goes into its queue under the lock; put and got were made nought without a look at "
                      "the state, which is 4", log)
        self.assertIn("GIVES THE CALL UP: ITS WORD IS LOST", log)
        self.assertNotIn("handles the word 0", log)
        self.assertIn("stand-in: phone-program: handles the word 3 (the phone's page)", log)

    def test_a_home_screen_that_is_slow_over_its_steps_lets_the_program_fetch_first_and_loses_nothing(self):
        self.a_caller("answered", "home", "says", 0, "gaps", 0, 200, wiped=False)
        log = self.calm(1200)
        self.assertNotIn("LPCError", log)
        self.assertRegex(log, r"stand-in: caller: the program has fetched its answer \(the state was 4\)")
        self.assertLess(log.index("phone-program: handles the word 3 (the phone's page)"), log.index("phone-program: handles the word 0 (the rear camera)"))

    def test_a_call_of_the_home_screens_to_another_server_that_is_in_flight_is_given_up(self):
        # The phone program sets the one answer event of the whole unit for the program's call too. The home screen, which
        # waits for another server's answer, is let through, finds that answer not ready, and gives that call up.
        self.a_car(session=4, word=6, owner=0, deaf=True)
        self.pp.server(7, "NAVI", 0x0E070002, slow=300)
        self.unit.when("lock", "home", "says", 5, "to", 7)
        self.pp.open_queue(50)
        self.pp.call(200, 3)
        log = self.calm(1200)
        self.assertIn("stand-in: home: LPCError3: IT WAS LET THROUGH BY THE ANSWER OF SERVER 18, and the state of the queue of server 7 (NAVI) was 2, not 4: it "
                      "gives that call up and makes the state nought under the server", log)
        self.assertIn("stand-in: server 7 (NAVI): LPCError2: the state of its queue was made 0 while its function ran: it makes the state nought and does not "
                      "wait", log)                                        # and the other server finds its state changed under it
        self.assertIn("it gave up 1 calls, 1 of them because another server's answer let it through", log)
        self.assertIn("stand-in: phone-program: handles the word 3 (the phone's page)", log)       # the program's own call went through

    def test_a_moment_is_counted_the_description_names_which(self):
        self.a_car(session=4, word=6, owner=0, deaf=True)
        self.unit.when("answered", "home", "says", 0, nth=2)
        self.pp.open_queue(50)
        self.pp.call(200, 2)
        self.pp.call(400, 6, fetch=False)
        self.finish(800)
        log = self.calm(1400)
        self.assertLess(log.index("phone-program: handles the word 2 (media)"), log.index("home: says 0 (the rear camera)"))
        self.assertEqual(log.count("stand-in: home: says 0"), 1)


# ---- layer 3: the camera, and touches ----

class TheCamera(Car):
    """The car borrows the screen (the rear camera, the car's own call) and gives it back."""

    def test_the_camera_while_the_phone_has_the_screen_and_the_phones_page_afterwards_bring_up_the_cars_own_page(self):
        # As the car's own code does it: the camera borrows for good and the owner as it was is kept (3). The phone's page
        # afterwards, as news, ends the borrowing WITHOUT asking the phone for its page; the phone has its screen back
        # and reports it; the owner word is 0 then, and the home screen is asked for the car's own phone page.
        self.a_car(session=4, word=3, owner=3)
        self.unit.pictures(*CAR, support.stream_of(*CAR, 100), every=20)
        self.unit.at(200, "home", "says", 0)
        self.looks(450, PP.WORD, OWNER, AS_IT_WAS, TOUCHES)
        self.unit.at(500, "home", "says", 3)
        self.looks(800, PP.WORD, OWNER, AS_IT_WAS, TOUCHES, hand=3)
        log = self.calm(900)
        self.assertEqual(self.sent(log), [BORROWS_FOR_GOOD, GIVES_BACK])
        self.assertEqual(self.looked(log), [0, 2, 3, 0])
        self.assertEqual(self.looked(log, hand=3), [3, 3, 3, 1])
        self.assertEqual(log.count(PAGE), 1)
        self.assertNotIn(ASKED, log)
        order = ["phone: lends the car its screen, and draws nothing meanwhile", "phone: has its screen back, and draws again",
                 "phone: reports its modes: the phone has the screen", "phone-program: ASKS THE HOME SCREEN FOR THE CAR'S OWN PHONE PAGE"]
        places = [log.index("stand-in: " + line) for line in order]
        self.assertEqual(places, sorted(places))
        # It drew nothing while its screen was lent, and the stream was not taken down.
        lent, back = log.index("phone: lends the car"), log.index("phone: has its screen back")
        self.assertNotIn("ring: picture", log[lent:back])
        self.assertIn("ring: picture", log[back:])
        self.assertNotIn("the stream is taken down", log)

    def test_the_noted_word_made_3_while_the_screen_is_lent_keeps_the_cars_own_page_away(self):
        # The method's way through a borrowing, by a hand: while the camera has the screen the noted word is made 3, so that
        # the home screen's "phone's page" afterwards is nothing new: no giving back, the owner stays 2. Then "other" is
        # said (the car takes), and the screen is asked for as at the first time. The car's own page is never asked for.
        self.a_car(session=4, word=3, owner=3)
        self.pp.places()
        self.pp.open_queue(50)
        self.unit.at(200, "home", "says", 0)
        self.hand(400, "write", P, PP.WORD, 4, 3)
        self.hand(400, "write", P, TOUCHES, 4, 0)
        self.unit.at(500, "home", "says", 3)
        self.looks(750, PP.WORD, OWNER, TOUCHES)
        self.pp.call(800, 6)
        self.pp.call(1000, 3, under=self.pp.take_writes())
        self.looks(1500, PP.WORD, OWNER, TOUCHES, hand=3)
        log = self.calm(1600)
        self.assertEqual(self.sent(log), [BORROWS_FOR_GOOD, TAKES])
        self.assertEqual(self.looked(log), [3, 2, 1])                      # the mark that touches are wanted is the keeper's sign that the camera is gone
        self.assertEqual(self.looked(log, hand=3), [3, 3, 1])
        self.assertNotIn(PAGE, log)
        self.assertEqual(log.count(ASKED), 1)
        self.assertIn("stand-in: phone-program: the word is the one it has noted: its screen object is not asked, and nothing is noted", log)

    def test_the_cars_own_call_marks_that_it_came_while_the_phone_had_the_screen(self):
        self.a_car(session=4, word=3, owner=3)
        self.unit.at(200, "home", "says", 1)
        self.looks(500, OWNER, SCREEN + 0x50, AS_IT_WAS)
        log = self.calm(600)
        self.assertEqual(self.sent(log), [BORROWS_FOR_GOOD])
        self.assertEqual(self.looked(log), [2, 1, 3])

    def test_display_off_borrows_until_the_user_asks(self):
        self.a_car(session=4, word=3, owner=3)
        self.unit.at(200, "home", "says", 4)
        self.looks(450, OWNER)
        self.unit.at(500, "home", "says", 0)                               # and the camera on top of that borrows for good
        self.looks(750, OWNER, hand=3)
        log = self.calm(850)
        self.assertEqual(self.sent(log), [BORROWS, BORROWS_FOR_GOOD])
        self.assertEqual(self.looked(log) + self.looked(log, hand=3), [1, 2])

    def test_the_camera_at_the_moment_of_the_programs_own_call_is_lost(self):
        # "The camera is on" said while the program's answer stands unfetched never reaches the phone program: the phone goes
        # on as the owner of the screen. Nothing can close this from the program's side; it can only keep the moment short.
        self.a_car(session=4, word=6, owner=0)
        self.pp.places()
        self.unit.when("answered", "home", "says", 0)
        self.pp.open_queue(50)
        self.pp.call(200, 3, under=self.pp.take_writes(), fetch=False)
        for step in (("take", self.pp.lock, 1000), ("poke", self.pp.queue, PP.Q_STATE, 0), ("release", self.pp.lock), ("set", self.pp.event)):
            self.hand(600, *step)                                          # the caller's last part, once its wait for an answer has run out
        self.looks(1000, PP.WORD, OWNER)
        log = self.calm(1200)
        self.assertIn("GIVES THE CALL UP: ITS WORD IS LOST", log)
        self.assertEqual(self.looked(log), [3, 3])
        self.assertEqual(self.sent(log), [])


class Touches(Car):
    """What the phone program's touch thread keeps, and what a notice does with it."""

    THREAD = PP.TOUCH

    def a_car_with_fingers(self, **start) -> None:
        self.a_car(session=4, word=3, owner=3, touch_thread=True, **start)

    def kept(self, log: str) -> list[str]:
        return self.said(log, "touch")

    def touches(self, log: str) -> list[str]:
        return re.findall(r"stand-in: phone: is sent a touch (.+?)\r?\n", log)

    def test_a_finger_is_kept_as_a_record_of_twenty_bytes(self):
        self.a_car_with_fingers()
        self.unit.at(100, "finger", 1, "down", 100, 500, "stamp", 1000)
        self.unit.at(120, "finger", 1, "down", 110, 505, "stamp", 1016)
        self.unit.at(140, "finger", 1, "up", 110, 505, "stamp", 1032)
        self.looks(300, self.THREAD + 0x100, self.THREAD + 0x108, self.THREAD + 0x10C)
        log = self.calm(350, plan=f"range DiPO.exe {PP.HEAP[0]:x} {PP.HEAP[0] + 0x1000:x}\n")
        self.assertEqual(self.kept(log), ["kept: finger 1, time 1000, down, at 100,500 (1 are kept)", "kept: finger 1, time 1016, down, at 110,505 (2 are kept)",
                                          "kept: finger 1, time 1032, up, at 110,505 (3 are kept)"])
        passing, begin, end = self.looked(log)
        self.assertEqual((passing, end - begin), (0, 60))
        heap = support.memory_file(self.out, "DiPO.exe", P, PP.HEAP[0], 0x1000).read_bytes()
        records = [struct.unpack_from("<5I", heap, begin - PP.HEAP[0] + 20 * i) for i in range(3)]
        self.assertEqual(records, [(1, 1000, 1, 100, 500), (1, 1016, 1, 110, 505), (1, 1032, 0, 110, 505)])

    def test_a_finger_outside_the_threads_own_copy_of_the_area_is_kept_as_up_at_the_areas_corner(self):
        self.a_car_with_fingers()
        self.unit.at(100, "finger", 1, "down", 100, 100, "stamp", 7)       # above the picture as the car has it
        log = self.calm(250)
        self.assertEqual(self.kept(log), ["kept: finger 1, time 7, up, at 10,424 (1 are kept)"])

    def test_sixty_are_kept_and_the_oldest_is_dropped_first(self):
        self.a_car_with_fingers()
        for i in range(63):
            self.unit.at(100, "finger", 2, "down", 100 + i, 500, "stamp", 5000 + i)
        self.looks(400, self.THREAD + 0x108, self.THREAD + 0x10C)
        log = self.calm(450, plan=f"range DiPO.exe {PP.HEAP[0]:x} {PP.HEAP[0] + 0x1000:x}\n")
        self.assertEqual(self.kept(log)[-1], "kept: finger 2, time 5062, down, at 162,500 (60 are kept)")
        begin, end = self.looked(log)
        self.assertEqual(end - begin, 60 * 20)
        heap = support.memory_file(self.out, "DiPO.exe", P, PP.HEAP[0], 0x1000).read_bytes()
        self.assertEqual(struct.unpack_from("<5I", heap, begin - PP.HEAP[0]), (2, 5003, 1, 103, 500))

    def test_a_notice_passes_on_the_kept_touch_whose_time_equals_its_own_and_what_followed_it(self):
        self.a_car_with_fingers()
        self.unit.at(100, "finger", 1, "up", 300, 600, "stamp", 990)       # an older touch of the same finger: passed over, and taken out
        self.unit.at(100, "finger", 1, "down", 100, 500, "stamp", 1000)
        self.unit.at(100, "finger", 2, "down", 400, 700, "stamp", 1008)    # another finger: not passed on
        self.unit.at(100, "finger", 1, "down", 110, 505, "stamp", 1016)
        self.unit.at(100, "finger", 1, "up", 110, 505, "stamp", 1032)
        self.unit.at(200, "notice", 1, 1000)
        self.looks(400, self.THREAD + 0x100, self.THREAD + 0x108, self.THREAD + 0x10C)
        log = self.calm(450)
        self.assertEqual(self.touches(log), ["for the notice: down at 90,76", "for the notice: down at 100,81", "for the notice: up at 100,81"])
        passing, begin, end = self.looked(log)
        self.assertEqual((passing, end - begin), (0, 0))                   # the finger was lifted; everything that was passed is out of the store
        self.assertIn("stand-in: phone: connected 1 times; was asked for its screen 0 times; was sent 3 touches", log)

    def test_a_notice_whose_time_is_no_kept_touchs_time_passes_nothing_on(self):
        self.a_car_with_fingers()
        self.unit.at(100, "finger", 1, "down", 100, 500, "stamp", 1000)
        self.unit.at(200, "notice", 1, 1001)
        log = self.calm(350)
        self.assertEqual(self.touches(log), [])
        self.assertIn('stand-in: phone-program: no kept "down" of finger 1 has the time 1001: nothing is sent to the phone', log)

    def test_a_finger_that_is_being_passed_on_goes_on_by_the_touch_thread_itself(self):
        self.a_car_with_fingers()
        self.unit.at(100, "finger", 1, "down", 100, 500, "stamp", 1000)
        self.unit.at(200, "notice", 1, 1000)
        self.looks(280, self.THREAD + 0x100)
        self.unit.at(300, "finger", 1, "down", 120, 510, "stamp", 1100)
        self.unit.at(320, "finger", 1, "up", 120, 510, "stamp", 1116)
        self.unit.at(340, "finger", 1, "down", 130, 520, "stamp", 1200)    # a new touch: kept again, and it needs a notice of its own
        self.looks(450, self.THREAD + 0x100, hand=3)
        log = self.calm(500)
        self.assertEqual(self.touches(log), ["for the notice: down at 90,76", "by the touch thread itself: down at 110,86", "by the touch thread itself: up at 110,86"])
        self.assertEqual(self.looked(log) + self.looked(log, hand=3), [1, 0])
        self.assertEqual(self.kept(log)[-1], "kept: finger 1, time 1200, down, at 130,520 (1 are kept)")

    def test_both_copies_of_the_area_have_to_say_where_the_picture_is(self):
        # A touch in the upper part of the large picture: with only the input object's area made large the touch thread
        # still calls it outside; with only the thread's copy made large the place sent to the phone is off by the old top.
        for input_area, thread_area, expected in (((10, 56, 748, 856), (10, 56, 748, 856), ["for the notice: down at 90,144"]),
                                                  ((10, 56, 748, 856), PP.AREA, []),
                                                  (PP.AREA, (10, 56, 748, 856), ["for the notice: down at 90,-224"])):
            with self.subTest(input_area=input_area, thread_area=thread_area):
                self.setUp()
                self.a_car_with_fingers(area=input_area)
                self.unit.plant(P, self.THREAD + 0xF0, *thread_area)
                self.unit.at(100, "finger", 1, "down", 100, 200, "stamp", 1000)
                self.unit.at(200, "notice", 1, 1000)
                log = self.calm(350)
                self.assertEqual(self.touches(log), expected)
                self.unit.close()

    def test_a_notice_is_taken_only_while_touches_are_wanted_in_a_session(self):
        for start, words in ((dict(touches=0), "a notice of a touch is dropped: touches are not wanted"),
                             (dict(session=1, owner=0), "a notice of a touch, and no phone session: dropped")):
            with self.subTest(start=start):
                self.setUp()
                self.a_car(**{**dict(session=4, word=6, owner=3, touch_thread=True), **start})
                self.unit.at(100, "finger", 1, "down", 100, 500, "stamp", 1000)
                self.unit.at(200, "notice", 1, 1000)
                log = self.calm(350)
                self.assertEqual(self.touches(log), [])
                self.assertIn("stand-in: phone-program: " + words, log)
                self.unit.close()

    def test_the_touch_thread_is_made_at_the_phones_page_with_its_own_copy_of_the_area(self):
        self.a_car(session=4, word=6, owner=3, area=(10, 56, 748, 856))
        self.unit.at(100, "finger", 1, "down", 100, 500, "stamp", 1)
        self.unit.at(200, "home", "says", 3)
        self.looks(500, INPUT + 8)
        self.looks(500, *range(PP.HEAP[0] + 0xF0, PP.HEAP[0] + 0x100, 4), hand=3)
        log = self.calm(600)
        self.assertEqual(self.kept(log), ["a finger is on the panel, and the phone program has no touch thread: nothing is kept"])
        self.assertEqual(self.looked(log), [PP.HEAP[0]])
        self.assertEqual(self.looked(log, hand=3), [10, 56, 748, 856])
        self.assertIn(f"stand-in: phone-program: makes its touch thread at {PP.HEAP[0]:x}, with its own copy of the area for touches: 10, 56, 748 by 856", log)

    def test_a_notice_from_a_hand_as_the_touch_library_will_send_it(self):
        self.a_car_with_fingers()
        self.unit.at(100, "finger", 1, "down", 100, 500, "stamp", 1000)
        self.hand(200, "notice", 1, 1000)
        log = self.calm(350)
        self.assertEqual(self.touches(log), ["for the notice: down at 90,76"])
        self.assertEqual(self.tried(log), ["notice: finger 1, time 1000"])


class TheFacesPart(Model):
    """The face's part, played by the stand-in for a run in which only the working copy runs."""

    def test_a_face_that_lives_leaves_its_large_view_and_is_ended(self):
        # One line for each stretch of the face's life: its count (4 bytes into the piece) goes on, and its large view
        # (8 bytes in) is up or not. Where one line ends and the next begins the same face goes on; at the last end the
        # count stands still, which to the keeper is a face that is gone once two seconds have passed.
        self.unit.face(100, 400, large=True, every=20)
        self.unit.face(400, 600, every=20)
        self.hand(50, "open", "memory", "RIDGE_PHONE_1", 0x100)
        self.hand(50, "view", "RIDGE_PHONE_1", "read")
        for when in (60, 250, 390, 500, 590, 700, 850):
            self.hand(when, "peek", "RIDGE_PHONE_1", 4)
            self.hand(when, "peek", "RIDGE_PHONE_1", 8)
        log = self.calm(900)
        seen = [int(v, 16) for v in re.findall(r"try 1: peek RIDGE_PHONE_1 [48]: ([0-9a-f]+)", log)]
        counts, large = seen[0::2], seen[1::2]
        self.assertEqual(large, [0, 1, 1, 0, 0, 0, 0])
        self.assertEqual(counts[0], 0)
        self.assertTrue(all(a < b for a, b in zip(counts[:5], counts[1:5])), counts)     # it goes on through both lines
        self.assertEqual(counts[5], counts[6])                                           # and stands still after the last
        self.assertEqual(self.said(log, "face"), ["the face lives from now, its large view up: its count goes on every 20 ms",
                                                  "the face lives from now, its large view not up: its count goes on every 20 ms",
                                                  "the face is ended: its count stands still from now"])

    def test_a_word_that_goes_on_counting_as_the_faces_count_does_and_stops_when_the_face_is_gone(self):
        self.unit.own("RIDGE_PHONE_1", 0x100)
        self.unit.at(100, "own", "RIDGE_PHONE_1", "4", "counts", 20)
        self.unit.at(100, "own", "RIDGE_PHONE_1", "8", "1")
        self.unit.at(500, "own", "RIDGE_PHONE_1", "4", "stops")
        self.hand(50, "open", "memory", "RIDGE_PHONE_1", 0x100)
        self.hand(50, "view", "RIDGE_PHONE_1", "read")
        for when in (60, 300, 450, 650, 800):
            self.hand(when, "peek", "RIDGE_PHONE_1", 4)
        self.hand(800, "peek", "RIDGE_PHONE_1", 8)
        log = self.calm(900)
        seen = [int(v, 16) for v in re.findall(r"try 1: peek RIDGE_PHONE_1 4: ([0-9a-f]+)", log)]
        self.assertEqual(seen[0], 0)
        self.assertGreater(seen[1], 5)
        self.assertGreater(seen[2], seen[1])
        self.assertGreater(seen[3], seen[2])
        self.assertEqual(seen[4], seen[3])                                 # it stands still: to the keeper the face is gone after two seconds of that
        self.assertIn("stand-in: try 1: peek RIDGE_PHONE_1 8: 1", log)
        self.assertEqual(self.said(log, "own"), ["the word at 4 of the program's own shared memory RIDGE_PHONE_1 goes on counting from now, as another copy of the "
                                                 "program would count it",
                                                 "1 words are written into the program's own shared memory RIDGE_PHONE_1, up to c, as another copy of the program "
                                                 "would write them",
                                                 "the word at 4 of the program's own shared memory RIDGE_PHONE_1 counts no more"])


if __name__ == "__main__":
    unittest.main()
