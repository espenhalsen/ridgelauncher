# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Render the Halsen Utvikling mark, which is also the Ridgelauncher mark.

The mark is defined once, here, as rectangles on a 216-unit square. Everything
else (the SVG file, the app icons, the previews) is generated from this
definition, so there is one source for its geometry.

    python render_mark.py svg  <out.svg>
    python render_mark.py png  <out.png> --size 176 --pad 0.2 --ink ffffff [--ground 020617]
    python render_mark.py check <original.png> [--dx 16 --dy 17]

Only the Python standard library is used.
"""
from __future__ import annotations

import argparse
import struct
import sys
import zlib

# The mark on its own 216 x 216 square. Measured from the owner's 250 x 250
# originals on 2026-12-25 (see README.md beside this file).
SIDE = 216
ARM = (85, 131)          # the two edges of the centre column and the centre row
STEP = (43, 85)          # the block in the upper left quadrant
HOLE = (88, 128)         # the open square in the middle

#: The mark as rectangles (x0, y0, x1, y1) that touch but never overlap, so the
#: coverage of a pixel is simply the sum over them.
RECTS = (
    (ARM[0], 0, ARM[1], ARM[0]),                                # upper arm
    (ARM[0], ARM[1], ARM[1], SIDE),                             # lower arm
    (0, ARM[0], HOLE[0], ARM[1]),                               # left arm, up to the hole
    (HOLE[1], ARM[0], SIDE, ARM[1]),                            # right arm, from the hole
    (HOLE[0], ARM[0], HOLE[1], HOLE[0]),                        # frame above the hole
    (HOLE[0], HOLE[1], HOLE[1], ARM[1]),                        # frame below the hole
    (STEP[0], STEP[0], STEP[1], STEP[1]),                       # upper left block
    (SIDE - STEP[1], SIDE - STEP[1], SIDE - STEP[0], SIDE - STEP[0]),  # lower right block
)
#: Area of the mark in square units; a guard against a slip in RECTS.
AREA = 19684

#: The same outline as one SVG path: outer contour, then the hole.
PATH = (
    "M85 0H131V85H216V131H173V173H131V216H85V131H0V85H43V43H85Z"
    "M88 88V128H128V88Z"
)


def svg(label: str = "Ridgelauncher") -> str:
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {SIDE} {SIDE}" role="img" aria-label="{label}">'
        f'<path fill="currentColor" fill-rule="evenodd" d="{PATH}"/></svg>\n'
    )


def _span(lo: float, hi: float, cell: int) -> float:
    """How much of the unit cell [cell, cell + 1) the interval [lo, hi) covers."""
    return max(0.0, min(hi, cell + 1) - max(lo, cell))


def coverage(size: int, pad: float = 0.0, dx: float = 0.0, dy: float = 0.0, scale: float | None = None):
    """Coverage of every pixel, 0.0 to 1.0, for a size x size picture.

    pad is the empty margin on each side as a fraction of the picture's side.
    With scale given, the mark is drawn at that many pixels per unit and moved
    by (dx, dy) instead; that is what the check against an original uses.
    """
    if scale is None:
        scale = size * (1.0 - 2.0 * pad) / SIDE
        dx = dy = size * pad
    if sum((x1 - x0) * (y1 - y0) for x0, y0, x1, y1 in RECTS) != AREA:
        raise AssertionError("RECTS no longer describes the mark")
    grid = [[0.0] * size for _ in range(size)]
    for rect in RECTS:
        x0, y0, x1, y1 = (rect[0] * scale + dx, rect[1] * scale + dy, rect[2] * scale + dx, rect[3] * scale + dy)
        for y in range(max(0, int(y0)), min(size, int(y1) + 1)):
            cy = _span(y0, y1, y)
            if cy <= 0.0:
                continue
            row = grid[y]
            for x in range(max(0, int(x0)), min(size, int(x1) + 1)):
                cx = _span(x0, x1, x)
                if cx > 0.0:
                    row[x] = min(1.0, row[x] + cx * cy)
    return grid


def _chunk(kind: bytes, body: bytes) -> bytes:
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)


def png(size: int, ink: tuple[int, int, int], pad: float = 0.0, ground: tuple[int, int, int] | None = None) -> bytes:
    """An RGBA PNG of the mark. Without a ground the background is transparent."""
    grid = coverage(size, pad)
    raw = bytearray()
    for row in grid:
        raw.append(0)
        for a in row:
            if ground is None:
                raw += bytes((*ink, round(a * 255)))
            else:
                raw += bytes((*(round(g + (i - g) * a) for i, g in zip(ink, ground)), 255))
    head = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", head) + _chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + _chunk(b"IEND", b"")


def read_alpha(path: str):
    """Width, height and alpha rows of an 8-bit, non-interlaced PNG."""
    with open(path, "rb") as handle:
        data = handle.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG file")
    pos, idat, info = 8, b"", None
    while pos < len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        if kind == b"IHDR":
            info = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            idat += body
        pos += 12 + length
    width, height, depth, colour, _, _, interlace = info
    if depth != 8 or interlace != 0 or colour not in (4, 6):
        raise ValueError("only 8-bit PNG files with an alpha channel are read")
    channels = 2 if colour == 4 else 4
    raw, stride = zlib.decompress(idat), width * channels
    rows, prev, i = [], bytearray(stride), 0
    for _ in range(height):
        kind, line = raw[i], bytearray(raw[i + 1:i + 1 + stride])
        i += 1 + stride
        for x in range(stride):
            a = line[x - channels] if x >= channels else 0
            b = prev[x]
            c = prev[x - channels] if x >= channels else 0
            if kind == 1:
                line[x] = (line[x] + a) & 255
            elif kind == 2:
                line[x] = (line[x] + b) & 255
            elif kind == 3:
                line[x] = (line[x] + ((a + b) >> 1)) & 255
            elif kind == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append([line[x * channels + channels - 1] for x in range(width)])
        prev = line
    return width, height, rows


def check(path: str, dx: float, dy: float) -> tuple[int, int, int]:
    """Compare the definition with an original picture, pixel by pixel.

    Returns (pixels, differing pixels, largest difference in alpha steps), where
    a pixel differs when its alpha is more than 64 steps away.
    """
    width, height, rows = read_alpha(path)
    if width != height:
        raise ValueError("the original is not square")
    ours = coverage(width, dx=dx, dy=dy, scale=1.0)
    differing = worst = 0
    for y in range(height):
        for x in range(width):
            gap = abs(round(ours[y][x] * 255) - rows[y][x])
            worst = max(worst, gap)
            differing += gap > 64
    return width * height, differing, worst


def _rgb(text: str) -> tuple[int, int, int]:
    text = text.lstrip("#")
    if len(text) != 6:
        raise argparse.ArgumentTypeError("a colour is six hex digits, for example ffffff")
    return tuple(int(text[i:i + 2], 16) for i in (0, 2, 4))


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    one = sub.add_parser("svg")
    one.add_argument("out")
    two = sub.add_parser("png")
    two.add_argument("out")
    two.add_argument("--size", type=int, required=True)
    two.add_argument("--pad", type=float, default=0.0)
    two.add_argument("--ink", type=_rgb, default=(255, 255, 255))
    two.add_argument("--ground", type=_rgb)
    three = sub.add_parser("check")
    three.add_argument("original")
    three.add_argument("--dx", type=float, default=16.0)
    three.add_argument("--dy", type=float, default=17.0)
    args = parser.parse_args(argv)
    if args.command == "svg":
        with open(args.out, "w", encoding="utf-8", newline="\n") as handle:
            handle.write(svg())
    elif args.command == "png":
        if not 0.0 <= args.pad < 0.5:
            parser.error("--pad is a fraction of the side, from 0 up to but not including 0.5")
        with open(args.out, "wb") as handle:
            handle.write(png(args.size, args.ink, args.pad, args.ground))
    else:
        pixels, differing, worst = check(args.original, args.dx, args.dy)
        print(f"{pixels} pixels, {differing} differ by more than 64 alpha steps, largest difference {worst}")
        return 1 if differing > pixels // 200 else 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
