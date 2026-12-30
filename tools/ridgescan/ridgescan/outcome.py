# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Read what Ridgelauncher wrote to the stick: check the copy and sum up the report."""
from __future__ import annotations

import re
import zlib
from dataclasses import dataclass, field
from pathlib import Path


@dataclass
class Item:
    result: str
    size: int | None
    crc: int | None
    note: str
    source: str


@dataclass
class Check:
    items: list[Item] = field(default_factory=list)
    good: list[Item] = field(default_factory=list)
    wrong: list[tuple[Item, str]] = field(default_factory=list)
    not_copied: list[Item] = field(default_factory=list)
    repeated: list[Item] = field(default_factory=list)      # reached a second time and left alone
    doubtful: list[tuple[Item, str]] = field(default_factory=list)  # copied as recorded, but maybe not all of the thing
    bytes_good: int = 0


#: How a memory image is named in files.tsv; the length was added to the name in version 0.1.
#: "end" in its place: the length was not known, and the image was read until nothing more was there.
MEMORY_SOURCE = re.compile(r"(.+) in ([0-9a-f]+) at ([0-9a-f]+)(?: for ([0-9a-f]+|end))?")
OWN_STRETCH = re.compile(r"\.own(\.\d+)?$")   # the name the program gives a stretch of what another program holds of its own


def read_list(folder: Path) -> list[Item]:
    """The lines of files.tsv."""
    items = []
    lines = (folder / "files.tsv").read_text(encoding="utf-8").splitlines()
    for line in lines[1:]:
        cells = line.split("\t")
        if len(cells) < 5:
            continue
        result, size, crc, note, source = cells[:5]
        items.append(Item(result, int(size) if size else None, int(crc, 16) if crc else None, note, source))
    return items


def copy_of(folder: Path, item: Item) -> Path | None:
    """Where the copy of a listed item is."""
    if item.result == "memory":
        # "<name> in <process> at <address> for <length>",
        # stored as memory\<name>-<process>-at-<address>-for-<length>.bin
        found = MEMORY_SOURCE.fullmatch(item.source)
        if not found:
            return None
        if OWN_STRETCH.search(found.group(1)):
            # From version 0.5.1 a stretch of what a program holds of its own lies in a folder of the program's,
            # under the eight digits of its address (the unit's file system has only 999 short names for files
            # of one folder whose names begin alike). Runs of earlier versions have the long name, below.
            folder_of_its_own = folder / "memory" / f"{found.group(1)}-{found.group(2)}" / f"{int(found.group(3), 16):08X}.BIN"
            if folder_of_its_own.exists():
                return folder_of_its_own
        name = f"{found.group(1)}-{found.group(2)}-at-{found.group(3)}"
        if found.group(4):
            name += f"-for-{found.group(4)}"
        return folder / "memory" / (name + ".bin")
    path = item.source.replace(":", "").lstrip("\\")
    return folder / "files" / path


def crc_of(path: Path) -> tuple[int, int]:
    crc, size = 0, 0
    with open(path, "rb") as handle:
        while True:
            block = handle.read(1 << 20)
            if not block:
                break
            crc = zlib.crc32(block, crc)
            size += len(block)
    return crc & 0xFFFFFFFF, size


def check(folder: Path) -> Check:
    """Compare every copied item with the size and CRC-32 the unit recorded for it.

    When a file was copied twice (first on its own, then with its folder), the
    last line for it is the one the file on the stick has to match.
    """
    outcome = Check(read_list(folder))
    last: dict[str, Item] = {}
    for item in outcome.items:
        if item.result in ("ok", "memory"):
            last[str(copy_of(folder, item)).lower()] = item
        elif item.result == "map":
            # What the system said about every program's addresses (version 0.2): a file of the run's own,
            # listed with its length and no checksum.
            path = folder / item.source
            if not path.exists():
                outcome.wrong.append((item, "the map is not on the stick"))
            elif path.stat().st_size != item.size:
                outcome.wrong.append((item, f"size {path.stat().st_size}, the unit wrote {item.size}"))
            else:
                outcome.good.append(item)
                outcome.bytes_good += item.size or 0
        elif item.result == "already-copied":
            outcome.repeated.append(item)       # its first line is the one that counts
        else:
            outcome.not_copied.append(item)
    for item in last.values():
        path = copy_of(folder, item)
        if path is None or not path.exists():
            outcome.wrong.append((item, "the copy is not on the stick"))
            continue
        crc, size = crc_of(path)
        if size != item.size:
            outcome.wrong.append((item, f"size {size}, the unit wrote {item.size}"))
        elif crc != item.crc:
            outcome.wrong.append((item, f"CRC-32 {crc:08x}, the unit computed {item.crc:08x}"))
        else:
            outcome.good.append(item)
            outcome.bytes_good += size
            if item.result == "memory":
                unreadable = re.match(r"(\d+)-pages-unreadable", item.note)
                if "given-up-on-the-way" in item.note:
                    outcome.doubtful.append((item, "given up on the way: many reads in a row failed, or the system stopped answering; "
                                                   "the rest of the image is zeros"))
                elif "more-follows" in item.note:
                    outcome.doubtful.append((item, "more memory that is in use lies right behind it: the image may be cut short"))
                elif unreadable and int(unreadable.group(1)) * 4096 * 2 > size:
                    outcome.doubtful.append((item, f"{unreadable.group(1)} of its {size // 4096} pages could not be read"))
    return outcome


#: The states a piece of work can end in, as the program numbers them in its log.
STATES = {2: "done", 3: "failed", 4: "stopped"}


def read_log(folder: Path) -> tuple[str, int]:
    """The log of a folder, and how many files it is in.

    The program lets go of ridge.log at the first line that does not reach the stick. If the folder
    is still there, the log goes on in ridge-2.log (and so on), which begins with how the run started.
    """
    parts = [folder / "ridge.log"] + sorted(folder.glob("ridge-[0-9].log"))
    return "".join(part.read_text(encoding="utf-8", errors="replace") for part in parts if part.exists()), sum(
        1 for part in parts if part.exists())


#: How a piece of work says it ended, in the file ended.txt of its folder (from version 0.2).
ENDINGS = {"done": "it ran to its end",
           "stopped": "it was cut short and its log says why",
           "failed": "it did nothing of use, and its log says why",
           "left behind": "the work never came back from a call into the system, and the program left without it",
           "not started": "the work could not be started",
           # From version 0.3: the program is told of its own faults first and ends itself.
           "cut short by a fault": "A FAULT OF THE PROGRAM'S OWN ENDED IT: the last line of its log says of what kind and where"}

#: Sentences of the log that tell how a start went, and how they are passed on. Version 0.2: the program
#: the car's interface starts hands the work to a second copy of itself and leaves.
LIFE = (
    (r"started a second copy of this program to do the work: process ([0-9a-f]+)", "it started a second copy of itself to do the work (process {0})"),
    (r"a second copy could not be started, error (\d+)", "A SECOND COPY COULD NOT BE STARTED: error {0}"),
    (r"the call that starts a second copy has not come back in (\d+) ms", "THE CALL THAT STARTS A SECOND COPY DID NOT COME BACK in {0} ms"),
    (r"no thread could be started to start the second copy from", "NO THREAD COULD BE STARTED for the hand-over"),
    (r"an earlier start took the work on and nothing came of it: this one does the work itself",
     "an earlier start took the work on and nothing came of it, so this one did the work itself, without a second copy"),
    (r"the second copy has ended its work already", "the second copy had ended its work already when this one looked again"),
    (r"the stick is gone: nothing is done", "THE STICK WAS GONE when the work was to begin: nothing was done"),
    (r"nothing more is started on this touch", "the second copy was gone again without an end; nothing more was started on that touch"),
    (r"the second copy is there after (\d+) ms", "the second copy was seen after {0} ms"),
    (r"the second copy gave no sign of itself in (\d+) ms", "THE SECOND COPY GAVE NO SIGN OF ITSELF in {0} ms"),
    (r"the second copy is gone again without having reached an end", "THE SECOND COPY WAS GONE AGAIN before it reached an end"),
    (r"doing the work in the program the interface started", "the work was done in the program the interface started, not in a second copy"),
    (r"a copy of this program is at work: nothing is started", "another copy was at work, so this start did nothing"),
    (r"the work this stick allows has been done or tried: nothing is started", "the work this stick allows had been done or tried, so this start did nothing"),
    (r"the work is done and on this stick: nothing is started", "the work was done and on the stick, so this start did nothing"),
    (r"did not reach its end: this one asks nothing about other programs or about windows",
     "the piece of work before this one was cut short, so this one kept to files"),
    (r"the work did not stop within (\d+) ms of being asked; leaving without it", "THE WORK DID NOT STOP within {0} ms of being asked: the program left without it"),
    (r"the work has run for (\d+) s; asking it to stop", "the work had run for {0} s, the longest it may, and was asked to stop"),
)


def kind_of(folder: Path) -> str:
    """What a folder below RIDGE\\out is: 'work' when a piece of work began in it, 'start' when it holds only the
    log of a start that did no work, '' when it is neither."""
    if any((folder / name).exists() for name in ("work.txt", "files.tsv", "report.txt")):
        return "work"
    return "start" if (folder / "ridge.log").exists() else ""


def ending(folder: Path) -> str | None:
    """The word a piece of work left in ended.txt, or None when there is no such file."""
    path = folder / "ended.txt"
    return path.read_text(encoding="utf-8", errors="replace").strip() if path.exists() else None


def memory_facts(text: str) -> list[str]:
    """What the log says about asking about, and reading, the memory of other programs (version 0.2)."""
    lines = ["about ourselves: " + said for said in re.findall(r"copy: about ourselves: (.+?)\r?\n", text)]
    if "the system answers no question about memory" in text:
        lines.append("THE SYSTEM ANSWERED NO QUESTION ABOUT MEMORY: libraries were read by trial, programs not at all")
    for name in re.findall(r"the proof read through (.+?) did not match", text):
        lines.append(f"PROOF READ FAILED through {name}: nothing was read from that program")
    images = re.findall(r"copy: (.+?): (\d+) pages, (\d+) read, (\d+) in use before and (\d+) after", text)
    for name, pages, read, before, after in images:
        if before != after:
            lines.append(f"CHANGED BY READING?  {name}: {before} of its {pages} pages were in use before it was read and {after} after")
    if images:
        lines.append(f"memory images: {len(images)} read, {sum(int(i[2]) for i in images)} pages of {sum(int(i[1]) for i in images)}; "
                     "for each, the number of pages in use was the same before and after"
                     if all(i[3] == i[4] for i in images) else f"memory images: {len(images)} read")
    maps = re.findall(r"copy: map of (.+?): (\d+) rows from (\d+) answers; pages in use (\d+), set aside or other (\d+), free (\d+); "
                      r"in use with a mark (\d+); views of files (\d+)([^\r\n]*)", text)
    if maps:
        cut = [m[0] for m in maps if m[8].strip()]
        lines.append(f"the map: {len(maps)} programs asked about, {sum(int(m[2]) for m in maps)} answers, "
                     f"{sum(int(m[6]) for m in maps)} pages in use with a mark, {sum(int(m[7]) for m in maps)} pages that are views of files"
                     + (f"; not to the end for: {', '.join(cut)}" if cut else ""))
    return lines


def window_facts(text: str) -> list[str]:
    """What the log says about the last step, the questions to the window system."""
    if "windows: everything else is written" not in text:
        return []
    done = re.search(r"windows: done, (\d+) top-level, (\d+) in all", text)
    if done:
        return [f"the window questions ran to their end: {done.group(1)} top-level windows, {done.group(2)} in all"]
    asked = re.findall(r"(windows: .+?)\r?\n", text)
    return ["THE WINDOW QUESTIONS DID NOT FINISH. The last line about them: " + (asked[-1] if asked else "(none)")]


def run_facts(folder: Path) -> list[str]:
    """What the log says about the run as a whole: how it was started, did the work end, and did the unit compute correctly?"""
    if not (folder / "ridge.log").exists():
        return ["ridge.log is not there: the run did not get as far as opening its log, or the folder is not complete"]
    text, files = read_log(folder)
    lines = []
    version = re.search(r"Ridgelauncher (\d[\w.]*)", text)
    if version:
        lines.append(f"program: Ridgelauncher {version.group(1)}")
    arguments = re.search(r'start arguments "(.*)"\r?\n', text)
    if arguments:
        lines.append("start arguments: " + arguments.group(1))
    by_interface = re.search(r"started by the car's interface; this stick holds (\d+) earlier starts without work and (\d+) with, "
                             r"and allows (\d+) with", text)
    if by_interface:
        without, with_work, allowed = (int(n) for n in by_interface.groups())
        lines.append(f"started by the car's interface, as start number {without + with_work + 1} on this stick "
                     f"({without} earlier without work, {with_work} with; {allowed} pieces of work allowed)")
    if "this is the second copy" in text:
        lines.append("this is the second copy, started by the first to do the work")
    if (folder / "handing.txt").exists():
        lines.append("this start took the work on (handing.txt)")
    for pattern, sentence in LIFE:
        found = re.search(pattern, text)
        if found:
            lines.append(sentence.format(*found.groups()))
    if files > 1:
        lines.append(f"the log is in {files} files: ridge.log stopped taking lines on the way (the stick was gone for a moment, "
                     "or a write failed), and the rest is in the files beside it")
    checks = re.findall(r"self-check: (\d+) rounds, (\d+) wrong", text)
    if not checks:
        lines.append("self-check: no result in the log")
    for rounds, wrong in checks:
        lines.append(f"self-check: {rounds} rounds, {wrong} wrong" + ("" if wrong == "0" else
                     "  <-- THE UNIT DID NOT COMPUTE RELIABLY; trust no copy that has not been checked"))
    # A folder holds one piece of work. Its log may begin with lines that waited in memory from an
    # earlier piece that had no folder (a copy refused for want of a stick): what counts for this
    # folder comes after the last line that says a piece of work started.
    started = [found.end() for found in re.finditer(r"job: (?:copy|report) started", text)]
    own = text[started[-1]:] if started else text
    ends = re.findall(r"job: ended in state (\d+): (\d+) written, (\d+) failed, (\d+) kB, (\d+) s", own)
    work = kind_of(folder) == "work"
    ended = ending(folder)
    if not ends and (work or started or not version or version.group(1).startswith("0.1")):
        lines.append("the log has no line saying that the work ended: the program was stopped or the stick pulled")
    for state, written, failed, kilobytes, seconds in ends:
        lines.append(f"work ended as {STATES.get(int(state), state)}: {written} written, {failed} failed, "
                     f"{kilobytes} kB in {seconds} s")
    if ended is not None:
        lines.append(f"ended.txt says \"{ended}\": {ENDINGS.get(ended, 'a word this tool does not know')}")
    elif (folder / "work.txt").exists():
        lines.append("WORK BEGAN HERE AND DID NOT REACH AN END: there is no ended.txt. The program was ended from outside, "
                     "the unit went down, or the stick was pulled")
    elif not work and version and not version.group(1).startswith("0.1"):
        lines.append("this folder is of a start that did no work itself: it holds the log and nothing else")
    lines += ["note: " + note for note in re.findall(r"note: (.+?)\r?\n", own)]
    hung = re.search(r"the work has shown no sign of life for (\d+) ms", text)
    if hung:
        lines.append(f"the work showed no sign of life for {int(hung.group(1)) // 1000} s and was asked to stop: "
                     "a call into the system did not come back; the last lines of the log say where")
    missing = re.search(r"(\d+) system functions were not found: (.+?)\r?\n", text)
    if missing:
        lines.append(f"{missing.group(1)} system functions were not found: {missing.group(2)}")
    lines += memory_facts(text) + window_facts(text)
    alive = re.findall(r"(alive: .+?)\r?\n", text)
    if alive:
        lines.append("last sign of life in the log: " + alive[-1])
    said = [line for line in text.splitlines() if line.strip()]
    if said and "leaving" not in said[-1]:
        lines.append("last line of the log: " + said[-1].strip())
    return lines


def sections(report: str) -> dict[str, list[str]]:
    """report.txt cut into its sections; the lines before the first one are under ''."""
    out: dict[str, list[str]] = {"": []}
    name = ""
    for line in report.splitlines():
        heading = re.fullmatch(r"== (.+) ==", line)
        if heading:
            name = heading.group(1)
            out[name] = []
        else:
            out[name].append(line)
    return out


#: Programs and libraries the full-screen work is about.
OF_INTEREST = ("dipo", "carplay", "hmimanager", "qtarbiter", "iviextension", "decoderfilter", "dtdvideo",
               "androidauto", "aap", "startup", "apploader", "dimmanager")


def summary(folder: Path) -> list[str]:
    """The facts from report.txt that decide the next step, as lines of text.

    It leaves out everything that could identify the car: no registry, no
    window titles, no file list. What it prints is safe to keep in the
    project's documents.
    """
    cut = sections((folder / "report.txt").read_text(encoding="utf-8"))
    lines = []
    wanted = ("version:", "processor:", "page size:", "memory:", "platform type:", "maker's description:",
              "screen as the window manager", "screen as the drawing system")
    lines += [l.strip() for l in cut.get("system", []) if l.strip().startswith(wanted)]
    lines += [l.strip() for l in cut.get("drawing", []) if l.strip() and not l.startswith(("EGL ext", "GL ext"))]
    missing = [l for l in cut.get("system functions that were looked for and not found", []) if l.strip()]
    lines.append("system functions not found: " + (missing[0] if missing else "?"))
    processes = [l for l in cut.get("processes", []) if re.match(r"[0-9a-f]{8}\s", l)]
    lines.append(f"processes: {len(processes)}")
    for line in processes:
        if any(word in line.lower() for word in OF_INTEREST):
            lines.append("  " + " ".join(line.split()))
    modules = [l for l in cut.get("modules by process", []) if l.startswith("  ")]
    names = sorted({l.split()[2] for l in modules if len(l.split()) >= 3})
    lines.append(f"loaded libraries: {len(names)} different")
    for name in names:
        if any(word in name.lower() for word in OF_INTEREST) or name.lower().startswith("qt5"):
            base = next(l.split()[0] for l in modules if len(l.split()) >= 3 and l.split()[2] == name)
            size = next(l.split()[1] for l in modules if len(l.split()) >= 3 and l.split()[2] == name)
            lines.append(f"  {name} at {base}, {size} bytes")
    fonts = sorted({l.split("  weight")[0] for l in cut.get("fonts", []) if "  weight" in l})
    lines.append(f"fonts: {len(fonts)}: " + ", ".join(fonts[:40]))
    display = [l.rstrip() for l in cut.get("the display, as the registry has it", []) if l.strip()]
    if display:
        lines.append("the display, as the registry has it:")
        lines += ["  " + l for l in display]
    windows = [l for l in cut.get("windows", []) if "class" in l]
    listed = folder / "windows.txt"
    if listed.exists():                 # from version 0.2 the list of windows is a file of its own, written last
        text = listed.read_text(encoding="utf-8", errors="replace").splitlines()
        lines += [l.strip() for l in text if l.startswith(("The screen as the window system gives it", "In front:"))]
        windows = [l for l in text if "class \"" in l and not l.startswith("Columns")]
    lines.append(f"windows: {len(windows)}")
    for line in windows:
        if "shown" in line and not line.startswith(" "):
            found = re.search(r"\((-?\d+),(-?\d+)\) (\d+) x (\d+).*class \"([^\"]*)\"", line)
            if found:
                lines.append(f"  top-level, shown: class {found.group(5)!r} at ({found.group(1)},{found.group(2)}) "
                             f"{found.group(3)} x {found.group(4)}")
    return lines
