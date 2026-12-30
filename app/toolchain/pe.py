# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Read, adjust and check a program image for the head unit's loader.

The compiler and linker we use produce an image for the 32-bit ARM flavour of
desktop Windows. The head unit runs Windows Embedded Compact 7, whose loader
wants a handful of header fields set differently and is stricter about a few
things. `adapt` rewrites the fields; `problems` lists everything in an image
that is known or suspected to stop it from loading there.

    python pe.py adapt  <in.exe> <out.exe>
    python pe.py check  <file.exe>
    python pe.py info   <file.exe>

Only the standard library is used.
"""
from __future__ import annotations

import struct
import sys
from dataclasses import dataclass

MACHINE_ARMNT = 0x01C4      # what the linker writes
MACHINE_THUMB = 0x01C2      # what the unit's own programs carry
SUBSYSTEM_CE_GUI = 9
SCN_EXECUTE = 0x20000000
SCN_WRITE = 0x80000000
SCN_DISCARDABLE = 0x02000000
SCN_NOT_PAGED = 0x08000000  # read into memory whole when the program starts, and kept there
FILE_NO_RELOCATIONS, FILE_PROGRAM, FILE_LIBRARY = 0x0001, 0x0002, 0x2000
RELOC_ABSOLUTE = 0          # padding entry
RELOC_HIGHLOW = 3           # a plain 32-bit address
DIR_EXPORT, DIR_IMPORT, DIR_EXCEPTION, DIR_RELOC, DIR_TLS, DIR_DELAY = 0, 1, 3, 5, 9, 13
DIR_SIGNATURE, DIR_DEBUG, DIR_LOAD_CONFIG, DIR_BOUND, DIR_ADDRESSES, DIR_MANAGED = 4, 6, 10, 11, 12, 14
#: The seven ARM instructions of a stub in app/rt/entry_arm.S; the eighth word is an address.
ENTRY_STUB = (0xE92D4010, 0xE1A0400D, 0xE3CDD007, 0xE59FC008, 0xE12FFF3C, 0xE1A0D004, 0xE8BD8010)
#: Every address the program hands to somebody else to call: the start of the program, the start
#: of a thread, the callback used when listing windows, the function that is told of a fault, and,
#: from version 0.4, the function Qt hands its messages to and the fifteen functions of the object
#: the car tells an app about its tile through (src/face.c).
STUBS_EXPECTED = 27
IMAGE_BASE = 0x00010000
ALIGNMENT = 0x1000
OPTIONAL_HEADER_SIZE = 224  # the 32-bit form with all sixteen directories
DIRECTORIES = 16
#: Address space set aside for each thread's stack. The deepest path through the program (a
#: folder sixteen levels down while copying) needs about 30 kB; memory is taken a page at a time.
STACK_RESERVE = 0x100000


def rounded(size: int) -> int:
    return (size + ALIGNMENT - 1) & ~(ALIGNMENT - 1)


@dataclass(frozen=True)
class Section:
    name: str
    virtual_size: int
    rva: int
    raw_size: int
    raw_offset: int
    flags: int

    def holds(self, rva: int) -> bool:
        # In memory a section owns whole pages, to the end of its last one.
        return self.rva <= rva < self.rva + rounded(max(self.virtual_size, 1))


class Image:
    """A 32-bit PE image held in memory."""

    def __init__(self, data: bytes):
        self.data = bytearray(data)
        if len(self.data) < 0x40 or self.data[:2] != b"MZ":
            raise ValueError("not a program image: the MZ header is missing")
        self.pe = self.u32(0x3C)
        if self.data[self.pe:self.pe + 4] != b"PE\0\0":
            raise ValueError("not a program image: the PE signature is missing")
        self.coff = self.pe + 4
        self.opt = self.coff + 20
        if self.u16(self.opt) != 0x10B:
            raise ValueError("not a 32-bit image")
        self.section_table = self.opt + self.u16(self.coff + 16)

    # -- raw access ---------------------------------------------------------
    def u16(self, off: int) -> int:
        return struct.unpack_from("<H", self.data, off)[0]

    def u32(self, off: int) -> int:
        return struct.unpack_from("<I", self.data, off)[0]

    def set16(self, off: int, value: int) -> None:
        struct.pack_into("<H", self.data, off, value)

    def set32(self, off: int, value: int) -> None:
        struct.pack_into("<I", self.data, off, value)

    # -- header fields ------------------------------------------------------
    machine = property(lambda s: s.u16(s.coff), lambda s, v: s.set16(s.coff, v))
    entry = property(lambda s: s.u32(s.opt + 16), lambda s, v: s.set32(s.opt + 16, v))
    image_base = property(lambda s: s.u32(s.opt + 28))
    section_alignment = property(lambda s: s.u32(s.opt + 32))
    file_alignment = property(lambda s: s.u32(s.opt + 36))
    os_version = property(lambda s: (s.u16(s.opt + 40), s.u16(s.opt + 42)))
    subsystem_version = property(lambda s: (s.u16(s.opt + 48), s.u16(s.opt + 50)))
    size_of_image = property(lambda s: s.u32(s.opt + 56))
    subsystem = property(lambda s: s.u16(s.opt + 68), lambda s, v: s.set16(s.opt + 68, v))
    dll_flags = property(lambda s: s.u16(s.opt + 70), lambda s, v: s.set16(s.opt + 70, v))

    def sections(self) -> list[Section]:
        out = []
        for i in range(self.u16(self.coff + 2)):
            off = self.section_table + 40 * i
            name = bytes(self.data[off:off + 8]).rstrip(b"\0").decode("ascii", "replace")
            vsize, rva, rsize, raw = struct.unpack_from("<IIII", self.data, off + 8)
            out.append(Section(name, vsize, rva, rsize, raw, self.u32(off + 36)))
        return out

    def directory(self, index: int) -> tuple[int, int]:
        if index >= self.u32(self.opt + 92):
            return 0, 0
        return struct.unpack_from("<II", self.data, self.opt + 96 + 8 * index)

    def set_directory(self, index: int, rva: int, size: int) -> None:
        if index < self.u32(self.opt + 92):
            struct.pack_into("<II", self.data, self.opt + 96 + 8 * index, rva, size)

    def section_of(self, rva: int) -> Section | None:
        return next((s for s in self.sections() if s.holds(rva)), None)

    def offset(self, rva: int) -> int:
        section = self.section_of(rva)
        if section is None or rva - section.rva >= section.raw_size:
            raise ValueError(f"address {rva:#x} is not stored in the file")
        return section.raw_offset + (rva - section.rva)

    def text(self, rva: int) -> str:
        off = self.offset(rva)
        end = self.data.index(0, off)
        return bytes(self.data[off:end]).decode("ascii", "replace")

    # -- tables -------------------------------------------------------------
    def imports(self) -> dict[str, list[str]]:
        """Library name to imported names. An import by number is written #n."""
        rva, _ = self.directory(DIR_IMPORT)
        found: dict[str, list[str]] = {}
        while rva:
            off = self.offset(rva)
            lookup, _, _, name_rva, thunks = struct.unpack_from("<IIIII", self.data, off)
            if not name_rva:
                break
            names = found.setdefault(self.text(name_rva), [])
            entry = lookup or thunks
            while True:
                value = self.u32(self.offset(entry))
                if not value:
                    break
                names.append(f"#{value & 0xFFFF}" if value & 0x80000000 else self.text(value + 2))
                entry += 4
            rva += 20
        return found

    def import_table_writable(self) -> bool:
        return all(section is not None and section.flags & SCN_WRITE
                   for section in (self.section_of(thunks) for _, thunks, _ in self.import_descriptors()))

    def import_descriptors(self) -> list[tuple[int, int, int]]:
        """(lookup table, address table, number of names) for every library imported from."""
        rva, _ = self.directory(DIR_IMPORT)
        out = []
        while rva:
            lookup, _, _, name_rva, thunks = struct.unpack_from("<IIIII", self.data, self.offset(rva))
            if not name_rva:
                break
            count, entry = 0, lookup or thunks
            while self.u32(self.offset(entry + 4 * count)):
                count += 1
            out.append((lookup, thunks, count))
            rva += 20
        return out

    def relocations(self) -> list[tuple[int, int]]:
        """(address, kind) for every entry of the base relocation table."""
        rva, size = self.directory(DIR_RELOC)
        out = []
        if not rva:
            return out
        off, end = self.offset(rva), self.offset(rva) + size
        while off + 8 <= end:
            page, block = struct.unpack_from("<II", self.data, off)
            if block < 8:
                break
            for i in range((block - 8) // 2):
                item = self.u16(off + 8 + 2 * i)
                out.append((page + (item & 0xFFF), item >> 12))
            off += block
        return out


def adapt(image: Image) -> list[str]:
    """Rewrite the header fields the unit's loader wants. Returns what was changed."""
    if image.machine not in (MACHINE_ARMNT, MACHINE_THUMB):
        raise ValueError(f"this is not an ARM image (machine {image.machine:#06x})")
    done = []

    def change(what: str, old, new, apply) -> None:
        if old != new:
            apply()
            done.append(f"{what}: {old} -> {new}")

    change("machine", hex(image.machine), hex(MACHINE_THUMB), lambda: setattr(image, "machine", MACHINE_THUMB))
    change("entry point", hex(image.entry), hex(image.entry & ~1), lambda: setattr(image, "entry", image.entry & ~1))
    change("operating system version", image.os_version, (7, 0),
           lambda: (image.set16(image.opt + 40, 7), image.set16(image.opt + 42, 0)))
    change("subsystem version", image.subsystem_version, (7, 0),
           lambda: (image.set16(image.opt + 48, 7), image.set16(image.opt + 50, 0)))
    change("subsystem", image.subsystem, SUBSYSTEM_CE_GUI, lambda: setattr(image, "subsystem", SUBSYSTEM_CE_GUI))
    change("loader flags", hex(image.dll_flags), hex(0), lambda: setattr(image, "dll_flags", 0))
    # The unwind tables are in the desktop format, which the unit would misread.
    # Without a table it treats every function as one that saved nothing.
    change("unwind table", image.directory(DIR_EXCEPTION), (0, 0), lambda: image.set_directory(DIR_EXCEPTION, 0, 0))
    change("checksum", image.u32(image.opt + 64), 0, lambda: image.set32(image.opt + 64, 0))
    # The linker leaves "where the data starts" empty. Nothing is known to read it, but the
    # unit's own programs have it filled in, so ours has too.
    data = next((s.rva for s in image.sections() if not s.flags & SCN_EXECUTE), 0)
    change("start of data", hex(image.u32(image.opt + 24)), hex(data), lambda: image.set32(image.opt + 24, data))
    return done


def problems(image: Image, allowed_imports: dict[str, set[str]] | None = None) -> list[str]:
    """Everything about the image that is known or suspected to stop it loading on the unit."""
    bad = []
    if image.machine != MACHINE_THUMB:
        bad.append(f"machine is {image.machine:#06x}, expected {MACHINE_THUMB:#06x}")
    if image.subsystem != SUBSYSTEM_CE_GUI:
        bad.append(f"subsystem is {image.subsystem}, expected {SUBSYSTEM_CE_GUI}")
    if image.os_version != (7, 0) or image.subsystem_version != (7, 0):
        bad.append(f"versions are {image.os_version} and {image.subsystem_version}, expected (7, 0) twice")
    if image.dll_flags:
        bad.append(f"loader flags are {image.dll_flags:#06x}, expected 0")
    if image.image_base != IMAGE_BASE:
        bad.append(f"image base is {image.image_base:#x}, expected {IMAGE_BASE:#x}")
    if image.file_alignment != ALIGNMENT or image.section_alignment != ALIGNMENT:
        bad.append(f"alignments are {image.file_alignment:#x} in the file and {image.section_alignment:#x} in memory, "
                   f"expected {ALIGNMENT:#x} for both")
    if image.u16(image.coff + 16) != OPTIONAL_HEADER_SIZE or image.u32(image.opt + 92) != DIRECTORIES:
        bad.append(f"the optional header is {image.u16(image.coff + 16)} bytes with {image.u32(image.opt + 92)} "
                   f"directories, expected {OPTIONAL_HEADER_SIZE} and {DIRECTORIES}")
    kind = image.u16(image.coff + 18)
    if not kind & FILE_PROGRAM:
        bad.append("the file is not marked as a program that can be run")
    if kind & FILE_LIBRARY:
        bad.append("the file is marked as a library")
    if kind & FILE_NO_RELOCATIONS:
        bad.append("the file is marked as having no relocations")

    sections = image.sections()
    headers = image.u32(image.opt + 60)
    if headers > ALIGNMENT or image.section_table + 40 * len(sections) > headers:
        bad.append(f"the headers are said to take {headers:#x} bytes, which is wrong or more than one page")
    follows = ALIGNMENT
    for s in sections:
        if s.rva != follows:
            bad.append(f"section {s.name} is at {s.rva:#x}, expected {follows:#x} right after what comes before it")
        follows = s.rva + rounded(max(s.virtual_size, 1))
        if s.raw_size and (s.raw_offset % ALIGNMENT or s.raw_offset < headers
                           or s.raw_offset + s.raw_size > len(image.data)):
            bad.append(f"section {s.name} is said to lie at {s.raw_offset:#x} to {s.raw_offset + s.raw_size:#x} "
                       f"of a file of {len(image.data):#x} bytes")
        if s.raw_size > rounded(s.virtual_size):
            bad.append(f"section {s.name} has more bytes in the file than room in memory")
        if not s.flags & (SCN_DISCARDABLE | SCN_NOT_PAGED):
            bad.append(f"section {s.name} is not marked to be read into memory whole")
    if image.size_of_image != follows:
        bad.append(f"the size in memory is given as {image.size_of_image:#x}, but the sections end at {follows:#x}")
    code = next((s.rva for s in sections if s.flags & SCN_EXECUTE), 0)
    data = next((s.rva for s in sections if not s.flags & SCN_EXECUTE), 0)
    if (image.u32(image.opt + 20), image.u32(image.opt + 24)) != (code, data):
        bad.append(f"code and data are said to start at {image.u32(image.opt + 20):#x} and {image.u32(image.opt + 24):#x}, "
                   f"but they start at {code:#x} and {data:#x}")
    reserve, commit = image.u32(image.opt + 72), image.u32(image.opt + 76)
    if reserve != STACK_RESERVE or reserve % 0x10000 or commit != ALIGNMENT:
        bad.append(f"the stack is given as {reserve:#x} with {commit:#x} taken at once, "
                   f"expected {STACK_RESERVE:#x} and {ALIGNMENT:#x}")
    if not sections or sections[0].name != ".text" or not sections[0].flags & SCN_EXECUTE:
        bad.append("the code is not the first section")
    if [s.name for s in sections if s.flags & SCN_EXECUTE] != [".text"]:
        bad.append("there is executable code outside the one code section")

    try:
        bad += table_problems(image, allowed_imports)
    except (ValueError, struct.error) as error:
        bad.append(f"a table in the image cannot be read: {error}")
    return bad


def table_problems(image: Image, allowed_imports: dict[str, set[str]] | None = None) -> list[str]:
    """The part of `problems` that follows addresses into the image: entry stubs, relocations, imports."""
    bad = []
    entry = image.entry
    home = image.section_of(entry)
    if entry & 3:
        bad.append(f"entry point {entry:#x} is not on a four-byte boundary, so it cannot be ARM code")
    elif home is None or not home.flags & SCN_EXECUTE:
        bad.append(f"entry point {entry:#x} is not inside executable code")
    else:
        words = struct.unpack_from("<8I", image.data, image.offset(entry))
        if words[:7] != ENTRY_STUB:
            bad.append(f"entry point does not hold the ARM entry stub (found {words[0]:#010x} {words[1]:#010x})")
    stubs = stub_targets(image)
    if len(stubs) != STUBS_EXPECTED:
        bad.append(f"{len(stubs)} entry stubs in the image, expected {STUBS_EXPECTED}")
    for place, target in stubs:
        there = image.section_of((target - image.image_base) & ~1)
        if not target & 1:
            bad.append(f"the stub at {place:#x} calls {target:#x} without the Thumb bit")
        elif there is None or not there.flags & SCN_EXECUTE:
            bad.append(f"the stub at {place:#x} calls {target:#x}, which is not executable code")
        if place & 3:
            bad.append(f"the stub at {place:#x} is not on a four-byte boundary")

    kinds = {kind for _, kind in image.relocations()} - {RELOC_ABSOLUTE}
    if kinds - {RELOC_HIGHLOW}:
        bad.append(f"relocation kinds {sorted(kinds - {RELOC_HIGHLOW})} are present; the loader takes kind 3 only")
    if not image.relocations():
        bad.append("there is no relocation table")

    for index, name in ((DIR_EXPORT, "an export table"), (DIR_TLS, "thread-local storage"),
                        (DIR_DELAY, "delayed imports"), (DIR_EXCEPTION, "an unwind table"),
                        (DIR_SIGNATURE, "a signature"), (DIR_DEBUG, "debug information"),
                        (DIR_LOAD_CONFIG, "a load configuration"), (DIR_BOUND, "bound imports"),
                        (DIR_MANAGED, "a managed-code header")):
        if image.directory(index) != (0, 0):
            bad.append(f"the image has {name}")
    rva, size = image.directory(DIR_IMPORT)
    if rva % 4 or size % 4:
        bad.append(f"the import table at {rva:#x} with size {size:#x} is not aligned to four bytes")
    if rva and not image.import_table_writable():
        bad.append("the import address table is in a section that cannot be written")
    first, length = image.directory(DIR_ADDRESSES)
    for lookup, thunks, count in image.import_descriptors():
        if not lookup:
            bad.append("an imported library has no lookup table of its own; the loader would find no names")
        if not (first <= thunks and thunks + 4 * (count + 1) <= first + length):
            bad.append(f"the address table at {thunks:#x} is not inside the part the header names "
                       f"({first:#x}, {length:#x} bytes)")
    if allowed_imports is not None:
        got = {dll.lower(): set(names) for dll, names in image.imports().items()}
        want = {dll.lower(): set(names) for dll, names in allowed_imports.items()}
        if got != want:
            bad.append(f"imports are {image.imports()}, expected exactly {allowed_imports}")
    return bad


def stub_targets(image: Image) -> list[tuple[int, int]]:
    """(address of the stub, address it calls) for every entry stub in the executable sections."""
    needle = struct.pack("<7I", *ENTRY_STUB)
    found = []
    for section in image.sections():
        if not section.flags & SCN_EXECUTE:
            continue
        body = bytes(image.data[section.raw_offset: section.raw_offset + section.raw_size])
        at = body.find(needle)
        while at >= 0:
            if at + 32 <= len(body):
                found.append((section.rva + at, struct.unpack_from("<I", body, at + 28)[0]))
            at = body.find(needle, at + 4)
    return found


def describe(image: Image) -> str:
    lines = [f"machine {image.machine:#06x}  subsystem {image.subsystem}  entry {image.entry:#x}  "
             f"base {image.image_base:#x}  size in memory {image.size_of_image:#x}"]
    for s in image.sections():
        kind = "".join(c for c, bit in (("x", SCN_EXECUTE), ("w", SCN_WRITE)) if s.flags & bit) or "r"
        how = "kept in memory" if s.flags & SCN_NOT_PAGED else "dropped after loading" if s.flags & SCN_DISCARDABLE else "paged"
        lines.append(f"  {s.name:<8} at {s.rva:#07x}  {s.virtual_size:>7} bytes  {kind:<2} {how}")
    for dll, names in image.imports().items():
        lines.append(f"  imports from {dll}: {', '.join(names)}")
    kinds: dict[int, int] = {}
    for _, kind in image.relocations():
        kinds[kind] = kinds.get(kind, 0) + 1
    lines.append(f"  relocations by kind: {dict(sorted(kinds.items()))}")
    return "\n".join(lines)


def main(argv: list[str]) -> int:
    if len(argv) >= 2 and argv[0] == "adapt" and len(argv) == 3:
        image = Image(open(argv[1], "rb").read())
        for line in adapt(image):
            print(line)
        open(argv[2], "wb").write(image.data)
        return 0
    if len(argv) == 2 and argv[0] in ("check", "info"):
        image = Image(open(argv[1], "rb").read())
        print(describe(image))
        if argv[0] == "info":
            return 0
        found = problems(image)
        for line in found:
            print("PROBLEM:", line)
        return 1 if found else 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
