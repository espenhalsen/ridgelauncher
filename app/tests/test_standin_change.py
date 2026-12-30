# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Changing words in the memory of another program (src/change.inc), against the made-up unit.

One test, or more, for each rule the code keeps: the stick's word; only what a line names; only
where what is expected is found; only the named program's own working memory, shown to be its
own; whole words, read back and written down; the proof on a copy of this program first; and a
way back, on a record that is on storage before anything is written.

The made-up unit holds the program to the same rules from the other side: a write that is not one
whole word, a write where the test expects none, into a page that is not in use, into code, into
memory that is not shown to be the program's alone, into the system's own program or a host, and
any change of a page's protection in a made-up program, each break the run with the word
VIOLATION or HARM, which `run_unit` refuses.

    python -m unittest discover -s app/tests -v
"""
from __future__ import annotations

import re
import struct
import sys
import unittest
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402
from test_standin import DONE, Standin  # noqa: E402

P = 0x0D000001                      # the made-up phone program
RUN = (748, 480, 134, 86, 8, 60)    # the six numbers of the phone picture's size, as the car's phone program holds them
PUT = (748, 480, 135, 87, 8, 60)    # and with one millimetre more each way
FIND = "change DiPO.exe find 748,480,134,86,8,60 places 1-4 put 748,480,135,87,8,60"
DATA = "\\HDD3\\Qt\\0x48410002\\data"
FILES = ("changed.txt", "changed.2.txt")   # the record's two files, written in turn


def run_of(numbers: tuple[int, ...], put: tuple[int, ...], at: int) -> tuple[int, int, int]:
    """What the record says of the run a word was found in, for a run of these numbers at this address of which the
    line changes the ones that differ in `put`: where it begins, its shape (how many numbers, and which are changed),
    and the checksum of the numbers the line leaves as they are."""
    shape, kept = len(numbers), b""
    for k, (a, b) in enumerate(zip(numbers, put)):
        if a != b:
            shape |= 1 << (8 + k)
        else:
            kept += struct.pack("<I", a)
    return at, shape, zlib.crc32(kept) if kept else 0


def record_text(sequence: int, *entries: tuple, before: bool = False, runs: bool = False) -> bytes:
    """A record as the program writes it: (program id, address, before, after, also, name) for each word, and as a
    seventh, if it is given, where the word's stretch was set aside (0, not known, without it).
    Without more it is a record as versions 0.5.1 and 0.6.0 wrote it, which the program still reads.
    `before`: as version 0.5.0 wrote it, without the stretch.
    `runs`: as version 0.7.0 writes it, with the run each word was found in: the eighth to tenth of an entry
    (where it begins, its shape, the checksum of what was left as it was), or three noughts without them."""
    body = f"ridge changed words {1 if before else 3 if runs else 2} {sequence:08x}\r\n"
    for entry in entries:
        ident, address, was, after, also, name = entry[:6]
        stretch = "" if before else f"{(entry[6] if len(entry) > 6 else 0):08x} "
        run = "" if not runs else "%08x %08x %08x " % (tuple(entry[7:10]) if len(entry) > 9 else (0, 0, 0))
        body += f"{ident:08x} {address:08x} {was:08x} {after:08x} {also:08x} {stretch}{run}{name}\r\n"
    return (body + f"end {len(entries):08x} {zlib.crc32(body.encode('ascii')):08x}\r\n").encode("ascii")


def record_whole(text: bytes) -> tuple[int, list[list[bytes]]] | None:
    """The number of the write and the rows of one record file, or None when the file is not whole. As the program
    writes it now (nine numbers and the name in a row), or as versions 0.5.1 and 0.6.0 wrote it (six numbers and
    the name; a test may have left such a file, and a start that writes nothing leaves it as it is): its rows are
    handed back with three noughts where the run would stand."""
    for version, numbers in ((3, 9), (2, 6)):
        found = re.fullmatch(rb"(ridge changed words %d ([0-9a-f]{8})\r\n((?:[0-9a-f]{8} ){%d}\S+\r\n)*)end ([0-9a-f]{8}) ([0-9a-f]{8})\r\n" % (version, numbers), text)
        if not found or int(found.group(5), 16) != zlib.crc32(found.group(1)):
            continue
        rows = [line.split(b" ") for line in found.group(1).split(b"\r\n")[1:-1]]
        if len(rows) != int(found.group(4), 16):
            return None
        if version == 2:
            rows = [row[:6] + [b"00000000"] * 3 + row[6:] for row in rows]
        return int(found.group(2), 16), rows
    return None


def record_rows(text: bytes) -> tuple[int, list[tuple[int, int, int, int, int, int, str]]] | None:
    """The number of the write and the words of one record file, each with its stretch, or None when the file is not whole."""
    whole = record_whole(text)
    return None if whole is None else (whole[0], [(*(int(x, 16) for x in row[:6]), row[9].decode("ascii")) for row in whole[1]])


def record_runs(text: bytes) -> dict[int, tuple[int, int, int]] | None:
    """By each word's address: the run it was found in, as the record has it (where it begins, its shape, the checksum)."""
    whole = record_whole(text)
    return None if whole is None else {int(row[1], 16): tuple(int(x, 16) for x in row[6:9]) for row in whole[1]}


def record_read(text: bytes) -> tuple[int, list[tuple[int, int, int, int, int, str]]] | None:
    """The same without the stretches: (program id, address, before, after, also, name) for each word."""
    whole = record_rows(text)
    return None if whole is None else (whole[0], [(*row[:5], row[6]) for row in whole[1]])


class Changing(Standin):
    def program(self, *own: tuple[int, int], ident: int = P, name: str = "DiPO.exe", flags: str = "", private: bool = True) -> None:
        """A made-up program: its image reaches from 10000 to 30000, and behind it lie the stretches it may write.

        Each stretch is the part in use of a piece of memory that was set aside with two pages more, as a heap that
        can still grow is on the unit: those two pages are what shows the piece to be the program's own. It has one
        library loaded, as every program of the unit has: the proof that a handle reads what it should is made there."""
        self.unit.program(ident, name, readable=[(0x11000, 0x30000), *own], extent=0x20000, flags=flags)
        self.unit.library(ident, "lib.dll", 0x40100000, 0x4000)
        if private:
            for start, end in own:
                self.unit.alloc(ident, start, end + 0x2000)

    def a_phone_program(self, *places: int) -> None:
        """The phone program with two stretches of its own, and the six numbers at the places named."""
        self.program((0x40000, 0x44000), (0x50000, 0x52000))
        for at in places:
            self.unit.plant(P, at, *RUN)
            self.unit.expects_writes(P, at + 8, at + 16)             # the two millimetre numbers, and nothing else

    def stick(self, plan: str, word: bool = True) -> Path:
        self.unit.file("\\SD\\PartNumber\\PartNumber3.bin", bytes(range(256)) * 3)
        stick = self.unit.stick(plan="file \\SD\\PartNumber\\PartNumber3.bin\n" + plan)
        if word:
            (stick / "RIDGE" / "write.txt").write_text("changes in memory are asked for\r\n")
        return stick

    def written(self, log: str, name: str = "DiPO.exe") -> list[tuple[int, int]]:
        """(address, value) of every word the program wrote into that made-up program, in order."""
        found = re.findall(r"stand-in: a word is written into %s \([0-9a-f]+\) at ([0-9a-f]+): ([0-9a-f]+)" % re.escape(name), log)
        return [(int(a, 16), int(v, 16)) for a, v in found]

    def rows(self, out: Path) -> list[tuple[str, str]]:
        return [(r[0], r[4]) for r in support.rows(out) if r[4].startswith("change ") or r[4] == "restore"]

    def words(self, out: Path, name: str, at: int, count: int) -> tuple[int, ...]:
        """Words out of a copy that "own" made of the stretch that holds this address."""
        for folder in (out / "memory").iterdir():
            if not re.fullmatch(r"%s-[0-9a-f]{8}" % re.escape(name), folder.name):
                continue
            for file in folder.iterdir():                          # one file a stretch, named by its address
                start = int(file.stem, 16)
                if start <= at < start + file.stat().st_size:
                    return struct.unpack_from(f"<{count}I", file.read_bytes(), at - start)
        raise AssertionError(f"no copy holds {at:x}")

    def record_files(self) -> dict[str, tuple[int, list] | None]:
        """What each of the record's two files holds now; absent files are left out."""
        return {name: record_read(self.unit.real(DATA + "\\" + name).read_bytes()) for name in FILES if self.unit.real(DATA + "\\" + name).exists()}

    def record(self) -> list[tuple[int, int, int, int, int, str]]:
        """The words on record: those of the whole file that was written last."""
        whole = [r for r in self.record_files().values() if r is not None]
        self.assertTrue(whole, "no record file is whole")
        return max(whole)[1]

    def stretches(self) -> dict[int, int]:
        """Where the stretch of each word on record was set aside, by the word's address: from the whole file written last."""
        whole = [record_rows(self.unit.real(DATA + "\\" + name).read_bytes()) for name in FILES if self.unit.real(DATA + "\\" + name).exists()]
        return {row[1]: row[5] for row in max(r for r in whole if r is not None)[1]}

    def runs(self) -> dict[int, tuple[int, int, int]]:
        """The run of each word on record, by the word's address: from the whole file written last."""
        files = [self.unit.real(DATA + "\\" + name).read_bytes() for name in FILES if self.unit.real(DATA + "\\" + name).exists()]
        whole = [(record_whole(f)[0], record_runs(f)) for f in files if record_whole(f) is not None]
        return max(whole, key=lambda w: w[0])[1]

    def leave_record(self, sequence: int, *entries, file: str = FILES[0], before: bool = False, runs: bool = False) -> None:
        self.unit.file(DATA + "\\" + file, record_text(sequence, *entries, before=before, runs=runs))


class TheSticksWord(Changing):
    """Rule 1."""

    def test_without_the_sticks_word_nothing_is_changed_and_nothing_is_even_started(self):
        self.a_phone_program(0x40100)
        self.stick(FIND + "\n", word=False)
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows(out), [("not-allowed", FIND)])
        self.assertEqual(self.written(log), [])
        self.assertNotIn("is to be changed on purpose", log)        # not even the copy for the proof
        self.assertIn("change: the stick does not hold RIDGE\\write.txt: nothing is changed", log)
        self.assertEqual(self.record_files(), {})                    # and no record is made

    def test_with_the_sticks_word_the_log_says_so_once(self):
        self.a_phone_program(0x40100)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(log.count("change: the stick holds RIDGE\\write.txt"), 1)


class TheProof(Changing):
    """Rule 6: before anything of the car's is changed, the same is done to a copy of this program."""

    def test_it_comes_first_and_both_kinds_hold(self):
        self.a_phone_program(0x40100)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        order = ["change: the proof first",
                 "stand-in: a copy of the program that is to be changed on purpose is started",
                 "is ready: its numbers stand at",
                 "stand-in: a word is written into the copy that is to be changed, at its numbers: 0000aaaa",
                 "stand-in: a word is written into the copy that is to be changed, at its numbers: 0000bbbb",
                 "change: the copy says in its own memory that it saw its numbers change",
                 "stand-in: a word is written into the copy that is to be changed, at its instruction: e30a0502",
                 "change: the copy's page was opened for that write and closed again; the system said yes to telling the processor",
                 "stand-in: the copy that is to be changed ends with code 23",
                 "it saw its numbers change and its instruction change",
                 "change: proven for memory that can be written: yes; for memory that cannot (code): yes",
                 "stand-in: a word is written into DiPO.exe"]
        at = 0
        for wanted in order:
            found = log.find(wanted, at)
            self.assertGreaterEqual(found, 0, wanted + "\n" + log)
            at = found
        self.assertRegex(log, r"change: the copy ended with code 23, \d+ ms after its instruction was written")

    def test_a_copy_that_is_gone_before_its_instruction_is_touched_is_said_to_be_gone_and_no_numbers_are_made_up(self):
        # As in the car (T-0012): the copy said that it saw its numbers change and faulted a moment later. What it
        # said stands; its instruction is not written; and the log prints no state of a page nobody answered for.
        self.a_phone_program(0x40100)
        self.unit.line("target-dies")
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("change: the copy says in its own memory that it saw its numbers change", log)
        self.assertIn("change: the copy has ended already, before its instruction was touched: its instruction is not written", log)
        self.assertNotIn("at its instruction", log)                  # the made-up unit saw no write there
        self.assertNotIn("is not what it should be", log)
        self.assertIn("change: the copy ended with code 3, which says nothing about what it saw", log)
        self.assertIn("change: proven for memory that can be written: yes; for memory that cannot (code): NO", log)
        self.assertEqual(self.rows(out), [("changed", FIND)])
        self.assertEqual([v for _, v in self.written(log)], [135, 87])

    def test_a_page_the_system_does_not_answer_for_is_said_to_be_unanswered_and_no_numbers_are_printed_for_it(self):
        self.a_phone_program(0x40100)
        self.unit.line("target-unanswered")
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertRegex(log, r"change: the system gives no answer about the copy's page of [0-9a-f]+ \(a program that has ended is not answered for\)")
        self.assertNotIn("is not what it should be", log)
        self.assertNotIn("at its instruction", log)
        self.assertIn("change: proven for memory that can be written: yes; for memory that cannot (code): NO", log)

    def test_it_is_made_once_in_a_run(self):
        self.a_phone_program(0x40100)
        self.stick(FIND + "\n" + "change DiPO.exe find 748,480,135,87,8,60 places 1-4 put 748,480,134,86,8,60\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(log.count("change: the proof first"), 1)
        self.assertEqual([v for _, v in self.written(log)], [135, 87, 134, 86])

    def refused_for_want_of_proof(self, line: str, said: str):
        self.a_phone_program(0x40100)
        self.unit.line(line)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertRegex(log, said)
        self.assertEqual(self.rows(out), [("no-proof", FIND)])
        self.assertEqual(self.written(log), [])
        self.assertNotIn("copy: opening DiPO.exe", log)             # the program of the car was not even opened
        return log

    def test_a_copy_that_sees_nothing_stops_everything(self):
        log = self.refused_for_want_of_proof("target-deaf both", r"change: the copy ended with code 20, \d+ ms after its instruction was written: it saw nothing change")
        self.assertIn("proven for memory that can be written: NO; for memory that cannot (code): NO", log)

    def test_a_copy_that_does_not_see_its_numbers_change_stops_everything_though_it_saw_its_instruction(self):
        log = self.refused_for_want_of_proof("target-deaf numbers", r"change: the copy ended with code 22")
        self.assertIn("proven for memory that can be written: NO; for memory that cannot (code): yes", log)
        self.assertIn("change: the proof for memory that can be written did not hold: nothing is changed by this line", log)

    def test_a_copy_that_cannot_be_started_stops_everything(self):
        self.refused_for_want_of_proof("notarget", "change: the copy could not be started: nothing is proven, and nothing is changed in this run")

    def test_what_the_copy_said_of_its_numbers_stands_whatever_becomes_of_it_afterwards(self):
        # The copy says in its own memory that it saw its numbers change, and that is read before its instruction is
        # touched. A copy that then ends with a code that says nothing (3 is what a copy of the program ends with when
        # it faults; 39 has the right two low bits and is no word of the copy's), or does not end at all, has still said it.
        for line, said in (("target-code 3", "change: the copy ended with code 3, which says nothing about what it saw: nothing is proven"),
                           ("target-code 39", "change: the copy ended with code 39, which says nothing about what it saw: nothing is proven"),
                           ("target-hangs", "change: the copy had not ended after 12000 ms: nothing is proven")):
            with self.subTest(line=line):
                self.setUp()
                log = self.proven_for_numbers_only(line, said)
                self.assertRegex(log, r"change: the copy says in its own memory that it saw its numbers change, \d+ ms after they were written")

    def test_a_copy_that_neither_says_it_saw_its_numbers_change_nor_ends_with_a_word_about_it_proves_nothing(self):
        for line in ("target-code 3", "target-code 39", "target-code 259", "target-hangs"):
            with self.subTest(line=line):
                self.setUp()
                self.unit.line("target-quiet")
                log = self.refused_for_want_of_proof(line, "change: the copy did not say within 2000 ms that it saw its numbers change")
                self.assertIn("proven for memory that can be written: NO; for memory that cannot (code): NO", log)

    def test_a_copy_that_does_not_say_so_in_its_memory_is_believed_by_the_code_it_ends_with(self):
        self.a_phone_program(0x40100)
        self.unit.line("target-quiet")
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("change: the copy did not say within 2000 ms that it saw its numbers change", log)
        self.assertIn("proven for memory that can be written: yes", log)
        self.assertEqual([v for _, v in self.written(log)], [135, 87])

    def test_a_system_that_refuses_to_write_stops_everything(self):
        self.refused_for_want_of_proof("nowrite 5", r"change: the write at [0-9a-f]+ did not go through, error 5; the word holds 00001111 as before")

    def test_a_system_that_says_it_wrote_and_did_not_stops_everything(self):
        self.refused_for_want_of_proof("write-lies", r"change: the word at [0-9a-f]+ reads back as 00001111 after 0000aaaa was written: it is not counted as changed")

    def test_without_a_record_in_the_data_folder_nothing_is_written_not_even_into_the_copy(self):
        log = self.refused_for_want_of_proof("fail changed.txt 0",                  # no write to the record goes through
                                             "change: the copy's three words could not be put on record: nothing is written, and nothing is proven")
        self.assertNotIn("is written into the copy", log)

    def test_a_record_that_cannot_be_written_after_the_proof_leaves_nothing_proven(self):
        self.refused_for_want_of_proof("fail changed.2.txt 0", "change: the record of changed words was not written whole in the data folder")

    def proven_for_numbers_only(self, line: str, said: str, violation: str | None = None):
        self.a_phone_program(0x40100)
        self.unit.line(line)
        self.stick(FIND + "\n")
        code, log, out = self.unit.run("--job", "copy") if violation else self.run_unit("--job", "copy", state=DONE)
        self.assertRegex(log, said)
        self.assertIn("proven for memory that can be written: yes; for memory that cannot (code): NO", log)
        self.assertEqual([v for _, v in self.written(log)], [135, 87])          # the numbers are changed all the same
        if violation:
            self.assertIn(violation, log)
            self.assertNotIn("HARM", log)
        return log

    def test_code_that_cannot_be_opened_fails_the_proof_for_code_and_not_the_one_for_numbers(self):
        log = self.proven_for_numbers_only("noprotect 5", r"change: the system does not open the page of [0-9a-f]+ for writing, error 5: nothing is written")
        # Nothing is said to have happened "after its instruction was written" when it was not written.
        self.assertIn("change: the copy ended with code 21; its instruction was not written: it saw its numbers change, and not its instruction", log)
        self.assertNotIn("ms after its instruction was written", log)

    def test_a_page_of_the_copy_that_cannot_be_closed_again_fails_the_proof_for_code(self):
        # The made-up system leaves the copy's page open: its VIOLATION is expected, and it is the copy's page only.
        self.proven_for_numbers_only("protect-sticks", r"change: THE COPY'S PAGE OF [0-9a-f]+ COULD NOT BE CLOSED AGAIN: it was 20 before, and the system says 40 now",
                                     violation="VIOLATION: the page of the copy's instruction was left open for writing")

    def test_a_system_that_says_no_to_telling_the_processor_fails_the_proof_for_code_though_the_copy_saw_it(self):
        log = self.proven_for_numbers_only("noflush", "change: the copy's page was opened for that write and closed again; the system SAID NO to telling the processor")
        self.assertRegex(log, r"change: the copy ended with code 23, \d+ ms after its instruction was written")

    def test_a_record_that_lands_on_storage_otherwise_than_it_was_written_counts_as_not_written(self):
        log = self.refused_for_want_of_proof("garble changed.txt", "change: the record of changed words was not written whole in the data folder")
        self.assertNotIn("is written into the copy", log)             # the copy's words never got on record, so they were not written

    def test_a_copy_that_comes_to_its_new_instruction_late_was_not_shown_it_by_the_call(self):
        self.proven_for_numbers_only("target-late 2300", r"change: that is later than 2000 ms: the copy came to its new instruction by itself")

    def test_a_copy_that_is_slow_to_get_ready_is_waited_for(self):
        self.a_phone_program(0x40100)
        self.unit.line("target-slow 6")
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("proven for memory that can be written: yes", log)
        self.assertEqual([v for _, v in self.written(log)], [135, 87])

    def test_what_was_changed_in_the_copy_is_not_kept_on_record(self):
        self.a_phone_program(0x40100)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(sorted(entry[5] for entry in self.record()), ["DiPO.exe", "DiPO.exe"])


class NumbersThatAreLookedFor(Changing):
    """Rules 2, 3 and 5 for "change NAME find ...": the form the first change in the car has."""

    def test_they_are_changed_at_every_place_they_stand_and_nowhere_else(self):
        places = (0x40100, 0x41F00, 0x50800)
        self.a_phone_program(*places)
        self.stick("own DiPO.exe\n" + FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.check_copies(out)                                       # the copy made before the change holds the old numbers
        self.assertEqual(self.written(log), [(at + 8 + 4 * k, (135, 87)[k]) for at in places for k in range(2)])
        self.assertIn("change: the 6 numbers stand at 3 places in what DiPO.exe holds of its own", log)
        self.assertIn("change: 6 words changed at 3 places in DiPO.exe (0d000001)", log)
        self.assertEqual(self.rows(out), [("changed", FIND)])
        for at in places:
            self.assertEqual(self.words(out, "DiPO.exe.own", at, 6), RUN)
            self.assertIn(f"change: DiPO.exe (0d000001) at {at + 8:x}: 00000086 became 00000087", log)
            self.assertIn(f"change: DiPO.exe (0d000001) at {at + 12:x}: 00000056 became 00000057", log)

    def test_a_copy_made_afterwards_holds_the_new_numbers_and_everything_else_as_it_was(self):
        places = (0x40100, 0x50800)
        self.a_phone_program(*places)
        self.stick(FIND + "\nown DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        for at in places:
            self.assertEqual(self.words(out, "DiPO.exe.own", at, 6), PUT)
            self.unit.planted[(P, at + 8)] = 135                     # what the unit's memory holds now
            self.unit.planted[(P, at + 12)] = 87
        self.check_copies(out)                                       # byte for byte: nothing else has changed

    def test_only_the_numbers_that_differ_are_written(self):
        self.a_phone_program(0x40100)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log), [(0x40108, 135), (0x4010C, 87)])

    def test_the_log_says_nothing_between_the_look_at_a_place_and_its_last_write(self):
        # Rule 3: between the last look and the write there is nothing but the calls themselves. What the
        # program says of the words of a place comes after the made-up unit has taken the last of them.
        self.a_phone_program(0x40100, 0x40200)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        lines = [line.strip() for line in log.splitlines()]
        took = [i for i, line in enumerate(lines) if line.startswith("stand-in: a word is written into DiPO.exe")]
        said = [i for i, line in enumerate(lines) if re.search(r"change: DiPO\.exe \(0d000001\) at [0-9a-f]+: ", line)]
        self.assertEqual((len(took), len(said)), (4, 4))
        self.assertEqual(took[1], took[0] + 1)                       # the two writes of the first place, back to back
        self.assertEqual(took[3], took[2] + 1)                       # and of the second
        self.assertTrue(took[1] < said[0] < said[1] < took[2] < took[3] < said[2] < said[3], (took, said))

    def nothing_found_right(self, line: str, places: tuple[int, ...], said: str, row: str):
        self.a_phone_program(*places)
        self.stick(line + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn(said, log)
        self.assertEqual(self.rows(out), [(row, line)])
        self.assertEqual(self.written(log), [])
        return log

    def test_found_at_fewer_places_than_the_line_allows_and_nothing_is_written(self):
        log = self.nothing_found_right(FIND.replace("places 1-4", "places 2-4"), (0x40100,), "change: the 6 numbers stand at 1 places",
                                       "found-at-another-number-of-places")
        self.assertIn("change: the line allows 2 to 4 places: nothing is written", log)

    def test_found_at_more_places_than_the_line_allows_and_nothing_is_written(self):
        self.nothing_found_right(FIND.replace("places 1-4", "places 1-2"), (0x40100, 0x40200, 0x40300), "change: the 6 numbers stand at 3 places",
                                 "found-at-another-number-of-places")

    def test_found_nowhere_and_nothing_is_written(self):
        self.nothing_found_right(FIND, (), "change: the 6 numbers stand at 0 places", "found-at-another-number-of-places")

    def test_places_that_lie_over_each_other_are_not_changed(self):
        self.program((0x40000, 0x44000))
        self.unit.plant(P, 0x40100, 5, 5, 5)                          # "5,5" stands at 40100 and at 40104
        line = "change DiPO.exe find 5,5 places 1-4 put 6,6"
        self.stick(line + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("change: the places at 40100 and 40104 lie over each other: nothing is written", log)
        self.assertEqual(self.rows(out), [("places-overlap", line)])
        self.assertEqual(self.written(log), [])

    def test_numbers_that_lie_across_two_pages_are_found(self):
        at = 0x41000 - 8                                              # two numbers at the end of one page, four at the start of the next
        self.a_phone_program(at)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log), [(0x41000, 135), (0x41004, 87)])

    def test_numbers_at_an_address_that_is_no_multiple_of_four_are_no_place(self):
        self.program((0x40000, 0x44000))
        self.unit.plant(P, 0x40102, *RUN)                             # the same bytes, two bytes off
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("change: the 6 numbers stand at 0 places", log)
        self.assertEqual(self.written(log), [])

    def test_the_programs_code_and_its_libraries_are_not_searched(self):
        self.a_phone_program(0x40100)
        self.unit.plant(P, 0x12000, *RUN)                             # in its image: code and constants
        self.unit.plant(P, 0x40101000, *RUN)                          # in a library
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("change: the 6 numbers stand at 1 places", log)
        self.assertEqual(self.written(log), [(0x40108, 135), (0x4010C, 87)])

    def test_a_guard_and_memory_that_stands_for_a_device_are_never_touched_by_the_search(self):
        self.a_phone_program(0x40100)
        self.unit.guard(P, 0x60000, 0x61000)
        self.unit.unused(P, 0x61000, 0x64000)
        self.unit.device(P, 0x64000, 0x66000)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)   # run_unit refuses HARM
        self.assertEqual(self.written(log), [(0x40108, 135), (0x4010C, 87)])

    def test_numbers_that_change_after_the_search_are_left_alone_at_whichever_look_sees_it(self):
        # The word at 40108 is read four times before it is written: by the search, by the look at every
        # place, by the look at this place right before its writes, and by the write itself.
        for read, said in ((2, "change: the word at 40108 is 0000008c, not the 00000086 that is expected: nothing is written"),
                           (3, "change: at 40100 the numbers are no longer what was looked at a moment ago: nothing more is written"),
                           (4, "change: the word at 40108 is 0000008c, not the 00000086 that is expected: nothing is written")):
            with self.subTest(read=read):
                self.setUp()
                self.a_phone_program(0x40100)
                self.unit.line(f"drift {P:x} 40108 140 {read}")       # as when the program itself writes the word then
                self.stick(FIND + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertIn(said, log)
                self.assertEqual(self.rows(out), [("not-carried-out", FIND)])
                self.assertEqual(self.written(log), [])
                if read > 2:
                    self.assertEqual(self.record(), [])               # it was on record by then, and is off it again

    def test_a_line_that_cannot_be_carried_out_whole_is_undone(self):
        places = (0x40100, 0x40200, 0x40300)
        self.a_phone_program(*places)
        self.unit.line(f"nowrite-at {P:x} 4030c 5")                   # the last word of the last place is refused
        self.stick(FIND + "\nown DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows(out), [("not-carried-out", FIND)])
        self.assertIn("change: the write at 4030c did not go through, error 5; the word holds 00000056 as before", log)
        # Five words went in, and the same five came out again, the last first.
        went = self.written(log)
        self.assertEqual(went[:5], [(0x40108, 135), (0x4010C, 87), (0x40208, 135), (0x4020C, 87), (0x40308, 135)])
        self.assertEqual(went[5:], [(0x40308, 134), (0x4020C, 86), (0x40208, 134), (0x4010C, 86), (0x40108, 134)])
        for at in places:
            self.assertEqual(self.words(out, "DiPO.exe.own", at, 6), RUN)
        self.check_copies(out)
        self.assertEqual(self.record(), [])                           # nothing is left on record

    def test_a_program_that_ends_while_it_is_searched_is_not_changed(self):
        self.program((0x40000, 0x44000), (0x50000, 0x52000), flags="ends 4")   # it is gone after four reads of its memory
        self.unit.plant(P, 0x40100, *RUN)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("THE SEARCH WAS NOT MADE WHOLE", log)
        self.assertEqual(self.rows(out), [("search-not-whole", FIND)])
        self.assertEqual(self.written(log), [])

    def test_a_stretch_of_addresses_the_system_does_not_answer_about_stops_the_search(self):
        self.a_phone_program(0x40100, 0x50800)
        self.unit.line(f"silent-at {P:x} 48000 49000")                # one page between the two stretches: free, as far as anyone knows
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("change: the 6 numbers stand at 1 places in what DiPO.exe holds of its own; THE SEARCH WAS NOT MADE WHOLE", log)
        self.assertIn("change: the system gave no answer about its addresses from 48000 on", log)
        self.assertEqual(self.rows(out), [("search-not-whole", FIND)])
        self.assertEqual(self.written(log), [])

    def test_a_page_of_its_own_that_cannot_be_read_stops_the_search(self):
        self.a_phone_program(0x40100)
        self.unit.line(f"noread-at {P:x} 51000 52000")                # in use and writable, says the system; the read fails
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("change: the 6 numbers stand at 1 places in what DiPO.exe holds of its own; THE SEARCH WAS NOT MADE WHOLE", log)
        self.assertIn("change: 1 pages of what it holds of its own could not be read", log)
        self.assertEqual(self.rows(out), [("search-not-whole", FIND)])
        self.assertEqual(self.written(log), [])

    def test_a_word_that_cannot_be_read_is_not_written_at_whichever_look_it_fails(self):
        # A word at a named address is read three times before it is written: by the look at every place,
        # by the look at its place right before the writes, and by the write itself.
        for read, said in ((1, "change: the word at 40200 cannot be read: nothing is written"),
                           (2, "change: at 40200 the numbers are no longer what was looked at a moment ago: nothing more is written"),
                           (3, "change: the word at 40200 cannot be read: nothing is written")):
            with self.subTest(read=read):
                self.setUp()
                self.program((0x40000, 0x44000))
                self.unit.plant(P, 0x40200, 414)
                self.unit.line(f"noread-at {P:x} 40200 40204 {read}")
                line = "change DiPO.exe at 40200 expect 414 put 314"
                self.stick(line + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertIn(said, log)
                self.assertEqual(self.rows(out), [("not-carried-out", line)])
                self.assertEqual(self.written(log), [])

    def test_a_page_that_is_no_longer_one_the_program_can_write_at_the_last_looks_is_not_written(self):
        # A word at a named address has its page asked about three times before it is written: by the look at every
        # place, by the look at its place right before the writes, and by the write itself.
        for asked, said in ((2, "change: at 41200 the numbers are no longer what was looked at a moment ago: nothing more is written"),
                            (3, "change: the page of 41200 is no longer what it was when it was looked at: nothing is written there")):
            with self.subTest(asked=asked):
                self.setUp()
                self.program((0x40000, 0x44000))
                self.unit.plant(P, 0x41200, 414)
                self.unit.line(f"closes {P:x} 41000 {asked}")
                line = "change DiPO.exe at 41200 expect 414 put 314"
                self.stick(line + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertIn(said, log)
                self.assertEqual(self.rows(out), [("not-carried-out", line)])
                self.assertEqual(self.written(log), [])
                self.assertEqual(self.record(), [])

    def test_a_write_the_system_says_it_made_and_did_not_is_not_counted_and_leaves_no_record(self):
        self.a_phone_program(0x40100)
        self.unit.line(f"write-lies {P:x}")
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("change: the word at 40108 reads back as 00000086 after 00000087 was written: it is not counted as changed", log)
        self.assertEqual(self.rows(out), [("not-carried-out", FIND)])
        self.assertEqual(self.record(), [])

    def test_a_word_that_holds_a_third_number_after_the_write_is_the_programs_own_again(self):
        self.a_phone_program(0x40100)
        self.unit.line(f"write-garbles {P:x}")                        # as when the program writes the word in the same moment
        self.stick(FIND + "\nrestore\nown DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("change: THE WORD AT 40108 HOLDS 00010087 AFTER 00000087 WAS WRITTEN OVER 00000086: the program has written it itself "
                      "in the meantime; it is the program's own again, left alone and off the record", log)
        self.assertEqual(self.rows(out), [("not-carried-out", FIND), ("nothing-to-restore", "restore")])
        self.assertEqual(self.written(log), [(0x40108, 0x10087)])     # one write, and no second one over the program's own number
        self.assertEqual(self.words(out, "DiPO.exe.own", 0x40100, 6), (748, 480, 0x10087, 86, 8, 60))
        self.assertEqual(self.record(), [])

    def test_a_search_that_cannot_be_made_whole_changes_nothing(self):
        self.program((0x1000000, 0x1000000 + 66 * 0x100000))          # more of its own than a search reads
        self.unit.plant(P, 0x1000100, *RUN)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", timeout=600)
        self.assertIn("THE SEARCH WAS NOT MADE WHOLE", log)
        self.assertEqual(self.rows(out), [("search-not-whole", FIND)])
        self.assertEqual(self.written(log), [])


class WhichMemory(Changing):
    """Rule 4: only working memory that the system shows to be the named program's alone."""

    def refused(self, line: str, said: str, row: str = "not-carried-out"):
        self.stick(line + "\n")
        code, log, out = self.run_unit("--job", "copy")              # run_unit refuses HARM and VIOLATION: nothing was written or opened
        self.assertIn(said, log)
        self.assertEqual(self.rows(out), [(row, line)])
        self.assertEqual(self.written(log), [])
        return log

    def test_a_stretch_in_which_every_page_is_in_use_cannot_be_told_from_a_view_and_is_not_written_into(self):
        self.program((0x40000, 0x44000), private=False)
        self.unit.plant(P, 0x40100, *RUN)
        self.refused(FIND, "change: the memory at 40100 was set aside at 40000, and no page of its stretch is only set aside, "
                           "so that it cannot be told from a view of a file: nothing is written there")

    def test_a_view_of_a_file_is_not_written_into_though_its_pages_in_use_look_like_the_programs_own(self):
        self.program((0x40000, 0x44000), (0x60000, 0x62000), private=False)
        self.unit.alloc(P, 0x40000, 0x46000)
        self.unit.alloc(P, 0x60000, 0x64000, "viewrw")                # in use and writable, kind 20000, as the unit answers
        self.unit.plant(P, 0x60100, *RUN)
        self.refused(FIND, "change: the memory at 60100 was set aside at 60000, and its stretch is a view of a file, which other programs may share: "
                           "nothing is written there")

    def test_one_place_in_a_view_and_nothing_is_written_at_the_place_in_its_own_memory_either(self):
        self.program((0x40000, 0x44000), (0x60000, 0x62000), private=False)
        self.unit.alloc(P, 0x40000, 0x46000)
        self.unit.alloc(P, 0x60000, 0x64000, "viewrw")
        self.unit.plant(P, 0x40100, *RUN)
        self.unit.plant(P, 0x60100, *RUN)
        log = self.refused(FIND, "its stretch is a view of a file, which other programs may share")
        self.assertIn("change: the 6 numbers stand at 2 places", log)

    def test_the_data_of_a_program_file_is_not_written_into(self):
        self.program((0x40000, 0x44000), private=False)
        self.unit.alloc(P, 0x40000, 0x46000, "image")
        self.unit.plant(P, 0x40100, *RUN)
        self.refused(FIND, "change: the memory at 40100 was set aside at 40000, and its stretch is part of a program file: nothing is written there")

    def test_code_and_constants_of_a_program_of_the_car_are_not_changed_by_this_version(self):
        self.program((0x40000, 0x44000))
        image, _ = self.unit.image(P, 0x12000, 0x1000)
        was = struct.unpack_from("<I", image, 0x340)[0]              # what stands at 12340 in its code
        log = self.refused(f"change DiPO.exe at 12340 expect 0x{was:08x} put 0xE3001234",
                           "change: the page of 12340 is one the program cannot write itself (protection 20): code and constants of a program "
                           "of the car are not changed by this version")
        self.assertNotIn("is opened for writing", log)

    def test_an_address_in_the_part_where_libraries_lie_is_refused(self):
        self.program((0x40000, 0x44000))
        self.refused("change DiPO.exe at 40100040 expect 1 put 2",
                     "change: 40100040 is not in the part of the addresses a program has for itself: nothing is written")

    def test_the_highest_address_there_is_is_refused_too(self):
        # On the unit an address is 32 bits wide: four more than this one is nought.
        self.program((0x40000, 0x44000))
        self.refused("change DiPO.exe at fffffffc expect 1 put 2",
                     "change: fffffffc is not in the part of the addresses a program has for itself: nothing is written")

    def test_a_page_that_is_not_in_use_is_refused_by_the_systems_own_answer(self):
        self.program((0x40000, 0x44000))
        self.unit.unused(P, 0x60000, 0x62000)
        self.refused("change DiPO.exe at 60010 expect 1 put 2", "change: the page of 60010 is not in use and of an ordinary kind (state 2000")


class WhichPrograms(Changing):
    """Rule 4: never the system's own program, a host of drivers or services, the watchdog, or this program."""

    def test_nothing_is_changed_in_a_program_that_is_never_read(self):
        for name in ("udevice.exe", "servicesd.exe", "WatchDog.exe", "NK.EXE"):
            with self.subTest(name=name):
                self.setUp()
                self.program((0x40000, 0x42000), ident=0x0D000002, name=name)
                self.unit.plant(0x0D000002, 0x40100, *RUN)
                line = FIND.replace("DiPO.exe", name)
                self.stick(line + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.rows(out), [("left-alone", line)])
                self.assertEqual(self.written(log, name), [])
                self.assertNotIn(f"copy: opening {name}", log)

    def test_nothing_is_changed_in_this_program_or_a_copy_of_it(self):
        self.a_phone_program(0x40100)
        line = FIND.replace("DiPO.exe", "Ridge.exe")
        self.stick(line + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows(out), [("left-alone", line)])
        self.assertIn("change: Ridge.exe is a program nothing is ever changed in", log)

    def test_a_program_that_is_not_running_is_said_so(self):
        self.a_phone_program(0x40100)
        line = FIND.replace("DiPO.exe", "nosuch.exe")
        self.stick(line + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows(out), [("not-running", "change nosuch.exe")])


class LinesThatAreNotWhole(Changing):
    """Rule 2: half a line is never acted on."""

    BAD = ("change DiPO.exe",
           "change DiPO.exe find 748,480,134,86,8,60",
           "change DiPO.exe find 748,480,134,86,8,60 places 1-4",
           "change DiPO.exe find 748,480,134,86,8,60 places 1-4 put 748,480,135,87,8",          # one number short
           "change DiPO.exe find 748,480,134,86,8,60 places 1-4 put 748,480,135,87,8,60,1",      # one too many
           "change DiPO.exe find 748,480,134,86,8,60 places 1-4 put 748,480,134,86,8,60",        # nothing differs
           "change DiPO.exe find 748,480,134,86,8,60 places 0-4 put 748,480,135,87,8,60",        # nought places is no change
           "change DiPO.exe find 748,480,134,86,8,60 places 3-2 put 748,480,135,87,8,60",
           "change DiPO.exe find 748,480,134,86,8,60 places 1-9 put 748,480,135,87,8,60",        # more places than a line may name
           "change DiPO.exe find 748 places 1-1 put 749",                                        # one number is no run
           "change DiPO.exe find 748,x,134 places 1-4 put 748,480,135",
           "change DiPO.exe find 748,480,134,86,8,60 places 1-4 put 748,480,135,87,8,60 and more",
           "change DiPO.exe find 99999999999,1 places 1-1 put 1,1",                              # more than a word holds
           "change DiPO.exe find " + ",".join(["1"] * 17) + " places 1-1 put " + ",".join(["2"] * 17),   # a longer run than a line may name
           "change DiPO.exe at 40102 expect 0x86 put 0x87",                                      # no multiple of four
           "change DiPO.exe at expect 0x86 put 0x87",
           "change DiPO.exe at 40108 expect 0x86",
           "change DiPO.exe at 123456789 expect 1 put 2",                                        # more than an address holds
           "change DiPO.exe somewhere 1,2 put 3,4",
           "change " + "N" * 36 + ".exe find 1,2 places 1-1 put 3,4",                            # a name the record cannot hold whole
           "change Di\u00f8PO.exe find 1,2 places 1-1 put 3,4")                                  # nor one with a letter outside the plain ones

    def test_each_is_named_and_none_is_acted_on(self):
        self.a_phone_program(0x40100)
        stick = self.stick("")
        (stick / "RIDGE" / "plan.txt").write_bytes(("\n".join(self.BAD) + "\n").encode("utf-8"))
        code, log, out = self.run_unit("--job", "copy")
        rows = [(r[0], r[4]) for r in support.rows(out) if r[4].startswith("change ")]
        self.assertEqual([row[0] for row in rows], ["bad-line"] * len(self.BAD), rows)
        self.assertEqual(self.written(log), [])
        self.assertNotIn("change: the proof first", log)             # a line that is not whole does not even start the proof


class AWordAtAnAddress(Changing):
    """"change NAME at ...": words at a named address, in memory the program can write."""

    def test_a_word_of_its_own_working_memory_is_changed_and_put_back(self):
        self.program((0x40000, 0x44000))
        self.unit.plant(P, 0x40200, 414, 7)
        self.unit.expects_writes(P, 0x40200, 0x40204)
        line = "change DiPO.exe at 40200 expect 414,7 put 314,7"
        self.stick(line + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log), [(0x40200, 314), (0x40200, 414)])
        self.assertEqual(self.rows(out), [("changed", line), ("restored", "restore")])
        self.assertNotIn("is opened for writing", log)

    def test_another_word_than_the_one_expected_and_nothing_is_written(self):
        self.program((0x40000, 0x44000))
        self.unit.plant(P, 0x40200, 414, 7)
        line = "change DiPO.exe at 40200 expect 414,8 put 314,8"     # the second word, which would stay as it is, is not what the line says
        self.stick(line + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("change: the word at 40204 is 00000007, not the 00000008 that is expected: nothing is written", log)
        self.assertEqual(self.rows(out), [("not-carried-out", line)])
        self.assertEqual(self.written(log), [])


class TheWayBack(Changing):
    """Rule 7: what is to be changed is on record before it is written, and "restore" puts it back."""

    ONE = (P, 0x40108, 134, 135, 135, "DiPO.exe")
    TWO = (P, 0x4010C, 86, 87, 87, "DiPO.exe")

    def changed_before(self, *numbers: int) -> None:
        """The phone program as an earlier start of ours left it."""
        self.program((0x40000, 0x44000))
        self.unit.plant(P, 0x40100, *numbers)

    def test_every_changed_word_is_on_record_with_what_stood_there(self):
        self.a_phone_program(0x40100, 0x50800)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(sorted(self.record()), sorted((P, at + 8 + 4 * k, 134 - 48 * k, 135 - 48 * k, 135 - 48 * k, "DiPO.exe")
                                                       for at in (0x40100, 0x50800) for k in range(2)))

    def test_the_words_are_on_record_on_storage_before_the_first_of_them_is_written(self):
        # The made-up system refuses the very first write into the program, and the record cannot be written
        # after that: what is on storage is what was put there before the first word was tried, and it names both.
        self.a_phone_program(0x40100)
        self.unit.line(f"nowrite-at {P:x} 40108 5")
        self.unit.line("fail changed.2.txt 1")                        # that file's second write does not go through: the one after the line
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows(out), [("not-carried-out", FIND)])
        self.assertEqual(self.written(log), [])
        self.assertEqual(sorted(self.record_files()[FILES[0]][1]), [self.ONE, self.TWO])
        self.assertIn('change: the record on storage still names every word of this line; "restore" goes by what each word holds', log)

    def test_the_two_files_are_written_in_turn_and_the_newer_one_counts(self):
        self.a_phone_program(0x40100)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        files = self.record_files()
        self.assertEqual(sorted(files), sorted(FILES))
        (first, _), (second, words) = files[FILES[0]], files[FILES[1]]
        self.assertEqual((first, second), (3, 4))                     # the copy's words; the copy gone; this line's words; this line done
        self.assertEqual(sorted(words), [self.ONE, self.TWO])

    def test_restore_in_the_same_run_puts_everything_back(self):
        places = (0x40100, 0x50800)
        self.a_phone_program(*places)
        self.stick(FIND + "\nrestore\nown DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([v for _, v in self.written(log)], [135, 87, 135, 87, 86, 134, 86, 134])
        self.assertIn("change: 4 words put back; 0 could not be and are still on record", log)
        self.assertEqual(self.rows(out), [("changed", FIND), ("restored", "restore")])
        for at in places:
            self.assertEqual(self.words(out, "DiPO.exe.own", at, 6), RUN)
        self.check_copies(out)
        self.assertEqual(self.record(), [])

    def test_restore_in_a_later_start_works_from_the_record(self):
        self.changed_before(*PUT)
        self.unit.expects_writes(P, 0x40108, 0x40110)
        self.leave_record(7, self.ONE, self.TWO)
        self.stick("restore\nown DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("change: an earlier start left a record of 2 changed words", log)
        self.assertEqual(sorted(self.written(log)), [(0x40108, 134), (0x4010C, 86)])
        self.assertEqual(self.words(out, "DiPO.exe.own", 0x40100, 6), RUN)
        self.assertEqual(self.record(), [])
        self.assertGreater(max(r[0] for r in self.record_files().values()), 7)        # written anew, after the one that was left

    def test_a_word_that_the_system_refuses_to_write_for_a_moment_is_put_back_at_the_second_try(self):
        # One answer that fails must not leave a word changed: the way back is made again a moment later.
        self.changed_before(*PUT)
        self.unit.expects_writes(P, 0x40108, 0x40110)
        self.unit.line(f"nowrite-at {P:x} 40108 5 1")                 # refused once, and taken after that
        self.leave_record(7, self.ONE, self.TWO)
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows(out), [("not-all-restored", "restore"), ("restored", "restore")])
        self.assertEqual(log.count("copy: the way back left something on record that a second look may put back"), 1)
        self.assertEqual(sorted(self.written(log)), [(0x40108, 134), (0x4010C, 86)])
        self.assertEqual(self.record(), [])

    def test_a_word_that_the_system_never_takes_is_tried_three_times_and_stays_on_record(self):
        self.changed_before(*PUT)
        self.unit.expects_writes(P, 0x40108, 0x40110)
        self.unit.line(f"nowrite-at {P:x} 40108 5")
        self.leave_record(7, self.ONE, self.TWO)
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows(out), [("not-all-restored", "restore")] * 3)
        self.assertEqual(self.written(log), [(0x4010C, 86)])
        self.assertEqual(self.record(), [self.ONE])

    def test_a_write_of_the_record_that_was_cut_short_leaves_the_one_before_it_to_go_by(self):
        self.changed_before(*PUT)
        self.unit.expects_writes(P, 0x40108, 0x40110)
        self.leave_record(7, self.ONE, self.TWO)
        self.unit.file(DATA + "\\" + FILES[1], record_text(8, self.ONE)[:-9])        # the newer one, cut off inside its last line
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertRegex(log, r"change: record file 2 in the data folder is there and is not whole \(\d+ bytes\)")
        self.assertEqual(sorted(self.written(log)), [(0x40108, 134), (0x4010C, 86)])
        self.assertEqual(self.rows(out), [("restored", "restore")])

    def test_of_two_whole_files_the_one_written_last_counts(self):
        # The older file says a word is changed; the newer one says nothing is. The word holds what the older one calls
        # "written": the program itself may have put that number there since. Going by the older file would write over it.
        self.changed_before(*PUT)
        self.leave_record(7, self.ONE, self.TWO)
        self.leave_record(8, file=FILES[1])
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows(out), [("nothing-to-restore", "restore")])
        self.assertEqual(self.written(log), [])
        # And the other way round: the newer file is the first one.
        self.setUp()
        self.changed_before(*PUT)
        self.leave_record(9, file=FILES[0])
        self.leave_record(8, self.ONE, self.TWO, file=FILES[1])
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows(out), [("nothing-to-restore", "restore")])
        self.assertEqual(self.written(log), [])

    def test_a_record_that_is_there_and_cannot_be_read_stops_changing_and_putting_back(self):
        whole = record_text(7, self.ONE, self.TWO)
        for what, damaged in (("cut short", whole[:-9]),
                              ("one digit changed", whole.replace(b"00000087 00000087", b"00000088 00000087", 1)),
                              ("one line taken out", whole.replace(whole.split(b"\r\n")[2] + b"\r\n", b"", 1)),
                              ("something after its end", whole + b"x"),
                              ("another number of words than its last line says", whole.replace(b"end 00000002 ", b"end 00000003 ", 1)),
                              ("empty", b"")):
            with self.subTest(what=what):
                self.setUp()
                self.changed_before(*PUT)
                self.unit.file(DATA + "\\" + FILES[0], damaged)
                self.stick("change DiPO.exe find 748,480,135,87,8,60 places 1-4 put 748,480,136,88,8,60\nrestore\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertIn("change: THE RECORD OF CHANGED WORDS IS THERE AND CANNOT BE READ: nothing is changed and nothing is put back by this program", log)
                self.assertEqual([row[0] for row in self.rows(out)], ["record-not-readable", "record-not-readable"])
                self.assertEqual(self.written(log), [])
                self.assertNotIn("change: the proof first", log)
                self.assertEqual(self.unit.real(DATA + "\\" + FILES[0]).read_bytes(), damaged)   # and it is not written over

    def test_a_line_whose_words_cannot_be_put_on_record_is_not_carried_out(self):
        self.a_phone_program(0x40100)
        self.unit.line("fail changed.txt 1")                          # the first write of that file goes through (the copy's words), no later one
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("proven for memory that can be written: yes", log)
        self.assertIn("change: the words could not be put on record in the data folder: nothing is written", log)
        self.assertEqual(self.rows(out), [("no-record", FIND)])
        self.assertEqual(self.written(log), [])
        self.assertEqual(self.record_files()[FILES[1]][1], [])        # the newest whole record is the one from after the proof

    def test_a_record_without_room_for_a_whole_line_and_nothing_of_the_line_is_written(self):
        self.a_phone_program(0x40100, 0x40200)                        # four words to change
        self.program((0x40000, 0x42000), ident=0x0D000007, name="Other.exe")
        # The record holds 64 words; a line leaves three for the proof. 58 are taken: four more are one too many.
        full = [(0x0D000007, 0x40000 + 4 * k, 1, 2, 2, "Other.exe") for k in range(58)]
        self.leave_record(3, *full)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("change: the record has no room for the 4 words of this line: nothing is written", log)
        self.assertEqual(self.rows(out), [("record-full", FIND)])
        self.assertEqual(self.written(log), [])
        self.assertEqual(sorted(self.record()), sorted(full))

    def test_a_record_that_is_as_full_as_lines_can_make_it_still_has_room_for_the_proof_and_can_be_emptied(self):
        self.program((0x40000, 0x44000))
        full = [(P, 0x40100 + 4 * k, 1000 + k, 2000 + k, 2000 + k, "DiPO.exe") for k in range(61)]
        self.unit.plant(P, 0x40100, *(2000 + k for k in range(61)))   # as an earlier start left them
        self.unit.expects_writes(P, 0x40100, 0x40100 + 4 * 61)
        self.leave_record(3, *full)
        self.stick("restore\nown DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("proven for memory that can be written: yes", log)
        self.assertIn("change: 61 words put back; 0 could not be and are still on record", log)
        self.assertEqual(self.words(out, "DiPO.exe.own", 0x40100, 61), tuple(1000 + k for k in range(61)))
        self.assertEqual(self.record(), [])

    def test_words_of_a_program_that_is_no_longer_running_do_not_fill_the_record(self):
        self.a_phone_program(0x40100)
        stale = [(0x0D0000FF, 0x40000 + 4 * k, 134, 135, 135, "DiPO.exe") for k in range(64)]   # another start of that program, long gone
        self.leave_record(3, *stale)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("change: DiPO.exe (0d0000ff) is no longer running: its word at 40000 went with it and is off the record", log)
        self.assertEqual(sorted(self.record()), [self.ONE, self.TWO])
        self.assertEqual(self.written(log), [(0x40108, 135), (0x4010C, 87)])

    def test_a_word_that_holds_something_else_by_then_is_left_alone(self):
        self.changed_before(748, 480, 140, 87, 8, 60)                 # the first was changed again by the program itself
        self.unit.expects_writes(P, 0x4010C, 0x40110)
        self.leave_record(7, self.ONE, self.TWO)
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("change: the word at 40108 in DiPO.exe holds 0000008c, neither what was written nor what stood there: it is left alone", log)
        self.assertEqual(self.written(log), [(0x4010C, 86)])
        self.assertEqual(self.record(), [])

    def test_a_word_on_record_that_no_longer_lies_in_memory_shown_to_be_the_programs_own_is_not_written(self):
        # The record is a file: what it names is held to the same rules as what a line names.
        self.program((0x40000, 0x44000), (0x60000, 0x62000), private=False)
        self.unit.alloc(P, 0x60000, 0x64000, "viewrw")                # a view of a file, in use and writable
        self.unit.plant(P, 0x40108, 135)                              # in a stretch in which every page is in use
        self.unit.plant(P, 0x60108, 135)
        image, _ = self.unit.image(P, 0x12000, 0x1000)
        code_word = struct.unpack_from("<I", image, 0x340)[0]
        entries = [(P, 0x40108, 134, 135, 135, "DiPO.exe"), (P, 0x60108, 134, 135, 135, "DiPO.exe"),
                   (P, 0x12340, 1, code_word, code_word, "DiPO.exe"), (P, 0x40100040, 134, 135, 135, "DiPO.exe")]
        self.leave_record(7, *entries)
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")              # run_unit refuses HARM and VIOLATION: nothing was written
        self.assertEqual(self.rows(out), [("not-all-restored", "restore")])
        self.assertEqual(self.written(log), [])
        self.assertIn("change: 0 words put back; 4 could not be and are still on record", log)
        self.assertIn("its stretch is a view of a file, which other programs may share", log)
        self.assertIn("no page of its stretch is only set aside", log)
        self.assertEqual(sorted(self.record()), sorted(entries))

    def test_a_program_that_is_gone_took_its_words_with_it(self):
        self.changed_before(*PUT)
        self.leave_record(7, (0x0D0000FF, 0x40108, 134, 135, 135, "DiPO.exe"))       # another start of that program
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("change: DiPO.exe (0d0000ff) is no longer running: its word at 40108 went with it and is off the record", log)
        self.assertEqual(self.rows(out), [("nothing-to-restore", "restore")])
        self.assertEqual(self.written(log), [])
        self.assertEqual(self.record(), [])

    def test_restore_without_the_sticks_word_puts_nothing_back(self):
        self.changed_before(*PUT)
        self.leave_record(7, self.ONE)
        self.stick("restore\n", word=False)
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows(out), [("not-allowed", "restore")])
        self.assertEqual(self.written(log), [])
        self.assertEqual(self.record(), [self.ONE])

    def test_restore_puts_nothing_back_when_the_proof_does_not_hold_in_that_start(self):
        self.changed_before(*PUT)
        self.leave_record(7, self.ONE, self.TWO)
        self.unit.line("notarget")
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("change: the proof for memory that can be written did not hold: nothing is put back, and the record stays", log)
        self.assertEqual(self.rows(out), [("no-proof", "restore")])
        self.assertEqual(self.written(log), [])
        self.assertEqual(sorted(self.record()), [self.ONE, self.TWO])

    def test_restore_with_nothing_on_record_does_nothing(self):
        self.a_phone_program(0x40100)
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows(out), [("nothing-to-restore", "restore")])
        self.assertNotIn("change: the proof first", log)
        self.assertEqual(self.record_files(), {})

    def test_a_start_that_changes_something_keeps_what_an_earlier_start_left_on_record(self):
        self.a_phone_program(0x40100)
        self.program((0x40000, 0x42000), ident=0x0D000007, name="Other.exe")
        self.unit.plant(0x0D000007, 0x40300, 7)                       # as an earlier start left it: 5 stood there
        earlier = (0x0D000007, 0x40300, 5, 7, 7, "Other.exe")
        self.leave_record(3, earlier)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("change: an earlier start left a record of 1 changed words", log)
        self.assertEqual(sorted(self.record()), sorted([earlier, self.ONE, self.TWO]))

    def test_a_word_changed_twice_is_put_back_to_what_stood_there_first(self):
        self.program((0x40000, 0x44000))
        self.unit.plant(P, 0x40200, 414)
        self.unit.expects_writes(P, 0x40200, 0x40204)
        self.stick("change DiPO.exe at 40200 expect 414 put 314\nchange DiPO.exe at 40200 expect 314 put 214\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log), [(0x40200, 314), (0x40200, 214), (0x40200, 414)])
        self.assertEqual(self.record(), [])

    def test_a_word_the_program_wrote_itself_between_two_lines_is_put_back_to_the_programs_number(self):
        self.program((0x40000, 0x44000))
        self.unit.plant(P, 0x40200, 414)
        self.unit.expects_writes(P, 0x40200, 0x40204)
        self.unit.line(f"drift {P:x} 40200 500 5")                    # after the first line's four reads the program writes 500 there itself
        self.stick("change DiPO.exe at 40200 expect 414 put 314\nchange DiPO.exe at 40200 expect 500 put 600\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log), [(0x40200, 314), (0x40200, 600), (0x40200, 500)])   # back to 500, not to 414
        self.assertEqual(self.record(), [])


class TheWayBackKnowsAWordByItsRun(Changing):
    """Rule 7, from version 0.7.0. The phone program and the video chain make things for a phone session and hand them
    back when it is over; the memory of such a thing may be given out again. A word of the new thing that happens to
    hold the number this program wrote is not this program's word. So the record keeps, with each word, the run of
    numbers it was found in, and the way back puts a word back only while the numbers of that run that the line left
    as they were still stand beside it."""

    def later(self, *numbers: int) -> None:
        """The phone program in a later start of ours, with these six numbers where the run stood."""
        self.program((0x40000, 0x44000))
        self.unit.plant(P, 0x40100, *numbers)

    def on_record(self, run: tuple[int, int, int] | None = None) -> None:
        run = run or run_of(RUN, PUT, 0x40100)
        self.leave_record(1, (P, 0x40108, 134, 135, 135, "DiPO.exe", 0x40000, *run), (P, 0x4010C, 86, 87, 87, "DiPO.exe", 0x40000, *run), runs=True)

    def test_the_record_keeps_the_run_each_word_was_found_in(self):
        self.a_phone_program(0x40100, 0x50800)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.runs(), {at + 8 + 4 * k: run_of(RUN, PUT, at) for at in (0x40100, 0x50800) for k in range(2)})
        self.assertEqual(run_of(RUN, PUT, 0x40100)[1], 6 | 0b001100 << 8)   # six numbers, of which the third and the fourth are changed

    def test_words_whose_run_still_stands_are_put_back(self):
        self.later(*PUT)
        self.unit.expects_writes(P, 0x40108, 0x40110)
        self.on_record()
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log), [(0x4010C, 86), (0x40108, 134)])
        self.assertEqual(self.record(), [])
        self.assertEqual(self.rows(out), [("restored", "restore")])

    def test_a_word_among_other_numbers_than_it_was_found_among_is_left_alone_and_off_the_record(self):
        # Each of the four numbers the line left as they were, in turn: one of them is another number now. The two
        # words still hold what this program wrote, and until version 0.7.0 that alone had them written back.
        for k, other in ((0, 749), (1, 481), (4, 9), (5, 61)):
            with self.subTest(number=k):
                self.setUp()
                numbers = list(PUT)
                numbers[k] = other
                self.later(*numbers)                                  # and the made-up unit expects no write at all
                self.on_record()
                self.stick("restore\n")
                code, log, out = self.run_unit("--job", "copy", state=DONE)
                self.assertEqual(self.written(log), [])
                self.assertEqual(self.record(), [])
                self.assertEqual(log.count("no longer stand beside it: what it was part of is gone; it is left alone and is off the record"), 2)
                self.assertEqual(self.rows(out), [("restored", "restore")])
                self.unit.close()

    def test_a_word_the_car_has_set_back_itself_does_not_keep_the_other_from_going_back(self):
        # One of the two changed words holds what stood there first: the car's own doing. The numbers the line left
        # as they were all stand: the other word is this program's still, and goes back.
        self.later(748, 480, 134, 87, 8, 60)
        self.unit.expects_writes(P, 0x4010C, 0x40110)
        self.on_record()
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log), [(0x4010C, 86)])
        self.assertEqual(self.record(), [])

    def test_a_record_that_says_of_a_word_a_run_it_cannot_be_part_of_is_not_gone_by(self):
        whole = run_of(RUN, PUT, 0x40100)
        for what, run in (("the word is none of the numbers the line changed", (0x40100, 6 | 0b000011 << 8, whole[2])),
                          ("the run begins behind the word", (0x4010C, whole[1], whole[2])),
                          ("the run has no number", (0x40100, 0b001100 << 8, whole[2])),
                          ("a number beyond the run's end is marked as changed", (0x40100, 4 | 0b101100 << 8, whole[2])),
                          ("the run does not begin at a multiple of four", (0x40102, whole[1], whole[2])),
                          ("the run is longer than a line can name", (0x40100, 17 | 0b001100 << 8, whole[2])),
                          ("a shape and no run", (0, whole[1], whole[2]))):
            with self.subTest(what=what):
                self.setUp()
                self.later(*PUT)
                self.on_record(run)
                self.stick("restore\n" + FIND + "\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertIn("THE RECORD OF CHANGED WORDS IS THERE AND CANNOT BE READ", log)
                self.assertEqual(self.written(log), [])
                self.unit.close()

    def test_a_number_of_the_run_that_cannot_be_read_leaves_the_word_as_it_is_and_on_record(self):
        self.later(*PUT)
        self.unit.line(f"noread-at {P:x} 40100 40104")                 # the first of the six: the system calls its page in use, and the read fails
        self.on_record()
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.written(log), [])
        self.assertEqual(len(self.record()), 2)
        self.assertEqual(log.count("change: the numbers beside the word at "), 2 * 3)     # each of the two words, at each of the three tries of the way back
        self.assertEqual(log.count("cannot be read: it is left as it is and stays on record"), 2 * 3)
        self.assertEqual(self.rows(out)[-1], ("not-all-restored", "restore"))

    def test_no_number_of_a_run_is_read_from_a_page_that_is_not_in_use(self):
        # The run begins eight bytes in front of a page's end: its first two numbers lie in the page before the one
        # with the two changed words. The program has given that first page back (it is only set aside now), and the
        # second is still in use and still holds what this program wrote. The first page is asked about and not read:
        # the made-up unit would break the run with HARM for a read of it. What the words were part of is gone.
        at = 0x40FF8
        self.unit.program(P, "DiPO.exe", readable=[(0x11000, 0x30000), (0x41000, 0x44000)], extent=0x20000)
        self.unit.library(P, "lib.dll", 0x40100000, 0x4000)
        self.unit.alloc(P, 0x40000, 0x46000)
        self.unit.plant(P, at + 8, 135, 87, 8, 60)
        run = run_of(RUN, PUT, at)
        self.leave_record(1, (P, at + 8, 134, 135, 135, "DiPO.exe", 0x40000, *run), (P, at + 12, 86, 87, 87, "DiPO.exe", 0x40000, *run), runs=True)
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertNotIn("HARM", log)
        self.assertNotIn("VIOLATION", log)
        self.assertEqual(self.written(log), [])
        self.assertEqual(self.record(), [])
        self.assertEqual(log.count("no longer stand beside it: what it was part of is gone"), 2)

    def test_a_run_that_reaches_into_the_next_page_is_read_there_when_that_page_is_the_programs_too(self):
        at = 0x40FF8
        self.program((0x40000, 0x44000))
        self.unit.plant(P, at, *PUT)
        self.unit.expects_writes(P, at + 8, at + 16)
        run = run_of(RUN, PUT, at)
        self.leave_record(1, (P, at + 8, 134, 135, 135, "DiPO.exe", 0x40000, *run), (P, at + 12, 86, 87, 87, "DiPO.exe", 0x40000, *run), runs=True)
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log), [(at + 12, 86), (at + 8, 134)])
        self.assertEqual(self.record(), [])

    def test_a_line_whose_numbers_lie_over_another_lines_run_is_not_carried_out(self):
        # The second line would change a number the first line's words are known again by (and be changed by them in
        # turn): which of the two the way back then put back would hang on the order of the record.
        for second in ("change DiPO.exe find 480,135 places 1-1 put 481,135",          # over the first line's second and third number
                       "change DiPO.exe find 748,480,135,87,8,60 places 1-1 put 749,480,135,87,8,60",   # the same six, another one changed
                       "change DiPO.exe find 8,60 places 1-1 put 8,61",                                 # its last two, changing one it left as it was
                       # The other way round: this line would change one of the first line's two words and be known by the
                       # other, which goes back to 86 at the way back.
                       "change DiPO.exe find 135,87 places 1-1 put 136,87"):
            with self.subTest(second=second):
                self.setUp()
                self.a_phone_program(0x40100)
                self.stick(FIND + "\n" + second + "\nrestore\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.rows(out), [("changed", FIND), ("over-another-line", second), ("restored", "restore")])
                self.assertEqual([v for _, v in self.written(log)], [135, 87, 86, 134])
                self.assertIn("a line may not change what another line's way back goes by, nor be known by a word that goes back; nothing is written", log)
                self.assertEqual(self.record(), [])
                self.unit.close()

    def test_a_line_that_changes_only_words_that_are_on_record_themselves_is_let_through(self):
        # Two numbers, both of them words the first line changed: nothing that another word is known by is touched.
        again = "change DiPO.exe find 135,87 places 1-1 put 136,88"
        self.a_phone_program(0x40100)
        self.stick(FIND + "\n" + again + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows(out), [("changed", FIND), ("changed", again), ("restored", "restore")])
        self.assertEqual([v for _, v in self.written(log)], [135, 87, 136, 88, 86, 134])
        self.assertEqual(self.record(), [])

    def test_the_same_run_changed_a_second_time_is_let_through(self):
        again = "change DiPO.exe find 748,480,135,87,8,60 places 1-4 put 748,480,136,88,8,60"
        self.a_phone_program(0x40100)
        self.stick(FIND + "\n" + again + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows(out), [("changed", FIND), ("changed", again), ("restored", "restore")])
        self.assertEqual([v for _, v in self.written(log)], [135, 87, 136, 88, 86, 134])    # and the way back gives what stood there first
        self.assertEqual(self.record(), [])

    def test_a_record_as_the_version_before_wrote_it_is_still_gone_by_word_for_word(self):
        # No run on record: the word is known by what it holds, as before. (Every older test of the way back leaves such a record.)
        self.later(749, 480, 135, 87, 8, 60)
        self.unit.expects_writes(P, 0x40108, 0x40110)
        self.leave_record(1, (P, 0x40108, 134, 135, 135, "DiPO.exe", 0x40000), (P, 0x4010C, 86, 87, 87, "DiPO.exe", 0x40000))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log), [(0x4010C, 86), (0x40108, 134)])


class TheWayBackWhenTheStretchHasChanged(Changing):
    """Rule 7 as the car taught it (T-0012). Between the change and the way back the phone program took the last
    set-aside pages of its stretch into use; after that the stretch shows nothing, and the way back was refused.
    What a stretch showed when a word in it was changed is on record with the word, and the way back goes by that."""

    ONE = (P, 0x40108, 134, 135, 135, "DiPO.exe")
    TWO = (P, 0x4010C, 86, 87, 87, "DiPO.exe")
    FULL = "every page of the stretch set aside at 40000 is in use now; the word at"

    def all_in_use(self, *numbers: int, shown: bool = True) -> None:
        """The phone program in a later start of ours: its stretch at 40000 is in use to its last page."""
        self.program((0x40000, 0x46000), private=False)
        self.unit.alloc(P, 0x40000, 0x46000)
        if shown:
            self.unit.shown(P, 0x40000)                               # it showed itself in the run that changed the words
        self.unit.plant(P, 0x40100, *numbers)

    def test_the_record_keeps_where_the_stretch_of_each_word_was_set_aside(self):
        self.a_phone_program(0x40100, 0x50800)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.stretches(), {0x40108: 0x40000, 0x4010C: 0x40000, 0x50808: 0x50000, 0x5080C: 0x50000})

    def test_the_way_back_is_made_in_a_stretch_the_program_took_into_use_whole_after_the_change(self):
        places = (0x40100, 0x41200)
        self.a_phone_program(*places)                                 # in use to 44000, set aside to 46000
        self.unit.grows(P, 0x44000, 0x46000, 4)                       # once the four words are written, the program takes the rest
        self.stick(FIND + "\nrestore\nown DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.rows(out), [("changed", FIND), ("restored", "restore")])
        self.assertEqual([v for _, v in self.written(log)], [135, 87, 135, 87, 86, 134, 86, 134])
        self.assertIn(self.FULL, log)
        self.assertIn("change: 4 words put back; 0 could not be and are still on record", log)
        for at in places:
            self.assertEqual(self.words(out, "DiPO.exe.own", at, 6), RUN)
        self.assertEqual(self.record(), [])

    def test_in_a_later_start_the_way_back_goes_by_the_stretch_on_record(self):
        self.all_in_use(*PUT)
        self.unit.expects_writes(P, 0x40108, 0x40110)
        self.leave_record(7, self.ONE + (0x40000,), self.TWO + (0x40000,))
        self.stick("restore\nown DiPO.exe\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn(self.FULL, log)
        self.assertEqual(sorted(self.written(log)), [(0x40108, 134), (0x4010C, 86)])
        self.assertEqual(self.words(out, "DiPO.exe.own", 0x40100, 6), RUN)
        self.assertEqual(self.record(), [])

    def test_without_a_stretch_on_record_a_stretch_that_shows_nothing_is_not_written_into(self):
        # A word that came on record without its stretch (the copy's words do; so does a record of version 0.5.0)
        # is held to what the stretch shows now, as before.
        for before in (False, True):
            with self.subTest(as_version_0_5_0_wrote_it=before):
                self.setUp()
                self.all_in_use(*PUT, shown=False)
                self.leave_record(7, self.ONE, self.TWO, before=before)
                self.stick("restore\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.rows(out), [("not-all-restored", "restore")])
                self.assertEqual(self.written(log), [])
                self.assertIn("no page of its stretch is only set aside, so that it cannot be told from a view of a file", log)
                self.assertEqual(sorted(self.record()), [self.ONE, self.TWO])
                self.unit.close()

    def test_a_record_as_version_0_5_0_wrote_it_is_read_and_its_words_put_back_where_the_stretch_shows_itself(self):
        self.program((0x40000, 0x44000))
        self.unit.plant(P, 0x40100, *PUT)
        self.unit.expects_writes(P, 0x40108, 0x40110)
        self.leave_record(7, self.ONE, self.TWO, before=True)
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertIn("change: an earlier start left a record of 2 changed words", log)
        self.assertEqual(sorted(self.written(log)), [(0x40108, 134), (0x4010C, 86)])
        self.assertEqual(self.record(), [])
        self.assertEqual(self.stretches(), {})                        # and what is written from now on is in today's form

    def test_each_word_goes_by_what_the_record_says_of_its_own_stretch(self):
        # Two words in one stretch that shows nothing now, one on record with the stretch and one without: the first
        # is put back and the second is not, whichever of them is come to first.
        for entries, back, left in (((self.ONE + (0x40000,), self.TWO), [(0x40108, 134)], [self.TWO]),
                                    ((self.ONE, self.TWO + (0x40000,)), [(0x4010C, 86)], [self.ONE])):
            with self.subTest(left=left):
                self.setUp()
                self.all_in_use(*PUT)
                self.unit.expects_writes(P, back[0][0], back[0][0] + 4)
                self.leave_record(7, *entries)
                self.stick("restore\n")
                code, log, out = self.run_unit("--job", "copy")
                self.assertEqual(self.written(log), back)
                self.assertEqual(self.record(), left)
                self.assertEqual(self.rows(out), [("not-all-restored", "restore")])
                self.unit.close()

    def test_a_stretch_the_system_does_not_answer_for_to_its_end_is_not_written_into_whatever_the_record_says(self):
        # The page that would say what a stretch is may lie behind a question the system does not answer. The unit
        # answers about every address, so a stretch ends with an answer; where there is none, nothing is taken for granted.
        self.all_in_use(*PUT)
        self.unit.line(f"silent-at {P:x} 45000 46000")                # the last page of the stretch: no answer
        self.leave_record(7, self.ONE + (0x40000,), self.TWO + (0x40000,))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.written(log), [])
        self.assertIn("the system gives no answer about a part of its stretch", log)
        self.assertEqual(self.rows(out), [("not-all-restored", "restore")])
        self.assertEqual(sorted(self.record()), [self.ONE, self.TWO])

    def test_a_word_on_record_from_another_stretch_that_a_line_changes_anew_is_a_new_word(self):
        # On record: the word at 40108, changed from 134 to 135 in a stretch that was set aside at 30000. Another
        # stretch lies there now, and the word holds 135. A line changes it to 136. What the way back puts there
        # then is the 135 that stood in this stretch, not the 134 of the one that is gone.
        self.program((0x40000, 0x44000))
        self.unit.plant(P, 0x40108, 135)
        self.unit.expects_writes(P, 0x40108, 0x4010C)
        self.leave_record(7, self.ONE + (0x30000,))
        line = "change DiPO.exe at 40108 expect 135 put 136"
        self.stick(line + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([v for _, v in self.written(log)], [136, 135])
        self.assertEqual(self.record(), [])

    def test_a_stretch_the_system_names_by_an_address_that_is_no_start_of_a_page_is_not_written_into(self):
        # Such a start could not be read back from the record either: the record holds starts of pages only.
        self.program((0x40000, 0x44000), private=False)
        self.unit.alloc(P, 0x40004, 0x46000)
        self.unit.plant(P, 0x41100, *RUN)
        self.stick(FIND + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows(out), [("not-carried-out", FIND)])
        self.assertEqual(self.written(log), [])
        self.assertIn("the system names no stretch that it was set aside with", log)
        self.assertEqual(self.record(), [])

    def test_after_a_wait_for_the_stick_the_way_back_goes_by_the_programs_that_run_then(self):
        # During a phone session the phone program may fault and be started anew. A list of programs made before
        # the wait still names the one that is gone; the way back after the wait asks afresh, finds it gone, and
        # takes its words off the record: they went with it.
        self.unit.program(P, "DiPO.exe", readable=[(0x11000, 0x30000), (0x40000, 0x44000)], extent=0x20000, flags="ends 3 gone")
        self.unit.library(P, "lib.dll", 0x40100000, 0x4000)
        self.unit.alloc(P, 0x40000, 0x46000)
        self.unit.plant(P, 0x40100, *PUT)
        self.leave_record(7, self.ONE + (0x40000,), self.TWO + (0x40000,))
        self.stick("own DiPO.exe\nstick 30\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", "--stick-go-ms", "200")
        self.assertIn("copy: the stick was there all the time", log)
        self.assertRegex(log, r"change: DiPO.exe \(0d000001\) is no longer running: its word at [0-9a-f]+ went with it and is off the record")
        self.assertEqual(self.rows(out), [("nothing-to-restore", "restore")])
        self.assertEqual(self.written(log), [])
        self.assertEqual(self.record(), [])

    def test_a_record_that_names_a_stretch_which_does_not_begin_at_a_page_is_not_a_whole_record(self):
        self.all_in_use(*PUT, shown=False)
        self.leave_record(7, self.ONE + (0x40004,), self.TWO + (0x40000,))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertIn("THE RECORD OF CHANGED WORDS IS THERE AND CANNOT BE READ", log)
        self.assertEqual(self.rows(out), [("record-not-readable", "restore")])
        self.assertEqual(self.written(log), [])

    def test_a_word_whose_stretch_is_another_one_now_is_left_alone_and_taken_off_the_record(self):
        # The stretch the word was changed in was set aside at 30000; what lies at the word's address now was set
        # aside at 40000. It holds the number that was written, by chance or not: it is not ours to write.
        self.program((0x40000, 0x44000))
        self.unit.plant(P, 0x40100, *PUT)
        self.leave_record(7, self.ONE + (0x30000,), self.TWO + (0x30000,))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log), [])
        self.assertIn("lay in a stretch set aside at 30000 when it was changed, and the system names 40000 now: it went with its stretch", log)
        self.assertIn("change: 0 words put back; 0 could not be and are still on record", log)
        self.assertEqual(self.record(), [])

    def test_a_word_whose_page_is_no_longer_in_use_went_with_it_and_is_taken_off_the_record(self):
        # The program gave the page back (one is only set aside now, one is free): what stood in it is gone, and
        # nothing is left to put back. That is not a way back that failed.
        self.program((0x40000, 0x44000))
        self.leave_record(7, (P, 0x44108, 134, 135, 135, "DiPO.exe", 0x40000), (P, 0x60108, 86, 87, 87, "DiPO.exe", 0x60000))
        self.stick("restore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual(self.written(log), [])
        self.assertEqual(log.count("is no longer in use: the word went with its page, is left alone and is off the record"), 2)
        self.assertIn("change: 0 words put back; 0 could not be and are still on record", log)
        self.assertNotIn("the way back left something on record", log)
        self.assertEqual(self.record(), [])

    def test_a_stretch_that_becomes_another_between_the_change_and_the_way_back_is_not_written_into(self):
        self.a_phone_program(0x40100)
        self.unit.rebase(P, 0x40000, 0x3F000, 2)                      # once the two words are written, another stretch lies there
        self.stick(FIND + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy", state=DONE)
        self.assertEqual([v for _, v in self.written(log)], [135, 87])            # the change, and nothing after it
        self.assertIn("when it was changed, and the system names 3f000 now: it went with its stretch", log)
        self.assertEqual(self.record(), [])

    def test_a_stretch_that_says_it_is_something_else_now_is_not_written_into_whatever_the_record_says(self):
        self.a_phone_program(0x40100)
        self.unit.turns(P, 0x40000, "viewrw", 2)                      # once the two words are written, its set-aside pages say: a view of a file
        self.stick(FIND + "\nrestore\n")
        code, log, out = self.run_unit("--job", "copy")              # run_unit refuses HARM: a write into a view would be one
        self.assertEqual(self.rows(out), [("changed", FIND), ("not-all-restored", "restore")])
        self.assertEqual([v for _, v in self.written(log)], [135, 87])
        self.assertIn("its stretch is a view of a file, which other programs may share", log)
        self.assertEqual(sorted(self.record()), [self.ONE, self.TWO])

    def test_a_new_line_is_still_held_to_a_stretch_that_shows_itself(self):
        # The record speaks for the way back of the words it names, and for nothing else: a line that asks for a
        # new change in a stretch that shows nothing any more is refused as before.
        self.a_phone_program(0x40100)
        self.unit.grows(P, 0x44000, 0x46000, 2)
        self.unit.plant(P, 0x41200, 5)
        second = "change DiPO.exe at 41200 expect 5 put 6"
        self.stick(FIND + "\n" + second + "\n")
        code, log, out = self.run_unit("--job", "copy")
        self.assertEqual(self.rows(out), [("changed", FIND), ("not-carried-out", second)])
        self.assertEqual([v for _, v in self.written(log)], [135, 87])
        self.assertIn("no page of its stretch is only set aside, so that it cannot be told from a view of a file", log)


class TheCopyThatIsChanged(Standin):
    """The program's own side of the proof: started with --work --target it holds its numbers and its
    instruction, watches them, and says with the code it ends with what it saw. No other program writes
    into it here: for these tests it makes the changes itself, in its own memory, after three looks."""

    def ends_with(self, moves: int | None, code: int, said: str):
        self.unit.stick()
        args = ("--work", "--target") + (("--target-moves", str(moves)) if moves else ())
        ended, log, out = self.unit.run(*args, timeout=60)
        self.assertEqual(ended, code, log)
        self.assertIn("this copy was started to be changed on purpose: it holds four numbers at", log)
        self.assertIn(said, log)
        self.assertNotIn("job:", log)                                # it does no work
        return log

    def test_left_alone_it_ends_with_the_code_for_nothing_seen(self):
        self.ends_with(None, 20, "it saw its numbers stay as they were and its instruction stay as it was")

    def test_it_sees_its_numbers_change_and_says_so_at_once(self):
        log = self.ends_with(1, 21, "it saw its numbers change and its instruction stay as it was")
        self.assertRegex(log, r"it sees its numbers changed after \d+ ms, and says so in its own memory")

    def test_it_sees_its_instruction_change(self):
        self.ends_with(2, 22, "it saw its numbers stay as they were and its instruction change")

    def test_it_sees_both_and_ends_at_once(self):
        self.ends_with(3, 23, "it saw its numbers change and its instruction change")

    def test_it_says_what_stands_at_its_instructions_address(self):
        self.ends_with(None, 20, "the word at the instruction's address is e3050a01")

    def test_it_does_not_run_what_is_not_its_instruction(self):
        # In the car the address was one off, and the copy ran what stood there and faulted (T-0012). An address
        # that does not hold the instruction is not called.
        log = self.ends_with(4, 20, "what stands at the instruction's address is 12345678, which is not the instruction: it is not run")
        self.assertEqual(log.count("which is not the instruction"), 1)


if __name__ == "__main__":
    unittest.main()
