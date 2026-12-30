# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Read the machine code of a program or library copied from the unit. Reads only; writes nothing.

    python -m ridgedis FILE info                    what kind of copy it is, its parts, and what was found in it
    python -m ridgedis FILE exports [PART ...]      exported names and their addresses
    python -m ridgedis FILE imports [PART ...]      imported names and the addresses of their slots (needs a header)
    python -m ridgedis FILE strings [PART ...]      readable texts and their addresses (PART: any case)
    python -m ridgedis FILE func WHERE [MORE]       the function at WHERE (an address in hex, or part of an exported name)
    python -m ridgedis FILE at ADDRESS COUNT [arm|thumb]   COUNT instructions from ADDRESS, whatever the function table says
    python -m ridgedis FILE words ADDRESS COUNT     COUNT 32-bit words from ADDRESS, each explained if it can be
    python -m ridgedis FILE refs WHAT [...]         where an address is used: WHAT is an address in hex, or part of an
                                                    import, an export or a text
    python -m ridgedis FILE callers WHAT [...]      who calls a function: an address in hex, or part of an export or an import

FILE is a program file, or a copy of memory named NAME-PROGRAM-at-ADDRESS-for-SIZE.bin. For a copy of
memory, the other copies in the same folder and the report of the run give names to addresses outside it.
The unit's programs are of the machine kind 0x1C2: ARM code that may call Thumb code and back.
"""
from __future__ import annotations

import struct
import sys

from .image import Image, NotAProgram, World


def _arm_literal_loads(words, index_of_literal: int, first: int):
    """Indexes of ARM instructions that load the word at index_of_literal relative to the program counter."""
    found = []
    for j in range(max(first, index_of_literal - 1026), index_of_literal + 1026):
        if not 0 <= j < len(words):
            continue
        w = words[j]
        if w & 0x0F7F0000 != 0x051F0000:              # ldr rX, [pc, #+/-imm12]
            continue
        offset = w & 0xFFF
        if not w & 0x00800000:
            offset = -offset
        if j * 4 + 8 + offset == index_of_literal * 4:
            found.append(j)
    return found


def _thumb_literal_loads(data: bytes, place: int, literal: int, start: int, end: int):
    """Places of Thumb instructions in data[start:end] that load the word at `literal` (a place in the data)."""
    found = []
    lo = max(start, literal - 4100) & ~1
    for at in range(lo, min(end - 1, literal), 2):
        h = data[at] | data[at + 1] << 8
        if h & 0xF800 == 0x4800:                       # ldr rX, [pc, #imm8*4]
            if ((at + 4) & ~3) + (h & 0xFF) * 4 == literal:
                found.append(at)
        elif h & 0xFF7F == 0xF85F and at + 3 < end:    # ldr.w rX, [pc, #+/-imm12]
            h2 = data[at + 2] | data[at + 3] << 8
            offset = h2 & 0xFFF
            if not h & 0x0080:
                offset = -offset
            if ((at + 4) & ~3) + offset == literal:
                found.append(at)
    return found


def places_that_form(image: Image, wanted: set[int]):
    """Where the code of an image makes one of these numbers: {number: [address of the instruction or word]}.

    Three ways are looked for: a word that holds the number (and then the instructions that load
    that word), and a pair of instructions that puts the two halves of the number in a register,
    in either instruction set.
    """
    hits: dict[int, list[int]] = {}
    data = image.data
    for name, va, vsize, raw, rsize, flags in image.sections:
        count = rsize // 4
        if not count:
            continue
        words = struct.unpack_from("<%dI" % count, data, raw)
        code = bool(flags & 0x20000000)
        for i, w in enumerate(words):
            if w in wanted or (w & ~1) in wanted:
                value = w if w in wanted else w & ~1
                address = image.base + va + 4 * i
                loaders = []
                if code:
                    loaders = [image.base + va + 4 * j for j in _arm_literal_loads(words, i, 0)]
                    loaders += [image.base + va + at - raw for at in _thumb_literal_loads(data, raw, raw + 4 * i, raw, raw + rsize)]
                hits.setdefault(value, []).extend(loaders if loaders else [address])
        if not code:
            continue
        for i, insn in enumerate(words):               # ARM: movw rX, #low ; movt rX, #high
            if insn & 0x0FF00000 != 0x03000000:
                continue
            register = (insn >> 12) & 15
            low = (insn >> 4) & 0xF000 | insn & 0xFFF
            for later in words[i + 1:i + 12]:
                if later & 0x0FF0F000 == 0x03400000 | register << 12:
                    value = ((later >> 4) & 0xF000 | later & 0xFFF) << 16 | low
                    if value in wanted:
                        hits.setdefault(value, []).append(image.base + va + 4 * i)
                    break
                if later & 0x0FF0F000 == 0x03000000 | register << 12:
                    break
        halves = struct.unpack_from("<%dH" % (rsize // 2), data, raw)
        for i in range(len(halves) - 3):               # Thumb: movw rX, #low ; movt rX, #high
            a, b = halves[i], halves[i + 1]
            if a & 0xFBF0 != 0xF240 or b & 0x8000:
                continue
            register = (b >> 8) & 15
            low = (a & 15) << 12 | (a >> 10 & 1) << 11 | (b >> 12 & 7) << 8 | b & 0xFF
            for k in range(i + 2, min(i + 16, len(halves) - 1)):
                c, d = halves[k], halves[k + 1]
                if c & 0xFBF0 == 0xF2C0 and not d & 0x8000 and (d >> 8) & 15 == register:
                    value = ((c & 15) << 12 | (c >> 10 & 1) << 11 | (d >> 12 & 7) << 8 | d & 0xFF) << 16 | low
                    if value in wanted:
                        hits.setdefault(value, []).append(image.base + va + 2 * i)
                    break
    return hits


def direct_calls(image: Image, targets: set[int]):
    """Branches with a fixed target, in either instruction set: {target: [(address, 'bl' or 'b')]}."""
    found: dict[int, list] = {}
    data = image.data
    for start, raw, rsize in image.code_parts():
        words = struct.unpack_from("<%dI" % (rsize // 4), data, raw)
        for i, insn in enumerate(words):
            if insn & 0x0E000000 != 0x0A000000:
                continue
            if insn >> 28 == 0xF:                      # blx to Thumb code
                offset = insn & 0xFFFFFF
                if offset & 0x800000:
                    offset -= 0x1000000
                target = (start + 4 * i + 8 + 4 * offset + ((insn >> 23) & 2)) & 0xFFFFFFFF
                kind = "blx"
            else:
                offset = insn & 0xFFFFFF
                if offset & 0x800000:
                    offset -= 0x1000000
                target = (start + 4 * i + 8 + 4 * offset) & 0xFFFFFFFF
                kind = "bl" if insn & 0x01000000 else "b"
            if target in targets:
                found.setdefault(target, []).append((start + 4 * i, kind))
        halves = struct.unpack_from("<%dH" % (rsize // 2), data, raw)
        for i in range(len(halves) - 1):
            a, b = halves[i], halves[i + 1]
            if a & 0xF800 != 0xF000 or b & 0xC000 != 0xC000:
                continue
            s = (a >> 10) & 1
            j1, j2 = (b >> 13) & 1, (b >> 11) & 1
            i1, i2 = 1 - (j1 ^ s), 1 - (j2 ^ s)
            offset = s << 24 | i1 << 23 | i2 << 22 | (a & 0x3FF) << 12 | (b & 0x7FF) << 1
            if s:
                offset -= 1 << 25
            at = start + 2 * i
            target = (at + 4 + offset) & 0xFFFFFFFF
            if not b & 0x1000:                         # blx: to ARM code, from a place rounded down to four
                target = ((at + 4) & ~3) + offset & 0xFFFFFFFC
            if target in targets:
                found.setdefault(target, []).append((at, "bl" if b & 0x1000 else "blx"))
    return found


def _whereabouts(image: Image, address: int) -> str:
    f = image.function_at(address)
    if f:
        return "in function %08x (%s, %d bytes) %s" % (f[0], f[2], f[1], image.exports.get(f[0], ""))
    before = image.function_before(address)
    if before and address - (before[0] + before[1]) < 256:
        return "at %08x, right after function %08x (its constants)" % (address, before[0])
    return "at %08x, in no function of the table" % address


def find_functions(image: Image, where: str):
    try:
        address = int(where, 16)
    except ValueError:
        found = []
        for at, name in sorted(image.exports.items()):
            if where in name:
                f = image.function_at(at)
                found.append((f if f else (at, 64, "thumb" if at in image.thumb_exports else "arm"), name))
        return found
    f = image.function_at(address & ~1)
    return [(f if f else (address & ~1, 96, "thumb" if address & 1 else "arm"), None)]


def main(argv: list[str] | None = None, out=print) -> int:
    argv = sys.argv[1:] if argv is None else argv
    if len(argv) < 2:
        out(__doc__)
        return 2
    try:
        image = Image(argv[0])
    except NotAProgram as problem:
        out(str(problem))
        return 1
    world = World(image)
    what = argv[1]
    if what == "info":
        out("%s: %s, %d bytes, at %08x" % (image.name, image.kind, len(image.data), image.base))
        if image.header:
            out("machine %04x, entry %08x" % (image.machine, image.base + image.entry))
        for name, va, vsize, raw, rsize, flags in image.sections:
            out("  %-8s at %08x  size %7x  in the copy %7x  flags %08x" % (name, image.base + va, vsize, rsize, flags))
        modes: dict[str, int] = {}
        for start, length, mode in image.functions:
            modes[mode] = modes.get(mode, 0) + 1
        out("functions: %d %s, from %s" % (len(image.functions), modes, image.functions_from or "nothing"))
        exports = image.exports
        out("exports: %d, from %s; imports named by the header: %d" % (len(exports), image.exports_from, len(image.imports)))
        if image.memory:
            nothing, pages = image.empty_pages()
            out("pages of nothing but zeros (most often: not readable on the unit): %d of %d" % (nothing, pages))
            copied = sum(1 for m in world.modules if m[3] is not None)
            out("beside it: %d other copies of memory, and %d libraries known by name only" % (copied, len(world.modules) - copied))
    elif what == "exports":
        parts = argv[2:]
        image.exports
        for name, address in sorted(image.export_names.items(), key=lambda item: (item[1], item[0])):
            if not parts or any(p in name for p in parts):
                out("%08x  %s" % (address, name))
    elif what == "imports":
        parts = argv[2:]
        for address, (library, name) in sorted(image.imports.items()):
            if not parts or any(p in name or p.lower() in library.lower() for p in parts):
                out("%08x  %s!%s" % (address, library, name))
    elif what == "strings":
        parts = [p.lower() for p in argv[2:]]
        for address, kind, text in image.texts():
            if not parts or any(p in text.lower() for p in parts):
                out("%08x %s %s" % (address, kind, text[:300]))
    elif what == "func":
        from .listing import listing
        found = find_functions(image, argv[2])
        extra = int(argv[3], 0) if len(argv) > 3 else 0
        if not found:
            out("nothing by that name or address")
            return 1
        for (start, length, mode), name in found[:12]:
            out("%08x  %s  %d bytes  %s" % (start, mode, length, name or image.exports.get(start, "")))
            listing(image, world, start, length + extra, mode, out)
            out("")
        if len(found) > 12:
            out("(%d more by that name)" % (len(found) - 12))
    elif what == "at":
        from .listing import listing
        address = int(argv[2], 16)
        count = int(argv[3])
        mode = argv[4] if len(argv) > 4 else "arm"
        listing(image, world, address, count * (4 if mode == "arm" else 2), mode, out)
    elif what == "words":
        from .listing import explain
        address = int(argv[2], 16)
        for i in range(int(argv[3])):
            value = image.word(address + 4 * i)
            if value is None:
                break
            note = explain(image, world, value)
            out("  %08x  %08x%s" % (address + 4 * i, value, "   ; " + note if note else ""))
    elif what == "refs":
        wanted: dict[int, str] = {}
        for part in argv[2:]:
            try:
                wanted.setdefault(int(part, 16), "address %s" % part)
                continue
            except ValueError:
                pass
            for address, (library, name) in image.imports.items():
                if part in name:
                    wanted[address] = "slot of %s!%s" % (library, name)
            for address, name in image.exports.items():
                if part in name:
                    wanted[address] = "export " + name
            for address, kind, text in image.texts(4):
                at = text.find(part)
                if at >= 0:
                    wanted.setdefault(address, ('"%s"' if kind == "a" else 'L"%s"') % text[:90])
        if not wanted:
            out("nothing by that name")
            return 1
        hits = places_that_form(image, set(wanted))
        for value, label in sorted(wanted.items(), key=lambda item: item[1]):
            where = hits.get(value, [])
            out("%08x  %s: %d places" % (value, label[:110], len(where)))
            seen = set()
            for address in where[:80]:
                line = _whereabouts(image, address)
                if line not in seen:
                    seen.add(line)
                    out("      " + line)
    elif what == "callers":
        from .listing import jump_through
        targets: dict[int, str] = {}
        for part in argv[2:]:
            try:
                targets[int(part, 16)] = "function %s" % part
                continue
            except ValueError:
                pass
            for address, name in image.exports.items():
                if part in name:
                    targets[address] = "export " + name
        # A call to an import goes through a few instructions that jump through its slot: find those first.
        slots = {address: name for address, (library, name) in image.imports.items() if any(p in name for p in argv[2:])}
        if slots:
            for value, places in places_that_form(image, set(slots)).items():
                for place in places:
                    for back in (0, 4, 8):
                        through = jump_through(image, world, place - back)
                        if through:
                            targets[place - back] = through
                            break
        if not targets:
            out("nothing by that name")
            return 1
        found = direct_calls(image, set(targets))
        for target, label in sorted(targets.items(), key=lambda item: item[1]):
            where = found.get(target, [])
            out("%08x  %s: called from %d places" % (target, label[:120], len(where)))
            for address, kind in where[:80]:
                out("      %s at %08x  %s" % (kind, address, _whereabouts(image, address)))
    else:
        out(__doc__)
        return 2
    return 0
