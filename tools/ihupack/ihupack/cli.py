# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Command line for ihupack."""

import argparse
import hashlib
import json
import mmap
import sys
from pathlib import Path

from . import __version__
from .ledger import Ledger, LedgerError
from .manifest import AUDIO_PRIORITIES, CATEGORIES, AppManifest, ManifestError
from .package import DEFAULT_ECU_ADDRESS, DEFAULT_PART_NUMBER, PackageError, PackageSpec, build, describe, inspect
from .stick import StickError, check_copy, copy_verified
from .vbf import VbfError
from .winpath import PathError, destination_for, parse_package_id

ERRORS = (VbfError, PackageError, PathError, ManifestError, LedgerError, StickError, OSError)


def _read_files(specs):
    files = []
    for spec in specs:
        if "=" in spec:
            name, _, path = spec.partition("=")
        else:
            name, path = Path(spec).name, spec
        files.append((name, Path(path).read_bytes()))
    return files


def _spec_from_args(args):
    if args.config:
        config = json.loads(Path(args.config).read_text(encoding="utf-8"))
        base = Path(args.config).resolve().parent
        files = []
        for entry in config["files"]:
            path = Path(entry["path"])
            if not path.is_absolute():
                path = base / path
            files.append((entry.get("name") or path.name, path.read_bytes()))
        package_id = config.get("package_id")
        destination = config.get("destination")
        part_number = config.get("part_number", DEFAULT_PART_NUMBER)
        ecu_address = config.get("ecu_address", DEFAULT_ECU_ADDRESS)
        version = config.get("version")
    else:
        if not args.file:
            raise PackageError("give --config, or at least one --file")
        files = _read_files(args.file)
        package_id, destination, version = args.package_id, args.destination, None
        part_number, ecu_address = DEFAULT_PART_NUMBER, DEFAULT_ECU_ADDRESS
    if args.package_id:
        package_id = args.package_id
    if args.destination:
        destination = args.destination
    if args.part_number:
        part_number = args.part_number
    if args.ecu_address:
        ecu_address = args.ecu_address
    if args.version:
        version = args.version
    if isinstance(package_id, str):
        package_id = parse_package_id(package_id)
    if isinstance(ecu_address, str):
        ecu_address = int(ecu_address, 0)
    if destination is None:
        if package_id is None:
            raise PackageError("give --package-id, or an explicit --destination")
        destination = destination_for(package_id)
    return files, destination, package_id, part_number, ecu_address, version


def cmd_build(args):
    files, destination, package_id, part_number, ecu_address, version = _spec_from_args(args)
    ledger = Ledger(args.ledger) if args.ledger else None
    if version is None:
        if ledger is None:
            raise PackageError("give --version, or --ledger to have a fresh one chosen")
        version = ledger.next_version(part_number)
    elif ledger is not None and version in ledger.used(part_number) and not args.allow_reuse:
        raise PackageError(
            "version %s is already in the ledger for part %s; the unit skips a version it has recorded"
            % (version, part_number)
        )
    spec = PackageSpec(
        files=files,
        destination=destination,
        version=version,
        part_number=part_number,
        ecu_address=ecu_address,
        package_id=package_id,
        allow_any_destination=args.unsafe_destination,
    )
    raw = build(spec)
    report = inspect(raw)
    if args.dry_run:
        print("dry run: nothing written")
    else:
        Path(args.output).write_bytes(raw)
        print("wrote %s" % args.output)
        if ledger is not None and version not in ledger.used(part_number):
            ledger.record(part_number, version, report.sha256, args.note or "")
            ledger.save()
    print(json.dumps(report.as_dict(), indent=2) if args.json else describe(report))
    return 1 if report.errors else 0


def cmd_inspect(args):
    path = Path(args.vbf)
    with open(path, "rb") as handle:
        if path.stat().st_size == 0:
            raise VbfError("file is empty")
        with mmap.mmap(handle.fileno(), 0, access=mmap.ACCESS_READ) as raw:
            report = inspect(raw, check_blocks=not args.skip_block_crc, hash_files=not args.no_hash)
    print(json.dumps(report.as_dict(), indent=2) if args.json else describe(report))
    return 1 if report.errors else 0


def cmd_manifest(args):
    manifest = AppManifest(
        package_id=parse_package_id(args.package_id),
        part_number=args.part_number,
        view_process=args.program,
        name=args.name,
        category=args.category,
        audio_priority=args.audio_priority,
        app_version=args.app_version,
        memory_kb=args.memory_kb,
        maximized_tile=args.maximized_tile,
    )
    Path(args.output).write_bytes(manifest.encode())
    print("wrote %s (UTF-16LE with byte-order mark, CRLF)" % args.output)
    return 0


def cmd_to_stick(args):
    data = Path(args.vbf).read_bytes()
    report = inspect(data)
    if report.errors:
        raise PackageError("refusing to copy a package with errors: %s" % "; ".join(report.errors))
    target = Path(args.drive) / Path(args.vbf).name
    digest = copy_verified(data, target, require_removable=not args.any_drive)
    print("copied to %s and read back" % target)
    print("sha256 %s" % digest)
    print("Now eject the stick, insert it again and run:")
    print("  python -m ihupack check-stick %s --sha256 %s" % (target, digest))
    return 0


def cmd_check_stick(args):
    expected = args.sha256
    if expected is None:
        if args.against is None:
            raise StickError("give --sha256 or --against")
        expected = hashlib.sha256(Path(args.against).read_bytes()).hexdigest()
    check_copy(args.path, expected)
    print("%s matches" % args.path)
    return 0


def cmd_selftest(args):
    from .winpath import destination_for as dest

    package_id = 0x0BADC0DE
    manifest = AppManifest(package_id=package_id, part_number="0BADC0DE01AA",
                           view_process="Probe.exe", name="Probe")
    files = [("ManifestFile.ini", manifest.encode()), ("Probe.exe", b"MZ" + bytes(4096))]
    raw = build(PackageSpec(files=files, destination=dest(package_id), version="ZZ", package_id=package_id))
    report = inspect(raw)
    if report.errors or len(report.files) != 2:
        print("selftest failed: %s" % report.errors)
        return 1
    tampered = bytearray(raw)
    tampered[-10] ^= 0xFF
    if not inspect(bytes(tampered)).errors:
        print("selftest failed: a damaged package was not detected")
        return 1
    print("selftest passed: built %d bytes, verified, and detected deliberate damage" % len(raw))
    return 0


def make_parser():
    parser = argparse.ArgumentParser(
        prog="ihupack",
        description="Build, inspect and verify USB app packages for the Sensus head unit.",
    )
    parser.add_argument("--version", action="version", version="ihupack %s" % __version__)
    sub = parser.add_subparsers(dest="command", required=True)

    b = sub.add_parser("build", help="build a package from files")
    b.add_argument("-o", "--output", default="package.vbf", help="output file")
    b.add_argument("-c", "--config", help="JSON description of the package")
    b.add_argument("-f", "--file", action="append", help="file to carry, as PATH or NAME=PATH; repeatable")
    b.add_argument("--package-id", help="app id such as 0x48410001; decides the destination")
    b.add_argument("--destination", help="explicit destination string, in place of --package-id")
    b.add_argument("--version", dest="version", help="version string; must differ from the one on the unit")
    b.add_argument("--part-number", help="part number of the container (default %s)" % DEFAULT_PART_NUMBER)
    b.add_argument("--ecu-address", help="ECU address (default 0x%04X)" % DEFAULT_ECU_ADDRESS)
    b.add_argument("--ledger", help="JSON file that records used versions and picks a fresh one")
    b.add_argument("--allow-reuse", action="store_true", help="allow a version the ledger already holds")
    b.add_argument("--note", help="note stored in the ledger with this build")
    b.add_argument("--unsafe-destination", action="store_true",
                   help="allow a destination outside the app directory (bench research only)")
    b.add_argument("--dry-run", action="store_true", help="show what would be built, write nothing")
    b.add_argument("--json", action="store_true", help="print the report as JSON")
    b.set_defaults(func=cmd_build)

    i = sub.add_parser("inspect", help="parse and check any VBF file")
    i.add_argument("vbf")
    i.add_argument("--json", action="store_true")
    i.add_argument("--skip-block-crc", action="store_true", help="skip the per-block CRC-16 check")
    i.add_argument("--no-hash", action="store_true", help="skip SHA-256 of the carried files")
    i.set_defaults(func=cmd_inspect)

    m = sub.add_parser("manifest", help="write a ManifestFile.ini")
    m.add_argument("-o", "--output", default="ManifestFile.ini")
    m.add_argument("--package-id", required=True)
    m.add_argument("--part-number", required=True, help="the app's own part number")
    m.add_argument("--program", required=True, help="the .exe the unit launches")
    m.add_argument("--name", required=True, help="name shown on the tile")
    m.add_argument("--category", type=int, default=3, choices=sorted(CATEGORIES))
    m.add_argument("--audio-priority", type=int, default=1, choices=sorted(AUDIO_PRIORITIES))
    m.add_argument("--app-version", type=int, default=100000)
    m.add_argument("--memory-kb", type=int, default=10240)
    m.add_argument("--maximized-tile", action="store_true")
    m.set_defaults(func=cmd_manifest)

    s = sub.add_parser("to-stick", help="copy a package to a USB stick and read it back")
    s.add_argument("vbf")
    s.add_argument("drive", help="root of the stick, such as D:\\")
    s.add_argument("--any-drive", action="store_true", help="do not insist on a removable drive")
    s.set_defaults(func=cmd_to_stick)

    k = sub.add_parser("check-stick", help="compare a file on the stick with its expected hash")
    k.add_argument("path")
    k.add_argument("--sha256")
    k.add_argument("--against", help="local file to compare with")
    k.set_defaults(func=cmd_check_stick)

    t = sub.add_parser("selftest", help="build and check a sample package in memory")
    t.set_defaults(func=cmd_selftest)
    return parser


def main(argv=None):
    args = make_parser().parse_args(argv)
    try:
        return args.func(args)
    except ERRORS as exc:
        print("error: %s" % exc, file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
