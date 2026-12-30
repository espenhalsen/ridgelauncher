# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The face's part of the phone's own view for the driver display (src/second_face.c): steps E and F of version 0.9.

It runs here as it is built for the unit, in a test program of its own (tests/face2_harness.c) in which everything around it
is made up: the meeting place with the second keeper, whose part the test program plays; a decoder whose picture follows,
point by point, from the bytes it was given, and which holds the file to what the unit's decoder wants (a start code in
front of every unit; the first picture with its parameter sets and needing none before it); the car's graphics library's
function for a picture of memory; and the first picture, by what the face says of it at every look. The test program looks
as the face does, every few milliseconds on one thread, and holds the file to its rules by itself (the graphics library
asked on another thread, memory given back while the plane may hold it, a decoder opened twice: each a line with VIOLATION).

So what is tried is this file's own work: the settings record read, the pictures given, the newest one drawn into the picture
of memory that is not shown, point for point; the card; the rules that put the first picture first; that nothing old is left
showing. And, by themselves, the marks of the parts (src/parts.c): which part a fault is laid to.

What this cannot show: the unit's own decoder giving a second instance, and the car's graphics library giving memory (the
design, docs/plans/2026-12-29-version-0.9-design.md, section 7).

    python -m unittest app.tests.test_second_face
"""
from __future__ import annotations

import re
import subprocess
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import support  # noqa: E402

PROGRAM = HERE.parent.parent / "build" / "app" / "face2" / "face2-test.exe"
ACROSS, DOWN, TOP = 640, 480, 32
BLACK, WHITE, RED, GREEN, BLUE = 0xFF000000, 0xFFFFFFFF, 0xFFFF0000, 0xFF00FF00, 0xFF0000FF
POINTS = ((0, 0), (16, 16), (624, 16), (16, 464), (624, 464), (320, 240), (100, 100))   # the points the test program prints, as x, y

SPS = support.parameter_set(640, 384)
PPS = support.PICTURE_SET
SETS = support.with_start_codes([SPS, PPS])
PPS_OTHER = bytes([0x68, 0xCE, 0x3C, 0x81])
SETS_OTHER = support.with_start_codes([SPS, PPS_OTHER])
CARD = [WHITE, RED, GREEN, BLUE, WHITE]                  # the card's border and its four corners' squares, at the first five points


def settings(sps: bytes = SPS, pps: bytes = PPS) -> bytes:
    """A stream's settings record in its usual form."""
    return bytes([1, sps[1], sps[2], sps[3], 0xFF, 0xE1]) + len(sps).to_bytes(2, "big") + sps + bytes([1]) + len(pps).to_bytes(2, "big") + pps


def picture(key: bool, size: int = 60, fill: int = 0x55) -> tuple[bytes, bytes]:
    """A picture as the phone sends it (a length in front of its unit), and as the decoder is to be given it (a start code)."""
    unit = support.slice_unit(key, size, fill=fill)
    return support.with_lengths([unit]), support.with_start_codes([unit])


def clamp(value: int) -> int:
    return 0 if value < 0 else 255 if value > 255 else value


def point_of(mark: int, x: int, y: int, width: int = 640, height: int = 384) -> int:
    """What stands at a point of the picture of memory after the made-up decoder's picture with that mark was drawn: the
    decoder's formula, then the published numbers for such pictures, in whole numbers; black outside the picture."""
    y -= TOP
    if not (0 <= y < height and 0 <= x < width):
        return BLACK
    light = (mark + 3 * x + 5 * y) & 0xFF
    first = ((mark >> 8) + x // 2) & 0xFF
    second = ((mark >> 16) + y // 2) & 0xFF
    c, d, e = 298 * (light - 16) + 128, first - 128, second - 128
    return 0xFF000000 | clamp((c + 409 * e) >> 8) << 16 | clamp((c - 100 * d - 208 * e) >> 8) << 8 | clamp((c + 516 * d) >> 8)


def whole_sum(mark: int) -> int:
    """The sum the test program prints for a whole picture of memory that holds that picture."""
    total = 0x811C9DC5
    for y in range(DOWN):
        for x in range(ACROSS):
            total = ((total ^ point_of(mark, x, y)) * 0x01000193) & 0xFFFFFFFF
    return total


class Run:
    def __init__(self, *words: str) -> None:
        done = subprocess.run([str(PROGRAM), *words], capture_output=True, text=True, timeout=120)
        self.code, self.text = done.returncode, done.stdout
        self.lines = self.text.splitlines()
        self.log = [line[len("log: second: "):] for line in self.lines if line.startswith("log: second: ")]
        self.given = [(int(n), int(kinds, 16), int(total, 16)) for n, kinds, total in
                      re.findall(r"(?m)^decoder: given (\d+) bytes, kinds ([0-9a-f]+), sum ([0-9a-f]+)$", self.text)]
        self.shown = []      # each "show": what the face said, and what its pictures of memory hold
        for i, line in enumerate(self.lines):
            m = re.match(r"face: count (\w+); decoded (\d+), drawn (\d+); asked for a whole picture (\d+) times; its two pictures at ([0-9a-f]+) and "
                         r"([0-9a-f]+); front (\d+), turn (\d+)", line)
            if m:
                state = {"count": m.group(1), "decoded": int(m.group(2)), "drawn": int(m.group(3)), "asked": int(m.group(4)),
                         "at": (int(m.group(5), 16), int(m.group(6), 16)), "front": int(m.group(7)), "turn": int(m.group(8)), "memory": {}}
                for more in self.lines[i + 1:i + 3]:
                    k = re.match(r"memory (\d): sum ([0-9a-f]+); points (.*)$", more)
                    if k:
                        state["memory"][int(k.group(1))] = (int(k.group(2), 16), [int(p, 16) for p in k.group(3).split()])
                self.shown.append(state)

    def last(self, start: str) -> str:
        return next((line for line in reversed(self.lines) if line.startswith(start)), "")

    def logged(self, part: str) -> list[str]:
        return [line for line in self.log if part in line]


class Face(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not PROGRAM.exists():
            raise unittest.SkipTest("build first: python app/build.py piece")

    def run_face(self, *words: str) -> Run:
        run = Run(*words)
        self.assertEqual(run.last("violations:"), "violations: 0", run.text)
        self.assertEqual(run.code, 0, run.text)
        self.assertEqual(run.last("marks:"), "marks: inside 0, open 0", run.text)          # no part is left marked as being at work
        return run

    BEGIN = ("allowed=5", "stream=2", "face", "wait=80")


class TheStream(Face):
    """The settings record, the pictures, and what the decoder is given."""

    def test_the_sets_of_the_settings_record_go_in_front_of_the_first_picture_and_every_unit_gets_a_start_code(self):
        key, key_given = picture(True)
        more, more_given = picture(False, 50, fill=7)
        run = self.run_face(*self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=150", "picture=" + more.hex(), "wait=150", "stop")
        self.assertIn("decoder: opened for 640 by 384", run.lines)
        self.assertTrue(run.logged("STEP E: the unit gave a second instance of its decoder, for the second picture of 640 by 384"))
        self.assertEqual(run.given, [(len(SETS + key_given), 0x1A0, support.sum_of(SETS + key_given)),         # sets, then the picture, as one
                                     (len(more_given), 0x2, support.sum_of(more_given))])
        self.assertEqual(run.shown[-1]["asked"], 0)

    def test_pictures_that_build_on_one_the_decoder_does_not_have_are_not_given_and_a_whole_one_is_asked_for(self):
        more, _ = picture(False, 50, fill=7)
        key, key_given = picture(True)
        run = self.run_face(*self.BEGIN, "settings=" + settings().hex(), "picture=" + more.hex(), "picture=" + more.hex(), "wait=150", "show",
                            "picture=" + key.hex(), "wait=150", "stop")
        self.assertEqual(run.shown[0]["asked"], 1)                             # asked once, not once for every picture
        self.assertEqual(run.given, [(len(SETS + key_given), 0x1A0, support.sum_of(SETS + key_given))])

    def test_a_picture_before_any_settings_record_is_given_to_nobody(self):
        key, _ = picture(True)
        run = self.run_face(*self.BEGIN, "picture=" + key.hex(), "wait=150", "stop")
        self.assertEqual(run.given, [])
        self.assertNotIn("decoder: opened for 640 by 384", run.lines)

    def test_a_face_that_comes_late_takes_the_settings_record_the_keeper_kept(self):
        key, key_given = picture(True)
        run = self.run_face("allowed=5", "stream=2", "kept=" + settings().hex(), "face", "wait=80", "picture=" + key.hex(), "wait=150", "stop")
        self.assertIn("decoder: opened for 640 by 384", run.lines)
        self.assertEqual(run.given, [(len(SETS + key_given), 0x1A0, support.sum_of(SETS + key_given))])

    def test_a_settings_record_that_is_none_opens_nothing(self):
        for bad in (b"", b"\x01\x42", settings()[:12], b"\x02" + settings()[1:], settings(sps=bytes([0x67, 0x42, 0x00, 0x1F]))):   # (the last: a parameter set that ends before it says a size)
            with self.subTest(bad=bad.hex()):
                run = self.run_face(*self.BEGIN, "settings=" + bad.hex(), "wait=120", "stop")
                self.assertNotIn("decoder: opened for 640 by 384", run.lines)

    def test_every_settings_record_puts_its_sets_in_front_of_the_picture_that_follows_also_one_of_the_size_already_open(self):
        key, key_given = picture(True)
        other, other_given = picture(True, 70, fill=0x33)
        run = self.run_face(*self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=150",
                            "settings=" + settings(pps=PPS_OTHER).hex(), "picture=" + other.hex(), "wait=150", "stop")
        self.assertEqual(run.given, [(len(SETS + key_given), 0x1A0, support.sum_of(SETS + key_given)),
                                     (len(SETS_OTHER + other_given), 0x1A0, support.sum_of(SETS_OTHER + other_given))])   # the new sets, not the old
        self.assertIn("decoder: opened 1 times, let go 1 times, told the end 1 times; 2 pictures given in its last opening", run.lines)

    def test_a_settings_record_read_a_moment_before_the_stream_is_said_to_be_up_is_not_lost(self):
        """The second keeper hands the record on in the same turn in which it first says that the stream is up. The decoder is
        opened when both are there, and a whole picture is asked for, because pictures were passed over meanwhile."""
        key, key_given = picture(True)
        more, _ = picture(False, 50, fill=7)
        run = self.run_face("allowed=5", "stream=0", "face", "wait=80", "settings=" + settings().hex(), "picture=" + key.hex(), "wait=100", "show",
                            "stream=2", "wait=150", "show", "picture=" + more.hex(), "wait=100", "picture=" + key.hex(), "wait=150", "stop")
        self.assertEqual(run.given, [(len(SETS + key_given), 0x1A0, support.sum_of(SETS + key_given))])   # the whole one that came after the asking
        self.assertEqual((run.shown[0]["asked"], run.shown[1]["asked"]), (0, 1))                 # asked as soon as it was open, before anything more came
        self.assertTrue(run.logged("STEP E: the unit gave a second instance"))

    def test_a_message_out_of_its_row_is_a_lost_place_and_is_made_good(self):
        key, key_given = picture(True)
        more, _ = picture(False, 50, fill=7)
        run = self.run_face(*self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=150", "tear", "wait=100", "show",
                            "picture=" + more.hex(), "wait=100", "picture=" + key.hex(), "wait=150", "stop")
        self.assertEqual(run.shown[0]["asked"], 1)                             # a whole picture was asked for
        self.assertEqual([entry[1] for entry in run.given], [0x1A0, 0x1A0])    # and what built on the lost ones was given to nobody

    def test_when_the_keepers_ring_has_gone_round_the_face_it_begins_anew_and_asks_for_a_whole_picture(self):
        key, key_given = picture(True)
        run = self.run_face(*self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=150", "lap", "wait=150", "show",
                            "picture=" + key.hex(), "wait=150", "stop")
        self.assertEqual(run.shown[0]["asked"], 1)
        self.assertEqual([entry[1] for entry in run.given], [0x1A0, 0x1A0])    # the one before, and the whole one that came after the asking


class ThePicture(Face):
    """Step F, the face's side: the newest decoded picture, point for point, in the picture of memory that is not shown."""

    def test_a_decoded_picture_is_drawn_point_for_point_and_the_keeper_is_told_which_memory_holds_it(self):
        key, key_given = picture(True)
        more, more_given = picture(False, 50, fill=9)
        run = self.run_face(*self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=200", "show", "picture=" + more.hex(), "wait=200",
                            "show", "stop")
        first, second = run.shown[0], run.shown[1]
        mark = support.sum_of(SETS + key_given)
        self.assertEqual(first["at"], (0x90000000, 0x9012C000))                # where the graphics library said they lie
        front = first["front"]
        total, points = first["memory"][front]
        self.assertEqual(points, [point_of(mark, x, y) for x, y in POINTS])
        self.assertEqual(total, whole_sum(mark))                               # every point of the 640 by 480
        self.assertEqual(points[0], BLACK)                                     # above the picture: black
        # The next picture goes into the other one, and the keeper's word is turned to it.
        mark = support.sum_of(more_given)
        self.assertEqual(second["front"], front ^ 1)
        self.assertEqual(second["turn"], first["turn"] + 1)
        self.assertEqual(second["memory"][front ^ 1][0], whole_sum(mark))
        self.assertEqual((second["decoded"], run.shown[-1]["at"]), (2, (0, 0)))   # and at the end the face says it has nothing to show

    def test_the_card_stands_until_a_picture_is_decoded_or_its_time_is_up(self):
        run = self.run_face("card=250", *self.BEGIN, "wait=100", "show", "wait=400", "show", "stop")
        self.assertTrue(run.logged("this program's own card is shown in the driver display"))
        shown = run.shown[0]
        points = shown["memory"][shown["front"]][1]
        self.assertEqual(points[:5], [WHITE, RED, GREEN, BLUE, WHITE])         # the border, and the four corners' squares
        self.assertEqual((shown["turn"], shown["at"]), (1, (0x90000000, 0x9012C000)))
        self.assertTrue(run.logged("the card is taken away"))
        self.assertEqual(run.shown[1]["at"], (0, 0))                           # nothing to show: the plane is the car's again

    def test_no_card_and_no_memory_asked_for_without_a_second_stream(self):
        """A phone that is only counted meets nothing new in the face: the graphics library is not even asked."""
        run = self.run_face("allowed=5", "stream=0", "face", "wait=200", "stop")
        self.assertFalse(run.logged("card"))
        self.assertEqual(run.shown[-1]["turn"], 0)
        self.assertEqual(run.last("memory:"), "memory: asked for 0 times with an answer, given back 0 times")

    def test_the_card_stands_its_least_time_though_a_picture_is_decoded_sooner(self):
        """So that it can be photographed: it says which part of the plane the driver display shows."""
        key, key_given = picture(True)
        run = self.run_face("cardleast=600", *self.BEGIN, "wait=60", "settings=" + settings().hex(), "picture=" + key.hex(), "wait=200", "show",
                            "wait=700", "show", "stop")
        early, late = run.shown[0], run.shown[1]
        self.assertEqual(early["memory"][early["front"]][1][:5], [WHITE, RED, GREEN, BLUE, WHITE])     # still the card
        self.assertEqual((early["turn"], len(run.given)), (1, 1))                                      # though the picture was given to the decoder
        self.assertEqual(late["memory"][late["front"]][0], whole_sum(support.sum_of(SETS + key_given)))   # and then the picture
        self.assertEqual(late["turn"], 2)

    def test_without_memory_from_the_graphics_library_nothing_is_shown_and_the_stream_is_decoded_all_the_same(self):
        key, _ = picture(True)
        run = self.run_face("nomemory", *self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=200", "stop")
        self.assertTrue(run.logged("that is not two pictures of memory of the size asked for"))
        self.assertEqual((len(run.given), run.shown[-1]["turn"]), (1, 0))

    def test_two_pictures_of_memory_that_lie_closer_than_a_whole_picture_are_given_back_and_not_used(self):
        """Four bytes a point and a line of 640 are own inference: memory that cannot hold that is not written into."""
        run = self.run_face("memory=close", *self.BEGIN, "wait=150", "stop")
        self.assertTrue(run.logged("a whole picture or more apart"))
        self.assertEqual(len(run.logged("the record of picture")), 2)          # all six words of both records are in the log
        self.assertEqual(run.last("memory:"), "memory: asked for 2 times with an answer, given back 2 times")
        self.assertEqual(run.shown[-1]["turn"], 0)

    def test_the_graphics_library_is_asked_at_a_look_and_not_in_the_faces_first_moments(self):
        # (That it is asked on the thread the face looks on, and no other, is the test program's own rule in every run.)
        run = self.run_face("showafter=400", *self.BEGIN, "show", "wait=500", "show", "stop")
        self.assertEqual((run.shown[0]["memory"], run.shown[0]["turn"]), ({}, 0))
        self.assertEqual(run.shown[1]["memory"][run.shown[1]["front"]][1][:5], CARD)

    def test_what_is_shown_is_taken_away_when_the_stream_goes_and_the_next_stream_begins_with_the_card(self):
        key, key_given = picture(True)
        run = self.run_face(*self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=200", "show", "stream=0", "wait=150", "show",
                            "wait=3200", "stream=2", "wait=150", "show", "settings=" + settings().hex(), "picture=" + key.hex(), "wait=250", "show", "stop")
        shown = run.shown
        self.assertEqual(shown[0]["memory"][shown[0]["front"]][0], whole_sum(support.sum_of(SETS + key_given)))
        self.assertEqual(shown[1]["at"], (0, 0))                               # the phone is gone: its last picture does not stay
        self.assertTrue(run.logged("the second stream has been gone for 3 s: the second instance of the decoder is let go"))
        self.assertEqual(shown[2]["memory"][shown[2]["front"]][1][:5], CARD)   # a new stream: the card until its first picture
        self.assertEqual(shown[3]["memory"][shown[3]["front"]][0], whole_sum(support.sum_of(SETS + key_given)))
        self.assertIn("decoder: opened 2 times, let go 2 times, told the end 1 times; 1 pictures given in its last opening", run.lines)

    def test_a_picture_that_stays_while_pictures_come_and_none_is_drawn_is_taken_away(self):
        key, _ = picture(True)
        run = self.run_face(*self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=200", "show", "cleared=100", "wait=5300", "show", "stop")
        self.assertNotEqual(run.shown[0]["at"], (0, 0))
        self.assertEqual(run.shown[1]["at"], (0, 0))
        self.assertEqual(len(run.logged("none of them was decoded and drawn")), 1)
        self.assertEqual(run.shown[1]["asked"], 1)                             # and a whole picture is asked for

    def test_what_a_face_before_this_one_said_is_not_left_standing(self):
        run = self.run_face("old=90000000", "allowed=5", "stream=0", "face", "wait=100", "show", "stop")
        self.assertEqual(run.shown[0]["at"], (0, 0))

    def test_the_two_pictures_of_memory_are_given_back_at_the_end_and_only_after_the_plane_has_left_them(self):
        run = self.run_face(*self.BEGIN, "wait=100", "stop")
        self.assertEqual(run.last("memory:"), "memory: asked for 2 times with an answer, given back 2 times")
        # A keeper that never leads the plane back (it may be gone): the face waits a second and a half, and then does not ask
        # the library to take back memory the display unit still reads. (The made-up library calls that a violation.)
        run = self.run_face(*self.BEGIN, "wait=100", "plane=1", "stop")
        self.assertEqual(run.last("memory:"), "memory: asked for 2 times with an answer, given back 0 times")
        self.assertTrue(run.logged("the memory is not given back by this program"))


class TheStickAndTheRules(Face):
    """How far the stick lets it go, and the first picture first."""

    def test_at_step_four_the_stream_is_decoded_and_no_memory_is_asked_for(self):
        key, _ = picture(True)
        run = self.run_face("allowed=4", "stream=2", "face", "wait=80", "settings=" + settings().hex(), "picture=" + key.hex(), "wait=200", "stop")
        self.assertEqual(len(run.given), 1)
        self.assertEqual(run.last("memory:"), "memory: asked for 0 times with an answer, given back 0 times")

    def test_below_step_four_and_without_a_keeper_nothing_is_done(self):
        key, _ = picture(True)
        for allowed in ("allowed=3", "allowed=0"):
            with self.subTest(allowed=allowed):
                run = self.run_face(allowed, "stream=2", "face", "wait=80", "settings=" + settings().hex(), "picture=" + key.hex(), "wait=250", "stop")
                self.assertEqual(run.given, [])
                self.assertEqual(run.shown[-1]["count"], "nought")             # the face's count does not even go: nothing is shown for it
                self.assertEqual(run.last("memory:"), "memory: asked for 0 times with an answer, given back 0 times")

    def test_a_unit_that_gives_no_second_decoder_is_asked_once_and_the_card_is_shown(self):
        key, _ = picture(True)
        run = self.run_face("nodecoder", *self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "settings=" + settings().hex(),
                            "picture=" + key.hex(), "wait=200", "stop")
        self.assertEqual(len(run.logged("step E did NOT hold")), 1)
        self.assertEqual(run.given, [])
        self.assertTrue(run.logged("this program's own card is shown"))

    def test_a_decoder_that_refuses_four_pictures_in_a_row_is_let_go_and_left(self):
        key, _ = picture(True)
        words = ["picture=" + key.hex()] * 6
        run = self.run_face("refuses", *self.BEGIN, "settings=" + settings().hex(), *words, "wait=250", "stop")
        self.assertTrue(run.logged("has refused four pictures in a row"))
        self.assertIn("decoder: opened 1 times, let go 1 times, told the end 1 times; 0 pictures given in its last opening", run.lines)

    def test_when_pictures_come_for_the_first_picture_and_none_is_handed_back_the_second_decoder_is_let_go(self):
        key, _ = picture(True)
        run = self.run_face("first=stalls", *self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=3600", "show",
                            "picture=" + key.hex(), "wait=200", "stop")
        self.assertTrue(run.logged("90 pictures have come for the first picture since the second instance was opened and its decoder has handed back none"))
        self.assertEqual(len(run.given), 1)                                    # the one before; none after it was let go
        self.assertEqual(run.shown[0]["at"], (0, 0))                           # and its last picture does not stay in the driver display
        # While the phone does not draw for the program, pictures that are not handed back are nothing to go by.
        run = self.run_face("first=stalls", "first=idle", *self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=3600",
                            "picture=" + key.hex(), "wait=200", "stop")
        self.assertEqual(len(run.given), 2)

    def test_the_second_decoder_is_opened_only_while_a_second_stream_is_up(self):
        """A settings record that the keeper kept from a stream that has gone opens nothing: the unit may have one decoder to
        give, and the first picture's is opened later than this."""
        run = self.run_face("allowed=5", "stream=0", "kept=" + settings().hex(), "face", "wait=200", "show", "stream=2", "wait=150", "stop")
        opened = run.lines.index("decoder: opened for 640 by 384")
        self.assertGreater(opened, next(i for i, line in enumerate(run.lines) if line.startswith("face: count")))   # only after the stream was up

    def test_when_the_first_pictures_decoder_cannot_be_opened_the_second_lets_its_own_go_and_is_left(self):
        key, _ = picture(True)
        run = self.run_face(*self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=150", "yield", "picture=" + key.hex(),
                            "settings=" + settings().hex(), "picture=" + key.hex(), "wait=150", "stop")
        self.assertIn("second_face_yield answers: 1", run.lines)               # the first picture asks once more for its own
        self.assertTrue(run.logged("could not be opened while the second instance was open"))
        self.assertEqual(len(run.given), 1)
        self.assertIn("decoder: opened 1 times, let go 1 times, told the end 1 times; 1 pictures given in its last opening", run.lines)
        self.assertIn("second_face_yield answers: 0", self.run_face(*self.BEGIN, "yield", "stop").lines)   # with none open there is nothing to let go

    def test_threads_that_do_not_end_keep_the_decoder_library_from_being_told_the_end(self):
        """A reader caught in the decoder: the stop gives up after three seconds, lets nothing go, and says so to the first
        picture's part, whose end would otherwise tell the library the end under it."""
        key, _ = picture(True)
        run = Run("hangs", *self.BEGIN, "settings=" + settings().hex(), "picture=" + key.hex(), "wait=100", "stop")
        self.assertEqual(run.last("violations:"), "violations: 0", run.text)
        self.assertTrue(run.logged("the second picture's threads have not ended"))
        self.assertIn("the decoder library may be told the end: 0", run.lines)
        self.assertIn("decoder: opened 1 times, let go 0 times, told the end 0 times; 0 pictures given in its last opening", run.lines)
        self.assertIn("the decoder library may be told the end: 1", self.run_face(*self.BEGIN, "stop").lines)

    def test_a_face_with_no_second_keepers_meeting_place_does_nothing_and_begins_when_one_is_there(self):
        """A face of a plan without the line "second" is the face it was: no shared memory made, nothing set aside, no thread."""
        run = self.run_face("nomeeting", "allowed=5", "stream=2", "face", "wait=150", "show", "meeting", "wait=1200", "running", "wait=150", "show", "stop")
        self.assertIn("second_face_start answers: 0", run.lines)
        self.assertEqual((run.shown[0]["count"], run.shown[0]["turn"]), ("nought", 0))
        self.assertIn("second_face_start now answers: 1", run.lines)           # looked for once a second
        self.assertEqual(len(run.logged("a second keeper's meeting place is there")), 1)
        self.assertEqual(run.shown[1]["memory"][run.shown[1]["front"]][1][:5], CARD)

    def test_when_one_of_its_two_threads_cannot_be_started_the_part_is_begun_anew_whole(self):
        # (Two readers side by side would open the decoder twice: a violation.)
        key, _ = picture(True)
        run = self.run_face("threadfails", "allowed=5", "stream=2", "face", "wait=1300", "running", "settings=" + settings().hex(), "picture=" + key.hex(),
                            "wait=150", "stop")
        self.assertIn("second_face_start answers: 0", run.lines)
        self.assertIn("second_face_start now answers: 1", run.lines)
        self.assertEqual(len(run.given), 1)

    def test_a_face_whose_second_part_ended_the_program_before_leaves_it_out(self):
        run = self.run_face("marked", "allowed=5", "stream=2", "face", "wait=150", "stop")
        self.assertIn("second_face_start answers: 0", run.lines)
        self.assertTrue(run.logged("its mark stands"))
        self.assertEqual(run.shown[-1]["count"], "nought")


class TheMarks(Face):
    """src/parts.c: a fault is laid to the part the thread that faulted was inside (PART_DECODE 1, PART_DECODE_OUT 2, PART_DRAW 4,
    PART_TOUCH 8; the second picture's 10, 20 and 40). The test program asks on one thread while another is inside a part."""

    def blamed(self, mine: int, others: int, at_work: int) -> int:
        run = self.run_face(f"blame={mine:x},{others:x},{at_work:x}")
        return int(run.last("blamed:").split(": ")[1], 16)

    def test_a_fault_in_the_second_part_does_not_mark_the_first_pictures(self):
        self.assertEqual(self.blamed(0x40, 0x01, 0x11), 0x40)                  # drawing for the driver display, while the first decoder is given a picture
        self.assertEqual(self.blamed(0x10, 0x06, 0x11), 0x10)                  # in the second decoder, while the first copies out and Qt draws

    def test_a_fault_in_the_first_pictures_part_is_laid_to_that_part(self):
        self.assertEqual(self.blamed(0x01, 0x20, 0x51), 0x01)
        self.assertEqual(self.blamed(0x04, 0x40, 0x51), 0x04)

    def test_a_fault_on_no_parts_call_is_laid_to_the_second_part_alone_while_that_is_at_work(self):
        self.assertEqual(self.blamed(0, 0x01, 0x11), 0x70)                     # another thread is inside the first decoder: not marked
        self.assertEqual(self.blamed(0, 0, 0x15), 0x70)                        # nobody inside anything, the second's decoder open

    def test_without_the_second_part_it_is_as_before(self):
        self.assertEqual(self.blamed(0, 0x01, 0x05), 0x01)                     # what a call was being made into
        self.assertEqual(self.blamed(0, 0, 0x05), 0x05)                        # and with no call, what was at work


if __name__ == "__main__":
    unittest.main()
