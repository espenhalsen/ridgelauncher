# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Read memory-map.tsv: what the unit's system said about every stretch of every program's addresses.

The program asks and reads nothing for this file (plan word "map", version 0.2). It exists because
nobody has written down how this unit answers: how it marks the end of a stack, memory that stands
for a device, and views of files; whether a program's image is one piece; where libraries lie.
The rules for reading other programs' memory (decision D-053) were written from public pages on
the platform; this file is what the unit itself says.
"""
from __future__ import annotations

from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path

PAGE = 4096
STATES = {0x1000: "in use", 0x2000: "set aside", 0x10000: "free"}
KINDS_OF_ACCESS = {0x01: "no access", 0x02: "read", 0x04: "read and write", 0x08: "write makes a copy", 0x10: "run",
                   0x20: "run and read", 0x40: "run, read and write", 0x80: "run, write makes a copy"}
MARKS = {0x100: "guard", 0x200: "not cached", 0x400: "0x400"}
TYPES = {0: "-", 0x20000: "private", 0x40000: "view of a file", 0x1000000: "image"}


@dataclass
class Stretch:
    program: str      # id, as written
    name: str
    start: int
    base: int         # where the piece it was set aside with begins
    size: int
    state: int
    protection: int
    kind: int


def read(folder: Path) -> tuple[list[Stretch], list[str]]:
    """The stretches, and the lines about programs that were not asked or could not be opened."""
    stretches, notes = [], []
    for line in (folder / "memory-map.tsv").read_text(encoding="utf-8", errors="replace").splitlines()[1:]:
        cells = line.split("\t")
        if len(cells) == 3:
            notes.append(f"{cells[1]} ({cells[0]}): {cells[2].strip('()')}")
        elif len(cells) >= 9:
            try:
                numbers = [int(cell, 16) for cell in cells[2:9]]
            except ValueError:
                continue
            stretches.append(Stretch(cells[0], cells[1], numbers[0], numbers[1], numbers[2], numbers[3], numbers[4], numbers[6]))
    return stretches, notes


def protection_words(value: int) -> str:
    words = [KINDS_OF_ACCESS.get(value & 0xFF, f"0x{value & 0xFF:02x}")]
    for bit in range(8, 32):
        if value & (1 << bit):
            words.append(MARKS.get(1 << bit, f"mark 0x{1 << bit:x}"))
    return ", ".join(words)


def would_read(s: Stretch) -> bool:
    """The page rule of decision D-053: in use, of an ordinary kind, no mark, not a view of a file."""
    return (s.state == 0x1000 and not s.protection & ~0xFF and (s.protection & 0xFF) in (0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80)
            and s.kind != 0x40000)


def describe(stretches: list[Stretch], notes: list[str]) -> list[str]:
    programs: dict[tuple[str, str], list[Stretch]] = defaultdict(list)
    for s in stretches:
        programs[(s.program, s.name)].append(s)
    lines = [f"{len(programs)} programs answered about, {len(stretches)} stretches"]
    lines += ["  " + note for note in notes]
    if not stretches:
        return lines + ["The system gave no answer about any program."]

    pages, count, where = Counter(), Counter(), defaultdict(set)
    for s in stretches:
        key = (s.state, s.protection if s.state == 0x1000 else 0, s.kind if s.state == 0x1000 else 0)
        pages[key] += s.size // PAGE
        count[key] += 1
        where[key].add(s.program)
    lines += ["", "Every kind of answer, by how many pages it covers:",
              "       pages  stretches  programs  state      protection                      kind"]
    for key, n in pages.most_common():
        state, protection, kind = key
        lines.append(f"  {n:10}  {count[key]:9}  {len(where[key]):8}  {STATES.get(state, f'0x{state:x}'):9}  "
                     f"{protection_words(protection) if state == 0x1000 else '-':30}  {TYPES.get(kind, f'0x{kind:x}')}")
    in_use = [s for s in stretches if s.state == 0x1000]
    readable = sum(s.size for s in in_use if would_read(s)) // PAGE
    lines += ["", f"Of {sum(s.size for s in in_use) // PAGE} pages in use, the rule for reading (in use, an ordinary kind of access, "
              f"no mark, not a view of a file) lets {readable} be read."]

    marked = [s for s in in_use if s.protection & ~0xFF]
    lines += ["", f"Stretches in use that carry a mark: {len(marked)}" + (" (the first 40)" if len(marked) > 40 else "")]
    lines += [f"  {s.name} ({s.program})  {s.start:08x}  {s.size // PAGE} pages  {protection_words(s.protection)}  {TYPES.get(s.kind, hex(s.kind))}"
              for s in marked[:40]]
    views = [s for s in in_use if s.kind == 0x40000]
    lines += ["", f"Views of files: {len(views)} stretches, {sum(s.size for s in views) // PAGE} pages"]
    odd = [s for s in stretches if s.size % PAGE or s.size == 0]
    if odd:
        lines += ["", f"Answers whose size is not a whole number of pages: {len(odd)}, the first at {odd[0].start:08x} in {odd[0].name}"]

    lines += ["", "By program:", "  id        name                      stretches  in use  set aside  marked  lowest in use  highest end"]
    for (ident, name), own in programs.items():
        used = [s for s in own if s.state == 0x1000]
        lines.append(f"  {ident:8}  {name:24}  {len(own):9}  {sum(s.size for s in used) // PAGE:6}  "
                     f"{sum(s.size for s in own if s.state == 0x2000) // PAGE:9}  {sum(s.size for s in used if s.protection & ~0xFF) // PAGE:6}  "
                     f"{min((s.start for s in used), default=0):13x}  {max((s.start + s.size for s in own), default=0):11x}")

    # Is a program's own image one piece, as the rule for "how far a program reaches" assumes?
    lines += ["", "The piece each program's first stretch in use was set aside with (its own image, if the unit counts as we think):"]
    for (ident, name), own in programs.items():
        used = sorted((s for s in own if s.state == 0x1000 and s.start < 0x40000000), key=lambda s: s.start)
        if not used:
            continue
        first = used[0]
        piece = [s for s in own if s.base == first.base and s.base]
        lines.append(f"  {name:24}  first in use at {first.start:x}, set aside at {first.base:x}: "
                     + (f"{sum(s.size for s in piece)} bytes in {len(piece)} stretches" if piece else "the system names no piece"))
    return lines
