# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Read tree.txt, the list of all files on the unit.

From version 0.2 every line ends with the time the entry was last written, as the unit's system
counts time. That makes one list answer three questions: which files an installed package wrote
and when, where the home screen keeps what it knows about installed apps, and what the unit wrote
around a restart. The time is the unit's own; whether it counts in local time or in world time is
not known to us, so it is printed as it stands and compared as it stands.
"""
from __future__ import annotations

from dataclasses import dataclass
from datetime import datetime, timedelta
from pathlib import Path

EPOCH = datetime(1601, 1, 1)


@dataclass
class Entry:
    attributes: int
    size: int
    path: str
    written: datetime | None

    @property
    def is_folder(self) -> bool:
        return bool(self.attributes & 0x10)


def when(text: str) -> datetime | None:
    """The system's count of time (hundreds of nanoseconds since 1601, sixteen hex digits) as a date and time."""
    try:
        value = int(text, 16)
    except ValueError:
        return None
    if value == 0:
        return None
    try:
        return EPOCH + timedelta(microseconds=value // 10)
    except OverflowError:
        return None


def read(folder: Path) -> tuple[list[Entry], list[str]]:
    """The entries of tree.txt, and the lines in it that say where something was left out."""
    entries, notes = [], []
    for line in (folder / "tree.txt").read_text(encoding="utf-8", errors="replace").splitlines()[1:]:
        cells = line.split("\t")
        if len(cells) >= 3 and cells[0] and cells[2].startswith("\\"):
            try:
                entries.append(Entry(int(cells[0], 16), int(cells[1]) if cells[1] else 0, cells[2],
                                     when(cells[3]) if len(cells) > 3 else None))
                continue
            except ValueError:
                pass
        if line.strip():
            notes.append(line.strip())
    return entries, notes


def written_since(entries: list[Entry], since: datetime | None, most: int = 200) -> list[Entry]:
    """Entries last written at or after a time, oldest first; with no time given, the `most` latest ones."""
    timed = sorted((e for e in entries if e.written), key=lambda e: e.written)
    if since is None:
        return timed[-most:]
    return [e for e in timed if e.written >= since]


def describe(entries: list[Entry], notes: list[str], since: datetime | None) -> list[str]:
    timed = [e for e in entries if e.written]
    lines = [f"{len(entries)} entries, {sum(1 for e in entries if e.is_folder)} of them folders; {len(timed)} with a time"]
    if not timed:
        return lines + ["This list has no times: it was written by a version before 0.2."]
    chosen = written_since(entries, since)
    lines.append(f"last written {'at or after ' + since.isoformat(sep=' ') if since else 'most lately'}: {len(chosen)} entries "
                 "(the unit's own count of time, as it stands)")
    for e in chosen:
        lines.append(f"  {e.written.isoformat(sep=' ', timespec='seconds')}  {'folder' if e.is_folder else format(e.size, '>10')}  {e.path}")
    by_top: dict[str, int] = {}
    for e in entries:
        top = "\\" + e.path.lstrip("\\").split("\\")[0]
        by_top[top] = by_top.get(top, 0) + 1
    lines += ["", "Entries below each top folder:"] + [f"  {n:8}  {top}" for top, n in sorted(by_top.items())]
    if notes:
        lines += ["", f"Where the list says it left something out: {len(notes)}"] + ["  " + note for note in notes[:60]]
    return lines
