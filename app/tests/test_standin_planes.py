# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The planes of the display unit (src/planes.inc), against the made-up unit.

One test, or more, for each rule the code keeps: the stick's word; the driver has to be the one
that was read; only what a line names, and only the phone picture's plane; only where what is
expected is found, and only inside the screen; read back and written down; a way back, on a record
that is on storage before a register is written; and no other call into the driver.

The made-up display driver holds the program to the same rules from the other side: opened in
another way than the car's own library opens it, asked before its version was asked or after it
said no, any call but the three, a register read that the car's own graphics library has no name
for, a register written that is not a plane's size or place, a plane the test does not expect, another
mask, a plane that reaches outside the screen after any single register was written, and the
driver left open, each break the run with the word VIOLATION, which `run_unit` refuses.

    python -m unittest discover -s app/tests -v
"""
from __future__ import annotations

import re
import sys
import unittest
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402
from test_standin import DONE  # noqa: E402
from test_standin_change import DATA, FIND, P, Changing  # noqa: E402

MOVE = "plane 4 from 748,480 to 748,848 top 64"
RECORD = DATA + "\\planes.txt"
AGAIN = "copy: the way back left something on record that a second look may put back"


def record_text(*planes: tuple[int, tuple[int, int, int, int], tuple[int, int, int, int]]) -> bytes:
    body = "ridge moved plane 1 \r\n"
    for plane, was, now in planes:
        body += f"plane {plane} was {was[0]} {was[1]} {was[2]} {was[3]} is {now[0]} {now[1]} {now[2]} {now[3]}\r\n"
    return (body + f"end {len(planes)} {zlib.crc32(body.encode('ascii')):08x}\r\n").encode("ascii")


def respelt(whole: bytes, old: bytes, new: bytes) -> bytes:
    """A record with one thing spelt another way and its checksum made right for the new spelling."""
    body = whole[:whole.rindex(b"end ")].replace(old, new)
    assert body != whole[:whole.rindex(b"end ")]
    return body + whole[whole.rindex(b"end "):-10] + f"{zlib.crc32(body):08x}\r\n".encode("ascii")


class Display(Changing):
    """The made-up unit with its display driver, and what the tests below ask of a run."""

    WAS = (748, 480, 10, 414)       # the phone picture's plane as the car has it: size across and down, place across and down
    NOW = (748, 848, 10, 64)

    def display(self, *lines: str, phone: tuple[int, int, int, int] | None = WAS, expects: bool = True) -> None:
        self.unit.line("display")
        if phone:
            self.unit.line("display-plane 4 %d %d %d %d" % phone)
        if expects:
            self.unit.line("display-writes 4")
        for line in lines:
            self.unit.line(line)

    def rows_of(self, out: Path) -> list[tuple[str, str]]:
        """The rows about planes: those of "planes" and "plane" lines, and what "restore" says of the plane (its row
        about the words that were changed is another matter, and is left out here)."""
        return [(r[0], r[4]) for r in support.rows(out) if r[4].startswith(("plane", "restore: ")) and r[0] not in ("registers", "looks", "shown")]

    def rest_of(self, out: Path, kind: str = "registers") -> list[str]:
        """What a reading of the planes wrote down beyond the twelve registers of each plane (rule 9): the rows of the
        further registers, a stretch of numbers each, or the row of the looks."""
        return [r[4] for r in support.rows(out) if r[0] == kind]

    def writes(self, log: str) -> list[tuple[int, int, int]]:
        """(plane, which register of its own, value) of every register the made-up driver wrote, in order."""
        return [(int(a), int(b), int(c)) for a, b, c in re.findall(r"the display driver writes plane (\d+), register (\d+) of its own: (\d+)", log)]

    def record(self) -> bytes | None:
        path = self.unit.real(RECORD)
        return path.read_bytes() if path.exists() else None


class Planes(Display):
    # ---- reading ----

    def test_planes_reads_every_plane_and_writes_nothing(self):
        self.display(expects=False)
        self.stick("planes\n", word=False)                            # reading needs no word of the stick
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.rows_of(out)
        self.assertEqual(len(rows), 8)
        self.assertEqual(rows[3], ("plane", "plane 4: shown 748 by 480 at 10,414; mode 00001001 line 768 alpha 00000000; "
                                            "picture 5d200000 5d500000 00000000 from 0,0"))
        self.assertEqual(rows[0][1][:35], "plane 1: shown 768 by 1024 at 0,0; ")
        self.assertEqual(self.writes(log), [])
        self.assertEqual(log.count("stand-in: the display driver is opened"), 1)
        self.assertEqual(log.count("stand-in: the display driver is closed"), 1)
        self.assertIsNone(self.record())
        # Each register is asked for in a call of its own, four bytes in and four back: the form the car's driver answers
        # (test T-0015). The made-up driver breaks the run with VIOLATION for a read in any other form.
        self.assertNotIn("VIOLATION", log)

    # ---- rule 9: every register the car's own library names, and no other ----

    STRETCHES = (("registers 170 to 17a", 11), ("registers 17d to 192", 22), ("registers 12 to 16 and 18 of planes 1 to 4", 24),
                 ("registers 12 to 16 and 18 of planes 5 to 8", 24), ("registers 257 to 270", 26), ("registers 272 to 274, 279 and 27a", 5), ("registers 27c and 27d", 2))

    def test_a_reading_of_the_planes_reads_every_register_the_cars_own_library_names_and_no_other(self):
        self.display("display-register 176 00054321", "display-register 1eb 0000abcd", "display-register 27a 12345678",
                     "display-register 27c 76543210", "display-register 27d 00000020", expects=False)
        self.stick("planes\n", word=False)
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rest = self.rest_of(out)
        self.assertEqual(len(rest), len(self.STRETCHES))
        for row, (what, count) in zip(rest, self.STRETCHES):
            with self.subTest(stretch=what):
                self.assertTrue(row.startswith("planes: " + what + ": "), row)
                values = row.split(": ", 2)[2].split(" ")
                self.assertEqual(len(values), count)
                self.assertTrue(all(re.fullmatch("[0-9a-f]{8}", v) for v in values), row)
        # Each stands where its number puts it: the register for the order of the planes is the seventh of the first
        # stretch, the first of plane 4's further six stands behind three planes' six, and the last named one is last.
        self.assertEqual(rest[0].split(": ", 2)[2].split(" ")[6], "00054321")
        self.assertEqual(rest[2].split(": ", 2)[2].split(" ")[18], "0000abcd")
        self.assertEqual(rest[5].split(": ", 2)[2].split(" ")[4], "12345678")
        # And the two the library has no name for and writes all the same, to show and hide a plane (from version 0.8.3):
        # which plane goes to which of the display unit's two outputs.
        self.assertEqual(rest[6].split(": ", 2)[2].split(" "), ["76543210", "00000020"])
        # 208 named in all: the twelve of each plane, 112 more, those two, and the status eight times more for the looks.
        # The made-up driver breaks the run with VIOLATION for any other number.
        self.assertIn("stand-in: the display driver was asked for 122 registers beyond the twelve of each plane", log)
        self.assertNotIn("VIOLATION", log)
        self.assertEqual(len(self.rows_of(out)), 8)                   # and the planes themselves as before
        self.assertEqual(self.writes(log), [])
        self.assertEqual(log.count("stand-in: the display driver is opened"), 1)

    def test_a_driver_that_gives_none_of_the_further_registers_is_asked_for_the_planes_alone_from_then_on(self):
        self.display("display-norest 31", expects=False)
        self.stick("planes\nplanes\nplanes\n", word=False)
        code, log, out = self.run_unit("--job", "copy", state=DONE)   # and it is no failure: the planes were read
        self.assertEqual(len(self.rows_of(out)), 24)
        self.assertEqual([r[0] for r in self.rows_of(out)], ["plane"] * 24)
        rest = self.rest_of(out)
        self.assertEqual(len(rest), len(self.STRETCHES))              # the first reading wrote down that it got none; the later ones ask for none
        self.assertTrue(all(set(row.split(": ", 2)[2].split(" ")) == {"--------"} for row in rest), rest)
        self.assertEqual(self.rest_of(out, "looks"), [])
        # Three in a row from the start that the driver does not give, and that reading asks for no more.
        self.assertIn("stand-in: the display driver was asked for 3 registers beyond the twelve of each plane", log)
        self.assertEqual(log.count("planes: the driver gave none of the registers beyond the twelve of each plane: they are not asked for again in this plan"), 1)
        # The handle is not let go for it: the driver is opened once for the plan.
        self.assertEqual(log.count("stand-in: the display driver is opened"), 1)
        self.assertEqual(log.count("stand-in: the display driver is closed"), 1)

    def test_the_looks_tell_pictures_that_are_coming_from_a_picture_that_stands_still(self):
        for turns, changed in ((False, 0), (True, 7)):
            with self.subTest(turns=turns):
                self.setUp()
                self.display(*(["display-turns"] if turns else []), expects=False)
                self.stick("planes\n", word=False)
                code, log, out = self.run_unit("--job", "copy", state=DONE)
                looks = self.rest_of(out, "looks")
                self.assertEqual(len(looks), 1)
                # The looks lie unevenly apart, so that no steady rate of pictures falls in step with them: at sixty pictures a
                # second, looks 30 ms apart would find a plane that is turned at every picture the same each time.
                self.assertTrue(looks[0].startswith("planes: status and picture of plane 4, 8 looks 7, 11, 13, 17, 19, 23, 29 ms apart, changed %d times: "
                                                    % changed), looks[0])
                each = looks[0].split(": ", 2)[2].split(" ")
                self.assertEqual(len(each), 8)
                self.assertTrue(all(re.fullmatch(r"\+\d+:(?:[0-9a-f]{8}/){3}[0-9a-f]{8}", look) for look in each), looks[0])
                # The driver is asked which picture each plane shows once a look, in the form the car's own code asks it in;
                # each answer is written down with how far into the looks it came, and the looks are not evenly apart.
                shown = self.rest_of(out, "shown")
                self.assertEqual(len(shown), 1)
                self.assertTrue(shown[0].startswith("planes: which picture each plane shows, 12 bytes back, plane 4 turned %d times in 8 answers: " % changed),
                                shown[0])
                answers = shown[0].split(": ", 2)[2].split(" ")
                self.assertEqual(len(answers), 8)
                self.assertTrue(all(re.fullmatch(r"\+\d+:(?:[0-9a-f]{8}/){2}[0-9a-f]{8}", a) for a in answers), shown[0])
                times = [int(a[1:a.index(":")]) for a in answers]
                self.assertEqual(times, sorted(times))
                self.assertGreaterEqual(times[-1], 7 + 11 + 13 + 17 + 19 + 23 + 29)
                self.assertIn("stand-in: the display driver was asked 8 times which picture each plane shows", log)
                self.assertNotIn("VIOLATION", log)

    def test_an_answer_of_another_length_than_twelve_bytes_is_said_to_be_one_and_not_counted(self):
        # In test T-0015 the car's driver took a call in a form it did not know and handed back four bytes of nought, with a yes.
        self.display("display-shown-odd", "display-turns", expects=False)
        self.stick("planes\n", word=False)
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        shown = self.rest_of(out, "shown")
        self.assertEqual(len(shown), 1)
        self.assertTrue(shown[0].startswith("planes: which picture each plane shows, 4 bytes back, plane 4 turned 0 times in 0 answers: "), shown[0])
        self.assertIn("4 bytes came back, WHICH IS NOT THE TWELVE THIS FILE KNOWS: the numbers are not gone by", log)

    def test_a_driver_that_does_not_say_which_picture_each_plane_shows_is_asked_once_and_the_rest_is_read_as_before(self):
        self.display("display-noshown 50", expects=False)
        self.stick("planes\nplanes\n", word=False)
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(log.count("planes: the driver did not say which picture each plane shows: error 50"), 1)
        self.assertIn("stand-in: the display driver was asked 1 times which picture each plane shows", log)
        looks = self.rest_of(out, "looks")
        self.assertEqual(len(looks), 2)                               # both readings still made their eight looks at the registers
        self.assertTrue(all(len(row.split(": ", 2)[2].split(" ")) == 8 for row in looks), looks)
        self.assertEqual(self.rest_of(out, "shown"), [])
        self.assertEqual(len(self.rows_of(out)), 16)
        self.assertEqual(log.count("stand-in: the display driver is opened"), 1)

    def test_where_there_is_no_display_driver_the_line_says_so(self):
        self.stick("planes\n" + MOVE + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("no-display-driver", "planes"), ("no-display-driver", "plane")])
        self.assertIn("planes: the display driver could not be opened, error 55", log)

    def test_a_driver_that_speaks_another_version_is_closed_and_asked_nothing_more(self):
        self.display("display-speaks 11.104")
        self.stick("planes\n" + MOVE + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("another-display-driver", "planes"), ("another-display-driver", "plane")])
        self.assertEqual(self.writes(log), [])
        self.assertEqual(log.count("stand-in: the display driver is opened"), log.count("stand-in: the display driver is closed"))
        self.assertIsNone(self.record())

    def test_a_read_that_does_not_hand_back_the_four_bytes_of_one_register_is_not_gone_by(self):
        self.display("display-odd")
        self.stick("planes\n" + MOVE + "\n")
        code, log, out = self.run_unit("--job", "copy")
        rows = self.rows_of(out)
        self.assertEqual([r[0] for r in rows[:8]], ["not-read"] * 8)
        self.assertEqual(rows[8], ("not-read", "plane " + MOVE[6:]))
        self.assertEqual(self.writes(log), [])
        # What came back is in the log, number for number: a driver that answers in another form says so nowhere else.
        self.assertIn("planes: the driver's answer for register 0 of plane 1 is not the one this file knows: the call went through, error 0; "
                      "2 bytes came back, and they hold 00001001", log)

    def test_a_driver_that_refuses_to_read_moves_nothing(self):
        self.display("display-noread 31")
        self.stick(MOVE + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("not-read", "plane " + MOVE[6:])])
        self.assertEqual(self.writes(log), [])
        self.assertIsNone(self.record())
        self.assertIn("planes: the driver's answer for register 0 of plane 4 is not the one this file knows: the call was refused, error 31; "
                      "0 bytes came back, and they hold 00000000", log)
        self.assertIn("planes: plane 4 could not be read, error 31: nothing is written", log)   # the line still names the system's own word

    # ---- moving ----

    def test_the_phone_pictures_plane_is_moved_first_and_made_larger_then(self):
        self.display()
        self.stick("planes\n" + MOVE + "\nplanes\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.rows_of(out)
        self.assertEqual(rows[8], ("moved", "plane 4: was 748 by 480 at 10,414, is 748 by 848 at 10,64"))
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848)])          # its place down, then its size down: and nothing across
        self.assertEqual(rows[9 + 3][1][:36], "plane 4: shown 748 by 848 at 10,64; ")
        self.assertIn("planes: plane 4 was shown 748 by 480 at 10,414 and is shown 748 by 848 at 10,64 now", log)
        self.assertEqual(self.record(), record_text((4, self.WAS, self.NOW)))

    def test_the_way_back_makes_it_smaller_first_and_moves_it_then(self):
        self.display()
        self.stick(MOVE + "\nrestore\nplanes\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = self.rows_of(out)
        self.assertEqual(rows[0][0], "moved")
        self.assertIn(("put-back", "restore: plane 4 is 748 by 480 at 10,414"), rows)
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 4, 480), (4, 6, 414)])
        self.assertEqual(self.record(), record_text())                          # and the record says that nothing is moved

    def test_without_the_sticks_word_nothing_is_moved(self):
        self.display(expects=False)
        self.stick(MOVE + "\n", word=False)
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("not-allowed", "plane " + MOVE[6:])])
        self.assertEqual(self.writes(log), [])
        self.assertNotIn("stand-in: the display driver is opened", log)
        self.assertIsNone(self.record())

    def test_no_other_plane_is_ever_moved(self):
        self.display(expects=False)
        for plane in (1, 2, 3, 5, 6, 7, 8, 0, 9):
            with self.subTest(plane=plane):
                self.setUp()
                self.display(expects=False)
                if 1 <= plane <= 8:
                    self.unit.line(f"display-plane {plane} 748 480 10 414")
                self.stick(f"plane {plane} from 748,480 to 748,848 top 64\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.rows_of(out)[0][0], "left-alone")
                self.assertEqual(self.writes(log), [])
                self.assertNotIn("stand-in: the display driver is opened", log)
                self.unit.close()

    def test_a_plane_that_is_not_shown_at_the_size_the_line_expects_is_not_touched(self):
        for phone in ((748, 848, 10, 414 - 368), (768, 1024, 0, 0), (748, 481, 10, 414), (747, 480, 10, 414)):
            with self.subTest(phone=phone):
                self.setUp()
                self.display(phone=phone)
                self.stick(MOVE + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.rows_of(out), [("not-as-expected", "plane " + MOVE[6:])])
                self.assertEqual(self.writes(log), [])
                self.assertIn("the line expects it to be shown 748 by 480: nothing is written", log)
                self.assertIsNone(self.record())
                self.unit.close()

    def test_where_the_plane_lies_does_not_decide_only_its_size(self):
        # The car's own number for how far down the picture lies is not known for sure (414 by one reading, 424 by another).
        self.display(phone=(748, 480, 10, 424))
        self.stick(MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_of(out), [("moved", "plane 4: was 748 by 480 at 10,424, is 748 by 848 at 10,64"),
                                             ("put-back", "restore: plane 4 is 748 by 480 at 10,424")])

    def test_nothing_that_would_reach_outside_the_screen_is_written(self):
        for line, phone in (("plane 4 from 748,480 to 748,848 top 177", (748, 480, 10, 414)),    # 177 + 848 is one line too many
                            ("plane 4 from 748,480 to 748,1025 top 0", (748, 480, 10, 414)),
                            ("plane 4 from 748,480 to 769,848 top 64", (748, 480, 0, 414)),
                            ("plane 4 from 748,480 to 760,848 top 64", (748, 480, 10, 414)),     # 10 in and 760 across is too wide
                            ("plane 4 from 748,480 to 748,0 top 64", (748, 480, 10, 414)),
                            ("plane 4 from 748,480 to 0,848 top 64", (748, 480, 10, 414))):
            with self.subTest(line=line):
                self.setUp()
                self.display(phone=phone)
                self.stick(line + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.rows_of(out), [("outside-the-screen", line)])
                self.assertEqual(self.writes(log), [])
                self.assertIsNone(self.record())
                self.unit.close()

    def test_the_largest_that_fits_is_written(self):
        self.display(phone=(748, 480, 10, 414))
        self.stick("plane 4 from 748,480 to 758,848 top 176\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_of(out), [("moved", "plane 4: was 748 by 480 at 10,414, is 758 by 848 at 10,176")])

    def test_half_a_line_is_never_acted_on(self):
        for line in ("plane 4", "plane 4 from 748,480", "plane 4 from 748,480 to 748,848", "plane 4 from 748,480 to 748,848 top",
                     "plane 4 from 748 to 748,848 top 64", "plane 4 from 748,480 to 748,848 top 64 now", "plane four from 748,480 to 748,848 top 64",
                     "plane 4 from 748,480,1 to 748,848 top 64", "plane 4 to 748,848 from 748,480 top 64"):
            with self.subTest(line=line):
                self.setUp()
                self.display(expects=False)
                self.stick(line + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.rows_of(out)[0][0], "bad-line", self.rows_of(out))
                self.assertEqual(self.writes(log), [])
                self.assertNotIn("stand-in: the display driver is opened", log)
                self.unit.close()

    def test_a_plane_that_stands_as_wanted_already_is_left_as_it_is_and_not_put_on_record(self):
        self.display(phone=self.NOW)
        self.stick("plane 4 from 748,848 to 748,848 top 64\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_of(out), [("as-wanted-already", "plane 4 from 748,848 to 748,848 top 64")])
        self.assertEqual(self.writes(log), [])
        self.assertIsNone(self.record())

    # ---- what the driver may do with a write ----

    def test_a_driver_that_refuses_the_write_stops_the_move_at_its_first_register_and_the_record_stays_until_the_way_back_has_looked(self):
        self.display("display-nowrite 5")
        self.stick(MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("write-refused", "plane " + MOVE[6:]), ("as-it-was-already", "restore: plane 4")])
        self.assertIn("planes: the display driver refused write 1 of this move, error 5", log)
        self.assertIn("the record is kept until \"restore\" has looked", log)
        self.assertEqual(self.writes(log), [])
        self.assertEqual(self.record(), record_text())

    def test_what_the_registers_hold_decides_not_what_the_driver_said(self):
        self.display("display-write-lies")
        self.stick(MOVE + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("write-did-nothing", "plane " + MOVE[6:])])
        self.assertIn("the display driver said it wrote, and nothing has changed", log)
        self.assertEqual(self.record(), record_text((4, self.WAS, self.NOW)))      # kept: a driver may carry a write out a moment later

    def test_a_write_that_shows_a_moment_later_is_seen_by_the_second_look(self):
        # The driver takes the writes and hands back the old numbers at the read right after them (as one that
        # carries a write out at the screen's next picture). The program looks once more a moment later.
        self.display("display-late 2")
        self.stick(MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_of(out), [("moved", "plane 4: was 748 by 480 at 10,414, is 748 by 848 at 10,64"),
                                             ("put-back", "restore: plane 4 is 748 by 480 at 10,414")])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 4, 480), (4, 6, 414)])
        self.assertEqual(self.record(), record_text())

    def test_a_write_that_shows_later_than_this_program_looks_leaves_the_record_for_the_next_way_back(self):
        # Later than the second look. The move is said to have done nothing, and the record stays: the way back
        # finds the plane where this program put it and writes it back; that shows too late as well, so the plane
        # stays on record; and a way back after that finds it as it was, and has nothing left to do.
        self.display("display-late 3")
        self.stick(MOVE + "\nrestore\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("write-did-nothing", "plane " + MOVE[6:]), ("not-put-back", "restore: plane 4 is 748 by 848 at 10,64"),
                                             ("as-it-was-already", "restore: plane 4")])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 4, 480), (4, 6, 414)])
        self.assertEqual(self.record(), record_text())

    def test_a_plane_moved_in_part_has_this_programs_one_number_taken_out_of_it_again(self):
        self.display("display-nowrite 5 2")                           # the driver takes the first write, its place, and refuses the second
        self.stick(MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        rows = self.rows_of(out)
        self.assertEqual(rows[0], ("moved-in-part", "plane " + MOVE[6:]))
        self.assertIn("PLANE 4 IS NEITHER AS IT WAS NOR AS THE LINE WANTS IT: shown 748 by 480 at 10,64", log)
        self.assertIn("planes: the display driver refused write 2 of this move, error 5", log)
        # The way back goes register by register: the place holds this program's number, the size what it always held.
        self.assertEqual(self.writes(log), [(4, 6, 64)])
        self.assertEqual(rows[1], ("not-put-back", "restore: plane 4 is 748 by 480 at 10,64"))   # the driver still refuses
        self.assertEqual(self.record(), record_text((4, self.WAS, self.NOW)))

    # ---- the move on record, made again ----

    def test_a_move_the_driver_refused_for_a_moment_is_made_by_the_same_line_a_second_time(self):
        # The plan has the line twice, some seconds apart. The driver refuses the first write once, and takes writes after.
        self.display("display-nowrite 5 1 1")
        self.stick(MOVE + "\n" + MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("write-refused", "plane " + MOVE[6:]),
                                             ("moved", "plane 4: was 748 by 480 at 10,414, is 748 by 848 at 10,64"),
                                             ("put-back", "restore: plane 4 is 748 by 480 at 10,414")])
        self.assertIn("the move on record did not come about, or was undone, and is made again", log)
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 4, 480), (4, 6, 414)])
        self.assertEqual(self.record(), record_text())
        self.assertNotIn("VIOLATION", log)

    def test_a_move_that_stopped_half_way_is_finished_by_the_same_line_and_the_way_back_goes_by_the_first_record(self):
        # The driver takes the place and refuses the height once: 480 high at 64. The second line writes the height, and
        # the record still says where the plane was before the first try, which is what the way back gives it.
        self.display("display-nowrite 5 2 1")
        self.stick(MOVE + "\n" + MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("moved-in-part", "plane " + MOVE[6:]),
                                             ("moved", "plane 4: was 748 by 480 at 10,64, is 748 by 848 at 10,64"),
                                             ("put-back", "restore: plane 4 is 748 by 480 at 10,414")])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 4, 480), (4, 6, 414)])
        self.assertEqual(self.record(), record_text())
        self.assertNotIn("VIOLATION", log)

    def test_a_move_the_car_undid_is_made_again_by_the_same_line(self):
        # The car sets the plane back to its own numbers between the two lines (as when the home screen places the phone
        # picture anew some seconds into a session). The second line is the move on record, made again.
        self.display("display-sets 4 748 480 10 414 3")               # reads 1 and 2 are the first line's; the third is the second line's look
        self.stick(MOVE + "\n" + MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in self.rows_of(out)], ["moved", "moved", "put-back"])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 6, 64), (4, 4, 848), (4, 4, 480), (4, 6, 414)])
        self.assertEqual(self.record(), record_text())
        self.assertNotIn("VIOLATION", log)

    def test_a_plane_on_record_that_holds_a_number_of_the_cars_is_not_moved_again(self):
        # 300 down is neither where the plane was nor where this program put it: the car has placed it, and the line waits for "restore".
        self.display("display-sets 4 748 480 10 300 3")
        self.stick(MOVE + "\n" + MOVE + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual([r[0] for r in self.rows_of(out)], ["moved", "moved-already"])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848)])
        self.assertEqual(self.record(), record_text((4, self.WAS, self.NOW)))

    def test_a_line_that_asks_for_something_else_than_the_record_is_a_second_move_and_waits(self):
        # The plane stands as it stood before, and the line wants another place than the one on record: not the same move.
        self.display("display-nowrite 5 1 1")
        self.stick(MOVE + "\nplane 4 from 748,480 to 748,848 top 100\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual([r[0] for r in self.rows_of(out)], ["write-refused", "moved-already"])
        self.assertEqual(self.writes(log), [])

    def test_a_record_an_earlier_start_left_does_not_stand_in_the_way_of_the_same_move(self):
        # The unit was started anew after a run that never came to its way back: the plane is the car's own again, and the
        # record in the data folder still names it as moved. The same line finds every register as it was before, and moves;
        # the record is not written anew, and the way back goes by it.
        self.display()
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick(MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in self.rows_of(out)], ["moved", "put-back"])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 4, 480), (4, 6, 414)])
        self.assertEqual(self.record(), record_text())

    def test_a_plane_moved_in_part_is_put_back_when_the_driver_takes_writes_again(self):
        self.display(phone=(748, 480, 10, 64))                        # a later start: the place is this program's, the size never was
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_of(out), [("put-back", "restore: plane 4 is 748 by 480 at 10,414")])
        self.assertEqual(self.writes(log), [(4, 6, 414)])
        self.assertEqual(self.record(), record_text())

    def test_where_the_car_has_set_one_edge_since_this_programs_other_number_is_still_taken_out(self):
        for name, phone, row, writes in (
                ("the car moved it back and left the height", (748, 848, 10, 414), ("put-back", "restore: plane 4 is 748 by 480 at 10,414"), [(4, 4, 480)]),
                ("the car moved it to a place of its own", (748, 848, 10, 100), ("put-back-in-part", "restore: plane 4 is 748 by 480 at 10,100"), [(4, 4, 480)]),
                ("the car gave it a height of its own", (748, 600, 10, 64), ("put-back-in-part", "restore: plane 4 is 748 by 600 at 10,414"), [(4, 6, 414)])):
            with self.subTest(case=name):
                self.setUp()
                self.display(phone=phone)
                self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
                self.stick("restore\n")
                code, log, out = self.run_unit("--job", "copy", state=DONE)
                self.assertEqual(self.rows_of(out), [row])
                self.assertEqual(self.writes(log), writes)
                self.assertEqual(self.record(), record_text())
                self.unit.close()

    def test_the_way_back_writes_nothing_that_would_leave_the_plane_outside_the_screen(self):
        # The car has given the plane a height of its own, 900. With that, this program's old place, 414 down, would
        # put it below the screen: the place is left where this program put it, and the plane stays on record.
        self.display(phone=(748, 900, 10, 64), expects=False)
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("not-put-back", "restore: plane 4 is 748 by 900 at 10,64")])
        self.assertEqual(self.writes(log), [])
        self.assertIn("this program's old numbers would leave it 748 by 900 at 10,414, outside the screen: nothing is written", log)
        self.assertEqual(self.record(), record_text((4, self.WAS, self.NOW)))

    def test_a_plane_that_is_found_outside_the_screen_is_not_moved(self):
        # Where it stands is what the way back would have to write again.
        for phone in ((748, 480, 10, 600), (748, 480, 30, 414)):
            with self.subTest(phone=phone):
                self.setUp()
                self.display(phone=phone, expects=False)
                self.stick(MOVE + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.rows_of(out), [("found-outside-the-screen", "plane " + MOVE[6:])])
                self.assertEqual(self.writes(log), [])
                self.assertIsNone(self.record())
                self.unit.close()

    def test_the_same_line_a_second_time_finds_its_work_done_and_fails_nothing(self):
        self.display()
        self.stick(MOVE + "\n" + MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in self.rows_of(out)], ["moved", "as-wanted-already", "put-back"])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 4, 480), (4, 6, 414)])

    def test_a_read_that_is_refused_right_after_the_write_leaves_the_record_and_closes_the_driver(self):
        self.display("display-noread 31 2")                           # the first read is the look before the move
        self.stick(MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        # The way back is made three times where the driver cannot be read (a second look may get past it), each with a
        # handle of its own: one over which a call failed is let go.
        self.assertEqual(self.rows_of(out), [("not-read-after-the-write", "plane " + MOVE[6:])] + [("not-read", "restore: plane 4")] * 3)
        self.assertEqual(log.count(AGAIN), 2)
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848)])
        self.assertEqual(self.record(), record_text((4, self.WAS, self.NOW)))
        self.assertEqual(log.count("stand-in: the display driver is opened"), 4)
        self.assertEqual(log.count("stand-in: the display driver is opened"), log.count("stand-in: the display driver is closed"))

    def test_in_a_later_start_a_way_back_that_the_driver_refuses_or_lies_about_leaves_the_plane_on_record(self):
        for line, said in (("display-nowrite 5", "planes: the display driver refused write 1 of the way back, error 5"),
                           ("display-write-lies", "PLANE 4 WAS NOT PUT BACK")):
            with self.subTest(driver=line):
                self.setUp()
                self.display(line, phone=self.NOW)
                self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
                self.stick("restore\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.rows_of(out), [("not-put-back", "restore: plane 4 is 748 by 848 at 10,64")] * 3)
                self.assertIn(said, log)
                self.assertEqual(log.count(AGAIN), 2)
                self.assertEqual(self.record(), record_text((4, self.WAS, self.NOW)))
                self.unit.close()

    def test_a_read_that_is_refused_after_the_way_back_leaves_the_plane_on_record(self):
        self.display("display-noread 31 2", phone=self.NOW)
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("not-read-after-the-write", "restore: plane 4")] + [("not-read", "restore: plane 4")] * 2)
        self.assertEqual(self.writes(log), [(4, 4, 480), (4, 6, 414)])
        self.assertEqual(self.record(), record_text((4, self.WAS, self.NOW)))

    def test_a_driver_that_cannot_be_read_for_a_moment_is_asked_again_and_the_plane_is_put_back(self):
        # One answer that fails must not leave the plane moved: the way back is made again a moment later.
        self.display("display-noread 31 1 1", phone=self.NOW)         # its first read is refused, and no other
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("not-read", "restore: plane 4"), ("put-back", "restore: plane 4 is 748 by 480 at 10,414")])
        self.assertEqual(log.count(AGAIN), 1)
        self.assertEqual(self.writes(log), [(4, 4, 480), (4, 6, 414)])
        self.assertEqual(self.record(), record_text())
        self.assertNotIn("VIOLATION", log)

    def test_a_driver_that_refuses_one_write_of_the_way_back_is_asked_again(self):
        self.display("display-nowrite 5 1 1", phone=self.NOW)         # its first write is refused, and no other
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("not-put-back", "restore: plane 4 is 748 by 848 at 10,64"),
                                             ("put-back", "restore: plane 4 is 748 by 480 at 10,414")])
        self.assertEqual(self.writes(log), [(4, 4, 480), (4, 6, 414)])
        self.assertEqual(self.record(), record_text())

    def test_the_way_back_takes_this_programs_height_out_of_a_plane_the_car_has_put_below_the_screen(self):
        # The car has put the plane 700 down itself. With this program's height, 848, it reaches 524 lines below the
        # screen; with the height it had, 480, it reaches 156 below: the car's own doing, and no further than it stands.
        # The height is taken out. (Until version 0.7.0 nothing was written here, and this program's height stayed.)
        self.display(phone=(748, 848, 10, 700))
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_of(out), [("put-back-in-part", "restore: plane 4 is 748 by 480 at 10,700")])
        self.assertEqual(self.writes(log), [(4, 4, 480)])
        self.assertIn("without this program's numbers it is 748 by 480 at 10,700 and reaches no further: they are taken out of it", log)
        self.assertEqual(self.record(), record_text())
        self.assertNotIn("VIOLATION", log)

    def test_the_way_back_writes_nothing_that_would_make_the_plane_reach_further_beyond_the_screen_across(self):
        # The same rule across the screen: this program had made the plane narrower, and the car has moved it to the right
        # since. The old width at the car's place would reach 40 beyond the screen's right edge, where it reaches none now.
        was, now = (748, 480, 10, 414), (700, 848, 10, 64)
        self.display(phone=(700, 848, 60, 64), expects=False)
        self.unit.file(RECORD, record_text((4, was, now)))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("not-put-back", "restore: plane 4 is 700 by 848 at 60,64")])
        self.assertEqual(self.writes(log), [])
        self.assertEqual(self.record(), record_text((4, was, now)))

    def test_what_a_second_look_cannot_change_is_not_tried_again(self):
        # No word of the stick, and a plane the car's own numbers would leave outside the screen: asking again changes neither.
        self.display(phone=self.NOW, expects=False)
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("restore\n", word=False)
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("not-allowed", "restore: the plane")])
        self.assertNotIn(AGAIN, log)

    # ---- one handle a plan ----

    def test_the_driver_is_opened_once_for_a_plan_however_many_lines_ask_it(self):
        self.display()
        self.stick("planes\nplanes\n" + MOVE + "\nneeds plane 4\nplanes\nrestore\nplanes\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(log.count("stand-in: the display driver is opened"), 1)
        self.assertEqual(log.count("stand-in: the display driver is closed"), 1)
        self.assertLess(log.rindex("planes: plane 8 is shown"), log.index("stand-in: the display driver is closed"))
        self.assertNotIn("VIOLATION", log)

    # ---- a plane this program moved is not left outside the screen ----

    def test_where_the_car_moves_the_enlarged_plane_down_a_reading_takes_this_programs_height_out_at_once(self):
        # The car sets the place of the plane anew and not its size: 848 high and 414 down reaches line 1262 of 1024.
        # The reading that sees it does not wait for "restore".
        self.display("display-sets-place 4 414 3")                    # reads 1 and 2 are the move's; the third is the reading's
        self.stick(MOVE + "\nplanes\npause 1\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        rows = [r for r in self.rows_of(out) if not r[1].startswith("plane ") or r[0] != "plane"]
        self.assertEqual(rows[0], ("moved", "plane 4: was 748 by 480 at 10,414, is 748 by 848 at 10,64"))
        self.assertEqual(rows[1], ("outside-the-screen-now", "plane 4: shown 748 by 848 at 10,414; this program's numbers are taken out of it"))
        self.assertEqual(rows[2], ("put-back", "restore: plane 4 is 748 by 480 at 10,414"))
        self.assertEqual(len(rows), 3)                                 # and the line "restore" finds nothing of a plane to say
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 4, 480)])
        self.assertLess(log.index("this program's numbers are taken out of it now"), log.index("copy: pause"))
        self.assertEqual(self.record(), record_text())
        self.assertNotIn("VIOLATION", log)

    def test_where_the_car_moves_the_plane_down_right_behind_the_move_the_line_itself_takes_the_height_out(self):
        self.display("display-sets-place 4 414 2")                    # right before the read-back
        self.stick(MOVE + "\npause 1\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("moved-in-part", "plane " + MOVE[6:]),
                                             ("outside-the-screen-now", "plane 4: shown 748 by 848 at 10,414; this program's numbers are taken out of it"),
                                             ("put-back", "restore: plane 4 is 748 by 480 at 10,414")])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 4, 480)])
        self.assertLess(log.index("this program's numbers are taken out of it now"), log.index("copy: pause"))
        self.assertEqual(self.record(), record_text())

    def test_a_plane_the_car_has_moved_and_that_still_lies_inside_the_screen_is_left_until_the_way_back(self):
        self.display("display-sets-place 4 100 3")                    # 848 high and 100 down: inside
        self.stick(MOVE + "\nplanes\npause 1\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertNotIn("outside-the-screen-now", [r[0] for r in self.rows_of(out)])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 4, 480)])
        self.assertLess(log.index("copy: pause"), log.index("the display driver writes plane 4, register 4 of its own: 480"))

    def test_a_plane_that_stays_outside_the_screen_is_tried_three_times_in_a_plan_and_no_more(self):
        # The driver takes no write any more after the move: every reading sees the plane outside, and says so three times.
        self.display("display-sets-place 4 414 3", "display-nowrite 5 3")
        self.stick(MOVE + "\n" + "planes\n" * 5)
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual([r[0] for r in self.rows_of(out)].count("outside-the-screen-now"), 3)
        self.assertEqual(self.record(), record_text((4, self.WAS, self.NOW)))

    def test_a_plane_outside_the_screen_that_this_program_did_not_move_is_only_written_down(self):
        self.display(phone=(748, 848, 10, 414), expects=False)        # as the car might leave it; nothing is on record
        self.stick("planes\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertNotIn("outside-the-screen-now", [r[0] for r in self.rows_of(out)])
        self.assertEqual(self.writes(log), [])

    def test_a_plane_the_car_has_given_a_size_of_nothing_reaches_nowhere_and_this_programs_place_is_still_taken_out_of_it(self):
        # The car may hide the phone picture by giving its plane no height. Such a plane shows nothing and reaches
        # nowhere: a reading does not take it for one outside the screen, and the way back takes this program's
        # place out of it like any other number, where a rule that wanted a size would have left it in for good.
        for name, sets, left in (("no height", "display-sets 4 748 0 10 64 3", "748 by 0 at 10,414"),
                                 ("no size at all", "display-sets 4 0 0 10 64 3", "0 by 0 at 10,414")):
            with self.subTest(case=name):
                self.setUp()
                self.display(sets)                                     # reads 1 and 2 are the move's; the third is the reading's
                self.stick(MOVE + "\nplanes\npause 1\nrestore\n")
                code, log, out = self.run_unit("--job", "copy", state=DONE)
                rows = [r for r in self.rows_of(out) if r[0] != "plane"]
                self.assertEqual(rows, [("moved", "plane 4: was 748 by 480 at 10,414, is 748 by 848 at 10,64"), ("put-back-in-part", "restore: plane 4 is " + left)])
                self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 6, 414)])
                self.assertLess(log.index("copy: pause"), log.index("the display driver writes plane 4, register 6 of its own: 414"))
                self.assertEqual(self.record(), record_text())
                self.assertNotIn("VIOLATION", log)
                self.unit.close()

    def test_a_plane_the_car_hides_right_behind_the_move_is_left_for_the_way_back(self):
        self.display("display-sets 4 748 0 10 64 2")                  # right before the read-back
        self.stick(MOVE + "\npause 1\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("moved-in-part", "plane " + MOVE[6:]), ("put-back-in-part", "restore: plane 4 is 748 by 0 at 10,414")])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848), (4, 6, 414)])
        self.assertLess(log.index("copy: pause"), log.index("the display driver writes plane 4, register 6 of its own: 414"))
        self.assertEqual(self.record(), record_text())

    def test_in_a_later_start_this_programs_place_is_taken_out_of_a_plane_the_car_has_hidden(self):
        self.display(phone=(748, 0, 10, 64))
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("planes\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r for r in self.rows_of(out) if r[0] != "plane"], [("put-back-in-part", "restore: plane 4 is 748 by 0 at 10,414")])
        self.assertEqual(self.writes(log), [(4, 6, 414)])
        self.assertEqual(self.record(), record_text())

    def test_a_plane_of_no_size_is_never_moved(self):
        self.display(phone=(748, 0, 10, 414), expects=False)
        self.stick(MOVE + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("not-as-expected", "plane " + MOVE[6:])])
        self.assertEqual(self.writes(log), [])
        self.assertIsNone(self.record())

    # ---- the way back ----

    def test_a_plane_cannot_be_moved_twice_without_being_put_back(self):
        self.display()
        self.stick(MOVE + "\nplane 4 from 748,848 to 748,480 top 414\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual([r[0] for r in self.rows_of(out)], ["moved", "moved-already"])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848)])
        self.assertEqual(self.record(), record_text((4, self.WAS, self.NOW)))
        self.assertEqual(log.count("stand-in: the display driver is opened"), log.count("stand-in: the display driver is closed"))

    def test_a_later_start_puts_the_plane_back_from_the_record(self):
        self.display(phone=self.NOW)
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("planes: an earlier start left on record that plane 4 was moved: it was shown 748 by 480 at 10,414", log)
        self.assertEqual(self.rows_of(out)[-1], ("put-back", "restore: plane 4 is 748 by 480 at 10,414"))
        self.assertEqual(self.writes(log), [(4, 4, 480), (4, 6, 414)])
        self.assertEqual(self.record(), record_text())

    def test_a_plane_the_car_has_set_back_itself_is_taken_off_the_record_and_not_written(self):
        self.display(phone=self.WAS, expects=False)
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_of(out)[-1], ("as-it-was-already", "restore: plane 4"))
        self.assertEqual(self.writes(log), [])
        self.assertEqual(self.record(), record_text())

    def test_a_plane_the_car_has_set_in_a_third_way_is_the_cars_own_again(self):
        self.display(phone=(748, 480, 10, 300), expects=False)
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows_of(out)[-1], ("set-by-another", "restore: plane 4 is 748 by 480 at 10,300"))
        self.assertEqual(self.writes(log), [])
        self.assertIn("someone else has set it since; it is left alone and taken off the record", log)
        self.assertEqual(self.record(), record_text())

    def test_the_car_setting_the_plane_between_the_move_and_the_way_back(self):
        self.display("display-sets 4 748 480 10 414 3")               # the third read of plane 4 is the way back's
        self.stick(MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r[0] for r in self.rows_of(out)], ["moved", "as-it-was-already"])
        self.assertEqual(self.writes(log), [(4, 6, 64), (4, 4, 848)])
        self.assertEqual(self.record(), record_text())

    def test_without_the_sticks_word_the_plane_is_not_put_back_and_stays_on_record(self):
        self.display(phone=self.NOW, expects=False)
        self.unit.file(RECORD, record_text((4, self.WAS, self.NOW)))
        self.stick("restore\n", word=False)
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn(("not-allowed", "restore: the plane"), self.rows_of(out))
        self.assertEqual(self.writes(log), [])
        self.assertEqual(self.record(), record_text((4, self.WAS, self.NOW)))

    def test_a_record_that_cannot_be_read_means_nothing_is_moved_and_nothing_put_back(self):
        whole = record_text((4, self.WAS, self.NOW))
        for name, text in (("cut short", whole[:-9]), ("one digit other", whole.replace(b"414", b"415")), ("another plane", record_text((5, self.WAS, self.NOW))),
                           ("where it was lies outside the screen", record_text((4, (748, 480, 10, 600), self.NOW))),
                           ("where it was put lies outside the screen", record_text((4, self.WAS, (748, 848, 10, 200)))),
                           ("something after it", whole + b"x"), ("empty", b""),
                           # every number right and the checksum right, and spelt in a way this program never writes
                           ("a blank too many", respelt(whole, b"was 748", b"was  748")), ("a nought in front", respelt(whole, b" 414 ", b" 0414 ")),
                           ("capitals in the checksum", whole[:-10] + whole[-10:].upper())):
            with self.subTest(record=name):
                self.setUp()
                self.display(phone=self.NOW, expects=False)
                self.unit.file(RECORD, text)
                self.stick("restore\n" + MOVE.replace("748,480", "748,848") + "\n")
                code, log, out = self.run_unit("--job", "copy")
                rows = self.rows_of(out)
                self.assertIn(("record-not-readable", "restore: the plane"), rows)
                self.assertEqual(rows[-1][0], "record-not-readable")
                self.assertEqual(self.writes(log), [])
                self.assertIn("THE RECORD OF THE MOVED PLANE IS THERE AND CANNOT BE READ", log)
                self.assertEqual(self.record(), text)
                self.unit.close()

    def test_a_plane_that_cannot_be_put_on_record_is_not_moved(self):
        self.display(expects=False)
        self.unit.line('fail "\\planes.txt" 0')
        self.stick(MOVE + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows_of(out), [("no-record", "plane " + MOVE[6:])])
        self.assertEqual(self.writes(log), [])

    def test_restore_with_nothing_moved_says_nothing_of_a_plane_and_does_not_open_the_driver(self):
        self.display(expects=False)
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([r for r in self.rows_of(out) if "plane" in r[1]], [])
        self.assertNotIn("stand-in: the display driver is opened", log)

    def test_the_driver_is_never_left_open(self):
        for lines in ((), ("display-noread 31",), ("display-nowrite 5",), ("display-odd",), ("display-write-lies",), ("display-nowrite 5 2",),
                      ("display-late 2",), *(("display-noread 31 %d" % n,) for n in range(9, 14))):   # the reads behind the first eight, one by one
            with self.subTest(lines=lines):
                self.setUp()
                self.display(*lines)
                self.stick("planes\n" + MOVE + "\nrestore\nplanes\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(log.count("stand-in: the display driver is opened"), log.count("stand-in: the display driver is closed"))
                self.unit.close()


class WhatNeedsThePlaneMoved(Display):
    """A change may have sense only where the plane stands moved by this program (the area the phone program counts
    touches against has to lie where the enlarged picture lies). "needs plane N" stands in front of it."""

    def with_a_change(self, *lines: str, phone=Display.WAS, expects: bool = True) -> None:
        self.a_phone_program(0x40100)                                 # DiPO.exe with the six numbers: the change that is to follow
        self.display(*lines, phone=phone, expects=expects)

    def changes(self, log: str) -> list[int]:
        return [v for _, v in self.written(log)]

    def test_where_the_plane_stands_moved_what_follows_is_carried_out(self):
        self.with_a_change()
        self.stick(MOVE + "\nneeds plane 4\n" + FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn(("there", "needs plane 4: it stands where this program put it"), [(r[0], r[4]) for r in support.rows(out)])
        self.assertEqual(self.changes(log), [135, 87])
        self.assertEqual(log.count("stand-in: the display driver is opened"), log.count("stand-in: the display driver is closed"))

    def test_what_was_changed_for_the_moved_plane_goes_back_as_soon_as_the_plane_no_longer_stands_so(self):
        # The car sets the plane back itself. The next reading of the planes sees it, and the two numbers that were
        # changed because the plane stood moved are put back then: in the car, the area touches are counted against
        # would be wrong for the picture from that moment on. Until version 0.7.0 they stayed until the line "restore".
        self.with_a_change("display-sets 4 748 480 10 414 4")          # reads 1 and 2 are the move's, 3 the "needs" line's, 4 the reading's
        self.stick(MOVE + "\nneeds plane 4\n" + FIND + "\nplanes\npause 1\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.changes(log), [135, 87, 86, 134])
        self.assertIn("change: the plane no longer stands where this program put it: the 2 words that were changed for it are put back now", log)
        self.assertLess(log.index("the 2 words that were changed for it are put back now"), log.index("copy: pause"))
        rows = [(r[0], r[4]) for r in support.rows(out)]
        self.assertIn(("restored", "restore: what was changed for the moved plane"), rows)
        self.assertIn(("nothing-to-restore", "restore"), rows)         # the line "restore" finds no word left to put back
        self.assertEqual(self.record(), record_text())
        self.assertNotIn("VIOLATION", log)

    def test_what_was_changed_before_the_plane_was_asked_about_stays_until_restore(self):
        # The same numbers changed in front of "needs plane 4" had their sense from something else: they wait for "restore".
        self.with_a_change("display-sets 4 748 480 10 414 4")
        self.stick(FIND + "\n" + MOVE + "\nneeds plane 4\nplanes\npause 1\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.changes(log), [135, 87, 86, 134])
        self.assertNotIn("words that were changed for it are put back now", log)
        self.assertLess(log.index("copy: pause"), log.rindex("stand-in: a word is written into DiPO.exe"))
        self.assertNotIn(("restored", "restore: what was changed for the moved plane"), [(r[0], r[4]) for r in support.rows(out)])

    SECOND = "change DiPO.exe find 1000,2000 places 1-1 put 1000,2001"

    def test_only_what_was_changed_behind_the_line_goes_back_early(self):
        # Two changes in one program: one in front of "needs plane 4", one behind it. When the car sets the plane back,
        # the second goes back at once and the first waits for "restore".
        self.with_a_change("display-sets 4 748 480 10 414 4")
        self.unit.plant(P, 0x40200, 1000, 2000)
        self.unit.expects_writes(P, 0x40204, 0x40208)
        self.stick(FIND + "\n" + MOVE + "\nneeds plane 4\n" + self.SECOND + "\nplanes\npause 1\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.changes(log), [135, 87, 2001, 2000, 86, 134])
        self.assertIn("change: the plane no longer stands where this program put it: the 1 words that were changed for it are put back now", log)
        early = log.index("stand-in: a word is written into DiPO.exe (0d000001) at 40204: 000007d0")
        self.assertLess(early, log.index("copy: pause"))
        self.assertLess(log.index("copy: pause"), log.index("stand-in: a word is written into DiPO.exe (0d000001) at 4010c: 00000056"))

    def test_what_cannot_be_put_back_early_is_tried_three_times_and_then_waits_for_restore(self):
        self.with_a_change("display-sets 4 748 480 10 414 4")
        self.unit.line(f"nowrite-at {P:x} 40108 5 99 1")               # the word takes its first write, the change, and no write after it
        self.stick(MOVE + "\nneeds plane 4\n" + FIND + "\n" + "planes\n" * 6 + "restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(log.count("words that were changed for it are put back now"), 3)

    def test_after_the_early_way_back_no_later_line_of_the_plan_changes_anything(self):
        # What the plan needed is no longer there: a line behind the reading that would change something is left out.
        self.with_a_change("display-sets 4 748 480 10 414 4")
        self.unit.plant(P, 0x40200, 1000, 2000)
        self.stick(MOVE + "\nneeds plane 4\n" + FIND + "\nplanes\n" + self.SECOND + "\n" + MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.changes(log), [135, 87, 86, 134])       # the second change was never made (the made-up unit expects no write there)
        rows = [(r[0], r[4]) for r in support.rows(out)]
        self.assertIn(("left-out", self.SECOND), rows)
        self.assertIn(("left-out", MOVE), rows)
        self.assertIn("planes: the plane this plan needed moved does not stand so any more: no later line of this plan changes memory or moves a plane", log)

    def test_a_word_that_was_on_record_before_the_line_is_no_word_for_the_plane_though_it_is_changed_again_behind_it(self):
        again = "change DiPO.exe find 748,480,135,87,8,60 places 1-4 put 748,480,136,88,8,60"
        self.with_a_change("display-sets 4 748 480 10 414 4")
        self.stick(FIND + "\n" + MOVE + "\nneeds plane 4\n" + again + "\nplanes\npause 1\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.changes(log), [135, 87, 136, 88, 86, 134])
        self.assertNotIn("words that were changed for it are put back now", log)
        self.assertLess(log.index("copy: pause"), log.index("stand-in: a word is written into DiPO.exe (0d000001) at 4010c: 00000056"))

    def test_what_could_not_go_back_early_is_tried_again_at_the_next_reading_though_the_plane_is_off_the_record(self):
        # The car puts the plane where even its own height reaches below the screen... no: the car moves the enlarged plane
        # down, rule 8 takes this program's height out and the plane is off the record; the word that was changed for it
        # could not be written at that moment. The next reading has no plane on record to compare, and tries the word again.
        self.with_a_change("display-sets-place 4 414 4")               # reads 1 and 2 the move's, 3 the "needs" line's, 4 the reading's
        self.unit.line(f"nowrite-at {P:x} 40108 5 1 1")               # the word takes the change, refuses one write, and takes the next
        self.stick(MOVE + "\nneeds plane 4\n" + FIND + "\nplanes\nplanes\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(log.count("words that were changed for it are put back now"), 2)
        self.assertIn("planes: plane 4 is put back: shown 748 by 480 at 10,414", log)
        self.assertEqual(self.changes(log), [135, 87, 86, 134])
        self.assertLess(log.index("stand-in: a word is written into DiPO.exe (0d000001) at 40108: 00000086"), log.index("copy: restore"))
        self.assertEqual(self.record(), record_text())

    def test_while_the_plane_stands_moved_what_was_changed_for_it_stays(self):
        self.with_a_change()
        self.stick(MOVE + "\nneeds plane 4\n" + FIND + "\nplanes\nplanes\npause 1\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.changes(log), [135, 87, 86, 134])
        self.assertNotIn("words that were changed for it are put back now", log)
        self.assertLess(log.index("copy: pause"), log.rindex("stand-in: a word is written into DiPO.exe"))

    def test_where_no_plane_was_moved_what_follows_changes_nothing(self):
        self.with_a_change(expects=False)
        self.stick("needs plane 4\n" + FIND + "\n" + MOVE + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        rows = [(r[0], r[4].split(" ")[0]) for r in support.rows(out)][1:]
        self.assertEqual(rows[:3], [("not-there", "needs"), ("left-out", "change"), ("left-out", "plane")])
        self.assertEqual(self.changes(log), [])
        self.assertEqual(self.writes(log), [])

    def test_a_plane_that_the_car_has_set_since_does_not_count_as_moved(self):
        self.with_a_change("display-sets 4 748 480 10 414 3")          # the third read of plane 4 is the one that asks
        self.stick(MOVE + "\nneeds plane 4\n" + FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("not-there", [r[0] for r in support.rows(out)])
        self.assertEqual(self.changes(log), [])

    def test_a_move_that_did_not_come_about_does_not_count(self):
        for line in ("display-nowrite 5", "display-write-lies", "display-nowrite 5 2"):
            with self.subTest(driver=line):
                self.setUp()
                self.with_a_change(line)
                self.stick(MOVE + "\nneeds plane 4\n" + FIND + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertIn("not-there", [r[0] for r in support.rows(out)])
                self.assertEqual(self.changes(log), [])
                self.unit.close()

    def test_another_plane_than_the_one_that_was_moved_does_not_count(self):
        # Plane 5 holds the very numbers plane 4 was moved to: it is the record that names the plane, not the numbers.
        self.with_a_change("display-plane 5 748 848 10 64")
        self.stick(MOVE + "\nneeds plane 5\n" + FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("not-there", [r[0] for r in support.rows(out)])
        self.assertEqual(self.changes(log), [])

    def test_half_a_line_bars_what_follows(self):
        for line in ("needs plane", "needs plane four", "needs plane 4 now"):
            with self.subTest(line=line):
                self.setUp()
                self.with_a_change()
                self.stick(MOVE + "\n" + line + "\n" + FIND + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertIn("bad-line", [r[0] for r in support.rows(out)])
                self.assertEqual(self.changes(log), [])
                self.unit.close()


class Pausing(Changing):
    def test_a_pause_waits_and_does_nothing_else(self):
        self.stick("pause 3\n")
        code, log, out = self.run_unit("--job", "copy", "--wait-step-ms", "40", state=DONE)
        self.assertIn(("there", "pause: 3 s"), [(r[0], r[4]) for r in support.rows(out)])

    def test_a_pause_without_a_number_is_not_a_line(self):
        for line in ("pause", "pause soon", "pause 3 s"):
            with self.subTest(line=line):
                self.setUp()
                self.stick(line + "\n")
                code, log, out = self.run_unit("--job", "copy", "--wait-step-ms", "40")
                self.assertIn("unknown-line", [r[0] for r in support.rows(out)])
                self.unit.close()


if __name__ == "__main__":
    unittest.main()
