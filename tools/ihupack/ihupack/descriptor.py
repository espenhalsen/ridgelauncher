# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The install descriptor carried in block 0 of a DATA package.

Block 0 is text shaped like a second header. Its ``description`` list holds a
banner row followed by one long comma-separated string cut into 76-character
rows. The string starts with a summary (``M``, ``Z``, ``W``, ``V``) and then
describes modules (``S N B L A C P``), each followed by its file records
(``F a l i``).

Building always emits one file per module, which is what the published
method uses. Parsing is tolerant: it accepts several files per module, an
empty destination and unknown keys, so that manufacturer packages can be read.
"""

from dataclasses import dataclass, field
from typing import Dict, List, Tuple

from .vbf import Hex, Ident, VbfError, parse_header_text, render_header

BANNER = "SPA_PPLICATION  "
ROW_WIDTH = 76
SW_TYPE_CDDB = 0x46
DEFAULT_BLOCK_NAME = "CDDB"
DEFAULT_SUB_VERSION = "001"
DEFAULT_STAMP = "0103110F1400"

#: Software types named by the published description, and what the installer
#: is said to do with them.
SW_TYPES = {
    0x02: ("unnamed", "written as files"),
    0x16: ("LocalConfig", "fixed destination"),
    0x1B: ("zip archive", "written as files"),
    0x1D: ("PstBuildSignalDB", "fixed destination"),
    0x2B: ("TrafficInfo", "fixed destination"),
    0x2C: ("raw image", "sector write"),
    0x2D: ("version file", "written as files"),
    0x46: ("Gracenote CDDB", "written as files"),
}


@dataclass(frozen=True)
class FileRecord:
    name: str
    offset: int
    length: int
    index: int = 0


@dataclass(frozen=True)
class Module:
    sw_type: int
    file_count: int
    block_name: str
    length: int
    address: int
    crc32: int
    path: str
    files: Tuple[FileRecord, ...] = ()
    extra: Tuple[Tuple[str, str], ...] = ()


@dataclass(frozen=True)
class Descriptor:
    banner: str
    summary: Tuple[Tuple[str, str], ...]
    modules: Tuple[Module, ...]

    def summary_value(self, key, default=None):
        for name, value in self.summary:
            if name == key:
                return value
        return default


# --------------------------------------------------------------------------
# Building
# --------------------------------------------------------------------------

def descriptor_text(entries, destination, sub_version=DEFAULT_SUB_VERSION, stamp=DEFAULT_STAMP,
                    block_name=DEFAULT_BLOCK_NAME, sw_type=SW_TYPE_CDDB):
    """Return the comma-separated descriptor string.

    ``entries`` is a list of ``(name, length, crc32, offset)``, one per file.
    """
    # The count of modules is written as the unit reads it: two HEXADECIMAL digits. The unit's installer takes the
    # number after "M=" in base 16, as it takes every other number of this text, and then looks for that many module
    # records, giving the whole file up at the first one it does not find (verified by us on 2027-01-01, by reading our
    # copy of the unit's own installer). Until that day this tool wrote the count in decimal, which is the same two
    # signs for up to nine files, and every package before version 1.0.0 had nine or fewer. The package of version
    # 1.0.0, the first with ten files, said "M=10": the unit looked for sixteen modules and answered that it could not
    # read the file (test T-0024).
    if not 1 <= len(entries) <= 0xFF:
        raise VbfError("the module count field holds two hexadecimal digits; got %d files" % len(entries))
    total = sum(length for _, length, _, _ in entries)
    if total > 0xFFFFFFFF:
        raise VbfError("total payload is larger than the 32-bit size field")
    parts = ["M=%02X,Z=%08X,W=%s,V=%s" % (len(entries), total, sub_version, stamp)]
    for name, length, checksum, offset in entries:
        parts.append(
            "S=%02X,N=%08X,B=%s,L=%08X,A=%08X,C=%08X,P=%s"
            % (sw_type, 1, block_name, length, 0, checksum, destination)
        )
        parts.append("F=%s,a=%08X,l=%08X,i=%08X" % (name, offset, length, 0))
    return ",".join(parts)


def wrap_rows(text, width=ROW_WIDTH):
    return [text[i:i + width] for i in range(0, len(text), width)]


def block0_bytes(header_fields, text, banner=BANNER, version="2.5"):
    """Render block 0: the header fields with a ``description`` list in front.

    ``file_checksum`` inside block 0 is always written as zero.
    """
    fields = [("description", [banner] + wrap_rows(text))]
    for name, value in header_fields:
        if name == "file_checksum":
            value = Hex(0, 8)
        fields.append((name, value))
    return (render_header(fields, version) + "\r\n").encode("ascii")


# --------------------------------------------------------------------------
# Parsing
# --------------------------------------------------------------------------

_MODULE_KEYS = {"S", "N", "B", "L", "A", "C", "P"}
_FILE_KEYS = {"F", "a", "l", "i"}


def _hex(value, key):
    try:
        return int(value, 16)
    except ValueError:
        raise VbfError("descriptor field %s is not hex: %r" % (key, value))


def parse_descriptor_strings(strings):
    """Parse the ``description`` list of block 0 into a :class:`Descriptor`."""
    if not strings:
        raise VbfError("description list is empty")
    banner = strings[0]
    joined = "".join(strings[1:])
    summary: List[Tuple[str, str]] = []
    modules: List[Dict] = []
    current = None
    current_file = None
    for token in joined.split(","):
        if not token:
            continue
        if "=" not in token:
            raise VbfError("descriptor token without '=': %r" % token)
        key, value = token.split("=", 1)
        if key == "S":
            current = {"S": value, "files": [], "extra": []}
            current_file = None
            modules.append(current)
        elif current is None:
            summary.append((key, value))
        elif key == "F":
            current_file = {"F": value}
            current["files"].append(current_file)
        elif key in _FILE_KEYS and current_file is not None:
            current_file[key] = value
        elif key in _MODULE_KEYS and current_file is None:
            current[key] = value
        else:
            current["extra"].append((key, value))
    built = []
    for raw in modules:
        files = tuple(
            FileRecord(
                name=f["F"],
                offset=_hex(f.get("a", "0"), "a"),
                length=_hex(f.get("l", "0"), "l"),
                index=_hex(f.get("i", "0"), "i"),
            )
            for f in raw["files"]
        )
        built.append(
            Module(
                sw_type=_hex(raw["S"], "S"),
                file_count=_hex(raw.get("N", "0"), "N"),
                block_name=raw.get("B", ""),
                length=_hex(raw.get("L", "0"), "L"),
                address=_hex(raw.get("A", "0"), "A"),
                crc32=_hex(raw.get("C", "0"), "C"),
                path=raw.get("P", ""),
                files=files,
                extra=tuple(raw["extra"]),
            )
        )
    return Descriptor(banner=banner, summary=tuple(summary), modules=tuple(built))


def parse_block0(data):
    """Return ``(header, descriptor)`` for block 0, or raise :class:`VbfError`.

    Raises when block 0 is not descriptor text, which is the normal case for
    packages that are not of the DATA/CDDB kind.
    """
    try:
        text = bytes(data).decode("ascii")
    except UnicodeDecodeError:
        raise VbfError("block 0 is not text")
    stripped = text.rstrip("\r\n")
    header = parse_header_text(stripped)
    strings = header.get("description")
    if not isinstance(strings, list) or not all(isinstance(s, str) for s in strings):
        raise VbfError("block 0 has no description list")
    return header, parse_descriptor_strings(strings)
