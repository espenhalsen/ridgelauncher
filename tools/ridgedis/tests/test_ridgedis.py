# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Tests of ridgedis on programs made up here: one small library, as a file, as a copy of memory
with its header, and as a copy of memory without one, as the unit's system image leaves them.

    cd tools\\ridgedis
    python -m unittest discover -s tests -v

The tests that read instructions need the Python package capstone and are skipped without it.
Nothing from the car is used.
"""
from __future__ import annotations

import struct
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

from ridgedis import cli  # noqa: E402
from ridgedis.image import Image, NotAProgram, World, function_entry  # noqa: E402

BASE = 0x41000000
OTHER = 0x42000000
PAGE = 0x1000
TEXT, RDATA, PDATA, IDATA = 0x1000, 0x2000, 0x3000, 0x4000   # where each part is loaded, from the base
SIZE = 0x5000
FUNCTIONS = 14
WORDS = 6                                                     # words in each made-up function


def have_capstone() -> bool:
    try:
        from ridgedis.listing import engines
        engines()
        return True
    except ImportError:
        return False


def made_library() -> tuple[bytes, dict]:
    """A library in the layout of memory: every part at the place it is loaded. Returns the bytes and where things are."""
    image = bytearray(SIZE)
    where = {}
    # texts
    text_at = RDATA + 0x100
    image[text_at:text_at + 12] = b"hello, unit\0"
    wide = "picture".encode("utf-16-le") + b"\0\0"
    image[RDATA + 0x140:RDATA + 0x140 + len(wide)] = wide
    where["text"] = BASE + text_at
    # the slot of an imported function, and the few instructions that jump through it
    slot = IDATA + 0x80
    thunk = TEXT + FUNCTIONS * WORDS * 4
    struct.pack_into("<4I", image, thunk, 0xE59FC004, 0xE59CC000, 0xE12FFF1C, BASE + slot)   # ldr ip,[pc,#4]; ldr ip,[ip]; bx ip; .word slot
    where["slot"], where["thunk"] = BASE + slot, BASE + thunk
    # the functions: push {r4, lr}; ldr r0, =text; bl <something>; pop {r4, pc}; .word text; .word 0
    for k in range(FUNCTIONS):
        at = TEXT + k * WORDS * 4
        target = thunk if k == 2 else TEXT + ((k + 1) % FUNCTIONS) * WORDS * 4
        bl = 0xEB000000 | ((target - (at + 8 + 8)) >> 2) & 0xFFFFFF
        struct.pack_into("<6I", image, at, 0xE92D4010, 0xE59F0004, bl, 0xE8BD8010, BASE + text_at, 0)
    where["functions"] = [BASE + TEXT + k * WORDS * 4 for k in range(FUNCTIONS)]
    # the function table: start, and (opening 1, length 4 instructions, ARM)
    for k in range(FUNCTIONS):
        struct.pack_into("<II", image, PDATA + 8 * k, BASE + TEXT + k * WORDS * 4, 1 | 4 << 8 | 1 << 30)
    # the list of exported names: "made.dll", two names
    names = [b"First", b"Second"]
    directory = RDATA + 0x400
    name_at = RDATA + 0x500
    image[name_at:name_at + 9] = b"made.dll\0"
    functions_at, names_at, ordinals_at = RDATA + 0x600, RDATA + 0x640, RDATA + 0x680
    for i, name in enumerate(names):
        text = RDATA + 0x700 + 0x20 * i
        image[text:text + len(name) + 1] = name + b"\0"
        struct.pack_into("<I", image, functions_at + 4 * i, TEXT + i * WORDS * 4)
        struct.pack_into("<I", image, names_at + 4 * i, text)
        struct.pack_into("<H", image, ordinals_at + 2 * i, i)
    struct.pack_into("<IIHHIIIIIII", image, directory, 0, 0, 0, 0, name_at, 1, len(names), len(names), functions_at, names_at, ordinals_at)
    # the list of imports: one library, one name
    lookup, library_name, hint = IDATA + 0x40, IDATA + 0x100, IDATA + 0x120
    image[library_name:library_name + 10] = b"other.dll\0"
    image[hint + 2:hint + 6] = b"Far\0"
    struct.pack_into("<II", image, lookup, hint, 0)
    struct.pack_into("<II", image, slot, hint, 0)
    struct.pack_into("<IIIII", image, IDATA, lookup, 0, 0, library_name, slot)
    # the header
    pe = 0x80
    image[0:2] = b"MZ"
    struct.pack_into("<I", image, 0x3C, pe)
    image[pe:pe + 4] = b"PE\0\0"
    parts = [(b".text", TEXT, 0x60000020), (b".rdata", RDATA, 0x40000040), (b".pdata", PDATA, 0x40000040), (b".idata", IDATA, 0xC0000040)]
    struct.pack_into("<HHIIIHH", image, pe + 4, 0x1C2, len(parts), 0, 0, 0, 224, 0x2102)
    opt = pe + 24
    struct.pack_into("<H", image, opt, 0x10B)
    struct.pack_into("<I", image, opt + 16, TEXT)
    struct.pack_into("<I", image, opt + 28, BASE)
    struct.pack_into("<II", image, opt + 96 + 8 * 0, directory, 40)
    struct.pack_into("<II", image, opt + 96 + 8 * 1, IDATA, 40)
    struct.pack_into("<II", image, opt + 96 + 8 * 3, PDATA, 8 * FUNCTIONS)
    for i, (name, va, flags) in enumerate(parts):
        struct.pack_into("<8sIIIIIIHHI", image, opt + 224 + 40 * i, name, PAGE, va, PAGE, va, 0, 0, 0, 0, flags)
    return bytes(image), where


def other_library() -> bytes:
    """A second library without a header, with one exported name, Far, a page from its start."""
    image = bytearray(0x2000)
    name_at, functions_at, names_at, ordinals_at, text = 0x900, 0xA00, 0xA40, 0xA80, 0xB00
    image[name_at:name_at + 10] = b"other.dll\0"
    image[text:text + 4] = b"Far\0"
    struct.pack_into("<I", image, functions_at, 0x1000)
    struct.pack_into("<I", image, names_at, text)
    struct.pack_into("<IIHHIIIIIII", image, 0x800, 0, 0, 0, 0, name_at, 1, 1, 1, functions_at, names_at, ordinals_at)
    struct.pack_into("<I", image, 0x1000, 0xE12FFF1E)          # bx lr
    return bytes(image)


class Made(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="ridgedis-")
        self.addCleanup(self.temp.cleanup)
        self.folder = Path(self.temp.name) / "run" / "memory"
        self.folder.mkdir(parents=True)
        self.data, self.where = made_library()

    def as_file(self) -> Path:
        path = self.folder.parent / "made.dll"
        path.write_bytes(self.data)                     # the made-up file has every part at the place it is loaded
        return path

    def as_memory(self, data: bytes | None = None, name: str = "made.dll", base: int = BASE, program: str = "00000001") -> Path:
        data = self.data if data is None else data
        path = self.folder / ("%s-%s-at-%08x-for-%x.bin" % (name, program, base, len(data)))
        path.write_bytes(data)
        return path

    def without_header(self, also_without: tuple[int, ...] = ()) -> bytes:
        data = bytearray(self.data)
        for page in (0,) + also_without:
            data[page:page + PAGE] = bytes(PAGE)
        return bytes(data)

    def run_cli(self, *arguments: str) -> tuple[int, str]:
        lines: list[str] = []
        code = cli.main(list(arguments), out=lines.append)
        return code, "\n".join(lines)


class TheThreeKinds(Made):
    def test_an_entry_of_the_function_table(self):
        self.assertEqual(function_entry(0x41001001, 2 | 10 << 8), (0x41001000, 20, "thumb"))
        self.assertEqual(function_entry(0x41001000, 1 | 4 << 8 | 1 << 30), (0x41001000, 16, "arm"))
        self.assertIsNone(function_entry(0x41001000, 0))                       # no length
        self.assertIsNone(function_entry(0x41001000, 9 | 4 << 8))              # an opening longer than the function

    def test_a_file_is_read_by_its_header(self):
        image = Image(self.as_file())
        self.assertEqual((image.kind, image.base, image.memory), ("a file", BASE, False))
        self.assertEqual(len(image.functions), FUNCTIONS)
        self.assertEqual(image.functions[0], (self.where["functions"][0], 16, "arm"))
        self.assertEqual(image.functions_from, "the header's function table")
        self.assertEqual(image.exports, {self.where["functions"][0]: "First", self.where["functions"][1]: "Second"})
        self.assertEqual(image.imports, {self.where["slot"]: ("other.dll", "Far")})
        self.assertEqual(image.text_at(self.where["text"]), '"hello, unit"')
        self.assertEqual(image.word(self.where["functions"][0]), 0xE92D4010)

    def test_a_copy_of_memory_with_its_header_is_read_the_same_at_the_address_in_its_name(self):
        moved = 0x47000000                                   # loaded elsewhere than the header would like
        image = Image(self.as_memory(base=moved))
        self.assertEqual(image.kind, "a copy of memory with its header")
        self.assertEqual((image.base, image.program, image.name), (moved, "00000001", "made.dll"))
        self.assertEqual(image.word(moved + TEXT), 0xE92D4010)
        self.assertEqual(sorted(image.export_names), ["First", "Second"])
        self.assertEqual(image.export_names["Second"], moved + TEXT + WORDS * 4)

    def test_without_a_header_the_table_and_the_names_are_found_by_their_looks(self):
        image = Image(self.as_memory(self.without_header()))
        self.assertEqual(image.kind, "a copy of memory without a header")
        self.assertEqual([f[0] for f in image.functions], self.where["functions"])
        self.assertEqual(image.functions_from, "a table found by its looks")
        self.assertEqual(image.exports, {self.where["functions"][0]: "First", self.where["functions"][1]: "Second"})
        self.assertEqual(image.exports_from, "a list found by its looks")
        self.assertEqual(image.imports, {})                 # only a header names what is imported
        self.assertEqual(image.empty_pages(), (1, SIZE // PAGE))

    def test_without_a_table_functions_are_found_by_how_they_open(self):
        image = Image(self.as_memory(self.without_header(also_without=(PDATA,))))
        self.assertEqual(image.functions_from, "the way functions open (the copy holds no table)")
        self.assertEqual([f[0] for f in image.functions], self.where["functions"])
        self.assertTrue(all(mode == "arm" for _, _, mode in image.functions))
        inside = self.where["functions"][3] + 8
        self.assertEqual(image.function_at(inside)[0], self.where["functions"][3])

    def test_a_short_row_of_pairs_is_not_taken_for_a_table(self):
        data = bytearray(self.without_header())
        data[PDATA + 8 * 5:PDATA + PAGE] = bytes(PAGE - 8 * 5)                 # five entries left
        image = Image(self.as_memory(bytes(data)))
        self.assertNotEqual(image.functions_from, "a table found by its looks")

    def test_what_is_neither_is_refused(self):
        path = self.folder.parent / "notes.bin"
        path.write_bytes(b"nothing of the kind" * 40)
        with self.assertRaises(NotAProgram):
            Image(path)
        code, said = self.run_cli(str(path), "info")
        self.assertEqual(code, 1)
        self.assertIn("neither a program file nor a copy of memory", said)

    def test_texts_plain_and_two_byte(self):
        image = Image(self.as_memory(self.without_header()))
        texts = {text: (address, kind) for address, kind, text in image.texts()}
        self.assertEqual(texts["hello, unit"], (self.where["text"], "a"))
        self.assertEqual(texts["picture"][1], "w")


class TheWorldBesideIt(Made):
    def filled(self) -> Path:
        """The library as the unit leaves it in memory: no header, and its slot holds the address the loader put there."""
        data = bytearray(self.without_header())
        struct.pack_into("<I", data, self.where["slot"] - BASE, OTHER + 0x1000)
        self.as_memory(other_library(), name="other.dll", base=OTHER)
        (self.folder.parent / "report.txt").write_text(
            "== modules by process ==\nShown.exe (00000001)\n  43000000      8192  third.dll  \\Windows\\third.dll\n", encoding="utf-8")
        return self.as_memory(bytes(data))

    def test_an_address_in_another_copy_gets_its_name(self):
        image = Image(self.filled())
        world = World(image)
        self.assertEqual(world.explain(OTHER + 0x1000), "other.dll!Far")
        self.assertEqual(world.explain(OTHER + 0x1004), "other.dll+0x1004")
        self.assertEqual(world.explain(0x43000010), "third.dll+0x10")           # known from the report only
        self.assertIsNone(world.explain(0x50000000))

    def test_a_library_known_by_name_only_is_borrowed_from_another_run_on_the_same_stick(self):
        # The run of this copy lists third.dll in its report and did not copy it; another start on the same stick did.
        out = self.folder.parent.parent / "out"
        run, other = out / "20261227-143325", out / "20261227-144029" / "held" / "20261227-143416"
        (run / "memory").mkdir(parents=True)
        (other / "memory").mkdir(parents=True)
        path = run / "memory" / ("made.dll-00000001-at-%08x-for-%x.bin" % (BASE, SIZE))
        path.write_bytes(self.without_header())
        (run / "report.txt").write_text(
            "== modules by process ==\nShown.exe (00000001)\n  42000000      8192  Other.dll  \\Windows\\Other.dll\n", encoding="utf-8")
        world = World(Image(path))
        self.assertEqual(world.explain(OTHER + 0x1000), "Other.dll+0x1000")      # by name only
        (other / "memory" / ("other.dll-00000009-at-%08x-for-2000.bin" % OTHER)).write_bytes(other_library())
        self.assertEqual(World(Image(path)).explain(OTHER + 0x1000), "Other.dll!Far")
        # Not one of another size at that address: that would be another library.
        (other / "memory" / ("other.dll-00000009-at-%08x-for-2000.bin" % OTHER)).rename(
            other / "memory" / ("other.dll-00000009-at-%08x-for-3000.bin" % OTHER))
        self.assertEqual(World(Image(path)).explain(OTHER + 0x1000), "Other.dll+0x1000")

    @unittest.skipUnless(have_capstone(), "the Python package capstone is not there")
    def test_a_call_through_a_slot_is_named_by_what_the_slot_holds(self):
        path = self.filled()
        code, said = self.run_cli(str(path), "func", "%x" % self.where["functions"][2])
        self.assertEqual(code, 0, said)
        self.assertIn("jump to other.dll!Far", said)
        code, said = self.run_cli(str(path), "words", "%x" % (self.where["thunk"] + 12), "1")
        self.assertIn("holds 42001000 = other.dll!Far", said)


class TheCommands(Made):
    def test_info_says_what_kind_of_copy_it_is_and_what_was_found(self):
        code, said = self.run_cli(str(self.as_memory(self.without_header())), "info")
        self.assertEqual(code, 0)
        self.assertIn("made.dll: a copy of memory without a header, 20480 bytes, at 41000000", said)
        self.assertIn("functions: 14 {'arm': 14}, from a table found by its looks", said)
        self.assertIn("exports: 2, from a list found by its looks", said)
        self.assertIn("pages of nothing but zeros (most often: not readable on the unit): 1 of 5", said)

    def test_strings_and_exports_are_listed_with_their_addresses(self):
        path = str(self.as_memory(self.without_header()))
        code, said = self.run_cli(path, "strings", "HELLO")
        self.assertEqual(said, "%08x a hello, unit" % self.where["text"])
        code, said = self.run_cli(path, "exports")
        self.assertEqual(said.splitlines(), ["%08x  First" % self.where["functions"][0], "%08x  Second" % self.where["functions"][1]])

    def test_refs_finds_every_function_that_loads_the_address_of_a_text(self):
        code, said = self.run_cli(str(self.as_memory(self.without_header())), "refs", "hello")
        self.assertEqual(code, 0)
        self.assertIn('"hello, unit": 14 places', said)
        for start in self.where["functions"]:
            self.assertIn("in function %08x (arm, 16 bytes)" % start, said)

    def test_refs_by_address_and_nothing_found(self):
        path = str(self.as_memory(self.without_header()))
        code, said = self.run_cli(path, "refs", "%x" % self.where["slot"])
        self.assertIn(": 1 places", said)
        self.assertIn("right after function %08x" % self.where["functions"][-1], said)   # the word after the jump
        code, said = self.run_cli(path, "refs", "no such text anywhere")
        self.assertEqual((code, said), (1, "nothing by that name"))

    def test_callers_by_address(self):
        target = self.where["functions"][5]
        code, said = self.run_cli(str(self.as_memory(self.without_header())), "callers", "%x" % target)
        self.assertEqual(code, 0)
        self.assertIn("called from 1 places", said)
        self.assertIn("bl at %08x  in function %08x" % (self.where["functions"][4] + 8, self.where["functions"][4]), said)

    @unittest.skipUnless(have_capstone(), "the Python package capstone is not there")
    def test_a_function_is_listed_with_what_its_numbers_point_at(self):
        path = str(self.as_file())
        code, said = self.run_cli(path, "func", "Second")
        self.assertEqual(code, 0, said)
        lines = said.splitlines()
        self.assertEqual(lines[0], "%08x  arm  16 bytes  Second" % self.where["functions"][1])
        self.assertIn("push", lines[1])
        self.assertIn('; =%08x "hello, unit"' % self.where["text"], said)
        self.assertIn("; function %08x" % self.where["functions"][2], said)
        code, said = self.run_cli(path, "func", "%x" % self.where["functions"][2])
        self.assertIn("jump to other.dll!Far", said)                            # through the header's own list of imports
        code, said = self.run_cli(path, "callers", "Far")
        self.assertIn("jump to other.dll!Far: called from 1 places", said)

    @unittest.skipUnless(have_capstone(), "the Python package capstone is not there")
    def test_instructions_from_any_address(self):
        code, said = self.run_cli(str(self.as_memory(self.without_header())), "at", "%x" % self.where["thunk"], "3")
        self.assertEqual(code, 0)
        self.assertEqual(len(said.splitlines()), 3)
        self.assertIn("bx", said)


class TheNumbersOfAPair(unittest.TestCase):
    """Two instructions that put the halves of an address in a register, in both instruction sets."""

    def image(self, code: bytes) -> Image:
        folder = Path(tempfile.mkdtemp(prefix="ridgedis-pair-"))
        self.addCleanup(lambda: [p.unlink() for p in folder.iterdir()] and folder.rmdir())
        data = bytes(PAGE) + code + bytes(PAGE - len(code))
        path = folder / ("pair.dll-00000002-at-%08x-for-%x.bin" % (BASE, len(data)))
        path.write_bytes(data)
        return Image(path)

    def test_arm(self):
        # movw r3, #0x5678 ; movt r3, #0x1234
        image = self.image(struct.pack("<II", 0xE3053678, 0xE3413234))
        self.assertEqual(cli.places_that_form(image, {0x12345678}), {0x12345678: [BASE + PAGE]})

    def test_thumb(self):
        # movw r3, #0x5678 ; movt r3, #0x1234
        image = self.image(struct.pack("<HHHH", 0xF245, 0x6378, 0xF2C1, 0x2334))
        self.assertEqual(cli.places_that_form(image, {0x12345678}), {0x12345678: [BASE + PAGE]})

    def test_a_branch_with_a_fixed_target_in_thumb(self):
        # bl +0x100 from the first instruction of the page
        target = BASE + PAGE + 4 + 0x100
        image = self.image(struct.pack("<HH", 0xF000, 0xF880))
        self.assertEqual(cli.direct_calls(image, {target}), {target: [(BASE + PAGE, "bl")]})


if __name__ == "__main__":
    unittest.main()
