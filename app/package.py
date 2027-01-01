# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Make the USB package of Ridgelauncher.

    python app/package.py            check everything and show what would be built
    python app/package.py --write    write the package and record its version in the ledger
    python app/package.py --write --part-number 31667039 --version RA
                                     the same, labelled with another part number and a chosen version
    python app/package.py --write --version XX
                                     the same, with two letters of one's own: the way for a PC on which the check
                                     left tests out for want of the car's own files (a bare --write is refused there)

A package is written only for a program that has passed the whole test suite:
run python app/check.py first. It notes which program passed, and this script
compares the program it builds with that note, byte for byte by SHA-256.

app/prepare.py does all of this in one step and is the usual way in.

The container borrows the part number of the unit's Gracenote part. The
packer's default is the one the published method uses. Volvo's own Gracenote
update for this market shows the number our car really has; if it differs,
build again with --part-number.

The steps: build the program for the unit from the sources as they are now,
with every check of the build; draw the icons from the mark; write the app's
manifest; then let our own packer (tools/ihupack) build the package and read
it back. Everything lands in build/app/package/, which is not kept in version
control. The program is always built anew, so a package can never carry a
program older than the sources beside it.

Nothing here puts anything on a USB stick. That is a separate, deliberate
step: python -m ihupack to-stick.
"""
from __future__ import annotations

import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path

APP = Path(__file__).resolve().parent
REPO = APP.parent
OUT = REPO / "build" / "app" / "package"
PACKER = REPO / "tools" / "ihupack"
LEDGER = REPO / "packages" / "ledger.json"

sys.path.insert(0, str(APP))
sys.path.insert(0, str(APP / "toolchain"))
sys.path.insert(0, str(REPO / "design" / "brand"))
sys.path.insert(0, str(PACKER))
import build  # noqa: E402
import check  # noqa: E402
import pe  # noqa: E402
import render_mark  # noqa: E402
from ihupack.manifest import AppManifest  # noqa: E402

VERSION = "1.0.0"
#: The folder the package installs into. A new one for the second package: everything in it is
#: then a new file, and nothing rests on whether the USB route replaces a file that is already
#: there, which is not known. Used so far: 0x48410001, a probe that was never installed;
#: 0x48410002, the first package (program 0.1.0, tile "Ridge", T-0006); 0x48410003, the second
#: (program 0.2.2, tile "Ridge 2", T-0007). The owner removed both apps in the car afterwards;
#: what that left in their folders is not known, so the third package gets a folder of its own too.
#: 0x48410004, the third (program 0.2.2, tile "Ridge 3", T-0008); it is still in the car. The fourth,
#: with program 0.3.0, got 0x48410005 by the same rule: nothing rests on replacing a file (tile
#: "Ridge 4", T-0010). The fifth, with program 0.4.0 and its picture, got 0x48410006 (tile "Ridge 5",
#: T-0011). The sixth, with program 0.4.1, got 0x48410007 (tile "Ridge 6", T-0013). The seventh, with
#: program 0.5.0, the first that can change memory, got 0x48410008 (tile "Ridge 7", T-0012). The eighth,
#: with program 0.5.1, got 0x48410009; its record of changed words is its own, in its own data folder
#: (tile "Ridge 8", T-0014). The ninth, with program 0.6.0, which can move the phone picture's plane, got
#: 0x4841000A (tile "Ridge 9", T-0015). The tenth, with program 0.7.0, which can show its face during a phone
#: session and reads every register of the display unit that the car's own library names, got 0x4841000B
#: (tile "Ridge 10", T-0016). The eleventh, with program 0.7.1, whose change line can say which class its
#: numbers are part of, got 0x4841000C (tile "Ridge 11", T-0017). The twelfth, with program 0.8.0, which keeps
#: the phone drawing for its own large view and shows that picture itself, got 0x4841000D (tile "Ridge 12",
#: T-0018). The thirteenth, with program 0.8.1, which gives the decoder its buffers back at once and copies only
#: the newest picture out, got 0x4841000E (tile "Ridge 13", T-0019). The fourteenth, with program 0.8.2, which
#: takes whatever area for touches the car has for the car's own and can keep a session for a whole drive, got
#: 0x4841000F (tile "Ridge 14", T-0020). The fifteenth, with program 0.8.3, which does its work anew at every start
#: when the stick says so (a phone session at every drive, with the stick left in the car), got 0x48410010 (tile
#: "Ridge 15", T-0021). The sixteenth, with program 0.9.0, which places a piece of its own in the car's phone program so
#: that the phone is told of a second screen, and shows that screen's picture in the driver display, got 0x48410011 (tile
#: "Ridge 16", T-0022). The seventeenth, with program 0.10.0, the first that works with no stick in the car and the first
#: whose tile has the product's name and no number (decisions D-114 and D-120), got 0x48410012 (tile "Ridge", T-0023; the
#: first version given out). The eighteenth, with program 1.0.0, whose page speaks ten languages and lets the driver
#: choose (decisions D-125, D-130 and D-131), gets 0x48410013: a folder of its own once more, so its settings and its
#: record of starts begin anew, and version 0.10.0 is taken out of the car before it goes in.
PACKAGE_ID = "0x48410013"
APP_PART_NUMBER = "48410013AA"  # the app's own number in its manifest, not the container's
#: Every version brings its program under a file name that has never been on a unit, and the
#: manifest is what switches to it. Whether the USB route replaces a file that is already there
#: is not known, and a file that is in use cannot be replaced; a new name needs neither.
PROGRAM = "Ridge18.exe"
#: Names of earlier programs to carry the same program under as well, in the same folder, so that an
#: old name becomes harmless where replacing works. Empty since the package has a folder of its
#: own: there is nothing in it to replace, and the package has the four files of the one the car
#: accepted on 2026-12-25.
EARLIER_PROGRAMS = ()
#: Programs that are never packed again, by SHA-256: 0.1.0 took the head unit down at the start
#: of its own graphics (test T-0006, decision D-051).
NEVER_AGAIN = {"9b477bc24f7e8e9e199c9c0bc35d91c043e57f81098a858a2ad2d8d64487410e"}
#: What makes a window, brings one to the front, makes a surface to draw on, shows text, or clears
#: what is drawn. A program for the unit that holds one of these names is not packed.
#: Until version 0.8 every name of the graphics library was on this list (decision D-051). Decision
#: D-098 changed that to: the program may ask the graphics library to draw one rectangle at the one
#: moment Qt hands it, inside Qt's own drawing (src/picture.c). So the library's own name and the
#: functions of GRAPHICS_ALLOWED may be in the program, and no other function of that library; what
#: makes a window or a surface stays forbidden as it was.
NO_SCREEN = ["CreateWindow", "RegisterClass", "DestroyWindow", "SetForegroundWindow", "SetWindowPos", "ShowWindow",
             "BringWindowToTop", "SetActiveWindow", "SetFocus", "DefWindowProc", "DispatchMessage", "PeekMessage",
             "GetMessage", "BeginPaint", "EndPaint", "GetDC", "ReleaseDC", "CreateCompatibleDC", "CreateDIBSection",
             "ExtTextOut", "CreateFont", "EnumFontFamilies", "GetWindowText", "BitBlt", "egl", "libEGL",
             "glClear", "ddraw", "DirectDraw"]
#: Every function of the graphics library the program for the unit may hold the name of: the list of
#: src/picture.c, word for word (a test holds the two together).
GRAPHICS_ALLOWED = ["glGetError", "glGetIntegerv", "glIsEnabled", "glEnable", "glDisable", "glViewport", "glActiveTexture",
                    "glBindTexture", "glGenTextures", "glTexImage2D", "glTexSubImage2D", "glTexParameteri", "glPixelStorei",
                    "glCreateShader", "glShaderSource", "glCompileShader", "glGetShaderiv", "glGetShaderInfoLog",
                    "glCreateProgram", "glAttachShader", "glBindAttribLocation", "glLinkProgram", "glGetProgramiv",
                    "glUseProgram", "glGetUniformLocation", "glUniform1i", "glEnableVertexAttribArray",
                    "glDisableVertexAttribArray", "glVertexAttribPointer", "glGetVertexAttribiv", "glBindBuffer", "glDrawArrays"]
DEFAULT_PART = "31667039"       # the part the car has accepted a package of ours under (T-0006): its Gracenote data
#: The name on the tile. Until version 0.10 it changed with every package that went into the car
#: ("Ridge 2" to "Ridge 16"): a tile that showed the new name was built from the new manifest. From
#: version 0.10 it is the product's name and nothing else (decisions D-114 and D-120); which version
#: a tile belongs to is said by the program's own page, under "Om Ridge", and by its folder.
TILE_NAME = "Ridge"
APP_VERSION = 100018           # ApplicationVersion in the manifest; the first package had 100000
#: file name, side in pixels. White on a clear background, with the clear space the mark needs.
#: The unit's own apps point both of their first two icon entries at one 84-pixel file; so do we.
#: The third is the picture a manifest with the large tile names under AppIcon. Each of the car's
#: own five apps has the large tile switched on and carries such a file, 176 pixels in four of
#: them (read from the unit's files, 2026-12-27); a manifest that names a file is given the file.
ICONS = (("icon.png", 84), ("miniicon.png", 80), (build.MARK_PICTURE, build.MARK_PICTURE_SIDE))
#: Languages the name is given for, as the unit's own apps do for the tile name and the spoken name.
LANGUAGES = ("ENG_UK", "ENG_US")
CLEAR_SPACE = build.MARK_CLEAR_SPACE   # one place for it: the program's picture shows the same file (app/build.py)


def screen_names(image: bytes) -> list[str]:
    """The names of NO_SCREEN that a program image holds, as a function it could call or a library it could load.

    The copy plan inside the program names libraries whose memory it copies out of the programs
    that have them loaded. Those lines are text for the copy and are not counted.
    """
    import stick
    for line in stick.built_in_plan():
        if line.startswith("memory "):
            image = image.replace(line.encode("ascii") + b"\n", b"")
    wide = image.decode("utf-16-le", "replace") + image[1:].decode("utf-16-le", "replace")   # library names are wide text
    found = [name for name in NO_SCREEN if name.encode("ascii") in image or name in wide]
    # A function of the graphics library that is not on the list of the ones the program may call.
    import re
    for name in sorted(set(re.findall(rb"(?<![A-Za-z0-9_])gl[A-Z][A-Za-z0-9]+(?=\0)", image))):
        if name.decode("ascii") not in GRAPHICS_ALLOWED:
            found.append(name.decode("ascii"))
    return found


def refusal(image: bytes) -> str | None:
    """Why this program must not be packed for a unit, or None."""
    if hashlib.sha256(image).hexdigest() in NEVER_AGAIN:
        return "this is the program that took the head unit down on 2026-12-25 (T-0006); it is never packed again"
    found = screen_names(image)
    if found:
        return "the program holds names of things that make a window or draw (D-051): " + ", ".join(found)
    return None


#: Our own series of the two letters a package is labelled with: RA to RZ, then SA to SZ, and so on to ZZ. (Until
#: version 1.0 it ended at RZ, and RY was the last but one.)
SERIES = [first + second for first in "RSTUVWXYZ" for second in "ABCDEFGHIJKLMNOPQRSTUVWXYZ"]


def next_version(part_number: str, ledger_file: Path | None = None) -> str:
    """The next version of our own series that the ledger does not hold for this part: the one after the latest of the
    series that it holds. The head unit skips a package whose letters are the ones it has recorded; whether it also
    wants later ones is not known, so the series only ever goes on, and never back to letters that were passed over."""
    ledger_file = LEDGER if ledger_file is None else ledger_file
    ledger = json.loads(ledger_file.read_text(encoding="utf-8")) if ledger_file.exists() else {}
    used = {entry["version"] for entry in ledger.get("parts", {}).get(part_number, [])}
    latest = max((SERIES.index(version) for version in used if version in SERIES), default=-1)
    if latest + 1 < len(SERIES):
        return SERIES[latest + 1]
    sys.exit(f"all versions {SERIES[0]} to {SERIES[-1]} are used for part {part_number}")


def packer(*args: str) -> str:
    done = subprocess.run([sys.executable, "-m", "ihupack", *args], cwd=PACKER, capture_output=True, text=True)
    if done.returncode != 0:
        sys.stdout.write(done.stdout)
        sys.stderr.write(done.stderr)
        sys.exit(f"the packer failed on: {args[0]}")
    return done.stdout


def main(argv: list[str]) -> int:
    write = "--write" in argv
    # Without other words the package is for the part the car has accepted one under, with the next
    # version of our own series that the ledger does not hold: a bare --write must never give a
    # package for another part.
    part_number = argv[argv.index("--part-number") + 1] if "--part-number" in argv else DEFAULT_PART
    version = argv[argv.index("--version") + 1] if "--version" in argv else next_version(part_number)
    image_path = build.build_unit(build.llvm())     # stops here if the build or one of its checks fails
    found = pe.problems(pe.Image(image_path.read_bytes()), {k: set(v) for k, v in build.UNIT_IMPORTS.items()})
    if found:
        sys.exit("the program image does not pass its checks:\n  " + "\n  ".join(found))
    print(f"program: {image_path.name}, {image_path.stat().st_size} bytes, "
          f"sha256 {hashlib.sha256(image_path.read_bytes()).hexdigest()}")
    refused = refusal(image_path.read_bytes())
    if refused:
        sys.exit("No package is made: " + refused)
    tested, sentence = check.state(image_path)
    print(f"tests:   {sentence}\n")
    if write and tested != "tested":
        sys.exit("No package was written: what goes on a stick for the car must be a program that has passed the tests.")
    # The next letters of the ledger are our own series: a package that takes them is made only where every test ran.
    # On a PC without copies of the car's own files the check passes with a few tests left out (check.py says which),
    # and a package made there carries letters of its maker's own choosing. So a bare --write is refused there: here,
    # too, should the copies ever be missing, which would otherwise go unseen.
    try:
        left_out = json.loads(check.NOTE.read_text(encoding="utf-8")).get(check.LEFT_OUT, []) if tested == "tested" else []
    except (OSError, ValueError):
        left_out = []
    if write and left_out and "--version" not in argv:
        sys.exit(f"No package was written: {len(left_out)} of the tests were left out of the check on this PC, for want of the car's own files, "
                 "and the next letters of the ledger are for packages made where every test ran. Choose two letters of your own: "
                 "python app/package.py --write --version XX")

    # A dry run builds beside the real folder: looking must not remove the package a stick was written from.
    out = OUT if write else OUT.parent / "package-dry-run"
    files = out / "files"
    shutil.rmtree(out, ignore_errors=True)
    files.mkdir(parents=True)
    for name in (PROGRAM, *EARLIER_PROGRAMS):
        shutil.copyfile(image_path, files / name)
    for name, side in ICONS:
        (files / name).write_bytes(render_mark.png(side, (255, 255, 255), CLEAR_SPACE))
    # The files of the program's picture, beside the program: what the car's Qt is handed (src/face.c).
    for name in build.QML_FILES:
        shutil.copyfile(image_path.parent / name, files / name)
    # The large tile is switched on from version 0.4 (decision D-067): it is the state in which an app
    # of the car's kind draws, and the program's picture is shown nowhere else. An app with it may be
    # started by the home screen on its own; every start of this program is harmless without the
    # stick, and with it the face is shown only as long as every earlier one came up whole (app.c).
    manifest = AppManifest(package_id=int(PACKAGE_ID, 16), part_number=APP_PART_NUMBER, view_process=PROGRAM,
                           name=TILE_NAME, project=Path(PROGRAM).stem, app_version=APP_VERSION, icon="icon.png", icon_ota="icon.png", icon_minimized="miniicon.png",
                           maximized_tile=True, app_icon="appicon.png",
                           names={language: TILE_NAME for language in LANGUAGES},
                           tts_names={language: TILE_NAME for language in LANGUAGES})
    (files / "ManifestFile.ini").write_bytes(manifest.encode())

    package = out / f"ridge-{VERSION}.vbf"
    # The manifest first, as in the package the car has accepted; then the program under its new name.
    carried = ["ManifestFile.ini", PROGRAM, *EARLIER_PROGRAMS, *(name for name, _ in ICONS), *build.QML_FILES]
    args = ["build", "-o", str(package), "--package-id", PACKAGE_ID, "--ledger", str(LEDGER),
            "--note", f"Ridgelauncher {VERSION}, program sha256 {hashlib.sha256(image_path.read_bytes()).hexdigest()[:16]}"]
    for name in carried:
        args += ["-f", str(files / name)]
    if part_number:
        args += ["--part-number", part_number]
    if version:
        args += ["--version", version]
    if not write:
        args.append("--dry-run")
    print(packer(*args))
    if not write:
        print("Dry run. Nothing was written and no version was used. Add --write to build the package.")
        return 0
    print(packer("inspect", str(package)))
    print(f"package: {package}")
    print(f"sha256:  {hashlib.sha256(package.read_bytes()).hexdigest()}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
