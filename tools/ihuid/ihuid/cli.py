# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Command line of ihuid.

    python -m ihuid discover                      who answers on the network cable
    python -m ihuid read --host ADDRESS           read the head unit's identity
    python -m ihuid demo                          the same against a stand-in on this PC

`read` asks for the identifiers the standard reserves for identity and for
sixteen in the maker's own range, and shows what comes back. It sends nothing
but read requests. Values that identify the car or the unit (the VIN, serial
numbers, dates) are hidden on the screen unless --show-identifying is given,
and the complete answers are saved only with --save, into the git-ignored
private\\ folder.
"""
from __future__ import annotations

import argparse
import datetime
import sys
from pathlib import Path

from . import doip, uds

REPO = Path(__file__).resolve().parents[3]


def cmd_discover(args) -> int:
    found = doip.discover(wait=args.wait)
    if not found:
        print("Nobody answered. Is the cable in, the car awake, and this PC's network port set to get its own address?")
        return 1
    for entity in found:
        vin = entity.vin if args.show_identifying else entity.masked_vin()
        print(f"{entity.address}  gateway {entity.logical_address:#06x}  VIN {vin}")
    return 0


def read_all(host: str, port: int, target: int, identifiers: list[int], source: int) -> list[uds.Value]:
    with doip.Connection(host, source=source, port=port) as connection:
        gateway = connection.activate()
        print(f"connected to {host}, gateway {gateway:#06x}, asking unit {target:#06x}")
        values = []
        for identifier in identifiers:
            try:
                values.append(uds.read(connection, target, identifier))
            except (doip.DoipError, uds.UdsError) as error:
                print(f"{identifier:04X}  stopped: {error}")
                break
        return values


def show(values: list[uds.Value], show_identifying: bool) -> None:
    for value in values:
        if value.data is None and value.refusal == 0x31:
            continue                                     # the unit has no such identifier: not worth a line
        hidden = value.identifier in uds.IDENTIFYING and value.data is not None and not show_identifying
        text = f"(hidden: {len(value.data)} bytes)" if hidden else value.text()
        print(f"{value.identifier:04X}  {value.name:36} {text}")
    absent = sum(1 for value in values if value.refusal == 0x31)
    print(f"{len(values)} asked, {absent} not present in the unit")


def save(values: list[uds.Value], host: str, target: int) -> Path:
    folder = REPO / "private" / "t-0002"
    folder.mkdir(parents=True, exist_ok=True)
    path = folder / (datetime.datetime.now().strftime("%Y%m%d-%H%M%S") + ".txt")
    lines = [f"ihuid read, host {host}, unit {target:#06x}", "identifier\tname\tbytes"]
    for value in values:
        lines.append(f"{value.identifier:04X}\t{value.name}\t" +
                     (value.data.hex(" ") if value.data is not None else f"refused {value.refusal:#04x}"))
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return path


def cmd_read(args) -> int:
    identifiers = [int(text, 16) for text in args.id] if args.id else sorted(uds.STANDARD) + list(uds.MAKERS_RANGE)
    try:
        values = read_all(args.host, args.port, args.target, identifiers, args.source)
    except (doip.DoipError, OSError) as error:
        print(f"could not read: {error}")
        return 1
    show(values, args.show_identifying)
    if args.save:
        print(f"saved, with everything in it, to {save(values, args.host, args.target)}")
    return 0


def cmd_demo(args) -> int:
    from . import standin
    with standin.StandIn() as car:
        print("This is a stand-in on this PC, not a car.")
        values = read_all("127.0.0.1", car.port, standin.HEAD_UNIT, sorted(uds.STANDARD) + list(uds.MAKERS_RANGE), 0x0E80)
        show(values, False)
    return 0


def number(text: str) -> int:
    return int(text, 0)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="ihuid", description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    discover = sub.add_parser("discover")
    discover.add_argument("--wait", type=float, default=4.0)
    discover.add_argument("--show-identifying", action="store_true")
    read = sub.add_parser("read")
    read.add_argument("--host", required=True)
    read.add_argument("--port", type=int, default=doip.PORT)
    read.add_argument("--target", type=number, default=0x1201, help="address of the unit to ask (default: the head unit, 0x1201)")
    read.add_argument("--source", type=number, default=0x0E80, help="this tool's own address on the car's network")
    read.add_argument("--id", action="append", help="one identifier in hex, such as F188; repeatable")
    read.add_argument("--show-identifying", action="store_true")
    read.add_argument("--save", action="store_true")
    sub.add_parser("demo")
    args = parser.parse_args(argv)
    return {"discover": cmd_discover, "read": cmd_read, "demo": cmd_demo}[args.command](args)
