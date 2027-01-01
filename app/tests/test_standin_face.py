# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Version 0.4 on a made-up unit: the program's face, shown through the car's own Qt.

The program for the unit has had no picture since its own graphics took the unit down. From
version 0.4 it can show one the way the car's own apps do (src/face.c): it creates Qt's
application object and a view, hands the view a file of QML, and answers the car when its tile
changes state. None of that can be tried on a PC with the car's libraries, so the libraries are
made up here (tests/standin.c): they say what they were asked for and do to the program what a
test's description says the car does. What is tried:

  - that the program asks for exactly what the car's own smallest Qt program asks for, in that
    order, with the words the car started it with;
  - that it answers every change of its tile as the car's own apps answer it
    (docs/vehicle/app-platform.md, section 6);
  - that what the work says about itself reaches the picture and the tile;
  - that nothing at all is called when a library, a function or the QML file is missing;
  - that a fault inside the car's libraries ends the face and leaves the work alone;
  - and when a face is shown at all: only when the stick asks, and never again with a stick on
    which one did not come up whole.

    python -m unittest discover -s app/tests -v
"""
from __future__ import annotations

import ctypes
import json
import re
import shutil
import struct
import sys
import threading
import time
import unittest
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402

FAST = ("--wait-ms", "30", "--look-ms", "20", "--beat-ms", "300")
AREA = "8 320 748 576"            # x y w h: where the car lets the app draw when its tile is large, as it said in the car (T-0011)
QML = ("main.qml", "Home.qml", "Tokens.js")
PLAN = "file \\SD\\PartNumber\\PartNumber3.bin\nreport\n"   # work that ends as done


def will_answer(before: int, to: int) -> int | None:
    """What a car's own app answers to "the tile will change" (docs/vehicle/app-platform.md, section 6)."""
    if to == 0:
        return None
    if before == 3:
        return 0 if to in (1, 2, 5, 7) else 1
    if before == 5 and to == 3:
        return 0
    return 1


def did_answer(before: int, to: int) -> tuple[bool, int] | None:
    """(the app shows its content, what it answers) for "the tile has changed"."""
    if to == 0:
        return None
    if (to == 3 and before != 3) or (before == 3 and to in (4, 5)):
        return True, 0
    return False, 0 if (before == 6 and to == 2) else 1


class Faced(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not support.STANDIN.exists():
            raise unittest.SkipTest("build first: python app/build.py standin")

    def setUp(self):
        self.unit = support.Unit()
        self.addCleanup(self.unit.close)

    def a_unit(self, *car: str, qt: bool = True, face: bool = True, qml: bool = True, plan: str = PLAN,
               hold: str | None = None, again: int = 2) -> Path:
        """A unit with a stick that asks for the work and for the face, and a car that does what the lines say."""
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)) * 3)
        stick = self.unit.stick(auto=True, again=again, plan=plan)
        if hold is not None:
            (stick / "RIDGE" / "hold.txt").write_text(hold, encoding="utf-8")
        if face:
            (stick / "RIDGE" / "face.txt").write_text("show where the work stands\r\n")
        if qml:
            for name in QML:
                shutil.copyfile(support.STANDIN.parent / name, self.unit.real(self.unit.APP) / name)
        if qt:
            self.unit.line("qt")
        for line in car:
            self.unit.line("car " + line)
        return stick

    def said(self, log: str) -> list[str]:
        """What the made-up libraries were asked for, in order."""
        return re.findall(r"stand-in: qt: (.*?)\r?\n", log)

    def pictures(self, log: str) -> list[dict]:
        """Every line of data the picture was handed, in order."""
        return [json.loads(line) for line in re.findall(r"stand-in: qt: context ridgeData = (\{.*?\})\r?\n", log)]

    def clean(self, log: str) -> None:
        self.assertNotIn("VIOLATION", log)
        self.assertNotIn("HARM", log)


class ComingUp(Faced):
    """The steps, and what each is handed."""

    def test_it_asks_for_what_the_cars_own_smallest_qt_program_asks_for_in_that_order(self):
        self.a_unit("qml ready", "ticks 2 20")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.clean(log)
        said = self.said(log)
        order = ["messages go to the program",
                 "application object with 6 words: [\\HDD3\\Qt\\0x48410002\\app\\Ridge.exe] [0x00000003] [0x48410002] [] [] [0:3:1:0:0x19:2]; built for 50100",
                 "the car is handed [0x00000003] [0x48410002] [] [] [0:3:1:0:0x19:2] and told that the app has started",
                 "the car has the program's object",
                 "view created",
                 "view colour 2",
                 "view source file:///HDD3/Qt/0x48410002/app/main.qml (the file is there)",
                 "view shown",
                 "the event loop begins",
                 "the event loop ends",
                 "the car has let go of the program's object",
                 "view ended",
                 "application object ended; the car is told that the app ends"]
        at = 0
        for wanted in order:
            self.assertIn(wanted, said[at:], f"not said, or not in this order: {wanted}\n" + "\n".join(said))
            at = said.index(wanted, at) + 1
        # The name the QML reads exists before the QML is read, and the tile has its two lines before there is a picture.
        self.assertLess(next(i for i, s in enumerate(said) if s.startswith("context ridgeData")), said.index(order[6]))
        self.assertLess(next(i for i, s in enumerate(said) if s.startswith("tile texts")), said.index("view created"))
        # Every step before the event loop is in the log before it is taken.
        self.assertLess(log.index("face: creating the application object"), log.index("stand-in: qt: application object"))
        self.assertLess(log.index("face: showing the view"), log.index("stand-in: qt: view shown"))
        self.assertIn("face: the view says its state is 1 (ready)", log)

    def test_the_start_the_car_made_shows_it_and_the_working_copy_never_does(self):
        self.a_unit("ticks 2 20")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        logs = {out.name: (out / "ridge.log").read_text(encoding="utf-8") for out in dict.fromkeys(self.unit.outs)}
        self.assertEqual(len(logs), 3, logs.keys())                 # the start the car made, the working copy, and the proof of the guard
        first = logs[sorted(logs)[0]]
        second = next(text for text in logs.values() if "this is the second copy" in text)
        proof = next(text for text in logs.values() if "this copy was started to prove the guard" in text)
        self.assertIn("face: shown", first)
        self.assertIn("this start now shows the program's face", first)
        self.assertNotIn("face:", second)
        self.assertNotIn("face:", proof)
        front = sorted(dict.fromkeys(self.unit.outs))[0]
        self.assertTrue((front / "facing.txt").exists())

    def test_the_two_lines_on_the_tile_are_text_with_its_length_and_no_picture(self):
        self.a_unit("ticks 2 20")
        _, log, _ = self.unit.start()
        found = re.findall(r"qt: tile texts \[(.*?)\] \[(.*?)\] picture \[(.*?)\] lengths (\d+) (\d+) (\d+)", log)
        self.assertTrue(found, log)
        for main, sub, picture, a, b, c in found:
            self.assertEqual((int(a), int(b), int(c)), (len(main.encode()) + 1, len(sub.encode()) + 1, 1))
            self.assertEqual(picture, "")
            self.assertTrue(main and sub)


class TheTile(Faced):
    """What the car says about the tile, and what the program answers."""

    WALK = (2, 3, 4, 3, 5, 3, 6, 2, 1, 3, 1, 6, 3, 2, 3, 3, 0, 6, 4, 6, 2, 7)

    def test_every_change_is_answered_as_the_cars_own_apps_answer_it(self):
        steps = []
        for state in self.WALK:
            # After each change the picture says that it has drawn, as it does in the car when it is shown anew;
            # the answer to "has changed" waits for that word.
            steps += [f"will {state} {AREA if state in (3, 4, 5) else '0 0 0 0'}", "did", "qml drawn"]
        self.a_unit(*steps)
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.clean(log)
        answers = [(kind, int(n)) for kind, n in re.findall(r"qt: answer (will|did) (\d+)", log)]
        expected, before, shows = [], 0, []
        for state in self.WALK:
            w = will_answer(before, state)
            if w is not None:
                expected.append(("will", w))
            d = did_answer(before, state)
            if d is not None:
                expected.append(("did", d[1]))
                shows.append(d[0] or (state in (3, 4, 5) and shows[-1] if shows else False))
                before = state
                if state == 7:
                    break
        self.assertEqual(answers, expected)
        self.assertIn("face: that is no state: nothing is answered", log)

    def test_the_picture_is_shown_only_in_the_area_and_the_states_the_car_gives_it(self):
        self.a_unit("will 2 0 0 0 0", "did", f"will 3 {AREA}", "did", "will 1 0 0 0 0", "did", f"will 3 {AREA}", "did",
                    "will 4 5 84 758 828", "did", "will 6 0 0 0 0", "did")
        _, log, _ = self.unit.start()
        seen = [(p["state"], p["shown"], p["x"], p["y"], p["w"], p["h"]) for p in self.pictures(log)]
        self.assertIn((3, 1, 8, 320, 748, 576), seen)
        self.assertIn((4, 1, 5, 84, 758, 828), seen)
        for state, shown, *_ in seen:
            if shown:
                self.assertIn(state, (3, 4), seen)
        # Before the tile shrinks the content is taken away, and the answer comes after that.
        hidden = log.index('"shown":0,"state":3')
        self.assertLess(log.index("the tile will change from 3 to 1"), hidden)
        self.assertLess(hidden, log.index("qt: answer will 0"))
        self.assertEqual(seen[-1][:2], (6, 0))

    def test_the_answer_to_has_changed_waits_until_the_picture_says_it_has_drawn(self):
        self.a_unit("qml ready", f"will 3 {AREA}", "did", "wait 60", "qml drawn", "ticks 1 10")
        _, log, _ = self.unit.start()
        changed = log.index("the tile has changed from 0 to 3")
        drawn = log.index("stand-in: qt: answer did 0")
        self.assertLess(changed, log.index('"shown":1,"state":3', changed))
        self.assertLess(log.index('"shown":1,"state":3', changed), drawn)
        self.assertEqual(log.count("qt: answer did"), 1)
        self.assertNotIn("has not said that it has drawn", log)

    def test_a_picture_that_never_says_it_has_drawn_does_not_keep_the_car_waiting(self):
        self.a_unit("qml ready", f"will 3 {AREA}", "did", "wait 800", "ticks 1 10")
        _, log, _ = self.unit.start()
        self.assertIn("face: the QML has not said that it has drawn in 700 ms", log)
        self.assertEqual(re.findall(r"qt: answer did (\d)", log), ["0"])

    def test_a_picture_that_has_not_been_heard_from_at_all_is_not_waited_for(self):
        self.a_unit(f"will 3 {AREA}", "did")
        self.unit.line("qt-silent-load")                             # a QML that says nothing, not even while it is loaded
        _, log, _ = self.unit.start()
        self.assertNotIn("the QML is heard from", log)
        self.assertEqual(re.findall(r"qt: answer (will|did) (\d)", log), [("will", "1"), ("did", "0")])

    def test_the_car_ends_the_app_and_everything_is_given_back(self):
        self.a_unit("will 7 0 0 0 0", "did", "ticks 50 20")          # nothing after the end is run
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        said = self.said(log)
        self.assertIn("asked to end the event loop", said)
        self.assertEqual(said[said.index("asked to end the event loop") + 1], "the event loop ends")
        self.assertIn("face: the car ends the app: leaving the event loop", log)
        self.assertIn("the face has ended", log)
        self.assertTrue(log.rstrip().endswith("leaving, code 0"), log[-300:])

    def test_the_cars_other_words_are_written_down_and_answered_by_nothing(self):
        self.a_unit("says 9 1 0", "says 12 3 0", "says 5 10 200", "says 0 0 0")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.assertIn("face: the car says: the mute status (1, 0)", log)
        self.assertIn("face: the car says: a picture operation on the tile (3, 0)", log)
        self.assertIn("face: the car says: a playing position (10, 200)", log)
        self.assertNotIn("qt: answer", log)


class TheWork(Faced):
    """Where the work stands reaches the picture and the tile."""

    def test_the_record_of_the_work_is_whole_and_says_how_it_ended(self):
        self.a_unit("ticks 25 40")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.clean(log)
        written = int(re.search(r"job: ended in state 2: (\d+) written", log).group(1))
        record = self.unit.real("\\HDD3\\Qt\\0x48410002\\data\\status.txt").read_bytes()
        body, last = record[:-13], record[-13:].decode()
        self.assertTrue(record.startswith(b"ridge status 1\n"))
        self.assertEqual(last, "end %08x\n" % zlib.crc32(body))
        fields = dict(line.split(" ", 1) for line in body.decode().splitlines()[1:] if " " in line)
        self.assertEqual(fields["phase"], "6")                      # done
        self.assertEqual(int(fields["files"]), written)
        self.assertGreaterEqual(written, 2)                          # the file and the report, at the least
        last_picture = self.pictures(log)[-1]
        self.assertEqual((last_picture["have"], last_picture["phase"], last_picture["files"]), (1, 6, written))
        self.assertIn("qt: tile texts [Ferdig] [Du kan ta ut minnepinnen]", log)

    def test_the_record_and_the_note_of_the_faces_end_are_all_that_is_made_in_the_unit_and_only_when_the_stick_asks_for_the_face(self):
        # Two small files in the program's own folder: the record of the work, and (from version 0.8.3) the note a face
        # leaves when it has come to its end in order, which holds the name of that start's folder on the stick.
        stick = self.a_unit("ticks 10 30")
        before = support.tree_state(self.unit.root, skip=stick)
        _, log, _ = self.unit.start()
        self.clean(log)
        after = support.tree_state(self.unit.root, skip=stick)
        made = sorted(set(after) - set(before))
        self.assertEqual(made, ["HDD3\\Qt\\0x48410002\\data\\faceleft.txt", "HDD3\\Qt\\0x48410002\\data\\status.txt"])
        faced = [f.name for f in (stick / "RIDGE" / "out").iterdir() if (f / "facing.txt").exists()]     # the start whose face it was
        self.assertEqual(len(faced), 1)
        self.assertEqual(self.unit.real("\\HDD3\\Qt\\0x48410002\\data\\faceleft.txt").read_text().strip(), faced[0])
        self.assertEqual({name: after[name] for name in before}, before)       # and nothing that was there has changed

    def test_without_face_txt_no_record_is_made(self):
        stick = self.a_unit("ticks 2 20", face=False)
        before = support.tree_state(self.unit.root, skip=stick)
        self.unit.start()
        self.assertEqual(support.tree_state(self.unit.root, skip=stick), before)

    def test_while_the_work_runs_the_picture_and_the_tile_say_so(self):
        self.a_unit("ticks 60 50", plan="file \\SD\\PartNumber\\PartNumber3.bin\nwait Nothing.dll 2\nreport\n", again=1)
        code, log, _ = self.unit.start(*FAST)
        self.assertEqual(code, 0, log)
        phases = [p["phase"] for p in self.pictures(log) if p["have"]]
        self.assertIn(1, phases)
        self.assertEqual(phases[-1], 6)
        self.assertLess(phases.index(1), len(phases) - 1)
        self.assertIn("qt: tile texts [Leser fra bilen]", log)
        self.assertLess(log.index("qt: tile texts [Leser fra bilen]"), log.index("qt: tile texts [Ferdig]"))

    def test_a_wait_for_the_phone_is_shown_as_one_with_the_time_it_has_left(self):
        hold = "wait DipoSourceFilter.dll 3\nreport\n"
        self.a_unit("ticks 90 50", hold=hold)
        code, log, _ = self.unit.start(*FAST)
        self.assertEqual(code, 0, log)
        waiting = [p for p in self.pictures(log) if p["have"] and p["phase"] == 2]
        self.assertTrue(waiting, [p["phase"] for p in self.pictures(log)])
        self.assertTrue(all(1 <= p["wait"] <= 3 for p in waiting), waiting)
        self.assertRegex(log, r"qt: tile texts \[Koble til telefonen\] \[Venter i 0:0[1-3] til\]")

    def test_while_it_waits_for_the_phone_the_picture_shows_what_the_visit_has_brought_so_far(self):
        """In the car (T-0011) the picture said 0 files while the program waited for the phone, after 1,418 were written."""
        hold = "wait DipoSourceFilter.dll 3\nreport\n"
        self.a_unit("ticks 110 50", hold=hold)
        code, log, _ = self.unit.start(*FAST)
        self.assertEqual(code, 0, log)
        self.clean(log)
        ends = [(int(a), int(b)) for a, b in re.findall(r"job: ended in state \d: (\d+) written, \d+ failed, (\d+) kB", log)]
        self.assertEqual(len(ends), 3, log)                          # the work for the stick, the part for the phone session, the bringing out
        first, second, moved = ends
        self.assertGreaterEqual(first[0], 2)
        self.assertGreaterEqual(second[0], 1)                        # no phone came: the wait failed, and the report was still written
        self.assertGreater(moved[0], second[0])                      # what is moved is more than what was read: the log and the lists go with it
        waiting = [p for p in self.pictures(log) if p["have"] and p["phase"] == 2]
        self.assertTrue(waiting, [p["phase"] for p in self.pictures(log)])
        self.assertTrue(all(p["files"] == first[0] and p["kb"] == first[1] for p in waiting), (first, waiting))
        done = [p for p in self.pictures(log) if p["have"] and p["phase"] == 6]
        self.assertTrue(done, [p["phase"] for p in self.pictures(log)])
        self.assertEqual(done[-1]["files"], first[0] + second[0])    # the sum of the two readings, and not what was moved on top
        self.assertEqual(done[-1]["kb"], first[1] + second[1])
        self.assertEqual(done[-1]["held"], 0)
        moving = [p for p in self.pictures(log) if p["have"] and p["phase"] == 5]
        self.assertTrue(all(p["files"] == first[0] + second[0] for p in moving), moving)

    def test_a_record_that_is_broken_is_not_shown(self):
        stick = self.a_unit("ticks 3 20")
        self.unit.start()
        record = self.unit.real("\\HDD3\\Qt\\0x48410002\\data\\status.txt")
        self.assertTrue(record.exists())
        whole = record.read_bytes()
        self.assertIn(b"phase 6\n", whole)
        record.write_bytes(whole.replace(b"phase 6", b"phase 1"))    # changed after it was written: the check at its end no longer holds
        for name in ("facing.txt",):                                 # the first face was short: let the stick allow another
            for folder in (stick / "RIDGE" / "out").iterdir():
                (folder / name).unlink(missing_ok=True)
        _, log, _ = self.unit.start()
        self.assertIn("this start now shows the program's face", log)
        self.assertTrue(all(p["have"] == 0 for p in self.pictures(log)), self.pictures(log))
        self.assertIn("qt: tile texts [Klar]", log)

    def test_work_that_has_stopped_writing_its_record_is_said_to_be_gone(self):
        self.a_unit("ticks 3 20")
        self.unit.start()
        record = self.unit.real("\\HDD3\\Qt\\0x48410002\\data\\status.txt")
        lines = ["ridge status 1", "phase 1", "files 5", "failed 0", "kilobytes 100", "seconds 9", "wait 0", "held 0", "ticks 1000",
                 "current x.bin"]
        body = ("\n".join(lines) + "\n").encode()
        record.write_bytes(body + b"end %08x\n" % zlib.crc32(body))  # a whole record, of work that last wrote long ago
        stick = self.unit.real("\\UH10")
        for folder in (stick / "RIDGE" / "out").iterdir():
            (folder / "facing.txt").unlink(missing_ok=True)
        _, log, _ = self.unit.start()
        last = self.pictures(log)[-1]
        self.assertEqual((last["have"], last["phase"]), (1, 1))
        self.assertGreaterEqual(last["age"], 30)
        self.assertIn("qt: tile texts [Arbeidet svarer ikke]", log)


class WhenAFaceIsShown(Faced):
    def test_without_face_txt_none_is_shown_and_the_start_ends_as_before(self):
        self.a_unit("ticks 2 20", face=False)
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.assertNotIn("face:", log)
        self.assertEqual(self.said(log), [])
        self.assertIn("leaving, code 0", log)

    def test_a_face_the_car_ended_before_it_had_come_up_whole_is_not_held_against_the_stick(self):
        # With a stick that stays in the car, a phone that is connected a moment after the tile was touched has the car end
        # the face before it has been up for long enough to say that it came up whole; and the stick is gone by then (in
        # the car 1.8 s before, test T-0019), so the face has nowhere on it to say anything. It says in the unit that it
        # ended in order: the name of its start's folder on the stick. Until version 0.8.3 one such face was the last one
        # with that stick, and with it the last session that could show the phone's picture.
        stick = self.a_unit("ticks 2 20")
        for touch in range(3):
            code, log, _ = self.unit.start()
            self.assertEqual(code, 0, log)
            self.assertIn("view shown", self.said(log), log)
            self.assertNotIn("no more are shown with this stick", log)
        self.assertFalse(list((stick / "RIDGE" / "out").rglob("faced.txt")))            # not one of the three came up whole
        newest = max(p.parent.name for p in (stick / "RIDGE" / "out").rglob("facing.txt"))
        self.assertEqual(self.unit.real("\\HDD3\\Qt\\0x48410002\\data\\faceleft.txt").read_text().strip(), newest)

    def test_two_faces_in_a_row_that_left_no_word_at_all_are_the_last_with_that_stick(self):
        self.a_unit("ticks 20 40", "fault", "ticks 5 20")            # something inside the car's library faults under each face
        for touch in range(2):
            code, log, _ = self.unit.start()
            self.assertEqual(code, 3, log)                           # the program ended itself: no word of the face on the stick or in the unit
            self.assertIn("view shown", self.said(log), log)         # the second is shown though the first went wrong
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.assertIn("the last two faces on this stick neither came up whole nor ended in order: no more are shown with this stick", log)
        self.assertEqual(self.said(log), [])

    def test_a_face_that_went_well_after_one_that_went_wrong_makes_that_one_count_no_more(self):
        stick = self.a_unit("qml ready", "ticks 8 30")
        out = stick / "RIDGE" / "out"
        for name, words in (("20260101-000000", ("facing.txt",)), ("20260101-000001", ("facing.txt", "faced.txt")), ("20260101-000002", ("facing.txt",))):
            (out / name).mkdir(parents=True)
            for word in words + ("ridge.log",):
                (out / name / word).write_text("x\r\n")
        code, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.assertIn("view shown", self.said(log), log)             # one went wrong before this one, not two in a row

    def test_a_face_that_came_up_whole_says_so_on_the_stick_and_may_be_shown_again(self):
        stick = self.a_unit("qml ready", "ticks 8 30")
        _, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertIn("face: up for 0 s with the QML answering", log)
        words = sorted(p.name for p in (stick / "RIDGE" / "out").rglob("fac*.txt"))
        self.assertEqual(words, ["faced.txt", "facing.txt"])
        _, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertIn("this start now shows the program's face through the car's own Qt (number 2 with this stick)", log)
        self.assertIn("view shown", self.said(log))

    def test_a_stick_that_asks_for_the_face_gets_that_and_not_the_number_on_the_tile(self):
        stick = self.a_unit("ticks 2 20")
        (stick / "RIDGE" / "show.txt").write_text("x")
        self.unit.start()                                           # the work; a face that is too short to count
        for folder in (stick / "RIDGE" / "out").iterdir():
            (folder / "facing.txt").unlink(missing_ok=True)
        _, log, _ = self.unit.start()                               # the work is done: an earlier version would now try to show a number
        self.assertNotIn("show:", log)
        self.assertIn("face: shown", log)


class TheProofOfTheGuard(Faced):
    """Before the first face with a stick, a copy of the program faults on purpose, to show that the guard holds."""

    def test_a_made_fault_in_a_copy_ends_that_copy_and_then_the_face_is_shown(self):
        stick = self.a_unit("qml ready", "ticks 2 20")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.clean(log)
        order = ["before the first face with this stick the guard is proven: a copy of this program is started that faults on purpose",
                 "stand-in: a copy of the program that faults on purpose is started",
                 "this copy was started to prove the guard: it now reads memory that is not there, on purpose",
                 "FAULT of kind c0000005",
                 "stand-in: the program ends itself with code 3",
                 "proven: the copy faulted, was told first, and ended itself with code 3; nothing else went down",
                 "this start now shows the program's face",
                 "face: shown"]
        at = 0
        for wanted in order:
            self.assertIn(wanted, log[at:], f"not there, or not in this order: {wanted}")
            at = log.index(wanted, at)
        self.assertNotIn("THE READ DID NOT FAULT", log)
        words = sorted(p.name for p in (stick / "RIDGE" / "out").rglob("prov*.txt"))
        self.assertEqual(words, ["proven.txt", "proving.txt"])
        front = sorted(dict.fromkeys(self.unit.outs))[0]
        self.assertTrue((front / "proving.txt").exists() and (front / "proven.txt").exists() and (front / "facing.txt").exists())
        # The copy that faulted did no work and left no word about work.
        proof = next(out for out in dict.fromkeys(self.unit.outs) if "prove the guard" in (out / "ridge.log").read_text(encoding="utf-8"))
        self.assertEqual(sorted(p.name for p in proof.iterdir()), ["ridge.log"])

    def test_it_comes_before_any_work_is_taken_on(self):
        self.a_unit("ticks 2 20")
        _, log, _ = self.unit.start()
        proven = log.index("proven: the copy faulted")
        self.assertLess(proven, log.index("starting a second copy of this program"))
        front = sorted(dict.fromkeys(self.unit.outs))[0]
        text = (front / "ridge.log").read_text(encoding="utf-8")
        self.assertLess(text.index("proven: the copy faulted"), text.index("starting a second copy of this program"))
        # The word that the work was taken on is written after the proof: a unit that went down with
        # the made fault has no start on its stick that took the work on and has nothing to show for it.
        self.assertLess((front / "proven.txt").stat().st_mtime_ns, (front / "handing.txt").stat().st_mtime_ns + 1)

    def test_a_proof_that_cannot_be_made_leaves_the_work_as_it_would_have_been(self):
        stick = self.a_unit("ticks 2 20")
        self.unit.line("noproof")
        _, log, _ = self.unit.start()
        self.clean(log)
        self.assertEqual([p.read_text().strip() for p in (stick / "RIDGE" / "out").rglob("ended.txt")], ["done"])
        self.assertIn("this is the second copy, started by the first to do the work", log)
        self.assertNotIn("asks nothing about other programs", log)          # a full piece of work, not a careful one

    def test_it_is_made_once_with_a_stick(self):
        self.a_unit("qml ready", "ticks 8 30")
        _, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertEqual(log.count("faults on purpose is started"), 1)
        _, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertNotIn("faults on purpose", log)
        self.assertNotIn("FAULT", log)
        self.assertIn("face: shown", log)

    def test_a_proof_that_cannot_be_made_means_no_face_now_or_later_with_that_stick(self):
        self.a_unit("ticks 2 20")
        self.unit.line("noproof")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.assertIn("the copy that was to prove the guard could not be started: the guard is not proven", log)
        self.assertIn("no face is shown", log)
        self.assertEqual(self.said(log), [])
        _, log, _ = self.unit.start()
        self.assertIn("an earlier proof of the guard on this stick did not come to its end: no face is shown with this stick", log)
        self.assertNotIn("faults on purpose", log)
        self.assertEqual(self.said(log), [])

    def test_after_a_unit_that_went_down_in_the_proof_the_next_touch_does_the_whole_work_and_nothing_else(self):
        # What the stick holds when the unit restarted at the made fault: a start's folder with its log
        # and the word that a proof began; no word that it held, and no word that the work was taken on.
        stick = self.a_unit("ticks 2 20", again=1)                         # one piece of work is all this stick allows
        (stick / "RIDGE" / "hold.txt").write_text("report\n", encoding="utf-8")
        cut = stick / "RIDGE" / "out" / "20261227-120000"
        cut.mkdir(parents=True)
        (cut / "ridge.log").write_text("     0.000  before the first face with this stick the guard is proven\r\n")
        (cut / "proving.txt").write_text("a made fault began here\r\n")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.clean(log)
        self.assertIn("an earlier proof of the guard on this stick did not come to its end: no face is shown with this stick", log)
        self.assertNotIn("faults on purpose", log)                         # no second made fault
        self.assertNotIn("FAULT", log)
        self.assertEqual(self.said(log), [])                               # nothing of the car's Qt is touched
        # The work is done whole, by a second copy as usual, with everything a full plan may do,
        # and the part for a phone session is carried out too. The start that went down is no try.
        self.assertIn("this is the second copy, started by the first to do the work", log)
        self.assertNotIn("asks nothing about other programs", log)
        self.assertNotIn("took the work on and have no piece of work to show for it", log)
        self.assertIn("job: hold started", log)
        ended = [p.read_text().strip() for p in (stick / "RIDGE" / "out").rglob("ended.txt")]
        self.assertIn("done", ended)

    def test_where_the_system_takes_no_guard_no_fault_is_made_and_no_face_is_shown(self):
        self.a_unit("ticks 2 20")
        self.unit.line("unguarded")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.assertIn("NOT GUARDED", log)
        self.assertIn("the stick asks for the face, but this program is not guarded against its own faults here: none is shown", log)
        self.assertNotIn("faults on purpose", log)
        self.assertEqual(self.said(log), [])

    def test_without_face_txt_no_fault_is_ever_made(self):
        self.a_unit("ticks 2 20", face=False)
        _, log, _ = self.unit.start()
        self.assertNotIn("faults on purpose", log)
        self.assertNotIn("FAULT", log)


class WhenSomethingIsMissing(Faced):
    """Nothing is called unless everything is there."""

    def nothing_called(self, log: str, why: str) -> None:
        self.assertIn(why, log)
        self.assertEqual(self.said(log), [], "something of the car's was called all the same")
        self.assertIn("no face was shown", log)
        self.assertIn("leaving, code 0", log)

    def test_without_the_cars_libraries(self):
        self.a_unit("ticks 2 20", qt=False)
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.nothing_called(log, "face: Qt5Core.dll is not there, or the system would not load it: nothing is tried")

    def test_without_one_of_the_five(self):
        self.a_unit("ticks 2 20")
        self.unit.line("qt-nolibrary QtVictoriaIF.dll")
        _, log, _ = self.unit.start()
        self.nothing_called(log, "face: QtVictoriaIF.dll is not there, or the system would not load it: nothing is tried")

    def test_without_one_function(self):
        self.a_unit("ticks 2 20")
        self.unit.line("qt-lacks RegisterAppDescriptions")
        _, log, _ = self.unit.start()
        self.nothing_called(log, "face: QtVictoriaIF.dll has no ?RegisterAppDescriptions@QVICIFBuiltInSystemUI@@")

    def test_without_the_qml_file(self):
        self.a_unit("ticks 2 20", qml=False)
        _, log, _ = self.unit.start()
        self.nothing_called(log, "face: there is no main.qml beside the program: nothing is tried")

    def test_without_the_five_words(self):
        self.a_unit("ticks 2 20")
        _, log, _ = self.unit.run("--stay-ms", "100", "0x00000003", "0x48410002")
        self.nothing_called(log, "face: the car did not hand this program the five words a started app is handed: nothing is tried")

    def test_the_work_is_done_all_the_same(self):
        self.a_unit("ticks 2 20", qt=False)
        _, log, out = self.unit.start()
        self.assertEqual((out / "ended.txt").read_text().strip(), "done")
        self.clean(log)

    def test_a_view_that_is_not_ready_is_said_and_the_car_is_still_answered(self):
        self.a_unit(f"will 3 {AREA}", "did")
        self.unit.line("qt-view 3")
        _, log, _ = self.unit.start()
        self.assertIn("face: the view says its state is 3 (NOT ready: Qt's messages above say why)", log)
        self.assertEqual(re.findall(r"qt: answer (will|did) (\d)", log), [("will", "1"), ("did", "0")])

    def test_a_car_that_does_not_take_the_programs_object_is_said(self):
        self.a_unit("ticks 2 20")
        self.unit.line("qt-refuses")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.assertIn("face: answered 0", log)


class WhenSomethingFaults(Faced):
    def test_a_fault_inside_the_cars_library_ends_the_face_and_leaves_the_work_alone(self):
        stick = self.a_unit("ticks 20 40", "fault", "ticks 5 20")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 3, log)                               # the program ended itself
        self.assertRegex(log, r"FAULT of kind c0000005 at [0-9A-Fa-f]+: the program ends itself here")
        self.clean(log)
        ended = [p.read_text().strip() for p in (stick / "RIDGE" / "out").rglob("ended.txt")]
        self.assertEqual(ended, ["done"])
        self.assertFalse(list((stick / "RIDGE" / "out").rglob("faced.txt")))
        code, log, _ = self.unit.start()
        self.assertNotIn("no more are shown with this stick", log)   # one face that went wrong is followed by one more (version 0.8.3)
        self.assertIn("view shown", self.said(log), log)


class WhatQtSays(Faced):
    """The made-up Qt marks every message with "[Qt]" in front, as the car's Qt does (test T-0011)."""

    def test_qts_own_messages_go_to_the_log_up_to_a_number(self):
        self.a_unit(*(["note 1 \"a warning of Qt's own\""] * 130), 'note 3 "the end of the program"')
        _, log, _ = self.unit.start()
        self.assertEqual(log.count("qt 1: [Qt]a warning of Qt's own"), 120)
        self.assertEqual(log.count("face: no more of Qt's messages are written down"), 1)
        # From version 1.0 each warning that is written down has a line after it that says where the program stood when Qt
        # said it (in test T-0023 the car's Qt complained of the page's line once in six starts, and no log said more).
        self.assertEqual(log.count("face: when Qt said that: handing the picture a line: 0; inside a word of the car's: 0; acting on a word of the "
                                   "page's: 0;"), log.count("qt 1: [Qt]a warning of Qt's own") + log.count("qt 3: "))
        self.assertIn("qt 3: [Qt]the end of the program", log)      # the worst kind is always written

    def test_only_words_after_the_programs_own_mark_are_taken_as_the_pictures(self):
        self.a_unit('note 0 "RIDGEtick"', 'note 0 "ridge:tick"', "ticks 1 10")
        _, log, _ = self.unit.start()
        self.assertIn("qt 0: [Qt]RIDGEtick", log)
        self.assertIn("qt 0: [Qt]ridge:tick", log)
        self.assertEqual(log.count("face: the QML is heard from"), 1)

    def test_the_pictures_words_are_known_behind_the_cars_marking(self):
        """What went wrong in the car (T-0011): every word came with "[Qt]" in front and none was taken."""
        stick = self.a_unit("qml ready", "will 3 8 320 748 576", "did", "qml drawn", "ticks 8 30")
        code, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.clean(log)
        self.assertIn('face: the QML is heard from: "ready"', log)
        self.assertNotIn("RIDGE:", "".join(re.findall(r"\d  (qt \d: .*?)\r?\n", log)))   # no word is written down as a message of Qt's
        self.assertRegex(log, r"face: up for \d+ s with the QML answering")
        self.assertTrue(list((stick / "RIDGE" / "out").rglob("faced.txt")))               # it came up whole, and says so

    def test_the_face_is_not_called_whole_before_the_event_loop_has_run_its_time(self):
        """In the car (T-0013) the picture's first word came while its file was loaded, the clock for the face stood at
        nought, and the face was called whole before the view was shown."""
        stick = self.a_unit(f"will 3 {AREA}", "did", "qml drawn", "ticks 3 20")
        code, log, _ = self.unit.start("--healthy-ms", "2000")
        self.assertEqual(code, 0, log)
        self.clean(log)
        self.assertIn('face: the QML is heard from: "ready"', log)
        self.assertLess(log.index('face: the QML is heard from: "ready"'), log.index("face: showing the view"))   # as in the car
        self.assertNotIn("with the QML answering", log)
        self.assertFalse(list((stick / "RIDGE" / "out").rglob("faced.txt")))

    def test_the_face_is_called_whole_once_the_event_loop_has_run_its_time(self):
        stick = self.a_unit(f"will 3 {AREA}", "did", "qml drawn", "ticks 12 50")
        code, log, _ = self.unit.start("--healthy-ms", "300")
        self.assertEqual(code, 0, log)
        self.clean(log)
        self.assertRegex(log, r"face: up for 0 s with the QML answering")
        self.assertLess(log.index("face: shown; running Qt's event loop"), log.index("with the QML answering"))
        self.assertEqual(len(list((stick / "RIDGE" / "out").rglob("faced.txt"))), 1)

    def test_a_qt_that_marks_nothing_is_understood_as_well(self):
        stick = self.a_unit("qml ready", "will 3 8 320 748 576", "did", "qml drawn", "ticks 8 30")
        self.unit.line("qt-plain")
        code, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.clean(log)
        self.assertIn('face: the QML is heard from: "ready"', log)
        self.assertNotIn("[Qt]", log)
        self.assertTrue(list((stick / "RIDGE" / "out").rglob("faced.txt")))

    def test_a_word_far_into_a_message_is_not_the_pictures(self):
        self.a_unit('note 1 "a warning that happens to say RIDGE:large in its text"', 'note 0 "x RIDGE:close"', "ticks 1 10")
        _, log, _ = self.unit.start()
        self.assertIn("qt 1: [Qt]a warning that happens to say RIDGE:large in its text", log)
        self.assertNotIn("the picture asks for the large view", log)  # the word far into a message was not acted on
        self.assertIn("face: the picture asks to leave the large view", log)   # a short marking in front is let through, whatever it is

    def test_the_pictures_words_do_not_use_up_the_lines_kept_for_qts_messages(self):
        """In the car the half-second ticks filled the 120 lines, and nothing Qt said after a minute was kept."""
        self.a_unit("ticks 300 1", 'note 1 "a late warning"')
        _, log, _ = self.unit.start()
        self.assertIn("qt 1: [Qt]a late warning", log)
        self.assertNotIn("face: no more of Qt's messages are written down", log)
        self.assertNotIn("RIDGE:tick", log)


class TheAreas(Faced):
    """Three questions to the car that are only written down: its areas for the three views of an app."""

    LINE = re.compile(r"face: the car's area for (the large tile|the page group view|the full screen), kind of app (\d): (-?\d+) (-?\d+) (-?\d+) (-?\d+)")

    def test_each_view_is_asked_about_for_each_kind_of_app_and_the_answers_are_written_down(self):
        self.a_unit("qml ready", "ticks 2 20")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.clean(log)
        told = {(view, int(kind)): tuple(int(n) for n in numbers) for view, kind, *numbers in self.LINE.findall(log)}
        self.assertEqual(len(told), 15)
        self.assertEqual(len(self.LINE.findall(log)), 15)                      # each once
        for kind in (1, 2, 3):
            self.assertEqual(told["the large tile", kind], (10 + kind, 186, 748, 592))
            self.assertEqual(told["the page group view", kind], (kind, 64, 768, 848))
            self.assertEqual(told["the full screen", kind], (5 + kind, 84, 758, 828))
        for view in ("the large tile", "the page group view", "the full screen"):
            for kind in (0, 4):                                                # no kind of app the car has: four zeros
                self.assertEqual(told[view, kind], (0, 0, 0, 0))
        # After the car has the program's object, before there is a view.
        self.assertLess(log.index("face: answered 1"), log.index("face: asking the car for its areas"))
        self.assertLess(log.index("face: the car's area for the full screen, kind of app 4"), log.index("face: creating the view"))

    def test_a_library_without_one_of_them_is_asked_nothing_about_that_view_and_the_face_comes_up(self):
        stick = self.a_unit("qml ready", "ticks 8 30")
        self.unit.line("qt-lacks RequestGetPageGroupViewWidgetAttributes")
        code, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.clean(log)
        self.assertIn("face: the car's library has no function that tells its area for the page group view", log)
        views = [view for view, *_ in self.LINE.findall(log)]
        self.assertEqual(views.count("the large tile"), 5)
        self.assertEqual(views.count("the full screen"), 5)
        self.assertEqual(views.count("the page group view"), 0)
        self.assertIn("face: shown; running Qt's event loop", log)
        self.assertEqual(len(list((stick / "RIDGE" / "out").rglob("faced.txt"))), 1)

    def test_without_the_cars_object_nothing_is_asked(self):
        self.a_unit("qml ready", "ticks 2 20")
        self.unit.line("qt-lacks RequestGetWidgetAttribute")                   # a function the face cannot do without
        _, log, _ = self.unit.start()
        self.assertNotIn("face: the car's area for", log)
        self.assertNotIn("face: asking the car for its areas", log)


class TheLogThroughAPhoneSession(Faced):
    """A phone session takes the stick away (T-0010). What the face writes meanwhile must not be lost."""

    def test_lines_written_while_the_stick_is_away_reach_it_when_it_is_back(self):
        # The log keeps the first lines of a start for every later file. Enough is written first to
        # fill that, so that what is written while the stick is away has to wait in memory.
        talk = ['note 1 "' + "a line of Qt's own that says nothing much %02d " % k + "." * 60 + '"' for k in range(70)]
        self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", *talk, "ticks 2 20",
                    "stick away", "will 1 0 0 0 0", "did", "ticks 2 20",
                    "stick back", "wait 2100", "ticks 2 20", f"will 3 {AREA}", "did", "qml drawn", "ticks 1 10")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.clean(log)
        front = sorted(dict.fromkeys(self.unit.outs))[0]
        first = (front / "ridge.log").read_text(encoding="utf-8")
        second = (front / "ridge-2.log").read_text(encoding="utf-8")
        # The first file holds what was written before the stick went, and nothing after.
        self.assertIn("face: the tile has changed from 0 to 3", first)
        self.assertNotIn("the tile will change from 3 to 1", first)
        # The second begins with how the start began, then what waited in memory, then goes on.
        self.assertIn("started by the car's interface", second)
        waited = second.index("the tile will change from 3 to 1")
        self.assertLess(second.index("(the lines above are from the start of this run; this file goes on from here)"), waited)
        self.assertLess(waited, second.index("(the lines since the last rule waited in memory while the log had no file)"))
        self.assertIn("job: the log goes on in this file", second)
        self.assertIn("face: the tile has changed from 1 to 3", second)          # written after the stick was back
        self.assertIn("face: ended", second)
        self.assertNotIn("lines are missing here", second)

    HOLD = "\\HDD3\\Qt\\0x48410002\\data\\hold"

    def test_a_stick_that_does_not_come_back_leaves_the_lines_in_the_unit(self):
        """What was lost in the car (T-0011): what the car told the face during the phone session, and how the face ended."""
        stick = self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 20",
                            "stick away", "wait 2100", "ticks 2 20", "will 7 0 0 0 0", "did")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.clean(log)
        self.assertIn("face: ended", log)                                           # the face itself went on to its end
        front = sorted(dict.fromkeys(self.unit.outs))[0]
        on_stick = (front / "ridge.log").read_text(encoding="utf-8")
        self.assertNotIn("the tile will change from 3 to 7", on_stick)
        self.assertFalse((front / "ridge-2.log").exists())
        kept = self.unit.real(self.HOLD) / (front.name + "-face") / "ridge.log"
        text = kept.read_text(encoding="utf-8")
        self.assertTrue(text.lstrip().startswith("(kept in the unit while the run's folder on the stick could not be reached"))
        self.assertIn("started by the car's interface", text)                       # then how the start began
        self.assertIn("face: the stick is away; the tile is in state 3", text)
        self.assertIn("face: the tile will change from 3 to 7", text)               # what the car said while the stick was away
        self.assertIn("face: the car ends the app: leaving the event loop", text)
        self.assertTrue(text.rstrip().endswith("leaving, code 0"))                  # and how the program ended
        self.assertNotIn("lines are missing here", text)
        # The next touch with the stick in brings it out with whatever else is held, and takes it off the unit.
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.clean(log)
        brought = list((stick / "RIDGE" / "out").rglob("held/" + front.name + "-face/ridge.log"))
        self.assertEqual(len(brought), 1, log)
        self.assertEqual(brought[0].read_text(encoding="utf-8"), text)
        self.assertFalse(kept.exists())

    def test_a_stick_that_comes_back_gets_the_lines_too(self):
        """Away and back within the face's life: the lines are in the unit while it is away, and go on to the stick."""
        self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 20",
                    "stick away", "wait 2100", "ticks 2 20", "will 1 0 0 0 0", "did",
                    "stick back", "wait 2100", "ticks 2 20", f"will 3 {AREA}", "did", "qml drawn", "ticks 1 10")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.clean(log)
        front = sorted(dict.fromkeys(self.unit.outs))[0]
        second = (front / "ridge-2.log").read_text(encoding="utf-8")
        self.assertIn("face: the tile will change from 3 to 1", second)
        self.assertRegex(second, r"face: the stick is there again after \d+ s")
        self.assertIn("face: the tile has changed from 1 to 3", second)
        kept = (self.unit.real(self.HOLD) / (front.name + "-face") / "ridge.log").read_text(encoding="utf-8")
        self.assertIn("face: the tile will change from 3 to 1", kept)
        self.assertNotIn("face: the tile has changed from 1 to 3", kept)            # nothing more goes to the unit once the stick is back

    def test_a_face_that_never_loses_the_stick_writes_nothing_in_the_unit(self):
        self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 4 20")
        code, log, _ = self.unit.start()
        self.assertEqual(code, 0, log)
        self.clean(log)
        self.assertFalse(self.unit.real(self.HOLD).exists())

    def test_while_the_stick_is_away_the_log_says_now_and_then_that_the_program_is_still_here(self):
        self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "stick away", "ticks 40 100")
        code, log, _ = self.unit.start("--away-said-ms", "1000")
        self.assertEqual(code, 0, log)
        self.clean(log)
        self.assertGreaterEqual(len(re.findall(r"face: still here, \d+ s after the stick went away; the tile is in state 3", log)), 1)


class TheLargeView(Faced):
    """The car's page group view, in which the car's own music app fills nearly the whole screen:
    offered when the stick asks for it and the picture is whole, asked for with a touch, and left
    with a touch or when the car asks."""

    UP = ("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30")   # in the large tile, and up long enough to be whole
    IN = ("qml large", "will 5 0 0 0 0", "did", "qml drawn", "ticks 2 30")   # the touch, and the car's two steps into the view

    def large_unit(self, *car: str, large: bool = True) -> Path:
        stick = self.a_unit(*self.UP, *car)
        if large:
            (stick / "RIDGE" / "large.txt").write_text("offer the large view\r\n")
        return stick

    def begin(self, healthy: str = "100") -> str:
        code, log, _ = self.unit.start("--healthy-ms", healthy)
        self.assertEqual(code, 0, log)
        self.clean(log)
        return log

    def asked(self, log: str) -> list[str]:
        return re.findall(r"qt: the page view is asked for: (\d)", log)

    def words(self, stick: Path) -> list[str]:
        return sorted(p.name for p in (stick / "RIDGE" / "out").rglob("enlarg*.txt"))

    def test_it_is_offered_once_the_picture_is_whole_in_the_large_tile_and_the_stick_asks(self):
        self.large_unit("ticks 2 30")
        log = self.begin()
        self.assertIn("the stick holds RIDGE\\large.txt: the picture may offer the large view", log)
        self.assertIn("face: the stick asks for the large view: it is offered once the picture has come up whole", log)
        whole = log.index("face: up for 0 s with the QML answering")
        before = [json.loads(line) for line in re.findall(r"qt: context ridgeData = (\{.*?\})\r?\n", log[:whole])]
        after = [json.loads(line) for line in re.findall(r"qt: context ridgeData = (\{.*?\})\r?\n", log[whole:])]
        self.assertTrue(before and after)
        self.assertEqual({p["large"] for p in before}, {0})
        self.assertEqual(after[-1]["large"], 1)
        self.assertEqual((after[-1]["state"], after[-1]["shown"]), (3, 1))
        self.assertEqual(self.asked(log), [])                                  # offering asks the car nothing

    def test_a_stick_that_does_not_ask_is_offered_nothing_and_a_touch_asks_the_car_nothing(self):
        stick = self.large_unit("qml large", "ticks 2 30", large=False)
        log = self.begin()
        self.assertEqual({p["large"] for p in self.pictures(log)}, {0})
        self.assertNotIn("large.txt", log)
        self.assertIn("face: the picture asks for the large view, which is not offered now: nothing is asked", log)
        self.assertEqual(self.asked(log), [])
        self.assertEqual(self.words(stick), [])

    def test_before_the_picture_is_whole_a_touch_asks_the_car_nothing(self):
        stick = self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "qml large", "ticks 2 20")
        (stick / "RIDGE" / "large.txt").write_text("offer the large view\r\n")
        log = self.begin(healthy="5000")
        self.assertEqual(self.asked(log), [])
        self.assertIn("which is not offered now", log)
        self.assertEqual(self.words(stick), [])

    def test_a_touch_asks_the_car_once_and_the_stick_is_told_that_a_try_began(self):
        stick = self.large_unit("qml large", "qml large", "ticks 1 10")
        log = self.begin()
        self.assertEqual(self.asked(log), ["1"])
        self.assertIn("face: asking the car for the page group view, as the car's own apps do from a button in the large tile", log)
        self.assertIn("face: the picture asks again within a moment: nothing more is asked", log)
        self.assertEqual(self.words(stick), ["enlarging.txt"])

    def test_in_the_large_view_the_picture_is_drawn_where_the_cars_own_apps_draw(self):
        self.large_unit(*self.IN)
        log = self.begin()
        seen = [(p["state"], p["shown"], p["x"], p["y"], p["w"], p["h"], p["large"]) for p in self.pictures(log)]
        self.assertIn((5, 1, 0, 64, 768, 848, 0), seen)
        self.assertEqual(seen[-1], (5, 1, 0, 64, 768, 848, 0))
        self.assertIn("face: in the page group view the picture is drawn where the car's own apps draw: (0,64) 768 x 848", log)
        # Out of the large tile the content is taken away first; into the view it is shown, and the car is answered once it is drawn.
        at = log.index("qt: the page view is asked for: 1")
        self.assertEqual(re.findall(r"qt: answer (will|did) (\d)", log[at:]), [("will", "0"), ("did", "0")])
        hidden = log.index('"shown":0,"state":3', at)
        self.assertLess(hidden, log.index("qt: answer will 0", at))
        self.assertLess(log.index('"shown":1,"state":5', at), log.index("qt: answer did 0", at))

    def test_a_touch_on_the_button_there_asks_the_car_to_leave_and_the_try_held(self):
        stick = self.large_unit(*self.IN, "wait 1600", "qml close", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 30")
        log = self.begin()
        self.assertEqual(self.asked(log), ["1", "0"])
        self.assertIn("face: asking the car to leave the page group view", log)
        self.assertIn("face: the large view held: it was shown, and left in order", log)
        self.assertEqual(self.words(stick), ["enlarged.txt", "enlarging.txt"])
        last = self.pictures(log)[-1]
        self.assertEqual((last["state"], last["shown"], last["y"], last["h"], last["large"]), (3, 1, 320, 576, 1))   # back, and offered again

    def test_a_view_that_stays_up_held(self):
        stick = self.large_unit(*self.IN, "wait 3100", "ticks 2 30")
        log = self.begin()
        self.assertIn("face: the large view held: it has been up for a while with the QML answering", log)
        self.assertEqual(self.words(stick), ["enlarged.txt", "enlarging.txt"])
        self.assertEqual(log.count("face: the large view held"), 1)

    def test_when_the_car_asks_the_app_to_leave_the_picture_is_taken_away_and_the_car_is_told(self):
        self.large_unit(*self.IN, "says 3 0 0", "ticks 1 30")
        log = self.begin()
        at = log.index("face: the car asks the app to leave the page group view (the tile is in state 5)")
        self.assertLess(log.index('"shown":0,"state":5', at), log.index("qt: the car is told that the page view is left", at))
        self.assertIn("face: told the car that the page group view is left; the car took it", log)
        self.assertEqual(self.asked(log), ["1"])                               # leaving this way asks the car for nothing

    def test_leaving_is_asked_only_from_the_large_view(self):
        self.large_unit("qml close", "ticks 1 10")
        log = self.begin()
        self.assertEqual(self.asked(log), [])
        self.assertIn("face: the picture asks to leave the large view, and the tile is in state 3: nothing is asked", log)

    def test_two_tries_in_a_row_that_did_not_hold_are_the_last_with_that_stick(self):
        stick = self.large_unit("qml large", "ticks 1 10")                     # asked, and the car never moves the tile
        log = self.begin()
        self.assertEqual(self.asked(log), ["1"])
        self.assertEqual(self.words(stick), ["enlarging.txt"])
        log = self.begin()                                                     # one try that did not hold is followed by one more (version 0.8.3)
        self.assertEqual(self.asked(log), ["1"])
        self.assertEqual(self.words(stick), ["enlarging.txt", "enlarging.txt"])
        log = self.begin()
        self.assertIn("the stick holds RIDGE\\large.txt, and the last two tries of the large view on this stick did not hold: it is not offered", log)
        self.assertEqual({p["large"] for p in self.pictures(log)}, {0})
        self.assertEqual(self.asked(log), [])
        self.assertIn("view shown", self.said(log))                            # the face itself is shown as before

    def test_a_try_that_held_may_be_made_again(self):
        stick = self.large_unit(*self.IN, "wait 1600", "qml close", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 30")
        self.begin()
        log = self.begin()
        self.assertIn("the stick holds RIDGE\\large.txt: the picture may offer the large view", log)
        self.assertEqual(self.asked(log), ["1", "0"])
        self.assertEqual(len(self.words(stick)), 4)

    def test_a_car_library_without_the_calls_offers_nothing_and_the_face_comes_up(self):
        stick = self.large_unit("qml large", "ticks 2 30")
        self.unit.line("qt-lacks RequestPageGroupView")
        log = self.begin()
        self.assertIn("face: the stick asks for the large view, and the car's library lacks a call for it: it is not offered", log)
        self.assertEqual({p["large"] for p in self.pictures(log)}, {0})
        self.assertEqual(self.asked(log), [])
        self.assertEqual(len(list((stick / "RIDGE" / "out").rglob("faced.txt"))), 1)

    def test_a_car_that_does_not_take_the_request_is_written_down(self):
        self.large_unit("qml large", "ticks 1 10")
        self.unit.line("qt-refuses-pages")
        log = self.begin()
        at = log.index("face: asking the car for the page group view")
        self.assertIn("face: the car did not take it", log[at:])



class DuringAPhoneSession(Faced):
    """A start by the car while a phone session has taken the stick away (version 0.7.0). Until then such a start
    did nothing at all. Now it shows the face if, and only if, a working copy of the program lives through the
    session and its record says so: the working copy looked at the stick while the stick was there. What the face
    writes goes into a folder of its own in the hold. In its large view a part of the picture can be left undrawn
    after a while, and it leaves a word for the work about where it stands."""

    DATA = "\\HDD3\\Qt\\0x48410002\\data"
    UP = TheLargeView.UP
    IN = TheLargeView.IN

    def session_unit(self, *car: str, session: int = 7, phase: int = 4, age_ms: int = 0, record: bool = True) -> None:
        """A unit with no stick, the car's libraries, and the record a working copy would have left this moment."""
        for name in QML:
            shutil.copyfile(support.STANDIN.parent / name, self.unit.real(self.unit.APP) / name)
        self.unit.line("qt")
        for line in car:
            self.unit.line("car " + line)
        if record:
            ticks = (ctypes.windll.kernel32.GetTickCount() - age_ms) & 0xFFFFFFFF
            lines = ["ridge status 1", f"phase {phase}", "files 5", "failed 0", "kilobytes 100", "seconds 90", "wait 0", "held 3",
                     f"session {session}", f"ticks {ticks}", "current x.bin"]
            body = ("\n".join(lines) + "\n").encode()
            self.unit.file(self.DATA + "\\status.txt", body + b"end %08x\n" % zlib.crc32(body))

    def working(self) -> None:
        """The mark of a working copy, held for as long as the test runs: the made-up unit's own name for it (tests/standin.c)."""
        make = ctypes.windll.kernel32.CreateEventW
        make.restype = ctypes.c_void_p
        make.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_wchar_p]
        handle = make(None, 0, 0, "RidgeLauncherWorking-%08x" % zlib.crc32(str(self.unit.folder).encode("utf-16-le")))
        self.assertTrue(handle)
        close = ctypes.windll.kernel32.CloseHandle
        close.argtypes = [ctypes.c_void_p]
        self.addCleanup(close, handle)

    def begin(self, *more: str) -> str:
        code, log, _ = self.unit.start("--healthy-ms", "100", "--hole-ms", "300", *more)
        self.assertEqual(code, 0, log)
        self.clean(log)
        return log

    def held(self) -> dict[str, Path]:
        hold = self.unit.real(self.DATA + "\\hold")
        return {p.name: p for p in hold.rglob("*") if p.is_file()} if hold.exists() else {}

    def front(self) -> dict[str, int] | None:
        path = self.unit.real(self.DATA + "\\front.txt")
        if not path.exists():
            return None
        whole = path.read_bytes()
        self.assertEqual(whole[-13:].decode(), "end %08x\n" % zlib.crc32(whole[:-13]))
        self.assertTrue(whole.startswith(b"ridge front 1\n"))
        return {k: int(v) for k, v in (line.split(" ") for line in whole[:-13].decode().splitlines()[1:])}

    def test_a_start_without_the_stick_shows_the_face_while_a_working_copy_lives_through_a_session(self):
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30")
        self.working()
        log = self.begin()
        self.assertIn("started by the car's interface while no stick can be reached", log)
        self.assertIn("qt: view shown", log)
        self.assertIn("face: up for 0 s with the QML answering", log)
        last = self.pictures(log)[-1]
        self.assertEqual((last["shown"], last["state"], last["have"], last["phase"], last["stick"]), (1, 3, 1, 4, 0))
        self.assertIn("qt: tile texts [Ta ut telefonkabelen]", log)
        # What it writes is in a folder of its own in the hold, and nowhere else: its log, that a face began, and that it came up whole.
        held = self.held()
        self.assertEqual(sorted(held), ["faced.txt", "faceleft.txt", "facing.txt", "ridge.log", "sessionstart.txt"])
        self.assertEqual(len({p.parent for p in held.values()}), 1)
        self.assertIn("face: ended", held["ridge.log"].read_text(encoding="utf-8"))
        # The word that the face came to its end by itself is written when Qt's event loop has ended, before anything is taken down.
        text = held["ridge.log"].read_text(encoding="utf-8")
        self.assertLess(text.index("face: the event loop ended"), text.index("face: ended"))

    def test_without_what_allows_it_such_a_start_does_nothing_and_writes_nothing(self):
        """Beside a working copy that does a stick's work. (With no working copy at all, a start that finds no stick is at
        home from version 0.10: the test after this one.)"""
        cases = {"no record of the work": dict(record=False), "a record that allows nothing": dict(session=0),
                 "a record that allows the large view and not the face": dict(session=6)}
        for what, how in cases.items():
            with self.subTest(what=what):
                self.setUp()
                self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30", **how)
                self.working()
                before = support.tree_state(self.unit.root)
                code, log, _ = self.unit.start("--healthy-ms", "100")
                self.assertEqual(code, 0, log)
                self.assertNotIn("qt:", log)                           # nothing of the car's libraries was asked for
                self.assertNotIn("the program is at home", log)        # a stick's working copy lives: its work is not this start's to take over
                self.assertEqual(support.tree_state(self.unit.root), before)
                self.unit.close()

    def test_with_no_working_copy_at_all_such_a_start_is_at_home(self):
        """From version 0.10. A start that finds no stick and no working copy cannot tell a stick that a phone session has taken
        away from no stick at all, and does what a program without a stick does (tests/test_standin_home.py), whatever a
        record of older work says."""
        for what, how in {"no record": dict(record=False), "a record that allowed a face": dict(phase=2)}.items():
            with self.subTest(what=what):
                self.setUp()
                self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30", **how)
                code, log, _ = self.unit.start("--healthy-ms", "100")
                self.assertEqual(code, 0, log)
                self.assertIn("with no stick in the car: the program is at home", log)
                self.assertNotIn("VIOLATION", log)
                self.unit.close()

    def folders(self) -> list[Path]:
        hold = self.unit.real(self.DATA + "\\hold")
        return sorted(p for p in hold.iterdir() if p.is_dir()) if hold.exists() else []

    def test_a_start_the_record_allows_a_face_and_that_shows_none_says_why_in_a_folder_of_its_own(self):
        # A visit has to be able to tell "the car did not start the app" from "the program said no".
        cases = {"work that waits for the phone": (dict(phase=2), "the working copy is not in its part for a phone session"),
                 "work that is done": (dict(phase=6), "the working copy is not in its part for a phone session"),
                 "work that reads for the stick": (dict(phase=1), "the working copy is not in its part for a phone session"),
                 "a record of work that is gone": (dict(age_ms=31000), "the working copy's record is old: that work is taken to be gone")}
        for what, (how, why) in cases.items():
            with self.subTest(what=what):
                self.setUp()
                self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30", **how)
                self.working()
                code, log, _ = self.unit.start("--healthy-ms", "100")
                self.assertEqual(code, 0, log)
                self.assertNotIn("qt:", log)                           # nothing of the car's libraries was asked for
                held = self.held()
                self.assertEqual(sorted(held), ["ridge.log", "sessionstart.txt"])
                self.assertIn("its record allows a face, but none is shown: " + why, held["ridge.log"].read_text(encoding="utf-8"))
                self.assertIsNone(self.front())
                self.unit.close()

    def test_two_faces_in_a_row_that_took_the_program_down_during_a_session_are_the_last_of_that_session(self):
        # Until version 0.8.2 one such face was the last of its session. In a drive of hours the driver comes back to the program
        # tens of times, and one face cut short by the car is not a face that is broken: it takes two in a row.
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "fault")       # something inside the car's library faults
        self.working()
        code, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertIn("qt: view shown", log)
        self.assertIn("FAULT of kind", log)
        self.assertEqual(sorted(self.held()), ["facing.txt", "ridge.log", "sessionstart.txt"])   # it began, and neither came up whole nor came to its end
        time.sleep(1.1)                                              # the folders are named by the second
        code, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertIn("qt: view shown", log)                         # one more is shown, and goes the same way
        self.assertIn("FAULT of kind", log)
        time.sleep(1.1)
        code, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertNotIn("qt:", log)
        # The start that showed none says why, in a folder of its own, and leaves no word that a face began.
        first, second, third = self.folders()
        self.assertEqual(sorted(p.name for p in third.iterdir()), ["ridge.log", "sessionstart.txt"])
        self.assertIn("none is shown: the last two faces of this session began, and neither came up whole nor came to its end by itself",
                      (third / "ridge.log").read_text(encoding="utf-8"))

    def test_a_face_that_went_well_after_one_that_did_not_makes_that_one_count_no_more(self):
        # Two faces of the session that began and neither came up whole nor ended, with one between them that came up whole:
        # no two in a row, and the next face is shown.
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30")
        for n, names in enumerate((("sessionstart.txt", "facing.txt"), ("sessionstart.txt", "facing.txt", "faced.txt"), ("sessionstart.txt", "facing.txt"))):
            for name in names:
                self.unit.file(self.DATA + "\\hold\\20260101-00000%d\\%s" % (n, name), b"x\r\n")
        self.working()
        log = self.begin()
        self.assertIn("qt: view shown", log)

    def test_two_faces_in_a_row_that_did_not_come_up_count_though_one_went_well_before_them(self):
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30")
        for n, names in enumerate((("sessionstart.txt", "facing.txt", "faced.txt"), ("sessionstart.txt", "facing.txt"), ("sessionstart.txt", "facing.txt"))):
            for name in names:
                self.unit.file(self.DATA + "\\hold\\20260101-00000%d\\%s" % (n, name), b"x\r\n")
        self.working()
        code, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.assertNotIn("qt:", log)
        newest = max(self.folders())
        self.assertIn("none is shown: the last two faces of this session began", (newest / "ridge.log").read_text(encoding="utf-8"))

    def test_a_face_that_could_not_be_shown_at_all_is_tried_once_more_and_then_no_more_in_that_session(self):
        # The picture's files are not there: no face comes of it. Such a start leaves the word that a face began and
        # no word that it ended; after two of them in a row the next one does not try the same again. Each stays a while
        # before it leaves.
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30")
        for name in QML:
            (self.unit.real(self.unit.APP) / name).unlink()
        self.working()
        began = time.time()
        code, log, _ = self.unit.start("--healthy-ms", "100", "--stay-ms", "1500")
        self.assertEqual(code, 0, log)
        self.assertGreaterEqual(time.time() - began, 1.4)
        self.assertNotIn("qt: view shown", log)
        self.assertEqual(sorted(self.held()), ["facing.txt", "ridge.log", "sessionstart.txt"])
        code, log, _ = self.unit.start("--healthy-ms", "100", "--stay-ms", "1500")
        self.assertNotIn("qt: view shown", log)                      # tried once more, and no face came of it either
        self.assertEqual(len([p for p in self.unit.real(self.DATA + "\\hold").rglob("facing.txt")]), 2)
        code, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertNotIn("qt:", log)
        self.assertIn("none is shown: the last two faces of this session began", (max(self.folders()) / "ridge.log").read_text(encoding="utf-8"))

    def test_no_more_than_two_hundred_starts_of_one_session_leave_a_folder_in_the_hold(self):
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30")
        for n in range(200):
            self.unit.file(self.DATA + "\\hold\\20260101-00%04d\\sessionstart.txt" % n, b"a start by the car while no stick could be reached\r\n")
        self.working()
        before = support.tree_state(self.unit.root)
        code, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.assertNotIn("qt:", log)
        self.assertEqual(support.tree_state(self.unit.root), before)

    def test_a_session_with_more_starts_than_a_visit_has_still_gets_its_face(self):
        # Until version 0.8.2 the thirteenth start of a session showed nothing: enough for a visit, too few for a drive of some
        # hours, where each coming back to the program from another app is a start.
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30")
        for n in range(40):
            self.unit.file(self.DATA + "\\hold\\20260101-00%04d\\sessionstart.txt" % n, b"a start by the car while no stick could be reached\r\n")
        self.working()
        log = self.begin()
        self.assertIn("qt: view shown", log)
        self.assertIn("(start 41 of this session)", self.held()["ridge.log"].read_text(encoding="utf-8"))   # the one log: this start's

    def test_the_record_of_the_work_is_looked_at_again_when_it_cannot_be_opened_at_the_first_look(self):
        # The working copy writes its record anew, whole, every few seconds: a start that looks at that moment finds it busy.
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30")
        self.unit.line("busy status.txt 3")
        self.working()
        log = self.begin()
        self.assertEqual(log.count("status.txt cannot be opened this moment"), 3)
        self.assertIn("qt: view shown", log)

    def test_a_record_of_the_work_that_cannot_be_read_for_a_moment_does_not_make_the_tile_say_there_is_nothing_to_do(self):
        # The start's own look at the record and the picture's first two go through; the two after them find the file busy.
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 40 50")
        self.unit.line("busy status.txt 2 3")
        self.working()
        log = self.begin()
        self.assertEqual(log.count("status.txt cannot be opened this moment"), 2)
        pictures = self.pictures(log)
        self.assertEqual(pictures[0]["have"], 0)                        # what the picture is handed before the record has been looked at
        self.assertEqual({p["have"] for p in pictures[1:]}, {1})
        self.assertGreater(len(pictures), 3)
        self.assertNotIn("qt: tile texts [Klar]", log)

    def test_the_word_for_the_work_is_written_again_when_the_file_is_busy(self):
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30")
        self.unit.line("busy front.txt 3")
        self.working()
        log = self.begin()
        self.assertEqual(log.count("front.txt cannot be opened this moment"), 3)
        self.assertEqual(self.front()["state"], 3)
        self.assertNotIn("could not be written for the work", log)

    def test_a_face_the_car_ended_before_it_was_whole_may_be_shown_again(self):
        # The car ends an app's face as it sees fit: 2.4 s after the phone picture came up, in test T-0015. That is no face
        # that went wrong, and the next touch shows one again.
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 20", "will 7 0 0 0 0", "did")
        self.working()
        log = self.begin("--healthy-ms", "60000")
        self.assertIn("face: the car ends the app: leaving the event loop", log)
        self.assertEqual(sorted(self.held()), ["faceleft.txt", "facing.txt", "ridge.log", "sessionstart.txt"])
        log = self.begin("--healthy-ms", "60000")
        self.assertIn("qt: view shown", log)

    def test_a_face_that_came_up_whole_may_be_shown_again_in_the_same_session(self):
        self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30")
        self.working()
        self.begin()
        log = self.begin()
        self.assertIn("qt: view shown", log)
        self.assertEqual(len({p.parent for p in self.unit.real(self.DATA + "\\hold").rglob("ridge.log")}), 2)

    def test_in_the_large_view_a_part_is_left_undrawn_after_a_while_and_drawn_again_when_the_view_is_left(self):
        self.session_unit(*self.UP, *self.IN, "wait 3100", "ticks 3 30", "qml close", f"will 3 {AREA}", "did", "qml drawn", "ticks 2 30")
        self.working()
        log = self.begin()
        self.assertIn("the picture may offer the large view, and a part of that view is left undrawn once it has been up for a while", log)
        seen = [(p["state"], p["shown"], p["hole"]) for p in self.pictures(log)]
        self.assertIn((5, 1, 0), seen)
        self.assertIn((5, 1, 1), seen)
        self.assertEqual(seen[-1], (3, 1, 0))
        self.assertLess(seen.index((5, 1, 0)), seen.index((5, 1, 1)))
        # The picture is told before the view's colour is changed, and the colour is black again when the view is left.
        colours = re.findall(r"qt: view colour (\d+)", log)
        self.assertEqual(colours, ["2", "19", "2"])
        self.assertLess(log.index('"hole":1'), log.index("qt: view colour 19"))
        self.assertLess(log.index("face: the large view held"), log.index("qt: view colour 19"))
        self.assertIn("face: the large view has been up for 3 s: a part of it is left undrawn from now on", log)
        self.assertIn("face: the view's own colour is black again, and the picture is drawn whole", log)
        self.assertEqual(sorted(self.held()), ["enlarged.txt", "enlarging.txt", "faced.txt", "faceleft.txt", "facing.txt", "holed.txt", "holing.txt",
                                               "ridge.log", "sessionstart.txt"])
        # The word that a part is about to be left undrawn is written before the first step of it, and the colour is
        # black again before the picture is taken away on the way out of the large view.
        self.assertLess(log.index("qt: view colour 19"), log.index("face: the part left undrawn held: it was there, and went in order"))
        self.assertLess(log.rindex("qt: view colour 2"), log.index('"shown":0', log.index("qt: view colour 19")))

    def test_the_view_is_black_again_when_the_car_ends_the_app_or_asks_it_to_leave_while_a_part_is_left_undrawn(self):
        # Not only the driver's own "Lukk" takes the program out of its large view: the car may end the app there, or ask
        # it to leave. On each way the view's own colour is black again before the picture is taken away.
        for what, car in (("the car ends the app", ("will 7 0 0 0 0", "did")), ("the car asks the app to leave", ("says 3 0 0", "ticks 1 30"))):
            with self.subTest(what=what):
                self.setUp()
                self.session_unit(*self.UP, *self.IN, "wait 3100", "ticks 3 30", *car)
                self.working()
                log = self.begin()
                self.assertEqual(re.findall(r"qt: view colour (\d+)", log), ["2", "19", "2"])
                made = log.index("qt: view colour 19")
                self.assertLess(log.index("qt: view colour 2", made), log.index('"shown":0', made))
                self.assertIn("face: the part left undrawn held: it was there, and went in order", log)
                self.assertIn("holed.txt", self.held())
                self.unit.close()

    def test_a_face_is_shown_in_both_parts_of_the_work_that_belong_to_a_session(self):
        for phase in (3, 4):                                           # between the plan's "away" and "stick" lines, and in the "stick" line
            with self.subTest(phase=phase):
                self.setUp()
                self.session_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30", phase=phase)
                self.working()
                log = self.begin()
                self.assertIn("qt: view shown", log)
                self.assertEqual(self.pictures(log)[-1]["phase"], phase)
                self.unit.close()

    def test_a_part_left_undrawn_that_stays_a_while_is_said_to_have_held_while_it_is_there(self):
        self.session_unit(*self.UP, *self.IN, "wait 3100", "ticks 120 30")
        self.working()
        log = self.begin()
        self.assertIn("face: the part left undrawn held: it has been there for a while with the QML answering", log)
        self.assertIn("holed.txt", self.held())
        # "A while" is three seconds from the moment the part was first left undrawn, and not that moment itself.
        at = {what: float(re.search(r"^\s*(\d+\.\d+)\s+" + re.escape(what), log, re.M).group(1))
              for what in ("face: the large view has been up for 3 s", "face: the part left undrawn held")}
        self.assertGreaterEqual(at["face: the part left undrawn held"] - at["face: the large view has been up for 3 s"], 2.9)

    def test_a_part_left_undrawn_that_took_the_program_down_is_not_left_undrawn_again_in_that_session(self):
        # The first face comes to its large view, leaves a part undrawn, and something faults: the word that it began is
        # there and the word that it held is not. A face that faulted is the last of its session; so the folder is given
        # the words of a face that ended in order, as when the fault came in another program and the car ended the app.
        self.session_unit(*self.UP, *self.IN, "wait 3100", "ticks 3 30")
        self.working()
        at = self.DATA + "\\hold\\20260101-000000\\"
        for name in ("sessionstart.txt", "facing.txt", "faced.txt", "faceleft.txt", "enlarging.txt", "enlarged.txt", "holing.txt"):
            self.unit.file(at + name, b"x\r\n")
        log = self.begin()
        self.assertIn("the picture may offer the large view; an earlier try of the part left undrawn did not hold, and none is left undrawn", log)
        self.assertEqual(re.findall(r"qt: view colour (\d+)", log), ["2"])
        self.assertEqual({p["hole"] for p in self.pictures(log)}, {0})
        self.assertIn((5, 1), [(p["state"], p["shown"]) for p in self.pictures(log)])

    def earlier_faces(self, *held: bool | None) -> None:
        """Folders of earlier faces of the session, each of which came up whole and ended in order; for each: its try of the
        large view held (True), did not hold (False), or it made none (None)."""
        for n, how in enumerate(held):
            at = self.DATA + "\\hold\\20260101-00000%d\\" % n
            for name in ("sessionstart.txt", "facing.txt", "faced.txt", "faceleft.txt") + (() if how is None else ("enlarging.txt",)) + (("enlarged.txt",) if how else ()):
                self.unit.file(at + name, b"x\r\n")

    def test_a_large_view_that_did_not_hold_twice_in_a_row_is_not_offered_again_in_that_session(self):
        self.session_unit(*self.UP, "qml large", "ticks 2 30")
        self.working()
        self.earlier_faces(True, False, None, False)                 # a face that tried no large view lies between: it changes nothing
        log = self.begin()
        self.assertIn("the last two tries of the large view in this session did not hold: it is not offered", log)
        self.assertEqual({p["large"] for p in self.pictures(log)}, {0})
        self.assertIn("face: the picture asks for the large view, which is not offered now: nothing is asked", log)

    def test_one_large_view_that_did_not_hold_does_not_take_the_large_view_from_the_session(self):
        # Until version 0.8.2 it did: one press the car did not take, or one view the car took away again at once, and the
        # driver had no large view for the rest of the drive.
        self.session_unit(*self.UP, "qml large", "ticks 2 30")
        self.working()
        self.earlier_faces(False)
        log = self.begin()
        self.assertNotIn("it is not offered", log)
        self.assertIn(1, {p["large"] for p in self.pictures(log)})
        self.assertNotIn("which is not offered now", log)

    def test_a_large_view_that_held_after_one_that_did_not_makes_that_one_count_no_more(self):
        self.session_unit(*self.UP, "qml large", "ticks 2 30")
        self.working()
        self.earlier_faces(False, True, False)
        log = self.begin()
        self.assertNotIn("it is not offered", log)
        self.assertIn(1, {p["large"] for p in self.pictures(log)})

    def test_the_hole_is_not_made_before_the_large_view_has_held(self):
        self.session_unit(*self.UP, *self.IN, "wait 500", "ticks 3 30")       # longer than --hole-ms, shorter than a view that has held
        self.working()
        log = self.begin()
        self.assertEqual(re.findall(r"qt: view colour (\d+)", log), ["2"])
        self.assertEqual({p["hole"] for p in self.pictures(log)}, {0})

    def test_without_the_sticks_word_for_it_no_part_is_left_undrawn(self):
        self.session_unit(*self.UP, *self.IN, "wait 3100", "ticks 3 30", session=3)
        self.working()
        log = self.begin()
        self.assertEqual(re.findall(r"qt: view colour (\d+)", log), ["2"])
        self.assertEqual({p["hole"] for p in self.pictures(log)}, {0})
        self.assertIn((5, 1), [(p["state"], p["shown"]) for p in self.pictures(log)])

    def test_without_the_sticks_word_for_it_the_large_view_is_not_offered(self):
        self.session_unit(*self.UP, "qml large", "ticks 2 30", session=1)
        self.working()
        log = self.begin()
        self.assertEqual({p["large"] for p in self.pictures(log)}, {0})
        self.assertIn("face: the picture asks for the large view, which is not offered now: nothing is asked", log)

    def test_the_face_leaves_a_word_for_the_work_about_where_it_stands(self):
        self.session_unit(*self.UP, *self.IN, "wait 3100", "ticks 3 30")
        self.working()
        self.begin()
        word = self.front()
        self.assertEqual((word["state"], word["hole"]), (5, 1))         # the last thing it said: in its large view, with the hole
        first = word["count"]
        self.begin()                                                    # the car starts the app once more, and the same happens
        again = self.front()
        self.assertNotEqual(again["count"], first)                      # a later face never repeats the word an earlier one wrote last

    # ---- the working copy's side: what it says in its record ----

    def test_the_work_says_in_its_record_what_a_start_without_the_stick_may_do(self):
        # The working copy looks at the stick while it waits for the phone: the stick asks for the face, the guard is
        # proven on it, and the face of this visit has come up whole on it. Then it says so, and what else the stick asks for.
        for files, said in (((), "may show the face"), (("large.txt",), "may show the face, offer the large view"),
                            (("large.txt", "hole.txt"), "may show the face, offer the large view, and leave a part of that view undrawn"),
                            (("hole.txt",), "may show the face"),
                            # A part left undrawn that began on this stick and did not hold is not asked for again.
                            (("large.txt", "hole.txt", "out/20260101-000000/holing.txt"), "may show the face, offer the large view"),
                            (("large.txt", "hole.txt", "out/20260101-000000/holing.txt", "out/20260101-000000/holed.txt"),
                             "may show the face, offer the large view, and leave a part of that view undrawn")):
            with self.subTest(stick=files):
                self.setUp()
                stick = self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 60 30", hold="away 2\nreport\n", again=1)
                for name in files:
                    (stick / "RIDGE" / name).parent.mkdir(parents=True, exist_ok=True)
                    (stick / "RIDGE" / name).write_text("asked for\r\n")
                code, log, _ = self.unit.start(*FAST, "--healthy-ms", "100")
                self.assertEqual(code, 0, log)
                self.clean(log)
                lines = re.findall(r"while this work lives through a phone session, a start by the car that finds no stick (.*?)\r?\n", log)
                self.assertEqual(lines, [said])
                # And when the part for the session is over, nothing is allowed any more: the last record says so.
                self.assertLess(log.index("that finds no stick may show the face"), log.index("a start by the car that finds no stick does nothing again"))
                record = self.unit.real(self.DATA + "\\status.txt").read_bytes()
                self.assertIn(b"\nsession 0\n", record)
                self.unit.close()

    def test_what_the_work_allowed_is_taken_back_when_a_later_look_at_the_stick_says_less(self):
        # While the work waits for the phone, a word comes onto the stick that says less than before (here: by a hand, the
        # word of a second try of the large view that began and did not hold, so that two in a row stand there). The work
        # looks at the stick at every look it makes for it, and its record allows the face alone from then on. (As first
        # written, what was allowed once stayed allowed, and the look was made by the thread that watches over the work.)
        stick = self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 100 30", hold="away 8\nreport\n", again=1)
        (stick / "RIDGE" / "large.txt").write_text("asked for\r\n")
        out = stick / "RIDGE" / "out"
        (out / "20260101-000000").mkdir(parents=True)
        (out / "20260101-000000" / "enlarging.txt").write_text("x\r\n")          # one earlier try that did not hold: not enough

        def second_try():
            # The hand waits until the work's record allows the large view (the word 3: the face and the large view),
            # however long this PC takes to get there, and writes the second try then.
            record = self.unit.real(self.DATA + "\\status.txt")
            until = time.time() + 60
            while time.time() < until:
                try:
                    if b"\nsession 3\n" in record.read_bytes():
                        break
                except OSError:
                    pass
                time.sleep(0.05)
            (out / "20260101-000001").mkdir(parents=True)
            (out / "20260101-000001" / "enlarging.txt").write_text("x\r\n")

        hand = threading.Thread(target=second_try)
        hand.start()
        code, log, _ = self.unit.start(*FAST, "--healthy-ms", "100")
        hand.join()
        self.assertEqual(code, 0, log)
        self.clean(log)
        lines = re.findall(r"while this work lives through a phone session, a start by the car that finds no stick (.*?)\r?\n", log)
        self.assertEqual(lines, ["may show the face, offer the large view", "may show the face"])
        self.assertIn("a start by the car that finds no stick does nothing again", log)

    def test_one_try_of_the_large_view_that_the_car_did_not_give_does_not_take_it_from_the_session(self):
        # Until version 0.8.3 it did: the driver asked the first face for the large view while the work waited for the phone,
        # the car did not give it, and the session's faces offered none. One try is not two in a row.
        stick = self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30", "wait 2500", "qml large", "ticks 100 30",
                            hold="away 8\nreport\n", again=1)       # "away" counts the clock's own seconds
        (stick / "RIDGE" / "large.txt").write_text("asked for\r\n")
        code, log, _ = self.unit.start(*FAST, "--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.clean(log)
        self.assertEqual(len(list((stick / "RIDGE" / "out").rglob("enlarging.txt"))), 1)
        self.assertFalse(list((stick / "RIDGE" / "out").rglob("enlarged.txt")))
        lines = re.findall(r"while this work lives through a phone session, a start by the car that finds no stick (.*?)\r?\n", log)
        self.assertEqual(lines, ["may show the face, offer the large view"])

    def test_the_work_allows_the_face_though_the_face_of_this_start_has_not_yet_come_up_whole(self):
        # A phone that is connected a moment after the tile was touched: the face of this start has not been up for long
        # enough to say that it came up whole when the work looks at the stick for the last time. Until version 0.8.3 the
        # work then allowed nothing, and that session had no face and no picture of the phone. The newest face on the stick
        # is not held against the session while it has no word: it may be the one that is up.
        self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 60 30", hold="away 2\nreport\n", again=1)
        code, log, _ = self.unit.start(*FAST, "--healthy-ms", "60000")
        self.assertEqual(code, 0, log)
        lines = re.findall(r"while this work lives through a phone session, a start by the car that finds no stick (.*?)\r?\n", log)
        self.assertEqual(lines, ["may show the face"])

    def test_the_work_allows_nothing_when_the_two_faces_before_this_one_went_wrong(self):
        stick = self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 60 30", hold="away 2\nreport\n", again=1)
        out = stick / "RIDGE" / "out"
        for name in ("20260101-000000", "20260101-000001"):
            (out / name).mkdir(parents=True)
            for word in ("facing.txt", "ridge.log"):
                (out / name / word).write_text("x\r\n")
        (out / "20260101-000002").mkdir(parents=True)
        for word in ("proving.txt", "proven.txt", "ridge.log"):                    # the guard is proven on this stick
            (out / "20260101-000002" / word).write_text("x\r\n")
        code, log, _ = self.unit.start(*FAST, "--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.assertIn("the last two faces on this stick neither came up whole nor ended in order: no more are shown with this stick", log)
        self.assertNotIn("a start by the car that finds no stick", log)
        self.assertIn(b"\nsession 0\n", self.unit.real(self.DATA + "\\status.txt").read_bytes())

    # ---- the work's last word goes by what is still on record ----

    PHONE = 0x0D000001
    CHANGE = "change DiPO.exe find 748,480,134,86,8,60 places 1-4 put 748,480,135,87,8,60"

    def changing_unit(self, *more: str) -> None:
        stick = self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 120 50", hold=self.CHANGE + "\nrestore\nreport\n", again=1)
        (stick / "RIDGE" / "write.txt").write_text("changes in memory are asked for\r\n")
        self.unit.program(self.PHONE, "DiPO.exe", readable=[(0x11000, 0x30000), (0x40000, 0x44000)], extent=0x20000)
        self.unit.library(self.PHONE, "lib.dll", 0x40100000, 0x4000)
        self.unit.alloc(self.PHONE, 0x40000, 0x46000)
        self.unit.plant(self.PHONE, 0x40100, 748, 480, 134, 86, 8, 60)
        self.unit.expects_writes(self.PHONE, 0x40108, 0x40110)
        for line in more:
            self.unit.line(line)

    def test_work_that_put_everything_back_says_that_it_is_done(self):
        self.changing_unit()
        code, log, _ = self.unit.start(*FAST, "--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.clean(log)
        self.assertIn("change: 2 words put back; 0 could not be and are still on record", log)
        self.assertNotIn("still on record as changed by this program", log)
        self.assertIn(b"\nphase 6\n", self.unit.real(self.DATA + "\\status.txt").read_bytes())
        self.assertIn("qt: tile texts [Ferdig]", log)

    def test_work_that_left_a_word_changed_says_that_it_failed_and_not_that_it_is_done(self):
        # The word takes its first write, the change, and refuses the way back. Until version 0.7.0 the picture said "Ferdig" all the same.
        self.changing_unit(f"nowrite-at {self.PHONE:x} 40108 5 99 1")
        code, log, _ = self.unit.start(*FAST, "--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.assertIn("1 words or planes are still on record as changed by this program: the work's last word is that it failed", log)
        self.assertIn(b"\nphase 7\n", self.unit.real(self.DATA + "\\status.txt").read_bytes())
        self.assertNotIn("qt: tile texts [Ferdig]", log)

    def test_a_face_shown_with_the_stick_in_leaves_no_such_word(self):
        self.a_unit("qml ready", f"will 3 {AREA}", "did", "qml drawn", "ticks 6 30")
        code, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertIn("qt: view shown", log)
        self.assertIsNone(self.front())


class TheNames(unittest.TestCase):
    """The names the program asks the car's libraries for."""

    SOURCE = (HERE.parent / "src" / "face.c").read_text(encoding="utf-8")
    WANTED = re.findall(r'\[F_[A-Z_]+\] = \{(L_[A-Z]+), "([^"]+)"\}', SOURCE)
    FILES = {"L_CORE": "Qt5Core.dll", "L_GUI": "Qt5Gui.dll", "L_QML": "Qt5Qml.dll", "L_QUICK": "Qt5Quick.dll", "L_CAR": "QtVictoriaIF.dll"}
    #: The three the face can do without: the car's areas for the views of an app.
    AREAS = re.findall(r'"(\?RequestGet\w+WidgetAttributes@QVICIFBuiltInSystemUI@@[^"]+)"',
                       SOURCE[SOURCE.index("area_wanted[AREA_KINDS] = {"):SOURCE.index("area_called[AREA_KINDS]")])
    #: And the two for the large view.
    PAGES = re.findall(r'"(\?RequestPageGroupView\w*@QVICIFBuiltInSystemUI@@[^"]+)"',
                       SOURCE[SOURCE.index("pages_wanted[PAGES_COUNT] = {"):SOURCE.index("static void *pages_found")])

    def test_there_are_twenty_seven_and_none_is_too_long_to_be_looked_up(self):
        self.assertEqual(len(self.WANTED), 27)
        limit = int(re.search(r"#define RT_NAME_CAP (\d+)", (HERE.parent / "rt" / "rt.h").read_text(encoding="utf-8")).group(1))
        for _, name in self.WANTED:
            self.assertLess(len(name), limit, name)
            self.assertTrue(name.isascii())

    def test_three_more_are_asked_for_and_the_face_does_not_depend_on_them(self):
        self.assertEqual(len(self.AREAS), 3)
        self.assertEqual(len(set(self.AREAS)), 3)
        self.assertEqual(len(set(self.PAGES)), 2)
        limit = int(re.search(r"#define RT_NAME_CAP (\d+)", (HERE.parent / "rt" / "rt.h").read_text(encoding="utf-8")).group(1))
        for name in self.AREAS + self.PAGES:
            self.assertLess(len(name), limit, name)
            self.assertTrue(name.isascii())
            self.assertNotIn(name, [wanted for _, wanted in self.WANTED])

    def test_the_made_up_libraries_know_the_same_names(self):
        standin = (HERE / "standin.c").read_text(encoding="utf-8")
        for name in [name for _, name in self.WANTED] + self.AREAS + self.PAGES:
            self.assertIn('"' + name + '"', standin, name)

    def test_the_cars_own_libraries_export_every_one(self):
        """Read from the copies of the unit's files, where this PC has them (they are not in the repository)."""
        found = {}
        for path in (support.REPO / "private").rglob("SD2/APL/*.dll") if (support.REPO / "private").is_dir() else []:
            if path.name in self.FILES.values():
                found.setdefault(path.name, path)
        if len(found) < len(self.FILES):
            self.skipTest("the copies of the unit's libraries are not on this PC")
        for library, name in self.WANTED + [("L_CAR", name) for name in self.AREAS + self.PAGES]:
            self.assertIn(name, exported_names(found[self.FILES[library]]), f"{self.FILES[library]} does not export {name}")


def exported_names(path: Path) -> set[str]:
    """Every name a library exports, read from its export table."""
    data = path.read_bytes()
    pe, = struct.unpack_from("<I", data, 0x3C)
    count, = struct.unpack_from("<H", data, pe + 6)
    optional, = struct.unpack_from("<H", data, pe + 20)
    export_rva, = struct.unpack_from("<I", data, pe + 24 + 96)
    sections = [struct.unpack_from("<IIII", data, pe + 24 + optional + 40 * i + 8) for i in range(count)]

    def at(rva: int) -> int:
        for size, address, raw_size, raw in sections:
            if address <= rva < address + max(size, raw_size):
                return raw + rva - address
        raise ValueError("an address outside the file")

    names, name_table = struct.unpack_from("<II", data, at(export_rva) + 24)[0], struct.unpack_from("<I", data, at(export_rva) + 32)[0]
    out = set()
    for i in range(names):
        start = at(struct.unpack_from("<I", data, at(name_table) + 4 * i)[0])
        out.add(data[start:data.index(b"\0", start)].decode("latin-1"))
    return out


if __name__ == "__main__":
    unittest.main()
