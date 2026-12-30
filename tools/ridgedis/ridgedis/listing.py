# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The machine code of an image as text, with what its numbers point at.

The instructions are decoded by the Python package capstone (installed from PyPI; decision
D-065). Everything else here is our own: where the constants of a function lie, what an
address means, and which library a call ends in.
"""
from __future__ import annotations

import site
import struct
import sys

from .image import Image, World

_engines = None

BRANCHES = ("bl", "blx", "b", "beq", "bne", "bgt", "blt", "bge", "ble", "bhi", "bls", "bcs", "bcc", "bhs", "blo", "bmi", "bpl",
            "bvs", "bvc", "cbz", "cbnz")


def engines():
    """The two decoders, for the two instruction sets of this machine. Raises ImportError without capstone."""
    global _engines
    if _engines is None:
        user = site.getusersitepackages()
        if user not in sys.path:                 # Python's isolated mode leaves the user's packages out
            sys.path.append(user)
        import capstone
        arm = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
        thumb = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_THUMB)
        arm.detail = True
        thumb.detail = True
        _engines = (capstone, arm, thumb)
    return _engines


def literal_target(insn, mode: str):
    """The address a load relative to the program counter reads from, or None."""
    capstone = engines()[0]
    if insn.mnemonic.split(".")[0] not in ("ldr", "ldrb", "ldrh", "vldr", "ldrd"):
        return None
    ops = insn.operands
    if len(ops) < 2:
        return None
    mem = ops[-1]
    if mem.type != capstone.arm.ARM_OP_MEM or mem.mem.base != capstone.arm.ARM_REG_PC or mem.mem.index != 0:
        return None
    pc = insn.address + (8 if mode == "arm" else 4)
    if mode == "thumb":
        pc &= ~3
    return (pc + mem.mem.disp) & 0xFFFFFFFF


def explain(image: Image, world: World | None, value: int):
    """What a number is, if it is an address that means something: a text, a function, a name."""
    if value in image.imports:
        return "slot of %s!%s" % image.imports[value]
    exports = image.exports
    if value in exports or (value & ~1) in exports:
        return "export %s" % exports.get(value, exports.get(value & ~1))
    if image.inside(value):
        text = image.text_at(value)
        if text:
            return text
        f = image.function_at(value & ~1)
        if f and f[0] == (value & ~1):
            return "function %08x" % f[0]
        inner = image.word(value)
        if inner is not None:
            if inner in image.imports:
                return "-> slot of %s!%s" % image.imports[inner]
            if world is not None and not image.inside(inner):
                there = world.explain(inner)
                if there:
                    return "holds %08x = %s" % (inner, there)
        section = image.section_of(value)
        return "in %s" % section if image.header else "here +0x%x" % (value - image.base)
    if world is not None:
        return world.explain(value)
    return None


def jump_through(image: Image, world: World | None, address: int):
    """If the code at this address only jumps through a slot, the name behind the slot."""
    _, arm, thumb = engines()
    for mode, engine in (("arm", arm), ("thumb", thumb)):
        code = image.read(address, 16)
        if not code:
            continue
        insns = list(engine.disasm(code, address, 4))
        if not insns:
            continue
        target = literal_target(insns[0], mode)
        if target is None:
            continue
        slot = image.word(target)
        if slot is None:
            continue
        if slot in image.imports:
            return "jump to %s!%s" % image.imports[slot]
        if world is not None and image.inside(slot):
            held = image.word(slot)
            there = world.explain(held) if held is not None and not image.inside(held) else None
            if there:
                return "jump to %s" % there
    return None


def listing(image: Image, world: World | None, start: int, length: int, mode: str, out) -> None:
    capstone, arm, thumb = engines()
    engine = arm if mode == "arm" else thumb
    code = image.read(start, length)
    if code is None:
        out("  (no bytes in the copy for this address)")
        return
    literals = set()
    position = 0
    while position < len(code):                      # first pass: where the constants lie
        if start + position in literals:
            position += 4
            continue
        got = list(engine.disasm(code[position:position + 4], start + position, 1))
        if not got:
            position += 4 if mode == "arm" else 2
            continue
        target = literal_target(got[0], mode)
        if target is not None and start <= target < start + length + 64:
            literals.add(target)
        position += got[0].size
    position = 0
    halves = {}                                      # register -> the low half a movw put there
    while position < len(code):
        address = start + position
        if address in literals and position + 4 <= len(code):
            value = struct.unpack_from("<I", code, position)[0]
            note = explain(image, world, value)
            out("  %08x  .word %08x%s" % (address, value, "   ; " + note if note else ""))
            position += 4
            continue
        got = list(engine.disasm(code[position:position + 4], address, 1))
        if not got:
            width = 4 if mode == "arm" else 2
            raw = int.from_bytes(code[position:position + width], "little")
            out("  %08x  .%s %0*x" % (address, "word" if width == 4 else "half", width * 2, raw))
            position += width
            continue
        insn = got[0]
        note = ""
        name = insn.mnemonic.split(".")[0]
        if name in ("movw", "movt") and len(insn.operands) == 2 and insn.operands[1].type == capstone.arm.ARM_OP_IMM:
            register = insn.operands[0].reg
            if name == "movw":
                halves[register] = insn.operands[1].imm & 0xFFFF
            elif register in halves:
                value = (insn.operands[1].imm & 0xFFFF) << 16 | halves.pop(register)
                why = explain(image, world, value)
                note = "   ; =%08x%s" % (value, " " + why if why else "")
        target = literal_target(insn, mode)
        if target is not None:
            value = image.word(target)
            if value is not None:
                why = explain(image, world, value)
                note = "   ; =%08x%s" % (value, " " + why if why else "")
        elif name in BRANCHES and insn.operands:
            op = insn.operands[-1]
            if op.type == capstone.arm.ARM_OP_IMM:
                where = op.imm & 0xFFFFFFFF
                if where in image.exports:
                    note = "   ; " + image.exports[where]
                elif name.startswith("bl"):
                    if image.inside(where):
                        through = jump_through(image, world, where)
                        f = image.function_at(where)
                        note = "   ; " + (through if through else ("function %08x" % f[0] if f else "?"))
                    else:
                        there = world.explain(where) if world is not None else None
                        note = "   ; " + (there if there else "outside this copy")
        out("  %08x  %-8s %s%s" % (address, insn.mnemonic, insn.op_str, note))
        position += insn.size
