# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The VBF container: a text header followed by framed binary blocks.

Layout::

    vbf_version = 2.5;
    header {
        name = value;
        ...
    }<block><block>...

Each block is ``>I start address``, ``>I length``, the data, ``>H CRC-16``.
The header field ``file_checksum`` is a CRC-32 over everything after the
closing brace of the header.

The reader is generic: it parses any header in this grammar, including the
nested lists and ``//`` comments found in manufacturer files, and it works on
memory-mapped files so that large files can be inspected.
"""

import re
import struct
from dataclasses import dataclass, field
from typing import List, Optional, Tuple

from .checksums import crc16, crc32

MAX_HEADER_BYTES = 1 << 20
FRAME_HEAD = 8
FRAME_TAIL = 2
FRAME_OVERHEAD = FRAME_HEAD + FRAME_TAIL
NEWLINE = "\r\n"
INDENT = "    "


class VbfError(ValueError):
    """The input is not a well-formed container."""


@dataclass(frozen=True)
class Ident:
    """A bare word in a header, such as ``DATA``."""

    name: str

    def __str__(self):
        return self.name


@dataclass(frozen=True)
class Hex:
    """An integer written as fixed-width upper-case hex, such as ``0x1201``."""

    value: int
    digits: int = 0

    def __str__(self):
        return "0x%0*X" % (self.digits, self.value)

    def __int__(self):
        return self.value


@dataclass
class VbfHeader:
    version: str
    fields: List[Tuple[str, object]] = field(default_factory=list)
    end: int = 0

    def get(self, name, default=None):
        for key, value in self.fields:
            if key == name:
                return value
        return default

    def get_int(self, name, default=None):
        value = self.get(name)
        if value is None:
            return default
        if isinstance(value, Hex):
            return value.value
        if isinstance(value, int):
            return value
        raise VbfError("header field %s is not a number" % name)

    def get_text(self, name, default=None):
        value = self.get(name)
        return default if value is None else str(value)


@dataclass(frozen=True)
class Block:
    index: int
    start_address: int
    length: int
    data_offset: int
    stored_crc16: int

    @property
    def end(self):
        return self.data_offset + self.length + FRAME_TAIL


@dataclass
class Container:
    header: VbfHeader
    blocks: List[Block]
    raw: object

    def data(self, index):
        block = self.blocks[index]
        return memoryview(self.raw)[block.data_offset:block.data_offset + block.length]

    @property
    def body(self):
        return memoryview(self.raw)[self.header.end:]


# --------------------------------------------------------------------------
# Reading
# --------------------------------------------------------------------------

def find_header_end(raw):
    """Return the offset just past the brace that closes ``header { ... }``.

    Braces inside strings and after ``//`` do not count.
    """
    limit = min(len(raw), MAX_HEADER_BYTES)
    depth = 0
    opened = False
    i = 0
    view = memoryview(raw)
    while i < limit:
        c = view[i]
        if c == 0x22:  # string
            i += 1
            while i < limit and view[i] != 0x22:
                i += 1
        elif c == 0x2F and i + 1 < limit and view[i + 1] == 0x2F:  # // comment
            while i < limit and view[i] != 0x0A:
                i += 1
        elif c == 0x7B:
            depth += 1
            opened = True
        elif c == 0x7D:
            depth -= 1
            if depth < 0:
                raise VbfError("unbalanced closing brace at offset %d" % i)
            if opened and depth == 0:
                return i + 1
        i += 1
    raise VbfError("no complete header found in the first %d bytes" % limit)


_TOKEN = re.compile(
    r"""
    (?P<space>\s+)
  | (?P<comment>//[^\n]*)
  | (?P<string>"[^"]*")
  | (?P<punct>[{}=;,])
  | (?P<word>[^\s{}=;,"]+)
    """,
    re.VERBOSE,
)


def _tokens(text):
    pos = 0
    while pos < len(text):
        match = _TOKEN.match(text, pos)
        if not match:
            raise VbfError("unexpected character %r in header at offset %d" % (text[pos], pos))
        pos = match.end()
        kind = match.lastgroup
        if kind in ("space", "comment"):
            continue
        yield kind, match.group(kind)


def _scalar(word):
    if re.fullmatch(r"0[xX][0-9A-Fa-f]+", word):
        return Hex(int(word, 16), len(word) - 2)
    if re.fullmatch(r"\d+", word):
        return int(word)
    return Ident(word)


class _Parser:
    def __init__(self, text):
        self.items = list(_tokens(text))
        self.pos = 0

    def peek(self):
        return self.items[self.pos] if self.pos < len(self.items) else (None, None)

    def take(self, kind=None, text=None):
        got_kind, got_text = self.peek()
        if got_kind is None:
            raise VbfError("header ends unexpectedly")
        if kind is not None and got_kind != kind or text is not None and got_text != text:
            raise VbfError("expected %s but found %r" % (text or kind, got_text))
        self.pos += 1
        return got_text

    def value(self):
        kind, text = self.peek()
        if kind == "string":
            self.pos += 1
            return text[1:-1]
        if kind == "word":
            self.pos += 1
            return _scalar(text)
        if kind == "punct" and text == "{":
            self.pos += 1
            items = []
            while self.peek() != ("punct", "}"):
                items.append(self.value())
                if self.peek() == ("punct", ","):
                    self.pos += 1
            self.take("punct", "}")
            return items
        raise VbfError("expected a value but found %r" % text)


def parse_header_text(text):
    """Parse header text up to and including its closing brace."""
    parser = _Parser(text)
    parser.take("word", "vbf_version")
    parser.take("punct", "=")
    version = parser.take("word")
    parser.take("punct", ";")
    parser.take("word", "header")
    parser.take("punct", "{")
    fields = []
    while parser.peek() != ("punct", "}"):
        name = parser.take("word")
        parser.take("punct", "=")
        fields.append((name, parser.value()))
        parser.take("punct", ";")
    parser.take("punct", "}")
    return VbfHeader(version=version, fields=fields)


def read_blocks(raw, body_start):
    blocks = []
    pos = body_start
    size = len(raw)
    view = memoryview(raw)
    while pos < size:
        if pos + FRAME_HEAD > size:
            raise VbfError("truncated block header at offset %d" % pos)
        start, length = struct.unpack(">II", view[pos:pos + FRAME_HEAD])
        data_offset = pos + FRAME_HEAD
        if data_offset + length + FRAME_TAIL > size:
            raise VbfError(
                "block %d at offset %d claims %d bytes, past the end of the file"
                % (len(blocks), pos, length)
            )
        (stored,) = struct.unpack(">H", view[data_offset + length:data_offset + length + FRAME_TAIL])
        blocks.append(Block(len(blocks), start, length, data_offset, stored))
        pos = data_offset + length + FRAME_TAIL
    return blocks


def parse_container(raw):
    end = find_header_end(raw)
    try:
        text = bytes(memoryview(raw)[:end]).decode("ascii")
    except UnicodeDecodeError as exc:
        raise VbfError("header is not ASCII: %s" % exc)
    header = parse_header_text(text)
    header.end = end
    return Container(header=header, blocks=read_blocks(raw, end), raw=raw)


@dataclass(frozen=True)
class Finding:
    level: str  # "error", "warning" or "info"
    text: str

    def __str__(self):
        return "%s: %s" % (self.level, self.text)


#: data_format_identifier of a package whose blocks are packed (see lzss.py).
FORMAT_PACKED = 0x10
#: A packed block is unpacked to check its CRC-16 only up to this many packed bytes: the
#: unpacking is done in plain Python, and a manufacturer's package holds blocks of gigabytes.
UNPACK_TO_CHECK = 1 << 20


def check_container(container, check_blocks=True):
    """Check the body CRC-32 and, optionally, every block CRC-16.

    In a packed package the CRC-16 of a block is taken over its unpacked bytes
    (verified by us on a manufacturer's package). Small blocks are unpacked
    and checked; for large ones a note says that they were not.
    """
    from .lzss import PackingError, unpack
    packed = container.header.get_int("data_format_identifier") == FORMAT_PACKED
    findings = []
    declared = container.header.get_int("file_checksum")
    if declared is None:
        findings.append(Finding("warning", "header has no file_checksum"))
    else:
        actual = crc32(container.body)
        if actual != declared:
            findings.append(
                Finding("error", "file_checksum is 0x%08X but the body gives 0x%08X" % (declared, actual))
            )
    if check_blocks:
        left_out = [block for block in container.blocks if packed and block.length > UNPACK_TO_CHECK]
        if left_out:
            findings.append(Finding("info", "%d packed blocks of %d bytes in all are too large to unpack here; "
                                    "their own CRC-16 was not checked (the CRC-32 of the whole body covers them)"
                                    % (len(left_out), sum(block.length for block in left_out))))
        for block in container.blocks:
            if block in left_out:
                continue
            data = container.data(block.index)
            if packed:
                try:
                    data = unpack(data, limit=64 * UNPACK_TO_CHECK)
                except PackingError as exc:
                    findings.append(Finding("error", "block %d cannot be unpacked: %s" % (block.index, exc)))
                    continue
            actual = crc16(data)
            if actual != block.stored_crc16:
                findings.append(
                    Finding(
                        "error",
                        "block %d stores CRC-16 0x%04X but its data gives 0x%04X"
                        % (block.index, block.stored_crc16, actual),
                    )
                )
    return findings


# --------------------------------------------------------------------------
# Writing
# --------------------------------------------------------------------------

def _render_value(value, depth):
    if isinstance(value, str):
        return '"%s"' % value
    if isinstance(value, (list, tuple)):
        inner = INDENT * (depth + 1)
        rows = ("," + NEWLINE + inner).join(_render_value(v, depth + 1) for v in value)
        return "{" + NEWLINE + inner + rows + NEWLINE + INDENT * depth + "}"
    return str(value)


def render_header(fields, version="2.5"):
    """Render header text. It ends at the closing brace, with no newline after it."""
    lines = ["vbf_version = %s;" % version, "header {"]
    for name, value in fields:
        lines.append("%s%s = %s;" % (INDENT, name, _render_value(value, 1)))
    return NEWLINE.join(lines) + NEWLINE + "}"


def frame(data, start_address=0):
    if len(data) > 0xFFFFFFFF:
        raise VbfError("block data is larger than a 32-bit length can describe")
    return struct.pack(">II", start_address, len(data)) + bytes(data) + struct.pack(">H", crc16(data))
