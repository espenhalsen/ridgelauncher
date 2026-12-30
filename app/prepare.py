# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Get everything ready for a run of Ridgelauncher in the car, in one step.

    python app/prepare.py --volvo E:\\                      look at Volvo's Gracenote download and show the package that would be built
    python app/prepare.py --volvo E:\\ --write              build that package
    python app/prepare.py --volvo E:\\ --stick D:\\ --write  build it, put it on the stick and read it back

--files-only, --keep-plan and --drop-plan are passed on to app/stick.py: they
say what copy plan the stick gets (see there).

Without --write the program is built and checked, but no package is written,
nothing is copied and no package version is used.
What is found in Volvo's download is noted in private/gracenote/inspection.txt
either way, because it is a finding.

--volvo is where Volvo's own download program saved the Gracenote update: a
folder, a drive, or a single file. It is only read. Every package file found
there is read with our own inspector (tools/ihupack), which checks that the
download is whole and unpacks the list of what the package installs. The
Gracenote package is the one that installs files of the Gracenote kind into
the head unit. From it this script takes the part number and version Volvo
uses, and builds our package to match: the same part number, and a version of
our own series that Volvo's can never equal. That is what makes Volvo's
package a way back: the unit skips a package whose version it has already
recorded for that part, and after ours it has recorded ours.

Without --volvo the package is built with the packer's default part number.
That one is taken from a public description and is not known to be right for
this car.

Putting a package on a stick is the last step before the car and is the
owner's to approve each time (working rule 3). --write does it.
"""
from __future__ import annotations

import json
import mmap
import re
import sys
import zipfile
from pathlib import Path

APP = Path(__file__).resolve().parent
REPO = APP.parent
sys.path.insert(0, str(APP))

import package  # noqa: E402
import stick  # noqa: E402
from ihupack import descriptor as packer_descriptor  # noqa: E402
from ihupack import package as packer  # noqa: E402

HEAD_UNIT = 0x1201

HEAD = 1 << 16      # a package file's text header is well inside its first 64 kB
FIELD = re.compile(rb'(sw_part_number|sw_version|sw_part_type|ecu_address|data_format_identifier)\s*=\s*"?([0-9A-Za-z_ ]+?)"?\s*;')


def header_of(start: bytes) -> dict[str, str] | None:
    """The fields of a package file's header, or None if this is not such a file."""
    if not start.lstrip().startswith(b"vbf_version"):
        return None
    return {key.decode(): value.decode().strip() for key, value in FIELD.findall(start)}


def package_files(where: Path) -> list[tuple[str, int, dict[str, str]]]:
    """(name, size, header fields) for every package file found at a path, also inside zip files."""
    found = []
    files = [where] if where.is_file() else sorted(p for p in where.rglob("*") if p.is_file())
    for path in files:
        try:
            if zipfile.is_zipfile(path):
                with zipfile.ZipFile(path) as archive:
                    for info in archive.infolist():
                        with archive.open(info) as member:
                            fields = header_of(member.read(HEAD))
                        if fields is not None:
                            found.append((f"{path.name}!{info.filename}", info.file_size, fields))
                continue
            with open(path, "rb") as handle:
                fields = header_of(handle.read(HEAD))
        except (OSError, zipfile.BadZipFile) as error:
            print(f"  could not read {path}: {error}")
            continue
        if fields is not None:
            found.append((str(path.relative_to(where)) if where.is_dir() else path.name, path.stat().st_size, fields))
    return found


def gracenote_packages(where: Path) -> list:
    """Our inspector's report for every package file at a path that installs Gracenote files into the head unit."""
    found = []
    files = [where] if where.is_file() else sorted(p for p in where.rglob("*") if p.is_file())
    for path in files:
        try:
            with open(path, "rb") as handle:
                if not handle.read(64).lstrip().startswith(b"vbf_version"):
                    continue
                with mmap.mmap(handle.fileno(), 0, access=mmap.ACCESS_READ) as raw:
                    report = packer.inspect(raw, hash_files=False)
        except (OSError, ValueError) as error:
            print(f"  could not read {path}: {error}")
            continue
        report.path = path
        if (report.ecu_address == HEAD_UNIT and report.files
                and all(f.sw_type == packer_descriptor.SW_TYPE_CDDB for f in report.files)):
            found.append(report)
    return found


def ridge_version(part_number: str) -> str:
    """The next version of our own series, RA to RZ, that the ledger does not hold for this part."""
    ledger = json.loads(package.LEDGER.read_text(encoding="utf-8"))
    used = {entry["version"] for entry in ledger.get("parts", {}).get(part_number, [])}
    for letter in "ABCDEFGHIJKLMNOPQRSTUVWXYZ":
        if "R" + letter not in used:
            return "R" + letter
    sys.exit(f"all versions RA to RZ are used for part {part_number}; clean up packages/ledger.json")


def main(argv: list[str]) -> int:
    def value(name: str) -> str | None:
        return argv[argv.index(name) + 1] if name in argv and argv.index(name) + 1 < len(argv) else None

    volvo, target, write = value("--volvo"), value("--stick"), "--write" in argv
    part_number = None
    if volvo:
        where = Path(volvo)
        if not where.exists():
            sys.exit(f"{where} is not there")
        print(f"Volvo's download at {where}:")
        found = package_files(where)
        if not found:
            print("  no package file was found there. Is this where the download program saved the update?")
            return 1
        lines = []
        for name, size, fields in found:
            line = (f"  {name}: {size} bytes, part {fields.get('sw_part_number', '?')} version {fields.get('sw_version', '?')}, "
                    f"type {fields.get('sw_part_type', '?')}, unit {fields.get('ecu_address', '?')}, "
                    f"data format {fields.get('data_format_identifier', '?')}")
            print(line)
            lines.append(line)
        print("Reading them in full (a file of gigabytes takes some seconds):")
        reports = gracenote_packages(where)
        for report in reports:
            lines += ["", f"{report.path}", packer.describe(report)]
        record = REPO / "private" / "gracenote" / "inspection.txt"
        record.parent.mkdir(parents=True, exist_ok=True)
        record.write_text(f"Volvo's Gracenote download, read from {where}\n" + "\n".join(lines) + "\n", encoding="utf-8")
        print(f"  written down in {record}")
        damaged = [report for report in reports if report.errors]
        if damaged:
            for report in damaged:
                print(f"  {report.path.name} is not whole: " + "; ".join(report.errors))
            print("Nothing was built: download Volvo's update again.")
            return 1
        numbers = sorted({report.part_number for report in reports})
        if len(numbers) == 1:
            part_number = numbers[0]
            report = reports[0]
            print(f"The Gracenote package is {report.path.name}: part {part_number}, version {report.version}, "
                  f"type {report.part_type}, {len(report.files)} files to {report.files[0].resolved}, the download is whole.")
        else:
            print(f"Could not tell which package is the Gracenote one ({len(numbers)} candidates: {numbers}). "
                  "Nothing was built. Look at the list above and run app/package.py with --part-number.")
            return 1
    else:
        print("No --volvo given: the package gets the packer's default part number, which is not known to be right for this car.")

    arguments = ["--write"] if write else []
    if part_number:
        arguments += ["--part-number", part_number]
    arguments += ["--version", ridge_version(part_number or package.DEFAULT_PART)]
    code = package.main(arguments)
    if code or not write:
        return code
    if not target:
        print("\nNo --stick given: the package is built and waits in build/app/package/.")
        return 0
    return stick.main([target, "--write", *(flag for flag in ("--files-only", "--keep-plan", "--drop-plan") if flag in argv)])


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
