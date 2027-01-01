# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The flags beside the languages (from version 1.0): drawn here, from their own measures.

A flag stands beside a language in the page's chooser of language (app/qml/Home.qml): on the
button, and in the list. The design system's rule for them (design/ridge-ds/project/README.md,
"Flags"): a flag is a picture of a thing in the world, as the phone's picture is, and has its own
colours; it is drawn flat and square, three to two whatever the country's own measures are, 48 by
32 and never larger, with a thin frame that the page draws, and never without the language's name
or code beside it.

Each flag is defined once, here, on a field of 48 by 32, and everything else is made from that:
the one picture the program's page shows them from (a row of flags, one for each language, in the
order of the list: app/build.py), and the drawings in the design's own pages.

No picture is taken from anywhere. The measures are the countries' own, set to whole pixels on this
small field so that every straight edge is sharp; the colours are the ones the countries publish.
Only the flag of the United Kingdom has edges that are not straight up or across: it is drawn by
asking, for many points inside every pixel, which colour stands there. The flag of Spain is drawn
without its arms, which nobody could make out at this size.

    python flags.py png <out.png> [id ...]     the row of flags as one picture (every flag, or the ones named)
    python flags.py svg <id>                   one flag as a drawing for a page

Only the Python standard library is used.
"""
from __future__ import annotations

import struct
import sys
import zlib

W, H = 48, 32

WHITE = (255, 255, 255)

#: The flags that are made of a ground and rectangles laid over it in order: (left, top, right, bottom, colour), in
#: pixels of the field. A cross is a bar down and a bar across, each written twice where it has an edge of another colour.
RECTS: dict[str, tuple[tuple[int, int, int], list[tuple[int, int, int, int, tuple[int, int, int]]]]] = {
    # Norway: red, a blue cross with a white edge. Its own measures are 6-1-2-1-12 by 6-1-2-1-6; the fly is the longer here.
    "no": ((186, 12, 47), [(12, 0, 20, H, WHITE), (0, 12, W, 20, WHITE), (14, 0, 18, H, (0, 32, 91)), (0, 14, W, 18, (0, 32, 91))]),
    # Sweden: blue, a yellow cross. 5-2-9 by 4-2-4.
    "se": ((0, 106, 167), [(15, 0, 21, H, (254, 204, 2)), (0, 13, W, 19, (254, 204, 2))]),
    # Denmark: red, a white cross. 12-4-21 by 12-4-12.
    "dk": ((200, 16, 46), [(14, 0, 18, H, WHITE), (0, 14, W, 18, WHITE)]),
    # Finland: white, a blue cross. 5-3-10 by 4-3-4.
    "fi": (WHITE, [(13, 0, 21, H, (0, 47, 108)), (0, 12, W, 20, (0, 47, 108))]),
    # Germany: black, red, gold, across.
    "de": ((0, 0, 0), [(0, 11, W, 21, (221, 0, 0)), (0, 21, W, H, (255, 204, 0))]),
    # The Netherlands: red, white, blue, across.
    "nl": ((174, 28, 40), [(0, 11, W, 21, WHITE), (0, 21, W, H, (33, 70, 139))]),
    # France: blue, white, red, down.
    "fr": ((0, 85, 164), [(16, 0, 32, H, WHITE), (32, 0, W, H, (239, 65, 53))]),
    # Italy: green, white, red, down.
    "it": ((0, 146, 70), [(16, 0, 32, H, WHITE), (32, 0, W, H, (206, 43, 55))]),
    # Spain: red, yellow, red, the yellow twice as high as each red.
    "es": ((170, 21, 27), [(0, 8, W, 24, (241, 191, 0))]),
}

#: The flag of the United Kingdom: its colours, and its measures as parts of the field's height.
GB_BLUE, GB_RED = (1, 33, 105), (200, 16, 46)
GB_CROSS_WHITE = 10      # the upright cross with its white edge, in pixels
GB_CROSS_RED = 6
GB_SLANT_WHITE = H / 5   # the white slanting cross
GB_SLANT_RED = H / 15    # the red slanting cross: this wide, and on one side of the middle line only
GB_SAMPLES = 8           # points asked along each side of a pixel

NAMES = ("gb", *RECTS)


def _gb_at(x: float, y: float) -> tuple[int, int, int]:
    """The colour of the flag of the United Kingdom at one point of the field."""
    if abs(x - W / 2) <= GB_CROSS_RED / 2 or abs(y - H / 2) <= GB_CROSS_RED / 2:
        return GB_RED
    if abs(x - W / 2) <= GB_CROSS_WHITE / 2 or abs(y - H / 2) <= GB_CROSS_WHITE / 2:
        return WHITE
    long = (W * W + H * H) ** 0.5
    falling = (H * x - W * y) / long           # how far the point lies from the line from the upper left corner to the lower right
    rising = (H * x + W * y - W * H) / long    # and from the line from the lower left corner to the upper right
    left, upper = x < W / 2, y < H / 2
    # The red slanting cross lies beside the middle line and on one side of it: under the line in the upper left quarter,
    # over it in the lower right; left of it in the upper right quarter, right of it in the lower left. (The broad white
    # stands uppermost at the hoist.)
    if left == upper:
        red = 0 <= (-falling if upper else falling) <= GB_SLANT_RED
    else:
        red = 0 <= (-rising if upper else rising) <= GB_SLANT_RED
    if red:
        return GB_RED
    if abs(falling) <= GB_SLANT_WHITE / 2 or abs(rising) <= GB_SLANT_WHITE / 2:
        return WHITE
    return GB_BLUE


def pixels(name: str) -> list[list[tuple[int, int, int]]]:
    """One flag as H rows of W colours."""
    if name == "gb":
        rows = []
        n = GB_SAMPLES
        for y in range(H):
            row = []
            for x in range(W):
                total = [0, 0, 0]
                for j in range(n):
                    for i in range(n):
                        colour = _gb_at(x + (i + 0.5) / n, y + (j + 0.5) / n)
                        total[0] += colour[0]
                        total[1] += colour[1]
                        total[2] += colour[2]
                row.append(tuple(round(part / (n * n)) for part in total))
            rows.append(row)
        return rows
    if name not in RECTS:
        raise KeyError(f"no flag is drawn for '{name}': app/flags.py has {', '.join(NAMES)}")
    ground, layers = RECTS[name]
    rows = [[ground] * W for _ in range(H)]
    for left, top, right, bottom, colour in layers:
        if not (0 <= left < right <= W and 0 <= top < bottom <= H):
            raise AssertionError(f"a part of the flag '{name}' lies outside its field")
        for y in range(top, bottom):
            rows[y][left:right] = [colour] * (right - left)
    return rows


def _chunk(kind: bytes, body: bytes) -> bytes:
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)


def sheet(names: list[str] | tuple[str, ...]) -> bytes:
    """The flags named, side by side in that order, as one picture: a PNG with nothing see-through in it."""
    drawn = [pixels(name) for name in names]
    raw = bytearray()
    for y in range(H):
        raw.append(0)
        for flag in drawn:
            for colour in flag[y]:
                raw += bytes((*colour, 255))
    head = struct.pack(">IIBBBBB", W * len(drawn), H, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", head) + _chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + _chunk(b"IEND", b"")


def _hex(colour: tuple[int, int, int]) -> str:
    return "#%02x%02x%02x" % colour


def svg(name: str, mark: str = "") -> str:
    """One flag as a drawing for a page of the design: the same measures, said to a browser. `mark` is put into the one
    name the drawing of the United Kingdom's flag needs, so that two of them on one page do not share it."""
    head = f'<svg viewBox="0 0 {W} {H}" width="{W}" height="{H}" aria-hidden="true" style="display: block">'
    if name == "gb":
        clip = f"flag-gb-{mark}" if mark else "flag-gb"
        half_w, half_h = W // 2, H // 2
        slant = f"M0,0 L{W},{H} M{W},0 L0,{H}"
        cross = f"M{half_w},0 v{H} M0,{half_h} h{W}"
        # The four triangles in which the red slanting cross is seen: one in each quarter, on its side of the middle line.
        seen = f"M{half_w},{half_h} h{half_w} v{half_h} z v{half_h} h-{half_w} z h-{half_w} v-{half_h} z v-{half_h} h{half_w} z"
        return (head + f'<clipPath id="{clip}"><path d="{seen}"></path></clipPath>'
                f'<rect x="0" y="0" width="{W}" height="{H}" fill="{_hex(GB_BLUE)}"></rect>'
                f'<path d="{slant}" stroke="{_hex(WHITE)}" stroke-width="{GB_SLANT_WHITE:g}"></path>'
                f'<path d="{slant}" clip-path="url(#{clip})" stroke="{_hex(GB_RED)}" stroke-width="{2 * GB_SLANT_RED:.2f}"></path>'
                f'<path d="{cross}" stroke="{_hex(WHITE)}" stroke-width="{GB_CROSS_WHITE}"></path>'
                f'<path d="{cross}" stroke="{_hex(GB_RED)}" stroke-width="{GB_CROSS_RED}"></path></svg>')
    if name not in RECTS:
        raise KeyError(f"no flag is drawn for '{name}': app/flags.py has {', '.join(NAMES)}")
    ground, layers = RECTS[name]
    body = f'<rect x="0" y="0" width="{W}" height="{H}" fill="{_hex(ground)}"></rect>'
    for left, top, right, bottom, colour in layers:
        body += f'<rect x="{left}" y="{top}" width="{right - left}" height="{bottom - top}" fill="{_hex(colour)}"></rect>'
    return head + body + "</svg>"


def main(argv: list[str]) -> int:
    if len(argv) >= 2 and argv[0] == "png":
        with open(argv[1], "wb") as handle:
            handle.write(sheet(argv[2:] or NAMES))
        return 0
    if len(argv) == 2 and argv[0] == "svg":
        sys.stdout.write(svg(argv[1]) + "\n")
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
