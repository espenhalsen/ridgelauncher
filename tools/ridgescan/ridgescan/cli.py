# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Command line of ridgescan.

    python -m ridgescan runs    <stick or RIDGE folder>   every start on the stick, in order, and how each ended
    python -m ridgescan check   <output folder>      is the copy complete and correct?
    python -m ridgescan map     <output folder>      what the unit said about the programs' addresses
    python -m ridgescan written <output folder> [YYYY-MM-DD]   what was last written when, from the list of all files
    python -m ridgescan summary <output folder>      the facts from the report, without anything identifying
    python -m ridgescan sites   <output folder>      are the places that fix the picture size there?
    python -m ridgescan programs <output folder>     what do the unit's own programs look like?
    python -m ridgescan exports <output folder> <library> [name or file]...
                                                     which functions does a library give out by name?
    python -m ridgescan uses    <file> <number>...   where does a program use these numbers?

The output folder is the one Ridgelauncher made on the stick: RIDGE\\out\\<date-time>.
Copy it to the git-ignored private\\ folder first and point this at the copy.
"""
from __future__ import annotations

import argparse
import sys
from collections import Counter
from pathlib import Path

import re

from datetime import datetime

from . import arm, memmap, outcome, programs, runs, sites, tree


def cmd_runs(place: Path) -> int:
    found = runs.read(place)
    if not found:
        print(f"no folder with a ridge.log below {place}")
        return 1
    print("\n".join(runs.describe(found, runs.allowed(place))))
    return 0


def cmd_map(folder: Path) -> int:
    print("\n".join(memmap.describe(*memmap.read(folder))))
    return 0


def cmd_written(folder: Path, since: str | None) -> int:
    print("\n".join(tree.describe(*tree.read(folder), datetime.fromisoformat(since) if since else None)))
    return 0


def cmd_check(folder: Path) -> int:
    for line in outcome.run_facts(folder):
        print(line)
    if not (folder / "files.tsv").exists():      # a start that did no work, or a report alone: nothing to compare
        return 0
    result = outcome.check(folder)
    print(f"{len(result.items)} lines in files.tsv")
    print(f"{len(result.good)} copies match the size and CRC-32 the unit recorded, {result.bytes_good} bytes")
    if result.repeated:
        print(f"{len(result.repeated):6}  reached a second time and left alone")
    for word, count in sorted(Counter(item.result for item in result.not_copied).items()):
        print(f"{count:6}  {word}")
    for item, why in result.doubtful:
        print(f"DOUBTFUL  {item.source}: {why}")
    for item, why in result.wrong:
        print(f"WRONG  {item.source}: {why}")
    return 1 if result.wrong else 0


def cmd_summary(folder: Path) -> int:
    print("\n".join(outcome.summary(folder)))
    return 0


def candidates(folder: Path, program: str) -> list[Path]:
    wanted = program.lower()
    found = [p for p in (folder / "files").rglob("*") if p.is_file() and p.name.lower() == wanted]
    found += [p for p in (folder / "memory").glob("*.bin") if p.name.lower().startswith(wanted + "-")]
    return found


def cmd_sites(folder: Path) -> int:
    missing = 0
    for site in sites.SITES:
        sources = candidates(folder, site.program)
        if not sources:
            print(f"no copy    {site.key}: {site.program} is not among the copied files or memory images")
            missing += 1
            continue
        for path in sources:
            finding = sites.look(site, path.read_bytes())
            print(f"[{path.relative_to(folder)}]")
            print("\n".join(sites.describe(finding)))
    return 1 if missing else 0


def cmd_programs(folder: Path) -> int:
    found = programs.find(folder)
    for program in found:
        print(programs.line(program))
    print()
    print("\n".join(programs.summary(found)))
    return 0 if found else 1


def wanted_names(arguments: list[str]) -> list[str]:
    """Function names from the command line. An argument that is a file is read for names:
    the app's own list of system functions, or plain names one to a line."""
    names: list[str] = []
    for argument in arguments:
        path = Path(argument)
        if not path.is_file():
            names.append(argument)
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        text = re.sub(r"#if (?:!RIDGE_CE|RIDGE_HOSTED|RIDGE_SCREEN)\n.*?#endif\n", "", text, flags=re.S)   # entries of the PC builds only
        listed = re.findall(r"^API\(\w+, (\w+),", text, re.M) + re.findall(r'^APIN\(\w+, \w+, "(\w+)"', text, re.M)
        names += listed or [word for word in text.split() if re.fullmatch(r"\w+", word)]
    return names


def cmd_exports(folder: Path, library: str, arguments: list[str]) -> int:
    names = programs.exported(programs.find(folder), library)
    if not names:
        print(f"no copy of {library} with a list of names is in {folder}")
        return 1
    wanted = wanted_names(arguments)
    if not wanted:
        print("\n".join(names))
        return 0
    have = set(names)
    missing = [name for name in wanted if name not in have]
    print(f"{library} gives out {len(names)} names. Of the {len(wanted)} asked about, {len(wanted) - len(missing)} are there.")
    for name in missing:
        print(f"  not there: {name}")
    return 0


def cmd_uses(path: Path, numbers: list[str]) -> int:
    wanted = {int(text, 0) for text in numbers}
    for use in arm.scan(path.read_bytes(), wanted):
        print(use)
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="ridgescan", description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    for name in ("check", "summary", "sites", "programs"):
        sub.add_parser(name).add_argument("folder", type=Path)
    exports = sub.add_parser("exports")
    exports.add_argument("folder", type=Path)
    exports.add_argument("library")
    exports.add_argument("names", nargs="*")
    sub.add_parser("runs").add_argument("folder", type=Path)
    sub.add_parser("map").add_argument("folder", type=Path)
    written = sub.add_parser("written")
    written.add_argument("folder", type=Path)
    written.add_argument("since", nargs="?")
    uses = sub.add_parser("uses")
    uses.add_argument("file", type=Path)
    uses.add_argument("numbers", nargs="+")
    args = parser.parse_args(argv)
    if args.command == "uses":
        return cmd_uses(args.file, args.numbers)
    if args.command == "runs":
        return cmd_runs(args.folder)
    needed = {"summary": "report.txt", "check": "ridge.log", "map": "memory-map.tsv", "written": "tree.txt"}.get(args.command, "files.tsv")
    if not (args.folder / needed).exists():
        sys.exit(f"{args.folder} does not look like an output folder of a finished run: there is no {needed} in it")
    if args.command == "map":
        return cmd_map(args.folder)
    if args.command == "written":
        return cmd_written(args.folder, args.since)
    if args.command == "exports":
        return cmd_exports(args.folder, args.library, args.names)
    return {"check": cmd_check, "summary": cmd_summary, "sites": cmd_sites, "programs": cmd_programs}[args.command](args.folder)
