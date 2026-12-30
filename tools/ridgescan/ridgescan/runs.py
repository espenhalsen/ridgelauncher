# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Everything a stick holds from the car, start by start.

From version 0.2 the program shows nothing on the unit's screen. What happened at each touch of
its tile can only be read from the stick: every start leaves a folder below RIDGE\\out with its
log, and a piece of work leaves work.txt when it begins and ended.txt when it reaches an end by
itself. This module puts the folders in order and says what each one was.
"""
from __future__ import annotations

import re
from dataclasses import dataclass, field
from pathlib import Path

from . import outcome


@dataclass
class Run:
    folder: Path
    kind: str                     # "work" or "start"
    ended: str | None             # the word in ended.txt, for a piece of work that reached an end by itself
    facts: list[str] = field(default_factory=list)


def out_folder(place: Path) -> Path | None:
    """The folder that holds one folder for each start: given the stick, its RIDGE folder, or RIDGE\\out itself."""
    for candidate in (place / "RIDGE" / "out", place / "out", place):
        if candidate.is_dir() and any(p.is_dir() and (p / "ridge.log").exists() for p in candidate.iterdir()):
            return candidate
    return None


def read(place: Path) -> list[Run]:
    """The starts on a stick in the order they happened: the folders are named by the unit's clock."""
    out = out_folder(place)
    if out is None:
        return []
    found = []
    for folder in sorted(p for p in out.iterdir() if p.is_dir()):
        kind = outcome.kind_of(folder)
        if kind:
            found.append(Run(folder, kind, outcome.ending(folder) if kind == "work" else None, outcome.run_facts(folder)))
    return found


def allowed(place: Path) -> int | None:
    """How many pieces of work the stick allows: the number in RIDGE\\again.txt, 1 without the file,
    None when the RIDGE folder is not part of what was given."""
    out = out_folder(place)
    if out is None or out.parent.name.upper() != "RIDGE":
        return None
    path = out.parent / "again.txt"
    if not path.exists():
        return 1
    digits = ""
    for letter in path.read_text(encoding="ascii", errors="replace"):
        if not letter.isdigit():
            break
        digits += letter
    return int(digits) if digits and int(digits) > 0 else 1


def extras(folder: Path) -> list[str]:
    """What version 0.3 can leave in a start's folder besides its log: what it brought out of the
    unit's own storage, and the two words of an attempt to show a number on the tile."""
    lines = []
    held = folder / "held.tsv"
    if held.exists():
        rows = [line.split("\t") for line in held.read_text(encoding="utf-8", errors="replace").splitlines()[1:] if line]
        moved = [row for row in rows if row[0] == "ok"]
        stayed = [row for row in rows if row[0] != "ok"]
        size = sum(int(row[1]) for row in moved if len(row) > 1 and row[1].isdigit())
        lines.append(f"brought out of the unit's own storage: {len(moved)} files, {size} bytes, below held\\ (held.tsv)")
        if stayed:
            lines.append(f"NOT BROUGHT OUT: {len(stayed)} files stayed in the unit; held.tsv says why for each")
    began, ended = folder / "showing.txt", folder / "shown.txt"
    if began.exists() and ended.exists():
        lines.append("an attempt to show a number on the tile: " + ended.read_text(encoding="utf-8", errors="replace").strip())
    elif began.exists():
        lines.append("AN ATTEMPT TO SHOW BEGAN HERE AND LEFT NO WORD ABOUT ITS END: the program or the unit went down in it; "
                     "the log's last line says which step it was")
    lines += proof(folder)
    lines += face(folder)
    lines += changes(folder)
    # What was read during a phone session is written in the unit and brought out later, with its
    # own log: a change that was made or put back there is told with the folder it came out in.
    for sub in sorted(p for p in (folder / "held").glob("*") if p.is_dir() and not p.name.endswith("-face")):
        lines += [f"in what was held in the unit ({sub.name}): {line}" for line in changes(sub)]
    return lines


#: The car's own numbers for the states of an app's tile (docs/vehicle/app-platform.md).
TILE_STATES = {0: "unknown", 1: "minimised", 2: "default", 3: "maximised", 4: "full screen", 5: "page group view",
               6: "background", 7: "ending"}


def told(line: str) -> str:
    """A line of the log without the time in front of it."""
    return re.sub(r"^\s*\d+\.\d+\s+", "", line).strip()


def proof(folder: Path) -> list[str]:
    """What version 0.4 leaves about the proof of its guard against its own faults: the two words in
    the folder of the start that asked for it, and the lines of the copy that faulted on purpose in
    that copy's own folder."""
    log = folder / "ridge.log"
    text = log.read_text(encoding="utf-8", errors="replace") if log.exists() else ""
    lines = []
    began, held = folder / "proving.txt", folder / "proven.txt"
    if began.exists() and held.exists():
        lines.append("the guard was proven here: a copy of the program faulted on purpose and ended itself")
    elif began.exists():
        why = [told(line) for line in text.splitlines() if "the guard is not proven" in line]
        lines.append("A PROOF OF THE GUARD BEGAN HERE AND DID NOT COME TO ITS END: "
                     + (why[-1] if why else "the log has no word about how it went, as when the unit goes down with the made fault"))
    if "this copy was started to prove the guard" in text:
        fault = [told(line) for line in text.splitlines() if "FAULT of kind" in line]
        if "THE READ DID NOT FAULT" in text:
            lines.append("THIS IS THE COPY THAT WAS TO FAULT ON PURPOSE, AND ITS READ DID NOT FAULT")
        elif fault:
            lines.append("this is the copy that faulted on purpose; it was told of its fault and wrote: " + fault[-1])
        elif "the system did not take the guard here" in text:
            lines.append("this is the copy that was to fault on purpose; the system did not take its guard, so it made no fault")
        else:
            lines.append("THIS IS THE COPY THAT FAULTED ON PURPOSE, AND IT WROTE NOTHING AFTER SAYING SO: "
                         "it was not told of its fault, or what it wrote did not reach the stick")
    return lines


def face(folder: Path) -> list[str]:
    """What version 0.4 leaves when a start showed the program's face through the car's own Qt:
    the two words about it, and in the log what the car said about the tile and what it was answered."""
    began, whole = folder / "facing.txt", folder / "faced.txt"
    if not began.exists():
        return []
    log = folder / "ridge.log"
    text = log.read_text(encoding="utf-8", errors="replace") if log.exists() else ""
    lines = []
    if whole.exists():
        lines.append("the program's face was shown here and came up whole")
    else:
        last = [told(line) for line in text.splitlines() if "face:" in line or "qt " in line or "FAULT" in line]
        lines.append("A FACE BEGAN HERE AND LEFT NO WORD THAT IT CAME UP WHOLE" + (f"; its last line: {last[-1]}" if last else ""))
    steps = ("the five libraries are loaded", "the application object is there", "the view is there", "the view says its state is 1",
             "shown; running Qt's event loop", "the QML is heard from", "the event loop ended")
    reached = [step for step in steps if "face: " + step in text]
    if text:
        lines.append(f"steps reached, of {len(steps)}: " + ("; ".join(reached) if reached else "none"))
    # The large view (the car's page group view): offered, asked for, held, left.
    asked_for = text.count("face: asking the car for the page group view")
    asked_out = text.count("face: asking the car to leave the page group view")
    if (folder / "enlarging.txt").exists():
        if (folder / "enlarged.txt").exists():
            why = re.search(r"face: the large view held: ([^\r\n]*)", text)
            lines.append("the large view (the car's page group view) was asked for and held" + (f": {why.group(1).strip()}" if why else ""))
        else:
            last = [told(line) for line in text.splitlines() if "face:" in line or "qt " in line or "FAULT" in line]
            lines.append("THE LARGE VIEW WAS ASKED FOR HERE AND LEFT NO WORD THAT IT HELD" + (f"; its last line: {last[-1]}" if last else ""))
    elif "the picture may offer the large view" in text:
        lines.append("the large view was allowed by the stick and never asked for")
    elif "it is not offered" in text and "large" in text:
        lines.append("the large view was not offered: " + next(told(line) for line in text.splitlines() if "it is not offered" in line))
    if asked_for or asked_out:
        lines.append(f"the car was asked for the page group view {asked_for} time(s) and asked to leave it {asked_out} time(s)")
    if "face: the car asks the app to leave the page group view" in text:
        lines.append("the car asked the app to leave the page group view, and the app answered"
                     if "face: told the car that the page group view is left" in text
                     else "THE CAR ASKED THE APP TO LEAVE THE PAGE GROUP VIEW AND THE LOG HAS NO ANSWER")
    areas = re.findall(r"face: the car's area for (the large tile|the page group view|the full screen), kind of app (\d+): "
                       r"(-?\d+) (-?\d+) (-?\d+) (-?\d+)", text)
    for view in ("the large tile", "the page group view", "the full screen"):
        given = [(kind, numbers) for name, kind, *numbers in areas if name == view]
        if not given:
            continue
        named = [f"kind of app {kind}: {' '.join(numbers)}" for kind, numbers in given if any(number != "0" for number in numbers)]
        lines.append(f"the car's area for {view}, four numbers as the car gives them: "
                     + ("; ".join(named) if named else "four zeros for every kind of app"))
    changes = re.findall(r"face: the tile has changed from (\d+) to (\d+); area \((-?\d+),(-?\d+)\) (-?\d+) x (-?\d+)", text)
    for before, to, x, y, w, h in changes[:40]:
        lines.append(f"the tile went from {TILE_STATES.get(int(before), before)} to {TILE_STATES.get(int(to), to)}: "
                     f"area {w} x {h} at ({x},{y})")
    answers = re.findall(r'face: answered "(will change|has changed)" with (\d+); the car (took it|did not take it)', text)
    if answers:
        refused = sum(1 for _, _, took in answers if took != "took it")
        lines.append(f"{len(answers)} answers to the car about the tile" + (f"; THE CAR DID NOT TAKE {refused} OF THEM" if refused else "; the car took every one"))
    said = [told(line) for line in text.splitlines() if re.search(r"\bqt [0-3]: ", line)]
    # The picture's own words to the program, written down as if they were Qt's: the program did
    # not know them for what they were. So it was with version 0.4.0 in the car (test T-0011): the
    # car's Qt puts "[Qt]" in front of every message, and the program looked for its word at the
    # very start. Nothing the picture said was acted on then: it was not renewed between changes
    # of the tile, it was never called whole, and the large view was never offered.
    unknown = [line for line in said if re.search(r"\bqt [0-3]: .{0,16}RIDGE:\w+", line)]
    if unknown:
        mark = re.search(r"\bqt [0-3]: (.{0,16})RIDGE:", unknown[0]).group(1)
        lines.append(f"THE PICTURE'S WORDS WERE NOT KNOWN FOR WHAT THEY WERE: {len(unknown)} of them stand in the log as messages of Qt's"
                     + (f", each with {mark!r} in front" if mark else "")
                     + "; the program acted on none, so the picture was renewed only when the car changed the tile")
        said = [line for line in said if line not in unknown]
    if said:
        lines.append(f"{len(said)} messages of Qt's own in the log; the first: {said[0]}")
    away = re.findall(r"face: (the stick is away|still here, \d+ s after the stick went away|the stick is there again after \d+ s)[^\r\n]*", text)
    if away:
        lines.append(f"the stick went away from under the face {sum(1 for a in away if a == 'the stick is away')} time(s); the last word about it: {away[-1]}")
    # What the face wrote while the stick was away is kept in the unit and comes out with what is
    # held: a later folder on the stick has it below held, in a folder named after this one.
    for kept in sorted(folder.parent.glob(f"*/held/{folder.name}-face/ridge.log")):
        rest = [line for line in kept.read_text(encoding="utf-8", errors="replace").splitlines() if line.strip()]
        own = [told(line) for line in rest if "face:" in line or "FAULT" in line or "leaving" in line or re.search(r"\bqt [0-3]: ", line)]
        lines.append(f"what the face wrote while the stick was away was brought out later, in {kept.parent.parent.parent.name}: {len(rest)} lines"
                     + (f"; the last: {own[-1]}" if own else ""))
    return lines


#: A line of the log about one word that was written into another program (app/src/change.inc).
BECAME = re.compile(r"change: (.+?) \(([0-9a-f]{8})\) at ([0-9a-f]+): ([0-9a-f]{8}) became ([0-9a-f]{8})")
THE_COPY = "copy-of-this-program"


def changes(folder: Path) -> list[str]:
    """What version 0.5 leaves in a log about changing the memory of another program: whether the
    stick had its word for it, how the proof on a copy of the program went, every word that was
    written and what it holds at the log's end, and everything the program said loudly."""
    log = folder / "ridge.log"
    text = log.read_text(encoding="utf-8", errors="replace") if log.exists() else ""
    said = [told(line) for line in text.splitlines()]
    lines = []
    if any(line.startswith("this copy was started to be changed on purpose") for line in said):
        saw = [line for line in said if line.startswith("it saw its numbers")]
        lines.append("this is the copy that let itself be changed: " + (saw[-1] if saw else "IT WROTE NOTHING ABOUT WHAT IT SAW"))
    about = [line for line in said if line.startswith("change: ")]
    if not about:
        return lines
    if any("the stick holds RIDGE\\write.txt" in line for line in about):
        lines.append("the stick's word for changing memory (RIDGE\\write.txt) was there")
    elif "this file goes on from here" in text or folder.parent.name == "held":
        # A log that was held in the unit goes on from the log of the work before it, and the program says
        # that it has seen the stick's word once in its life: in that earlier log.
        lines.append("this log goes on from an earlier one; whether the stick had its word for changing memory is said there")
    else:
        lines.append("the stick had no word for changing memory: no line of a plan could change anything")
    if any(line.startswith("change: the proof first") for line in about):
        proven = [line for line in about if line.startswith("change: proven for memory")]
        ended = [line for line in about if line.startswith("change: the copy ended with code")]
        if proven:
            lines.append("the proof of writing, on a copy of the program: " + proven[-1][len("change: "):]
                         + (f" ({ended[-1][len('change: '):]})" if ended else ""))
        else:
            lines.append("THE PROOF OF WRITING BEGAN HERE AND THE LOG HAS NO WORD ABOUT HOW IT ENDED")
    # Every word that was written into a program of the car: what it held first, and what it holds at the log's end.
    first, last, names = {}, {}, {}
    for line in about:
        found = BECAME.match(line)
        if found is None or found.group(1) == THE_COPY:
            continue
        name, program, address, before, after = found.groups()
        key = (program, int(address, 16))
        first.setdefault(key, before)
        last[key] = after
        names[program] = name
    for program, name in names.items():
        words = sorted(key for key in first if key[0] == program)
        still = [key for key in words if last[key] != first[key]]
        # By this log alone: a word that another log changed and this one puts back shows here as one that does not
        # hold what it held at this log's start.
        lines.append(f"{len(words)} words were written in {name} ({program}); going by this log alone, {len(words) - len(still)} of them hold at its "
                     f"end what they held at its start, and {len(still)} do not" + ("" if not still else ": " + ", ".join(
                         f"{key[1]:x} {first[key]} -> {last[key]}" for key in still[:8]) + (" ..." if len(still) > 8 else "")))
    for line in about:
        body = line[len("change: "):]
        if re.match(r"\d+ words changed at \d+ places in ", body) or (re.match(r"the \d+ numbers stand at \d+ places in ", body) and "NOT MADE WHOLE" not in body):
            lines.append(body)
        elif re.match(r"\d+ words put back; 0 could not be", body):
            lines.append(body)
        elif re.match(r"\d+ words put back; ", body):
            lines.append("NOT EVERYTHING WAS PUT BACK: " + body)
        elif re.search(r"[A-Z]{4,} [A-Z]{2,}", body.replace("RIDGE", "")) and not body.startswith("proven for memory"):
            lines.append("SAID LOUDLY: " + body)      # what the program writes in capitals: a record that cannot be read, a word not put back, a search not whole
    return lines


def describe(runs: list[Run], may: int | None = None) -> list[str]:
    lines = []
    for run in runs:
        if run.kind == "start":
            head = "a start that did no work itself"
        elif run.ended is None:
            head = "a piece of work that DID NOT REACH AN END" if (run.folder / "work.txt").exists() else "a piece of work"
        else:
            head = f"a piece of work that ended by itself: {run.ended}"
        lines.append(f"{run.folder.name}   {head}")
        lines += ["    " + fact for fact in run.facts]
        lines += ["    " + fact for fact in extras(run.folder)]
        if run.kind == "work" and (run.folder / "files.tsv").exists():
            result = outcome.check(run.folder)
            lines.append(f"    files.tsv: {len(result.items)} lines; {len(result.good)} copies match what the unit recorded, "
                         f"{result.bytes_good} bytes; {len(result.wrong)} WRONG; {len(result.doubtful)} doubtful")
        lines.append("")
    works = [run for run in runs if run.kind == "work"]
    lines.append(f"In all: {len(runs)} starts, {len(works)} of them with work"
                 + ("" if may is None else f"; the stick allows {may}") + ".")
    if works:
        last = works[-1]
        lines.append(f"The last piece of work, {last.folder.name}: "
                     + ("did not reach an end." if last.ended is None else f"ended by itself, {last.ended}."))
    # A start that took the work on leaves handing.txt first; every piece of work has one such start.
    handed = sum(1 for run in runs if (run.folder / "handing.txt").exists())
    begun = sum(1 for run in runs if (run.folder / "work.txt").exists())
    if handed > begun:
        lines.append(f"{handed - begun} START(S) TOOK THE WORK ON AND LEFT NO PIECE OF WORK: the try ended in the hand-over "
                     "or in the second copy's first moments. The program counts each as a try.")
    done = [run.folder.name for run in works if run.ended == "done"]
    lines.append("A whole run is on the stick: " + ", ".join(done) + "." if done else "No piece of work on the stick ran to its end.")
    return lines
