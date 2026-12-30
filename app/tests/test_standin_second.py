# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The plan's line for the second keeper ("second N", from version 0.9) in the whole program, on a made-up unit.

What the second keeper itself does to a phone program is tried in tests/test_second.py, in a test program of its own in
which the phone program has everything the keeper proves and the piece's logic inside. Here the whole program runs a plan:
the line begins the second keeper and ends it, with the stick's word and under the same refusals as "keep"; the plan's
"restore" and its end make the way back; and with a phone program whose library is not, stretch by stretch, the one this
program knows (the made-up unit's is not: it has the two stretches the keeper of version 0.8 proves and no more), nothing
at all is written into it and nothing is set aside in it.

    python -m unittest app.tests.test_standin_second
"""
from __future__ import annotations

import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from test_standin import DONE  # noqa: E402
from test_standin_keeper import Kept, WORD  # noqa: E402


class Second(Kept):
    def plan(self, lines: str, word: bool = True) -> str:
        """Carry out a plan; the log of the run."""
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)))
        stick = self.unit.stick(plan="file \\SD\\PartNumber\\PartNumber3.bin\n" + lines)
        if word:
            (stick / "RIDGE" / "write.txt").write_text(WORD)
        self.code, log, self.out = self.unit.run("--job", "copy", "--wait-ms", "100")
        return log

    def carried(self, lines: str, **how) -> str:
        log = self.plan(lines, **how)
        self.assertNotIn("VIOLATION", log, log)
        self.assertNotIn("HARM", log, log)
        self.assertIn(f"job: ended in state {DONE}", log, log)
        return log

    def last(self) -> list[str]:
        return [row[-1] for row in self.rows()]


class TheLine(Second):
    """Rule 1 of src/second.c: begun by the plan's line and by nothing else, and only with the stick's word for changes."""

    def test_the_line_begins_it_and_second_off_ends_it_and_a_library_that_is_not_proven_gets_nothing_written(self):
        self.phone_program()
        log = self.carried("second 3\npause 12\nsecond off\n")
        own = self.own(log, "second")
        self.assertEqual(own[0], "the second keeper begins; the stick allows step 3")
        self.assertTrue(any(line.startswith("the phone link's library is NOT as this program knows it: a stretch of its instructions has another "
                                            "checksum") and line.endswith("NOTHING IS WRITTEN, and the second screen is left alone") for line in own), own)
        self.assertEqual(own[-1], "the second keeper ends: the piece passes everything on, and the pointers are the library's own")
        self.assertEqual(self.writes(log), [])                               # not a word of the phone program
        self.assertNotIn("is set aside", log)
        self.assertIn("second: step 3", self.last())
        self.assertIn("second: off", self.last())

    def test_another_build_of_the_phone_program_is_never_written_to(self):
        import support
        self.phone_program(code=support.made_up_code(sum_wanted=0x0F5D5C05))
        log = self.carried("second 5\npause 10\nsecond off\n")
        self.assertTrue(any("ANOTHER BUILD than the one the places are known for" in line for line in self.own(log, "second")), log)
        self.assertEqual(self.writes(log), [])

    def test_without_the_sticks_word_the_phone_program_is_left_alone(self):
        self.phone_program()
        log = self.plan("second 3\npause 4\nsecond off\n", word=False)
        self.assertIn("second: the stick does not hold RIDGE\\write.txt: the phone program is left alone", log)
        self.assertEqual([line for line in self.own(log, "second") if "begins" in line], [])
        self.assertTrue(any(row[0] == "not-allowed" and row[-1].startswith("second 3") for row in self.rows()), self.rows())
        self.assertNotIn("VIOLATION", log)

    def test_a_step_is_a_number_from_one_to_five_and_nothing_else(self):
        for bad in ("0", "6", "12", "two", "3 4", "3x", ""):
            with self.subTest(bad=bad):
                self.setUp()
                self.phone_program()
                log = self.plan(f"second {bad}\npause 3\nsecond off\n")
                self.assertNotIn("VIOLATION", log)
                self.assertEqual([line for line in self.own(log, "second") if "begins" in line], [], bad)
                self.assertTrue(any(row[0] == "unknown-line" for row in self.rows()), self.rows())
                self.unit.close()

    def test_restore_ends_it(self):
        self.phone_program()
        log = self.carried("second 2\npause 6\nrestore\n")
        self.assertEqual(self.own(log, "second")[-1], "the second keeper ends: the piece passes everything on, and the pointers are the library's own")
        self.assertIn("second: ended at the way back", self.last())

    def test_the_end_of_the_plan_ends_a_second_keeper_that_no_line_ended(self):
        self.phone_program()
        log = self.carried("second 2\npause 6\n")
        self.assertIn("copy: the plan has come to its end with the second keeper at work: it is ended now, with its way back", log)
        self.assertIn("second: ended with the plan", self.last())

    def test_it_runs_beside_the_keeper_and_each_ends_by_its_own_line(self):
        self.car()
        log = self.carried("keep 7\nsecond 5\npause 15\nsecond off\nkeep off\n")
        self.assertEqual(self.own(log, "second")[0], "the second keeper begins; the stick allows step 5")
        self.assertEqual(self.own(log)[0], "the keeper begins; the stick allows stage 7")
        self.assertEqual(self.own(log)[-1], "the keeper ends: everything is put back")
        self.assertEqual([row for row in self.last() if row.startswith(("keep:", "second:"))], ["keep: stage 7", "second: step 5", "second: off", "keep: off"])


if __name__ == "__main__":
    unittest.main()
