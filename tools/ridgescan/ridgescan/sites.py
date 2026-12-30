# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The places in the unit's software that fix the size of the phone picture.

Each entry says which program it concerns, which constants have to turn up
together, and how close. The constants are facts about the older hardware
generation, taken from a public description of it; see
research_notes/Full-screen method and app platform/source-review-2026-12-25.md.
Nothing here is known to hold for the software of our car. Finding out is the
point: `ridgescan sites` runs these against what was copied from the unit and
shows, entry by entry, whether the same shapes are there.
"""
from __future__ import annotations

from dataclasses import dataclass, field

from . import arm

STOCK_W, STOCK_H, STOCK_Y = 748, 480, 424
FULL_H, FULL_Y = 856, 56          # the area between the car's two bars, as the car gives it (test T-0013)
STREAM_BYTES = 460_800            # the buffer one stock picture is allowed to take
PICTURE_BYTES = STOCK_W * STOCK_H * 3


@dataclass(frozen=True)
class Site:
    key: str
    program: str                  # file or loaded program it belongs to, compared without case
    what: str
    values: tuple[int, ...] = ()  # constants that must be used close together
    within: int = 0               # bytes
    words: tuple[int, ...] = ()   # 32-bit data words, anywhere
    pairs: tuple[tuple[int, int], ...] = ()
    texts: tuple[str, ...] = ()
    full: str = ""                # what it becomes for a full-height picture, in words


SITES = (
    Site("phone-start-area", "DiPO.exe", "the picture area the phone client starts with: height and top edge",
         values=(STOCK_H, STOCK_Y), within=64, full=f"height {FULL_H}, top {FULL_Y}"),
    Site("phone-asked-size", "DiPO.exe", "the width and height the phone is asked to draw",
         values=(STOCK_W, STOCK_H), within=32, full=f"{STOCK_W} x {FULL_H}"),
    Site("phone-physical-size", "DiPO.exe", "the physical size told to the phone, in millimetres",
         values=(134, 86), within=32, full=f"134 x {round(86 * FULL_H / STOCK_H)}, so that pixels stay square"),
    Site("phone-touch-area", "DiPO.exe", "the touch area: top edge 462, width and height",
         values=(462, STOCK_W, STOCK_H), within=80, full=f"top {FULL_Y}, height {FULL_H}"),
    Site("client-buffer", "DipoClient.dll", "the picture buffer between the phone client and the video chain",
         values=(0x70000, 0x800), within=16, words=(STREAM_BYTES + 24,), full="2 MiB, plus the 24-byte header"),
    Site("source-format", "DipoSourceFilter.dll", "the picture format announced to the decoder: bytes and height",
         values=(0x104000, 0x2F80), within=16, full=f"{STOCK_W} x {FULL_H} x 3 bytes"),
    Site("source-height", "DipoSourceFilter.dll", "the height in the same format", values=(STOCK_H,), within=0,
         full=str(FULL_H)),
    Site("source-buffer", "DipoSourceFilter.dll", "the largest sample taken and its buffer",
         words=(STREAM_BYTES, STREAM_BYTES + 24), full="2 MiB"),
    Site("decoder-width", "DecoderFilterH264.dll", "where the decoder is told the width of the stream",
         values=(STOCK_W,), within=0, full="a 748-wide stream announced as 960 wide"),
    Site("renderer-limit", "DTDVideoRenderer.dll", "the largest frame the renderer accepts",
         values=(0x1C0000, 0x2000), within=16, full="3 MiB"),
    Site("window-call", "HMIManager.exe", "the call that places the video window: top edge 414 and height",
         values=(414, STOCK_H), within=24, full=f"top {FULL_Y}, height {FULL_H}"),
    Site("window-texts", "HMIManager.exe", "the sizes of the phone screens as text",
         texts=("748x480", "768x592"), full=f"748x{FULL_H} and 768x{FULL_H}"),
    Site("layout-records", "layoutCreators.dat", "the screen layouts: sizes stored as height then width",
         pairs=((STOCK_H, STOCK_W), (592, 768)), full=f"{FULL_H} in place of 480 and 592"),
)


@dataclass
class Finding:
    site: Site
    groups: list[list[arm.Use]] = field(default_factory=list)   # constants found together
    words: dict[int, list[int]] = field(default_factory=dict)
    pairs: dict[tuple[int, int], list[int]] = field(default_factory=dict)
    texts: dict[str, list[int]] = field(default_factory=dict)

    @property
    def found(self) -> bool:
        if self.site.values and not self.groups:
            return False
        if any(not hits for hits in self.words.values()):
            return False
        if any(not hits for hits in self.pairs.values()):
            return False
        if any(not hits for hits in self.texts.values()):
            return False
        return True


def look(site: Site, data: bytes) -> Finding:
    """Search one program's bytes for one site."""
    finding = Finding(site)
    if site.values:
        uses = arm.scan(data, set(site.values), words=False)
        if site.within:
            finding.groups = arm.together(uses, list(site.values), site.within)
        else:
            finding.groups = [[use] for use in uses]
    if site.words:
        uses = arm.scan(data, set(site.words), arm=True, thumb=True, words=True)
        for word in site.words:
            finding.words[word] = [use.offset for use in uses if use.value == word]
    for pair in site.pairs:
        finding.pairs[pair] = arm.pairs(data, *pair)
    for text in site.texts:
        finding.texts[text] = arm.text16(data, text)
    return finding


def describe(finding: Finding, limit: int = 6) -> list[str]:
    site = finding.site
    lines = [f"{'FOUND    ' if finding.found else 'not found'}  {site.key}: {site.what}"]
    for group in finding.groups[:limit]:
        lines.append("    " + "  |  ".join(str(use) for use in group))
    if len(finding.groups) > limit:
        lines.append(f"    ... and {len(finding.groups) - limit} more places")
    for word, hits in finding.words.items():
        lines.append(f"    number {word:#x} ({word}): {len(hits)} places" + "".join(f" {h:#x}" for h in hits[:limit]))
    for pair, hits in finding.pairs.items():
        lines.append(f"    size {pair[1]} x {pair[0]}: {len(hits)} places" + "".join(f" {h:#x}" for h in hits[:limit]))
    for text, hits in finding.texts.items():
        lines.append(f"    text {text!r}: {len(hits)} places" + "".join(f" {h:#x}" for h in hits[:limit]))
    if site.full:
        lines.append(f"    for full height: {site.full}")
    return lines
