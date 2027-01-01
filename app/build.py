# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Build Ridgelauncher.

    python build.py unit      the program for the head unit   -> build/app/unit/Ridge.exe
    python build.py pc        the same program for this PC    -> build/app/pc/ridge-pc.exe
    python build.py pcgl      the PC program with the unit's drawing code, for one test
    python build.py standin   the unit's ways on this PC, against a made-up unit (tests/standin.c)
    python build.py piece     the piece for the car's phone program (src/inside): its logic as a test
                              program for this PC                 -> build/app/piece/piece-test.exe
                              and the piece itself, as the unit's program carries it
                                                                  -> build/app/piece/piece.bin, piece.image.inc
    python build.py all       all four
    python build.py clean

The PC build exists so that the program can be run and tested here: it shares
every source file with the unit build except the three that talk to the
platform (entry stub, drawing back end, a few structure layouts).

Needs LLVM (clang, lld-link, llvm-lib, llvm-objdump) and Python 3.10 or newer.
Nothing else: no C library, no platform headers, no third-party build kit.
"""
from __future__ import annotations

import json
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path

APP = Path(__file__).resolve().parent
REPO = APP.parent
OUT = REPO / "build" / "app"
TOKENS = REPO / "design" / "ridge-ds" / "project" / "tokens.json"

sys.path.insert(0, str(APP))
sys.path.insert(0, str(APP / "toolchain"))
import pe  # noqa: E402
import texts  # noqa: E402

#: The order is the order in the finished program. On the unit the entry stubs and the start-up
#: code must come first: everything that runs before the code has been read into memory has to
#: lie in the program's first page (see rt/boot.c).
UNIT_FIRST = ["rt/entry_arm.S"]
#: What every build has: the start-up, the work, the report, the copy.
CORE = ["rt/boot.c", "rt/mem.c", "rt/fmt.c", "rt/div.c", "src/os.c", "src/parts.c", "src/jobs.c", "src/report.c", "src/copy.c",
        "src/hold.c", "src/show.c", "src/status.c", "src/home.c", "src/face.c", "src/h264.c", "src/ring.c", "src/phone.c", "src/second.c", "src/second_face.c", "src/decode.c", "src/decode2.c", "src/picture.c",
        "src/touch.c", "src/app.c"]
#: A screen of its own: text, the screens, the checks of both. Only the builds for a PC have it. The
#: program for the unit has no window and no drawing, and none of this is even compiled into it
#: (decision D-051, after its one start of graphics took the head unit down).
SCREEN = ["src/text.c", "src/ui.c", "src/selftest.c"]
COMMON = CORE + SCREEN
UNIT_SOURCES = UNIT_FIRST + CORE
PC_ONLY = ["src/gfx_soft.c"]

WARNINGS = ["-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter", "-Wno-missing-field-initializers",
            "-Wno-sign-compare"]
FREESTANDING = ["-std=c11", "-ffreestanding", "-fno-builtin", "-fno-stack-protector", "-mno-stack-arg-probe",
                "-fshort-wchar", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables", "-finput-charset=UTF-8"]

#: Any ARMv7-A processor in Thumb-2 state: which processor the unit has is not
#: verified, so nothing is used that only some of them have. That means no
#: divide instruction (rt/div.c does the dividing), no NEON, no unaligned
#: access, and no MOVW/MOVT pairs for addresses (the unit's loader refuses
#: their relocations). The compiler is told not to use the floating-point unit
#: on its own initiative; that the program holds no such instruction and no
#: divide instruction at all is checked after compiling.
UNIT_FLAGS = ["--target=thumbv7-pc-windows-msvc", "-march=armv7-a", "-mthumb", "-mfpu=vfpv3-d16",
              "-mno-unaligned-access", "-fno-vectorize", "-fno-slp-vectorize", "-mno-movt",
              "-mno-implicit-float", "-O2", "-DRIDGE_CE=1",
              # No function may need more than half a page of stack: the unit grows a stack one page
              # at a time, and the compiler's probes for larger frames are switched off.
              "-Wframe-larger-than=2048"]
PC_FLAGS = ["--target=x86_64-pc-windows-msvc", "-mgeneral-regs-only", "-O1", "-g0", "-DRIDGE_CE=0"]
#: A third build: the PC program drawing through EGL and OpenGL ES, over a stand-in for that library.
PCGL_ONLY = ["src/gfx_gles.c", "tests/gl_emulation.c"]
#: A fourth: everything as for the unit, its ways and its structures, but for this PC's processor and
#: with a made-up unit behind the system functions. It runs the branches that only the unit takes,
#: and like the unit's program it has no screen.
STANDIN_ONLY = ["tests/standin.c"]
STANDIN_FLAGS = ["--target=x86_64-pc-windows-msvc", "-mgeneral-regs-only", "-O1", "-g0", "-DRIDGE_CE=1",
                 "-DRIDGE_STANDIN=1"]

#: The piece that runs inside the car's phone program (version 0.9): its logic, which knows nothing of where it
#: runs, and a test program of its own for this PC with a made-up phone link library (tests/piece_harness.c).
PIECE_LOGIC = ["src/inside/piece.c"]
PIECE_TEST = ["tests/piece_harness.c"]
PIECE_TEST_IMPORTS = {"KERNEL32.dll": ["GetStdHandle", "WriteFile", "VirtualAlloc", "ExitProcess", "GetCommandLineW"]}
#: The piece itself, for the unit: a small image of its own that imports nothing. The program carries it as bytes.
PIECE_UNIT = ["src/inside/entry_arm.S", "src/inside/piece.c", "src/inside/piece_unit.c"]
#: The words of the piece's entries, as src/inside/entry_arm.S lists them, each followed by what its last words lead to.
#: The build reads them back out of the finished image: an entry is entered by the car's own code.
PIECE_ENTRIES = {
    "piece_entry_property": ([0xE92D401F, 0xE28D0018, 0xE1A0200E, 0xE1A0400D, 0xE3CDD007, 0xE59FC010, 0xE12FFF3C, 0xE1A0D004,
                              0xE8BD401F, 0xE59FC004, 0xE59CF018], ["piece_property_c", "piece_table"]),
    "piece_entry_session": ([0xE92D4070, 0xE1A04000, 0xE1A05001, 0xE59FC024, 0xE59CC01C, 0xE12FFF3C, 0xE1A00004, 0xE1A01005,
                             0xE1A0600D, 0xE3CDD007, 0xE59FC00C, 0xE12FFF3C, 0xE1A0D006, 0xE8BD8070], ["piece_table", "piece_session_c"]),
    "piece_entry_setup": ([0xE92D401F, 0xE1A03000, 0xE28D0018, 0xE1A01009, 0xE1A0200E, 0xE1A0400D, 0xE3CDD007, 0xE59FC010,
                           0xE12FFF3C, 0xE1A0D004, 0xE8BD401F, 0xE59FC004, 0xE59CF020], ["piece_setup_c", "piece_table"]),
    "piece_entry_thread": ([0xE92D4010, 0xE1A0400D, 0xE3CDD007, 0xE59FC008, 0xE12FFF3C, 0xE1A0D004, 0xE8BD8010], ["piece_thread_c"]),
}

UNIT_IMPORTS = {"COREDLL.dll": ["LoadLibraryW", "GetProcAddressW"]}
PC_IMPORTS = {"KERNEL32.dll": ["LoadLibraryW", "GetProcAddress"]}


def llvm() -> Path:
    for candidate in (os.environ.get("RIDGE_LLVM"), r"C:\Program Files\LLVM\bin"):
        if candidate and (Path(candidate) / "clang.exe").exists():
            return Path(candidate)
    found = shutil.which("clang")
    if found:
        return Path(found).parent
    sys.exit("LLVM was not found. Install it, or point RIDGE_LLVM at its bin folder.")


def run(args: list, quiet: bool = False) -> str:
    done = subprocess.run([str(a) for a in args], capture_output=True, text=True)
    if done.returncode != 0:
        sys.stdout.write(done.stdout)
        sys.stderr.write(done.stderr)
        sys.exit(f"failed: {' '.join(str(a) for a in args[:3])} ...")
    if done.stderr.strip() and not quiet:
        sys.stderr.write(done.stderr)
    return done.stdout


def px(value: str) -> int:
    return int(round(float(value.removesuffix("px"))))


def write_tokens(folder: Path) -> None:
    """Turn the design system's tokens into C constants, so the program cannot drift from them."""
    tokens = json.loads(TOKENS.read_text(encoding="utf-8"))
    lines = ["/* Made by app/build.py from design/ridge-ds/project/tokens.json. Do not edit. */",
             "#ifndef RIDGE_TOKENS_H", "#define RIDGE_TOKENS_H", ""]

    def name(text: str) -> str:
        return text.upper().replace("-", "_")

    for token in tokens["color"]["tokens"]:
        value = token["value"]
        if isinstance(value, dict):
            for theme, colour in value.items():
                lines.append(f"#define TOK_{name(theme)}_{name(token['name'])} 0x{colour.lstrip('#').upper()}")
        elif value.startswith("#"):
            lines.append(f"#define TOK_{name(token['name'])} 0x{value.lstrip('#').upper()}")
    lines.append("")
    for group in ("spacing", "border", "layout"):
        for token in tokens[group]["tokens"]:
            lines.append(f"#define TOK_{name(token['name'])} {px(token['value'])}")
    for token in tokens["duration"]["tokens"]:
        lines.append(f"#define TOK_{name(token['name'])}_MS {int(token['value'].removesuffix('ms'))}")
    lines.append("")
    for group in tokens["type"]["groups"]:
        for style in group["styles"]:
            size = px(style["fontSize"])
            line = style["lineHeight"]
            line = px(line) if isinstance(line, str) else int(size * line + 0.5)
            track = int(round(float(style.get("letterSpacing", "0em").removesuffix("em")) * 1000))
            stem = f"TOK_TYPE_{name(style['name'])}"
            lines += [f"#define {stem}_SIZE {size}", f"#define {stem}_LINE {line}",
                      f"#define {stem}_WEIGHT {style['fontWeight']}", f"#define {stem}_TRACK {track}"]
    lines += ["", "#endif", ""]
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "tokens.h").write_text("\n".join(lines), encoding="utf-8", newline="\n")


def camel(text: str) -> str:
    first, *rest = text.split("-")
    return first + "".join(part.capitalize() for part in rest)


def tokens_js() -> str:
    """The design system's tokens as a JavaScript library for the program's QML (app/qml).

    The same file the C constants are made from, so that the picture the car's Qt draws cannot
    drift from the design system either.
    """
    tokens = json.loads(TOKENS.read_text(encoding="utf-8"))
    themes: dict[str, dict[str, str]] = {"night": {}, "day": {}}
    for token in tokens["color"]["tokens"]:
        if isinstance(token["value"], dict):
            for theme, colour in token["value"].items():
                themes[theme][camel(token["name"])] = colour

    def numbers(group: str, strip: str) -> dict[str, int]:
        return {camel(t["name"].removeprefix(strip)): px(t["value"]) for t in tokens[group]["tokens"]}

    space = {"s" + t["name"].removeprefix("space-"): px(t["value"]) for t in tokens["spacing"]["tokens"]}
    border = {"width" if t["name"] == "border-width" else camel(t["name"].removeprefix("border-")): px(t["value"])
              for t in tokens["border"]["tokens"]}
    layout = numbers("layout", "")
    duration = {camel(t["name"].removeprefix("dur-")): int(t["value"].removesuffix("ms")) for t in tokens["duration"]["tokens"]}
    kinds = {}
    for group in tokens["type"]["groups"]:
        for style in group["styles"]:
            size = px(style["fontSize"])
            line = style["lineHeight"]
            line = px(line) if isinstance(line, str) else int(size * line + 0.5)
            track = round(float(style.get("letterSpacing", "0em").removesuffix("em")) * size, 2)
            kinds[camel(style["name"])] = {"size": size, "line": line, "weight": style["fontWeight"], "track": track}
    lines = ["// Made by app/build.py from design/ridge-ds/project/tokens.json. Do not edit.", ".pragma library", ""]
    for name, value in (("night", themes["night"]), ("day", themes["day"]), ("space", space), ("border", border),
                        ("layout", layout), ("duration", duration), ("type", kinds)):
        lines.append(f"var {name} = {json.dumps(value, indent=4)};")
        lines.append("")
    return "\n".join(lines)


#: The files of the program's picture: what the car's Qt is handed. They lie beside the program. The first two are
#: written by hand (app/qml); the others are made here: the design system's tokens, and from version 1.0 the texts of
#: every language the program carries and the flags beside them (app/texts.py, app/flags.py).
QML = APP / "qml"
TEXTS_FILE = "Texts.js"
FLAGS_PICTURE = "flags.png"
QML_FILES = ["main.qml", "Home.qml", "Tokens.js", TEXTS_FILE, FLAGS_PICTURE]
QML_WRITTEN = ("main.qml", "Home.qml")


#: The mark as a picture: the file a manifest with the large tile names, and the one the program's
#: picture shows at the head of the rail in that tile. Side in pixels, and the clear space the mark
#: needs, as a part of the side. White on a clear ground.
MARK_PICTURE = "appicon.png"
MARK_PICTURE_SIDE = 176
MARK_CLEAR_SPACE = 1 / 7   # one fifth of the mark's width on each side


def mark_picture(side: int = MARK_PICTURE_SIDE) -> bytes:
    sys.path.insert(0, str(REPO / "design" / "brand"))
    import render_mark
    return render_mark.png(side, (255, 255, 255), MARK_CLEAR_SPACE)


def write_qml(folder: Path) -> None:
    """The program's QML beside the program: the two files as they are written, Tokens.js made from the design
    system, the texts and the flags made from the language files, and the picture of the mark that the QML
    names (in the package it is one of the icons)."""
    folder.mkdir(parents=True, exist_ok=True)
    languages = texts.languages()      # stops here, with every reason, when the language files do not hold together
    for name in QML_WRITTEN:
        (folder / name).write_bytes((QML / name).read_bytes())
    (folder / "Tokens.js").write_text(tokens_js(), encoding="utf-8", newline="\n")
    (folder / TEXTS_FILE).write_text(texts.texts_js(languages), encoding="ascii", newline="\n")
    (folder / FLAGS_PICTURE).write_bytes(texts.flags_png(languages))
    (folder / MARK_PICTURE).write_bytes(mark_picture())


def write_texts(folder: Path) -> None:
    """The texts the program itself gives the car (the tile's two lines), in every language, as C."""
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "texts.h").write_text(texts.texts_h(), encoding="utf-8", newline="\n")


def write_mark(folder: Path) -> None:
    """The mark's rectangles as C data, from the one place its geometry is defined."""
    sys.path.insert(0, str(REPO / "design" / "brand"))
    import render_mark
    rows = ",\n".join("    {%d, %d, %d, %d}" % r for r in render_mark.RECTS)
    text = ("/* Made by app/build.py from design/brand/render_mark.py. Do not edit. */\n"
            "#ifndef RIDGE_MARK_H\n#define RIDGE_MARK_H\n\n"
            f"#define MARK_SIDE {render_mark.SIDE}\n"
            "/* left, top, right, bottom on a square of MARK_SIDE units */\n"
            f"static const short mark_rects[][4] = {{\n{rows},\n}};\n\n#endif\n")
    (folder / "mark.h").write_text(text, encoding="utf-8", newline="\n")


def import_library(tools: Path, folder: Path, imports: dict[str, list[str]], machine: str) -> list[Path]:
    made = []
    for dll, names in imports.items():
        stem = dll.split(".")[0].lower()
        definition = folder / f"{stem}.def"
        definition.write_text(f"LIBRARY {dll}\nEXPORTS\n" + "".join(f"  {n}\n" for n in names), encoding="ascii")
        library = folder / f"{stem}.lib"
        run([tools / "llvm-lib.exe", f"/def:{definition}", f"/machine:{machine}", f"/out:{library}"], quiet=True)
        made.append(library)
    return made


def compile_all(tools: Path, folder: Path, sources: list[str], flags: list[str]) -> list[Path]:
    objects = []
    include = [f"-I{APP / 'rt'}", f"-I{APP / 'src'}", f"-I{folder}", f"-I{OUT / 'piece'}"]   # the last: the piece as the program carries it
    for source in sources:
        path = APP / source
        target = folder / (source.replace("/", "_").rsplit(".", 1)[0] + ".obj")
        if source.endswith(".S"):
            run([tools / "clang.exe", flags[0], "-c", path, "-o", target])
        else:
            run([tools / "clang.exe", *flags, *FREESTANDING, *WARNINGS, *include, "-c", path, "-o", target])
        objects.append(target)
    return objects


def unwanted(word: str) -> bool:
    """Is this the name of an instruction the unit's processor may not have, or may not have switched on?

    Every instruction of the floating-point and vector unit has a name that
    starts with a v. The two divide instructions exist on some ARMv7-A
    processors only.
    """
    if word.endswith(":") or word.startswith("."):
        return False                                     # a label or an assembler directive, not an instruction
    word = word.lower().split(".")[0]
    return (word.startswith("v") and word[1:2].isalpha()) or word.startswith(("sdiv", "udiv"))


def walk(code: bytes, marks: list[tuple[int, bool]] | None = None):
    """(offset, first half, second half or None) for every instruction in a stretch of Thumb-2 code.

    A half that starts with 11101, 11110 or 11111 is the first of two; any
    other is an instruction on its own.

    marks, when given, are (offset, is this code?) for the places the linker
    named. At a place that starts code the walk begins afresh, so that it
    cannot stay out of step. A place that is not code is one 32-bit number
    the compiler put between the instructions: its four bytes are stepped
    over, and the walk goes on right behind them.
    """
    places: dict[int, bool] = {}
    for offset, is_code in marks or []:
        offset &= ~1
        places[offset] = places.get(offset, True) and is_code       # a number wins over code at the same place
    events = sorted(places.items())
    at, index = 0, 0
    while at + 1 < len(code):
        if index < len(events) and events[index][0] <= at:
            offset, is_code = events[index]
            index += 1
            at = offset if is_code else offset + 4
            continue
        first, = struct.unpack_from("<H", code, at)
        if first >> 11 < 0b11101:
            yield at, first, None
            at += 2
        else:
            yield at, first, struct.unpack_from("<H", code, at + 2)[0] if at + 3 < len(code) else None
            at += 4


def divide_instructions(code: bytes, marks: list[tuple[int, bool]] | None = None) -> list[int]:
    """Where in a stretch of Thumb-2 machine code a divide instruction stands.

    Read from the bytes themselves, as a second check beside the compiler's
    listings. Both instructions are four bytes: the first half is 0xFB9x
    (signed) or 0xFBBx (unsigned), and the second has 0xF as its first and as
    its third digit. The same bit pattern also turns up as the second half of
    other instructions, which is why the code is walked instruction by
    instruction (see walk).
    """
    return [at for at, first, second in walk(code, marks)
            if second is not None and first & 0xFFF0 in (0xFB90, 0xFBB0) and second & 0xF0F0 == 0xF0F0]


def map_entries(path: Path) -> list[tuple[str, int]]:
    """(name, address within the image) for every line of the linker's map, repeated names included."""
    found = []
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        parts = line.split()
        if len(parts) >= 3 and len(parts[0]) == 13 and parts[0][4] == ":":
            try:
                found.append((parts[1], int(parts[2], 16) - pe.IMAGE_BASE))
            except ValueError:
                pass
    return found


def code_marks(image: "pe.Image", entries: list[tuple[str, int]]) -> list[tuple[int, bool]]:
    """The places in the code that the linker's map names, and whether each starts code or is a number.

    The compiler names every number it puts between instructions .LCPI<n>_<m>.
    The same name occurs once in every source file, so the map's lines are
    taken as they come and not by name.
    """
    text = next(s for s in image.sections() if s.name == ".text")
    return [(value - text.rva, not name.startswith(".LCPI")) for name, value in entries
            if text.rva <= value < text.rva + text.virtual_size]


def float_use(tools: Path, folder: Path, sources: list[str], flags: list[str]) -> list[str]:
    """Every instruction in the compiler's own output that the unit's processor may not have.

    The assembly listing is read instead of the finished image, because an
    image mixes code with address words that a disassembler misreads. The one
    file written in assembly by hand is read as it stands.
    """
    include = [f"-I{APP / 'rt'}", f"-I{APP / 'src'}", f"-I{folder}", f"-I{OUT / 'piece'}"]   # the last: the piece as the program carries it
    hits = []
    for source in sources:
        if source.endswith(".S"):
            listing = "\n".join("\t" + line.split("@")[0].strip()
                                for line in (APP / source).read_text(encoding="utf-8").splitlines())
        else:
            listing = run([tools / "clang.exe", *flags, *FREESTANDING, *include, "-w", "-S", "-o", "-", APP / source],
                          quiet=True)
        for line in listing.splitlines():
            word = line.split()[0] if line.startswith("\t") and line.split() else ""
            if unwanted(word):
                hits.append(f"{source}: {line.strip()}")
    return hits


def map_symbols(path: Path) -> dict[str, int]:
    """Name to address within the image for every symbol the linker listed in its map file."""
    found: dict[str, int] = {}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        parts = line.split()
        if len(parts) >= 3 and len(parts[0]) == 13 and parts[0][4] == ":":
            try:
                found.setdefault(parts[1], int(parts[2], 16) - pe.IMAGE_BASE)
            except ValueError:
                pass
    return found


def layout_problems(image: "pe.Image", symbols: dict[str, int]) -> list[str]:
    """Is the code laid out the way rt/boot.c counts on?

    The entry stubs first; then all of the start-up code, in the first page of
    code; and the marker rt_code_end as the very last thing in the code.
    """
    bad = []
    text = next((s for s in image.sections() if s.name == ".text"), None)
    need = {name: symbols.get(name) for name in ("ridge_entry", "ridge_it_probe", "ridge_start", "rt_library",
                                                 "rt_symbol", "memset", "rt_code_end")}
    missing = sorted(name for name, value in need.items() if value is None)
    if text is None or missing:
        return [f"the map file does not name {missing}" if missing else "the image has no .text section"]
    clean = {name: value & ~1 for name, value in need.items()}
    if clean["ridge_entry"] != text.rva or image.entry != text.rva:
        bad.append(f"the entry stub is at {clean['ridge_entry']:#x}, not first in the code at {text.rva:#x}")
    first_page_end = text.rva + pe.ALIGNMENT
    # rt/mem.c is linked right after rt/boot.c, so its first function marks where the start-up code ends.
    if not clean["ridge_start"] < clean["memset"] <= first_page_end:
        bad.append(f"the start-up code runs from {clean['ridge_start']:#x} to {clean['memset']:#x}, "
                   f"which is not all inside the first page of code (it ends at {first_page_end:#x})")
    for name in ("ridge_it_probe", "rt_library", "rt_symbol"):
        if not text.rva <= clean[name] < clean["memset"]:
            bad.append(f"{name} at {clean[name]:#x} is not in the start-up part of the code")
    end = text.rva + text.virtual_size
    if not end - 16 <= clean["rt_code_end"] < end:      # the marker is an empty function of a few bytes
        bad.append(f"rt_code_end is at {clean['rt_code_end']:#x}, but the code ends at {end:#x}")
    later = sorted(name for name, value in symbols.items()
                   if clean["rt_code_end"] < (value & ~1) < end and name != "rt_code_end")
    if later:
        bad.append(f"code after rt_code_end: {later[:4]}")
    return bad


def build_unit(tools: Path) -> Path:
    folder = OUT / "unit"
    folder.mkdir(parents=True, exist_ok=True)
    write_tokens(folder)
    write_mark(folder)
    write_texts(folder)
    write_qml(folder)
    objects = compile_all(tools, folder, UNIT_SOURCES, UNIT_FLAGS)
    libraries = import_library(tools, folder, UNIT_IMPORTS, "arm")
    raw = folder / "Ridge.linked.exe"
    # The two /section lines mark code and data "not paged": the system is asked to read them
    # into memory whole when the program starts, instead of a page at a time as they are needed.
    run([tools / "lld-link.exe", "/machine:arm", "/subsystem:windows", "/entry:ridge_entry", "/nodefaultlib",
         f"/base:{pe.IMAGE_BASE:#x}", f"/filealign:{pe.ALIGNMENT:#x}", "/merge:.rdata=.data",
         "/section:.text,erp", "/section:.data,rwp", f"/stack:{pe.STACK_RESERVE:#x},{pe.ALIGNMENT:#x}", "/timestamp:0",
         "/debug:none", f"/map:{folder / 'Ridge.map'}", f"/out:{raw}", *objects, *libraries])
    image = pe.Image(raw.read_bytes())
    changes = pe.adapt(image)
    final = folder / "Ridge.exe"
    final.write_bytes(image.data)
    finished = pe.Image(final.read_bytes())
    found = pe.problems(finished, {k: set(v) for k, v in UNIT_IMPORTS.items()})
    found += layout_problems(finished, map_symbols(folder / "Ridge.map"))
    floats = float_use(tools, folder, UNIT_SOURCES, UNIT_FLAGS)
    if floats:
        found.append(f"{len(floats)} instructions the unit's processor may lack, the first is: {floats[0]}")
    code = next(s for s in finished.sections() if s.name == ".text")
    divides = divide_instructions(bytes(finished.data[code.raw_offset:code.raw_offset + code.virtual_size]),
                                  code_marks(finished, map_entries(folder / "Ridge.map")))
    if divides:
        found.append(f"{len(divides)} divide instructions in the finished code, the first at {code.rva + divides[0]:#x}")
    print(f"unit: {final}  {final.stat().st_size} bytes")
    print(pe.describe(pe.Image(final.read_bytes())))
    for line in changes:
        print("  adapted", line)
    if found:
        for line in found:
            print("PROBLEM:", line)
        sys.exit("the unit image did not pass its checks")
    print("  checks passed: header, sections, entry stubs, layout of the code, relocations, imports, "
          "no floating point, no divide instruction")
    return final


def build_pc(tools: Path) -> Path:
    folder = OUT / "pc"
    folder.mkdir(parents=True, exist_ok=True)
    write_tokens(folder)
    write_mark(folder)
    write_texts(folder)
    objects = compile_all(tools, folder, COMMON + PC_ONLY, PC_FLAGS)
    libraries = import_library(tools, folder, PC_IMPORTS, "x64")
    final = folder / "ridge-pc.exe"
    run([tools / "lld-link.exe", "/machine:x64", "/subsystem:console", "/entry:ridge_host_start", "/nodefaultlib",
         "/timestamp:0", "/debug:none", f"/out:{final}", *objects, *libraries])
    print(f"pc:   {final}  {final.stat().st_size} bytes")
    return final


def build_pcgl(tools: Path) -> Path:
    folder = OUT / "pcgl"
    folder.mkdir(parents=True, exist_ok=True)
    write_tokens(folder)
    write_mark(folder)
    write_texts(folder)
    objects = compile_all(tools, folder, COMMON + PCGL_ONLY, PC_FLAGS + ["-DRIDGE_GL_EMULATION=1"])
    libraries = import_library(tools, folder, PC_IMPORTS, "x64")
    final = folder / "ridge-pcgl.exe"
    run([tools / "lld-link.exe", "/machine:x64", "/subsystem:console", "/entry:ridge_host_start", "/nodefaultlib",
         "/timestamp:0", "/debug:none", f"/out:{final}", *objects, *libraries])
    print(f"pcgl: {final}  {final.stat().st_size} bytes")
    return final


def build_piece(tools: Path) -> Path:
    """The piece's logic with its test program for this PC."""
    folder = OUT / "piece"
    folder.mkdir(parents=True, exist_ok=True)
    objects = compile_all(tools, folder, PIECE_LOGIC + PIECE_TEST, PC_FLAGS)
    libraries = import_library(tools, folder, PIECE_TEST_IMPORTS, "x64")
    final = folder / "piece-test.exe"
    run([tools / "lld-link.exe", "/machine:x64", "/subsystem:console", "/entry:piece_test_start", "/nodefaultlib",
         "/timestamp:0", "/debug:none", f"/out:{final}", *objects, *libraries])
    print(f"piece: {final}  {final.stat().st_size} bytes")
    return final


#: The second keeper (src/second.c, as it is built for the unit) with a made-up phone program around it, the piece's logic
#: inside that: a test program for this PC (tests/second_harness.c).
SECOND_TEST = ["tests/second_harness.c", "src/second.c", "src/inside/piece.c", "src/h264.c", "rt/fmt.c", "rt/mem.c"]
SECOND_TEST_PLAIN = ["src/phone.c"]   # for the checksum of the phone program's build: the part of it every build has
SECOND_TEST_IMPORTS = {"KERNEL32.dll": ["GetStdHandle", "WriteFile", "VirtualAlloc", "ExitProcess", "GetCommandLineW", "CreateThread", "Sleep",
                                        "GetTickCount", "InitializeCriticalSection", "EnterCriticalSection", "LeaveCriticalSection"]}


def build_second_test(tools: Path) -> Path:
    folder = OUT / "second"
    folder.mkdir(parents=True, exist_ok=True)
    objects = compile_all(tools, folder, SECOND_TEST, STANDIN_FLAGS) + compile_all(tools, folder, SECOND_TEST_PLAIN, PC_FLAGS)
    libraries = import_library(tools, folder, SECOND_TEST_IMPORTS, "x64")
    final = folder / "second-test.exe"
    run([tools / "lld-link.exe", "/machine:x64", "/subsystem:console", "/entry:second_test_start", "/nodefaultlib",
         "/timestamp:0", "/debug:none", f"/out:{final}", *objects, *libraries])
    print(f"piece: {final}  {final.stat().st_size} bytes")
    return final


#: The face's part of the second picture (src/second_face.c, as it is built for the unit) with everything around it made up:
#: a test program for this PC (tests/face2_harness.c).
FACE2_TEST = ["tests/face2_harness.c", "src/second_face.c", "src/parts.c", "src/h264.c", "rt/fmt.c", "rt/mem.c"]


def build_face2_test(tools: Path) -> Path:
    folder = OUT / "face2"
    folder.mkdir(parents=True, exist_ok=True)
    write_tokens(folder)   # the face's part takes the mark's times and its colour from the design system (version 0.10)
    write_mark(folder)
    objects = compile_all(tools, folder, FACE2_TEST, STANDIN_FLAGS)
    imports = {"KERNEL32.dll": SECOND_TEST_IMPORTS["KERNEL32.dll"] + ["VirtualQuery", "GetCurrentThreadId"]}
    libraries = import_library(tools, folder, imports, "x64")
    final = folder / "face2-test.exe"
    run([tools / "lld-link.exe", "/machine:x64", "/subsystem:console", "/entry:face2_test_start", "/nodefaultlib",
         "/timestamp:0", "/debug:none", f"/out:{final}", *objects, *libraries])
    print(f"piece: {final}  {final.stat().st_size} bytes")
    return final


#: The part that leads the driver display's plane to a picture of our own (src/plane2.inc) with a made-up display driver:
#: a test program for this PC (tests/plane2_harness.c).
PLANE2_TEST = ["tests/plane2_harness.c", "rt/fmt.c", "rt/mem.c"]
PLANE2_TEST_IMPORTS = {"KERNEL32.dll": ["GetStdHandle", "WriteFile", "ExitProcess", "GetCommandLineW"]}


def build_plane2_test(tools: Path) -> Path:
    folder = OUT / "plane2"
    folder.mkdir(parents=True, exist_ok=True)
    objects = compile_all(tools, folder, PLANE2_TEST, STANDIN_FLAGS)
    libraries = import_library(tools, folder, PLANE2_TEST_IMPORTS, "x64")
    final = folder / "plane2-test.exe"
    run([tools / "lld-link.exe", "/machine:x64", "/subsystem:console", "/entry:plane2_test_start", "/nodefaultlib",
         "/timestamp:0", "/debug:none", f"/out:{final}", *objects, *libraries])
    print(f"piece: {final}  {final.stat().st_size} bytes")
    return final


def piece_sum(data: bytes) -> int:
    """The sum the program knows its piece by (the same kind of sum as the one the phone program's build is known by)."""
    value = 0x811C9DC5
    for at in range(0, len(data) - 3, 4):
        value = ((value ^ struct.unpack_from("<I", data, at)[0]) * 0x01000193) & 0xFFFFFFFF
    return value


def build_piece_image(tools: Path) -> Path:
    """The piece for the unit: compiled like the unit's program, linked as an image of its own, and laid out flat, with the
    list of the words that hold an address (they are moved by where the piece is placed) and the places of its entries and
    its table. Written as a file of C that the program is compiled with."""
    folder = OUT / "piece" / "unit"
    folder.mkdir(parents=True, exist_ok=True)
    objects = compile_all(tools, folder, PIECE_UNIT, UNIT_FLAGS)
    raw = folder / "piece.linked.dll"
    run([tools / "lld-link.exe", "/machine:arm", "/dll", "/noentry", "/nodefaultlib", f"/base:{pe.IMAGE_BASE:#x}",
         f"/filealign:{pe.ALIGNMENT:#x}", "/merge:.rdata=.data", "/timestamp:0", "/debug:none",
         f"/map:{folder / 'piece.map'}", f"/out:{raw}", *objects])
    image = pe.Image(raw.read_bytes())
    parts = [s for s in image.sections() if s.name != ".reloc"]
    first = min(s.rva for s in parts)
    flat = bytearray(max(s.rva + s.virtual_size for s in parts) - first)
    for s in parts:
        held = min(s.raw_size, s.virtual_size)
        flat[s.rva - first:s.rva - first + held] = image.data[s.raw_offset:s.raw_offset + held]
    while len(flat) % 4:
        flat.append(0)
    symbols = {name: (rva & ~1) - first for name, rva in map_symbols(folder / "piece.map").items()}
    found = []
    kinds = sorted({kind for _, kind in image.relocations()})
    if [k for k in kinds if k not in (0, 3)]:
        found.append(f"a word of the piece is moved in a way the program cannot move it (kinds {kinds})")
    moves = sorted(rva - first for rva, kind in image.relocations() if kind == 3)
    if image.imports():
        found.append(f"the piece imports something: {image.imports()}")
    if sorted(s.name for s in parts) != [".data", ".text"]:
        found.append(f"the piece has other parts than code and data: {[s.name for s in parts]}")
    linked_at = pe.IMAGE_BASE + first
    for name, (words, leads) in PIECE_ENTRIES.items():
        at = symbols.get(name)
        if at is None or at % 4:
            found.append(f"{name} is not in the piece at a multiple of four")
            continue
        got = list(struct.unpack_from(f"<{len(words)}I", flat, at))
        if got != words:
            found.append(f"{name} does not hold the words src/inside/entry_arm.S lists: {[hex(w) for w in got]}")
        for i, target in enumerate(leads):
            word = struct.unpack_from("<I", flat, at + 4 * (len(words) + i))[0]
            want = linked_at + symbols.get(target, -1)
            if (word & ~1) != want or at + 4 * (len(words) + i) not in moves:
                found.append(f"the word behind {name} that is to lead to {target} holds {word:#x}, not {want:#x}, or is not moved with the piece")
            if target.endswith("_c") and not word & 1:
                found.append(f"{name} would enter {target} as ARM code")
    floats = float_use(tools, folder, PIECE_UNIT, UNIT_FLAGS)
    if floats:
        found.append(f"{len(floats)} instructions the unit's processor may lack, the first is: {floats[0]}")
    code = next(s for s in image.sections() if s.name == ".text")
    divides = divide_instructions(bytes(image.data[code.raw_offset:code.raw_offset + code.virtual_size]),
                                  code_marks(image, map_entries(folder / "piece.map")))
    if divides:
        found.append(f"{len(divides)} divide instructions in the piece's code, the first at {code.rva + divides[0]:#x}")
    if found:
        for line in found:
            print("PROBLEM:", line)
        sys.exit("the piece did not pass its checks")
    out = OUT / "piece"
    (out / "piece.bin").write_bytes(flat)
    names = [("PIECE_IMAGE_TABLE", "piece_table"), ("PIECE_IMAGE_ENTRY_PROPERTY", "piece_entry_property"),
             ("PIECE_IMAGE_ENTRY_SESSION", "piece_entry_session"), ("PIECE_IMAGE_ENTRY_SETUP", "piece_entry_setup"),
             ("PIECE_IMAGE_ENTRY_THREAD", "piece_entry_thread")]
    lines = ["/* Made by app/build.py from src/inside: the piece for the car's phone program, as the program carries it. */",
             f"#define PIECE_IMAGE_BYTES {len(flat)}u",
             f"#define PIECE_IMAGE_HELD {max(s.rva - first + min(s.raw_size, s.virtual_size) for s in parts)}u /* the rest is nought */",
             f"#define PIECE_IMAGE_LINKED_AT {linked_at:#x}u /* where its words that hold an address take it to lie */",
             f"#define PIECE_IMAGE_CODE_BYTES {code.virtual_size}u",
             f"#define PIECE_IMAGE_SUM {piece_sum(bytes(flat)):#010x}u"]
    lines += [f"#define {define} {symbols[symbol]:#x}u" for define, symbol in names]
    lines.append(f"#define PIECE_IMAGE_MOVES {len(moves)}u")
    lines.append("static const unsigned short piece_image_moves[PIECE_IMAGE_MOVES] = {" + ", ".join(str(m) for m in moves) + "};")
    held = lines[2].split()[2].rstrip("u")
    body = bytes(flat[:int(held)])
    lines.append("static const unsigned char piece_image[PIECE_IMAGE_HELD] = {")
    lines += ["    " + ", ".join(str(b) for b in body[i:i + 32]) + "," for i in range(0, len(body), 32)]
    lines.append("};")
    (out / "piece.image.inc").write_text("\n".join(lines) + "\n", encoding="ascii")
    print(f"piece: {out / 'piece.bin'}  {len(flat)} bytes ({code.virtual_size} of code, {len(moves)} words moved with it), "
          f"sum {piece_sum(bytes(flat)):#010x}; its entries hold the words they are to hold")
    return out / "piece.bin"


def build_standin(tools: Path) -> Path:
    folder = OUT / "standin"
    folder.mkdir(parents=True, exist_ok=True)
    write_tokens(folder)
    write_mark(folder)
    write_texts(folder)
    write_qml(folder)
    objects = compile_all(tools, folder, CORE + STANDIN_ONLY, STANDIN_FLAGS)
    libraries = import_library(tools, folder, PC_IMPORTS, "x64")
    final = folder / "ridge-standin.exe"
    run([tools / "lld-link.exe", "/machine:x64", "/subsystem:console", "/entry:ridge_host_start", "/nodefaultlib",
         "/timestamp:0", "/debug:none", f"/out:{final}", *objects, *libraries])
    print(f"standin: {final}  {final.stat().st_size} bytes")
    return final


def main(argv: list[str]) -> int:
    what = argv[0] if argv else "all"
    if what == "clean":
        shutil.rmtree(OUT, ignore_errors=True)
        return 0
    if what not in ("unit", "pc", "pcgl", "standin", "piece", "all"):
        print(__doc__)
        return 2
    tools = llvm()
    if what in ("piece", "standin", "unit", "all"):
        build_piece_image(tools)       # first: the unit's program carries the piece, and so does the one for the made-up unit
    if what in ("piece", "all"):
        build_piece(tools)
        build_second_test(tools)
        build_face2_test(tools)
        build_plane2_test(tools)
    if what in ("pc", "all"):
        build_pc(tools)
    if what in ("pcgl", "all"):
        build_pcgl(tools)
    if what in ("standin", "all"):
        build_standin(tools)
    if what in ("unit", "all"):
        build_unit(tools)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
