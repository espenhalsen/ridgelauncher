# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""A program or library copied from the unit, as a file or as a copy of its memory.

Three kinds are read:

  - a file as it lies on a disk: its header says where each part lies in the file;
  - a copy of memory that begins with the program's header (what the unit loaded from a file):
    the header's addresses are places in the copy;
  - a copy of memory without a header (a program inside the unit's system image keeps none in
    memory): its function table and its list of exported names are found by what they look like.

A copy of memory is named NAME-PROGRAM-at-ADDRESS-for-SIZE.bin by the program that made it
(app/src/copy.c): ADDRESS is where the copy begins, in hex. Nothing here writes anything.
"""
from __future__ import annotations

import re
import struct
from pathlib import Path

MEMORY_NAME = re.compile(r"^(?P<name>.+)-(?P<program>[0-9a-fA-F]{8})-at-(?P<base>[0-9a-fA-F]+)-for-(?P<size>[0-9a-fA-F]+)\.bin$")
CODE = 0x20000000
PAGE = 4096
#: A function table found by its looks must have at least this many entries in a row.
TABLE_RUN = 12


class NotAProgram(ValueError):
    pass


def function_entry(begin: int, bits: int):
    """One entry of the function table of this kind of machine: (start, bytes, 'arm' or 'thumb'), or None.

    The second word holds the length of the function's opening in its low 8 bits, the length of
    the function in the next 22, and one bit that says which of the two instruction sets it is
    written in. Lengths are counted in instructions: of four bytes, or of two.
    """
    opening = bits & 0xFF
    length = (bits >> 8) & 0x3FFFFF
    arm = (bits >> 30) & 1
    if not length or opening > length:
        return None
    return begin & ~1, length * (4 if arm else 2), "arm" if arm else "thumb"


class Image:
    def __init__(self, path):
        self.path = Path(path)
        self.data = data = self.path.read_bytes()
        named = MEMORY_NAME.match(self.path.name)
        self.memory = named is not None
        self.name = named.group("name") if named else self.path.name
        self.program = named.group("program").lower() if named else None
        self.machine = 0x1C2
        self.entry = 0
        self.dirs = [(0, 0)] * 16
        self.sections = []          # (name, address from the base, size in memory, place in the data, size in the data, flags)
        self.header = self._read_header()
        if self.memory:
            self.base = int(named.group("base"), 16)
            if self.header:
                # In memory every part lies where the header says it is loaded.
                self.sections = [(name, va, vsize, va, max(0, min(max(vsize, rsize), len(data) - va)), flags)
                                 for name, va, vsize, raw, rsize, flags in self.sections]
            else:
                self.sections = [("memory", 0, len(data), 0, len(data), CODE)]
        elif not self.header:
            raise NotAProgram(f"{self.path.name}: neither a program file nor a copy of memory by its name")
        self.kind = ("a copy of memory with its header" if self.header else "a copy of memory without a header") if self.memory else "a file"
        self._imports = None
        self._exports = None
        self._functions = None
        self._functions_from = ""
        self._exports_from = ""
        self._thumb_exports = set()
        self._export_names = {}

    def _read_header(self) -> bool:
        data = self.data
        if len(data) < 0x40 or data[:2] != b"MZ":
            return False
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if pe + 24 > len(data) or data[pe:pe + 4] != b"PE\0\0":
            return False
        self.machine, count = struct.unpack_from("<HH", data, pe + 4)
        opt_size = struct.unpack_from("<H", data, pe + 20)[0]
        opt = pe + 24
        self.base = struct.unpack_from("<I", data, opt + 28)[0]
        self.entry = struct.unpack_from("<I", data, opt + 16)[0]
        self.dirs = [struct.unpack_from("<II", data, opt + 96 + 8 * i) for i in range(16)]
        table = opt + opt_size
        for i in range(count):
            name, vsize, va, rsize, raw = struct.unpack_from("<8sIIII", data, table + 40 * i)
            flags = struct.unpack_from("<I", data, table + 40 * i + 36)[0]
            self.sections.append((name.rstrip(b"\0").decode("latin-1"), va, vsize, raw, rsize, flags))
        return True

    # addresses ------------------------------------------------------------
    def offset(self, rva: int):
        for name, va, vsize, raw, rsize, flags in self.sections:
            if va <= rva < va + max(vsize, rsize):
                if rva - va < rsize:
                    return raw + rva - va
                return None
        return None

    def read(self, address: int, size: int):
        off = self.offset(address - self.base)
        if off is None:
            return None
        return self.data[off:off + size]

    def word(self, address: int):
        got = self.read(address, 4)
        return struct.unpack("<I", got)[0] if got and len(got) == 4 else None

    def inside(self, address: int) -> bool:
        rva = address - self.base
        return any(va <= rva < va + max(vsize, rsize) for _, va, vsize, raw, rsize, _ in self.sections)

    def section_of(self, address: int):
        rva = address - self.base
        for name, va, vsize, raw, rsize, flags in self.sections:
            if va <= rva < va + max(vsize, rsize):
                return name
        return None

    def cstring(self, rva: int, limit: int = 512) -> str:
        off = self.offset(rva)
        if off is None:
            return ""
        end = self.data.find(b"\0", off, off + limit)
        return self.data[off:end if end >= 0 else off + limit].decode("latin-1")

    def code_parts(self):
        """(address of the first byte, place in the data, size) for every part that holds code."""
        return [(self.base + va, raw, rsize) for _, va, vsize, raw, rsize, flags in self.sections if flags & CODE and rsize]

    def empty_pages(self) -> tuple[int, int]:
        """How many whole pages of the data are nothing but zeros, and how many pages there are.

        In a copy of memory an empty page is most often one the unit would not let be read."""
        pages = len(self.data) // PAGE
        nothing = bytes(PAGE)
        return sum(1 for i in range(pages) if self.data[i * PAGE:(i + 1) * PAGE] == nothing), pages

    # imports --------------------------------------------------------------
    @property
    def imports(self):
        """slot address -> (library, name). Only a header says this; without one it is empty."""
        if self._imports is None:
            found = {}
            rva = self.dirs[1][0]
            off = self.offset(rva) if rva else None
            while off is not None and off + 20 <= len(self.data):
                lookup, _, _, name, first = struct.unpack_from("<IIIII", self.data, off)
                if not name and not first:
                    break
                library = self.cstring(name)
                at = self.offset(lookup or first)
                index = 0
                while at is not None and at + 4 * index + 4 <= len(self.data):
                    value = struct.unpack_from("<I", self.data, at + 4 * index)[0]
                    if not value:
                        break
                    if value & 0x80000000:
                        label = "#%d" % (value & 0xFFFF)
                    elif self.offset(value + 2) is not None:
                        label = self.cstring(value + 2)
                    else:
                        label = "?"            # in memory the list of names may be gone and the slot hold an address
                    found[self.base + first + 4 * index] = (library, label)
                    index += 1
                off += 20
            self._imports = found
        return self._imports

    # exports --------------------------------------------------------------
    def _export_directory(self, off: int):
        """Read a list of exported names at this place in the data: {address: name}, or None if it is not one."""
        data, size = self.data, len(self.data)
        if off < 0 or off + 40 > size:
            return None
        (_, _, _, _, name, base, functions, names, at_functions, at_names, at_ordinals) = struct.unpack_from("<IIHHIIIIIII", data, off)
        if not 0 < functions <= 65536 or names > functions:
            return None
        f = self.offset(at_functions)
        if f is None or f + 4 * functions > size:
            return None
        n = self.offset(at_names) if names else 0
        o = self.offset(at_ordinals) if names else 0
        if names and (n is None or o is None or n + 4 * names > size or o + 2 * names > size):
            return None
        named = {}
        for i in range(names):
            ordinal = struct.unpack_from("<H", data, o + 2 * i)[0]
            text = self.cstring(struct.unpack_from("<I", data, n + 4 * i)[0])
            if ordinal >= functions or not text:
                return None
            named[ordinal] = text
        found, thumb, by_name = {}, set(), {}
        limit = max(va + max(vsize, rsize) for _, va, vsize, raw, rsize, _ in self.sections)
        for i in range(functions):
            address = struct.unpack_from("<I", data, f + 4 * i)[0]
            if not address:
                continue
            if address >= limit:
                return None
            label = named.get(i, "#%d" % (base + i))
            if address & 1:
                thumb.add(self.base + (address & ~1))
            found.setdefault(self.base + (address & ~1), label)
            by_name[label] = self.base + (address & ~1)
        return found, thumb, by_name

    def _exports_by_scan(self):
        """Without a header: the list of names says what the library is called, so look for a
        name that ends as a library's or a program's does, and then for a list that points at it."""
        data = self.data
        low = data.lower()
        best = None
        for ending in (b".dll\0", b".exe\0", b".cpl\0", b".drv\0"):
            at = low.find(ending)
            while at >= 0:
                start = at
                while start > 0 and 33 <= data[start - 1] < 127:
                    start -= 1
                if 0 < at - start <= 64:
                    needle = struct.pack("<I", start)          # the place of the name, counted from the base
                    hit = data.find(needle)
                    while hit >= 0:
                        if hit % 4 == 0 and hit >= 12:
                            got = self._export_directory(hit - 12)
                            if got and (best is None or len(got[0]) > len(best[0])):
                                best = got
                        hit = data.find(needle, hit + 1)
                at = low.find(ending, at + 1)
        return best

    @property
    def exports(self):
        """address -> name (for a Thumb function the address has its low bit cleared; see thumb_exports)"""
        if self._exports is None:
            got = None
            rva = self.dirs[0][0]
            if rva and self.offset(rva) is not None:
                got = self._export_directory(self.offset(rva))
                self._exports_from = "the header"
            if got is None and not self.header:
                got = self._exports_by_scan()
                self._exports_from = "a list found by its looks" if got else "none found"
            if got is None:
                got = ({}, set(), {})
                self._exports_from = "none"
            self._exports, self._thumb_exports, self._export_names = got
        return self._exports

    @property
    def export_names(self):
        """name -> address, for every name; several names can share one address"""
        self.exports
        return self._export_names

    @property
    def thumb_exports(self):
        self.exports
        return self._thumb_exports

    @property
    def exports_from(self) -> str:
        self.exports
        return self._exports_from

    # functions ------------------------------------------------------------
    def _functions_from_table(self, off: int, count: int):
        found = []
        for i in range(count):
            if off + 8 * i + 8 > len(self.data):
                break
            begin, bits = struct.unpack_from("<II", self.data, off + 8 * i)
            if not begin:
                continue
            entry = function_entry(begin, bits)
            if entry:
                found.append(entry)
        return found

    def _functions_by_scan(self):
        """Without a header: the function table is a row of pairs, each the start of a function
        inside this copy and its length, in rising order and never overlapping. Every such row of
        at least TABLE_RUN pairs is taken; pages that could not be read cut the table in pieces."""
        data, base = self.data, self.base
        end = base + len(data)
        count = len(data) // 4
        words = struct.unpack_from("<%dI" % count, data)
        found = []
        i = 0
        while i + 1 < count:
            w = words[i]
            if not base <= w < end:
                i += 1
                continue
            run = []
            j = i
            reach = 0
            while j + 1 < count:
                begin = words[j]
                if not base <= begin < end:
                    break
                entry = function_entry(begin, words[j + 1])
                if not entry or entry[0] < reach or entry[0] + entry[1] > end:
                    break
                run.append(entry)
                reach = entry[0] + entry[1]
                j += 2
            if len(run) >= TABLE_RUN:
                found += run
                i = j
            else:
                i += 1
        return found

    def _functions_by_openings(self):
        """Without a table: where functions begin is told by how this compiler opens them. A
        function that calls others saves the return address first, alone or after putting the
        stack's place aside:

            mov   r12, sp            (E1A0C00D)
            push  {..}               (E92D....; once or twice, the last with the return address)
        or
            push  {.., lr}           (E92D....  with bit 14 set)

        Each such opening starts a function that lasts until the next one. A function that calls
        nothing and saves nothing has no opening and is counted with the one before it. Only ARM
        code is looked for; the words around an opening must look like instructions too."""
        data, base = self.data, self.base
        count = len(data) // 4
        words = struct.unpack_from("<%dI" % count, data)

        def plain(i):                                   # an instruction that is always carried out
            return 0 <= i < count and words[i] >> 28 == 0xE

        starts = []
        i = 0
        while i < count - 2:
            w = words[i]
            if w == 0xE1A0C00D and words[i + 1] & 0xFFFF0000 == 0xE92D0000 and plain(i + 2):
                starts.append(i)
                i += 2
                while i < count and words[i] & 0xFFFF0000 == 0xE92D0000:
                    i += 1
                continue
            if w & 0xFFFF4000 == 0xE92D4000 and plain(i + 1) and plain(i + 2) \
                    and not (i and words[i - 1] in (0xE1A0C00D,)) and not (i and words[i - 1] & 0xFFFF0000 == 0xE92D0000):
                starts.append(i)
            i += 1
        found = []
        for k, start in enumerate(starts):
            end = starts[k + 1] if k + 1 < len(starts) else min(count, start + 4096)
            end = min(end, start + 16384)               # a run of data after the last function is not part of it
            found.append((base + 4 * start, 4 * (end - start), "arm"))
        return found

    @property
    def functions(self):
        """sorted list of (start, length in bytes, 'arm' or 'thumb')"""
        if self._functions is None:
            found = []
            rva, size = self.dirs[3]
            off = self.offset(rva) if rva else None
            if off is not None:
                found = self._functions_from_table(off, size // 8)
                self._functions_from = "the header's function table"
            if not found and not self.header:
                found = self._functions_by_scan()
                self._functions_from = "a table found by its looks"
                if not found:
                    found = self._functions_by_openings()
                    self._functions_from = "the way functions open (the copy holds no table)" if found else "none found"
            self._functions = sorted(set(found))
        return self._functions

    @property
    def functions_from(self) -> str:
        self.functions
        return self._functions_from

    def function_at(self, address: int):
        lo, hi = 0, len(self.functions) - 1
        while lo <= hi:
            mid = (lo + hi) // 2
            start, length, mode = self.functions[mid]
            if address < start:
                hi = mid - 1
            elif address >= start + length:
                lo = mid + 1
            else:
                return self.functions[mid]
        return None

    def function_before(self, address: int):
        """The last function that starts at or before this address: where a constant after a function belongs."""
        best = None
        lo, hi = 0, len(self.functions) - 1
        while lo <= hi:
            mid = (lo + hi) // 2
            if self.functions[mid][0] <= address:
                best = self.functions[mid]
                lo = mid + 1
            else:
                hi = mid - 1
        return best

    # texts ----------------------------------------------------------------
    def text_at(self, address: int):
        """A readable text at this address, plain or two-byte, or None."""
        got = self.read(address, 200)
        if not got:
            return None
        plain = bytearray()
        for b in got:
            if 32 <= b < 127 or b in (9, 10, 13):
                plain.append(b)
            else:
                break
        if 4 <= len(plain) < len(got) and got[len(plain)] == 0:
            return '"%s"' % plain.decode("ascii").replace("\n", "\\n").replace("\r", "\\r")
        wide = []
        for i in range(0, len(got) - 1, 2):
            c = got[i] | got[i + 1] << 8
            if 32 <= c < 127:
                wide.append(chr(c))
            else:
                break
        if len(wide) >= 3:
            return 'L"%s"' % "".join(wide)
        return None

    def texts(self, least: int = 5):
        """Every readable text: (address, 'a' for plain or 'w' for two-byte, the text), in order of address."""
        found = []
        for name, va, vsize, raw, rsize, flags in self.sections:
            chunk = self.data[raw:raw + rsize]
            for m in re.finditer(rb"[\x20-\x7e]{%d,}" % least, chunk):
                found.append((self.base + va + m.start(), "a", m.group().decode("ascii")))
            for m in re.finditer(rb"(?:[\x20-\x7e]\x00){%d,}" % least, chunk):
                found.append((self.base + va + m.start(), "w", m.group().decode("utf-16-le")))
        return sorted(found)


class World:
    """What else was copied beside an image: the names of addresses outside it.

    Two things say what lies where: the other copies of memory in the same folder, and the
    report of the same run (report.txt beside the folder), which lists every library of every
    program with its address and size. A library inside the system image lies at the same
    address in every program, so a copy made from another program serves as well.
    """

    def __init__(self, image: Image):
        self.image = image
        self.modules = []           # (base, size, name, path or None, program or None)
        self._images = {}
        folder = image.path.parent
        if image.memory:
            for path in sorted(folder.glob("*-at-*-for-*.bin")):
                named = MEMORY_NAME.match(path.name)
                if named and path != image.path:
                    self.modules.append((int(named.group("base"), 16), int(named.group("size"), 16), named.group("name"),
                                         path, named.group("program").lower()))
            for report in (folder.parent / "report.txt", folder / "report.txt"):
                if report.is_file():
                    self._read_report(report)
                    break
            self._borrow_from_other_runs()
        self.modules.sort(key=lambda m: (m[0], m[3] is None))

    def _borrow_from_other_runs(self) -> None:
        """A library this run knows by name only may have been copied in another run on the same
        stick (a start's folder below `out`, or what such a start held and brought out). It is
        taken from there when its name, its address and its size are the same: a library inside
        the system image lies at one address, whatever the run."""
        out = next((parent for parent in self.image.path.parents if parent.name.lower() == "out"), None)
        wanted = {(base, size, name.lower()): i for i, (base, size, name, path, _) in enumerate(self.modules) if path is None}
        if out is None or not wanted:
            return
        for path in sorted(out.glob("**/memory/*-at-*-for-*.bin")):
            named = MEMORY_NAME.match(path.name)
            if not named:
                continue
            key = (int(named.group("base"), 16), int(named.group("size"), 16), named.group("name").lower())
            at = wanted.pop(key, None)
            if at is not None:
                base, size, name, _, program = self.modules[at]
                self.modules[at] = (base, size, name, path, program)

    def _read_report(self, report: Path) -> None:
        program = None
        have = {(base, name.lower()) for base, size, name, path, _ in self.modules}
        for line in report.read_text(encoding="utf-8", errors="replace").splitlines():
            head = re.match(r"^(\S+) \(([0-9a-f]{8})\)\s*$", line)
            if head:
                program = head.group(2)
                continue
            row = re.match(r"^\s+([0-9a-f]{8})\s+(\d+)\s+(\S+)\s+(\S.*)$", line)
            if row and program:
                base, size, name = int(row.group(1), 16), int(row.group(2)), row.group(3)
                if (base, name.lower()) not in have:
                    have.add((base, name.lower()))
                    self.modules.append((base, size, name, None, program))
            elif line.startswith("=="):
                program = None

    def module_at(self, address: int):
        best = None
        for module in self.modules:
            base, size, name, path, program = module
            if base <= address < base + size:
                if path is not None and program == self.image.program:
                    return module
                if best is None or (path is not None and best[3] is None):
                    best = module
        return best

    def explain(self, address: int):
        """'library!name' or 'library+0x...' for an address in another copied or listed library, or None."""
        module = self.module_at(address & ~1)
        if not module:
            return None
        base, size, name, path, _ = module
        if path is not None:
            if path not in self._images:
                try:
                    self._images[path] = Image(path)
                except (NotAProgram, OSError, struct.error):
                    self._images[path] = None
            other = self._images[path]
            if other is not None:
                label = other.exports.get(address & ~1)
                if label:
                    return "%s!%s" % (name, label)
        return "%s+0x%x" % (name, (address & ~1) - base)
