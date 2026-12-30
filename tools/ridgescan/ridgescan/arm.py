# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Find the numbers a piece of ARM machine code works with.

This is not a disassembler. It recognises the handful of instruction forms
that put a constant into a register or use one as an operand, in both
instruction sets the processor has (ARM, four bytes each; Thumb-2, two or four
bytes), and it reads the 32-bit words a "load from the literal pool"
instruction points at. That is enough to answer the question this project
asks of a program: where does it use 480, or 748, or 460,800?

Every decoder has an encoder beside it. The encoders are used by the tests,
which build known instructions and check that the decoders read them back.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass

MASK = 0xFFFFFFFF
#: Data-processing operations that take an immediate, by opcode number.
A32_NAMES = {0: "and", 1: "eor", 2: "sub", 3: "rsb", 4: "add", 10: "cmp", 11: "cmn", 12: "orr", 13: "mov", 14: "bic", 15: "mvn"}
T32_NAMES = {0: "and", 1: "bic", 2: "orr", 3: "orn", 4: "eor", 8: "add", 13: "sub", 14: "rsb"}


def ror(value: int, bits: int) -> int:
    bits %= 32
    return ((value >> bits) | (value << (32 - bits))) & MASK


@dataclass(frozen=True)
class Use:
    """One place where a constant is used."""
    offset: int        # in the scanned data
    mode: str          # "arm", "thumb", "word", "pair" or "text"
    what: str          # the operation, such as "mov" or "ldr"
    register: int | None
    value: int
    size: int          # bytes taken by the instruction or datum

    def __str__(self) -> str:
        where = f"r{self.register}" if self.register is not None else "-"
        return f"{self.offset:#010x} {self.mode:5} {self.what:5} {where:3} {self.value:#x} ({self.value})"


# ---- ARM (A32) ----

def a32_immediate(value: int) -> int | None:
    """The 12-bit rotate-and-value field that encodes value, or None if it has none."""
    for rotation in range(16):
        spun = ror(value, 32 - 2 * rotation)     # undo a rotation to the right
        if spun < 256:
            return (rotation << 8) | spun
    return None


def a32_encode(name: str, rd: int, value: int, rn: int = 0, cond: int = 0xE) -> int:
    """An ARM instruction word. name is one of A32_NAMES, or "movw"."""
    if name == "movw":
        return (cond << 28) | 0x03000000 | ((value >> 12) << 16) | (rd << 12) | (value & 0xFFF)
    field = a32_immediate(value)
    if field is None:
        raise ValueError(f"{value:#x} cannot be written as an ARM immediate")
    opcode = next(k for k, v in A32_NAMES.items() if v == name)
    flags = 1 if name in ("cmp", "cmn") else 0
    return (cond << 28) | (1 << 25) | (opcode << 21) | (flags << 20) | (rn << 16) | (rd << 12) | field


def a32_decode(word: int) -> tuple[str, int, int] | None:
    """(operation, register, value) when word is an ARM instruction that uses a constant."""
    if word >> 28 == 0xF:
        return None
    kind = (word >> 20) & 0xFF
    rd = (word >> 12) & 0xF
    if kind == 0x30:
        return "movw", rd, ((word >> 4) & 0xF000) | (word & 0xFFF)
    if kind == 0x34:
        return "movt", rd, (((word >> 4) & 0xF000) | (word & 0xFFF)) << 16
    if (word >> 25) & 7 != 1:
        return None
    opcode = (word >> 21) & 0xF
    sets_flags = (word >> 20) & 1
    if opcode in (8, 9) or (opcode in (10, 11) and not sets_flags) or opcode not in A32_NAMES:
        return None
    value = ror(word & 0xFF, 2 * ((word >> 8) & 0xF))
    register = (word >> 16) & 0xF if opcode in (10, 11) else rd
    return A32_NAMES[opcode], register, value


def a32_literal(word: int, offset: int) -> tuple[int, int] | None:
    """(register, address of the literal) for "ldr rX, [pc, #n]" at offset."""
    if word & 0x0F7F0000 != 0x051F0000 or word >> 28 == 0xF:
        return None
    distance = word & 0xFFF
    if not word & 0x00800000:
        distance = -distance
    return (word >> 12) & 0xF, offset + 8 + distance


# ---- Thumb-2 (T32) ----

def t32_expand(field: int) -> int:
    """The constant a 12-bit Thumb "modified immediate" stands for."""
    if field >> 10 == 0:
        byte = field & 0xFF
        return (byte, byte | byte << 16, byte << 8 | byte << 24, byte | byte << 8 | byte << 16 | byte << 24)[(field >> 8) & 3]
    return ror(0x80 | (field & 0x7F), field >> 7)


def t32_compress(value: int) -> int | None:
    for field in range(4096):
        if (field >> 10 or (field >> 8) & 3 == 0 or field & 0xFF) and t32_expand(field) == value:
            return field
    return None


def t32_encode(name: str, rd: int, value: int, rn: int = 0xF) -> tuple[int, int]:
    """The two halves of a 32-bit Thumb instruction. name is "movw", "mov", or one of T32_NAMES."""
    if name == "movw":
        return (0xF240 | ((value >> 11) & 1) << 10 | (value >> 12),
                ((value >> 8) & 7) << 12 | rd << 8 | (value & 0xFF))
    field = t32_compress(value)
    if field is None:
        raise ValueError(f"{value:#x} cannot be written as a Thumb immediate")
    if name == "mov":
        opcode, rn = 2, 0xF        # orr with no first operand
    else:
        opcode = next(k for k, v in T32_NAMES.items() if v == name)
    return (0xF000 | (field >> 11) << 10 | opcode << 5 | rn, ((field >> 8) & 7) << 12 | rd << 8 | (field & 0xFF))


def t32_decode(first: int, second: int) -> tuple[str, int, int] | None:
    """(operation, register, value) when the two halves are a Thumb-2 instruction that uses a constant."""
    if first & 0xF800 != 0xF000 or second & 0x8000:
        return None
    rd = (second >> 8) & 0xF
    i = (first >> 10) & 1
    if first & 0xFBF0 == 0xF240:
        return "movw", rd, (first & 0xF) << 12 | i << 11 | ((second >> 12) & 7) << 8 | (second & 0xFF)
    if first & 0xFBF0 == 0xF2C0:
        return "movt", rd, ((first & 0xF) << 12 | i << 11 | ((second >> 12) & 7) << 8 | (second & 0xFF)) << 16
    if first & 0x0200:
        return None
    opcode = (first >> 5) & 0xF
    rn = first & 0xF
    value = t32_expand(i << 11 | ((second >> 12) & 7) << 8 | (second & 0xFF))
    if opcode == 2 and rn == 0xF:
        return "mov", rd, value
    if opcode == 3 and rn == 0xF:
        return "mvn", rd, value
    if opcode == 13 and rd == 0xF and first & 0x10:
        return "cmp", rn, value
    if opcode in T32_NAMES and rd != 0xF and rn != 0xF:
        return T32_NAMES[opcode], rd, value
    return None


def t16_decode(half: int) -> tuple[str, int, int] | None:
    """16-bit Thumb forms: movs, cmp, adds and subs with an 8-bit constant."""
    if half >> 13 != 1:
        return None
    return ("mov", "cmp", "add", "sub")[(half >> 11) & 3], (half >> 8) & 7, half & 0xFF


# ---- scanning ----

def scan(data: bytes, wanted: set[int], arm: bool = True, thumb: bool = True, words: bool = True) -> list[Use]:
    """Every use of one of the wanted constants in data.

    The data is tried as ARM code at every four bytes, as Thumb code at every
    two, and as plain 32-bit words at every four. Code and data are not told
    apart, so some hits are chance. A caller looks for hits that sit together.
    """
    found: list[Use] = []
    size = len(data)
    if arm or words:
        for offset in range(0, size - 3, 4):
            word = struct.unpack_from("<I", data, offset)[0]
            if words and word in wanted and word > 0xFFFF:
                found.append(Use(offset, "word", "data", None, word, 4))
            if not arm:
                continue
            got = a32_decode(word)
            if got and got[2] in wanted:
                found.append(Use(offset, "arm", got[0], got[1], got[2], 4))
            literal = a32_literal(word, offset)
            if literal and 0 <= literal[1] <= size - 4 and literal[1] % 4 == 0:
                value = struct.unpack_from("<I", data, literal[1])[0]
                if value in wanted:
                    found.append(Use(offset, "arm", "ldr", literal[0], value, 4))
    if thumb:
        for offset in range(0, size - 3, 2):
            first, second = struct.unpack_from("<HH", data, offset)
            got = t32_decode(first, second)
            if got and got[2] in wanted and got[2] > 255:
                found.append(Use(offset, "thumb", got[0], got[1], got[2], 4))
    return sorted(found, key=lambda use: use.offset)


def pairs(data: bytes, first: int, second: int) -> list[int]:
    """Offsets where two 16-bit numbers stand side by side, as sizes do in the layout file."""
    needle = struct.pack("<HH", first, second)
    out, at = [], data.find(needle)
    while at >= 0:
        out.append(at)
        at = data.find(needle, at + 1)
    return out


def text16(data: bytes, text: str) -> list[int]:
    """Offsets of a text stored as UTF-16."""
    needle = text.encode("utf-16-le")
    out, at = [], data.find(needle)
    while at >= 0:
        out.append(at)
        at = data.find(needle, at + 2)
    return out


def together(uses: list[Use], values: list[int], within: int) -> list[list[Use]]:
    """Groups of uses that hold every one of the values, all within so many bytes.

    Each group is the tightest one that starts at its first use.
    """
    groups = []
    for index, start in enumerate(uses):
        if start.value != values[0]:
            continue
        group, missing = [start], list(values[1:])
        for other in uses[max(0, index - 64): index + 64]:
            if other is start or abs(other.offset - start.offset) > within:
                continue
            if other.value in missing:
                missing.remove(other.value)
                group.append(other)
        if not missing:
            groups.append(sorted(group, key=lambda use: use.offset))
    return groups
