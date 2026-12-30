# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The made-up unit's other libraries for the phone's picture (tests/standin.c): what stands in for the car's library
through which a touch is handed on, for the unit's decoder, for the graphics library and for the hook into Qt's
drawing. These are tests of the made-up unit itself: of what a test of the program can lean on.

Each is made up from what was read in our own copies of the car's libraries (the design of version 0.8, section 13),
and each is used here the way the program's own file for it uses it (src/touch.c, src/decode.c, src/picture.c,
src/face.c).

    python -m unittest tests.test_standin_phone_parts        (from app/)
"""
from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402
import test_standin_face as faces  # noqa: E402
from test_standin_phone_model import Car, Model  # noqa: E402

PP = support.PhoneProgram
SOURCES = HERE.parent / "src"
#: Two things the program's own files came to do while these tests were written; a test of one of them is left out where the files do not do it yet.
BOTH_WORDS_ARE_HANDED_ON = "u32 time_low, u32 time_high)" in (SOURCES / "decode.c").read_text(encoding="utf-8")
THE_FACE_GIVES_THE_NOTICE = "touch_follow_start" in (SOURCES / "face.c").read_text(encoding="utf-8")
KEY = bytes([0, 0, 0, 1, 0x67, 1, 2, 3, 0, 0, 0, 1, 0x68, 4, 0, 0, 0, 1, 0x65, 0x88, 9, 9])   # what the hand's "input key" gives the decoder
NEXT = bytes([0, 0, 0, 1, 0x41, 0x88, 7, 7, 7])                                               # and its "input next"


class TheTouchLibrary(Car):
    """IPILib.dll, as src/touch.c uses it: looked up by its name, its three functions by theirs."""

    def a_car_with_fingers(self, *library: str, **start) -> None:
        self.a_car(session=4, word=3, owner=3, touch_thread=True, **start)
        if library:
            self.unit.line(" ".join(library))

    def touches(self, log: str) -> list[str]:
        return re.findall(r"stand-in: phone: is sent a touch (.+?)\r?\n", log)

    def test_the_library_is_not_there_unless_the_description_says_so(self):
        self.a_car_with_fingers()
        self.hand(100, "ipi", "look")
        log = self.calm(250)
        self.assertEqual(self.tried(log), ["ipi look: the library IS NOT THERE; the notice is not, the one object's function is not, the making is not"])
        self.assertNotIn("touch-library:", log)

    def test_its_three_functions_are_found_by_the_names_the_cars_library_has_for_them(self):
        self.a_car_with_fingers("touch-library")
        self.hand(100, "ipi", "look")
        log = self.calm(250)
        self.assertEqual(self.tried(log), ["ipi look: the library is there; the notice is there, the one object's function is there, the making is there"])

    def test_a_function_the_description_says_it_lacks_is_not_found(self):
        self.a_car_with_fingers("touch-library")
        self.unit.line("touch-lacks NotifyTouchEvent")
        self.hand(100, "ipi", "look")
        log = self.calm(250)
        self.assertEqual(self.tried(log), ["ipi look: the library is there; the notice is not, the one object's function is there, the making is there"])

    def test_the_program_has_none_of_the_librarys_one_object_until_it_makes_it(self):
        self.a_car_with_fingers("touch-library")
        self.hand(100, "ipi", "one")
        self.hand(110, "ipi", "make")
        self.hand(120, "ipi", "one")
        log = self.calm(250)
        self.assertEqual(self.tried(log), ["ipi one: the program has none", "ipi make: done", "ipi one: the program has the library's one object"])
        self.assertEqual(self.said(log, "touch-library")[0], "the library's one object is made in memory the program gave: 26c bytes of it are written")

    def test_a_program_of_the_cars_own_kind_has_the_object_from_its_start(self):
        self.a_car_with_fingers("touch-library", "has-one")
        self.hand(100, "ipi", "one")
        log = self.calm(250)
        self.assertEqual(self.tried(log), ["ipi one: the program has the library's one object"])

    def test_a_first_notice_from_a_program_without_the_object_is_the_fault_it_is_in_the_car(self):
        # The library's sender is made at the first notice and tells the program's one object of itself without a look
        # at whether there is one. The program's own handler for faults ends the program, as it would on the unit.
        self.a_car_with_fingers("touch-library")
        self.unit.at(100, "finger", 1, "down", 100, 500, "stamp", 1000)
        self.hand(200, "ipi", "notice", 1, 1000)
        code, log, _ = self.waiting(600)
        self.assertIn("stand-in: touch-library: A NOTICE IS GIVEN BY A PROGRAM THAT HAS NONE OF THE LIBRARY'S ONE OBJECT: the library's sender is made at this "
                      "first notice, and tells that object of itself through a pointer that is nought", log)
        self.assertRegex(log, r"FAULT of kind c0000005 at [0-9A-Fa-f]+: the program ends itself here")
        self.assertEqual(code, 3, log)
        self.assertEqual(self.touches(log), [])

    def test_a_notice_is_carried_to_the_phone_program_which_passes_the_kept_touch_on(self):
        self.a_car_with_fingers("touch-library")
        self.unit.at(100, "finger", 1, "down", 100, 500, "stamp", 1000)
        self.unit.at(100, "finger", 1, "down", 110, 505, "stamp", 1016)
        self.hand(150, "ipi", "make")
        self.hand(200, "ipi", "notice", 1, 1000)
        self.hand(300, "ipi", "notice", 1, 1016)                           # a second notice: the sender is there already
        log = self.calm(450)
        self.assertEqual(self.tried(log), ["ipi make: done", "ipi notice: finger 1, time 1000", "ipi notice: the library answers 0",
                                           "ipi notice: finger 1, time 1016", "ipi notice: the library answers 0"])
        self.assertEqual(self.said(log, "touch-library"), [
            "the library's one object is made in memory the program gave: 26c bytes of it are written",
            "the library's sender is made at this first notice, and the program's one object is told of it",
            "a notice is given: 1 fingers, the first 1, the time 1000; it is sent to the phone program",
            "a notice is given: 1 fingers, the first 1, the time 1016; it is sent to the phone program",
            "its one object was made 1 times; 2 notices were sent to the phone program, 0 refused, 0 kept for want of one"])
        self.assertEqual(self.touches(log)[:2], ["for the notice: down at 90,76", "for the notice: down at 100,81"])

    def test_a_notice_of_more_than_four_fingers_is_refused_and_nothing_is_sent(self):
        self.a_car_with_fingers("touch-library", "has-one")
        self.unit.at(100, "finger", 1, "down", 100, 500, "stamp", 1000)
        self.hand(200, "ipi", "notice", 1, 1000, 5)
        log = self.calm(350)
        self.assertEqual(self.tried(log)[-1], "ipi notice: the library answers 4")
        self.assertIn("stand-in: touch-library: a notice of 5 fingers is refused: the answer is 4, and nothing is sent", log)
        self.assertEqual(self.touches(log), [])

    def test_with_no_phone_program_the_notice_is_kept_and_the_answer_says_so(self):
        self.unit.line("touch-library has-one")
        self.hand(100, "ipi", "notice", 1, 1000)
        log = self.calm(250)
        self.assertEqual(self.tried(log)[-1], "ipi notice: the library answers 2")
        self.assertIn("there is no phone program to send it to: it is kept, and the answer is 2", log)

    def test_the_description_can_make_the_library_answer_something_else_and_send_nothing(self):
        self.a_car_with_fingers("touch-library", "has-one", "answers", "7")
        self.unit.at(100, "finger", 1, "down", 100, 500, "stamp", 1000)
        self.hand(200, "ipi", "notice", 1, 1000)
        log = self.calm(350)
        self.assertEqual(self.tried(log)[-1], "ipi notice: the library answers 7")
        self.assertEqual(self.touches(log), [])


class TheDecoderByAHand(Model):
    """libomxr_core.dll, driven by a hand in the order src/decode.c keeps, and out of it."""

    UP = (("begin",), ("handle",), ("size", 752, 864), ("state", 2), ("buffers",), ("state", 3), ("output",))   # to a decoder that runs

    def driven(self, *steps: tuple, line: str = "decoder", ms: int = 20) -> str:
        """A fresh made-up unit with the decoder, and a hand that takes these steps, one every so many ms."""
        self.unit = support.Unit()
        self.addCleanup(self.unit.close)
        self.unit.line(line)
        for i, step in enumerate(steps):
            self.hand(100 + ms * i, "omx", *step)
        return self.calm(100 + ms * len(steps) + 150)

    def decoder(self, log: str) -> list[str]:
        return self.said(log, "decoder")

    def test_the_whole_course_in_its_order(self):
        log = self.driven(*self.UP, ("is",), ("input", "key"), ("input", "next"), ("state", 2), ("state", 1), ("free",), ("is",), ("let-go",), ("end",), ms=40)
        answers = [line.split(": ")[-1] for line in self.tried(log) if re.match(r"omx [a-z-]+: [0-9a-f]{8}$", line)]
        self.assertEqual(answers, ["00000000"] * 7 + ["00000003"] + ["00000000"] * 5 + ["00000001", "00000000", "00000000"])
        key, following = support.mark_of(KEY), support.mark_of(NEXT)
        self.assertEqual(self.decoder(log), [
            "the library is told to begin",
            "a decoder is given to the program; it is loaded, and answers on a thread of its own",
            "the input (port 0) is told 752 by 864",
            "the output (port 1) is told 752 by 864, colours 15: it lays a picture out with 768 bytes a line and 864 rows, 995328 bytes a buffer",
            "the format of port 1 is set: colours 15",
            "what a buffer of input holds is set to 0 (nought: a whole picture)",
            "the order of the pictures out is set to 0 (nought: as they are decoded)",
            "asked to become idle: it is idle when it has all its buffers (2 in, 3 out)",
            "has its buffers, 2 of 1048576 bytes in and 3 of 995328 bytes out: idle",
            "runs",
            f"picture 1 is given in whole: 22 bytes, its 3 units (7 8 5) each behind a start code; its mark is {key:08x}",
            f"picture 1 (mark {key:08x}) is handed back: 995328 bytes from 0 of a buffer, 768 bytes a line, 864 rows; with the two words it was given with, "
            "01f78a40 and 00000007",
            f"picture 2 is given in whole: 9 bytes, its 1 units (1) each behind a start code; its mark is {following:08x}",
            f"picture 2 (mark {following:08x}) is handed back: 995328 bytes from 0 of a buffer, 768 bytes a line, 864 rows; with the two words it was given with, "
            "00000005 and 00000000",
            "asked to become idle while it runs: every buffer it has goes back first",
            "has handed every buffer back (0 for input, 1 for output): idle",
            "every buffer is given back: loaded",
            "the decoder is let go: 2 pictures were given in whole, 2 handed back",
            "the library is told the end",
            "a decoder was given 1 times; 2 pictures were given in whole, 2 handed back; 0 were not pictures a decoder can use; 0 calls were out of order"])
        # What the decoder said to the hand, on its own thread: the states it came to, each buffer of input back, each picture
        # with the mark that can be read back from its first four bytes of brightness.
        told = [line for line in self.tried(log) if line.startswith("omx: ")]
        self.assertEqual([line for line in told if "for output" in line][:2],
                         [f"omx: the decoder hands a buffer for output back: 995328 bytes from 0, the mark read from it {key:08x}, the two words 01f78a40 and "
                          "00000007",                                        # the second picture's words are smaller: the order is the order of giving
                          f"omx: the decoder hands a buffer for output back: 995328 bytes from 0, the mark read from it {following:08x}, the two words 00000005 "
                          "and 00000000"])
        self.assertEqual(len([line for line in told if "buffer of input back" in line]), 2)
        self.assertEqual([line for line in told if "the event" in line],
                         ["omx: the decoder says the event 0: 0, 2", "omx: the decoder says the event 0: 0, 3", "omx: the decoder says the event 0: 0, 2",
                          "omx: the decoder says the event 0: 0, 1"])

    def test_the_lines_the_rows_and_the_place_in_the_buffer_are_the_components_to_say(self):
        log = self.driven(*self.UP, ("input", "key"), line="decoder line-more 32 rows-more 16 offset 64 in 3 out 4 in-bytes 4096 first-port 7", ms=40)
        self.assertIn("stand-in: decoder: the output (port 8) is told 752 by 864, colours 15: it lays a picture out with 800 bytes a line and 880 rows, 1056064 bytes "
                      "a buffer", log)
        self.assertIn("stand-in: decoder: has its buffers, 3 of 4096 bytes in and 4 of 1056064 bytes out: idle", log)
        self.assertIn(f"stand-in: try 1: omx: the decoder hands a buffer for output back: 1056000 bytes from 64, the mark read from it {support.mark_of(KEY):08x},", log)

    def test_every_call_out_of_its_order_is_said_loudly_and_counted(self):
        run = self.UP
        cases = [
            ((("handle",),), "a decoder asked for before the library was told to begin (the decoder is in no state); the answer is 80001001"),
            ((("begin",), ("handle",), ("state", 3)), "asked to become running, which is not the next state (the decoder is loaded); the answer is 80001017"),
            ((("begin",), ("handle",), ("buffers",)), "a buffer asked for when the decoder had not just been asked to become idle (the decoder is loaded); the answer "
                                                      "is 80001018"),
            ((("begin",), ("handle",), ("size", 752, 864), ("state", 2), ("buffers", "more")),
             "a buffer asked for when the decoder had not just been asked to become idle (the decoder is idle); the answer is 80001018"),
            ((("begin",), ("handle",), ("size", 752, 864, "stale")),
             "a structure (02000001) set with the version word 00012345: it has to carry the component's own, 00020101, which an asking fills in (the decoder is "
             "loaded); the answer is 8000100f"),
            ((("begin",), ("handle",), ("state", 2), ("size", 752, 864)),
             "a structure set after the decoder was asked to leave its first state (the decoder is loaded); the answer is 80001018"),
            ((*run[:5], ("input", "key")), "a buffer of input handed over while the decoder does not run (the decoder is idle); the answer is 80001018"),
            ((*run, ("input", "twice")), "a buffer of input handed over that the decoder has already (the decoder is running); the answer is 80001018"),
            ((*run, ("free",)), "a buffer given back while the decoder runs, or is idle and was not asked to go back to its first state (the decoder is running); "
                                "the answer is 80001018"),
            ((*run, ("let-go",)), "the decoder is let go while it is not loaded, or still has buffers out (the decoder is running); the answer is 00000000"),
            ((("begin",), ("handle",), ("end",)), "the library told the end while a decoder is out (the decoder is loaded); the answer is 80001001"),
            ((("begin",), ("handle",), ("handle",)), "a second decoder asked for while the first is out (the decoder is loaded); the answer is 80001000"),
            ((("begin",), ("handle",), ("let-go",), ("state", 2)), "a command on a decoder that was let go, or that is none of the library's (the decoder is in no "
                                                                    "state); the answer is 80001005"),
        ]
        for steps, said in cases:
            with self.subTest(said=said[:60]):
                log = self.driven(*steps)
                wrong = [line for line in self.decoder(log) if line.startswith("OUT OF ORDER: ")]
                self.assertEqual(wrong[:1], ["OUT OF ORDER: " + said])
                self.assertRegex(self.decoder(log)[-1], r"; [1-9]\d* calls were out of order")

    def test_a_picture_a_decoder_cannot_use_is_said_and_an_error_is_told(self):
        for step, said in (("bare", "PICTURE 1 DOES NOT BEGIN WITH A START CODE (18 bytes, the first 67 01 02 03): nothing of it is decoded, and an error is said"),
                           ("next", "PICTURE 1 IS NOT ONE THAT NEEDS NOTHING BEFORE IT (its units: 1), and nothing came before it: nothing of it is decoded, and an "
                                    "error is said")):
            with self.subTest(step=step):
                log = self.driven(*self.UP, ("input", step), ms=40)
                self.assertIn("stand-in: decoder: " + said, log)
                self.assertIn("stand-in: try 1: omx: the decoder says the event 1: 8000100b, 0", log)
                self.assertNotIn("is handed back", log)
                self.assertIn("1 were not pictures a decoder can use; 0 calls were out of order", self.decoder(log)[-1])

    def test_what_the_description_makes_of_the_decoder(self):
        log = self.driven(("begin",), ("handle",), line="decoder refuses")
        self.assertIn("stand-in: decoder: the unit gives the program no decoder (the description says so): the answer is 80001000", log)
        self.assertEqual(self.tried(log)[-1], "omx handle: 80001000")
        log = self.driven(("begin",), ("handle", "other"))
        self.assertIn("stand-in: decoder: a component is asked for by a name the unit does not have (OMX.SOME.OTHER): the answer is 80001003", log)
        log = self.driven(*self.UP, ("input", "key"), ("input", "next"), line="decoder later 2", ms=40)
        self.assertEqual([line for line in self.tried(log) if line.startswith("omx input")], ["omx input: 80001011", "omx input: 80001011"])
        self.assertNotIn("is given in whole", log)                         # the hand does not ask again: nothing was taken
        log = self.driven(*self.UP, ("input", "key"), ("input", "next"), line="decoder refuses-order", ms=60)
        self.assertIn("stand-in: decoder: the order of the pictures out is not taken (the description says so): the answer is 8000101a; each picture is held back "
                      "for the next", log)
        self.assertEqual(len(re.findall(r"decoder: picture \d+ \(mark [0-9a-f]{8}\) is handed back", log)), 1)   # the second waits for a third
        log = self.driven(*self.UP, ("input", "key"), line="decoder error-at 1 80001009", ms=40)
        self.assertIn("stand-in: decoder: at picture 1 it says an error, as the description has it: 80001009", log)
        self.assertIn("stand-in: try 1: omx: the decoder says the event 1: 80001009, 0", log)
        log = self.driven(*self.UP, ("input", "key"), line="decoder stuck", ms=40)        # it takes input and hands nothing back
        self.assertIn("stand-in: decoder: picture 1 is given in whole", log)
        self.assertNotIn("hands a buffer of input back", log)
        self.assertNotIn("is handed back", log)
        log = self.driven(*self.UP, ("input", "key"), ("is",), ("is",), ("is",), line="decoder slow 100", ms=40)   # a picture comes back no sooner than that
        back = log.index("stand-in: decoder: picture 1 (mark")
        asked = [found.start() for found in re.finditer(r"try 1: omx is: 00000003", log)]
        self.assertGreater(back, asked[1])                                 # 80 ms after it was given it was not back yet


GRAPHICS_NAMES = ("glGetError", "glGetIntegerv", "glIsEnabled", "glEnable", "glDisable", "glViewport", "glActiveTexture", "glBindTexture", "glGenTextures",
                  "glTexImage2D", "glTexSubImage2D", "glTexParameteri", "glPixelStorei", "glCreateShader", "glShaderSource", "glCompileShader", "glGetShaderiv",
                  "glGetShaderInfoLog", "glCreateProgram", "glAttachShader", "glBindAttribLocation", "glLinkProgram", "glGetProgramiv", "glUseProgram",
                  "glGetUniformLocation", "glUniform1i", "glEnableVertexAttribArray", "glDisableVertexAttribArray", "glVertexAttribPointer",
                  "glGetVertexAttribiv", "glBindBuffer", "glDrawArrays")          # the list of src/picture.c, and no other


class TheGraphicsLibrarysList(Model):
    """libGLESv2.dll: the 32 functions the program may call, and when."""

    def test_it_has_the_32_functions_of_the_programs_list_and_asking_for_any_other_is_a_violation(self):
        self.unit.line("graphics")
        for i, name in enumerate(GRAPHICS_NAMES + ("glClear", "eglCreateWindowSurface")):
            self.hand(100 + 5 * i, "gl", "name", name)
        code, log, _ = self.waiting(450)
        found = re.findall(r"try 1: gl name (\w+): the library is there, the function (is there|is not)", log)
        self.assertEqual(found, [(name, "is there") for name in GRAPHICS_NAMES] + [("glClear", "is not"), ("eglCreateWindowSurface", "is not")])
        self.assertEqual(self.violations(log), ["the graphics library was asked for glClear, which is not among the functions the program may use of it",
                                                "the graphics library was asked for eglCreateWindowSurface, which is not among the functions the program may use of it"])

    def test_without_the_line_the_library_is_not_there(self):
        self.hand(100, "gl", "name", "glGetError")
        self.assertIn("try 1: gl name glGetError: the library IS NOT THERE, the function is not", self.calm(250))

    def test_a_call_outside_a_frame_is_a_violation_and_does_nothing(self):
        self.unit.line("graphics errors 3")
        self.hand(100, "gl", "call", "glGetError")
        code, log, _ = self.waiting(250)
        self.assertEqual(self.violations(log), ["the graphics library was called outside the moment Qt hands the program (glGetError): it is called only between "
                                                "Qt's own drawing of a frame and its showing, on the thread of Qt's event loop"])
        self.assertIn("stand-in: try 1: gl call: it answers 0", log)       # not one of the three errors that wait in it
        self.assertIn("1 calls in all, 1 outside a frame", log)


class ThePictureInTheFace(faces.Faced):
    """The face alone, in its large view, with the keeper's part played by the made-up unit: the ring read, the unit's
    decoder driven by src/decode.c, the picture drawn by src/picture.c at the moment the made-up Qt hands it through the
    hook of src/face.c. The made-up car (the ring and its writer) lives with the face here ("car-with-face")."""

    DATA = faces.DuringAPhoneSession.DATA
    session_unit = faces.DuringAPhoneSession.session_unit
    working = faces.DuringAPhoneSession.working
    SIZE = (748, 856)

    def a_face(self, *lines: str, stage: int = 5, count: int = 10, car: tuple = (), before: tuple = (), looks: int = 40, stream: list | None = None,
               size: tuple = SIZE, code: int = 0, says: dict | None = None, every: int = 33, taken: bool = False) -> str:
        """A face that comes up, goes into its large view and looks 30 ms apart; a keeper that says it stands at that stage,
        has the ring and has the screen; a stream of `count` pictures of the large size from 700 ms on, one `every` so many
        ms. taken: something takes the pictures out of the ring as they come, so that its writer always finds room (in the
        car the keeper's guard declares the ring empty at every large picture; here the made-up player takes them)."""
        self.session_unit(*faces.TheLargeView.UP, *faces.TheLargeView.IN, *before, f"ticks {looks} 30", *car)
        self.working()
        unit = self.unit
        unit.line("car-with-face")
        unit.ring()
        if taken:
            unit.player()
        self.stream = stream or support.stream_of(*size, count)
        self.marks = [support.mark_of(support.as_given(picture)) for _, picture in self.stream]
        unit.pictures(*size, self.stream, every=every)
        unit.at(700, "stream", *size)
        for line in lines:
            unit.line(line)
        keeper = self.keeper = support.KeeperPlayed(unit)
        keeper.lives()
        keeper.says(**{"stage": stage, "build": 1, "phase": 3, "ring": 1, "session": 4, "owner": 3, **(says or {})})
        ended, log, _ = unit.start("--healthy-ms", "100")
        self.assertEqual(ended, code, log)
        return log

    def again(self) -> str:
        """One more face on the same unit, with everything as it was described: what the first left in the data folder is there."""
        ended, log, _ = self.unit.start("--healthy-ms", "100")
        self.assertEqual(ended, 0, log)
        return log

    def mark(self, part: str) -> bytes | None:
        """The mark of a part that ended a face (src/os.c), as it lies in the program's data folder; None when there is none."""
        path = self.unit.real(self.DATA + f"\\trying-{part}.txt")
        return path.read_bytes() if path.exists() else None

    def marks_left(self) -> dict[str, bytes | None]:
        return {part: self.mark(part) for part in ("decode", "draw", "touch") if self.mark(part) is not None}

    FAULT = (r"FAULT of kind c0000005 at [0-9A-Fa-f]+: the program ends itself here, so that the system does not take the fault "
             r"\(calls into the car's libraries at that moment: %s; libraries at work: %s\)")

    def given(self, log: str) -> list[int]:
        return [int(mark, 16) for mark in re.findall(r"decoder: picture \d+ is given in whole: .*? its mark is ([0-9a-f]{8})", log)]

    def drawn(self, log: str) -> list[tuple[int, int, int, int, int, str]]:
        """Every rectangle the made-up graphics library said was drawn: x, y, width, height, the mark, and what was wrong with it."""
        found = re.findall(r"graphics: frame \d+: one rectangle is drawn at (-?\d+),(-?\d+) of the surface, counted from its top left, (\d+) by (\d+): "
                           r"the picture with the mark ([0-9a-f]{8})(.*?)\r?\n", log)
        return [(int(x), int(y), int(w), int(h), int(mark, 16), rest) for x, y, w, h, mark, rest in found]

    def right(self, log: str) -> None:
        """Nothing broke a rule, nothing was out of order, and every rectangle was a whole picture of the stream's, in the stream's order."""
        self.assertNotIn("VIOLATION", log)
        self.assertNotIn("OUT OF ORDER", log)
        drawn = self.drawn(log)
        self.assertTrue(drawn, log)
        self.assertEqual({rest for *_, rest in drawn}, {", whole, brightness and colours"})
        places = [self.marks.index(mark) for *_, mark, _ in drawn]         # a mark that is no picture of the stream's fails here
        self.assertEqual(places, sorted(places))
        self.assertRegex(log, r"graphics: the program drew into (\d+) frames: \1 rectangles, \1 of them right, \d+ different pictures; \d+ calls in all, "
                              r"0 outside a frame; 0 settings were not as Qt had left them")

    def test_the_ring_is_decoded_and_the_newest_picture_drawn_at_the_moment_qt_hands_it(self):
        log = self.a_face("decoder", "graphics")
        self.right(log)
        # The decoder, as src/decode.c drives it: every picture of the ring given in whole, in order, and handed back.
        self.assertIn("picture: the ring is read, and what it carries is given to the unit's decoder", log)
        self.assertIn("decode: the decoder runs for 748 by 856 (decoded 752 by 864, 768 bytes a line, 864 lines); 2 buffers of 1048576 bytes in, 3 of 995328 out", log)
        self.assertEqual(self.given(log), self.marks)
        self.assertIn(f"stand-in: decoder: picture 1 is given in whole: {len(support.as_given(self.stream[0][1]))} bytes, its 3 units (7 8 5) each behind a start "
                      f"code; its mark is {self.marks[0]:08x}", log)
        self.assertEqual(len(re.findall(r"decoder: picture \d+ \(mark [0-9a-f]{8}\) is handed back", log)), len(self.marks))
        # What the program read of the first picture is that picture's brightness, every byte of it.
        first = support.brightness(self.marks[0], *self.SIZE)
        self.assertIn(f"decode: the first picture is out: 995328 bytes in the buffer from 0, and the sum of its brightness as read is "
                      f"{support.sum_of_words(first[:len(first) & ~3]):08x}", log)
        # The hook, as src/face.c ties it.
        tied = ['"the frame is drawn" of the view is tied to a function of the program\'s, to be called directly, on the thread that draws',
                "the answer of the tying is let go; the tie stays", "frame 1 is drawn (the program asked for it); the program's function is called before it is shown"]
        said = self.said(log)
        self.assertEqual([line for line in said if line in tied], tied)
        self.assertIn("face: Qt took it", log)
        frames, called, asked = map(int, re.search(r"qt: (\d+) frames were drawn, (\d+) of them with the program's function called; a new frame was asked for "
                                                   r"(\d+) times", log).groups())
        self.assertEqual(frames, called)
        self.assertGreaterEqual(asked, frames)
        # The drawing, as src/picture.c does it: where the program says it drew is where the library was told to draw, and the
        # last picture drawn is the stream's last.
        x, y = map(int, re.search(r"picture: the first picture is drawn, 748 by 856 at (-?\d+),(-?\d+) of a surface of 768 by 848; the graphics library says 0",
                                  log).groups())
        drawn = self.drawn(log)
        self.assertEqual({(dx, dy, w, h) for dx, dy, w, h, _, _ in drawn}, {(x, y, 748, 856)})
        self.assertEqual(drawn[-1][4], self.marks[-1])
        self.assertIn("stand-in: graphics: the program's corner part, 163 bytes of text, is taken", log)
        self.assertIn("stand-in: graphics: the program's two parts are put together", log)
        # The end, in the decoder's own order.
        self.assertIn("stand-in: decoder: every buffer is given back: loaded", log)
        self.assertIn("0 were not pictures a decoder can use; 0 calls were out of order", log)

    def test_a_stream_as_the_car_carried_it(self):
        # The high profile, the level 3.2, four pictures kept, 748 by 848 (no rows cut off below), a first picture of 43,679 bytes
        # and pictures of up to 18,802 after it; and in front of each picture eight bytes that are no time and do not go up.
        stream = support.stream_as_in_the_car(24, nought_for=4)
        self.assertEqual([len(picture) for _, picture in stream][:3], [43679, 398, 18802])
        log = self.a_face("decoder", "graphics", stream=stream, size=support.CAR_STREAM_SIZE, looks=60)
        self.right(log)
        self.assertIn("ring: the pictures are 748 by 848 (coded 752 by 848, profile 100, level 32)", log)
        self.assertIn("decode: the decoder runs for 748 by 848 (decoded 752 by 848, 768 bytes a line, 864 lines); 2 buffers of 1048576 bytes in, 3 of 995328 out", log)
        self.assertEqual(self.given(log), self.marks)
        self.assertEqual({(w, h) for _, _, w, h, _, _ in self.drawn(log)}, {(748, 848)})
        self.assertEqual(self.drawn(log)[-1][4], self.marks[-1])
        first = support.brightness(self.marks[0], 748, 848)
        self.assertIn(f"and the sum of its brightness as read is {support.sum_of_words(first[:len(first) & ~3]):08x}", log)
        if BOTH_WORDS_ARE_HANDED_ON:
            # Each picture comes back with the two words it was given with, in the order it was given: not in the order of those words.
            words = [(int(low, 16), int(high, 16)) for low, high in re.findall(r"with the two words it was given with, ([0-9a-f]{8}) and ([0-9a-f]{8})", log)]
            self.assertEqual(words, [(time & 0xFFFFFFFF, time >> 32) for time, _ in stream])
            self.assertNotEqual(words, sorted(words))

    @unittest.skipUnless(THE_FACE_GIVES_THE_NOTICE, "src/face.c and src/touch.c as they stand here leave the notice of a press to the keeper")
    def test_the_face_gives_the_notice_of_a_press_the_keeper_found(self):
        # The keeper's word of a press (the finger, the time, and last the count) stands behind its status; the face, at stage
        # six, gives the car's touch library the notice of it and writes back how many it gave and what the library answered.
        self.session_unit(*faces.TheLargeView.UP, *faces.TheLargeView.IN, "ticks 40 30")
        self.working()
        unit = self.unit
        unit.line("car-with-face")
        phone_program = PP(unit, session=4, word=3, owner=3, touch_thread=True)
        phone_program.phone()
        unit.line("touch-library")
        unit.at(600, "finger", 1, "down", 100, 500, "stamp", 1000)
        keeper = support.KeeperPlayed(unit)
        keeper.lives()
        keeper.says(stage=6, build=1, phase=3, session=4, owner=3)
        keeper.press(900, finger=1, time=1000, count=1)
        unit.hand(1, 1300, "open", "memory", support.Face.NAME, 0x100)
        unit.hand(1, 1300, "view", support.Face.NAME, "read")
        unit.hand(1, 1300, "peek", support.Face.NAME, support.Face.NOTICED)
        unit.hand(1, 1300, "peek", support.Face.NAME, support.Face.NOTICE_ANSWER)
        code, log, _ = unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.assertNotIn("VIOLATION", log)
        for line in ("touch: the face follows the keeper's word of a press from now on",
                     "touch: this program had none of the library's one object; made one, and the library has it",
                     "stand-in: touch-library: a notice is given: 1 fingers, the first 1, the time 1000; it is sent to the phone program",
                     "stand-in: phone: is sent a touch for the notice: down at 90,76",
                     "touch: the notice of a press is given: finger 1, kept with the time 1000; the car's library answers 0"):
            self.assertIn(line, log)
        self.assertEqual(re.findall(r"try 1: peek RIDGE_PHONE_1 7[8c]: ([0-9a-f]+)", log), ["1", "0"])
        self.assertIn("touch-library: its one object was made 1 times; 1 notices were sent to the phone program, 0 refused, 0 kept for want of one", log)

    def test_a_decoder_and_a_qt_that_do_everything_the_other_way(self):
        # The lines, the rows and the place in the buffer are the decoder's to say; a picture does not fit a buffer of input;
        # each buffer is answered "try later" once; Qt leaves the first list of corners on, and two errors of its own behind.
        log = self.a_face("decoder line-more 32 rows-more 16 offset 64 in-bytes 128 later 1 in 3 out 2", "graphics corners-on errors 2")
        self.right(log)
        self.assertIn("decode: the decoder runs for 748 by 856 (decoded 752 by 864, 800 bytes a line, 880 lines); 3 buffers of 128 bytes in, 2 of 1056064 out", log)
        self.assertEqual(self.given(log), self.marks)
        first = support.brightness(self.marks[0], *self.SIZE)
        self.assertIn(f"decode: the first picture is out: 1056000 bytes in the buffer from 64, and the sum of its brightness as read is "
                      f"{support.sum_of_words(first[:len(first) & ~3]):08x}", log)
        self.assertIn('stand-in: decoder: answers "try later" to a buffer of input', log)
        self.assertIn("; the graphics library says 0", log)                # the errors someone else left were taken out first

    def test_at_stage_four_the_ring_is_decoded_and_nothing_is_drawn(self):
        log = self.a_face("decoder", "graphics", stage=4)
        self.assertNotIn("VIOLATION", log)
        self.assertEqual(self.given(log), self.marks)
        self.assertNotIn("asking Qt to call this program", log)
        self.assertEqual(self.drawn(log), [])
        self.assertIn("stand-in: graphics: the program drew into 0 frames: 0 rectangles, 0 of them right, 0 different pictures; 0 calls in all, 0 outside a frame", log)

    def test_what_the_program_does_when_a_part_is_not_there_or_says_no(self):
        cases = {
            "decoder refuses": "decode: the unit did not give this program a decoder: 80001000 (the car's own player may have the only one)",
            "decoder\ndecoder-lacks OMX_GetHandle": "decode: the decoder library has no OMX_GetHandle: the decoder is not used",
            "decoder\ngraphics no-pictures": "picture: the graphics library gave no pictures to draw from",
            "decoder\ngraphics refuses-part colour": "picture: the graphics library does not take this program's colour part: made up: the description says this part "
                                                     "is not taken",
            "decoder\ngraphics refuses-link": "picture: the graphics library could not put this program's two parts together",
            "decoder\ngraphics\ngraphics-lacks glDrawArrays": "picture: the graphics library has no glDrawArrays: nothing is drawn",
            "decoder\ngraphics\nqt-refuses-tie": "face: Qt did not take it: no picture of the phone's is drawn",
            "decoder\ngraphics\nqt-lacks afterRendering": "face: the car's Qt has no ?afterRendering@QQuickWindow@@QAAXXZ: no picture of the phone's is drawn",
        }
        for lines, said in cases.items():
            with self.subTest(lines=lines):
                self.setUp()
                log = self.a_face(*lines.split("\n"), count=4, looks=30)
                self.assertIn(said, log)
                self.assertNotIn("VIOLATION", log)
                self.assertNotIn("OUT OF ORDER", log)
                self.assertEqual(self.drawn(log), [])
                if "qt-refuses-tie" in lines:
                    self.assertIn("stand-in: qt: the tying is refused: the description says so", log)
                    self.assertIn("stand-in: qt: Qt lets go of the thing it was handed: its function is called with 0", log)
                    self.assertIn("of them with the program's function called", log)
                    self.assertRegex(log, r"qt: \d+ frames were drawn, 0 of them with the program's function called")

    def test_a_decoder_that_keeps_its_own_order_and_one_that_says_errors(self):
        log = self.a_face("decoder refuses-order error-at 3 80001009", "graphics")
        self.right(log)
        self.assertIn('decode: the decoder did not take "pictures out as they are decoded": each may come a picture late', log)
        self.assertEqual(self.given(log), self.marks)
        self.assertEqual(len(re.findall(r"decoder: picture \d+ \(mark [0-9a-f]{8}\) is handed back", log)), len(self.marks) - 1)   # the last waits for a next
        self.assertEqual(self.drawn(log)[-1][4], self.marks[-2])
        self.assertIn(f"decode: the decoder is let go: {len(self.marks)} pictures given, {len(self.marks) - 1} decoded, 1 errors", log)
        self.setUp()
        log = self.a_face("decoder error-at 3 80001005", "graphics", count=5, looks=30)       # the one error the program passes over
        self.assertIn("decode: the decoder is let go: 5 pictures given, 5 decoded, 0 errors", log)

    def test_a_setting_that_is_not_put_back_is_a_violation_each_by_its_name(self):
        # For one frame each, the made-up Qt leaves one setting changed inside the frame, as a program would that did not put
        # it back. (No stream: the program itself draws nothing here.)
        leaves = ("where", "program", "buffer", "unit", "picture", "rows", "corners", "test", "qts-picture")
        self.session_unit(*faces.TheLargeView.UP, "frame", *(f"frame leaves {what}" for what in leaves), "ticks 2 30")
        self.working()
        self.unit.line("graphics")
        code, log, _ = self.unit.start("--healthy-ms", "100")
        said = [line[len("stand-in: VIOLATION: "):].rstrip() for line in log.splitlines() if line.startswith("stand-in: VIOLATION: ")]
        after = "after the program's drawing "
        self.assertEqual(said, [
            after + "where the drawing goes on the surface was not as Qt had left it: it was 0 and is 1",
            after + "where the drawing goes on the surface was not as Qt had left it: it was 0 and is 2",
            after + "where the drawing goes on the surface was not as Qt had left it: it was 300 and is 3",
            after + "where the drawing goes on the surface was not as Qt had left it: it was 350 and is 4",
            after + "the program in use was not as Qt had left it: it was 4d and is 7d1",
            after + "the buffer of corners was not as Qt had left it: it was 5 and is 0",
            after + "the active picture unit was not as Qt had left it: it was 84c2 and is 84c0",
            after + "the picture a unit holds was not as Qt had left it: it was 21 and is bb9",
            after + "how rows of bytes are counted was not as Qt had left it: it was 4 and is 1",
            after + "whether a list of corners is on was not as Qt had left it: it was 0 and is 1",
            after + "the mixing of colours was not as Qt had left it: it was 1 and is 0",
            "the program changed how a picture is drawn from, of a picture of Qt's own (33) while it had the graphics library"])
        self.assertIn("stand-in: qt: frame 1 is drawn (the description says so)", log)
        self.assertIn("stand-in: qt: 10 frames were drawn, 0 of them with the program's function called; a new frame was asked for 0 times", log)
        self.assertIn("0 outside a frame; 11 settings were not as Qt had left them", log)

    def test_the_tying_holds_its_nine_words_to_what_qt_looks_at_and_a_frame_is_asked_for_on_qts_own_thread(self):
        # A hand ties in the program's place, each time with one word wrong; then it asks for a new frame from its own thread.
        self.session_unit(*faces.TheLargeView.UP, "ticks 25 30")
        self.working()
        self.unit.line("car-with-face")
        self.unit.line("graphics")
        for i, wrong in enumerate(("signal", "class", "sender", "form")):
            self.unit.hand(1, 500 + 20 * i, "qt", "tie", wrong)
        self.unit.hand(1, 600, "qt", "update")
        code, log, _ = self.unit.start("--healthy-ms", "100")
        refused = [line[len("the tying is refused: "):] for line in self.said(log) if line.startswith("the tying is refused: ")]
        self.assertEqual(refused, ['the signal is not named by the two words Qt looks for: the address of its own function for "the frame is drawn", and nought',
                                   "the description is not the one of the view's class", "the sender is not the view",
                                   "the thing to call is not in Qt's own form: a count of one, and a function"])
        self.assertEqual(len(re.findall(r"qt: Qt lets go of the thing it was handed: its function is called with 0", log)), 3)   # the fourth still had a count
        self.assertEqual(len(re.findall(r"try 1: qt: Qt calls the hand's function with 0", log)), 3)
        self.assertEqual(len(re.findall(r"try 1: qt tie \w+: the answer is nought", log)), 4)
        self.assertEqual([line[len("stand-in: VIOLATION: "):].rstrip() for line in log.splitlines() if line.startswith("stand-in: VIOLATION: ")],
                         ["Qt was asked for a new frame on another thread than the one that runs its event loop: the car's Qt keeps its list of windows and its "
                          "timer for that thread alone"])

    # ---- a part that faults is left out by the next face (src/os.c, the marks) ----

    def test_a_face_that_ends_in_order_leaves_no_mark(self):
        log = self.a_face("decoder", "graphics")
        self.right(log)
        self.assertEqual(self.marks_left(), {})
        self.assertEqual({picture.get("fout") for picture in self.pictures(log) if "keep" in picture}, {0})

    def test_a_fault_while_the_decoder_takes_a_picture_leaves_the_decoders_mark_and_the_next_face_leaves_the_decoder_out(self):
        log = self.a_face("decoder fault-at 1", "graphics", code=3)
        self.assertIn("stand-in: decoder: while picture 1 is taken, something inside the library faults, as the description has it", log)
        self.assertRegex(log, self.FAULT % ("1", "1"))                   # the thread that gives pictures was inside the decoder's library
        self.assertEqual(self.marks_left(), {"decode": b"began\r\n"})
        log = self.again()                                               # the same decoder, which would fault again at its first picture
        self.assertIn("picture: the unit's decoder ended this program the last time it was asked (its mark stands): it is left out until a plan begins the "
                      "keeper anew", log)
        self.assertNotIn("FAULT", log)
        self.assertNotIn("stand-in: decoder: the library is told to begin", log)     # not one call into it
        self.assertIn("stand-in: decoder: a decoder was given 0 times; 0 pictures were given in whole, 0 handed back", log)
        self.assertEqual(self.drawn(log), [])
        self.assertEqual({picture.get("fout") for picture in self.pictures(log) if "keep" in picture}, {1})
        self.assertEqual(self.marks_left(), {"decode": b"began\r\n"})    # it stands until a plan begins the keeper anew

    def test_a_fault_on_the_decoders_own_thread_leaves_the_decoders_mark_too(self):
        # No thread of the program's is inside a library of the car's at that moment: the mark goes by which library was at work.
        log = self.a_face("decoder fault-out 1", "graphics", code=3)
        self.assertIn("something inside the library faults on the decoder's own thread", log)
        self.assertRegex(log, self.FAULT % ("0", "1"))
        self.assertEqual(self.marks_left(), {"decode": b"began\r\n"})

    def test_a_fault_in_the_drawing_leaves_the_drawings_mark_and_the_next_face_decodes_and_does_not_draw(self):
        # Two pictures: both are long decoded when the fifth rectangle is drawn, so that the drawing alone is inside a library.
        log = self.a_face("decoder", "graphics fault-at 5", count=2, code=3)
        self.assertIn("stand-in: graphics: at rectangle 5 something inside the library faults, as the description has it", log)
        self.assertRegex(log, self.FAULT % ("4", "1"))
        self.assertEqual(self.marks_left(), {"draw": b"began\r\n"})
        log = self.again()
        self.assertIn("face: the drawing of the phone's picture ended this program the last time (its mark stands): it is left out until a plan begins the "
                      "keeper anew", log)
        self.assertNotIn("FAULT", log)
        self.assertEqual(self.given(log), self.marks)                    # the decoder is driven as before
        self.assertEqual(self.drawn(log), [])
        self.assertNotIn("asking Qt to call this program", log)
        self.assertEqual({picture.get("fout") for picture in self.pictures(log) if "keep" in picture and picture.get("fdec")}, {2})

    @unittest.skipUnless(THE_FACE_GIVES_THE_NOTICE, "src/face.c and src/touch.c as they stand here leave the notice of a press to the keeper")
    def test_a_fault_in_the_touch_library_leaves_its_mark_and_the_next_face_gives_no_notice(self):
        self.session_unit(*faces.TheLargeView.UP, *faces.TheLargeView.IN, "ticks 40 30")
        self.working()
        unit = self.unit
        unit.line("car-with-face")
        phone_program = PP(unit, session=4, word=3, owner=3, touch_thread=True)
        phone_program.phone()
        unit.line("touch-library faults")
        unit.at(600, "finger", 1, "down", 100, 500, "stamp", 1000)
        keeper = support.KeeperPlayed(unit)
        keeper.lives()
        keeper.says(stage=6, build=1, phase=3, session=4, owner=3)
        keeper.press(900, finger=1, time=1000, count=1)
        unit.hand(1, 1300, "open", "memory", support.Face.NAME, 0x100)
        unit.hand(1, 1300, "view", support.Face.NAME, "read")
        unit.hand(1, 1300, "peek", support.Face.NAME, support.Face.NOTICED)
        unit.hand(1, 1300, "peek", support.Face.NAME, support.Face.NOTICE_ANSWER)
        code, log, _ = unit.start("--healthy-ms", "100")
        self.assertEqual(code, 3, log)
        self.assertIn("stand-in: touch-library: a notice is given, and something inside the library faults, as the description has it", log)
        self.assertRegex(log, self.FAULT % ("8", "0"))
        self.assertEqual(self.marks_left(), {"touch": b"began\r\n"})
        log = self.again()
        self.assertIn("touch: the car's library ended this program the last time a notice was given (its mark stands): none is given until a plan begins the "
                      "keeper anew", log)
        self.assertNotIn("FAULT", log)
        self.assertNotIn("stand-in: touch-library: a notice is given", log)
        # The keeper is told that the notice was left out: one press answered, with the word for "left out".
        self.assertEqual(re.findall(r"try 1: peek RIDGE_PHONE_1 7[8c]: ([0-9a-f]+)", log), ["1", "fffffffe"])
        self.assertEqual({picture.get("fout") for picture in self.pictures(log) if "keep" in picture}, {4})

    # ---- what is drawn, and what the picture file is told of it ----

    def test_the_picture_file_is_told_that_the_phones_picture_shows_only_while_it_is_on_the_newest_frame(self):
        log = self.a_face("decoder", "graphics")
        told = [picture.get("fshow") for picture in self.pictures(log) if "keep" in picture]
        self.assertEqual(told[0], 0, told)                               # before the first picture has been drawn
        self.assertEqual(told[-1], 1, told)
        self.assertEqual(told, sorted(told))                             # and once it shows, it shows for as long as it is drawn

    def test_the_picture_is_drawn_only_while_the_phone_draws_for_the_program(self):
        # The keeper waits for the screen: what is in the ring is not for this program. Nothing is given to the unit's decoder (it
        # is the car's own player's to use then), and nothing is drawn.
        log = self.a_face("decoder", "graphics", says={"phase": 2})
        self.assertNotIn("VIOLATION", log)
        self.assertEqual(self.given(log), [])
        self.assertIn("stand-in: decoder: a decoder was given 0 times; 0 pictures were given in whole, 0 handed back", log)
        self.assertEqual(self.drawn(log), [])
        self.assertEqual({picture.get("fshow") for picture in self.pictures(log) if "keep" in picture}, {0})

    def test_when_the_phone_stops_drawing_for_the_program_the_picture_goes_from_the_screen(self):
        # At 1500 ms the keeper says it waits for the screen again (the view is still up): the next frame Qt draws is the
        # program's own picture alone, and the picture file is told so, so that a touch is the program's own again.
        self.session_unit(*faces.TheLargeView.UP, *faces.TheLargeView.IN, "ticks 60 30")
        self.working()
        unit = self.unit
        unit.line("car-with-face")
        unit.ring()
        self.stream = support.stream_of(*self.SIZE, 10)
        self.marks = [support.mark_of(support.as_given(picture)) for _, picture in self.stream]
        unit.pictures(*self.SIZE, self.stream, every=33)
        unit.at(700, "stream", *self.SIZE)
        unit.line("decoder")
        unit.line("graphics")
        keeper = support.KeeperPlayed(unit)
        keeper.lives()
        keeper.says(stage=6, build=1, phase=3, ring=1, session=4, owner=3)
        keeper.says(1500, phase=2)
        code, log, _ = unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.right(log)
        told = [(picture.get("kphase"), picture.get("fshow")) for picture in self.pictures(log) if "keep" in picture]
        self.assertIn((3, 1), told)
        self.assertEqual(told[-1], (2, 0), told)
        # After the keeper's word a frame was drawn that the program put nothing on: Qt drew more frames than have the picture.
        frames = int(re.search(r"stand-in: qt: (\d+) frames were drawn", log).group(1))
        with_the_picture = int(re.search(r"stand-in: graphics: the program drew into (\d+) frames", log).group(1))
        self.assertGreater(frames, with_the_picture, log)

    def test_a_decoder_that_hands_nothing_back_is_asked_about_and_its_old_picture_is_not_drawn(self):
        # The decoder takes what fits its buffers and hands nothing back; the keeper's own count of pictures in the ring goes on.
        # The face asks the keeper to have the stream begun anew (the word behind the words of a press), and draws nothing.
        self.session_unit(*faces.TheLargeView.UP, *faces.TheLargeView.IN, "ticks 110 30")
        self.working()
        unit = self.unit
        unit.line("car-with-face")
        unit.ring()
        self.stream = support.stream_of(*self.SIZE, 60)
        unit.pictures(*self.SIZE, self.stream, every=33)
        unit.at(700, "stream", *self.SIZE)
        unit.line("decoder stuck")
        unit.line("graphics")
        keeper = support.KeeperPlayed(unit)
        keeper.lives()
        keeper.says(stage=5, build=1, phase=3, ring=1, session=4, owner=3)
        unit.at(700, "own", support.Face.NAME, f"{support.Face.STATUS + 4 * support.Face.STATUS_WORDS.index('pictures'):x}", "counts", 33)
        unit.hand(1, 3600, "open", "memory", support.Face.NAME, 0x100)
        unit.hand(1, 3600, "view", support.Face.NAME, "read")
        unit.hand(1, 3600, "peek", support.Face.NAME, 0x80)
        code, log, _ = unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.assertNotIn("VIOLATION", log)
        self.assertIn("picture: the keeper is asked to have the stream begun anew: the decoder did not take a picture", log)
        self.assertIn("face: sixty pictures have come in the ring and the decoder has handed back none of them: the phone's picture is not drawn until it does", log)
        self.assertEqual(self.drawn(log), [])
        asked = int(re.search(r"try 1: peek RIDGE_PHONE_1 80: ([0-9a-f]+)", log).group(1), 16)
        self.assertGreaterEqual(asked, 1, log)
        self.assertLessEqual(asked, 2, log)                              # not more often than every three seconds
        self.assertEqual({picture.get("fshow") for picture in self.pictures(log) if "keep" in picture}, {0})

    def test_an_old_picture_is_not_drawn_as_the_phones_when_the_phone_draws_for_the_program_again(self):
        # Ten pictures are shown; at 1500 ms the keeper says it waits for the screen, and at 2300 ms that the phone draws for
        # the program again. No picture comes after that: what the decoder gave before is an old picture, and nothing is drawn.
        self.session_unit(*faces.TheLargeView.UP, *faces.TheLargeView.IN, "ticks 110 30")
        self.working()
        unit = self.unit
        unit.line("car-with-face")
        unit.ring()
        self.stream = support.stream_of(*self.SIZE, 10)
        self.marks = [support.mark_of(support.as_given(picture)) for _, picture in self.stream]
        unit.pictures(*self.SIZE, self.stream, every=33)
        unit.at(700, "stream", *self.SIZE)
        unit.line("decoder")
        unit.line("graphics")
        keeper = support.KeeperPlayed(unit)
        keeper.lives()
        keeper.says(stage=6, build=1, phase=3, ring=1, session=4, owner=3)
        keeper.says(1500, phase=2)
        keeper.says(2300, phase=3)
        code, log, _ = unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.right(log)                                              # what was drawn before 1500 ms was right
        told = [(picture.get("kphase"), picture.get("fshow")) for picture in self.pictures(log) if "keep" in picture]
        self.assertIn((3, 1), told)
        self.assertIn((2, 0), told)
        after = told[max(i for i, t in enumerate(told) if t[0] == 2) + 1:]
        self.assertTrue(after, told)
        self.assertEqual(set(after), {(3, 0)}, told)                 # the phone draws for the program again, and no picture is shown

    def test_the_streams_first_picture_is_not_missed_when_it_comes_right_after_the_keepers_word(self):
        # The picture file asks every half second in the car, and the face's own look at the keeper is that seldom. The keeper
        # says that the phone is asked ten milliseconds before the stream's first picture, the only one with its parameter sets:
        # the ring's reader goes by the keeper's word as it stands at that moment, and misses nothing.
        self.session_unit(*faces.TheLargeView.UP, *faces.TheLargeView.IN, "ticks 8 500")
        self.working()
        unit = self.unit
        unit.line("car-with-face")
        unit.ring()
        self.stream = support.stream_of(*self.SIZE, 10)
        self.marks = [support.mark_of(support.as_given(picture)) for _, picture in self.stream]
        unit.pictures(*self.SIZE, self.stream, every=33)
        unit.at(1410, "stream", *self.SIZE)
        unit.line("decoder")
        unit.line("graphics")
        keeper = support.KeeperPlayed(unit)
        keeper.lives()
        keeper.says(stage=5, build=1, phase=2, ring=1, session=4, owner=0)
        keeper.says(1400, phase=3, owner=3)
        code, log, _ = unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.assertNotIn("VIOLATION", log)
        self.assertEqual(self.given(log), self.marks)                # every picture, the first among them
        self.assertNotIn("the keeper is asked to have the stream begun anew", log)
        self.assertTrue(self.drawn(log), log)

    def test_the_decoder_is_let_go_by_the_clock_when_the_phone_draws_for_the_program_no_more(self):
        # Ten pictures are decoded; then the keeper says that the phone draws for the program no more, and nothing comes in the
        # ring after that. Two seconds later the face's decoder is let go: the unit's decoder is the car's own player's to use.
        self.session_unit(*faces.TheLargeView.UP, *faces.TheLargeView.IN, "ticks 140 30")
        self.working()
        unit = self.unit
        unit.line("car-with-face")
        unit.ring()
        self.stream = support.stream_of(*self.SIZE, 10)
        self.marks = [support.mark_of(support.as_given(picture)) for _, picture in self.stream]
        unit.pictures(*self.SIZE, self.stream, every=33)
        unit.at(700, "stream", *self.SIZE)
        unit.line("decoder")
        unit.line("graphics")
        keeper = support.KeeperPlayed(unit)
        keeper.lives()
        keeper.says(stage=5, build=1, phase=3, ring=1, session=4, owner=3)
        keeper.says(1500, phase=0, owner=0)
        code, log, _ = unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.assertNotIn("VIOLATION", log)
        self.assertNotIn("OUT OF ORDER", log)
        lines = log.splitlines()
        let_go = next((i for i, line in enumerate(lines) if "picture: the phone has not drawn for the program for two seconds: the decoder is let go" in line), None)
        self.assertIsNotNone(let_go, log)
        at = float(re.match(r"\s*(\d+\.\d+)", lines[let_go]).group(1))
        self.assertGreaterEqual(at, 3.4, lines[let_go])              # two seconds after 1.5 s, by the clock
        self.assertLess(at, 4.6, lines[let_go])
        self.assertIn("stand-in: decoder: every buffer is given back: loaded", log)


    # ---- the stream of the first visit ----
    #
    # What the first visit with version 0.8.0 showed and no run at the desk had (test T-0018): a phone that sends some fifty
    # pictures a second, for as long as it is connected, into a decoder whose memory for pictures is slow to read. The
    # program copied every picture out, a byte at a time, and handed its buffer back only then; the decoder stood still
    # meanwhile, the ring ran over, and the stream was lost every few seconds. Here: the made-up decoder's memory is slow to
    # read ("slow-read"), and the made-up phone draws as fast.

    #: A picture of 748 by 848 lies in 240 pages of the decoder's memory: at 620 microseconds a page a copy takes some 150 ms,
    #: which is what the car's took a byte at a time, and seven times as long as the phone takes over a picture here.
    SLOW = "decoder slow-read 620"

    def let_go(self, log: str) -> tuple[int, int, int, int, int]:
        """What the program said when it let the decoder go: given, decoded, errors, copied out, passed over."""
        found = re.search(r"decode: the decoder is let go: (\d+) pictures given, (\d+) decoded, (\d+) errors \((\d+) copied out, (\d+) passed over\)", log)
        self.assertIsNotNone(found, log[-3000:])
        return tuple(map(int, found.groups()))

    def test_fifty_pictures_a_second_into_a_decoder_whose_memory_is_slow_to_read(self):
        # Close to five seconds of a stream as the car carried it, a picture every 20 ms. (240 pictures: the made-up stream
        # has 250 that differ from each other.)
        stream = support.stream_as_in_the_car(240, nought_for=4)
        self.assertEqual(len({picture for _, picture in stream}), 240)
        log = self.a_face(self.SLOW, "graphics", stream=stream, size=support.CAR_STREAM_SIZE, looks=230, every=20, taken=True)
        self.right(log)
        # Every picture of the stream reached the decoder, in its order, and came back: none was lost on the way in.
        self.assertEqual(self.given(log), self.marks)
        self.assertEqual(len(re.findall(r"decoder: picture \d+ \(mark [0-9a-f]{8}\) is handed back", log)), len(self.marks))
        self.assertNotIn("begun anew", log)
        self.assertNotIn("had to begin anew", log)
        self.assertNotIn("did not take a picture", log)
        # The decoder had its buffers back whether or not a picture was copied: of the pictures it handed back, the program
        # copied out the newest and passed the others over.
        given, decoded, errors, copied, passed = self.let_go(log)
        self.assertEqual((given, decoded, errors), (240, 240, 0))
        self.assertEqual(copied + passed, 240)
        self.assertGreater(passed, 150, log[-3000:])                 # a copy takes seven pictures' time
        self.assertGreater(copied, 15, log[-3000:])
        # The ring's reader is more urgent than the copying, and the copying more urgent than ordinary work.
        self.assertIn("stand-in: unit: a thread of the program sets its urgency to 249", log)
        self.assertIn("stand-in: unit: a thread of the program sets its urgency to 250", log)
        # What was drawn was never an older picture than one drawn before it (right(), above), the picture the phone drew last
        # is the one that stays, and it was read out of the slow memory whole.
        drawn = self.drawn(log)
        self.assertEqual(drawn[-1][4], self.marks[-1])
        self.assertGreater(len({mark for *_, mark, _ in drawn}), 15)
        pages, each = map(int, re.search(r"decoder: its memory for pictures is slow to read: the program reached into (\d+) pages of it, each (\d+) "
                                         r"microseconds the first time\r?\n", log).groups())
        self.assertEqual(each, 620)
        self.assertGreaterEqual(pages, copied * 238)
        # The log's account of where the pictures go, every five seconds at first: nothing lay long in the ring, and the
        # reader was never gone round.
        accounts = re.findall(r"picture: in (\d+) s: (\d+) pictures came \((\d+) kB\), (\d+) given to the decoder, (\d+) handed back, (\d+) copied out "
                              r"\((\d+) ms each; (\d+) the longest so far\), (\d+) passed over, (\d+) drawn; the reader lay (\d+) kB behind at most and was "
                              r"gone round (\d+) times; the longest wait for the decoder so far (\d+) ms; (\d+) errors, (\d+) refused", log)
        self.assertTrue(accounts, log[-3000:])
        seconds, came, _, to_decoder, back, out, each_ms, _, over, on_screen, behind, round_, waited, wrong, refused = map(int, accounts[0])
        self.assertEqual(seconds, 5)
        self.assertGreater(came, 150)
        self.assertLessEqual(came - to_decoder, 1)
        self.assertLessEqual(to_decoder - back, 12)
        self.assertIn(back - (out + over), (0, 1, 2))                # when the line is written one may be being copied, and one may wait
        self.assertGreaterEqual(each_ms, 120)
        self.assertGreater(on_screen, 40)
        self.assertLess(behind, 100)
        self.assertEqual((round_, wrong, refused), (0, 0, 0))
        self.assertLess(waited, 200)

    def test_the_last_picture_of_a_burst_is_the_one_that_stays(self):
        # Twelve pictures two ms apart, and then the phone's picture stands still: of a run that comes faster than a copy
        # takes, most are passed over, and the last is copied out and drawn all the same: nothing newer comes to pass it over.
        log = self.a_face(self.SLOW, "graphics", count=12, looks=60, every=2)
        self.right(log)
        self.assertEqual(self.given(log), self.marks)
        given, decoded, errors, copied, passed = self.let_go(log)
        self.assertEqual((given, decoded, errors), (12, 12, 0))
        self.assertEqual(copied + passed, 12)
        self.assertGreaterEqual(passed, 4, log[-3000:])
        self.assertEqual(self.drawn(log)[-1][4], self.marks[-1])

    def test_a_buffer_the_decoder_does_not_take_back_is_handed_back_again(self):
        # Every second buffer the program hands back is answered "try later" and not taken. The program keeps such a buffer and
        # hands it back again at its next look: every picture is decoded and drawn all the same, and at the end the decoder has
        # all of its buffers but the one or two the program may rightly have.
        log = self.a_face("decoder back-later 2", "graphics", count=24, looks=60)
        self.right(log)
        self.assertEqual(self.given(log), self.marks)
        self.assertEqual(len(re.findall(r"decoder: picture \d+ \(mark [0-9a-f]{8}\) is handed back", log)), len(self.marks))
        self.assertEqual(self.drawn(log)[-1][4], self.marks[-1])
        self.assertIn('stand-in: decoder: answers "try later" to a buffer for output handed back, and does not take it', log)
        self.assertRegex(log, r"decode: the decoder answered 80001011 to a buffer handed back: it is handed back again at the next look \(1 such answers so far\)")
        backs, refused, with_the_program = map(int, re.search(r'decoder: of (\d+) buffers for output handed back it answered "try later" to (\d+); (\d+) are with '
                                                              r"the program as it ends", log).groups())
        self.assertGreaterEqual(refused, 10)
        self.assertEqual(backs, 2 * refused + (backs % 2))

    def test_a_picture_that_lies_at_no_multiple_of_four_is_copied_out_whole(self):
        # The copy reads a word at a time at addresses that are multiples of four (rt/mem.c). Here every row of a picture
        # begins at another distance from one: 771 bytes a line, from the sixth byte of the buffer.
        log = self.a_face("decoder line-more 3 offset 6", "graphics")
        self.right(log)
        self.assertIn("771 bytes a line", log)
        self.assertEqual(self.given(log), self.marks)
        first = support.brightness(self.marks[0], *self.SIZE)
        self.assertIn(f"and the sum of its brightness as read is {support.sum_of_words(first[:len(first) & ~3]):08x}", log)
        self.assertEqual(self.drawn(log)[-1][4], self.marks[-1])

    def test_the_decoders_memory_is_read_by_words_and_never_by_the_plain_copy(self):
        # What no made-up unit can show is what a read costs in the car: there a byte costs what a word does. So the source
        # itself is held to it: decode.c copies with the copy by words and holds no plain copy at all; and the program for
        # the unit, as the compiler made it, reads and writes eight words at a go in that copy.
        source = (support.REPO / "app" / "src" / "decode.c").read_text(encoding="utf-8")
        self.assertNotIn("memcpy(", source)
        self.assertEqual(source.count("mem_copy_words("), 3)         # a picture given in; the brightness and the colours copied out
        made = support.unit_code_of("rt/mem.c", "mem_copy_words")
        loads = re.findall(r"\bldm(?:ia)?(?:\.w)?\s+\w+!, \{([^}]*)\}", made)
        stores = re.findall(r"\bstm(?:ia)?(?:\.w)?\s+\w+!, \{([^}]*)\}", made)
        self.assertTrue(any(len(regs.split(",")) == 8 for regs in loads), made)
        self.assertTrue(any(len(regs.split(",")) == 8 for regs in stores), made)


    def test_a_picture_that_is_still_being_copied_when_the_phone_is_asked_again_is_an_old_one(self):
        # Three pictures, and a copy that takes close to half a second. While the first is being copied the keeper says that
        # the phone draws for the program no more, and then that it was asked again. Nothing comes in the ring after that.
        # The copy that was under way, and the one of the newest picture that waited behind it, come to their ends after the
        # asking: both are of the stream before it, and neither is shown.
        self.session_unit(*faces.TheLargeView.UP, *faces.TheLargeView.IN, "ticks 85 30")
        self.working()
        unit = self.unit
        unit.line("car-with-face")
        unit.ring()
        self.stream = support.stream_of(*self.SIZE, 3)
        self.marks = [support.mark_of(support.as_given(picture)) for _, picture in self.stream]
        unit.pictures(*self.SIZE, self.stream, every=33)
        unit.at(700, "stream", *self.SIZE)
        unit.line("decoder slow-read 2000")
        unit.line("graphics")
        keeper = support.KeeperPlayed(unit)
        keeper.lives()
        keeper.says(stage=5, build=1, phase=3, ring=1, session=4, owner=3)
        keeper.says(900, phase=2)
        keeper.says(1000, phase=3)
        code, log, _ = unit.start("--healthy-ms", "100")
        self.assertEqual(code, 0, log)
        self.assertNotIn("VIOLATION", log)
        self.assertNotIn("OUT OF ORDER", log)
        self.assertEqual(self.given(log), self.marks)
        given, decoded, errors, copied, passed = self.let_go(log)
        self.assertEqual((given, decoded, errors, copied, passed), (3, 3, 0, 2, 1))   # the first and the newest copied, the one between passed over
        self.assertEqual(self.drawn(log), [])                        # and not one of them drawn
        told = [(picture.get("kphase"), picture.get("fshow")) for picture in self.pictures(log) if "keep" in picture]
        self.assertIn((3, 0), told)
        self.assertNotIn((3, 1), told)

    def test_a_stream_that_never_holds_is_asked_for_again_and_again_and_never_given_up(self):
        # A decoder that takes its first pictures and then nothing more, for fifty seconds of a stream. The face asks the keeper
        # to have the stream begun anew: at once, then every three seconds, six times in all; and from there on every half
        # minute, for as long as it lasts. (Version 0.8.0 asked six times and never again: the picture was gone until the
        # program was started anew, test T-0018.) Then the phone does not draw for the program for six seconds, as when the
        # large view is left: what is asked after such a pause is asked with a new count, at once.
        self.session_unit(*faces.TheLargeView.UP, *faces.TheLargeView.IN, "ticks 2060 30")
        self.working()
        unit = self.unit
        unit.line("car-with-face")
        unit.ring()
        self.stream = support.stream_of(*self.SIZE, 250) + support.stream_of(*self.SIZE, 250)[1:]
        unit.pictures(*self.SIZE, self.stream, every=100)
        unit.at(700, "stream", *self.SIZE)
        unit.line("decoder stuck")
        unit.line("graphics")
        keeper = support.KeeperPlayed(unit)
        keeper.lives()
        keeper.says(stage=5, build=1, phase=3, ring=1, session=4, owner=3)
        keeper.says(52000, phase=2)
        keeper.says(58000, phase=3, pictures=1000)                   # the phone draws for the program again;
        keeper.says(59000, pictures=1100)                            # a hundred pictures come, and the decoder hands none back
        code, log, _ = unit.start("--healthy-ms", "100", timeout=240)
        self.assertEqual(code, 0, log[-3000:])
        self.assertNotIn("VIOLATION", log)
        asked = [float(at) for at in re.findall(r"\n\s*(\d+\.\d+)  picture: the keeper is asked to have the stream begun anew: ", log)]
        self.assertEqual(len(asked), 8, asked)
        self.assertIn("picture: the keeper is asked to have the stream begun anew: the decoder did not take a picture", log)
        apart = [later - earlier for earlier, later in zip(asked, asked[1:])]
        for gap in apart[:5]:
            self.assertGreaterEqual(gap, 2.9, asked)
            self.assertLess(gap, 4.5, asked)
        self.assertGreaterEqual(apart[5], 29.9, asked)
        self.assertLess(apart[5], 32.0, asked)
        # The log says so at the sixth asking, not half a minute later: six askings and then nothing is the rule at work.
        said = re.search(r"\n\s*(\d+\.\d+)  picture: the stream has been asked begun anew six times and does not hold: from here on it is asked for every "
                         r"half minute at most\r?\n", log)
        self.assertIsNotNone(said, log[-3000:])
        self.assertGreaterEqual(float(said.group(1)), asked[5])
        self.assertLess(float(said.group(1)), asked[5] + 1.0)
        # Which way the decoder did not take a picture is said too, with who had its buffers.
        self.assertRegex(log, r"decode: no buffer to give a picture in came back from the decoder in 15\d\d ms \(2 pictures given, 0 handed back so far; of "
                              r"its buffers for output the program had 0, one of them waiting: 0; at the copying: [01]; owed: 0\)")
        self.assertNotIn("no more is asked", log)
        # After the pause: asked at once, not half a minute after the seventh.
        self.assertIn("picture: the phone has not drawn for the program for two seconds: the decoder is let go until it does", log)
        self.assertRegex(log, r"\n\s*%.3f  picture: the keeper is asked to have the stream begun anew: pictures come in the ring and the decoder hands none "
                              r"back" % asked[7])
        self.assertGreaterEqual(asked[7], 59.0, asked)
        self.assertLess(asked[7], 61.0, asked)
        self.assertRegex(log, r"picture: in \d+ s: \d+ pictures came .*; the phone draws for the program no more\r?\n")
        # The log's account is said when the phone has been asked anew as well, for the time up to then: a stream that is
        # lost every few seconds is the one the log has to tell of.
        self.assertRegex(log, r"picture: in \d+ s: \d+ pictures came .*; the phone has been asked anew since\r?\n")
        self.assertEqual(self.drawn(log), [])


if __name__ == "__main__":
    unittest.main()
