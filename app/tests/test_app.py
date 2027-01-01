# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Tests of Ridgelauncher that run on the development PC.

Build first (python app/build.py all), then:

    python -m unittest discover -s app/tests -v

What they can show: that the program's own parts work, that the screens are
drawn as designed, that a copy is complete and correct, that nothing outside
the output folder is touched, and that the image for the unit has the form its
loader is said to want. What they cannot show: that the image runs on a unit.
"""
from __future__ import annotations

import hashlib
import os
import re
import shutil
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
sys.path.insert(0, str(HERE.parent))
sys.path.insert(0, str(HERE.parent / "toolchain"))
sys.path.insert(0, str(HERE.parents[1] / "design" / "brand"))

import build  # noqa: E402
import pe  # noqa: E402
import render_mark  # noqa: E402
import support  # noqa: E402

NIGHT = {"ground": 0x020617, "surface": 0x0F172A, "ink": 0xF8FAFC, "signal": 0x3B82F6, "line_strong": 0x64748B,
         "warn": 0xFBBF24}
DAY = {"ground": 0xF1F5F9, "surface": 0xFFFFFF, "ink": 0x0F172A}

#: Functions that would let the program change the unit. None may be in the image.
# Functions of the system the program must not even name. Three that write into the memory of another
# program are not on this list from version 0.5 on (decision D-069): the unit's program names exactly
# those three, and the test below holds it to that; no build for a PC names any of them.
WRITES_MEMORY = ["WriteProcessMemory", "VirtualProtectEx", "FlushInstructionCache"]
# One that asks a device's driver for something is not on the list from version 0.6 on (decision D-081): the unit's
# program names it once, and the one driver it is used with, and the test below holds it to that.
ASKS_A_DRIVER = "DeviceIoControl"
THE_DRIVER = "DTD1:"
# One that sets memory aside in another program is not on the list from version 0.9 on (decision D-105): the unit's program
# names it once and calls it in one place, and the test below holds it to that.
SETS_MEMORY_ASIDE = "VirtualAllocEx"
FORBIDDEN = ["CreateRemoteThread", "DebugActiveProcess", "SetThreadContext", "TerminateThread",
             "RegSetValue", "RegCreateKey", "RegDeleteKey", "RegDeleteValue",
             "RegFlushKey", "MoveFile", "CopyFile", "SetFileAttributes",
             "SetFileTime", "SetEndOfFile", "ShellExecute",
             "KernelIoControl", "SetSystemTime", "SetLocalTime", "ExitWindows", "SetKMode",
             "LoadKernelLibrary", "LoadDriver", "ActivateDevice", "FormatVolume", "SetWindowLong", "PostMessage",
             "SendMessage", "keybd_event", "mouse_event", "SetSystemPowerState", "socket", "connect", "InternetOpen"]


def tree_state(root: Path) -> dict[str, tuple[int, int, str]]:
    """Every file below root with its size, time of last change and SHA-256."""
    return {str(p.relative_to(root)): (p.stat().st_size, p.stat().st_mtime_ns, hashlib.sha256(p.read_bytes()).hexdigest())
            for p in sorted(root.rglob("*")) if p.is_file()}


class Built(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not support.PC.exists() or not support.UNIT.exists():
            raise unittest.SkipTest("build first: python app/build.py all")


class UnitImage(Built):
    def setUp(self):
        self.image = pe.Image(support.UNIT.read_bytes())

    def test_has_the_form_the_loader_wants(self):
        self.assertEqual(pe.problems(self.image, {k: set(v) for k, v in build.UNIT_IMPORTS.items()}), [])

    def test_imports_exactly_two_functions(self):
        self.assertEqual({k.lower(): sorted(v) for k, v in self.image.imports().items()},
                         {"coredll.dll": ["GetProcAddressW", "LoadLibraryW"]})

    def test_entry_is_an_arm_stub_into_thumb_code(self):
        words = struct.unpack_from("<8I", self.image.data, self.image.offset(self.image.entry))
        self.assertEqual(words[:7], pe.ENTRY_STUB)
        self.assertEqual(words[7] & 1, 1)
        self.assertEqual(self.image.entry & 3, 0)

    def test_the_stub_words_are_the_instructions_they_claim_to_be(self):
        # Decoded here by hand from the processor manual, independently of the comments in the source.
        push, keep, align, load, call, restore, pop = pe.ENTRY_STUB
        self.assertEqual(push, 0xE92D0000 | 1 << 4 | 1 << 14)              # stmdb sp!, {r4, lr}
        self.assertEqual(keep, 0xE1A00000 | 4 << 12 | 13)                  # mov r4, sp
        self.assertEqual(align, 0xE3C00000 | 13 << 16 | 13 << 12 | 7)      # bic sp, sp, #7
        self.assertEqual(load, 0xE59F0000 | 12 << 12 | 8)                  # ldr r12, [pc, #8]
        self.assertEqual(3 * 4 + 8 + 8, 7 * 4)                             # ...which is the eighth word
        self.assertEqual(call, 0xE12FFF30 | 12)                            # blx r12
        self.assertEqual(restore, 0xE1A00000 | 13 << 12 | 4)               # mov sp, r4
        self.assertEqual(pop, 0xE8BD0000 | 1 << 4 | 1 << 15)               # ldmia sp!, {r4, pc}

    def test_the_address_of_the_proofs_instruction_is_made_a_multiple_of_four_when_the_program_runs(self):
        # The instruction that the proof of writing changes in a copy of the program (rt/entry_arm.S) is ARM code,
        # two words. The tool that links the program hands out its address with the lowest bit set, as for all code,
        # and a call through that address runs the words in the wrong state: the copy faulted that way in the car
        # (T-0012), because the compiler had left out the line that clears the bit. So this looks at the machine
        # code itself: wherever the program takes that address, the instruction that clears its two lowest bits
        # follows before anything else is done with it.
        data = bytes(self.image.data)
        text = next(s for s in self.image.sections() if s.name == ".text")
        start, end = text.raw_offset, text.raw_offset + text.raw_size
        found = data.find(struct.pack("<2I", 0xE3050A01, 0xE12FFF1E), start, end)       # movw r0, #0x5A01; bx lr
        self.assertGreaterEqual(found, 0)
        self.assertLess(data.find(struct.pack("<2I", 0xE3050A01, 0xE12FFF1E), found + 1, end), 0)   # once
        address = self.image.image_base + text.rva + (found - start)
        self.assertEqual(address & 3, 0)
        self.assertEqual(data.count(struct.pack("<I", address), start, end), 0)         # the address itself is nowhere: only with the bit
        pools = [at for at in range(start, end - 3, 4) if struct.unpack_from("<I", data, at)[0] == address + 1]
        self.assertTrue(pools)
        loads = []
        for at in range(start, end - 1, 2):
            first = struct.unpack_from("<H", data, at)[0]
            if first & 0xF800 != 0x4800:                                                  # ldr rN, [pc, #imm8 * 4]
                continue
            where = self.image.image_base + text.rva + (at - start)
            target = ((where + 4) & ~3) + (first & 0xFF) * 4
            if any(target == self.image.image_base + text.rva + (pool - start) for pool in pools):
                loads.append(at)
        self.assertEqual(len(loads), len(pools))                                          # each place it is taken, found
        for at in loads:
            cleared = False
            for step in range(2, 34, 2):                                                  # the next instructions, up to a dozen
                first, second = struct.unpack_from("<2H", data, at + step)
                # bic rd, rn, #3 in its 32-bit form: 11110 i 0 0001 S rn | 0 imm3 rd imm8, with i, S and imm3 nought
                if first & 0xFFF0 == 0xF020 and second & 0xF0FF == 0x0003:
                    cleared = True
                    break
                if first & 0xFF00 == 0x4700:                                              # bx or blx through a register: too late
                    break
            self.assertTrue(cleared, f"the address is taken at file offset {at:#x} and its lowest bits are not cleared right after")

    def test_every_stub_calls_the_function_it_is_for(self):
        symbols = build.map_symbols(build.OUT / "unit" / "Ridge.map")
        stubs = pe.stub_targets(self.image)
        pairs = [("ridge_entry", "ridge_start"), ("ridge_thread_entry", "ridge_thread"),
                 ("ridge_each_window_entry", "ridge_each_window"), ("ridge_fault_entry", "ridge_fault")]
        # From version 0.4 the car's own libraries call into the program too (src/face.c): Qt with its
        # messages, and the car's interface library through the fifteen functions of one object.
        pairs += [("ridge_qt_message_entry", "ridge_qt_message")]
        pairs += [(f"ridge_car_{n}_entry", f"ridge_car_{n}") for n in range(15)]
        # From version 0.8 the unit's own decoder calls into the program as well (src/decode.c): three functions.
        pairs += [(f"ridge_decoder_{what}_entry", f"ridge_decoder_{what}") for what in ("event", "emptied", "filled")]
        # From version 0.9 a second instance of the decoder's client has three of its own (src/decode2.c).
        pairs += [(f"ridge_decoder2_{what}_entry", f"ridge_decoder2_{what}") for what in ("event", "emptied", "filled")]
        # And Qt calls one function more, when it has drawn a frame of the view (src/face.c).
        pairs += [("ridge_qt_drawn_entry", "ridge_qt_drawn")]
        self.assertEqual(len(pairs), pe.STUBS_EXPECTED)
        self.assertEqual(len(stubs), len(pairs))
        self.assertEqual(stubs[0][0], self.image.entry)
        for (place, target), (stub, function) in zip(stubs, pairs):
            self.assertEqual(place, symbols[stub] & ~1, stub)
            self.assertEqual(place & 3, 0, stub)                                   # ARM code, on a word boundary
            self.assertEqual(target & 1, 1, function)                              # into Thumb code
            self.assertEqual((target - pe.IMAGE_BASE) & ~1, symbols[function] & ~1, function)

    def test_every_address_handed_to_the_system_goes_through_a_stub(self):
        # In the sources a function the system calls back is only ever passed on as RT_ENTRY(function).
        sources = "".join(p.read_text(encoding="utf-8") for p in (HERE.parent / "src").glob("*.c"))
        for function in ("ridge_thread", "ridge_window", "ridge_each_window", "ridge_each_font", "ridge_fault"):
            uses = re.findall(rf"(\w*\(?){function}\b(?!\()", sources)
            self.assertTrue(uses, function)
            self.assertEqual([u for u in uses if u != "RT_ENTRY("], [], function)
        # The same for what is handed to the car's own libraries: the function for Qt's messages, and
        # each of the fifteen of the object the car calls.
        face = (HERE.parent / "src" / "face.c").read_text(encoding="utf-8")
        self.assertEqual(re.findall(r"(\w*\(?)ridge_qt_message\b(?!\()", face), ["RT_ENTRY("])
        for n in range(15):
            self.assertEqual(re.findall(rf"(\w*\(?)ridge_car_{n}\b(?!\()", face), ["RT_ENTRY("], n)
            self.assertIn(f"listener_table[{n}] = RT_ENTRY(ridge_car_{n});", face)
        # And for the three functions the unit's decoder calls back.
        decode = (HERE.parent / "src" / "decode.c").read_text(encoding="utf-8")
        for what in ("event", "emptied", "filled"):
            self.assertEqual(re.findall(rf"(\w*\(?)ridge_decoder_{what}\b(?!\()", decode), ["RT_ENTRY("], what)
            # And the three of the second instance, which is this same file compiled once more (src/decode2.c).
            self.assertEqual(re.findall(rf"(\w*\(?)ridge_decoder2_{what}\b(?!\()", decode), ["RT_ENTRY("], what)
        self.assertEqual(re.findall(r"(\w*\(?)ridge_qt_drawn\b(?!\()", face), ["RT_ENTRY("])
        # The drawing itself is asked for in one place: the function Qt calls when it has drawn a frame, and nowhere else.
        sources_by_name = {p.name: p.read_text(encoding="utf-8") for p in (HERE.parent / "src").glob("*.c")}
        calls = [(name, line.strip()) for name, text in sources_by_name.items() for line in text.splitlines()
                 if "picture_draw()" in line and not line.startswith("int picture_draw")]
        self.assertEqual(calls, [("face.c", "frame_has_picture = picture_draw();")])
        drawn = face.split("u32 ridge_qt_drawn(u32 why, void *handed, void *receiver, void **arguments)\n{", 1)[1].split("\n}\n", 1)[0]
        self.assertIn("frame_has_picture = picture_draw();", drawn)
        # And what the picture file is told of the phone's picture is what that function said of the newest frame.
        self.assertIn("frame_has_picture ? 1 : 0", face)

    def test_the_code_is_laid_out_as_the_start_up_code_counts_on(self):
        symbols = build.map_symbols(build.OUT / "unit" / "Ridge.map")
        self.assertEqual(build.layout_problems(self.image, symbols), [])
        moved = dict(symbols, memset=symbols["memset"] + 0x1000)                   # start-up code past the first page
        self.assertTrue(any("first page" in p for p in build.layout_problems(self.image, moved)))
        moved = dict(symbols, rt_code_end=symbols["rt_code_end"] - 0x100)          # code after the end marker
        self.assertTrue(build.layout_problems(self.image, moved))
        moved = dict(symbols, ridge_entry=symbols["ridge_entry"] + 0x20)           # something before the entry stub
        self.assertTrue(any("not first" in p for p in build.layout_problems(self.image, moved)))

    def test_code_and_data_are_read_into_memory_whole(self):
        kept = {s.name: bool(s.flags & pe.SCN_NOT_PAGED) for s in self.image.sections()}
        self.assertEqual(kept, {".text": True, ".data": True, ".reloc": False})

    def test_no_divide_instruction_in_the_finished_code(self):
        # Read from the bytes of the finished program, as a second check beside the compiler's listings.
        text = next(s for s in self.image.sections() if s.name == ".text")
        code = bytes(self.image.data[text.raw_offset:text.raw_offset + text.virtual_size])
        marks = build.code_marks(self.image, build.map_entries(build.OUT / "unit" / "Ridge.map"))
        numbers = {offset for offset, is_code in marks if not is_code}
        self.assertGreater(len(code), 20000)
        self.assertGreater(len([m for m in marks if m[1]]), 50)              # the stretches of code between the numbers
        self.assertGreater(len(numbers), 600)                                # the numbers between the instructions
        self.assertEqual(build.divide_instructions(code, marks), [])
        # The search has to look at all of the code: what it walks, and the numbers it steps
        # over, must add up to the whole section but for a few bytes of padding.
        walked = list(build.walk(code, marks))
        seen = sum(2 if second is None else 4 for _, _, second in walked) + 4 * len(numbers)
        self.assertGreater(seen, len(code) - 64)
        self.assertLess(seen, len(code) + 64)
        # And it must see a divide instruction wherever one could stand: put one in the place
        # of every twenty-fifth four-byte instruction, across the whole section, and look again.
        slots = [at for at, _, second in walked if second is not None and at >= 0x100][::25]
        self.assertGreater(len(slots), 100)
        for at in slots:
            planted = code[:at] + struct.pack("<HH", 0xFBB1, 0xF0F2) + code[at + 4:]
            self.assertIn(at, build.divide_instructions(planted, marks), hex(at))
        self.assertGreater(max(slots), len(code) * 9 // 10)                  # to the end, not only the start

    def test_only_plain_relocations(self):
        self.assertEqual({kind for _, kind in self.image.relocations()} - {0}, {3})

    def test_no_name_of_a_function_that_changes_the_unit(self):
        data = support.UNIT.read_bytes()
        found = [name for name in FORBIDDEN if name.encode("ascii") in data]
        # From version 0.8 one of those words stands in the program, once, as a part of another name: the function of Qt's own
        # that ties a plain function to a signal of an object, which the face needs for the one moment at which it may draw
        # (src/face.c, the hook; the word for it in Qt is the same as the word for reaching a network). It reaches nothing.
        # The word stands nowhere else in the program: a second place would be the function this list is about.
        self.assertEqual(found, ["connect"])
        self.assertEqual(data.count(b"connect"), 1)
        self.assertEqual(data.count(b"?connectImpl@QObject@@"), 1)

    def test_memory_is_set_aside_in_another_program_in_one_place_and_no_thread_is_made_there_from_outside(self):
        """Decision D-105 lifted the rule against it for one thing: the block for the piece in the car's phone program
        (src/second.c, rule 3). The name stands in the program once, and the sources call it once."""
        data = support.UNIT.read_bytes()
        self.assertEqual(data.count(SETS_MEMORY_ASIDE.encode("ascii") + b"\0"), 1)
        self.assertEqual(data.count(SETS_MEMORY_ASIDE.encode("ascii")), 1)
        sources = {p.name: p.read_text(encoding="utf-8") for p in (HERE.parent / "src").glob("*.c")}
        calls = [(name, line.strip()) for name, text in sources.items() for line in text.splitlines() if "os." + SETS_MEMORY_ASIDE + "(" in line]
        self.assertEqual(calls, [("second.c", "block = (u32)(uptr)os.VirtualAllocEx(prog.handle, NULL, BLOCK_BYTES, MEM_COMMIT_RESERVE, ASIDE_TO_RUN);")])
        # A thread in the phone program is made by the piece itself, from inside, with the address our program found for the
        # system's own function: the program holds no name of a function that makes a thread in another program.
        self.assertNotIn(b"CreateRemoteThread", data)

    def test_the_three_functions_that_write_into_memory_are_named_once_each_and_only_in_the_units_program(self):
        data = support.UNIT.read_bytes()
        self.assertEqual({name: data.count(name.encode("ascii")) for name in WRITES_MEMORY}, {name: 1 for name in WRITES_MEMORY})
        # "VirtualProtect" stands in the image as the start of "VirtualProtectEx" and nowhere else: the
        # function that changes this program's own pages is not named.
        self.assertEqual(data.count(b"VirtualProtect"), 1)
        # Neither build for a PC can ask the PC's system for any of them, by any spelling, wide or narrow:
        # on a PC those functions would be this PC's own, and its programs are not ours to write into.
        for built in (support.PC, support.STANDIN):
            image = built.read_bytes()
            for name in WRITES_MEMORY + ["VirtualProtect"]:
                self.assertNotIn(name.encode("ascii"), image, f"{built.name}: {name}")
                self.assertNotIn(name.encode("utf-16-le"), image, f"{built.name}: {name}")

    def test_the_one_function_that_asks_a_driver_is_named_once_and_with_one_driver_only(self):
        data = support.UNIT.read_bytes()
        self.assertEqual(data.count(ASKS_A_DRIVER.encode("ascii")), 1)
        self.assertEqual(data.count(b"IoControl"), 1)                           # and no other function of that kind beside it
        # The display driver is the one device the program names: no other text in the image has the form of a device's name.
        wide = re.findall(rb"(?:[A-Z]\x00){3}[0-9]\x00:\x00", data)
        self.assertEqual([name.decode("utf-16-le") for name in wide], [THE_DRIVER])
        self.assertEqual(re.findall(rb"[A-Z]{3}[0-9]:(?=\x00)", data), [])
        # No build for a PC can ask a driver of the PC for anything, by any spelling.
        for built in (support.PC, support.STANDIN):
            image = built.read_bytes()
            self.assertNotIn(ASKS_A_DRIVER.encode("ascii"), image, built.name)
            self.assertNotIn(ASKS_A_DRIVER.encode("utf-16-le"), image, built.name)

    def test_no_name_of_anything_that_makes_a_window_or_draws(self):
        # The list of names is in app/package.py, which refuses to pack a program that holds one.
        import package
        data = support.UNIT.read_bytes()
        wide = data.decode("utf-16-le", "replace") + data[1:].decode("utf-16-le", "replace")   # library names are wide text
        self.assertEqual(package.screen_names(data), [])
        self.assertIsNone(package.refusal(data))
        # The check sees such a name when one is there, as a function or as a library.
        self.assertEqual(package.screen_names(data + b"\0CreateWindowExW\0"), ["CreateWindow"])
        self.assertEqual(package.screen_names(data + "libEGL.dll".encode("utf-16-le")), ["libEGL"])
        self.assertIn("make a window or draw", package.refusal(data + b"\0eglInitialize\0"))
        # The copy plan may name a library whose memory is to be copied; that is no name the program can load.
        self.assertIn(b"memory libEGL.dll\n", data)
        libraries = sorted(set(re.findall(r"[A-Za-z0-9_]+\.dll", wide, re.I)), key=str.lower)
        # From version 0.3 a third name: the library the car's own apps talk to the car through. The
        # program loads it in one place, for the attempt to show a number on its tile (src/show.c,
        # decision D-064); it is no drawing library, and it is loaded only when the stick asks.
        # From version 0.4 four more: the car's own Qt, which the program asks for an application
        # object and a view when the stick asks for its face (src/face.c, decision D-067). The drawing
        # is Qt's and the unit's; the program still has no function of its own to make a window or
        # draw with, which is what the lines above hold it to.
        # From version 0.8 one name more, of a library the program never loads: the phone link's library, whose place in the
        # phone program's memory the keeper of the phone picture looks up by that name (src/phone.c, library_found).
        # And one that it does load, in one place: the library through which the unit's own decoder is reached (src/decode.c).
        # It decodes; it makes no window and draws nothing.
        # And, by decision D-098, the graphics library that Qt itself draws with: asked, in one file, for the functions of one
        # list and no other, to draw one rectangle at the moment Qt hands the program (src/picture.c).
        # And the car's library through which the phone program is told that a press began in the phone's picture (src/touch.c).
        # From version 0.9 one name more of a library the program never loads: the system's network library, whose place in the
        # phone program the second keeper looks up by that name, to see that the network functions the phone link's library
        # imports lie in it (src/second.c, rule 2). The program itself names no function of the network.
        # And, by decision D-105, the car's own graphics library, which the car's Qt has loaded in the face already: asked, in one
        # file, for three functions and no other: a picture of memory of 640 by 480, where it lies as the display unit counts,
        # and to take it back (src/second_face.c, rule 3). Nothing is drawn with it, and no window or plane is made.
        self.assertEqual(libraries, ["coredll.dll", "DipoClient.dll", "GraphicsLib.dll", "IPILib.dll", "libGLESv2.dll", "libomxr_core.dll",
                                     "Qt5Core.dll", "Qt5Gui.dll", "Qt5Qml.dll", "Qt5Quick.dll", "QtVictoriaIF.dll", "toolhelp.dll", "ws2.dll"])
        asks = sorted(n.decode() for n in set(re.findall(rb"(?<![A-Za-z0-9_?@])(?:NGFX_[A-Za-z0-9_]+|\?[A-Za-z0-9_]+@N[A-Za-z0-9_]+@@[A-Z0-9@]+)(?=\0)", data)))
        self.assertEqual(asks, ["?GetCurrent3DRenderAddress@NSurface@@QAAKXZ", "NGFX_CreatePixmapSurface", "NGFX_DeletePixmapSurface"])
        named = [name for name, text in {p.name: p.read_text(encoding="utf-8") for p in (HERE.parent / "src").glob("*.c")}.items()
                 if '"GraphicsLib.dll"' in text]
        self.assertEqual(named, ["second_face.c"])
        every = {p.name: p.read_text(encoding="utf-8") for p in (HERE.parent / "src").glob("*.c")}
        loads = [(name, line.strip()) for name, text in every.items() for line in text.splitlines() if "libomxr_core.dll" in line]
        self.assertEqual(loads, [("decode.c", '#define DECODER_LIBRARY L"libomxr_core.dll"')])
        # (The copy plan inside the program names that library too, as one whose memory is copied: a line of text for the
        # copy, as the assertion on "memory libEGL.dll" above says, and no name the program loads by.)
        loads = [(name, line.strip()) for name, text in every.items() for line in text.splitlines()
                 if "libGLES" in line and '"memory libGLES' not in line]
        self.assertEqual(loads, [("picture.c", '#define GRAPHICS_LIBRARY L"libGLESv2.dll"')])
        loads = [(name, line.strip()) for name, text in every.items() for line in text.splitlines() if '"IPILib.dll"' in line]
        self.assertEqual(loads, [("touch.c", '#define TOUCH_LIBRARY L"IPILib.dll"')])
        # The functions of the graphics library the program holds are the list of picture.c, which is the list the packing
        # script allows, and each stands in the program once.
        table = every["picture.c"].split("static const char *const graphics_wanted[G_COUNT] = {", 1)[1].split("};", 1)[0]
        wanted = re.findall(r'"(gl\w+)"', table)
        self.assertEqual(wanted, package.GRAPHICS_ALLOWED)
        self.assertEqual(len(set(wanted)), len(wanted))
        held = sorted(n.decode() for n in set(re.findall(rb"(?<![A-Za-z0-9_])gl[A-Z][A-Za-z0-9]+(?=\0)", data)))
        self.assertEqual(held, sorted(wanted))
        # One that is not on the list is seen, and so is anything that would make a surface or clear what Qt has drawn.
        self.assertEqual(package.screen_names(data + b"\0glReadPixels\0"), ["glReadPixels"])
        self.assertIn("glClear", package.screen_names(data + b"\0glClearColor\0"))
        self.assertEqual(package.screen_names(data + b"\0eglCreateWindowSurface\0"), ["CreateWindow", "egl"])   # by two of its names
        # No other file than picture.c holds a name of the graphics library.
        for name, text in every.items():
            if name not in ("picture.c", "gfx_gles.c"):                  # the second is the PC builds' own back end
                self.assertEqual(re.findall(r'"gl[A-Z]\w+"', text), [], name)
        sources = {p.name: p.read_text(encoding="utf-8") for p in (HERE.parent / "src").glob("*.c")}
        named = [(name, line.strip()) for name, text in sources.items() for line in text.splitlines() if '"DipoClient.dll"' in line]
        self.assertEqual(named, [("phone.c", 'if (!wstr_eq_nocase(last_part(m->name), L"DipoClient.dll")) return 1;'),
                                 ("second.c", 'if (wstr_eq_nocase(name, L"DipoClient.dll")) found->library = (uptr)m->base, found->library_size = m->base_size;')])

    def test_the_program_can_end_only_itself_and_remove_only_what_it_held(self):
        # Three functions that were forbidden until version 0.3. Each is in the image once, and each
        # has one call in the sources, where what it is given cannot be anything else.
        data = support.UNIT.read_bytes()
        for name in (b"TerminateProcess\0", b"DeleteFileW\0", b"RemoveDirectoryW\0"):
            self.assertEqual(data.count(name), 1, name)
        sources = {p.name: p.read_text(encoding="utf-8") for p in (HERE.parent / "src").glob("*.c")}

        def calls(function: str) -> list[tuple[str, str]]:
            return [(name, line.strip()) for name, text in sources.items() for line in text.splitlines()
                    if f"os.{function}(" in line]

        # Ending a program: this one, by the name every program has for itself, and nowhere but in the
        # function that is told of a fault.
        ending = calls("TerminateProcess")
        self.assertEqual({name for name, _ in ending}, {"os.c"})
        self.assertTrue(all("os.TerminateProcess(OWN_PROCESS, " in line for _, line in ending), ending)
        fault = sources["os.c"].split("i32 ridge_fault(FAULT_INFO *info)\n{", 1)[1].split("\n}\n", 1)[0]
        self.assertEqual(fault.count("os.TerminateProcess(OWN_PROCESS, "), len(ending))
        # Removing: one call each, both in the two functions of os.c that first ask the gate.
        for function, gate in (("DeleteFileW", "int hold_remove_file(const wch *path)\n{"),
                               ("RemoveDirectoryW", "int hold_remove_folder(const wch *path)\n{")):
            found = calls(function)
            self.assertEqual([name for name, _ in found], ["os.c"], function)
            body = sources["os.c"].split(gate, 1)[1].split("\n}\n", 1)[0]
            self.assertIn(f"os.{function}(path)", body)
            self.assertLess(body.index("hold_contains(path)"), body.index(f"os.{function}(path)"), function)

    def test_the_one_function_that_starts_a_program_is_used_once_and_for_its_own_file(self):
        # CreateProcessW is in the unit build so that the program can hand its work to a second copy
        # of itself. It must stay the one place, and the one file.
        data = support.UNIT.read_bytes()
        self.assertEqual(data.count(b"CreateProcess"), 1)
        sources = {p.name: p.read_text(encoding="utf-8") for p in (HERE.parent / "src").glob("*.c")}
        calls = [(name, line.strip()) for name, text in sources.items() for line in text.splitlines()
                 if "os.CreateProcessW(" in line]
        self.assertEqual(calls, [("app.c", "if (!os.CreateProcessW(path_self, arguments, NULL, NULL, 0, 0, NULL, NULL, NULL, &made)) {")])
        # What goes in front of the words the program was given is one of five texts of its own, and nothing else:
        # for the copy that does the work, the one that faults on purpose, the one that lets itself be changed, and (from
        # version 0.10) the one that does the work of a program with no stick in the car, and the one of those that only
        # makes the way back. Nothing goes behind the words the program was given: nothing is read there.
        app = sources["app.c"]
        self.assertEqual(sorted(set(re.findall(r'copy_words = (L"[^"]*");', app))),
                         ['L"--work "', 'L"--work --fault "', 'L"--work --home "', 'L"--work --home --home-back "', 'L"--work --target "'])
        # (One more line sets it: back to what it was, after the copy that lets itself be changed.)
        self.assertEqual(sorted(set(re.findall(r'copy_words = (?!L")([^;]*);', app))), ["words"])
        self.assertIn("wstr_copy(arguments, countof(arguments), copy_words);", app)
        start = app.split("static int start_second_copy(void)\n{", 1)[1].split("\n}\n", 1)[0]
        self.assertEqual(start.count("wstr_cat(arguments"), 1)                                # the words it was given, and nothing after them

    def test_every_listed_function_is_in_the_image_and_nothing_else_is_looked_up(self):
        listing = (HERE.parent / "src" / "os_api.inc").read_text(encoding="utf-8")
        names = set()
        self.assertEqual((listing.count("#if RIDGE_HOSTED\n"), listing.count("#if RIDGE_SCREEN\n"), listing.count("#if RIDGE_CE\n")),
                         (1, 2, 2))
        # Entries of the builds that run on a PC, and of the builds that have a screen: not in the unit's program.
        listing = re.sub(r"#if RIDGE_(HOSTED|SCREEN)\n.*?#endif\n", "", listing, flags=re.S)
        for _, name in re.findall(r"^API\((\w+), (\w+),", listing, re.M):
            names.add(name)
        for group, unit_name in re.findall(r'^APIN\((\w+), \w+, "(\w+)"', listing, re.M):
            names.add(unit_name)
        data = support.UNIT.read_bytes()
        self.assertEqual(sorted(n for n in names if n.encode("ascii") + b"\0" not in data), [])
        # Names in the image that look like system functions but are not in the list.
        strings = set(re.findall(rb"(?<![A-Za-z0-9_])((?:[A-Z][a-z]+){2,}[AW]?|egl[A-Z]\w+|gl[A-Z]\w+)\0", data))
        import package
        extra = sorted(s.decode() for s in strings if s.decode() not in names and s.decode() not in package.GRAPHICS_ALLOWED
                       and s.decode() not in ("LoadLibraryW", "GetProcAddressW", "RidgeLauncher", "PartNumber"))
        self.assertEqual(extra, [])


class SystemFunctions(unittest.TestCase):
    """Rules for the list of system functions that keep every call simple to get right by hand."""

    def entries(self):
        listing = (HERE.parent / "src" / "os_api.inc").read_text(encoding="utf-8")
        found = re.findall(r"^API\(\w+, (\w+), ([^,]+), \((.*)\)\)$", listing, re.M)
        found += re.findall(r'^APIN\(\w+, (\w+), "\w+", "\w+", ([^,]+), \((.*)\)\)$', listing, re.M)
        self.assertEqual(len(found), len(re.findall(r"^APIN?\(", listing, re.M)))     # every entry was understood
        return found

    def test_no_entry_passes_or_returns_anything_but_one_register_at_a_time(self):
        # A 64-bit value, a float or a variable argument list is passed in ways that differ
        # between the unit's calling convention and what this compiler assumes.
        wide = re.compile(r"\b(u64|i64|float|double)\b(?!\s*\*)")
        for name, returns, parameters in self.entries():
            self.assertIsNone(wide.search(returns), name)
            self.assertNotIn("...", parameters, name)
            for parameter in re.split(r",(?![^()]*\))", parameters):
                self.assertIsNone(wide.search(parameter), (name, parameter))

    def test_the_callbacks_take_at_most_four_arguments(self):
        # The stubs in entry_arm.S pass on what is in the four argument registers and nothing from the stack.
        sources = {p.name: p.read_text(encoding="utf-8") for p in (HERE.parent / "src").glob("*.c")}
        sources["boot.c"] = (HERE.parent / "rt" / "boot.c").read_text(encoding="utf-8")
        for function in ("ridge_start", "ridge_thread", "ridge_window", "ridge_each_window", "ridge_each_font", "ridge_fault",
                         "ridge_qt_message", "ridge_qt_drawn"):
            found = [re.search(rf"^\w[\w ]*\b{function}\(([^)]*)\)\s*$", text, re.M) for text in sources.values()]
            parameters = next(f for f in found if f).group(1)
            self.assertLessEqual(len(parameters.split(",")), 4, function)
        # The three functions the unit's decoder calls are written once, as one pattern, for the first instance of its client
        # and for the second (src/decode.c, compiled once more as src/decode2.c).
        for what in ("event", "emptied", "filled"):
            pattern = re.search(rf"^u32 CALLED\({what}\)\(([^)]*)\)\s*$", sources["decode.c"], re.M)
            self.assertLessEqual(len(pattern.group(1).split(",")), 4, what)
        self.assertIn("#define CALLED(what) ridge_decoder_##what", sources["decode.c"])
        self.assertIn("#define CALLED(what) ridge_decoder2_##what", sources["decode.c"])
        # The fifteen functions of the object the car calls are written once, as one pattern.
        pattern = re.search(r"u32 ridge_car_##n\(([^)]*)\)", sources["face.c"])
        self.assertEqual(len(pattern.group(1).split(",")), 4)
        self.assertEqual(len(re.findall(r"CAR_SLOT\((\d+)\)", sources["face.c"])), 15)


class Toolchain(unittest.TestCase):
    def test_adapt_and_check_on_a_made_up_image(self):
        image = pe.Image(support.UNIT.read_bytes()) if support.UNIT.exists() else None
        if image is None:
            self.skipTest("no unit image")
        image.machine = pe.MACHINE_ARMNT
        image.subsystem = 2
        image.entry = image.entry | 1
        image.dll_flags = 0x8140
        self.assertGreaterEqual(len(pe.problems(image)), 4)
        self.assertGreaterEqual(len(pe.adapt(image)), 4)
        self.assertEqual(pe.problems(image), [])

    def test_wrong_things_are_reported(self):
        if not support.UNIT.exists():
            self.skipTest("no unit image")
        image = pe.Image(support.UNIT.read_bytes())
        image.set32(image.offset(image.entry), 0)
        self.assertTrue(any("entry stub" in p for p in pe.problems(image)))
        image = pe.Image(support.UNIT.read_bytes())
        self.assertTrue(any("imports" in p for p in pe.problems(image, {"COREDLL.dll": {"LoadLibraryW"}})))
        with self.assertRaises(ValueError):
            pe.Image(b"not a program")

    def altered(self, change) -> list[str]:
        image = pe.Image(support.UNIT.read_bytes())
        change(image)
        return pe.problems(image)

    def test_wrong_headers_and_sections_are_reported(self):
        if not support.UNIT.exists():
            self.skipTest("no unit image")
        table = pe.Image(support.UNIT.read_bytes()).section_table

        def flags_of(image, index, clear=0, add=0):
            at = image.section_table + 40 * index + 36
            image.set32(at, (image.u32(at) & ~clear) | add)

        cases = {
            "read into memory whole": lambda i: flags_of(i, 0, clear=pe.SCN_NOT_PAGED),
            "size in memory": lambda i: i.set32(i.opt + 56, i.size_of_image + 0x1000),
            "marked as a library": lambda i: i.set16(i.coff + 18, i.u16(i.coff + 18) | pe.FILE_LIBRARY),
            "no relocations": lambda i: i.set16(i.coff + 18, i.u16(i.coff + 18) | pe.FILE_NO_RELOCATIONS),
            "not marked as a program": lambda i: i.set16(i.coff + 18, i.u16(i.coff + 18) & ~pe.FILE_PROGRAM),
            "directories": lambda i: i.set32(i.opt + 92, 15),
            "right after what comes before": lambda i: i.set32(table + 40 + 12, i.u32(table + 40 + 12) + 0x1000),
            "of a file of": lambda i: i.set32(table + 20, len(i.data)),
            "debug information": lambda i: i.set_directory(pe.DIR_DEBUG, 0x2000, 28),
            "the stack is given": lambda i: i.set32(i.opt + 72, 0x18000),
            "code and data are said to start": lambda i: i.set32(i.opt + 24, 0),
            "a signature": lambda i: i.set_directory(pe.DIR_SIGNATURE, 0x2000, 8),
            "not inside the part the header names": lambda i: i.set_directory(pe.DIR_ADDRESSES, 0, 0),
            "executable code outside": lambda i: flags_of(i, 1, add=pe.SCN_EXECUTE),
        }
        for words, change in cases.items():
            self.assertTrue(any(words in p for p in self.altered(change)), words)

    def test_an_import_without_its_own_lookup_table_is_reported(self):
        if not support.UNIT.exists():
            self.skipTest("no unit image")
        image = pe.Image(support.UNIT.read_bytes())
        image.set32(image.offset(image.directory(pe.DIR_IMPORT)[0]), 0)
        self.assertTrue(any("lookup table" in p for p in pe.problems(image)))

    def test_the_float_check_finds_a_float(self):
        tools = build.llvm()
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "f.c"
            source.write_text("float twice(float x) { return x + x; }\nint plain(int x) { return x * 3; }\n")
            listing = subprocess.run([str(tools / "clang.exe"), *build.UNIT_FLAGS, "-ffreestanding", "-S", "-o", "-",
                                      str(source)], capture_output=True, text=True, check=True).stdout
        words = [line.split()[0] for line in listing.splitlines() if line.startswith("\t") and line.split()]
        self.assertTrue(any(build.unwanted(w) for w in words))
        self.assertFalse(any(build.unwanted(w) for w in ("bl", "bx", "vector_table:", "movs", "sub.w", ".long")))

    def listing_of(self, text: str, flags: list[str]) -> list[str]:
        tools = build.llvm()
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "d.c"
            source.write_text(text)
            listing = subprocess.run([str(tools / "clang.exe"), *flags, "-ffreestanding", "-S", "-o", "-", str(source)],
                                     capture_output=True, text=True, check=True).stdout
        return [line.split() for line in listing.splitlines() if line.startswith("\t") and line.split()]

    def code_of(self, text: str, flags: list[str]) -> bytes:
        """The machine code the compiler makes of a piece of C, from the object file."""
        tools = build.llvm()
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "d.c"
            source.write_text(text)
            subprocess.run([str(tools / "clang.exe"), *flags, "-ffreestanding", "-c", "-o", str(Path(folder) / "d.obj"),
                            str(source)], capture_output=True, text=True, check=True)
            data = (Path(folder) / "d.obj").read_bytes()
        code = b""
        for index in range(struct.unpack_from("<H", data, 2)[0]):
            at = 20 + 40 * index
            size, offset = struct.unpack_from("<II", data, at + 16)
            if struct.unpack_from("<I", data, at + 36)[0] & 0x20000000:
                code += data[offset:offset + size]
        return code

    def test_the_search_of_the_finished_code_finds_both_divide_instructions(self):
        text = "int q(int a, int b) { return a / b; }\nunsigned r(unsigned a, unsigned b) { return a % b; }\n"
        flags = [f for f in build.UNIT_FLAGS if not f.startswith("-march")] + ["-mcpu=cortex-a15"]
        self.assertEqual(len(build.divide_instructions(self.code_of(text, flags))), 2)     # one signed, one unsigned
        self.assertEqual(build.divide_instructions(self.code_of(text, build.UNIT_FLAGS)), [])
        # The two forms, as the processor manual gives them: sdiv r0, r1, r2 and udiv r3, r4, r5.
        self.assertEqual(build.divide_instructions(struct.pack("<6H", 0x4770, 0xFB91, 0xF0F2, 0xFBB4, 0xF3F5, 0x4770)), [2, 6])
        self.assertEqual(build.divide_instructions(struct.pack("<4H", 0xFB01, 0xF002, 0xFBA1, 0x2300)), [])  # mul, umull
        # Two calls in a row whose halves happen to spell a divide when read from the middle: not one.
        self.assertEqual(build.divide_instructions(struct.pack("<4H", 0xF7F9, 0xFB90, 0xF7FA, 0xF826)), [])
        # A table of numbers that spells one is left alone when the linker has marked it as numbers...
        table = struct.pack("<6H", 0x4770, 0xBF00, 0xFB91, 0xF0F2, 0xB510, 0xBD10)
        self.assertEqual(build.divide_instructions(table, [(0, True), (4, False), (8, True)]), [])
        self.assertEqual(build.divide_instructions(table, [(0, True), (4, True)]), [4])          # ...and found when it is code
        self.assertTrue(build.unwanted("udivne") and build.unwanted("sdiv") and not build.unwanted("subs"))

    def test_division_goes_to_our_own_routine_and_the_check_would_find_a_divide_instruction(self):
        text = "int q(int a, int b) { return a / b; }\nunsigned r(unsigned a, unsigned b) { return a % b; }\n"
        ours = self.listing_of(text, build.UNIT_FLAGS)
        self.assertFalse(any(build.unwanted(line[0]) for line in ours))
        self.assertEqual(sorted(line[1] for line in ours if line[0] == "bl"), ["__rt_sdiv", "__rt_udiv"])
        # The same source for a processor that has the instruction: the check must see it.
        flags = [f for f in build.UNIT_FLAGS if not f.startswith("-march")] + ["-mcpu=cortex-a15"]
        theirs = self.listing_of(text, flags)
        self.assertTrue(any(build.unwanted(line[0]) and line[0] in ("sdiv", "udiv") for line in theirs))

    def test_the_program_itself_has_no_float_and_no_divide_instruction(self):
        tools = build.llvm()
        folder = build.OUT / "unit"
        self.assertEqual(build.float_use(tools, folder, build.UNIT_SOURCES, build.UNIT_FLAGS), [])


class Mark(unittest.TestCase):
    def test_the_definition_matches_both_originals(self):
        folder = HERE.parents[1] / "design" / "brand"
        for name in ("halsen-utvikling-mark-black.png", "halsen-utvikling-mark-white.png"):
            pixels, differing, _ = render_mark.check(str(folder / name), 16.0, 17.0)
            self.assertLess(differing, pixels // 400, name)

    def test_area_and_path_agree(self):
        self.assertEqual(sum((r[2] - r[0]) * (r[3] - r[1]) for r in render_mark.RECTS), render_mark.AREA)
        grid = render_mark.coverage(render_mark.SIDE)
        self.assertEqual(round(sum(map(sum, grid))), render_mark.AREA)


class SelfTest(Built):
    def test_the_programs_own_checks_pass(self):
        code, log, _ = support.run("--selftest")
        self.assertEqual(code, 0, log)
        self.assertIn("selftest: 0 failed", log)


class Screens(Built):
    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        cls.stick = Path(tempfile.mkdtemp(prefix="ridge-stick-"))
        (cls.stick / "RIDGE").mkdir()

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.stick, ignore_errors=True)

    def shot(self, name: str, *args: str):
        code, log, out = support.run("--shot", name + ".bmp", "--stick", str(self.stick), *args)
        self.assertEqual(code, 0, log)
        width, height, rows = support.read_bmp(out / (name + ".bmp"))
        self.assertEqual((width, height), (768, 856))
        return rows, log

    def test_start_screen_at_night(self):
        rows, log = self.shot("home", "--screen", "home")
        self.assertIn("system font", log)
        self.assertEqual(support.pixel(rows, 5, 5), NIGHT["ground"])
        self.assertEqual(support.pixel(rows, 68, 73), NIGHT["ground"])     # the open square of the mark
        self.assertEqual(support.pixel(rows, 68, 45), NIGHT["ink"])        # its upper arm
        self.assertEqual(support.pixel(rows, 30, 73), NIGHT["ink"])        # its left arm
        self.assertEqual(support.pixel(rows, 100, 110), NIGHT["ground"])   # outside it, lower right
        self.assertEqual(support.pixel(rows, 30, 600), NIGHT["surface"])   # a tile
        self.assertEqual(support.pixel(rows, 24, 400), NIGHT["line_strong"])  # its frame
        self.assertEqual(support.pixel(rows, 30, 300), NIGHT["ground"])    # a waiting tile has no fill

    def test_start_screen_by_day(self):
        rows, _ = self.shot("day", "--screen", "home", "--day")
        self.assertEqual(support.pixel(rows, 5, 5), DAY["ground"])
        self.assertEqual(support.pixel(rows, 68, 45), DAY["ink"])
        self.assertEqual(support.pixel(rows, 30, 600), DAY["surface"])

    def test_running_work_takes_the_one_signal_colour(self):
        rows, _ = self.shot("running", "--screen", "homework")
        self.assertEqual(support.pixel(rows, 393, 360), NIGHT["signal"])
        colours = {support.pixel(rows, x, y) for y in range(0, 856, 7) for x in range(0, 768, 7)}
        self.assertIn(NIGHT["signal"], colours)
        rows, _ = self.shot("idle", "--screen", "home")
        colours = {support.pixel(rows, x, y) for y in range(0, 856, 7) for x in range(0, 768, 7)}
        self.assertNotIn(NIGHT["signal"], colours)

    def test_every_screen_draws_with_both_kinds_of_letters(self):
        for screen in ("home", "homework", "homestopped", "work", "stopping", "stuck", "done", "stopped", "failed", "about"):
            for extra in ((), ("--builtin-font",)):
                rows, _ = self.shot("s", "--screen", screen, *extra)
                lit = sum(1 for y in range(0, 856, 3) for x in range(0, 768, 3) if support.pixel(rows, x, y) == NIGHT["ink"])
                self.assertGreater(lit, 150, (screen, extra))

    def touches(self, *points: str, extra: tuple = ()):
        args = [a for point in points for a in ("--tap", point)]
        code, log, out = support.run("--shot", "t.bmp", "--stick", str(self.stick), "--screen", "home", *args, *extra)
        self.assertEqual(code, 0, log)
        states = re.findall(r"after touch \d+ at \((\d+),(\d+)\): screen (\d), close wanted (\d), work kind (\d) state (\d)", log)
        return [tuple(int(v) for v in s[2:]) for s in states], support.read_bmp(out / "t.bmp")[2], out

    def test_touching_tiles_does_what_they_say(self):
        HOME, WORK, ABOUT = 0, 1, 2
        states, rows, _ = self.touches("200,660")                     # Om Ridge
        self.assertEqual(states, [(ABOUT, 0, 0, 0)])
        states, _, _ = self.touches("200,660", "380,780")             # Om Ridge, then Tilbake
        self.assertEqual([s[0] for s in states], [ABOUT, HOME])
        states, _, _ = self.touches("560,660")                        # Lukk
        self.assertEqual(states, [(HOME, 1, 0, 0)])
        states, _, _ = self.touches("200,250", "560,250", "5,5", "384,130")   # waiting tiles, an edge, the header
        self.assertEqual(states, [(HOME, 0, 0, 0)] * 4)

    def test_touching_the_report_tile_runs_the_report(self):
        REPORT, DONE = 1, 2
        states, rows, out = self.touches("200,450")                   # Systemrapport
        self.assertEqual(states, [(1, 0, REPORT, DONE)])
        self.assertGreater((out / "report.txt").stat().st_size, 1000)
        states, _, _ = self.touches("200,450", "380,780", "200,450")  # run it, go back, open it again
        self.assertEqual([s[0] for s in states], [1, 0, 1])

    def test_a_press_that_slides_off_does_nothing(self):
        states, _, _ = self.touches("560,660,200,660")                # down on Lukk, up on Om Ridge
        self.assertEqual(states, [(0, 0, 0, 0)])
        states, _, _ = self.touches("5,5,560,660")                    # down on nothing, up on Lukk
        self.assertEqual(states, [(0, 0, 0, 0)])

    def test_stopped_work_says_so_on_its_tile_and_on_its_screen(self):
        WARN = NIGHT["warn"]
        home, _ = self.shot("hs", "--screen", "homestopped")
        idle, _ = self.shot("hi", "--screen", "home")
        work, _ = self.shot("ws", "--screen", "stopped")
        colours = lambda rows: {support.pixel(rows, x, y) for y in range(0, 856, 2) for x in range(0, 768, 2)}
        self.assertIn(WARN, colours(home))
        self.assertNotIn(WARN, colours(idle))
        self.assertIn(WARN, colours(work))

    def test_every_piece_of_work_gets_its_own_folder_and_a_log_that_tells_the_run_from_its_start(self):
        code, log, _ = support.run("--shot", "t.bmp", "--stick", str(self.stick), "--screen", "home",
                                   "--tap", "200,450", "--tap", "380,780", "--tap", "200,450")   # the report, twice
        self.assertEqual(code, 0, log)
        folders = [Path(f) for f in dict.fromkeys(re.findall(r"output folder (.+?)\r?\n", log))]
        self.assertEqual(len(folders), 2, log)        # the one opened at the start serves the first run; the second gets its own
        logs = [(f / "ridge.log").read_text(encoding="utf-8") for f in folders]
        for folder, text in zip(folders, logs):
            self.assertTrue(str(folder).startswith(str(self.stick / "RIDGE" / "out")))
            self.assertGreater((folder / "report.txt").stat().st_size, 1000)
            self.assertEqual(text.count("job: report started"), 1)
            self.assertEqual(text.count("job: ended in state 2"), 1)
            self.assertRegex(text.lstrip()[:40], r"^0\.000  Ridgelauncher \d+\.\d+\.\d+,", text[:80])
            self.assertIn("start arguments", text)
        self.assertNotIn("from the start of this run", logs[0])
        self.assertIn("from the start of this run", logs[1])

    def test_work_that_does_not_stop_gets_a_way_out(self):
        HOME, WORK = 0, 1
        # A stop was asked for long ago and the work still runs: the button under the numbers closes the program.
        code, log, _ = support.run("--shot", "k.bmp", "--stick", str(self.stick), "--screen", "stuck", "--tap", "380,780")
        self.assertEqual(code, 0, log)
        self.assertIn("screen 1, close wanted 1", log)
        # A stop was asked for just now: the same place is still Avbryt, and closes nothing.
        code, log, _ = support.run("--shot", "k.bmp", "--stick", str(self.stick), "--screen", "stopping", "--tap", "380,780")
        self.assertIn("screen 1, close wanted 0", log)

    def test_nothing_is_drawn_outside_the_edge_distance(self):
        for screen in ("home", "work", "about"):
            rows, _ = self.shot("m", "--screen", screen)
            for y in range(0, 856, 2):
                self.assertEqual(support.pixel(rows, 10, y), NIGHT["ground"], (screen, y))
                self.assertEqual(support.pixel(rows, 757, y), NIGHT["ground"], (screen, y))


class WholeProgram(Built):
    def test_it_opens_a_window_runs_its_loop_and_closes_itself_when_left_alone(self):
        code, log, out = support.run("--show", "--idle-ms", "400", timeout=30)
        self.assertEqual(code, 0, log)
        self.assertRegex(log, r"window: screen \d+ x \d+, window [0-9a-f]+ at \(80,40\) 768 x 856")
        self.assertIn("closing: no touch and no work for 400 ms", log)
        self.assertIn("closed", log)
        self.assertNotIn("job:", log)                    # nothing was asked for, so nothing was done
        self.assertIsNone(out)                           # and without a stick nothing was written anywhere
        self.assertNotIn("output folder", log)

    def test_a_copy_the_stick_asks_for_runs_beside_the_window_and_its_result_stays_up_longer(self):
        base = Path(tempfile.mkdtemp(prefix="ridge-auto-"))
        try:
            (base / "stick" / "RIDGE").mkdir(parents=True)
            source = base / "unit.bin"
            source.write_bytes(os.urandom(150_000))
            (base / "stick" / "RIDGE" / "auto.txt").write_text("")
            (base / "stick" / "RIDGE" / "plan.txt").write_text(f"file {source}\n", encoding="utf-8")
            code, log, out = support.run("--show", "--idle-ms", "300", "--stick", str(base / "stick"), timeout=60)
            self.assertEqual(code, 0, log)
            self.assertIn("the stick asks for a copy at once", log)
            self.assertIn("job: ended in state 2", log)
            self.assertIn("closing: no touch and no work for 3000 ms", log)       # ten times the 300 of an empty screen
            at = {word: float(re.search(rf"^\s*(\d+\.\d+)  {word}", log, re.M).group(1)) for word in ("job: ended", "closing:")}
            # The clock for the result starts at the last turn of the window's loop in which the work was
            # still seen running, which is one turn before the line about its end. On a PC whose screen is
            # off, Windows lets such a turn take longer (seen on 2026-12-27: 2.891 s), so the margin is
            # three turns' worth and not one. What is tested is "ten times 300 ms, not 300 ms".
            self.assertGreaterEqual(at["closing:"] - at["job: ended"], 2.7)
            self.assertEqual((out / "files" / str(source).replace(":", "")).read_bytes(), source.read_bytes())
            self.assertIn("closed", log)
        finally:
            shutil.rmtree(base, ignore_errors=True)

    def test_a_second_start_leaves_at_once_and_the_first_goes_on(self):
        first = subprocess.Popen([str(support.PC), "--show", "--idle-ms", "5000"], stdout=subprocess.PIPE)
        try:
            for line in first.stdout:
                if b"window: screen" in line:
                    break
            code, log, _ = support.run("--show", "--idle-ms", "400", timeout=30)
            self.assertEqual(code, 4, log)
            self.assertIn("already running; leaving", log)
            self.assertNotIn("window: screen", log)
            self.assertNotIn("output folder", log)               # it left before it had written anything
            self.assertNotRegex(log, r"Ridgelauncher \d+\.")
            rest = first.communicate(timeout=30)[0].decode("utf-8", "replace")
        finally:
            if first.poll() is None:
                first.kill()
        self.assertEqual(first.returncode, 0)
        self.assertIn("closing: no touch and no work for 5000 ms", rest)

    def test_touches_through_the_real_window_and_a_stick_that_comes_after_the_start(self):
        import ctypes
        from ctypes import wintypes
        user = ctypes.WinDLL("user32", use_last_error=True)
        user.FindWindowW.restype = wintypes.HWND
        user.FindWindowW.argtypes = [wintypes.LPCWSTR, wintypes.LPCWSTR]
        user.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
        base = Path(tempfile.mkdtemp(prefix="ridge-late-"))
        program = subprocess.Popen([str(support.PC), "--show", "--idle-ms", "8000", "--stick", str(base)], stdout=subprocess.PIPE)
        seen: list[str] = []

        def wait_for(words: str) -> str:
            for raw in program.stdout:
                seen.append(raw.decode("utf-8", "replace"))
                if words in seen[-1]:
                    return seen[-1]
            self.fail(f"the program ended before it said {words!r}:\n" + "".join(seen))

        def touch(x: int, y: int) -> None:
            window = user.FindWindowW("RidgeLauncher", None)
            self.assertTrue(window)
            for message in (0x0201, 0x0202):                       # left button down, then up, at the same point
                self.assertTrue(user.PostMessageW(window, message, 0, (y << 16) | x))
                time.sleep(0.15)

        try:
            wait_for("window: screen")
            self.assertFalse(any("output folder" in line for line in seen))     # no stick yet: nothing written
            (base / "RIDGE").mkdir()                                            # now the stick "is put in"
            time.sleep(1.6)                                                     # the start screen looks once a second
            touch(200, 450)                                                     # Systemrapport
            wait_for("job: ended in state 2")
            time.sleep(0.8)                                                     # let the screen show the result first
            log = "".join(seen)
            self.assertIn("Rapporten ligger på minnepinnen", log)
            out = Path(re.findall(r"output folder (.+?)\r?\n", log)[-1])
            self.assertTrue(str(out).startswith(str(base / "RIDGE" / "out")), out)
            self.assertGreater((out / "report.txt").stat().st_size, 1000)
            # Tilbake, then Lukk. The window takes a touch at the screen it shows at that moment, and on a
            # PC whose screen is off Windows lets the window's loop run slowly, so that a touch can come
            # before the screen it was meant for (seen on 2026-12-27, in a whole run only). The pair is
            # therefore given again, with a pause, until the program has closed: three times at most, and
            # well inside the eight seconds after which it would close by itself.
            for attempt in range(3):
                touch(380, 780)                                                 # Tilbake
                time.sleep(0.4)
                touch(560, 660)                                                 # Lukk
                try:
                    program.wait(timeout=1.2)
                    break
                except subprocess.TimeoutExpired:
                    pass
            rest = program.communicate(timeout=30)[0].decode("utf-8", "replace")
            self.assertEqual(program.returncode, 0, rest)
            self.assertIn("closed", rest)
            self.assertNotIn("closing: no touch", rest, "".join(seen) + rest)   # it was the touch that closed it
        finally:
            if program.poll() is None:
                program.kill()
            program.wait(timeout=10)
            shutil.rmtree(base, ignore_errors=True)


class UnitDrawing(Built):
    """The drawing code that will run on the unit, checked against the PC's own.

    The unit's back end is run over a stand-in for the graphics library
    (tests/gl_emulation.c). Every screen must come out pixel for pixel as the
    PC back end draws it, and the stand-in must not have seen one call it
    considers wrong.
    """

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        if not support.PCGL.exists():
            raise unittest.SkipTest("build first: python app/build.py pcgl")
        cls.stick = Path(tempfile.mkdtemp(prefix="ridge-stick-"))
        (cls.stick / "RIDGE").mkdir()

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.stick, ignore_errors=True)

    def both(self, *args: str):
        pictures = []
        for program in (support.PC, support.PCGL):
            code, log, out = support.run("--shot", "p.bmp", "--stick", str(self.stick), *args, program=program)
            self.assertEqual(code, 0, log)
            pictures.append((out / "p.bmp").read_bytes())
            if program == support.PCGL:
                self.assertIn("gl emulation: 0 problems", log)
                self.assertIn("colour bits 5-6-5", log)
        return pictures

    def test_every_screen_is_the_same_picture_through_both_back_ends(self):
        for screen in ("home", "homework", "homestopped", "work", "stopping", "stuck", "done", "stopped", "failed", "about"):
            for extra in ((), ("--builtin-font",), ("--day",)):
                ours, units = self.both("--screen", screen, *extra)
                self.assertEqual(len(ours), len(units))
                self.assertTrue(ours == units, (screen, extra))

    def test_the_same_after_touches_and_real_work(self):
        ours, units = self.both("--screen", "home", "--tap", "200,660", "--tap", "380,780", "--tap", "560,250")
        self.assertTrue(ours == units)


class Work(Built):
    def setUp(self):
        self.base = Path(tempfile.mkdtemp(prefix="ridge-work-"))
        self.unit = self.base / "unit"
        self.stick = self.base / "stick"
        (self.unit / "SD" / "PartNumber").mkdir(parents=True)
        (self.unit / "APL" / "sub").mkdir(parents=True)
        (self.stick / "RIDGE").mkdir(parents=True)
        (self.unit / "SD" / "PartNumber" / "PartNumber3.bin").write_bytes(bytes(range(256)) * 3)
        (self.unit / "APL" / "DiPO.exe").write_bytes(os.urandom(200_001))
        (self.unit / "APL" / "sub" / "blåbær æøå.dat").write_bytes(os.urandom(70_000))
        (self.unit / "APL" / "empty.txt").write_bytes(b"")
        (self.unit / "APL" / "exactly-one-chunk.bin").write_bytes(os.urandom(65536))

    def tearDown(self):
        shutil.rmtree(self.base, ignore_errors=True)

    def plan(self, text: str) -> None:
        (self.stick / "RIDGE" / "plan.txt").write_text(text, encoding="utf-8")

    def test_copy_is_complete_correct_and_leaves_the_source_alone(self):
        self.plan(f"# a comment\n\ntree {self.unit}\\SD\\PartNumber\nfile {self.unit}\\APL\\DiPO.exe\n"
                  f"file {self.unit}\\APL\\missing.bin\nmemory ridge-pc.exe\nmemory not-loaded.dll\n"
                  f"tree {self.unit}\\APL\nnonsense line\n")
        before = tree_state(self.unit)
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 0, log)
        self.assertEqual(tree_state(self.unit), before)                       # the "unit" is untouched
        self.assertTrue(str(out).startswith(str(self.stick / "RIDGE" / "out")))

        lines = [l.split("\t") for l in (out / "files.tsv").read_text(encoding="utf-8").splitlines()[1:]]
        copied = [l for l in lines if l[0] == "ok"]
        self.assertEqual(len(copied), 5)                                      # the file named twice is copied once
        for _, size, crc, _, source in copied:
            data = Path(source).read_bytes()
            self.assertEqual(int(size), len(data), source)
            self.assertEqual(int(crc, 16), zlib.crc32(data) & 0xFFFFFFFF, source)
            mirrored = out / "files" / source.replace(":", "")
            self.assertEqual(mirrored.read_bytes(), data, source)
        results = {l[0] for l in lines}
        self.assertTrue({"ok", "not-there", "not-loaded", "memory", "unknown-line", "already-copied"} <= results, results)

        memory = next(l for l in lines if l[0] == "memory")
        image = next((out / "memory").glob("ridge-pc.exe-*.bin")).read_bytes()
        self.assertEqual(image[:2], b"MZ")
        self.assertEqual(len(image) % 4096, 0)
        self.assertEqual(int(memory[1]), len(image))
        self.assertEqual(int(memory[2], 16), zlib.crc32(image) & 0xFFFFFFFF)

        for name in ("report.txt", "registry.txt", "tree.txt", "ridge.log", "files.tsv"):
            self.assertGreater((out / name).stat().st_size, 0, name)
        # everything written is inside the output folder
        written = {p for p in self.stick.rglob("*") if p.is_file()}
        self.assertTrue(all(str(p).startswith(str(out)) or p.name == "plan.txt" for p in written))

    def rows(self, out: Path) -> list[list[str]]:
        return [l.split("\t") for l in (out / "files.tsv").read_text(encoding="utf-8").splitlines()[1:]]

    def test_the_short_report_comes_first_and_the_long_lists_last(self):
        self.plan(f"file {self.unit}\\APL\\DiPO.exe\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 0, log)
        steps = ["job: copy started", "report: system", "report: report.txt written", "copy: using", "copy: file",
                 "report: the registry", "report: registry.txt written", "report: the list of all files",
                 "report: tree.txt written", "job: ended in state 2"]
        at = [log.index(step) for step in steps]
        self.assertEqual(at, sorted(at))

    def test_a_stop_in_the_middle_of_a_copy_keeps_what_was_written_and_says_so(self):
        many = self.unit / "many"
        many.mkdir()
        for i in range(400):
            (many / f"f{i:03}.bin").write_bytes(os.urandom(3000))
        self.plan(f"tree {many}\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick), "--stop-at", "25")
        self.assertEqual(code, 3, log)
        self.assertIn("Stoppet. Det som rakk å bli skrevet, ligger på minnepinnen.", log)
        self.assertIn("job: ended in state 4", log)
        copied = [r for r in self.rows(out) if r[0] == "ok"]
        self.assertGreaterEqual(len(copied), 24)
        self.assertLess(len(copied), 400)
        for _, size, crc, _, source in copied:
            data = Path(source).read_bytes()
            self.assertEqual((int(size), int(crc, 16)), (len(data), zlib.crc32(data) & 0xFFFFFFFF), source)
            self.assertEqual((out / "files" / source.replace(":", "")).read_bytes(), data, source)
        self.assertEqual(len(list((out / "files").rglob("*.bin"))), len([r for r in self.rows(out) if r[0] in ("ok", "stopped")]))
        self.assertGreater((out / "report.txt").stat().st_size, 1000)
        self.assertFalse((out / "registry.txt").exists())      # the long lists are not started after a stop
        self.assertFalse((out / "tree.txt").exists())

    def test_a_stop_before_the_copy_has_begun_copies_nothing(self):
        self.plan(f"tree {self.unit}\\APL\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick), "--stop-at", "0")
        self.assertEqual(code, 3, log)
        self.assertFalse((out / "files.tsv").exists())
        self.assertFalse((out / "files").exists())
        self.assertTrue((out / "report.txt").exists())
        self.assertTrue((out / "ridge.log").exists())

    def test_a_plan_saved_as_two_bytes_a_letter_is_refused_whole(self):
        for encoding in ("utf-16", "utf-16-le", "utf-16-be"):
            (self.stick / "RIDGE" / "plan.txt").write_text(f"file {self.unit}\\APL\\DiPO.exe\n", encoding=encoding)
            code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
            self.assertEqual(code, 1, (encoding, log))
            self.assertIn("ikke lagret som vanlig tekst", log)
            self.assertIn("job: ended in state 3", log)
            self.assertFalse((out / "files").exists())
            self.assertFalse((out / "registry.txt").exists())

    def test_a_plan_with_the_mark_some_editors_put_first_is_read(self):
        (self.stick / "RIDGE" / "plan.txt").write_text(f"file {self.unit}\\APL\\DiPO.exe\r\n", encoding="utf-8-sig")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 0, log)
        self.assertEqual([r[0] for r in self.rows(out)], ["ok"])

    def test_a_plan_with_nothing_that_can_be_done_fails_instead_of_looking_finished(self):
        self.plan("# only a comment\n\nfiles C:\\x\ntreehouse C:\\y\nfile\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 1, log)
        self.assertIn("Planen hadde ingen linjer som kunne utføres", log)
        self.assertEqual([r[0] for r in self.rows(out)], ["unknown-line"] * 3)
        self.assertFalse((out / "files").exists())

    def test_a_path_too_long_to_keep_whole_is_reported_and_never_cut(self):
        long_name = "n" * 150 + ".bin"
        (self.unit / "APL" / long_name).write_bytes(b"x" * 100)
        self.plan(f"tree {self.unit}\\APL\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 0, log)
        rows = self.rows(out)
        self.assertEqual([r[4] for r in rows if r[0] == "path-too-long"], [str(self.unit / "APL" / long_name)])
        self.assertEqual([p.name for p in out.rglob("*") if p.name.startswith("nnnn")], [])
        self.assertEqual(len([r for r in rows if r[0] == "ok"]), 4)       # everything else in the folder is there

    def test_everything_loaded_in_a_program_is_taken_once_and_after_the_lists(self):
        self.plan("memory kernel32.dll\nlists\nloaded ridge-pc.exe\nloaded nothing.exe\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 0, log)
        rows = self.rows(out)
        images = [r for r in rows if r[0] == "memory"]
        names = [r[4].split(" in ")[0].lower() for r in images]
        self.assertIn("ridge-pc.exe", names)
        self.assertIn("ntdll.dll", names)
        self.assertGreaterEqual(len(names), 5)
        self.assertEqual(len(names), len(set(names)))                       # each library once
        self.assertEqual(names.count("kernel32.dll"), 1)                    # the one asked for by name is not taken again
        self.assertEqual([r[4].split(" in ")[0].lower() for r in rows if r[0] == "already-copied"], ["memory kernel32.dll"])
        self.assertEqual([r[4] for r in rows if r[0] == "not-running"], ["loaded nothing.exe"])
        for _, size, crc, note, source in images:
            found = re.fullmatch(r"(.+) in ([0-9a-f]+) at ([0-9a-f]+) for ([0-9a-f]+)", source)
            path = out / "memory" / f"{found.group(1)}-{found.group(2)}-at-{found.group(3)}-for-{found.group(4)}.bin"
            data = path.read_bytes()
            self.assertEqual((len(data), zlib.crc32(data) & 0xFFFFFFFF), (int(size), int(crc, 16)), source)
            self.assertEqual(len(data), int(found.group(4), 16), source)
            self.assertEqual(data[:2], b"MZ", source)
        self.assertEqual(len(list((out / "memory").glob("*.bin"))), len(images))
        # the two long lists were written where the plan said, and once
        steps = ["copy: memory kernel32.dll", "copy: lists", "report: tree.txt written", "copy: loaded ridge-pc.exe",
                 "copy: everything loaded in ridge-pc.exe", "job: ended in state 2"]
        at = [log.index(step) for step in steps]
        self.assertEqual(at, sorted(at))
        self.assertEqual(log.count("report: tree.txt written"), 1)
        self.assertEqual(log.count("report: registry.txt written"), 1)

    def test_the_pc_build_never_sweeps_the_pc_and_has_no_plan_of_its_own(self):
        self.plan("loaded all\nown ridge-pc.exe\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual([r[0] for r in self.rows(out)], ["not-on-a-pc", "not-on-a-pc"])   # nor does it read what a program of this PC holds
        self.assertFalse((out / "memory").exists())
        (self.stick / "RIDGE" / "plan.txt").unlink()                 # no plan file: nothing is copied at all
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 1, log)
        self.assertIn("Planen hadde ingen linjer som kunne utføres", log)
        self.assertEqual(self.rows(out), [])
        self.assertFalse((out / "files").exists())
        self.assertFalse((out / "memory").exists())

    def test_nothing_is_written_for_memory_that_cannot_be_read_unless_it_was_a_chosen_range(self):
        # 0x1000 to 0x4000 holds nothing in any program on this PC.
        self.plan("range ridge-pc.exe 1000 4000\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual([r[0] for r in self.rows(out)], ["memory"])                 # a range is taken as asked: zeros, counted
        self.assertEqual(next((out / "memory").glob("*.bin")).read_bytes(), bytes(0x3000))

    def test_a_plan_of_which_nothing_exists_does_not_end_as_done(self):
        self.plan(f"file {self.unit}\\nothing.bin\nfile {self.unit}\\APL\\gone.dll\ntree {self.unit}\\none\nmemory not-loaded.dll\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 1, log)
        self.assertIn("Ingenting ble kopiert", log)
        self.assertIn("job: ended in state 3", log)
        self.assertEqual(sorted(r[0] for r in self.rows(out)), ["not-loaded", "not-there", "not-there", "not-there"])

    def test_a_plan_too_long_to_be_read_whole_is_not_used_in_part(self):
        self.plan("".join(f"file {self.unit}\\APL\\DiPO.exe\n" for _ in range(400)))          # more than the program reads
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 1, log)
        self.assertIn("Planfilen plan.txt er for lang", log)
        self.assertEqual(self.rows(out), [])
        self.plan(f"file {self.unit}\\APL\\DiPO.exe\nfile {self.unit}\\" + "x" * 420 + "\n")   # one line too long
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 1, log)
        self.assertIn("Planfilen plan.txt er for lang", log)
        self.assertFalse((out / "files").exists())

    def test_a_folder_too_deep_to_follow_is_listed_not_passed_over(self):
        deep = self.unit / "deep"
        for level in range(19):
            deep = deep / f"l{level}"
        deep.mkdir(parents=True)
        (deep / "bottom.bin").write_bytes(b"x")
        (self.unit / "deep" / "top.bin").write_bytes(b"y")
        self.plan(f"tree {self.unit}\\deep\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        rows = self.rows(out)
        self.assertEqual([r[0] for r in rows if r[0] != "ok"], ["too-deep"])
        self.assertEqual(len([r for r in rows if r[0] == "ok"]), 1)
        self.assertFalse(any(p.name == "bottom.bin" for p in out.rglob("*")))

    def test_a_refused_copy_makes_nothing_in_the_programs_own_folder(self):
        own = support.PC.parent / "data"
        shutil.rmtree(own, ignore_errors=True)
        code, log, out = support.run("--job", "copy")
        self.assertEqual(code, 1, log)
        self.assertIn("Minnepinnen er ikke tilkoblet", log)
        self.assertIsNone(out)
        self.assertFalse(own.exists())

    def test_a_list_from_an_earlier_run_never_stays_in_the_fixed_folder(self):
        code, log, out = support.run("--job", "report")
        self.assertEqual(code, 0, log)
        self.assertIn("[HKEY_CURRENT_USER", (out / "registry.txt").read_text(encoding="utf-8"))
        code, log, again = support.run("--job", "report", "--stop-at", "0")           # stopped before the lists
        self.assertEqual((code, again), (3, out), log)
        for name in ("registry.txt", "tree.txt"):
            self.assertIn("Not written in this run", (out / name).read_text(encoding="utf-8"), name)

    def test_a_report_whose_own_files_cannot_be_written_does_not_end_as_done(self):
        own = support.PC.parent / "data"
        shutil.rmtree(own, ignore_errors=True)
        (own / "out" / "latest" / "registry.txt").mkdir(parents=True)      # a folder in the way of the file
        try:
            code, log, out = support.run("--job", "report")
            self.assertEqual(code, 3, log)
            self.assertIn("Ikke alt kunne skrives", log)
            self.assertIn("job: registry.txt could not be written whole", log)
            self.assertGreater((out / "report.txt").stat().st_size, 1000)
        finally:
            shutil.rmtree(own, ignore_errors=True)

    def test_a_plan_that_is_there_but_cannot_be_read_is_not_replaced_by_another(self):
        (self.stick / "RIDGE" / "plan.txt").mkdir()                        # something of that name that is no readable file
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 1, log)
        self.assertIn("Planfilen plan.txt finnes, men kan ikke leses", log)
        self.assertEqual(self.rows(out), [])
        (self.stick / "RIDGE" / "plan.txt").rmdir()
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick), "--plan", str(self.base / "no-such-plan.txt"))
        self.assertEqual(code, 1, log)
        self.assertIn("kan ikke leses", log)

    def test_a_stick_that_cannot_be_written_to_is_not_called_missing(self):
        (self.stick / "RIDGE" / "out").write_text("a file where the folder should be")
        for job in ("copy", "report"):
            code, log, out = support.run("--job", job, "--stick", str(self.stick))
            self.assertEqual(code, 1, log)
            self.assertIn("Kan ikke skrive til minnepinnen. Er den full eller skrivebeskyttet?", log)
            self.assertNotIn("ikke tilkoblet", log)
            self.assertIsNone(out)

    def test_a_file_reached_twice_is_copied_once(self):
        self.plan(f"file {self.unit}\\APL\\DiPO.exe\ntree {self.unit}\\APL\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 0, log)
        self.assertEqual([r[0] for r in self.rows(out) if r[4].endswith("DiPO.exe")], ["ok", "already-copied"])

    def test_without_a_stick_every_run_uses_the_same_folder_of_the_program(self):
        code, log, first = support.run("--job", "report")
        self.assertEqual(code, 0, log)
        code, log, second = support.run("--job", "report")
        self.assertEqual(code, 0, log)
        self.assertEqual(first, second)
        self.assertEqual(first, support.PC.parent / "data" / "out" / "latest")
        text = (second / "ridge.log").read_text(encoding="utf-8")
        self.assertEqual(text.count("job: report started"), 1)            # the earlier run's log was replaced
        self.assertRegex(text, r"Ridgelauncher \d+\.\d+\.\d+, started")    # and it holds the lines from before the work

    def test_a_chosen_range_of_memory_is_copied_exactly(self):
        # A library of the system lies at the same address in every program, so this test can
        # read in its own memory what the copy must find in the other program's.
        import ctypes
        base = ctypes.windll.kernel32._handle
        expected = ctypes.string_at(base, 0x1000)
        self.plan(f"range ridge-pc.exe {base:x} {base + 0x3000:x}\nrange ridge-pc.exe 1000 4000\n"
                  f"range ridge-pc.exe 5000 4000\nrange nothing.exe 1000 2000\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 0, log)
        lines = [l.split("\t") for l in (out / "files.tsv").read_text(encoding="utf-8").splitlines()[1:]]
        images = sorted((out / "memory").glob("*.bin"), key=lambda p: p.stat().st_size)
        self.assertEqual([p.stat().st_size for p in images], [0x3000, 0x3000])
        real = next(p for p in images if p.read_bytes()[:2] == b"MZ")
        self.assertEqual(real.read_bytes()[:0x1000], expected)
        self.assertIn(f"-at-{base:x}-for-3000.bin", real.name)
        self.assertEqual(zlib.crc32(real.read_bytes()) & 0xFFFFFFFF,
                         int(next(l for l in lines if l[0] == "memory" and "0-pages" in l[3])[2], 16))
        empty = next(p for p in images if p != real)
        self.assertEqual(empty.read_bytes(), bytes(0x3000))            # nothing mapped there: zeros, and counted
        # Nothing is in use at that address, the system says so, and the pages are not even tried.
        self.assertTrue(any(l[0] == "memory" and l[3] == "3-pages-unreadable,3-of-them-not-touched" for l in lines), lines)
        self.assertEqual(sorted(l[0] for l in lines if l[0] not in ("memory", "ok")), ["bad-range", "not-running"])

    def test_report_alone_goes_to_the_programs_own_folder_without_a_stick(self):
        code, log, out = support.run("--job", "report")
        self.assertEqual(code, 0, log)
        self.assertIn(str(support.PC.parent / "data" / "out"), str(out))
        text = (out / "report.txt").read_text(encoding="utf-8")
        for section in ("system", "drawing", "storage", "processes", "modules by process", "fonts"):
            self.assertIn(f"== {section}", text)
        self.assertIn("ridge-pc.exe", text.split("== modules by process")[1].split("== fonts")[0])
        windows = (out / "windows.txt").read_text(encoding="utf-8")                # the list of windows is a file of its own, written last
        self.assertIn("Top-level windows from front to back", windows)
        self.assertIn("class \"", windows)
        self.assertLess(log.index("report: tree.txt written"), log.index("windows: everything else is written"))
        self.assertIn("lagret i appens egen mappe", log)

    def test_copy_without_a_stick_is_refused(self):
        code, log, _ = support.run("--job", "copy")
        self.assertEqual(code, 1)
        self.assertIn("Minnepinnen er ikke tilkoblet", log)

    def test_a_folder_without_the_marker_is_not_a_stick(self):
        shutil.rmtree(self.stick / "RIDGE")
        code, log, _ = support.run("--job", "copy", "--stick", str(self.stick))
        self.assertEqual(code, 1)
        self.assertEqual([p for p in self.stick.rglob("*")], [])

    def test_the_copy_never_copies_its_own_output(self):
        self.plan(f"tree {self.stick}\n")
        code, log, out = support.run("--job", "copy", "--stick", str(self.stick))
        lines = (out / "files.tsv").read_text(encoding="utf-8").splitlines()[1:]
        self.assertFalse(any("RIDGE\\out" in l for l in lines), lines)


class TestedProgram(unittest.TestCase):
    """Only a program that passed the tests may be packed for a stick."""

    def setUp(self):
        import check
        self.check = check
        self.folder = Path(tempfile.mkdtemp(prefix="ridge-tested-"))
        self.before = check.NOTE
        check.NOTE = self.folder / "tested.json"
        self.image = self.folder / "Ridge.exe"
        self.image.write_bytes(b"a program")

    def tearDown(self):
        self.check.NOTE = self.before
        shutil.rmtree(self.folder, ignore_errors=True)

    def test_no_note_a_note_for_another_program_and_a_note_for_this_one(self):
        import json
        self.assertEqual(self.check.state(self.image)[0], "untested")
        self.check.NOTE.write_text("not json")
        self.assertEqual(self.check.state(self.image)[0], "untested")
        self.check.NOTE.write_text(json.dumps({"sha256": "0" * 64, "tests": 60, "when": "2026-12-25T05:00:00+01:00"}))
        self.assertEqual(self.check.state(self.image)[0], "different")
        # From version 0.4 the files of the program's picture lie beside the program, go into the package
        # with it, and are noted with it.
        picture = {"main.qml": b"a picture", "Home.qml": b"its page without a stick", "Tokens.js": b"its colours",
                   "Texts.js": b"its texts in every language", "flags.png": b"the flags beside them"}
        self.assertEqual(sorted(picture), sorted(build.QML_FILES))
        for name, data in picture.items():
            (self.folder / name).write_bytes(data)
        note = {"sha256": hashlib.sha256(b"a program").hexdigest(), "tests": 60, "when": "2026-12-25T05:00:00+01:00"}
        self.check.NOTE.write_text(json.dumps(note))
        self.assertEqual(self.check.state(self.image)[0], "untested")          # a note from before the picture: not enough
        note["picture"] = {name: hashlib.sha256(data).hexdigest() for name, data in picture.items()}
        self.check.NOTE.write_text(json.dumps(note))
        state, sentence = self.check.state(self.image)
        self.assertEqual(state, "tested")
        self.assertIn("60 tests", sentence)
        (self.folder / "main.qml").write_bytes(b"a picture, changed")
        state, sentence = self.check.state(self.image)
        self.assertEqual(state, "different")
        self.assertIn("main.qml", sentence)
        (self.folder / "main.qml").write_bytes(picture["main.qml"])
        (self.folder / "Tokens.js").unlink()
        self.assertEqual(self.check.state(self.image)[0], "different")         # one of them gone
        (self.folder / "Tokens.js").write_bytes(picture["Tokens.js"])
        self.assertEqual(self.check.state(self.image)[0], "tested")
        self.image.write_bytes(b"a program, changed")
        self.assertEqual(self.check.state(self.image)[0], "different")

    def test_the_note_is_about_the_program_the_tests_ran_beside(self):
        source = (HERE.parent / "check.py").read_text(encoding="utf-8")
        main = source[source.index("def main()"):]                     # the order of the work itself (the tests' own running stands above it)
        kept = main.index("first = image.read_bytes()")
        tests = main.index("run_tests()")
        again = main.index("build.build_unit(tools).read_bytes() != first")
        self.assertLess(kept, tests)                                   # read before the tests run
        self.assertLess(tests, again)                                  # compared with a build made after them
        self.assertIn("hashlib.sha256(first).hexdigest()", source)     # and it is that first program that is noted
        self.assertNotIn("!= image.read_bytes()", source)              # never a file compared with itself
        # The same for the files of the program's picture, from version 1.0 (the reader of the page, 2026-12-31): what is
        # noted is what the tests drew, the files of the made-up unit's folder, read before the tests; the unit's folder
        # has to hold the same before them and still after them.
        taken = main.index('drawn = {name: sha256(build.OUT / "standin" / name) for name in build.QML_FILES}')
        same = 'if {name: sha256(image.parent / name) for name in build.QML_FILES} != drawn:'
        self.assertEqual(main.count(same), 2)
        self.assertLess(taken, main.index(same))
        self.assertLess(main.index(same), tests)                       # once before the tests
        self.assertLess(again, main.rindex(same))                      # and once after the build that follows them
        self.assertIn('"picture": drawn}', main)
        # And the unit's program is built before any program of the tests as well, and has to be the same bytes when they
        # are all built (the ninth reader of 2026-12-31, finding 4), with the piece made anew before each later build of it.
        early = main.index("before = build.build_unit(tools).read_bytes()")
        self.assertLess(early, main.index("build.build_standin(tools)"))
        self.assertLess(main.index("build.build_plane2_test(tools)"), kept)
        self.assertLess(kept, main.index("if first != before:"))
        self.assertLess(main.index("if first != before:"), tests)
        self.assertEqual(main.count("build.build_piece_image(tools)"), 3)
        self.assertLess(main.rindex("build.build_piece_image(tools)"), again)
        self.assertLess(tests, main.rindex("build.build_piece_image(tools)"))
        self.assertEqual(main.count("return 1"), 5)                    # the five ways out without a note: the builds, the picture's files twice, the tests, the program

    def test_a_run_side_by_side_holds_every_test_once_and_has_to_add_up(self):
        # From 2026-12-29 the tests against the made-up unit run several at a time (decision D-108). Every test is in exactly
        # one group, named by its whole name; the other modules run one after another, in one group; and a run whose groups
        # do not add up to the whole notes nothing.
        names = ([f"test_standin_x.Big.test_{i:03d}" for i in range(30)]
                 + ["test_standin_x.Big.test_001_and_more", "test_standin_x.Small.test_a", "test_standin_y.One.test_a",
                    "test_app.A.test_a", "test_app.B.test_b", "test_qml.C.test_c"])
        work = self.check.groups(names)
        beside = [pattern[1:] for _, patterns in work for pattern in patterns if pattern.startswith("*")]
        self.assertEqual(sorted(beside), sorted(name for name in names if name.startswith("test_standin")))
        self.assertTrue(all(len(patterns) <= self.check.GROUP for _, patterns in work if patterns[0].startswith("*")))
        self.assertEqual([patterns for _, patterns in work if not patterns[0].startswith("*")], [["test_app.", "test_qml."]])
        # A whole name picks its own test and not one whose name only begins with it (the way the test runner takes "*").
        import fnmatch
        self.assertTrue(fnmatch.fnmatchcase("test_standin_x.Big.test_001", "*test_standin_x.Big.test_001"))
        self.assertFalse(fnmatch.fnmatchcase("test_standin_x.Big.test_001_and_more", "*test_standin_x.Big.test_001"))
        source = (HERE.parent / "check.py").read_text(encoding="utf-8")
        self.assertIn("if ran != len(names):", source)
        self.assertLess(source.index("if ran != len(names):"), source.index("return good, ran, alone"))
        # A group that failed beside the others is run once more by itself; only a pass by itself counts, and it is noted.
        self.assertIn("again = run_group(patterns)", source)
        self.assertIn('note["passed only when run by themselves"] = alone', source)

    def test_a_test_may_be_left_out_only_for_want_of_the_cars_own_files(self):
        # One test reads copies of the car's own libraries, which are never in the repository: on a PC without them it
        # leaves itself out, and until 2026-12-31 that failed the whole check for everyone but the project's own PC, so
        # that nobody else could make a package. Now the check passes where that test alone was left out, for that
        # reason, and says so in its note; anything else that is left out fails it as before.
        check = self.check
        reason = check.WITHOUT_THE_CARS_FILES
        said = ("test_a (test_standin_face.TheNames.test_a) ... ok\n"
                "test_the_cars_own_libraries_export_every_one (test_standin_face.TheNames.test_the_cars_own_libraries_export_every_one)\n"
                "Read from the copies of the unit's files, where this PC has them (they are not in the repository). ... skipped " + repr(reason) + "\n"
                "setUpClass (test_qml.Run) ... skipped 'the Python package PyQt5 is not there: the QML is not run, only read'\n"
                "test_b (test_x.Y.test_b) ... skipped 'no unit image'\n")
        why = check.left_out(said)
        self.assertEqual([name for name, _ in why], ["test_standin_face.TheNames.test_the_cars_own_libraries_export_every_one",
                                                     "test_qml.Run.setUpClass", "test_x.Y.test_b"])
        self.assertEqual(why[0][1], reason)
        self.assertTrue(check.only_the_cars_files(why[:1], 1))
        self.assertFalse(check.only_the_cars_files(why[:2], 2))        # one of them for another reason
        self.assertFalse(check.only_the_cars_files(why[1:2], 1))       # another reason alone
        self.assertFalse(check.only_the_cars_files(why[:1], 2))        # the runner counted more than were named
        self.assertFalse(check.only_the_cars_files([], 0))
        # From version 1.0 there is a second reason of the same kind: the tests that draw every page with the car's own
        # type, which is no more in the repository than the car's libraries are.
        other = check.WITHOUT_THE_CARS_TYPE
        self.assertEqual(check.FOR_WANT_OF, (reason, other))
        fit = [("test_qml_fit.WithTheCarsLightType.test_every_text_of_every_language_has_room", other)]
        self.assertTrue(check.only_the_cars_files(fit, 1))
        self.assertTrue(check.only_the_cars_files(why[:1] + fit, 2))
        self.assertFalse(check.only_the_cars_files(why[:2] + fit, 3))
        # Each sentence is the one a test says when it leaves itself out, and no other test file says it.
        for sentence, where in ((reason, "test_standin_face.py"), (other, "test_qml_fit.py")):
            saying = [path.name for path in sorted(HERE.glob("test_*.py"))
                      if path.name != "test_app.py" and sentence in path.read_text(encoding="utf-8")]
            self.assertEqual(saying, [where])
        import test_qml_fit
        self.assertEqual(test_qml_fit.WITHOUT_THE_CARS_TYPE, other)
        source = (HERE.parent / "check.py").read_text(encoding="utf-8")
        self.assertIn("good = named.returncode == 0 and only_the_cars_files(why, int(count.group(1)) if count else 0)", source)
        self.assertIn("note[LEFT_OUT] = out", source)
        # A group that fails for something left out says which test and why (until version 1.0 its last line said "OK").
        self.assertIn("left out for another reason than the want of the car's own files", source)
        # And the note's sentence says it, so that whoever packs the program reads it.
        import json
        picture = {"main.qml": b"a picture", "Home.qml": b"its page without a stick", "Tokens.js": b"its colours",
                   "Texts.js": b"its texts in every language", "flags.png": b"the flags beside them"}
        self.assertEqual(sorted(picture), sorted(build.QML_FILES))
        for name, data in picture.items():
            (self.folder / name).write_bytes(data)
        note = {"sha256": hashlib.sha256(b"a program").hexdigest(), "tests": 60, "when": "2026-12-31T15:00:00+01:00",
                "picture": {name: hashlib.sha256(data).hexdigest() for name, data in picture.items()}}
        check.NOTE.write_text(json.dumps(note))
        self.assertNotIn("left out", check.state(self.image)[1])
        note[check.LEFT_OUT] = ["test_standin_face.TheNames.test_the_cars_own_libraries_export_every_one"]
        check.NOTE.write_text(json.dumps(note))
        state, sentence = check.state(self.image)
        self.assertEqual(state, "tested")
        self.assertIn("with 1 left out for want of the car's own files", sentence)

    def test_writing_a_package_is_refused_for_a_program_that_has_not_passed(self):
        import package
        source = (HERE.parent / "package.py").read_text(encoding="utf-8")
        gate = source.index('if write and tested != "tested"')
        self.assertLess(gate, source.index("shutil.rmtree(out"))          # before anything of a package is made
        self.assertLess(source.index("build.build_unit("), gate)          # and after the program was built anew
        self.assertTrue(callable(package.main))

    def test_a_package_of_our_own_series_is_refused_where_a_test_was_left_out(self):
        # The check passes on a PC without the car's own files with one test left out. A package that takes the ledger's
        # next letters is then refused, and the way with letters of one's own is named: so the project's own packages are
        # made only where every test ran, also should the copies go missing on its own PC.
        source = (HERE.parent / "package.py").read_text(encoding="utf-8")
        gate = source.index('if write and left_out and "--version" not in argv:')
        self.assertLess(source.index('if write and tested != "tested"'), gate)   # after the first gate
        self.assertLess(gate, source.index("shutil.rmtree(out"))                 # and before anything of a package is made
        self.assertIn(".get(check.LEFT_OUT, [])", source)                        # read from the check's own note
        self.assertIn("python app/package.py --write --version XX", source[gate:gate + 600])


class StickPlan(unittest.TestCase):
    def test_the_plan_for_a_stick_is_the_programs_own_list_and_can_be_kept_to_files(self):
        import stick
        own = stick.built_in_plan()
        self.assertEqual(own[0], "tree \\SD\\PartNumber")
        self.assertEqual(own[-2:], ["memory HMIManager.exe", "windows"])           # the program that draws the car's picture last, then the windows
        self.assertNotIn("loaded all", own)                                        # no sweep through everything that runs
        # Files and what the system says about itself come before any question about another program.
        first_memory = min(i for i, line in enumerate(own) if line.startswith(("memory", "loaded", "map")))
        for early in ("report", "lists", "tree \\Windows", "tree \\HDD3\\Qt"):
            self.assertLess(own.index(early), first_memory, early)
        self.assertEqual(own[first_memory:first_memory + 2], ["map", "loaded self"])    # questions first, then what is our own
        self.assertTrue(all(re.fullmatch(r"(tree|file|memory|loaded|lists|report|windows|map)( [\\\w. ]+)?", line) for line in own), own)
        text = stick.files_only_plan()
        lines = [l for l in text.split("\r\n") if l and not l.startswith("#")]
        self.assertEqual(lines, [line for line in own if line.split()[0] in ("tree", "file", "report", "lists")])
        self.assertEqual(lines[-1], "lists")
        text.encode("ascii")                                          # what the program can read
        # C text is read as C text: a name that begins with n after a backslash stays whole.
        self.assertEqual(stick.c_text("tree \\\\SD\\\\navi\\n"), "tree \\SD\\navi\n")
        with self.assertRaises(ValueError):
            stick.c_text("a\\tb")

    def test_a_plan_already_on_the_stick_is_never_passed_over_and_only_a_removable_drive_is_written_to(self):
        import contextlib
        import io
        import stick
        folder = Path(tempfile.mkdtemp(prefix="ridge-stickplan-"))
        try:
            (folder / "RIDGE").mkdir()
            plan = folder / "RIDGE" / "plan.txt"
            plan.write_text("file \\x\n")
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                with self.assertRaises(SystemExit) as stop:
                    stick.main([str(folder), "--no-package"])
                self.assertIn("--keep-plan", str(stop.exception))
                self.assertEqual(stick.main([str(folder), "--no-package", "--keep-plan"]), 0)
                self.assertEqual(stick.main([str(folder), "--no-package", "--drop-plan"]), 0)
                self.assertEqual(stick.main([str(folder), "--no-package", "--files-only"]), 0)
                with self.assertRaises(SystemExit) as stop:                        # two answers at once is no answer
                    stick.main([str(folder), "--no-package", "--keep-plan", "--drop-plan"])
                self.assertIn("give one of them", str(stop.exception))
                for flags in (["--files-only"], ["--drop-plan"], ["--keep-plan"]):
                    with self.assertRaises(SystemExit) as stop:                    # a folder on a fixed disk is no stick
                        stick.main([str(folder), "--no-package", "--write", *flags])
                    self.assertIn("not a removable drive", str(stop.exception))
            self.assertIn("replaces the program's own list. It begins: file \\x", out.getvalue())
            self.assertEqual(plan.read_text(), "file \\x\n")                       # none of the above wrote or removed anything
            self.assertEqual(sorted(p.name for p in folder.rglob("*")), ["RIDGE", "plan.txt"])
        finally:
            shutil.rmtree(folder, ignore_errors=True)


class StickThatAsksForNothing(unittest.TestCase):
    """From version 1.0: a stick with the folder RIDGE and nothing in it gets what the unit holds for it and nothing else
    (app/src/app.c), and the tool that writes sticks can make one (app/stick.py, --logs-only)."""

    def setUp(self):
        self.folder = Path(tempfile.mkdtemp(prefix="ridge-stick-nothing-"))
        self.addCleanup(shutil.rmtree, self.folder, True)

    def said(self, *words: str) -> str:
        import contextlib
        import io
        import stick
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(stick.main([str(self.folder), "--no-package", "--logs-only", *words]), 0)
        return out.getvalue()

    def test_it_says_what_such_a_stick_is_and_writes_nothing_without_the_word(self):
        said = self.said()
        self.assertIn("THIS STICK ASKS FOR NOTHING", said)
        self.assertIn("no report of the unit", said)
        self.assertIn("Nothing was written", said)
        self.assertEqual(list(self.folder.rglob("*")), [])

    def test_no_word_that_asks_for_something_goes_with_it(self):
        import stick
        for words in (["--face"], ["--tries", "2"], ["--anew", "--tries", "3"], ["--files-only"], ["--plan", "x.txt"], ["--changes"]):
            with self.assertRaises(SystemExit) as stop:
                stick.main([str(self.folder), "--no-package", "--logs-only", *words])
            self.assertTrue(str(stop.exception).startswith("--logs-only makes a stick that asks for nothing: leave out --"), words)
            for word in words:
                if word.startswith("--"):
                    self.assertIn(word, str(stop.exception), words)                      # each of them is named
        self.assertEqual(list(self.folder.rglob("*")), [])

    def test_every_file_the_tool_ever_put_into_the_folder_is_named_for_removal_and_a_strangers_file_stops_it(self):
        import stick
        marker = self.folder / "RIDGE"
        marker.mkdir()
        for name in stick.WORDS:
            (marker / name).write_text("x")
        said = self.said()
        for name in stick.WORDS:
            self.assertIn(f"RIDGE\\{name}: would be removed", said)
        self.assertEqual(sorted(p.name for p in marker.iterdir()), sorted(stick.WORDS))      # looking removed nothing
        # The list is every file the tool writes into the folder: the names in its own writing part, and the new word.
        source = (HERE.parent / "stick.py").read_text(encoding="utf-8")
        written = set(re.findall(r'root / "RIDGE" / "([a-z-]+\.txt)"', source)) | set(re.findall(r'\("([a-z-]+\.txt)", ', source))
        self.assertLessEqual(written, set(stick.WORDS))
        self.assertIn("unit.txt", stick.WORDS)                                           # (which asks for the report of the unit: src/jobs.c)
        (marker / "notes.txt").write_text("somebody's own")
        with self.assertRaises(SystemExit) as stop:
            stick.main([str(self.folder), "--no-package", "--logs-only"])
        self.assertIn("RIDGE holds what this tool did not put there (notes.txt)", str(stop.exception))

    def test_what_earlier_runs_wrote_stops_it_and_only_a_removable_drive_is_written_to(self):
        import stick
        (self.folder / "RIDGE" / "out" / "20261231-120000").mkdir(parents=True)
        with self.assertRaises(SystemExit) as stop:
            stick.main([str(self.folder), "--no-package", "--logs-only"])
        self.assertIn("RIDGE\\out", str(stop.exception))
        shutil.rmtree(self.folder / "RIDGE" / "out")
        with self.assertRaises(SystemExit) as stop:
            stick.main([str(self.folder), "--no-package", "--logs-only", "--write"])
        self.assertIn("not a removable drive", str(stop.exception))

    def test_written_it_is_an_empty_folder(self):
        import contextlib
        import io
        import stick
        marker = self.folder / "RIDGE"
        marker.mkdir()
        for name in ("auto.txt", "again.txt", "plan.txt", "write.txt"):
            (marker / name).write_text("x")
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(stick.logs_only(self.folder, True, True, [], self.folder / "none.vbf"), 0)   # (as on a removable drive)
        self.assertEqual(list(marker.iterdir()), [])
        self.assertTrue(marker.is_dir())
        self.assertIn("(empty)  RIDGE\\", out.getvalue())


class StickAsksForTheFace(unittest.TestCase):
    def test_the_large_view_is_asked_for_only_together_with_the_face(self):
        import contextlib
        import io
        import stick
        folder = Path(tempfile.mkdtemp(prefix="ridge-stickface-"))
        try:
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                with self.assertRaises(SystemExit) as stop:
                    stick.main([str(folder), "--no-package", "--large"])
                self.assertIn("it needs --face", str(stop.exception))
                self.assertEqual(stick.main([str(folder), "--no-package", "--face", "--large"]), 0)
            said = out.getvalue()
            self.assertIn("face.txt: the program's face is asked for", said)
            self.assertIn("large.txt: the face may offer the large view", said)
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                self.assertEqual(stick.main([str(folder), "--no-package", "--face"]), 0)
            self.assertIn("large: not asked for (a large.txt on the stick is removed)", out.getvalue())
            self.assertEqual(list(folder.rglob("*")), [])                          # without --write nothing is written
        finally:
            shutil.rmtree(folder, ignore_errors=True)


class StickAsksForChanges(unittest.TestCase):
    """The stick's word for changing memory, RIDGE\\write.txt, and the lines it is a yes to, go together."""

    CHANGE = "change DiPO.exe find 748,480,134,86,8,60 places 1-4 put 748,480,135,87,8,60"

    def run_stick(self, *flags: str):
        import contextlib
        import io
        import stick
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = stick.main([str(self.folder), "--no-package", *flags])
        return code, out.getvalue()

    def setUp(self):
        self.folder = Path(tempfile.mkdtemp(prefix="ridge-stickchange-"))
        self.addCleanup(shutil.rmtree, self.folder, ignore_errors=True)
        self.plans = Path(tempfile.mkdtemp(prefix="ridge-stickplans-"))
        self.addCleanup(shutil.rmtree, self.plans, ignore_errors=True)
        self.plain = self.plans / "plain.txt"
        self.plain.write_text("report\r\nown DiPO.exe\r\n")
        self.changing = self.plans / "plan.txt"
        self.changing.write_text("report\r\n" + self.CHANGE + "\r\n")
        self.back = self.plans / "hold.txt"
        self.back.write_text("own DiPO.exe\r\n  restore\r\n")
        self.moving = self.plans / "moving.txt"
        self.moving.write_text("planes\r\nplane 4 from 748,480 to 748,848 top 64\r\n")
        self.reading = self.plans / "reading.txt"
        self.reading.write_text("planes\r\nknow NEventWatcher.exe\r\npause 5\r\n")

    def test_a_line_that_moves_a_plane_counts_as_a_change_and_one_that_reads_the_planes_does_not(self):
        with self.assertRaises(SystemExit) as stop:
            self.run_stick("--hold", str(self.moving))
        self.assertIn("do nothing without the stick's word", str(stop.exception))
        self.assertIn("moving.txt: plane 4 from 748,480 to 748,848 top 64", str(stop.exception))
        self.assertNotIn("moving.txt: planes", str(stop.exception))
        code, said = self.run_stick("--hold", str(self.reading))               # reading, looking through and pausing change nothing
        self.assertEqual(code, 0)
        self.assertIn("changes: not asked for", said)
        with self.assertRaises(SystemExit) as stop:
            self.run_stick("--hold", str(self.reading), "--changes")
        self.assertIn("none of the plans given has a line that changes anything", str(stop.exception))

    def test_lines_that_change_memory_are_refused_without_the_word_and_named(self):
        for flags in (["--plan", str(self.changing)], ["--plan", str(self.plain), "--hold", str(self.back)]):
            with self.assertRaises(SystemExit) as stop:
                self.run_stick(*flags)
            self.assertIn("do nothing without the stick's word", str(stop.exception))
            self.assertIn("Say --changes when the owner has said yes to exactly these lines", str(stop.exception))
        self.assertIn("plan.txt: " + self.CHANGE, str(stop.exception) + self.message(["--plan", str(self.changing)]))

    def message(self, flags: list[str]) -> str:
        try:
            self.run_stick(*flags)
        except SystemExit as stop:
            return str(stop)
        return ""

    def test_the_word_without_a_line_that_changes_anything_is_refused(self):
        for flags in (["--changes"], ["--changes", "--plan", str(self.plain)]):
            with self.assertRaises(SystemExit) as stop:
                self.run_stick(*flags)
            self.assertIn("none of the plans given has a line that changes anything", str(stop.exception))

    def test_the_plans_of_later_pieces_of_work_go_with_the_word_for_work_done_anew_and_their_changing_lines_are_named(self):
        # From version 0.8.3: --later-plan and --later-hold. They need --anew; a line of theirs that changes something is
        # held to the stick's word like any other, and is printed with the file it stands in.
        later = self.plans / "later-hold.txt"
        later.write_text("keep 7\r\nstick 600\r\nkeep off\r\nrestore\r\n")
        with self.assertRaises(SystemExit) as stop:
            self.run_stick("--plan", str(self.plain), "--later-hold", str(later), "--changes")
        self.assertIn("they need --anew", str(stop.exception))
        with self.assertRaises(SystemExit) as stop:
            self.run_stick("--plan", str(self.plain), "--later-hold", str(later), "--anew", "--tries", "40")
        self.assertIn("do nothing without the stick's word", str(stop.exception))
        self.assertIn("later-hold.txt: keep 7", str(stop.exception))
        self.assertNotIn("later-hold.txt: keep off", str(stop.exception))
        code, said = self.run_stick("--plan", str(self.plain), "--later-plan", str(self.plain), "--later-hold", str(later), "--anew", "--tries", "40",
                                    "--changes")
        self.assertEqual(code, 0)
        self.assertIn("  later-hold.txt: keep 7", said)
        self.assertIn("  later-hold.txt: restore", said)
        self.assertIn("later-hold.txt from", said)
        self.assertIn("later-plan.txt from", said)
        self.assertIn("WORK THAT IS DONE MAY BE DONE ANEW at every start that finds this stick, 40 pieces of work in all", said)
        self.assertEqual(list(self.folder.rglob("*")), [])

    def test_the_line_that_begins_the_second_keeper_is_one_that_changes_something_and_the_one_that_ends_it_is_not(self):
        # From version 0.9: "second N" places instructions of our own in the car's phone program (src/second.c). It is held to the
        # stick's word like "keep N", and printed among the lines the word is a yes to; "second off" is the way back.
        hold = self.plans / "hold.txt"
        hold.write_text("keep 7\r\nsecond 5\r\naway 600\r\nstick 600\r\nsecond off\r\nkeep off\r\nrestore\r\n")
        with self.assertRaises(SystemExit) as stop:
            self.run_stick("--plan", str(self.plain), "--hold", str(hold))
        self.assertIn("hold.txt: second 5", str(stop.exception))
        self.assertNotIn("hold.txt: second off", str(stop.exception))
        code, said = self.run_stick("--plan", str(self.plain), "--hold", str(hold), "--changes")
        self.assertEqual(code, 0)
        for line in ("  hold.txt: keep 7", "  hold.txt: second 5", "  hold.txt: restore"):
            self.assertIn(line, said)
        self.assertNotIn("  hold.txt: second off", said)

    def test_the_word_for_work_done_anew_takes_up_to_ninety_nine_pieces_of_work_and_the_stick_without_it_nine(self):
        code, said = self.run_stick("--plan", str(self.plain), "--anew", "--tries", "99")
        self.assertEqual(code, 0)
        for flags, why in ((["--anew", "--tries", "100"], "2 to 99"), (["--anew"], "2 to 99"), (["--anew", "--tries", "1"], "2 to 99"),
                           (["--tries", "10"], "from 1 to 9")):
            with self.assertRaises(SystemExit) as stop:
                self.run_stick("--plan", str(self.plain), *flags)
            self.assertIn(why, str(stop.exception), flags)

    def test_a_plan_that_is_empty_too_long_or_not_plain_text_is_refused(self):
        # The program uses a plan whole or not at all, and a later plan for the session that it cannot use makes it fall back
        # on the heavier one at every later piece of work (the tenth reading, 10-N13): the tool refuses such a file.
        empty, long, wide, odd = (self.plans / name for name in ("empty.txt", "long.txt", "wide.txt", "odd.txt"))
        empty.write_text("\r\n  \r\n")
        long.write_text("report\r\n" * 600)
        wide.write_text("file \\" + "x" * 400 + "\r\n")
        odd.write_bytes("report\r\n".encode("utf-16"))
        for flag in ("--plan", "--hold"):
            for file, why in ((empty, "is empty"), (long, "4,095 bytes at most"), (wide, "more than 398 characters"), (odd, "not plain text")):
                with self.assertRaises(SystemExit) as stop:
                    self.run_stick(flag, str(file))
                self.assertIn(why, str(stop.exception), (flag, file.name))
        with self.assertRaises(SystemExit) as stop:
            self.run_stick("--plan", str(self.plain), "--later-hold", str(empty), "--anew", "--tries", "5")
        self.assertIn("is empty", str(stop.exception))

    def test_with_the_word_every_such_line_is_printed_and_nothing_is_written_without_write(self):
        code, said = self.run_stick("--plan", str(self.changing), "--hold", str(self.back), "--changes")
        self.assertEqual(code, 0)
        self.assertIn("write.txt: these lines CHANGE THE MEMORY of a program in the car OR MOVE A PLANE OF ITS DISPLAY, or put it back:", said)
        self.assertIn("  plan.txt: " + self.CHANGE, said)
        self.assertIn("  hold.txt: restore", said)
        self.assertEqual(list(self.folder.rglob("*")), [])
        code, said = self.run_stick("--plan", str(self.plain))
        self.assertIn("changes: not asked for (a write.txt on the stick is removed)", said)

    def test_a_stick_that_changes_something_allows_one_piece_of_work_unless_told_otherwise(self):
        # Work that ended as stopped is done again at the next touch if the stick allows it, and with it every
        # line that changes something: that is how the change of T-0012 was asked for a second time.
        code, said = self.run_stick("--plan", str(self.changing), "--hold", str(self.back), "--changes")
        self.assertIn("pieces of work allowed with this stick: 1 ", said)
        code, said = self.run_stick("--plan", str(self.changing), "--hold", str(self.back), "--changes", "--tries", "2")
        self.assertIn("pieces of work allowed with this stick: 2 ", said)
        code, said = self.run_stick("--plan", str(self.plain))
        self.assertIn("pieces of work allowed with this stick: 2 ", said)


class StickHoldsOnePackage(unittest.TestCase):
    def test_another_package_on_the_stick_is_named_and_stops_the_script(self):
        import contextlib
        import io
        import stick
        folder = Path(tempfile.mkdtemp(prefix="ridge-stickpkg-"))
        try:
            (folder / "sub").mkdir()
            (folder / "RIDGE" / "out" / "x" / "files").mkdir(parents=True)
            (folder / "ihu-mount-test.wav").write_bytes(b"RIFF....WAVE")
            (folder / "RIDGE" / "out" / "x" / "files" / "copied.vbf").write_bytes(b"vbf_version = 2.5;")   # what Ridge brought back
            header = b'vbf_version = 2.5;\r\nheader {\r\n    sw_part_number = "31667039";\r\n    sw_version = "RA";\r\n}'
            built = folder / "built.vbf"
            built.write_bytes(header)
            ours = stick.places(built)
            self.assertEqual(ours, [Path("31667039RA.vbf"), Path("Sensus Update SPA (Sensus Update SPA (Gracenote))") / "31667039RA.vbf"])
            built.unlink()
            self.assertEqual(stick.other_packages(folder, ours), [])
            for place in ours:                                       # our own package, in both of its places, is not "another"
                (folder / place).parent.mkdir(exist_ok=True)
                (folder / place).write_bytes(header)
            self.assertEqual(stick.other_packages(folder, ours), [])
            self.assertEqual(len(stick.other_packages(folder, [])), 2)       # with --no-package even ours must not be there
            (folder / "sub" / "31667039AA.VBF").write_bytes(b"vbf_version = 2.5;\r\nheader {")
            (folder / "renamed.bin").write_bytes(b"vbf_version = 2.5;")
            (folder / ours[1].parent / "31667039AA.vbf").write_bytes(b"vbf_version = 2.5;")   # Volvo's own, beside ours
            self.assertEqual(sorted(stick.other_packages(folder, ours)),
                             sorted([str(ours[1].parent / "31667039AA.vbf"), "renamed.bin", str(Path("sub") / "31667039AA.VBF")]))
            with contextlib.redirect_stdout(io.StringIO()), self.assertRaises(SystemExit) as stop:
                stick.main([str(folder), "--no-package"])
            self.assertIn("other package files", str(stop.exception))
            self.assertIn("31667039AA.VBF", str(stop.exception))
        finally:
            shutil.rmtree(folder, ignore_errors=True)


class Preparation(unittest.TestCase):
    """Reading Volvo's download and choosing how our package is labelled."""

    HEADER = (b'vbf_version = 2.5;\r\nheader {\r\n sw_part_number = "31667039";\r\n sw_version = "AA";\r\n'
              b' sw_part_type = DATA;\r\n ecu_address = 0x1201;\r\n data_format_identifier = 0x00;\r\n}')

    def setUp(self):
        import prepare
        self.prepare = prepare
        self.folder = Path(tempfile.mkdtemp(prefix="ridge-prepare-"))

    def tearDown(self):
        shutil.rmtree(self.folder, ignore_errors=True)

    def test_header_fields(self):
        fields = self.prepare.header_of(self.HEADER + bytes(100))
        self.assertEqual((fields["sw_part_number"], fields["sw_version"], fields["sw_part_type"], fields["ecu_address"]),
                         ("31667039", "AA", "DATA", "0x1201"))
        self.assertIsNone(self.prepare.header_of(b"PK\x03\x04 not a package"))
        self.assertIsNone(self.prepare.header_of(b""))

    def test_package_files_are_found_in_folders_and_zip_files(self):
        import zipfile
        (self.folder / "sub").mkdir()
        (self.folder / "sub" / "a.vbf").write_bytes(self.HEADER)
        (self.folder / "note.txt").write_text("nothing")
        with zipfile.ZipFile(self.folder / "b.zip", "w") as archive:
            archive.writestr("x/b.vbf", self.HEADER.replace(b"31667039", b"30000001"))
        found = self.prepare.package_files(self.folder)
        self.assertEqual(sorted(f["sw_part_number"] for _, _, f in found), ["30000001", "31667039"])
        self.assertEqual(len(self.prepare.package_files(self.folder / "sub" / "a.vbf")), 1)

    def test_the_gracenote_package_is_found_by_what_it_installs(self):
        sys.path.insert(0, str(HERE.parents[1] / "tools" / "ihupack" / "tests"))
        import packed
        gracenote = packed.package([("Version.txt", b"VERSION_INFO"), ("gn_one.gdb", os.urandom(500))], part_number="31667039")
        (self.folder / "Sensus Update").mkdir()
        (self.folder / "Sensus Update" / "31667039AA.vbf").write_bytes(gracenote)
        # A package for the same unit that installs something else, and one of the right kind for another unit.
        (self.folder / "other.vbf").write_bytes(packed.package([("a.bin", b"a" * 40)], part_number="30000001", sw_type=0x41))
        (self.folder / "elsewhere.vbf").write_bytes(packed.package([("b.gdb", b"b" * 40)], part_number="30000002", ecu=0x1601))
        (self.folder / "readme.txt").write_text("not a package")
        found = self.prepare.gracenote_packages(self.folder)
        self.assertEqual([(r.part_number, r.version, r.part_type, r.errors) for r in found], [("31667039", "AA", "EXE", [])])
        self.assertEqual(found[0].files[0].resolved, "\\HDD4\\CDDB\\LocalDB")
        # A download that is not whole is found and said to be damaged.
        damaged = bytearray(gracenote)
        damaged[-40] ^= 1
        (self.folder / "Sensus Update" / "31667039AA.vbf").write_bytes(damaged)
        self.assertTrue(self.prepare.gracenote_packages(self.folder)[0].errors)

    def test_our_versions_come_from_our_own_series_and_are_never_reused(self):
        import json
        import package
        ledger = self.folder / "ledger.json"
        before = package.LEDGER
        try:
            package.LEDGER = ledger
            ledger.write_text(json.dumps({"parts": {"31667039": [{"version": "AA", "sha256": "", "note": "Volvo's"}]}}))
            self.assertEqual(self.prepare.ridge_version("31667039"), "RA")
            ledger.write_text(json.dumps({"parts": {"31667039": [{"version": v, "sha256": "", "note": ""} for v in ("AA", "RA", "RB")]}}))
            self.assertEqual(self.prepare.ridge_version("31667039"), "RC")
            self.assertEqual(self.prepare.ridge_version("32218469"), "RA")
            # From version 1.0 the series goes on past RZ, where it ended until then (RY was the package of version 0.10.0).
            held = lambda *versions: ledger.write_text(json.dumps({"parts": {"31667039": [{"version": v, "sha256": "", "note": ""} for v in versions]}}))
            held("AA", *("R" + letter for letter in "ABCDEFGHIJKLMNOPQRSTUVWXY"))
            self.assertEqual(package.next_version("31667039"), "RZ")
            held("AA", *("R" + letter for letter in "ABCDEFGHIJKLMNOPQRSTUVWXYZ"))
            self.assertEqual(package.next_version("31667039"), "SA")
            self.assertEqual(self.prepare.ridge_version("31667039"), "SA")
            # Letters of somebody's own choosing that are no part of the series change nothing, and the series never goes back
            # to letters it has passed over: the next is the one after the latest of the series that the ledger holds.
            held("AA", "QA", "QB", "RA", "SC")
            self.assertEqual(package.next_version("31667039"), "SD")
            self.assertEqual((package.SERIES[0], package.SERIES[25], package.SERIES[26], package.SERIES[-1], len(package.SERIES)), ("RA", "RZ", "SA", "ZZ", 234))
            self.assertEqual(package.SERIES, sorted(package.SERIES))                 # always later, as the unit's own letters go
            held("ZZ")
            with self.assertRaises(SystemExit):
                package.next_version("31667039")
        finally:
            package.LEDGER = before


class HowLongASessionMayLast(unittest.TestCase):
    """The numbers that let a phone session last a drive (version 0.8.2). No test runs for the hours it takes to meet them,
    so they are held to each other here, by the text of the sources: the wait for the session's end, the longest time of the
    part of the work that lasts through a session, and where each is used."""

    @staticmethod
    def source(name: str) -> str:
        return (HERE.parent / "src" / name).read_text(encoding="utf-8")

    def number(self, text: str, name: str) -> int:
        found = re.search(rf"^#define {name} +([0-9u()* ]+?) *(?:/\*.*)?$", text, re.M)
        self.assertIsNotNone(found, name)
        value = 1
        for part in re.sub(r"[()u ]", "", found.group(1)).split("*"):
            value *= int(part)
        return value

    def test_the_part_for_a_session_outlasts_the_waits_of_its_plan(self):
        copy, app = self.source("copy.c"), self.source("app.c")
        wait, session = self.number(copy, "WAIT_LONGEST"), self.number(copy, "SESSION_LONGEST")
        work, hold = self.number(app, "LONGEST_MS"), self.number(app, "HOLD_LONGEST_MS")
        self.assertEqual((wait, session), (3600, 12 * 3600))          # an hour for any other wait, twelve for the session's end
        self.assertEqual(work, 90 * 60 * 1000)                        # other work: an hour and a half, as before
        # The wait for a phone, the wait for the cable to come out, and half an hour at least for the plan's other lines: the
        # plan itself comes to its way back before anything is asked to stop.
        self.assertGreaterEqual(hold, (wait + session) * 1000 + 30 * 60 * 1000)
        self.assertLess(hold, 2 ** 31)                                # milliseconds in 32 bits, with room

    def test_each_longest_time_is_used_where_it_belongs_and_nowhere_else(self):
        copy, app = self.source("copy.c"), self.source("app.c")
        # Only the line that waits for the session's end may wait the twelve hours: "away" and "wait" keep the hour.
        self.assertEqual(copy.count("SESSION_LONGEST"), 3 + copy.count("copy.c, SESSION_LONGEST"))
        self.assertEqual(copy.count("if (seconds > (back ? SESSION_LONGEST : WAIT_LONGEST)) seconds = back ? SESSION_LONGEST : WAIT_LONGEST;"), 1)
        self.assertEqual(copy.count("if (seconds > WAIT_LONGEST) seconds = WAIT_LONGEST;"), 1)
        # Only the part for a session has the long time; the work for the stick and the bringing out keep theirs.
        self.assertEqual(app.count("stay_with_the_work(began, option.hold_longest_ms ? option.hold_longest_ms : HOLD_LONGEST_MS)"), 1)
        self.assertEqual(app.count("option.longest_ms ? option.longest_ms : LONGEST_MS)"), 2)
        # From version 0.10 a fourth caller: the work of a program with no stick, which has no longest time in a car at all
        # (it lasts for as long as the unit is up); only the tests give it one.
        self.assertEqual(app.count("stay_with_the_work(began, option.home_longest_ms ? option.home_longest_ms : 0xFFFFFFFFu)"), 1)
        self.assertEqual(len(re.findall(r"stay_with_the_work\(", app)), 5)       # the function and its four callers


if __name__ == "__main__":
    unittest.main()
