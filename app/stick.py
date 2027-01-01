# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Prepare a USB stick for a run of Ridgelauncher in the car.

    python app/stick.py D:\\                 show what would be put on the stick
    python app/stick.py D:\\ --write         put it there and read it back
    python app/stick.py D:\\ --no-package    only the RIDGE folder (the app is already installed)
    python app/stick.py D:\\ --logs-only     the folder RIDGE with nothing in it (from version 1.0): a stick that asks for
                                            nothing. Put in during a drive, or left in over a start, it gets what the unit
                                            holds for it, the logs of the drives without a stick, and nothing else: no
                                            report of the unit and none of its lists. With the package, unless
                                            --no-package is said too; every file this tool ever put into RIDGE is removed
    python app/stick.py D:\\ --files-only    also a plan that keeps to files: nothing about other programs or windows
    python app/stick.py D:\\ --tries 1       how many pieces of work the stick allows (2 if not given; 1 if not given
                                            on a stick with --changes: a second piece of work would carry out the
                                            lines that change something a second time, as it did in test T-0012)
    python app/stick.py D:\\ --plan FILE     that file becomes RIDGE\\plan.txt
    python app/stick.py D:\\ --hold FILE     that file becomes RIDGE\\hold.txt: what is read during a phone session
    python app/stick.py D:\\ --show          RIDGE\\show.txt: try to show a number on the tile when all work is done
    python app/stick.py D:\\ --face          RIDGE\\face.txt: show where the work stands, on the tile and in a picture
                                            of the program's own that the car's Qt draws (from version 0.4)
    python app/stick.py D:\\ --face --large  also RIDGE\\large.txt: once the picture has come up whole it offers a
                                            button for the large view, the car's page group view
    python app/stick.py D:\\ --face --large --hole
                                            also RIDGE\\hole.txt: once the large view has been up for a while, a part
                                            of it is left undrawn, to see what the car has under an app's picture
                                            (from version 0.7.0)
    python app/stick.py D:\\ --anew --tries N
                                            also RIDGE\\anew.txt: the stick's word that work which is done may be done
                                            anew at the next start, N pieces of work in all (from version 0.8.3,
                                            decision D-104): a phone session at every drive, with the stick left in the
                                            car. Without it work that is done is never done again with the same stick
    python app/stick.py D:\\ --anew --tries N --later-plan FILE --later-hold FILE
                                            also RIDGE\\later-plan.txt and RIDGE\\later-hold.txt: the plans of every
                                            piece of work after the first that was done (from version 0.8.3). The
                                            first piece can then read what no later one has any need of
    python app/stick.py D:\\ --plan FILE --hold FILE --changes
                                            also RIDGE\\write.txt: the stick's word that the lines "change" and
                                            "restore" in those two plans are carried out (from version 0.5). The
                                            lines are printed; the owner's yes is to exactly those lines
    python app/stick.py D:\\ --clear --copied FOLDER
                                            first take off what an earlier run left: RIDGE\\out, if every file
                                            of it lies in FOLDER (a copy of the stick), and earlier packages
                                            of ours that the ledger records

What goes on the stick:

    <part><version>.vbf     the package made by app/package.py --write, in the top folder
    Sensus Update SPA (Sensus Update SPA (Gracenote))\\<part><version>.vbf
                            the same package once more, where Volvo's own download
                            program puts its Gracenote update
    RIDGE\\                  marks the stick as prepared; Ridge writes below RIDGE\\out
    RIDGE\\auto.txt          makes Ridge start copying as soon as it runs

The package is named the way Volvo's own is: part number and version, as in
31667039AA.vbf. Volvo's download program was seen by us to make the folder
above and put its file there; the public description of the method says to
copy the file to a stick, which is taken to mean the top folder. Which of the
two the car looks in is not known, so the package lies in both. It is the
same file with the same part number and version, and the car is said to skip
a package whose version it has already recorded, so the second one found
does nothing.
    RIDGE\\again.txt         how many pieces of work Ridge may do with this stick. One that
                            was cut short is followed by one that keeps to files; after
                            that, touching the tile starts nothing
    RIDGE\\plan.txt          only with --files-only: the program's own list of what to copy,
                            without the lines that ask about other programs or about windows
    RIDGE\\write.txt         only with --changes: without it the program changes nothing in the
                            memory of any other program, whatever a plan says

The stick may hold one package only. If another package file lies on it,
Volvo's own Gracenote update for one, the car may take that one and not
ours, so this script stops and names it. Keep Volvo's update on another
stick.

A RIDGE\\plan.txt replaces the program's own list. One that is already on the
stick is therefore never passed over in silence: say --keep-plan to use it as
it is, or --drop-plan to remove it.

Putting an installable package on a stick is the last step before the car.
The owner approves it each time (working rule 3). This script refuses to
write to anything that is not a removable drive.
"""
from __future__ import annotations

import hashlib
import json
import re
import sys
from pathlib import Path

APP = Path(__file__).resolve().parent
REPO = APP.parent
sys.path.insert(0, str(REPO / "tools" / "ihupack"))
sys.path.insert(0, str(APP))

from ihupack import stick as usb  # noqa: E402
import package  # noqa: E402

AUTO_TEXT = ("This file makes Ridgelauncher start its copy as soon as it runs.\r\n"
             "Delete it to start the copy by hand from the screen instead.\r\n")
#: The folder Volvo's own download program makes for its Gracenote update (seen by us, 2026-12-25).
VOLVO_FOLDER = "Sensus Update SPA (Sensus Update SPA (Gracenote))"
LABEL = re.compile(rb'sw_part_number\s*=\s*"([0-9A-Za-z]+)"\s*;.*?sw_version\s*=\s*"([0-9A-Za-z]+)"\s*;', re.S)


def places(package_file: Path) -> list[Path]:
    """Where on a stick the package goes, as paths below the stick's top folder."""
    found = LABEL.search(package_file.read_bytes()[:4096])
    if not found:
        sys.exit(f"{package_file} has no part number and version in its header")
    name = f"{found.group(1).decode()}{found.group(2).decode()}.vbf"
    return [Path(name), Path(VOLVO_FOLDER) / name]


def c_text(literal: str) -> str:
    """What a piece of C text between double quotes stands for. Only the two escapes the plan uses."""
    out, at = [], 0
    while at < len(literal):
        if literal[at] == "\\" and at + 1 < len(literal):
            follows = literal[at + 1]
            if follows not in ("\\", "n"):
                raise ValueError(f"an escape this script does not know: \\{follows}")
            out.append("\\" if follows == "\\" else "\n")
            at += 2
        else:
            out.append(literal[at])
            at += 1
    return "".join(out)


def built_in_plan() -> list[str]:
    """The lines of the program's own copy plan, read from its source so that there is one list only."""
    text = (APP / "src" / "copy.c").read_text(encoding="utf-8")
    body = text.split("static const char built_in_plan[] =", 1)[1].split('";', 1)[0] + '"'
    lines = []
    for raw in body.splitlines():
        raw = raw.strip()
        if len(raw) > 2 and raw.startswith('"') and raw.endswith('"'):      # a line of the plan, as C text
            lines.append(c_text(raw[1:-1]).strip())
    return lines


def other_packages(root: Path, ours: list[Path]) -> list[str]:
    """Package files on the stick that are not ours, wherever they lie, but for what Ridge itself has written.

    `ours` are the places our own package goes, below the stick's top folder.
    """
    found = []
    for path in sorted(root.rglob("*")):
        if not path.is_file() or (root / "RIDGE") in path.parents:
            continue
        if path.relative_to(root) in ours:
            continue
        with open(path, "rb") as handle:
            start = handle.read(16)
        if path.suffix.lower() == ".vbf" or start.startswith(b"vbf_version"):
            found.append(str(path.relative_to(root)))
    return found


def changing_lines(*plans: Path | None) -> list[str]:
    """The lines of these plan files that change the memory of another program or move a plane of
    the display unit, or put either back, each with the file it stands in. A line counts by its
    first word, as the program reads it ("planes", which only reads, is another word than "plane")."""
    found = []
    for plan in plans:
        if plan is None or not plan.is_file():
            continue
        for line in plan.read_text(encoding="utf-8", errors="replace").splitlines():
            words = line.strip().lstrip("\ufeff").split()
            if words and (words[0] in ("change", "restore", "plane") or (words[0] in ("keep", "second") and words[1:] != ["off"])):
                found.append(f"{plan.name}: {line.strip()}")
    return found


def clear(root: Path, copied: Path, write: bool) -> None:
    """Take off the stick what an earlier run of ours left on it, so that it can be written anew.

    Two things, and nothing else:
      - RIDGE\\out, the folders of earlier runs. Only when `copied`, a copy of the stick made
        beforehand, holds every file of it under the same path with the same size. (That the copy
        is the same byte for byte is compared when the copy is made; here it is checked that
        nothing on the stick is without its copy.)
      - earlier packages of our own, in the two places a package goes. Only files whose SHA-256
        the ledger records as ours: Volvo's own package, or anybody else's file, is never removed.
    """
    import shutil
    out = root / "RIDGE" / "out"
    if out.is_dir():
        missing = []
        count = size = 0
        for path in out.rglob("*"):
            if path.is_file():
                twin = copied / path.relative_to(root)
                count += 1
                size += path.stat().st_size
                if not twin.is_file() or twin.stat().st_size != path.stat().st_size:
                    missing.append(str(path.relative_to(root)))
        if missing:
            sys.exit(f"{len(missing)} files in RIDGE\\out are not in {copied} with the same size, for one: {missing[0]}. "
                     "Nothing is removed. Copy the stick first.")
        print(f"clear: RIDGE\\out holds {count} files, {size} bytes, and each one lies in {copied}: "
              + ("removed" if write else "would be removed"))
        if write:
            shutil.rmtree(out)
    ledger = json.loads((REPO / "packages" / "ledger.json").read_text(encoding="utf-8"))
    ours = {entry.get("sha256") for entries in ledger.get("parts", {}).values() for entry in entries}
    for folder in (root, root / "Sensus Update SPA (Sensus Update SPA (Gracenote))"):
        for path in sorted(folder.glob("*.vbf")) if folder.is_dir() else []:
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            if digest in ours:
                print(f"clear: {path.relative_to(root)} is a package of ours by the ledger: " + ("removed" if write else "would be removed"))
                if write:
                    path.unlink()
            else:
                print(f"clear: {path.relative_to(root)} is not in the ledger: left where it is")


#: Every file this tool can put into RIDGE. A stick that asks for nothing has none of them.
WORDS = ("auto.txt", "again.txt", "plan.txt", "hold.txt", "later-plan.txt", "later-hold.txt", "show.txt", "face.txt", "large.txt",
         "hole.txt", "write.txt", "anew.txt", "unit.txt")
#: The words of this tool that make a stick ask for something: none of them goes with --logs-only.
ASKING = ("--files-only", "--keep-plan", "--drop-plan", "--tries", "--plan", "--hold", "--later-plan", "--later-hold", "--show", "--face",
          "--large", "--hole", "--changes", "--anew")


def logs_only(root: Path, write: bool, removable: bool, targets: list[Path], vbf: Path) -> int:
    """The stick that asks for nothing: the folder RIDGE, empty, and the package where one is wanted."""
    marker = root / "RIDGE"
    there = [name for name in WORDS if (marker / name).exists()]
    others = sorted(p.name for p in marker.iterdir() if p.name not in WORDS) if marker.is_dir() else []
    if others:
        sys.exit(f"RIDGE holds what this tool did not put there ({', '.join(others)}): move it off the stick first. "
                 "A stick that asks for nothing has an empty folder RIDGE.")
    print(f"marker: {marker}\\ with nothing in it: THIS STICK ASKS FOR NOTHING. Put in during a drive, or left in over a start, it gets "
          "what the unit holds for it (the logs of the drives without a stick) and nothing else: no report of the unit, none of its lists, "
          "and no line of any plan is carried out")
    for name in there:
        print(f"RIDGE\\{name}: " + ("removed" if write else "would be removed"))
    if not write:
        print("Nothing was written. Add --write to do it.")
        return 0
    if not removable:
        sys.exit("refusing to write: this is not a removable drive")
    marker.mkdir(exist_ok=True)
    for name in there:
        (marker / name).unlink()
    for target in targets:
        (root / target).parent.mkdir(exist_ok=True)
        usb.copy_verified(vbf.read_bytes(), root / target)
    left = sorted(p.name for p in marker.iterdir())
    if left:
        sys.exit(f"RIDGE is not empty after all: {', '.join(left)}")
    print("written and read back:")
    for path in sorted(root.rglob("*")):
        if path.is_file():
            print(f"  {path.stat().st_size:>10}  {path.relative_to(root)}")
    print(f"  {'(empty)':>10}  RIDGE\\")
    return 0


def files_only_plan() -> str:
    lines = [line for line in built_in_plan() if line.split()[0] in ("tree", "file", "report", "lists")]
    return ("# Ridgelauncher's own list of what to copy, without what asks about other programs or about windows.\r\n"
            + "".join(line + "\r\n" for line in lines))


def main(argv: list[str]) -> int:
    if not argv or argv[0].startswith("-"):
        print(__doc__)
        return 2
    root = Path(argv[0])
    write = "--write" in argv
    with_package = "--no-package" not in argv
    asks_nothing = "--logs-only" in argv
    if asks_nothing and any(word in argv for word in ASKING):
        sys.exit("--logs-only makes a stick that asks for nothing: leave out " + ", ".join(word for word in ASKING if word in argv))
    files_only, keep_plan, drop_plan = (flag in argv for flag in ("--files-only", "--keep-plan", "--drop-plan"))
    if files_only + keep_plan + drop_plan > 1:
        sys.exit("--files-only, --keep-plan and --drop-plan each say what happens to the stick's plan: give one of them")
    # A stick whose plans change something allows one piece of work unless told otherwise: work that ended
    # as stopped is done again at the next touch if the stick allows it, and with it every line that changes.
    tries = int(argv[argv.index("--tries") + 1]) if "--tries" in argv else 1 if "--changes" in argv else 2
    # From version 0.3 two more files can lie in RIDGE: hold.txt, the plan for what is read during a
    # phone session and held in the unit until the stick is back, and show.txt, which asks for the
    # attempt to show a number on the tile once all work is done. From version 0.4 a third and a
    # fourth: face.txt, which asks for the program's face, and large.txt, which lets that face
    # offer the large view. Each is on the stick only when it is asked for here; one that an
    # earlier run left is removed. From version 0.5 a fifth: write.txt, the stick's word that lines
    # which change the memory of another program are carried out (decision D-069).
    hold_from = Path(argv[argv.index("--hold") + 1]) if "--hold" in argv else None
    plan_from = Path(argv[argv.index("--plan") + 1]) if "--plan" in argv else None
    # From version 0.8.3 a stick with the word for work done anew can hold two more plans, for every piece of work
    # after the first that was done: later-plan.txt in place of plan.txt, later-hold.txt in place of hold.txt.
    later_hold_from = Path(argv[argv.index("--later-hold") + 1]) if "--later-hold" in argv else None
    later_plan_from = Path(argv[argv.index("--later-plan") + 1]) if "--later-plan" in argv else None
    show = "--show" in argv
    face = "--face" in argv
    large = "--large" in argv
    hole = "--hole" in argv
    changes = "--changes" in argv
    anew = "--anew" in argv
    if anew and ("--tries" not in argv or not 2 <= tries <= 99):
        sys.exit("--anew lets work that is done be done again: say how many pieces of work in all with --tries N (2 to 99)")
    if (later_hold_from or later_plan_from) and not anew:
        sys.exit("--later-plan and --later-hold are the plans of work that is done anew: they need --anew")
    if large and not face:
        sys.exit("--large lets the program's face offer the large view: it needs --face")
    if hole and not large:
        sys.exit("--hole leaves a part of the large view undrawn: it needs --large")
    for given in (hold_from, plan_from, later_hold_from, later_plan_from):
        if given is not None and not given.is_file():
            sys.exit(f"{given} is not a file")
        if given is not None:
            # The program holds the session's plan in 4,096 bytes with a nought at its end (the plan before the phone in
            # 8,192: this tool keeps all four to the smaller) and takes lines of up to 398 characters; a plan is used
            # whole or not at all (app/src/copy.c, app/src/app.c).
            data = given.read_bytes()
            if not data.strip():
                sys.exit(f"{given} is empty: a plan has at least one line")
            if len(data) > 4095:
                sys.exit(f"{given} has {len(data)} bytes: the program takes a plan of 4,095 bytes at most")
            if b"\x00" in data or data[:2] in (b"\xff\xfe", b"\xfe\xff"):
                sys.exit(f"{given} is not plain text (UTF-8): save it again")
            if any(len(line) > 398 for line in data.splitlines()):
                sys.exit(f"{given} has a line of more than 398 characters: the program takes none that long")
    # The word and the lines go together, both ways: a stick with the word and nothing to change
    # carries a yes to nothing, and lines that change something do nothing without the word.
    changing = changing_lines(plan_from, hold_from, later_plan_from, later_hold_from)
    if changes and not changing:
        sys.exit("--changes puts the stick's word for changing memory on it, and none of the plans given has a line that changes anything")
    if changing and not changes:
        sys.exit("these lines change the memory of a program in the car or move a plane of its display, and do nothing without the stick's word for it:\n  "
                 + "\n  ".join(changing) + "\nSay --changes when the owner has said yes to exactly these lines.")
    if plan_from is not None and (files_only or keep_plan or drop_plan):
        sys.exit("--plan gives the stick its plan: leave out --files-only, --keep-plan and --drop-plan")
    if not 1 <= tries <= (99 if anew else 9):
        sys.exit("--tries takes a number from 1 to 9 (to 99 with --anew)")
    vbf = package.OUT / f"ridge-{package.VERSION}.vbf"

    if with_package and not vbf.exists():
        sys.exit("there is no package yet: python app/check.py, then python app/package.py --write")
    removable = usb.drive_type(root) == usb.DRIVE_REMOVABLE
    if not root.exists():
        sys.exit(f"{root} is not there: is the stick plugged in?")
    print(f"target: {root}  ({'a removable drive' if removable else 'NOT a removable drive'})")
    if "--clear" in argv:
        if "--copied" not in argv:
            sys.exit("--clear takes off what an earlier run left: say with --copied FOLDER where the copy of the stick lies")
        if write and not removable:
            sys.exit("refusing to clear: this is not a removable drive")
        clear(root, Path(argv[argv.index("--copied") + 1]), write)
    if with_package:
        digest = hashlib.sha256(vbf.read_bytes()).hexdigest()
        ledger = json.loads((REPO / "packages" / "ledger.json").read_text(encoding="utf-8"))
        known = digest in json.dumps(ledger)
        print(f"package: {vbf.name}, {vbf.stat().st_size} bytes, sha256 {digest}")
        print(f"recorded in the ledger: {'yes' if known else 'NO'}")
        if not known:
            sys.exit("this package is not the one the ledger records; build it again with app/package.py --write")
        # Not just any package the ledger has ever held: the newest one of the car's part, with the
        # program inside that the tests passed.
        newest = (ledger.get("parts", {}).get(package.DEFAULT_PART) or [{}])[-1]
        if newest.get("sha256") != digest:
            sys.exit(f"this package is not the newest one the ledger holds for part {package.DEFAULT_PART} "
                     f"(that is version {newest.get('version')}); build it again with app/package.py --write")
        tested = REPO / "build" / "app" / "tested.json"
        program = REPO / "build" / "app" / "unit" / "Ridge.exe"
        noted = json.loads(tested.read_text(encoding="utf-8")).get("sha256") if tested.exists() else None
        if not program.exists() or hashlib.sha256(program.read_bytes()).hexdigest() != noted or program.read_bytes() not in vbf.read_bytes():
            sys.exit("the program inside this package is not the one the tests passed (build/app/tested.json); "
                     "run app/check.py and app/package.py --write again")
    if asks_nothing:
        targets = places(vbf) if with_package else []
        for target in targets:
            print(f"package goes to: {root / target}")
        others = other_packages(root, targets)
        if others:
            sys.exit("The stick holds other package files, and the car may install one of those in place of ours:\n  "
                     + "\n  ".join(others) + "\nMove them off this stick first.")
        if (root / "RIDGE" / "out").is_dir():
            sys.exit("The stick holds what earlier runs wrote (RIDGE\\out). Copy it off and remove it first (--clear --copied FOLDER).")
        return logs_only(root, write, removable, targets, vbf)
    print(f"marker: {root / 'RIDGE'}\\ and {root / 'RIDGE' / 'auto.txt'}")
    print(f"pieces of work allowed with this stick: {tries} ({root / 'RIDGE' / 'again.txt'})")
    print("anew: " + (f"{root / 'RIDGE' / 'anew.txt'}: WORK THAT IS DONE MAY BE DONE ANEW at every start that finds this stick, {tries} pieces of work in all; "
                      "the lines that change something are carried out in every one of them" if anew
                      else "not asked for (an anew.txt on the stick is removed): work that is done is not done again with this stick"))
    targets = places(vbf) if with_package else []
    for target in targets:
        print(f"package goes to: {root / target}")
    others = other_packages(root, targets)
    if others:
        sys.exit("The stick holds other package files, and the car may install one of those in place of ours:\n  "
                 + "\n  ".join(others) + "\nMove them off this stick first.")
    earlier = sorted(p.name for p in (root / 'RIDGE' / 'out').iterdir()) if (root / 'RIDGE' / 'out').is_dir() else []
    if earlier:
        sys.exit(f"The stick holds what earlier runs wrote ({len(earlier)} folders in RIDGE\\out). Ridge counts those as work "
                 "already done. Copy them off and remove RIDGE\\out first.")
    plan = root / "RIDGE" / "plan.txt"
    print("hold: " + (f"{root / 'RIDGE' / 'hold.txt'} from {hold_from}" if hold_from else "none (a hold.txt on the stick is removed)"))
    print("later plan: " + (f"{root / 'RIDGE' / 'later-plan.txt'} from {later_plan_from}: the plan of every piece of work after the first that was done"
                            if later_plan_from else "none (a later-plan.txt on the stick is removed)"))
    print("later hold: " + (f"{root / 'RIDGE' / 'later-hold.txt'} from {later_hold_from}: read during the phone session of every such piece"
                            if later_hold_from else "none (a later-hold.txt on the stick is removed)"))
    print("show: " + (f"{root / 'RIDGE' / 'show.txt'}: the attempt to show is asked for" if show else "not asked for (a show.txt on the stick is removed)"))
    print("face: " + (f"{root / 'RIDGE' / 'face.txt'}: the program's face is asked for" if face else "not asked for (a face.txt on the stick is removed)"))
    print("large: " + (f"{root / 'RIDGE' / 'large.txt'}: the face may offer the large view" if large else "not asked for (a large.txt on the stick is removed)"))
    print("hole: " + (f"{root / 'RIDGE' / 'hole.txt'}: a part of the large view is left undrawn once it has been up a while" if hole
                      else "not asked for (a hole.txt on the stick is removed)"))
    if changes:
        print(f"changes: {root / 'RIDGE' / 'write.txt'}: these lines CHANGE THE MEMORY of a program in the car OR MOVE A PLANE OF ITS DISPLAY, or put it back:")
        for line in changing:
            print(f"  {line}")
    else:
        print("changes: not asked for (a write.txt on the stick is removed): nothing in the memory of any program is changed")
    if plan_from is not None:
        print(f"plan: {plan} from {plan_from}")
    elif files_only:
        print(f"plan: {plan} will hold the program's own list without what asks about other programs or windows")
    elif plan.exists():
        shown = " | ".join(plan.read_text(encoding="utf-8", errors="replace").split("\n")[:4]).strip()
        print(f"plan: {plan} is on the stick and replaces the program's own list. It begins: {shown}")
        if not (keep_plan or drop_plan):
            sys.exit("Decide what happens to that plan: add --keep-plan to use it as it is, --drop-plan to remove it, "
                     "or --files-only to replace it.")
        print("  it will be " + ("kept" if keep_plan else "removed"))
    else:
        print("plan: none on the stick, so the program uses its own list")
    if not write:
        print("Nothing was written. Add --write to do it.")
        return 0
    if not removable:
        sys.exit("refusing to write: this is not a removable drive")
    (root / "RIDGE").mkdir(exist_ok=True)
    usb.copy_verified(AUTO_TEXT.encode("ascii"), root / "RIDGE" / "auto.txt")
    usb.copy_verified(f"{tries}\r\n".encode("ascii"), root / "RIDGE" / "again.txt")
    if plan_from is not None:
        usb.copy_verified(plan_from.read_bytes(), plan)
    elif files_only:
        usb.copy_verified(files_only_plan().encode("ascii"), plan)
    elif drop_plan and plan.exists():
        plan.unlink()
    for name, wanted, data in (("hold.txt", hold_from is not None, hold_from.read_bytes() if hold_from else b""),
                               ("later-plan.txt", later_plan_from is not None, later_plan_from.read_bytes() if later_plan_from else b""),
                               ("later-hold.txt", later_hold_from is not None, later_hold_from.read_bytes() if later_hold_from else b""),
                               ("show.txt", show, b"Try to show a number on the tile once all work is done (decision D-064).\r\n"),
                               ("face.txt", face, b"Show where the work stands, through the car's own Qt (decision D-067).\r\n"),
                               ("large.txt", large, b"Once the picture has come up whole, offer the large view (decision D-068).\r\n"),
                               ("hole.txt", hole, b"Once the large view has been up a while, leave a part of it undrawn (test T-0016).\r\n"),
                               ("write.txt", changes, b"The lines of this stick's plans that change memory are carried out (decision D-069).\r\n"),
                               ("anew.txt", anew, b"Work that is done may be done anew at the next start, as often as again.txt says (decision D-104).\r\n")):
        target = root / "RIDGE" / name
        if wanted:
            usb.copy_verified(data, target)
        elif target.exists():
            target.unlink()
    for target in targets:
        (root / target).parent.mkdir(exist_ok=True)
        usb.copy_verified(vbf.read_bytes(), root / target)
    print("written and read back:")
    for path in sorted(root.rglob("*")):
        if path.is_file():
            print(f"  {path.stat().st_size:>10}  {path.relative_to(root)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
