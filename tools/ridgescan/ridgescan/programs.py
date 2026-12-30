# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Read the headers of the programs and libraries in a copy.

What the unit's own programs look like settles several things that could not
be known before the first run: which of the processor's two instruction sets
they are written in, whether they carry a signature, how their sections are
marked, how much stack they ask for, and whether they find the system's
functions by name or by number. Our own program is built on assumptions about
each of these.

A copy holds two kinds of program: files, laid out as on storage, and memory
images, laid out as when running. Both are read. A program that lives inside
the system image has no header in memory; for those only the instruction set
can be guessed.
"""
from __future__ import annotations

import struct
from collections import Counter
from dataclasses import dataclass, field
from pathlib import Path

MACHINES = {0x01C0: "ARM", 0x01C2: "ARM or Thumb", 0x01C4: "Thumb-2 (desktop marking)", 0x014C: "x86", 0x8664: "x86-64"}
SCN_EXECUTE, SCN_WRITE, SCN_DISCARDABLE, SCN_NOT_PAGED = 0x20000000, 0x80000000, 0x02000000, 0x08000000
DIR_EXPORT, DIR_IMPORT, DIR_SIGNATURE, DIR_RELOC, DIR_DEBUG, DIR_TLS = 0, 1, 4, 5, 6, 9


@dataclass
class Section:
    name: str
    virtual_size: int
    rva: int
    raw_size: int
    raw_offset: int
    flags: int

    def marks(self) -> str:
        text = "".join(letter for letter, bit in (("x", SCN_EXECUTE), ("w", SCN_WRITE)) if self.flags & bit) or "r"
        if self.flags & SCN_NOT_PAGED:
            text += ",kept"
        if self.flags & SCN_DISCARDABLE:
            text += ",dropped"
        return text


@dataclass
class Program:
    name: str
    in_memory: bool
    problem: str = ""                 # why the header could not be read, or empty
    machine: int = 0
    library: bool = False
    kind_bits: int = 0
    subsystem: int = 0
    subsystem_version: tuple[int, int] = (0, 0)
    loader_flags: int = 0
    entry: int = 0
    base: int = 0
    size_in_memory: int = 0
    stack: tuple[int, int] = (0, 0)
    sections: list[Section] = field(default_factory=list)
    directories: list[tuple[int, int]] = field(default_factory=list)
    imports: dict[str, list[str]] = field(default_factory=dict)     # library to names; "#12" is a number
    imports_problem: str = ""
    exports: list[str] = field(default_factory=list)
    exports_by_number_only: int = 0
    entry_code: str = "?"             # "arm", "thumb" or "?"
    body_code: str = "?"

    @property
    def signed(self) -> bool:
        return len(self.directories) > DIR_SIGNATURE and self.directories[DIR_SIGNATURE] != (0, 0)


def code_kind(code: bytes) -> str:
    """Which instruction set a stretch of machine code is in: "arm", "thumb", or "?" when it cannot be told.

    Nearly every ARM instruction that always runs has 0xE as its top four
    bits, so in ARM code most words do. Thumb code is a stream of 16-bit
    units, in which that happens far less often and a few very common units
    (return, save and restore of registers) turn up all the time.
    """
    code = code[:len(code) & ~3]
    if len(code) < 32:
        return "?"
    words = struct.unpack(f"<{len(code) // 4}I", code)
    always = sum(1 for word in words if word >> 28 == 0xE) / len(words)
    halves = struct.unpack(f"<{len(code) // 2}H", code)
    marks = sum(1 for half in halves if half == 0x4770 or half & 0xFE00 in (0xB400, 0xBC00) or half in (0xE92D, 0xE8BD))
    if always >= 0.5:
        return "arm"
    if always <= 0.3 and marks * 256 >= len(halves):        # at least one in every 512 bytes
        return "thumb"
    return "?"


class _Reader:
    """Addresses within an image to positions in the data, for a file or for a memory image."""

    def __init__(self, data: bytes, sections: list[Section], in_memory: bool):
        self.data, self.sections, self.in_memory = data, sections, in_memory

    def at(self, rva: int) -> int:
        if self.in_memory:
            if rva >= len(self.data):
                raise ValueError(f"address {rva:#x} is past the end of the image")
            return rva
        for section in self.sections:
            if section.rva <= rva < section.rva + section.raw_size:
                return section.raw_offset + rva - section.rva
        raise ValueError(f"address {rva:#x} is not stored in the file")

    def u16(self, rva: int) -> int:
        return struct.unpack_from("<H", self.data, self.at(rva))[0]

    def u32(self, rva: int) -> int:
        return struct.unpack_from("<I", self.data, self.at(rva))[0]

    def text(self, rva: int, limit: int = 256) -> str:
        start = self.at(rva)
        end = self.data.find(b"\0", start, start + limit)
        return self.data[start:end if end >= 0 else start + limit].decode("ascii", "replace")

    def code(self, rva: int, size: int) -> bytes:
        try:
            start = self.at(rva)
        except ValueError:
            return b""
        return self.data[start:start + size]


def read(name: str, data: bytes, in_memory: bool) -> Program:
    """The header of one program. Never raises: what cannot be read is said in `problem`."""
    program = Program(name, in_memory)
    try:
        if data[:2] != b"MZ":
            raise ValueError("no program header at the start")
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if data[pe:pe + 4] != b"PE\0\0":
            raise ValueError("the header's second part is missing")
        coff, opt = pe + 4, pe + 24
        program.machine, count = struct.unpack_from("<HH", data, coff)
        opt_size, program.kind_bits = struct.unpack_from("<HH", data, coff + 16)
        if struct.unpack_from("<H", data, opt)[0] != 0x10B:
            raise ValueError("not a 32-bit program")
        program.library = bool(program.kind_bits & 0x2000)
        program.entry, = struct.unpack_from("<I", data, opt + 16)
        program.base, = struct.unpack_from("<I", data, opt + 28)
        program.subsystem_version = struct.unpack_from("<HH", data, opt + 48)
        program.size_in_memory, = struct.unpack_from("<I", data, opt + 56)
        program.subsystem, program.loader_flags = struct.unpack_from("<HH", data, opt + 68)
        program.stack = struct.unpack_from("<II", data, opt + 72)
        directories, = struct.unpack_from("<I", data, opt + 92)
        program.directories = [struct.unpack_from("<II", data, opt + 96 + 8 * i) for i in range(min(directories, 16))]
        table = opt + opt_size
        for index in range(min(count, 96)):
            at = table + 40 * index
            title = data[at:at + 8].rstrip(b"\0").decode("ascii", "replace")
            vsize, rva, raw_size, raw_offset = struct.unpack_from("<IIII", data, at + 8)
            program.sections.append(Section(title, vsize, rva, raw_size, raw_offset, struct.unpack_from("<I", data, at + 36)[0]))
    except (ValueError, struct.error) as error:
        program.problem = str(error)
        program.body_code = code_kind(data[:1 << 16])
        return program

    reader = _Reader(data, program.sections, in_memory)
    program.entry_code = code_kind(reader.code(program.entry & ~1, 64)) if program.entry else "?"
    first = next((s for s in program.sections if s.flags & SCN_EXECUTE), None)
    if first:
        # Past the first few hundred bytes, which may hold entry stubs in the other instruction set,
        # and never past the end of the section, where data begins.
        stored = first.virtual_size if in_memory else min(first.virtual_size, first.raw_size)
        skip = min(512, stored // 2)
        program.body_code = code_kind(reader.code(first.rva + skip, min(stored - skip, 1 << 16)))
    try:
        _read_imports(program, reader)
    except (ValueError, struct.error) as error:
        program.imports_problem = str(error)
    try:
        _read_exports(program, reader)
    except (ValueError, struct.error):
        pass
    return program


def _read_imports(program: Program, reader: _Reader) -> None:
    if len(program.directories) <= DIR_IMPORT:
        return
    rva, _ = program.directories[DIR_IMPORT]
    for _ in range(512):
        if not rva:
            break
        lookup, _, _, name, thunks = (reader.u32(rva + 4 * i) for i in range(5))
        if not name:
            break
        names = program.imports.setdefault(reader.text(name), [])
        # In a running program the address table has been filled in; only the lookup table still names things.
        table = lookup or (0 if reader.in_memory else thunks)
        if not table:
            program.imports_problem = "no lookup table: the names are gone once the program is loaded"
        for index in range(8192 if table else 0):
            value = reader.u32(table + 4 * index)
            if not value:
                break
            names.append(f"#{value & 0xFFFF}" if value & 0x80000000 else reader.text(value + 2))
        rva += 20


def _read_exports(program: Program, reader: _Reader) -> None:
    if len(program.directories) <= DIR_EXPORT or not program.directories[DIR_EXPORT][0]:
        return
    rva = program.directories[DIR_EXPORT][0]
    functions, names = reader.u32(rva + 20), reader.u32(rva + 24)
    name_table = reader.u32(rva + 32)
    for index in range(min(names, 65536)):
        program.exports.append(reader.text(reader.u32(name_table + 4 * index)))
    program.exports_by_number_only = max(functions - names, 0)


def find(folder: Path) -> list[Program]:
    """Every copied file that starts like a program, and every memory image."""
    found = []
    files = folder / "files"
    for path in sorted(p for p in files.rglob("*") if p.is_file()) if files.exists() else []:
        with open(path, "rb") as handle:
            if handle.read(2) != b"MZ":
                continue
        found.append(read(str(path.relative_to(folder)), path.read_bytes(), in_memory=False))
    memory = folder / "memory"
    for path in sorted(memory.glob("*.bin")) if memory.exists() else []:
        found.append(read(str(path.relative_to(folder)), path.read_bytes(), in_memory=True))
    return found


def line(program: Program) -> str:
    if program.problem:
        return f"{program.name}: {program.problem}; its code looks like {program.body_code}"
    by_number = sum(1 for names in program.imports.values() for n in names if n.startswith("#"))
    by_name = sum(1 for names in program.imports.values() for n in names if not n.startswith("#"))
    parts = [
        f"{program.name}:",
        "library" if program.library else "program",
        f"machine {program.machine:#06x}",
        f"subsystem {program.subsystem} version {program.subsystem_version[0]}.{program.subsystem_version[1]}",
        f"entry {program.entry:#x} in {program.entry_code} code, body in {program.body_code} code",
        f"stack {program.stack[0]:#x}",
        "signed" if program.signed else "no signature",
        "sections " + " ".join(f"{s.name}({s.marks()})" for s in program.sections),
        f"imports from {len(program.imports)} libraries, {by_name} by name and {by_number} by number"
        + (f" ({program.imports_problem})" if program.imports_problem else ""),
    ]
    if program.exports or program.exports_by_number_only:
        parts.append(f"exports {len(program.exports)} names and {program.exports_by_number_only} by number only")
    return "  ".join(parts)


def summary(programs: list[Program]) -> list[str]:
    """What the programs have in common, as answers to the questions our own build rests on."""
    read_ok = [p for p in programs if not p.problem]
    lines = [f"{len(programs)} programs and libraries in the copy; the header of {len(read_ok)} could be read"]
    without = [p for p in programs if p.problem]
    if without:
        kinds = Counter(p.body_code for p in without)
        lines.append(f"{len(without)} without a readable header (programs inside the system image have none in memory); "
                     f"their code looks like: {dict(kinds)}")
    if not read_ok:
        return lines

    def count(what) -> str:
        return ", ".join(f"{key}: {n}" for key, n in Counter(what).most_common())

    lines.append("machine marking: " + count(f"{p.machine:#06x} ({MACHINES.get(p.machine, 'unknown')})" for p in read_ok))
    lines.append("instruction set of the body: " + count(p.body_code for p in read_ok))
    lines.append("instruction set at the entry point: " + count(p.entry_code for p in read_ok if p.entry))
    lines.append("subsystem and version: " + count(f"{p.subsystem} {p.subsystem_version[0]}.{p.subsystem_version[1]}" for p in read_ok))
    lines.append("loader flags: " + count(f"{p.loader_flags:#06x}" for p in read_ok))
    lines.append("stack set aside by programs: " + count(f"{p.stack[0]:#x}" for p in read_ok if not p.library))
    lines.append(f"signed: {sum(1 for p in read_ok if p.signed)} of {len(read_ok)}")
    kept = sum(1 for p in read_ok if any(s.flags & SCN_NOT_PAGED for s in p.sections))
    lines.append(f"with a section marked to be kept in memory: {kept} of {len(read_ok)}")
    lines.append("section names: " + count(s.name for p in read_ok for s in p.sections))
    by_number = sum(1 for p in read_ok for names in p.imports.values() for n in names if n.startswith("#"))
    by_name = sum(1 for p in read_ok for names in p.imports.values() for n in names if not n.startswith("#"))
    lines.append(f"imports: {by_name} by name, {by_number} by number")
    lines.append("libraries imported from: " + count(dll.lower() for p in read_ok for dll in p.imports))
    return lines


def exported(programs: list[Program], library: str) -> list[str]:
    """The names one library gives out, from whichever copy of it has them."""
    wanted = library.lower()
    for program in programs:
        stem = Path(program.name.replace("\\", "/")).name.lower()
        if (stem == wanted or stem.startswith(wanted + "-")) and program.exports:
            return sorted(program.exports)
    return []
