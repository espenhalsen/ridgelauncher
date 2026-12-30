# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The piece that runs inside the car's phone program (src/inside/piece.c): its logic, rule by rule.

The logic knows nothing of where it runs. Here it runs on this PC, in a test program of its own
(tests/piece_harness.c) that plays the parts of the phone link's library, of a session and of the
phone: it builds the answer and the replies as the library does, calls the piece's three entries
where the library calls them, sends a stream as the phone does, and prints what came of it. The
made-up library is strict: anything handed to it that the real one would not be handed prints a
line with VIOLATION, and so does an object the piece made and kept.

What this cannot show is in the design (docs/plans/2026-12-29-version-0.9-design.md, section 6):
the entry stubs and the reading from the stack are instructions for the unit.

    python -m unittest app.tests.test_piece
"""
from __future__ import annotations

import json
import re
import subprocess
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROGRAM = HERE.parent.parent / "build" / "app" / "piece" / "piece-test.exe"

OFF, COUNTS, DECLARES, CLEARS = range(4)
NUMBER = "52494447-4500-4000-8000-00000000d15b"              # the second screen's own number, as the run's table has it
ADDRESS = "maps:/car/instrumentcluster?showETA=yes&maneuverLayout=topAligned"
FIRST = {"features": 8, "widthPixels": 748, "heightPixels": 856}   # the library's own entry for the one screen it tells of
SECOND = {"features": 0, "maxFPS": 30, "widthPixels": 640, "heightPixels": 384, "widthPhysical": 115, "heightPhysical": 69,
          "uuid": NUMBER, "initialURL": ADDRESS,
          "viewAreas": [{"widthPixels": 640, "heightPixels": 384, "originXPixels": 0, "originYPixels": 0,
                         "safeArea": {"widthPixels": 448, "heightPixels": 352, "originXPixels": 96, "originYPixels": 16}}],
          "initialViewArea": 0}
NAMES = ["altScreen", "viewAreas"]
TRIPS = {"none": 0, "no entry": 1, "no number": 2, "old secrecy": 3, "no key": 4, "no socket": 5, "no reply": 6, "no thread": 7,
         "too long": 8, "the reader stays": 9, "the network": 10}


def mix(total: int, byte: int) -> int:
    return ((total ^ byte) * 16777619) & 0xFFFFFFFF


def clear_sum(kind: int, count: int, number: int = 0) -> int:
    """The sum the run prints for a message in the ring, worked out from the bytes the made-up phone put in it in the clear."""
    total = 2166136261
    for i in range(count):
        total = mix(total, (i * 31 + number * 17 + kind) & 0xFF)
    return total


class Run:
    def __init__(self, level: int, *words: str) -> None:
        done = subprocess.run([str(PROGRAM), str(level), *words], capture_output=True, text=True, timeout=120)
        self.code, self.text = done.returncode, done.stdout
        self.lines = self.text.splitlines()
        table = next((line for line in self.lines if line.startswith("table:")), "")
        self.table = {name: int(value) for name, value in re.findall(r"(\w+)=(\d+)", table)}
        self.ring = [(int(k), int(n), int(row), int(total, 16), "OUT OF ROW" in rest)
                     for k, n, row, total, rest in re.findall(r"(?m)^ring: kind (\d+) bytes (\d+) row (\d+) sum ([0-9a-f]+)(.*)$", self.text)]
        self.commands = [json.loads(line.split(": ", 1)[1]) for line in self.lines if line.startswith("command: ")]

    def said(self, what: str):
        """What the run printed under that name: a number, or what the library's answer or reply holds."""
        line = next(line for line in self.lines if line.startswith(what + ": "))
        rest = line.split(": ", 1)[1]
        return int(rest) if rest.isdigit() else json.loads(rest)


class Piece(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not PROGRAM.exists():
            raise unittest.SkipTest("build first: python app/build.py piece")

    def run_piece(self, level: int, *words: str, violations: int = 0) -> Run:
        run = Run(level, *words)
        self.assertEqual(run.said("violations"), violations, run.text)
        self.assertEqual(run.code, 1 if violations else 0, run.text)
        self.assertEqual(run.said("objects the piece made and did not let go of"), 0, run.text)   # whatever happened
        return run


class TheSwitch(Piece):
    """Rule 1: the word that says how far the piece may go."""

    def test_at_nought_nothing_is_counted_added_or_led(self):
        run = self.run_piece(OFF, "pictures=2")
        self.assertEqual(run.said("answer"), {"deviceID": 53595, "displays": [FIRST]})
        self.assertEqual(run.said("reply to the first set-up"), {})
        self.assertEqual(run.said("reply to the set-up with streams"), {})
        self.assertEqual(run.said("the session's pointer for a set-up is the piece's own"), 0)
        self.assertEqual({name: value for name, value in run.table.items() if value}, {})          # not one word of the table moved
        self.assertEqual(run.said("threads made"), 0)

    def test_at_the_first_step_everything_is_counted_and_nothing_is_added(self):
        run = self.run_piece(COUNTS, "pictures=2")
        self.assertEqual(run.said("answer"), {"deviceID": 53595, "displays": [FIRST]})
        self.assertEqual(run.said("reply to the first set-up"), {})
        self.assertEqual(run.said("reply to the set-up with streams"), {})
        self.assertEqual(run.said("the session's pointer for a set-up is the piece's own"), 1)     # led, so that the set-ups are seen
        t = run.table
        self.assertEqual((t["count_property"], t["count_last"], t["count_displays"], t["count_declared"]), (6, 2, 1, 0))
        self.assertEqual((t["count_session"], t["count_session_led"], t["count_session_other"]), (1, 1, 0))
        self.assertEqual((t["count_setup"], t["count_setup_first"], t["count_setup_streams"], t["count_second"]), (2, 1, 1, 1))
        self.assertIn("kinds: 110 111 0 0 0 0 0 0", run.lines)                                    # what the phone asked for is noted
        self.assertEqual(run.said("displays seen"), 1)
        self.assertEqual(run.said("threads made"), 0)                                              # no port, no reader
        self.assertEqual(t["tripped"], 0)

    def test_at_the_second_step_the_screen_is_declared_and_its_stream_taken_in_but_not_cleared(self):
        run = self.run_piece(DECLARES, "pictures=3")
        self.assertEqual(run.said("answer"), {"deviceID": 53595, "displays": [FIRST, SECOND], "extendedFeatures": NAMES})
        self.assertEqual(run.said("reply to the first set-up"), {"enabledFeatures": NAMES})
        self.assertEqual(run.said("reply to the set-up with streams"), {"streams": [{"type": 111, "dataPort": 49300}]})
        t = run.table
        self.assertEqual((t["count_declared"], t["port"], t["count_accepted"]), (1, 49300, 1))
        self.assertEqual((t["count_messages"], t["count_settings"], t["count_pictures"], t["count_cleared"]), (4, 1, 3, 0))
        self.assertEqual(t["count_bytes"], 40 + sum(300 + 97 * i + 16 for i in range(3)))
        self.assertEqual(run.ring, [(1, 40, 0, clear_sum(1, 40), False)])                          # the settings, which come in the clear; no picture
        self.assertEqual((t["settings_bytes"], t["settings_count"]), (40, 4))                      # and kept by themselves for a reader that comes late (emptied at the set-up, then written: twice two)
        self.assertIn(f"settings kept: sum {clear_sum(1, 40):x}", run.lines)
        self.assertEqual(run.said("bytes the phone has left"), 0)                                  # everything it sent was taken
        self.assertEqual(run.said("sockets closed"), 2)                                            # the connection and the listener, at the reader's end
        self.assertEqual((t["listener"], t["connection"], t["stream_up"]), (0, 0, 0))

    def test_when_the_switch_goes_to_nought_the_reader_ends_and_closes_what_it_has(self):
        run = self.run_piece(CLEARS, "pictures=6", "off=4")
        self.assertEqual(run.table["count_messages"], 3)                                           # the settings and two pictures; then the switch
        self.assertGreater(run.said("bytes the phone has left"), 0)
        self.assertEqual(run.said("sockets closed"), 2)
        self.assertEqual(run.table["level"], 0)


class TheCaller(Piece):
    """Rule 2: nothing is touched before the caller is known."""

    def test_called_from_elsewhere_no_word_of_the_stack_is_read_and_nothing_is_added(self):
        run = self.run_piece(CLEARS, "elsewhere", "pictures=2")
        self.assertEqual(run.said("answer"), {"deviceID": 53595, "displays": [FIRST]})
        self.assertEqual(run.said("reply to the first set-up"), {})
        self.assertEqual(run.said("reply to the set-up with streams"), {})
        t = run.table
        self.assertEqual((t["count_property_elsewhere"], t["count_setup_elsewhere"], t["count_declared"], t["count_second"]), (2, 2, 0, 0))
        self.assertEqual(run.said("threads made"), 0)

    def test_a_pointer_of_the_session_that_holds_another_function_is_left_as_it_is(self):
        run = self.run_piece(CLEARS, "othersetup", "pictures=2")
        self.assertEqual(run.said("the session's pointer for a set-up is the piece's own"), 0)
        self.assertEqual((run.table["count_session_led"], run.table["count_session_other"], run.table["count_setup"]), (0, 1, 0))
        self.assertEqual(run.said("reply to the set-up with streams"), {})
        # And a phone whose session does not call the piece is told of no second screen: the piece could not answer it.
        self.assertEqual(run.said("answer"), {"deviceID": 53595, "displays": [FIRST]})
        self.assertEqual((run.table["count_declared"], run.table["count_not_led"]), (0, 1))


class TheReply(Piece):
    """Rule 2 at the end of a set-up: where the reply is, and what kind of thing it has to be."""

    def test_the_reply_is_taken_from_the_callers_own_variable_whatever_else_the_frame_holds(self):
        """The library keeps the request's name, or nought, in the place where it first kept the address of its caller's variable
        (the test program lays the frame as the library's own instructions leave it). Neither is gone by: with a name and without
        one the set-ups are seen and answered the same."""
        for words in ((), ("noname",)):
            with self.subTest(words=words):
                run = self.run_piece(CLEARS, "pictures=3", *words)
                t = run.table
                self.assertEqual((t["count_setup_none"], t["count_setup_other"], t["count_setup_first"], t["count_setup_streams"]), (0, 0, 1, 1))
                self.assertEqual(run.said("reply to the first set-up"), {"enabledFeatures": NAMES})
                self.assertEqual(run.said("reply to the set-up with streams"), {"streams": [{"type": 111, "dataPort": 49300}]})
        # And at the step that only counts: this is what step A of a visit goes by.
        t = self.run_piece(COUNTS, "noname").table
        self.assertEqual((t["count_setup_none"], t["count_setup_first"], t["count_setup_streams"]), (0, 1, 1))

    def test_what_stands_there_is_asked_its_kind_and_only_a_dictionary_is_used_as_a_reply(self):
        run = self.run_piece(CLEARS, "pictures=3", "notdict")
        t = run.table
        self.assertEqual((t["count_setup_other"], t["count_setup_first"], t["count_setup_streams"], t["count_second"]), (2, 0, 0, 0))
        self.assertEqual((run.said("threads made"), t["tripped"]), (0, 0))


class TheAnswer(Piece):
    """Rule 3: the library's own answer is added to, never changed."""

    def test_an_answer_made_before_any_session_is_left_alone(self):
        run = self.run_piece(CLEARS, "nosession")
        self.assertEqual(run.said("answer before a session"), {"deviceID": 53595})
        self.assertEqual((run.table["count_last"], run.table["count_displays"], run.table["count_declared"]), (1, 0, 0))
        self.assertEqual(run.said("displays seen"), 999)                                           # "no list"

    def test_a_list_of_screens_that_has_not_exactly_one_entry_is_left_alone(self):
        for words, seen in (("displays=2",), 2), (("displays=99",), 0):
            with self.subTest(words=words):
                run = self.run_piece(CLEARS, *words)
                self.assertEqual(len(run.said("answer")["displays"]), seen)
                self.assertEqual(run.table["count_declared"], 0)
                self.assertNotIn("extendedFeatures", run.said("answer"))

    def test_a_phone_whose_session_does_not_call_the_piece_is_told_of_no_second_screen(self):
        """A session made before the pointers were led, or one whose pointer was put back: its set-ups never reach the piece,
        so a second screen declared to it would be one that nobody answers for."""
        for word in ("notled", "noclient"):
            with self.subTest(word=word):
                run = self.run_piece(CLEARS, word, "pictures=2")
                self.assertEqual(run.said("answer"), {"deviceID": 53595, "displays": [FIRST]})
                self.assertEqual((run.table["count_declared"], run.table["count_not_led"]), (0, 1))
                self.assertEqual(run.table["tripped"], 0)

    def test_asked_for_again_the_answer_does_not_get_the_second_screen_twice(self):
        run = self.run_piece(CLEARS, "twice")
        self.assertEqual(run.said("answer asked for again")["displays"], [FIRST, SECOND])
        self.assertEqual(run.table["count_declared"], 1)

    def test_names_that_stand_already_are_left_as_they_stand(self):
        run = self.run_piece(CLEARS, "hasnames", "hasenabled")
        self.assertEqual(run.said("answer")["extendedFeatures"], ["deviceID"])                     # the library's own list, whatever it holds
        self.assertEqual(run.said("answer")["displays"], [FIRST, SECOND])
        self.assertEqual(run.said("reply to the first set-up"), {"enabledFeatures": ["deviceID"]})

    def test_the_other_published_way_of_declaring_is_a_matter_of_the_table_alone(self):
        run = self.run_piece(CLEARS, "otherway")
        second = run.said("answer")["displays"][1]
        self.assertEqual((second["type"], second["features"], second["primaryInputDevice"], second["heightPixels"]), (111, 10, 1, 480))
        self.assertEqual((second["widthPhysical"], second["heightPhysical"]), (110, 83))
        self.assertEqual(second["initialURL"], "maps:/car/instrumentcluster?showCompass=no&showETA=yes&showSpeedLimit=user")
        self.assertEqual(second["viewAreas"][0]["safeArea"], {"widthPixels": 464, "heightPixels": 370, "originXPixels": 88, "originYPixels": 42})
        self.assertNotIn("extendedFeatures", run.said("answer"))                                   # that way has the names in the reply only
        self.assertEqual(run.said("reply to the first set-up"), {"enabledFeatures": NAMES})


class TheSecondStream(Piece):
    """Rule 4, and the set-up of the second screen's stream with the library's own routines."""

    def test_a_set_up_that_asks_for_no_second_stream_gets_no_port_and_no_reader(self):
        run = self.run_piece(CLEARS, "kinds=110,100,101")
        self.assertEqual(run.said("reply to the set-up with streams"), {})
        self.assertIn("kinds: 110 100 101 0 0 0 0 0", run.lines)
        self.assertEqual((run.table["count_second"], run.said("threads made")), (0, 0))

    def test_each_thing_that_can_fail_in_the_set_up_switches_the_piece_off_and_says_why(self):
        for word, why, closed, entry in (("nonumber", "no number", 0, False), ("oldsecrecy", "old secrecy", 0, False), ("keyfails", "no key", 0, False),
                                         ("socketfails", "no socket", 0, False), ("threadfails", "no thread", 1, False), ("replyfails", "no reply", 1, False)):
            with self.subTest(word=word):
                run = self.run_piece(CLEARS, word, "pictures=2")
                self.assertEqual(run.table["tripped"], TRIPS[why], run.text)
                self.assertEqual(run.table["level"], 0)
                self.assertEqual(run.said("reply to the set-up with streams"), {})                 # no port was told
                self.assertEqual(run.table["stream_up"], 0)
                self.assertEqual(run.said("sockets closed"), closed, run.text)                     # a listener that was opened is closed again
                self.assertEqual(run.table["count_messages"], 0)

    def test_a_message_longer_than_the_piece_has_room_for_ends_the_reader(self):
        run = self.run_piece(CLEARS, "pictures=2", "long")
        self.assertEqual((run.table["tripped"], run.table["tripped_with"]), (TRIPS["too long"], 0x80000 + 1))
        self.assertEqual(run.table["count_messages"], 3)                                           # what came before it was taken
        self.assertEqual(run.said("sockets closed"), 2)

    def test_the_phone_is_told_once_what_to_show_and_asked_for_a_whole_picture_when_our_program_says_so(self):
        run = self.run_piece(DECLARES, "pictures=5", "asks=4")
        self.assertEqual(run.commands, [{"type": "showUI", "params": {"uuid": NUMBER, "url": ADDRESS}},      # once, at the first picture
                                        {"type": "forceKeyFrame", "params": {"uuid": NUMBER}}])             # the screen's number inside the parameters
        self.assertEqual((run.table["count_asked"], run.table["shown"]), (1, 1))


    def test_an_asking_for_a_whole_picture_is_served_while_nothing_comes(self):
        """The case the asking is for: the stream is up and the phone sends no picture."""
        run = self.run_piece(DECLARES, "pictures=2", "askidle")
        self.assertEqual(run.commands[-1], {"type": "forceKeyFrame", "params": {"uuid": NUMBER}})
        self.assertEqual(run.table["count_asked"], 1)

    def test_a_network_that_refuses_every_look_does_not_leave_the_reader_turning(self):
        """A refusal answers at once. The reader waits a tenth of a second after each, and after fifty in a row the piece switches
        itself off: a thread of ours is never left turning as fast as it can inside the phone program."""
        run = self.run_piece(CLEARS, "pictures=3", "looksfail")
        self.assertEqual((run.said("looks the network refused"), run.said("waits of the reader")), (50, 49))   # a wait after each but the last
        self.assertEqual((run.table["tripped"], run.table["level"], run.table["readers"]), (TRIPS["the network"], 0, 0))
        self.assertEqual(run.said("sockets closed"), 1)                                            # the listener; no connection was ever taken

    def test_a_command_goes_only_to_a_session_that_is_still_the_phone_links_own_and_up(self):
        """Looked at right before the sending: the host's own object for the phone link still names the session, and the phone
        program's own word says the phone's picture is up. (The made-up library takes a command sent otherwise for a violation.)"""
        for word in ("gone=4", "othersession=4", "down=4"):
            with self.subTest(word=word):
                run = self.run_piece(DECLARES, "pictures=5", "asks=4", word)
                self.assertEqual(run.commands, [{"type": "showUI", "params": {"uuid": NUMBER, "url": ADDRESS}}])   # sent while it stood
                self.assertEqual((run.table["count_asked"], run.table["count_unsent"]), (1, 1))

    def test_a_reader_that_was_told_to_end_while_it_waited_asks_nothing_more_of_the_phone(self):
        """The look at the connection waits up to a quarter of a second: whether the reader has ended is asked again after it,
        before an asking that was written meanwhile is sent to a session that may be gone."""
        run = self.run_piece(DECLARES, "pictures=2", "askstop")
        self.assertEqual([command["type"] for command in run.commands], ["showUI"])
        self.assertEqual((run.table["count_asked"], run.table["readers"]), (0, 0))

    def test_what_the_librarys_own_sender_answers_is_kept(self):
        run = self.run_piece(DECLARES, "pictures=5", "asks=4", "senderrefuses")
        self.assertEqual((run.commands, run.said("commands the phone got"), run.table["shown"]), ([], 0, 0))
        self.assertEqual(run.table["count_sent_refused"], run.table["show_tries"] + 1)             # every try of the showing, and the one asking

    def test_what_to_show_is_told_until_the_librarys_sender_has_taken_it(self):
        """Said once and lost, the second screen would show nothing for the whole connection. The first picture can come before
        the phone program says that a phone is there; and the library's own sender refuses while its session is not ready."""
        for word in ("late=4", "senderlate=2"):
            with self.subTest(word=word):
                run = self.run_piece(DECLARES, "pictures=60", word)                                # (the test program's clock goes on a little at each look)
                self.assertEqual(run.commands, [{"type": "showUI", "params": {"uuid": NUMBER, "url": ADDRESS}}])   # taken once, and not told again
                self.assertEqual(run.table["shown"], 1)
                self.assertGreater(run.table["show_tries"], 1)
        # While the phone program says "connecting", a phone is there: the command goes at the first picture.
        run = self.run_piece(DECLARES, "pictures=3", "connecting")
        self.assertEqual((len(run.commands), run.table["show_tries"], run.table["count_unsent"]), (1, 1, 0))
        # And it is not told for ever: forty tries, a quarter of a second apart.
        run = self.run_piece(DECLARES, "pictures=3", "senderrefuses", "askidle")
        self.assertLessEqual(run.table["show_tries"], 40)

    def test_the_settings_record_kept_for_a_late_reader_is_the_present_streams_own(self):
        """A reader outside that begins late is handed the stream's last settings record. One kept from the stream before is
        emptied when a new stream is set up, written as every such record is: a reader never takes it for the new one's."""
        run = self.run_piece(CLEARS, "pictures=3", "again")
        self.assertEqual((run.said("settings kept when the second stream is set up, bytes"), run.said("the count of kept settings records is even")), (0, 1))
        self.assertEqual(run.table["settings_bytes"], 40)                                          # and then the second stream's own

    def test_an_asking_left_standing_is_not_served_by_the_next_stream(self):
        run = self.run_piece(DECLARES, "pictures=3", "again", "askleft")
        self.assertEqual(run.table["count_asked"], 0)
        self.assertEqual([command["type"] for command in run.commands], ["showUI", "showUI"])   # each stream told once what to show; no whole picture asked for

    def test_readings_the_network_refuses_are_waited_out_and_twenty_in_a_row_end_the_connection(self):
        run = self.run_piece(CLEARS, "pictures=3", "recvfails=5")
        self.assertEqual((run.table["count_messages"], run.table["count_cleared"], run.said("waits of the reader")), (4, 3, 5))
        run = self.run_piece(CLEARS, "pictures=3", "recvfails=20")
        self.assertEqual((run.table["count_messages"], run.table["count_accepted"], run.said("waits of the reader")), (0, 1, 19))
        self.assertEqual(run.said("sockets closed"), 2)                                            # the connection, and the listener at the end

    def test_a_second_set_up_of_the_stream_gets_a_port_of_its_own_and_a_reader_of_its_own(self):
        run = self.run_piece(CLEARS, "pictures=3", "again")
        self.assertEqual(run.said("reply to the set-up with streams"), {"streams": [{"type": 111, "dataPort": 49300}]})
        self.assertEqual(run.said("reply to the second set-up with streams"), {"streams": [{"type": 111, "dataPort": 49301}]})
        t = run.table
        self.assertEqual((run.said("threads made"), t["count_accepted"], t["count_cleared"], t["count_bad"]), (2, 2, 6, 0))   # the counter began anew
        self.assertEqual(run.said("sockets closed"), 4)
        self.assertEqual((t["tripped"], t["readers"], t["stream_up"]), (0, 0, 0))

    def test_the_reader_of_the_set_up_before_is_waited_for_and_one_that_stays_ends_the_second_stream(self):
        run = self.run_piece(CLEARS, "pictures=3", "again", "stays=5")
        self.assertEqual(run.said("reply to the second set-up with streams"), {"streams": [{"type": 111, "dataPort": 49301}]})   # it ended: on
        self.assertEqual((run.table["tripped"], run.said("waits of the reader")), (0, 5))
        run = self.run_piece(CLEARS, "pictures=3", "again", "stays")
        self.assertEqual(run.said("reply to the second set-up with streams"), {})                  # it never ended: no second port is told
        self.assertEqual((run.table["tripped"], run.table["level"], run.said("waits of the reader")), (TRIPS["the reader stays"], 0, 40))
        self.assertEqual(run.said("threads made"), 1)                                              # and no second reader beside the first


class OurProgramOutside(Piece):
    """Rule 6: the piece does nothing for long by itself."""

    def test_with_our_programs_clock_standing_still_every_entry_passes_everything_on(self):
        run = self.run_piece(CLEARS, "pictures=3", "alone")
        self.assertEqual(run.said("answer"), {"deviceID": 53595, "displays": [FIRST]})
        self.assertEqual(run.said("reply to the set-up with streams"), {})
        self.assertEqual(run.said("the session's pointer for a set-up is the piece's own"), 0)
        self.assertEqual({name for name, value in run.table.items() if value}, {"level", "count_alone"})   # the switch stands; nothing else moved
        self.assertEqual(run.said("threads made"), 0)

    def test_the_reader_ends_when_our_programs_clock_stands_still_and_the_switch_is_not_written(self):
        run = self.run_piece(CLEARS, "pictures=6", "alone=4")
        t = run.table
        self.assertEqual((t["count_messages"], t["readers"], t["stream_up"], t["level"], t["tripped"]), (3, 0, 0, CLEARS, 0))
        self.assertGreater(run.said("bytes the phone has left"), 0)
        self.assertEqual(run.said("sockets closed"), 2)
        self.assertGreaterEqual(t["count_alone"], 1)


class TheSecrecyAndTheRing(Piece):
    """Step D: the secrecy is taken off with the library's routines, in the library's order, and the clear bytes go into the ring."""

    def test_every_picture_comes_out_in_the_clear_and_in_its_row(self):
        run = self.run_piece(CLEARS, "pictures=6", "settings=2")
        want = [(1, 40, 0, clear_sum(1, 40), False), (1, 41, 1, clear_sum(1, 41), False)]
        want += [(0, 300 + 97 * i, 2 + i, clear_sum(0, 300 + 97 * i, i), False) for i in range(6)]
        self.assertEqual(run.ring, want)
        self.assertEqual((run.table["count_cleared"], run.table["count_bad"], run.table["ring_count"]), (6, 0, 8))

    def test_bytes_that_come_a_few_at_a_time_make_the_same_messages(self):
        whole = self.run_piece(CLEARS, "pictures=5")
        for chunk in (1, 7, 100, 129):
            with self.subTest(chunk=chunk):
                self.assertEqual(self.run_piece(CLEARS, "pictures=5", f"chunk={chunk}").ring, whole.ring)

    def test_a_ring_too_small_for_everything_begins_at_its_start_again_and_a_reader_outside_keeps_the_row(self):
        run = self.run_piece(CLEARS, "pictures=9", "ring=2048")
        self.assertEqual([row for _, _, row, _, _ in run.ring], list(range(10)))                   # read as they came, none out of its row
        self.assertEqual([total for _, _, _, total, _ in run.ring][1:], [clear_sum(0, 300 + 97 * i, i) for i in range(9)])
        self.assertGreaterEqual(run.table["ring_turns"], 3)
        self.assertIn("ring: the row goes on at the start", run.lines)

    def test_a_picture_whose_check_does_not_hold_is_not_put_and_the_ones_after_it_are_counted_only(self):
        run = self.run_piece(CLEARS, "pictures=6", "badat=3")
        self.assertEqual([row for _, _, row, _, _ in run.ring], [0, 1, 2])                         # the settings and the two pictures before it
        self.assertEqual((run.table["count_cleared"], run.table["count_bad"], run.table["clear_off"]), (2, 1, 1))
        self.assertEqual(run.table["count_pictures"], 6)                                           # still read, so that the phone is not held up
        self.assertEqual(run.table["tripped"], 0)

    def test_pictures_that_were_only_counted_keep_the_counter_in_step_for_the_ones_cleared_after_them(self):
        """The switch goes from "declares" to "clears" in the middle of a stream: the pictures before were counted by the
        phone too, and the first one cleared is cleared with the number it has in the phone's row."""
        run = self.run_piece(DECLARES, "pictures=8", "up=5")                                       # message 5 is the fourth picture
        want = [(1, 40, 0, clear_sum(1, 40), False)] + [(0, 300 + 97 * i, 1 + i - 3, clear_sum(0, 300 + 97 * i, i), False) for i in range(3, 8)]
        self.assertEqual(run.ring, want)
        self.assertEqual((run.table["count_pictures"], run.table["count_cleared"], run.table["count_bad"], run.table["clear_off"]), (8, 5, 0, 0))

    def test_a_picture_too_short_to_hold_a_check_is_counted_and_the_ones_after_it_come_out_in_step(self):
        run = self.run_piece(CLEARS, "pictures=4", "short=3")
        t = run.table
        self.assertEqual((t["count_short"], t["count_bad"], t["count_cleared"], t["clear_off"], t["count_pictures"]), (1, 0, 4, 0, 5))

    def test_a_message_larger_than_the_whole_ring_is_not_put(self):
        run = self.run_piece(CLEARS, "pictures=3", "ring=256")
        self.assertEqual([n for _, n, _, _, _ in run.ring], [40])                                  # the settings fit; no picture does
        self.assertEqual(run.table["count_cleared"], 3)


if __name__ == "__main__":
    unittest.main()
