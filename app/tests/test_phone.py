# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The keeper of the phone picture (src/phone.c): its rules, one by one, as far as it is built.

Rule 2, the build: before the keeper writes anything, the code of the car's phone program as it
runs has the one checksum, and every fixed address the keeper uses stands in that code. The car's
own code is never in this repository, so the code here is made up: words of no meaning with the
addresses among them, and one last word chosen so that the sum comes out as wanted (the sum is of
a kind in which any one word can be solved for).

    python -m unittest app.tests.test_phone
"""
from __future__ import annotations

import re
import struct
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402

BASE, CODE_FROM, CODE_TO, BUILD = 0x10000, 0x1E000, 0x38000, 0x4971FD1F
FIXED = (0xC2ADC, 0xD038C, 0xD0390, 0xD0398, 0xD03A8, 0xD03AC, 0xD03B9, 0xD03BC, 0xD03ED, 0xBF124)
PRIME = 0x01000193
BACK = pow(PRIME, -1, 1 << 32)


def sum_of_words(code: bytes, start: int = 0x811C9DC5) -> int:
    value = start
    for (word,) in struct.iter_unpack("<I", code):
        value = ((value ^ word) * PRIME) & 0xFFFFFFFF
    return value


def made_up_code(fixed: tuple = FIXED, sum_wanted: int = BUILD, seed: int = 1) -> bytes:
    """Code of no meaning, from CODE_FROM up to CODE_TO, with those addresses in it and that checksum."""
    words, value = [], seed
    for _ in range((CODE_TO - CODE_FROM) // 4 - 1):
        value = (value * 1103515245 + 12345) & 0xFFFFFFFF
        words.append(value | 0x80000000)                     # no word of it can be one of the addresses
    for i, address in enumerate(fixed):
        words[100 + 977 * i] = address
    code = struct.pack(f"<{len(words)}I", *words)
    last = sum_of_words(code) ^ ((sum_wanted * BACK) & 0xFFFFFFFF)
    return code + struct.pack("<I", last)


def image(code: bytes, more: int = 0x1000) -> bytes:
    """The phone program as it would lie in memory from its beginning: the code where the code is."""
    return bytes(CODE_FROM - BASE) + code + bytes(more)


def held(data: bytes) -> tuple[int, str]:
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "phone.bin"
        path.write_bytes(data)
        code, log, _ = support.run("--phone-code", str(path))
    return code, "\n".join(line for line in log.splitlines() if "phone:" in line)


class TheBuild(unittest.TestCase):
    def test_the_made_up_code_is_what_this_file_says_it_is(self):
        code = made_up_code()
        self.assertEqual(len(code), CODE_TO - CODE_FROM)
        self.assertEqual(sum_of_words(code), BUILD)

    def test_the_one_build_with_every_address_in_its_code(self):
        code, log = held(image(made_up_code()))
        self.assertEqual(code, 0, log)
        self.assertIn("has the checksum 4971fd1f: the build the places are known for", log)
        self.assertIn("rule 2 holds", log)
        for address in FIXED:
            self.assertIn(f"the address {address:x} stands 1 times as a whole word", log)

    def test_any_other_checksum_is_another_build(self):
        for wanted in (BUILD ^ 1, BUILD ^ 0x80000000, 0x0F5D5C05, 0xD9E75D0D, 0):
            with self.subTest(wanted=f"{wanted:08x}"):
                code, log = held(image(made_up_code(sum_wanted=wanted)))
                self.assertEqual(code, 1)
                self.assertIn(f"has the checksum {wanted:08x}: ANOTHER BUILD: nothing would be written", log)
                self.assertIn("rule 2 does NOT hold", log)

    def test_one_word_of_the_code_changed_is_another_build(self):
        good = made_up_code()
        for at in (0, 4 * 5000, len(good) - 4):
            with self.subTest(at=at):
                changed = good[:at] + struct.pack("<I", struct.unpack_from("<I", good, at)[0] ^ 0x100) + good[at + 4:]
                code, log = held(image(changed))
                self.assertEqual(code, 1)
                self.assertIn("ANOTHER BUILD", log)

    def test_each_address_has_to_stand_in_the_code(self):
        for missing in FIXED:
            with self.subTest(missing=f"{missing:x}"):
                code, log = held(image(made_up_code(fixed=tuple(a for a in FIXED if a != missing))))
                self.assertEqual(code, 1)
                self.assertIn("the build the places are known for", log)          # the checksum alone would have passed
                self.assertIn(f"the address {missing:x} stands 0 times", log)
                self.assertIn(f"the address {missing:x} is not used by this code: nothing would be written", log)
                self.assertIn("rule 2 does NOT hold", log)

    def test_an_address_counts_only_as_a_whole_word_where_words_stand(self):
        # The same four bytes one byte along, across two words, are not the address.
        code = bytearray(made_up_code(fixed=FIXED[1:]))
        struct.pack_into("<I", code, 4 * 300 + 1, FIXED[0])
        last = sum_of_words(bytes(code[:-4])) ^ ((BUILD * BACK) & 0xFFFFFFFF)
        struct.pack_into("<I", code, len(code) - 4, last)
        self.assertEqual(sum_of_words(bytes(code)), BUILD)
        status, log = held(image(bytes(code)))
        self.assertEqual(status, 1)
        self.assertIn(f"the address {FIXED[0]:x} stands 0 times", log)

    def test_code_outside_the_part_the_build_is_known_by_does_not_count(self):
        # The addresses standing only before and behind that part are not in it.
        code = made_up_code(fixed=())
        around = struct.pack(f"<{len(FIXED)}I", *FIXED)
        data = bytes(CODE_FROM - BASE - len(around)) + around + code + around + bytes(64)
        status, log = held(data)
        self.assertEqual(status, 1)
        self.assertIn(f"the address {FIXED[0]:x} stands 0 times", log)

    def test_a_copy_that_does_not_hold_all_of_the_code_proves_nothing(self):
        whole = image(made_up_code(), more=0)
        for cut in (1, 4, 0x1000):
            with self.subTest(cut=cut):
                code, log = held(whole[:-cut])
                self.assertEqual(code, 1)
                self.assertIn("is not all in it", log)
                self.assertNotIn("rule 2 holds", log)


if __name__ == "__main__":
    unittest.main()
