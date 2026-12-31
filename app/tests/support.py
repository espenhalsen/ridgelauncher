# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Helpers for the tests: run the PC build, find what it wrote, read its pictures."""
from __future__ import annotations

import re
import struct
import subprocess
import zlib
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PC = REPO / "build" / "app" / "pc" / "ridge-pc.exe"
PCGL = REPO / "build" / "app" / "pcgl" / "ridge-pcgl.exe"   # the unit's drawing code over a stand-in graphics library
UNIT = REPO / "build" / "app" / "unit" / "Ridge.exe"


def unit_code_of(source: str, function: str) -> str:
    """The instructions the compiler made of one function of the program for the unit, as text: read out of the object
    file the unit's build keeps beside the program, with the disassembler of the build's own compiler."""
    import os
    import shutil
    wanted = "llvm-objdump.exe"
    folders = [os.environ.get("RIDGE_LLVM"), r"C:\Program Files\LLVM\bin", str(Path(shutil.which("clang") or "").parent)]
    tool = next((Path(folder) / wanted for folder in folders if folder and (Path(folder) / wanted).exists()), None)
    if tool is None:
        raise AssertionError("the disassembler of the build's compiler was not found")
    made = UNIT.parent / (source.replace("/", "_").rsplit(".", 1)[0] + ".obj")
    text = subprocess.run([str(tool), "-d", "--no-show-raw-insn", str(made)], capture_output=True, text=True, check=True).stdout
    found = re.search(rf"<{re.escape(function)}>:\r?\n(.*?)(?:\r?\n\r?\n|\Z)", text, re.S)
    if not found:
        raise AssertionError(f"{function} was not found in {made.name}")
    return found.group(1)


def run(*args: str, timeout: int = 120, program: Path = PC) -> tuple[int, str, Path | None]:
    """Run the PC build. Returns its exit code, its log and the folder it wrote to."""
    done = subprocess.run([str(program), *args], capture_output=True, timeout=timeout)
    log = done.stdout.decode("utf-8", "replace")
    folders = re.findall(r"output folder (.+?)\r?\n", log) + re.findall(r"new folder.*?\r?\n", log)
    out = None
    for line in log.splitlines():
        found = re.search(r"output folder (.+)$", line.rstrip())
        if found and found.group(1) != "(none)":
            out = Path(found.group(1))
    del folders
    return done.returncode, log, out


def read_bmp(path: Path) -> tuple[int, int, list[bytes]]:
    """Width, height and rows (top first) of RGB bytes from a 24-bit picture file."""
    data = path.read_bytes()
    if data[:2] != b"BM":
        raise ValueError("not a BMP file")
    offset, = struct.unpack_from("<I", data, 10)
    width, height = struct.unpack_from("<ii", data, 18)
    bits, = struct.unpack_from("<H", data, 28)
    if bits != 24 or height <= 0:
        raise ValueError("only 24-bit pictures stored bottom-up are read")
    stride = (width * 3 + 3) & ~3
    rows = []
    for y in range(height - 1, -1, -1):
        line = data[offset + y * stride: offset + y * stride + width * 3]
        rows.append(bytes(b for i in range(0, len(line), 3) for b in (line[i + 2], line[i + 1], line[i])))
    return width, height, rows


def write_png(path: Path, width: int, height: int, rows: list[bytes]) -> None:
    def chunk(kind: bytes, body: bytes) -> bytes:
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    raw = b"".join(b"\0" + row for row in rows)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def pixel(rows: list[bytes], x: int, y: int) -> int:
    r, g, b = rows[y][x * 3: x * 3 + 3]
    return (r << 16) | (g << 8) | b


# ---- a made-up head unit for the stand-in build (tests/standin.c) ----

STANDIN = REPO / "build" / "app" / "standin" / "ridge-standin.exe"   # the unit's ways, on this PC
PAGE = 0x1000


def scramble(x: int) -> int:
    x ^= x >> 16
    x = (x * 0x7FEB352D) & 0xFFFFFFFF
    x ^= x >> 15
    x = (x * 0x846CA68B) & 0xFFFFFFFF
    return x ^ (x >> 16)


_PAGES: dict[tuple[int, int], bytes] = {}


def page_of(program: int, address: int) -> bytes:
    """What a readable page of made-up memory holds; the same formula as in tests/standin.c.

    Each page counts on from a start value by a step, both taken from a scramble of the page's number
    and, below the libraries' area, of the program. No two pages are alike.
    """
    m = scramble(((address & 0xFFFFFFFF) >> 12) ^ (((0 if address >= 0x40000000 else program) * 0x9E3779B1) & 0xFFFFFFFF))
    start, step = m & 0xFF, ((m >> 8) & 0xFF) | 1
    if (start, step) not in _PAGES:
        _PAGES[(start, step)] = bytes((start + i * step) & 0xFF for i in range(256)) * (PAGE // 256)
    return _PAGES[(start, step)]


def pattern(program: int, address: int) -> int:
    return page_of(program, address)[address & (PAGE - 1)]


OWN_ID = 0xF00D  # the program under test, as the made-up unit lists it


class Unit:
    """A head unit that exists only as a folder and a description, for ridge-standin.exe to run against.

    Paths are the unit's own (\\Windows\\x). `real` turns one into where it lies on this PC.
    """

    APP = "\\HDD3\\Qt\\0x48410002\\app"

    def __init__(self):
        import tempfile
        self.folder = Path(tempfile.mkdtemp(prefix="ridge-unit-"))
        self.root = self.folder / "root"
        self.lines: list[str] = []
        self.spans: dict[int, list[tuple[int, int]]] = {0: []}       # program id (0: every program) to readable stretches
        self.headers: dict[int, tuple[int, int]] = {}                # program id to (base, size in its header)
        # The program under test is in the made-up unit's list too: id f00d, 64 kB at 10000, with a header.
        self.spans[OWN_ID] = [(0x10000, 0x20000)]
        self.headers[OWN_ID] = (0x10000, 0x10000)
        self.planted: dict[tuple[int, int], int] = {}                # (program id, address) to a word that stands there
        self.blobs: list[tuple[int, int, bytes]] = []                # (program id, address, bytes of a file that stand there)
        self.stick_path: str | None = None
        self.outs: list[Path] = []
        self.real(self.APP).mkdir(parents=True)

    # -- what the unit holds ------------------------------------------------
    def real(self, path: str) -> Path:
        return self.root / path.lstrip("\\")

    def file(self, path: str, data: bytes) -> Path:
        target = self.real(path)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
        return target

    def dir(self, path: str) -> Path:
        self.real(path).mkdir(parents=True, exist_ok=True)
        return self.real(path)

    def line(self, text: str) -> None:
        self.lines.append(text)

    def rom(self, path: str, size: int) -> None:
        """A name in a folder that is part of the system image: listed, but with no file behind it."""
        self.real(path).parent.mkdir(parents=True, exist_ok=True)
        self.line(f'rom "{path}" {size:x}')

    def stick(self, name: str = "UH10", auto: bool = False, plan: str | None = None,
              total: int | None = None, free: int | None = None, again: int | None = None) -> Path:
        self.stick_path = "\\" + name
        marker = self.dir(self.stick_path + "\\RIDGE")
        if again is not None:                      # how many pieces of work this stick allows; one without it
            (marker / "again.txt").write_text(f"{again}\r\n")
        if auto:
            (marker / "auto.txt").write_text("")
        if plan is not None:
            (marker / "plan.txt").write_text(plan, encoding="utf-8")
        self.line(f'stick "{self.stick_path}"')
        if free is not None:
            self.line(f'volume "{self.stick_path}" {total or free * 2} {free}')
        return self.real(self.stick_path)

    def program(self, ident: int, exe: str, base: int = 0x10000, readable: list[tuple[int, int]] | None = None,
                header: int | None = None, extent: int | None = None, flags: str = "") -> None:
        words = [f"program {ident:x} {exe} {base:x}"]
        if header is not None:
            words.append(f"header {header:x}")
            self.headers[ident] = (base, header)
        if extent is not None:
            words.append(f"extent {extent:x}")
        self.line(" ".join(words + ([flags] if flags else [])))
        for start, end in readable or []:
            self.line(f"memory {ident:x} {start:x} {end:x}")
            self.spans.setdefault(ident, []).append((start, end))

    def library(self, ident: int, name: str, base: int, size: int, readable: list[tuple[int, int]] | None | bool = True,
                after: int | None = None) -> None:
        """after: the library is loaded only from that list of programs on, as when a phone session begins."""
        self.line(f"library {ident:x} {name} {base:x} {size:x}" + (f" after {after}" if after else ""))
        stretches = [(base, base + ((size + PAGE - 1) & ~(PAGE - 1)))] if readable is True else (readable or [])
        for start, end in stretches:
            if (start, end) not in self.spans[0]:
                self.line(f"shared {start:x} {end:x}")
                self.spans[0].append((start, end))

    def plant(self, ident: int, address: int, *numbers: int) -> None:
        """These numbers stand at that address of that program, a word each, in place of what the formula gives."""
        self.line(f"plant {ident:x} {address:x} " + ",".join(str(n) for n in numbers))
        for k, n in enumerate(numbers):
            self.planted[(ident, address + 4 * k)] = n & 0xFFFFFFFF

    def mapped(self, ident: int, start: int, end: int, silent: bool = False, named: str | None = None) -> None:
        """A piece of the memory that programs share with each other, which that program has as a view from start to
        end (in the part of the addresses kept for such memory). silent: the system gives no answer about its pages.
        named: it is that named piece of the made-up car's, which lives: a read finds what the piece holds then."""
        self.line(f"mapped {ident:x} {start:x} {end:x}" + (" silent" if silent else "") + (f" is {named}" if named else ""))
        self.spans.setdefault(ident, []).append((start, end))

    # -- what version 0.8 meets: the car's named things, and its own programs made up (tests/standin.c) ----
    def bytes_at(self, ident: int, address: int, data: bytes, name: str | None = None) -> None:
        """These bytes stand at that address of that program, in place of the formula (the code of the phone program,
        for one). Whether they can be read is still said by `program` and its readable stretches."""
        name = name or f"bytes-{ident:x}-{address:x}.bin"
        (self.folder / name).write_bytes(data)
        self.line(f"bytes {ident:x} {address:x} {name}")
        self.blobs.append((ident, address, data))

    def place(self, ident: int, where: int | str, size: int = 4, values: tuple[int, ...] | None = None) -> None:
        """The program under test may write `size` bytes (1 or 4) at exactly that place of that program, whatever kind
        of memory lies there. `where` is an address, or a way to one as a text: "[d03a8]+1c" is the word that stands
        at d03a8 this moment, and 1c more (all hexadecimal). values: only these numbers may be written there.
        `expects_writes` still has to say that the test expects writes in that part of the memory at all."""
        text = f"{where:x}" if isinstance(where, int) else where
        self.line(f"place {ident:x} {text} {size}" + ("" if values is None else " " + ",".join(str(v) for v in values)))

    def named(self, kind: str, name: str, *words: str | int) -> None:
        """The car has a thing of that name: "lock" (word: left, the thread that had it ended without letting go),
        "event" (words: manual, set) or "memory" (its size in bytes)."""
        self.line(f"named {kind} {name}" + "".join(f" {w:x}" if isinstance(w, int) else f" {w}" for w in words))

    def put(self, name: str, offset: int, *numbers: int) -> None:
        """These words stand in that named piece of shared memory, from that offset on."""
        self.line(f"put {name} {offset:x} " + ",".join(str(n) for n in numbers))

    def holds(self, name: str, start: int, lasts: int, dies: bool = False) -> None:
        """A thread of the car's takes that lock `start` ms after the car began and keeps it for `lasts` ms (0: for
        good). dies: it ends then without letting go."""
        self.line(f"holds {name} {start} {lasts}" + (" dies" if dies else ""))

    def ring(self, readers: int = 1) -> None:
        """The video ring is there: its memory with the mark, its lock and its event."""
        self.line(f"ring readers {readers}")

    def player(self, urgency: int | None = None, slow: int | None = None, stuck: bool = False, chokes: bool = False) -> None:
        """The car's own player reads the ring while a stream is handed on. slow: it takes so many ms over each
        picture. stuck: it takes nothing. chokes: it reads nothing more once it was handed a large picture."""
        self.line("player" + ("" if urgency is None else f" urgency {urgency}") + ("" if slow is None else f" slow {slow}")
                  + (" stuck" if stuck else "") + (" chokes" if chokes else ""))

    def writer(self, halts: int | None = None, full_wait: int | None = None, apart: bool = False) -> None:
        """How the phone program's writer goes about it. halts: it stops for so many ms between a picture's length and
        its data. full_wait: how long it waits for room before it leaves a picture out (500). apart: it lets go of
        the ring's lock and sets the ring's event after each record by itself (a picture is two records); without
        it both go in under one holding of the lock and the event is set once, when the picture is whole."""
        self.line("writer" + ("" if halts is None else f" halts {halts}") + ("" if full_wait is None else f" full-wait {full_wait}")
                  + (" apart" if apart else ""))

    def pictures(self, width: int, height: int, pictures: list[tuple[int, bytes]], every: int = 33, name: str | None = None) -> str:
        """What a phone that was told that size draws: (time, picture) for each, in order, one every so many ms."""
        name = name or f"pictures-{width}x{height}.bin"
        (self.folder / name).write_bytes(pictures_file(pictures))
        self.line(f"pictures {width} {height} {name} every {every}")
        return name

    def at(self, ms: int, *words: str | int) -> None:
        """At that many ms after the made-up car began, this happens ("phone connects", "home says 3", ...)."""
        self.line(f"at {ms} " + " ".join(str(w) for w in words))

    def when(self, moment: str, *words: str | int, nth: int | None = None) -> None:
        """At a moment of the program's own call into the car's call system (the nth time it comes; the first if not
        given), this happens: "lock" (the program has the lock of the phone program's queue), "called" (it lets go
        with the state at 1), "answered" (the phone program answers it)."""
        self.line(f"when {moment} " + ("" if nth is None else f"{nth} ") + " ".join(str(w) for w in words))

    #: Which words of a hand's step are written in hexadecimal when they are given as numbers (the step's own word is 0):
    #: a size, an offset in a piece, a program and an address. Every other number is decimal: a time, an urgency, a value.
    HAND_HEX = {"open": (3,), "poke": (2,), "peek": (2,), "carry": (2, 3), "until": (2,), "write": (1, 2), "read": (1, 2)}

    def hand(self, which: int, ms: int, *words: str | int) -> None:
        """A step a program could take with the system functions of version 0.8, taken by the stand-in itself on a
        thread that counts as the program's, at that many ms or right after the step before it of the same hand.
        The hands 1 to 4 are those of the copy of the program that has the made-up car; 5 to 8 of any other copy.

            open lock|event|memory NAME [SIZE]     close NAME          take NAME [MS]      release NAME
            wait NAME [MS]      set NAME      reset NAME      view NAME write|read      unview NAME
            poke NAME OFFSET VALUE      peek NAME OFFSET      until NAME OFFSET VALUE[,VALUE] MS
            carry NAME FROM TO  (the word at one offset of a piece written at another)
            write PROGRAM ADDRESS SIZE VALUE      read PROGRAM ADDRESS      urgency N      sleep MS      scribble
        """
        in_hex = self.HAND_HEX.get(str(words[0]), ())
        self.line(f"try {which} {ms} " + " ".join(f"{w:x}" if isinstance(w, int) and i in in_hex else str(w) for i, w in enumerate(words)))

    def own(self, name: str, size: int) -> None:
        """A piece of shared memory of the program's own (a name that begins with RIDGE_) is there before the program
        asks for it, as when another copy of the program has made it."""
        self.line(f"own {name} {size:x}")

    def face(self, start: int, end: int, large: bool = False, every: int | None = None) -> None:
        """The face's part, played by the stand-in for a run in which only the working copy runs: from `start` to `end`
        ms the face lives. Its count in the piece where the face and the keeper meet (RIDGE_PHONE_1, 4 bytes in) is
        one more every `every` ms (50), and "its large view is up" (8 bytes in) is 1 or 0 for that time. At `end`
        the count stands still: the face is ended. A line that begins where another ends is the same face going on
        (the view left, or come up, while it lives)."""
        self.line(f"face {start} {end}" + (" large" if large else "") + ("" if every is None else f" every {every}"))

    def alloc(self, ident: int, start: int, end: int, kind: str = "private") -> None:
        """A stretch that was set aside in one piece in that program. Its pages that `program` made readable are in
        use; the others are only set aside, and they are what tells what the stretch is: the program's own
        ("private"), a view of a file ("view", or "viewrw" for one that can be written), or part of a program file ("image")."""
        self.line(f"alloc {ident:x} {start:x} {end:x} {kind}")

    def grows(self, ident: int, start: int, end: int, after: int) -> None:
        """After that many words have been written into that program it takes those addresses into use itself, as a
        program does with the set-aside pages of a stretch it needs more of."""
        self.line(f"grows {ident:x} {start:x} {end:x} {after}")

    def rebase(self, ident: int, start: int, new: int, after: int) -> None:
        """After that many words have been written, the stretch set aside at `start` is one set aside at `new`: another stretch."""
        self.line(f"rebase {ident:x} {start:x} {new:x} {after}")

    def turns(self, ident: int, start: int, kind: str, after: int) -> None:
        """After that many words have been written, the stretch set aside at `start` says it is of that kind."""
        self.line(f"turns {ident:x} {start:x} {kind} {after}")

    def shown(self, ident: int, start: int) -> None:
        """The stretch set aside at `start` showed itself to be the program's own in a run before this one."""
        self.line(f"shown {ident:x} {start:x}")

    def expects_writes(self, ident: int, start: int, end: int) -> None:
        """Where the program under test is expected to write in that program; a write anywhere else is a VIOLATION."""
        self.line(f"writes {ident:x} {start:x} {end:x}")

    def guard(self, ident: int, start: int, end: int) -> None:
        """The guard at the end of a stack of that program: the program under test must never read it."""
        self.line(f"guard {ident:x} {start:x} {end:x}")

    def device(self, ident: int, start: int, end: int) -> None:
        """Memory that stands for a device: must never be read."""
        self.line(f"device {ident:x} {start:x} {end:x}")

    def unused(self, ident: int, start: int, end: int) -> None:
        """Set aside and not in use: must never be touched."""
        self.line(f"unused {ident:x} {start:x} {end:x}")

    # -- what a copy of its memory has to hold ----------------------------------
    def can_read(self, program: int, start: int, end: int) -> bool:
        return any(a <= start and end <= b for a, b in self.spans[0] + self.spans.get(program, []))

    def image(self, program: int, base: int, size: int) -> tuple[bytes, int]:
        """The bytes a copy of that stretch must hold, and how many of its pages cannot be read."""
        out, closed = bytearray(), 0
        for page in range(base, base + size, PAGE):
            if not self.can_read(program, page, page + PAGE):
                out += bytes(PAGE)
                closed += 1
                continue
            data = bytearray(page_of(program, page))
            for ident, address, blob in self.blobs:                 # what a file holds stands in place of the formula
                start, stop = max(page, address), min(page + PAGE, address + len(blob))
                if ident == program and start < stop:
                    data[start - page:stop - page] = blob[start - address:stop - address]
            for (ident, address), value in self.planted.items():
                if ident != program:
                    continue
                for j in range(4):                                  # a word may lie across two pages, or at an odd address
                    if page <= address + j < page + PAGE:
                        data[address + j - page] = (value >> (8 * j)) & 0xFF
            if program in self.headers and self.headers[program][0] == page:
                data[:0x200] = bytes(0x200)
                data[0:2] = b"MZ"
                data[0x3C] = 0x80
                data[0x80:0x82] = b"PE"
                data[0xD0:0xD4] = struct.pack("<I", self.headers[program][1])
            out += data
        return bytes(out), closed

    # -- running the program against it ------------------------------------------
    #: What the car's interface handed the program it started, on 2026-12-25 (test T-0006).
    AS_THE_CAR_STARTS_IT = ("0x00000003", "0x48410002", "", "", "0:3:1:0:0x19:2")

    def run(self, *args: str, timeout: int = 180) -> tuple[int, str, Path | None]:
        """Exit code, log, and the output folder as a path on this PC.

        The log is everything that was printed until the last program that holds the output was
        gone: when the program starts a second copy of itself, that copy's lines are in it too, and
        the output folder is the last one named, which is the second copy's.
        """
        (self.folder / "standin.txt").write_text("\n".join(self.lines) + "\n", encoding="utf-8")
        # From version 0.10 a start that finds no stick begins work that lasts for as long as the unit is up, and a made-up
        # unit is never switched off: unless the test says how long, that work is asked to stop after a second and a half.
        home = () if "--home-longest-ms" in args else ("--home-longest-ms", "1500")
        done = subprocess.run([str(STANDIN), "--unit", str(self.folder), *home, *args], capture_output=True, timeout=timeout)
        log = done.stdout.decode("utf-8", "replace")
        self.outs = [self.real(found) for found in re.findall(r"output folder (.+?)\r?\n", log)]
        return done.returncode, log, (self.outs[-1] if self.outs else None)

    def start(self, *args: str, timeout: int = 180) -> tuple[int, str, Path | None]:
        """Start the program the way the car's interface does: from the tile, with the car's own words."""
        # A start that has nothing to do stays twenty seconds on a unit; here a fifth of a second, unless the test says otherwise.
        stay = () if "--stay-ms" in args else ("--stay-ms", "200")
        return self.run(*stay, *args, *self.AS_THE_CAR_STARTS_IT, timeout=timeout)

    def window_title(self) -> str:
        """The title the stand-in gives this unit's window: its own for every made-up unit (see tests/standin.c)."""
        return f"Ridge {zlib.crc32(str(self.folder).encode('utf-16-le')):08x}"

    def close(self) -> None:
        import shutil
        shutil.rmtree(self.folder, ignore_errors=True)


def tree_state(root: Path, skip: Path | None = None) -> dict[str, tuple[int, int]]:
    """Every file below root with its size and CRC-32, but for what lies below skip."""
    return {str(p.relative_to(root)): (p.stat().st_size, zlib.crc32(p.read_bytes()))
            for p in sorted(root.rglob("*")) if p.is_file() and not (skip and skip in p.parents)}


def memory_file(out: Path, name: str, program: int, base: int, length: int | str) -> Path:
    """Where the copy of one piece of a program's memory lies. A stretch of what a program holds of its own
    ("p.exe.own", "p.exe.own.2") lies in a folder of that name under the eight digits of its address, a name the
    unit's file system needs no second, numbered name for; anything else lies under one long name."""
    if re.search(r"\.own(\.\d+)?$", name):
        return out / "memory" / f"{name}-{program:08x}" / f"{base:08X}.BIN"
    return out / "memory" / (f"{name}-{program:08x}-at-{base:x}-for-" + (length if isinstance(length, str) else f"{length:x}") + ".bin")


def rows(out: Path) -> list[list[str]]:
    """The lines of files.tsv as cells: result, bytes, crc32, note or attributes, source."""
    return [line.split("\t") for line in (out / "files.tsv").read_text(encoding="utf-8").splitlines()[1:]]


# ---- the picture stream, made up (moved here from test_stream.py so that every test file can make one) ----

RING_MARK, RING_HEAD, RING_DATA = 0x11435612, 0x18, 0x70800
MORE_BEFORE_THE_SIZE = (100, 110, 122, 244, 44, 83, 86, 118, 128, 138, 139, 134, 135)


class Bits:
    """A parameter set, made bit by bit."""

    def __init__(self) -> None:
        self.bits: list[int] = []

    def put(self, value: int, count: int) -> "Bits":
        self.bits += [(value >> (count - 1 - i)) & 1 for i in range(count)]
        return self

    def number(self, value: int) -> "Bits":
        """The stream's own code for a number: so many noughts, a one, as many bits again."""
        width = (value + 1).bit_length()
        return self.put(0, width - 1).put(value + 1, width)

    def signed(self, value: int) -> "Bits":
        return self.number(2 * value - 1 if value > 0 else -2 * value)

    def bytes(self) -> bytes:
        bits = self.bits + [1]                       # the stop bit, then noughts to a whole byte
        bits += [0] * (-len(bits) % 8)
        return bytes(int("".join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8))


def guarded(raw: bytes) -> bytes:
    """With a 3 put in wherever two noughts would be followed by a byte of 3 or less."""
    out, noughts = bytearray(), 0
    for value in raw:
        if noughts >= 2 and value <= 3:
            out.append(3)
            noughts = 0
        out.append(value)
        noughts = noughts + 1 if value == 0 else 0
    return bytes(out)


def parameter_set(width: int, height: int, profile: int = 66, level: int = 31, frames_only: bool = True, chroma: int = 1,
                  order: int = 2, number_bits: int = 0, lists: tuple = (), kept: int = 1, crop_left_top: tuple = (0, 0),
                  first_byte: int = 0x67) -> bytes:
    """A sequence parameter set for pictures of that size, from the byte that says its kind."""
    step_x = 1 if chroma in (0, 3) else 2
    step_y = (2 if chroma == 1 else 1) * (1 if frames_only else 2)
    blocks_wide = -(-(width + step_x * crop_left_top[0]) // 16)
    rows = -(-(height + step_y * crop_left_top[1]) // (16 if frames_only else 32))
    coded_w, coded_h = 16 * blocks_wide, rows * (16 if frames_only else 32)
    right = (coded_w - width) // step_x - crop_left_top[0]
    bottom = (coded_h - height) // step_y - crop_left_top[1]
    assert coded_w - step_x * (crop_left_top[0] + right) == width and coded_h - step_y * (crop_left_top[1] + bottom) == height
    b = Bits().put(profile, 8).put(0, 8).put(level, 8).number(0)
    if profile in MORE_BEFORE_THE_SIZE:
        b.number(chroma)
        if chroma == 3:
            b.put(0, 1)
        b.number(0).number(0).put(0, 1)
        b.put(1 if lists else 0, 1)
        if lists:
            for i in range(8 if chroma != 3 else 12):
                steps = lists[i] if i < len(lists) else None
                b.put(0 if steps is None else 1, 1)
                if steps is not None:
                    last = following = 8
                    for j in range(16 if i < 6 else 64):
                        if following:
                            delta = steps[j] if j < len(steps) else 0
                            b.signed(delta)
                            following = (last + delta + 256) % 256
                        if following:
                            last = following
    b.number(number_bits).number(order)
    if order == 0:
        b.number(2)
    elif order == 1:
        b.put(0, 1).signed(-3).signed(5).number(3).signed(1).signed(-2).signed(700)
    b.number(kept).put(0, 1).number(blocks_wide - 1).number(rows - 1).put(1 if frames_only else 0, 1)
    if not frames_only:
        b.put(0, 1)
    b.put(1, 1)
    cropped = bool(right or bottom or crop_left_top != (0, 0))
    b.put(1 if cropped else 0, 1)
    if cropped:
        b.number(crop_left_top[0]).number(right).number(crop_left_top[1]).number(bottom)
    b.put(0, 1)                                      # nothing more about how it is to be shown
    return bytes([first_byte]) + guarded(b.bytes())


PICTURE_SET = bytes([0x68, 0xCE, 0x3C, 0x80])


def slice_unit(key: bool, size: int = 40, fill: int = 0x55) -> bytes:
    return bytes([0x65 if key else 0x41]) + bytes([0x88]) + bytes([fill]) * (size - 2)


def with_lengths(units: list[bytes]) -> bytes:
    return b"".join(struct.pack(">I", len(u)) + u for u in units)


def with_start_codes(units: list[bytes]) -> bytes:
    return b"".join(b"\0\0\0\1" + u for u in units)


def sum_of(data: bytes) -> int:
    value = 0x811C9DC5
    for byte in data:
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return value


class Ring:
    """A ring as bytes, for the reading that is run over copies of a ring as files (`--ring`)."""

    def __init__(self, put: int = 0) -> None:
        self.data = bytearray(RING_DATA)
        self.put = put
        self.mark = RING_MARK

    def write(self, payload: bytes) -> None:
        for i, value in enumerate(payload):
            self.data[(self.put + i) % RING_DATA] = value
        self.put = (self.put + len(payload)) % RING_DATA

    def length_only(self, payload: bytes) -> bytes:
        """The length of a record without its data, as the writer leaves it for a moment."""
        self.write(struct.pack("<I", len(payload)))
        return payload

    def data_of(self, payload: bytes) -> None:
        self.write(payload + bytes(-len(payload) % 4))

    def record(self, payload: bytes) -> None:
        self.data_of(self.length_only(payload))

    def picture(self, time: int, payload: bytes) -> None:
        self.record(struct.pack("<Q", time))
        self.record(payload)

    def image(self, put: int | None = None) -> bytes:
        return struct.pack("<6I", self.mark, self.put if put is None else put, self.put, 0, 2, 0) + bytes(self.data)


def pictures_file(pictures: list[tuple[int, bytes]]) -> bytes:
    """Pictures as the made-up unit's writer takes them: for each its time (eight bytes), its length (four), its bytes."""
    return b"".join(struct.pack("<QI", time, len(picture)) + picture for time, picture in pictures)


def stream_of(width: int, height: int, count: int = 4, first_time: int = 1000, step: int = 33, size: int = 200, profile: int = 66, level: int = 31,
              kept: int = 1, sizes: tuple | None = None, times: list | None = None) -> list[tuple[int, bytes]]:
    """A stream as a phone that was told that size draws it: the first picture with its parameter sets and needing
    nothing before it, and count - 1 that build on the one before. Each picture differs from every other.
    profile, level, kept: of the parameter set (66, 3.1 and one picture kept unless given). sizes: how long each
    picture is as the ring carries it, the first with its parameter sets, and the others one after another over and
    over. times: the eight bytes the ring has in front of each picture, as one number (they need not go up)."""
    sets = with_lengths([parameter_set(width, height, profile=profile, level=level, kept=kept), PICTURE_SET])
    out = []
    for i in range(count):
        if i == 0:
            picture = sets + with_lengths([slice_unit(True, sizes[0] - len(sets) - 4 if sizes else size)])
        else:
            length = sizes[1 + (i - 1) % (len(sizes) - 1)] - 4 if sizes else size + 4 * i
            picture = with_lengths([slice_unit(False, length, fill=1 + (i - 1) % 250)])
        out.append((times[i] if times else first_time + step * i, picture))
    return out


#: What the car's phone link carried in our visit T-0017 (2026-12-29): the told size, and how long its pictures were.
CAR_STREAM_SIZE = (748, 848)
CAR_STREAM_LENGTHS = (43679, 398, 18802, 2210, 9634, 1287, 6015, 12480, 743, 3391, 15226)


def stream_as_in_the_car(count: int = 24, nought_for: int = 30) -> list[tuple[int, bytes]]:
    """A stream as the car's phone link carried it in that visit: 748 by 848 of the high profile (100), level 3.2,
    four pictures kept, frames only (coded 752 by 848); a first picture of 43,679 bytes with its parameter sets, then
    pictures of 398 to 18,802 bytes. The eight bytes in front of a picture are no time that goes up: nought for the
    first thirty pictures (`nought_for`), then numbers of thirty to thirty-three million in no order."""
    times = [0 if i < nought_for else 30_000_000 + (i * 1_234_577) % 3_000_000 for i in range(count)]
    return stream_of(*CAR_STREAM_SIZE, count, profile=100, level=32, kept=4, sizes=CAR_STREAM_LENGTHS, times=times)


# ---- the code of the car's phone program, made up (moved here from test_phone.py) ----

PHONE_BASE, PHONE_CODE_FROM, PHONE_CODE_TO, PHONE_BUILD = 0x10000, 0x1E000, 0x38000, 0x4971FD1F
PHONE_FIXED = (0xC2ADC, 0xD038C, 0xD0390, 0xD0398, 0xD03A8, 0xD03AC, 0xD03B9, 0xD03BC, 0xD03ED, 0xBF124)   # as src/phone.c has them
_PRIME = 0x01000193
_BACK = pow(_PRIME, -1, 1 << 32)


def sum_of_words(code: bytes, start: int = 0x811C9DC5) -> int:
    """The checksum a build of the phone program is known by (src/phone.c): over the words of its code."""
    value = start
    for (word,) in struct.iter_unpack("<I", code):
        value = ((value ^ word) * _PRIME) & 0xFFFFFFFF
    return value


def made_up_code(fixed: tuple = PHONE_FIXED, sum_wanted: int = PHONE_BUILD, seed: int = 1) -> bytes:
    """Code of no meaning, from PHONE_CODE_FROM up to PHONE_CODE_TO, with those addresses in it as whole words and
    that checksum (the sum is of a kind in which any one word can be solved for: the last word is chosen so)."""
    words, value = [], seed
    for _ in range((PHONE_CODE_TO - PHONE_CODE_FROM) // 4 - 1):
        value = (value * 1103515245 + 12345) & 0xFFFFFFFF
        words.append(value | 0x80000000)                     # no word of it can be one of the addresses
    for i, address in enumerate(fixed):
        words[100 + 977 * i] = address
    code = struct.pack(f"<{len(words)}I", *words)
    last = sum_of_words(code) ^ ((sum_wanted * _BACK) & 0xFFFFFFFF)
    return code + struct.pack("<I", last)


def code_image(code: bytes, more: int = 0x1000) -> bytes:
    """The phone program as it would lie in memory from its beginning: the code where the code is."""
    return bytes(PHONE_CODE_FROM - PHONE_BASE) + code + bytes(more)


def marked_words(sum_wanted: int, count: int = 32, seed: int = 7) -> bytes:
    """So many words of no meaning whose checksum (sum_of_words) is the one wanted: what the keeper proves the phone
    link's library by are the first 32 words of two of its functions (src/phone.c, library_found)."""
    words, value = [], seed
    for _ in range(count - 1):
        value = (value * 1103515245 + 12345) & 0xFFFFFFFF
        words.append(value)
    head = struct.pack(f"<{len(words)}I", *words)
    return head + struct.pack("<I", sum_of_words(head) ^ ((sum_wanted * _BACK) & 0xFFFFFFFF))


# ---- the car's phone program on a made-up unit (tests/standin.c, "phone-program") ----

class PhoneProgram:
    """The car's phone program, made up, laid out as the car's own lay in memory in test T-0016, with everything the
    reading of its code says it keeps: the fixed places, the client object with the six numbers, the screen object,
    the input object, the phone link's library with its list of records of what a phone is told, and the pieces of
    shared memory it has (the video ring, its queue of calls, the table of servers).

    What a test can set of the start: the home screen's last word, the session word, who has the screen, the six
    numbers, the records the library's list already holds, the marks of the input object, a touch thread that is
    there already, and that the program's event thread sits in its wait after a call. Everything else is a word a
    test can plant itself after this (`unit.plant(phone.ident, address, value)`): the made-up program keeps all it
    holds in the words of its memory and goes by them as they stand.
    """

    ID = 0x0D000001
    WORD, CLIENT_AT, SESSION, WHAT_TO_OPEN, SCREEN_AT, INPUT_AT = 0xC2ADC, 0xD038C, 0xD0390, 0xD0398, 0xD03A8, 0xD03AC
    CHANGE_WAITS, ASK, BUT_DO_NOT, LOADED, LIBRARY_FUNCTION = 0xD03B8, 0xD03B9, 0xD03BC, 0xD03ED, 0xBF124
    CLIENT, NUMBERS = 0x008387C0, 0x00838870     # the client object, and the library's copy of the parameters: the six numbers stand 0x60 into it
    SCREEN, INPUT = 0x007DD800, 0x007DD940       # the screen object (its address in the car is not known to us) and the input object
    TOUCH = 0x007DE000                           # a touch thread that is there from the start, if the test asks for one
    LIBRARY, LIBRARY_SIZE = 0x47250000, 0xAD000  # the phone link's library as the phone program had it loaded
    LIBRARY_MARKS = ((0x730E8, 0x2288DDC4), (0x576B4, 0x7FEEDC57))   # where the keeper looks in it, and the checksums it wants there
    RECORD, LIST, BLOCK = 0x008C23C0, 0x008C23F0, 0x008C2420
    HEAP = (0x008E0000, 0x008EA000)              # where the made-up program makes its new things
    RING_AT, QUEUE_AT, TABLE_AT = 0x60B30000, 0x63C50000, 0x60510000
    CAR = (748, 480, 134, 86, 8, 60)             # the six numbers as the car has them: width, height, mm, mm, features, pictures a second
    OURS = (748, 856, 134, 153, 8, 60)
    AREA = (10, 424, 748, 480)                   # the area for touches as the car has it
    TAKE = (1, 1, 500, 500, 100, 0)              # the request "the car takes the screen", as the program's own code has it
    # the queue of calls, as it lies in its piece of shared memory
    Q_SIZE, Q_ROOM, Q_PUT, Q_GOT, Q_STATE, Q_DATA = 0, 4, 8, 12, 16, 20

    def __init__(self, unit: "Unit", row: int = 18, word: int = 6, session: int = 1, owner: int = 0, numbers: tuple = CAR,
                 records: tuple = (), touches: int = 1, speech_mark: int = 0, own_word: int | None = None, touch_thread: bool = False,
                 area: tuple = AREA, waits: bool | str = False, urgency: int | None = None, code: bytes | None | bool = None, ident: int = ID,
                 ring: bool = True, servers: int | None = None, library: bool = True) -> None:
        self.unit, self.ident, self.row = unit, ident, row
        self.queue = f"UI_FUNCDB_QUEUE_FUNCTION_{row:02d}"
        self.lock = f"UI_FUNCDB_QUEUE_SYNC_FUNCTION_{row:02d}"
        self.event = f"UI_FUNCDB_SERVER_FUNCWAIT_{row:02d}"
        self.wake = "EVHANDLER_EVNAME_DIPO.EXE"
        self.table = "UI_FUNCDB_SHAREDINFO_MEMORY"
        self.answer = "UI_FUNCDB_CLIENT_FUNCWAIT_NAME"
        # The program's file in memory as the car answered for it (T-0016's map): code that can be read, and three
        # stretches of data that can be written, each in the 64 kB the system says it was set aside with.
        unit.program(ident, "DiPO.exe", extent=0xC6000,
                     readable=[(0x11000, 0x46000), (0xBF000, 0xC3000), (0xC4000, 0xCD000), (0xD0000, 0xD1000),
                               (0x7D0000, 0x7DF000), (0x830000, 0x83F000), (0x8C0000, 0x8CF000), self.HEAP])
        for start, end in ((0xB0000, 0xC0000), (0xC0000, 0xD0000), (0xD0000, 0xD6000)):
            unit.alloc(ident, start, end, "image")
        # Its working memory: three stretches in use to their last page, as the three objects lay in the car (such a
        # stretch shows nothing of itself), and one with pages still set aside, where new things are made.
        for start, end in ((0x7D0000, 0x7DF000), (0x830000, 0x83F000), (0x8C0000, 0x8CF000), (0x8E0000, 0x8F0000)):
            unit.alloc(ident, start, end)
        unit.library(ident, "coredll.dll", 0x40000000, 0x3000)
        unit.library(ident, "DipoClient.dll", self.LIBRARY, self.LIBRARY_SIZE)
        if library:
            # The library is one the keeper knows: the first 32 words of two of its functions have the checksums it looks
            # for (library=False: they hold the formula, and the keeper leaves the size a phone is told alone).
            for offset, wanted in self.LIBRARY_MARKS:
                unit.bytes_at(ident, self.LIBRARY + offset, marked_words(wanted), name=f"library-{offset:x}.bin")
        if code is not False:
            self.code = made_up_code() if code is None or code is True else code
            unit.bytes_at(ident, PHONE_CODE_FROM, self.code)
        plant = lambda address, *values: unit.plant(ident, address, *values)  # noqa: E731
        plant(self.WORD, word)
        plant(self.CLIENT_AT, self.CLIENT, session)                 # d038c the client, d0390 the session
        plant(self.WHAT_TO_OPEN, 0)
        plant(self.SCREEN_AT, self.SCREEN, self.INPUT)              # d03a8 the screen object, d03ac the input object
        plant(0xD03B8, 0)                                           # the bytes d03b8 (a change waits) and d03b9 (ask the phone)
        plant(0xD03BC, 0)                                           # the byte d03bc (but do not)
        plant(0xD03E4, 0)
        plant(0xD03EC, 0)                                           # the bytes d03ed (the player has loaded) and d03ef
        plant(0xD03F4, 0, 0)
        plant(self.LIBRARY_FUNCTION, self.LIBRARY + 0x730E8)
        # the client: its record of what the connected phone was told (or nought), and the way to the six numbers
        plant(self.CLIENT + 0x2C, self.RECORD if records and session != 1 else 0)
        plant(self.CLIENT + 0x3C, self.NUMBERS)
        plant(self.NUMBERS + 0x60, *numbers)
        # the screen object: the request in force and its second copy, who has the screen, its own copy of the last word
        plant(self.SCREEN + 0x04, *self.TAKE)
        plant(self.SCREEN + 0x1C, owner)
        plant(self.SCREEN + 0x20, *self.TAKE)
        plant(self.SCREEN + 0x50, 0)
        plant(self.SCREEN + 0x58, word if own_word is None else own_word, 0)
        plant(self.SCREEN + 0x64, 0)
        # the input object: the client, the touch thread, the area for touches, the two marks
        plant(self.INPUT + 0x04, self.CLIENT, self.TOUCH if touch_thread else 0, *area)
        plant(self.INPUT + 0x38, touches)
        plant(self.INPUT + 0x40, speech_mark)
        if touch_thread:
            plant(self.TOUCH + 0xE8, self.CLIENT)
            plant(self.TOUCH + 0xF0, *area)
            plant(self.TOUCH + 0x100, 0, 0, 0, 0)
        # the library's list of records of what a phone is told: the first is the one every phone is told from
        self.records = [self.RECORD] + [0x008C2500 + 0x40 * i for i in range(1, len(records))] if records else []
        plant(self.LIBRARY + 0xA24FC, self.LIST if records else 0)
        if records:
            plant(self.LIST, 0x156, 1)
            plant(self.LIST + 0x0C, self.LIBRARY + 0x1D304, self.LIBRARY + 0x1D368, self.LIBRARY + 0x1D640)
            plant(self.LIST + 0x1C, len(records), self.BLOCK)
            plant(self.BLOCK, *self.records)
            for i, (at, told) in enumerate(zip(self.records, records)):
                width, height, mm_wide, mm_high, features, rate = told
                held_by_the_client = session != 1 and i == 0
                plant(at, 0xD56, 2 if held_by_the_client else 1)
                plant(at + 0x0C, features, rate, 0, width, height, mm_wide, mm_high, 1)
        # waits: its event thread begins sitting in its wait after a call that an earlier life of the program under test left
        # open (True), or that someone else left ("sits"); the state of the queue is what the test puts there.
        unit.line(f"phone-program {ident:x} row {row} heap {self.HEAP[0]:x} {self.HEAP[1]:x}"
                  + ("" if urgency is None else f" urgency {urgency}") + (" sits" if waits == "sits" else " waits" if waits else ""))
        if servers is not None:
            unit.line(f"servers {servers}")
        # the pieces of shared memory the phone program has, where it had them in T-0016
        if ring:
            unit.ring()
            unit.mapped(ident, self.RING_AT, self.RING_AT + 0x71000, named="DIPOQUEUEMEM")
        unit.mapped(ident, self.QUEUE_AT, self.QUEUE_AT + 0x11000, named=self.queue)
        unit.mapped(ident, self.TABLE_AT, self.TABLE_AT + 0x5000, named=self.table)

    # -- the others of the made-up car ------------------------------------------------
    def home(self, urgency: int | None = None, gaps: tuple[int, int] | None = None, patience: int | None = None) -> None:
        """The made-up home screen is there. gaps: so many ms between its three steps of a call. patience: how long
        each of its five waits for a lock or an answer lasts (1000)."""
        self.unit.line("home" + ("" if urgency is None else f" urgency {urgency}") + ("" if gaps is None else f" gaps {gaps[0]} {gaps[1]}")
                       + ("" if patience is None else f" patience {patience}"))

    def phone(self, after: int | None = None, steps: tuple[int, int, int] | None = None, deaf: bool = False, speech: int | None = None) -> None:
        """The made-up phone. after: how long it takes over what it is asked (40 ms). steps: from connecting to being
        told the size, from that to connected, from that to its first report (30 ms each). deaf: asked for its screen,
        it does not take it. speech: who holds speech in what it reports (0 nobody, 1 the phone, 2 the car)."""
        self.unit.line("phone" + ("" if after is None else f" after {after}") + ("" if steps is None else " steps %d %d %d" % steps)
                       + (" deaf" if deaf else "") + ("" if speech is None else f" speech {speech}"))

    def server(self, row: int, name: str, process: int, slow: int | None = None, urgency: int | None = None) -> None:
        """Another server of the car's call system, at that row of the table. slow: its function takes so many ms."""
        self.unit.line(f"server {row} {name} {process:x}" + ("" if slow is None else f" slow {slow}") + ("" if urgency is None else f" urgency {urgency}"))

    # -- where the keeper writes ----------------------------------------------------
    #: Every place the design of version 0.8 says the keeper writes, as a way from the fixed places, with its size.
    PLACES = {
        "word": ("c2adc", 4), "what to open": ("d0398", 4), "ask": ("d03b9", 1), "but do not": ("d03bc", 1),
        "owner": ("[d03a8]+1c", 4),
        "width": ("[[d038c]+3c]+60", 4), "height": ("[[d038c]+3c]+64", 4), "mm wide": ("[[d038c]+3c]+68", 4), "mm high": ("[[d038c]+3c]+6c", 4),
        "features": ("[[d038c]+3c]+70", 4), "rate": ("[[d038c]+3c]+74", 4),
        "told width": ("[[[[bf124]-730e8+a24fc]+20]]+18", 4), "told height": ("[[[[bf124]-730e8+a24fc]+20]]+1c", 4),
        "told mm wide": ("[[[[bf124]-730e8+a24fc]+20]]+20", 4), "told mm high": ("[[[[bf124]-730e8+a24fc]+20]]+24", 4),
        "area left": ("[d03ac]+c", 4), "area top": ("[d03ac]+10", 4), "area width": ("[d03ac]+14", 4), "area height": ("[d03ac]+18", 4),
        "thread left": ("[[d03ac]+8]+f0", 4), "thread top": ("[[d03ac]+8]+f4", 4), "thread width": ("[[d03ac]+8]+f8", 4),
        "thread height": ("[[d03ac]+8]+fc", 4),
        "touches": ("[d03ac]+38", 4), "speech mark": ("[d03ac]+40", 4),
    }

    def places(self, *names: str) -> None:
        """The program under test may write at these places (all of PLACES if none is named), and the test expects
        writes in the program's data and in its working memory."""
        for name in names or self.PLACES:
            where, size = self.PLACES[name]
            self.unit.place(self.ident, where, size)
        for start, end in ((0xBF000, 0xD1000), (0x7D0000, 0x7DF000), (0x830000, 0x83F000), (0x8C0000, 0x8CF000), self.HEAP):
            self.unit.expects_writes(self.ident, start, end)

    # -- a call into the car's call system, by a hand ---------------------------------
    def open_queue(self, at: int, hand: int = 1) -> None:
        """What a second caller opens, and never makes: the queue, its lock, the server's event and its wake event."""
        self.unit.hand(hand, at, "open", "memory", self.queue)
        self.unit.hand(hand, at, "open", "lock", self.lock)
        self.unit.hand(hand, at, "open", "event", self.event)
        self.unit.hand(hand, at, "open", "event", self.wake)
        self.unit.hand(hand, at, "view", self.queue, "write")

    def call(self, at: int, word: int, hand: int = 1, number: int = 0, fetch: bool = True, event: bool = True, wait: int = 2000,
             under: tuple = (), put: int = 8) -> None:
        """One call of the home screen's kind made by a hand, in the order the reading of the car's code gives a second
        caller: under the lock got, the number, the word, put, the state 1, the two events; then the state looked at
        until it says done; then, under the lock, the state made nought; and then the server's event set again.
        under: steps taken under the lock before the entry is written (each a tuple of a step's words)."""
        step = lambda *words: self.unit.hand(hand, at, *words)  # noqa: E731
        step("take", self.lock, 200)
        for words in under:
            step(*words)
        step("poke", self.queue, self.Q_GOT, 0)
        step("poke", self.queue, self.Q_DATA, number)
        step("poke", self.queue, self.Q_DATA + 4, word)
        step("poke", self.queue, self.Q_PUT, put)
        step("poke", self.queue, self.Q_STATE, 1)
        step("set", self.event)
        step("set", self.wake)
        step("release", self.lock)
        if not fetch:
            return
        step("until", self.queue, self.Q_STATE, "4,3", wait)
        step("take", self.lock, 1000)
        step("poke", self.queue, self.Q_STATE, 0)
        step("release", self.lock)
        if event:
            step("set", self.event)

    def take_writes(self) -> tuple:
        """The method's writes under the queue's lock before the word 3 is said: the owner made "the phone", what to
        open nought, the byte that says not to nought, the byte that asks one (the design's section 5, step 4)."""
        return (("write", self.ident, self.SCREEN + 0x1C, 4, 3), ("write", self.ident, self.WHAT_TO_OPEN, 4, 0),
                ("write", self.ident, self.BUT_DO_NOT, 1, 0), ("write", self.ident, self.ASK, 1, 1))


class Face:
    """The face's part in the piece of shared memory where the keeper and the face meet (struct Meeting in
    src/phone.c), played by the stand-in for a run in which only the working copy runs."""

    NAME = "RIDGE_PHONE_1"
    MARK, COUNT, LARGE, PRESSES, DECODED, DRAWN, KEEPER_COUNT, STATUS = 0, 4, 8, 12, 16, 20, 24, 28
    #: Behind the status: a press the keeper found (how many so far, which goes up last; the finger; the time the phone
    #: program kept its beginning under), and the face's answer (how many it gave the notice of; the library's last answer).
    PRESS_COUNT, PRESS_FINGER, PRESS_TIME, NOTICED, NOTICE_ANSWER = 0x6C, 0x70, 0x74, 0x78, 0x7C
    #: Behind those: how often the face has asked for the stream begun anew; how often the keeper has asked the phone to draw
    #: for the program (what the face decoded before the newest asking is an old picture); and whether what comes in the ring
    #: now is the program's to decode (1 from before a take until the phone no longer draws for the program).
    ANEW, OURS_COUNT, OURS_NOW = 0x80, 0x84, 0x88
    #: The words of the keeper's status (PhoneStatus in src/phone.h), in order, from STATUS on.
    STATUS_WORDS = ("stage", "build", "sum", "session", "word", "owner", "phase", "size_ours", "told_width", "told_height", "stood_down",
                    "calls", "calls_failed", "pictures", "keys", "lost", "width", "height", "hidden", "ring")

    def __init__(self, unit: "Unit", size: int = 0x100) -> None:
        self.unit = unit
        unit.own(self.NAME, size)

    def lives(self, at: int, every: int = 50) -> None:
        """From then on the face's count goes on, one more every so many ms."""
        self.unit.at(at, "own", self.NAME, f"{self.COUNT:x}", "counts", every)

    def gone(self, at: int) -> None:
        """The face is ended: its count stands still from then on."""
        self.unit.at(at, "own", self.NAME, f"{self.COUNT:x}", "stops")

    def large(self, at: int, up: bool = True) -> None:
        self.unit.at(at, "own", self.NAME, f"{self.LARGE:x}", int(up))

    def presses(self, at: int, count: int) -> None:
        self.unit.at(at, "own", self.NAME, f"{self.PRESSES:x}", count)

    def status_at(self, at: int, hand: int = 4) -> None:
        """A hand reads the keeper's status out of the piece at that time (read back with `status`)."""
        self.unit.hand(hand, at, "open", "memory", self.NAME, 0x100)
        self.unit.hand(hand, at, "view", self.NAME, "read")
        for i in range(len(self.STATUS_WORDS)):
            self.unit.hand(hand, at, "peek", self.NAME, self.STATUS + 4 * i)
        self.unit.hand(hand, at, "unview", self.NAME)

    def status(self, log: str, hand: int = 4) -> list[dict]:
        """Every status a hand read, as a dict by the names of STATUS_WORDS."""
        values = [int(v, 16) for v in re.findall(rf"stand-in: try {hand}: peek {self.NAME} [0-9a-f]+: ([0-9a-f]+)", log)]
        n = len(self.STATUS_WORDS)
        return [dict(zip(self.STATUS_WORDS, values[i:i + n])) for i in range(0, len(values) - n + 1, n)]


class KeeperPlayed:
    """The keeper's part in the piece of shared memory where the keeper and the face meet (struct Meeting in
    src/phone.c), played by the stand-in for a run in which only the face runs: its count goes on, and its status
    says what a test wants the face to hear."""

    def __init__(self, unit: "Unit", size: int = 0x100) -> None:
        self.unit = unit
        unit.own(Face.NAME, size)

    def lives(self, at: int = 0, every: int = 50) -> None:
        self.unit.at(at, "own", Face.NAME, f"{Face.KEEPER_COUNT:x}", "counts", every)

    def gone(self, at: int) -> None:
        self.unit.at(at, "own", Face.NAME, f"{Face.KEEPER_COUNT:x}", "stops")

    def says(self, at: int = 0, **status: int) -> None:
        """Words of the keeper's status by their names (Face.STATUS_WORDS): stage=5, build=1, phase=3, ring=1, ...
        With the phase "the phone draws for the program" (3) the played keeper says what the real one says for the face's
        reading of the ring: one more asking of the phone, and that what comes now is the program's; with any other phase,
        that it is not."""
        if status.get("phase") == 3:
            self.asked = getattr(self, "asked", 0) + 1
            self.unit.at(at, "own", Face.NAME, f"{Face.OURS_COUNT:x}", self.asked)
            self.unit.at(at, "own", Face.NAME, f"{Face.OURS_NOW:x}", 1)
        elif "phase" in status:
            self.unit.at(at, "own", Face.NAME, f"{Face.OURS_NOW:x}", 0)
        for name, value in status.items():
            self.unit.at(at, "own", Face.NAME, f"{Face.STATUS + 4 * Face.STATUS_WORDS.index(name):x}", value)

    def press(self, at: int, finger: int, time: int, count: int) -> None:
        """The keeper has found a press: the finger and the time under which the phone program kept its beginning, and
        then, last, the count of presses found so far. The face gives the car's touch library the notice of it."""
        self.unit.at(at, "own", Face.NAME, f"{Face.PRESS_FINGER:x}", f"{finger},{time}")
        self.unit.at(at, "own", Face.NAME, f"{Face.PRESS_COUNT:x}", count)


# ---- what the made-up decoder hands back, and the made-up graphics library reads (tests/standin.c) ----

def as_given(picture: bytes) -> bytes:
    """A picture as the ring carries it (a length of four bytes in front of each unit) as the decoder is given it: a
    start code in front of each unit."""
    out, at = b"", 0
    while at + 4 <= len(picture):
        length, = struct.unpack_from(">I", picture, at)
        out += b"\0\0\0\1" + picture[at + 4:at + 4 + length]
        at += 4 + length
    return out


def mark_of(given: bytes) -> int:
    """The mark the made-up decoder gives a picture: a checksum of the bytes it was given."""
    return sum_of(given)


def light_of(mark: int, x: int, y: int) -> int:
    """The brightness the made-up decoder puts at a point of the picture with that mark."""
    return ((mark >> (8 * ((x + y) & 3))) + 7 * x + 13 * y) & 0xFF


def brightness(mark: int, width: int, height: int) -> bytes:
    """The brightness of the whole picture, row by row with nothing between the rows."""
    parts = [mark & 0xFF, mark >> 8 & 0xFF, mark >> 16 & 0xFF, mark >> 24 & 0xFF]
    return bytes((parts[(x + y) & 3] + 7 * x + 13 * y) & 0xFF for y in range(height) for x in range(width))
