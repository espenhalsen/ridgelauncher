# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Reading identity from a control unit (UDS, ISO 14229), and nothing else.

There is one request in this module: "read data by identifier", service 0x22.
It asks a control unit for a stored value such as its part number. It changes
nothing in the unit and needs no unlocking. `read` is the only function that
builds a request, and `guard` refuses every other service number, so a slip
elsewhere in the tool cannot turn into a write, a reset or a session change.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass

READ_DATA = 0x22
ALLOWED_SERVICES = frozenset({READ_DATA})

#: Identifiers the standard reserves for identity, with what the standard calls them.
STANDARD = {
    0xF180: "boot software identification",
    0xF181: "application software identification",
    0xF182: "application data identification",
    0xF183: "boot software fingerprint",
    0xF186: "active diagnostic session",
    0xF187: "spare part number",
    0xF188: "software number",
    0xF189: "software version",
    0xF18A: "system supplier",
    0xF18B: "manufacturing date",
    0xF18C: "serial number",
    0xF190: "vehicle identification number",
    0xF191: "hardware number",
    0xF192: "supplier's hardware number",
    0xF193: "supplier's hardware version",
    0xF194: "supplier's software number",
    0xF195: "supplier's software version",
    0xF197: "system name",
    0xF19E: "description file",
}
#: Identifiers in the maker's own range that are worth asking for. What they hold on this car is not
#: known to us; whatever comes back is shown as it is.
MAKERS_RANGE = tuple(range(0xF120, 0xF130))
#: Identifiers whose value identifies the car or the unit itself. Hidden unless asked for.
IDENTIFYING = frozenset({0xF18C, 0xF190, 0xF18B})

REFUSALS = {
    0x10: "general reject", 0x11: "service not supported", 0x12: "sub-function not supported",
    0x13: "wrong message length", 0x14: "answer too long", 0x22: "conditions not correct",
    0x31: "no such identifier", 0x33: "security access needed", 0x7E: "not in this session", 0x7F: "not in this session",
}


class UdsError(Exception):
    pass


def guard(request: bytes) -> bytes:
    """Return the request unchanged if it is one this tool may send; refuse it otherwise."""
    if not request or request[0] not in ALLOWED_SERVICES:
        raise UdsError(f"this tool only reads: service {request[:1].hex() or '(empty)'} is refused")
    if len(request) != 3:
        raise UdsError("a read request is the service number and one two-byte identifier")
    return request


def read_request(identifier: int) -> bytes:
    if not 0 <= identifier <= 0xFFFF:
        raise UdsError("an identifier is two bytes")
    return guard(struct.pack(">BH", READ_DATA, identifier))


@dataclass(frozen=True)
class Value:
    identifier: int
    data: bytes | None          # None when the unit refused
    refusal: int | None = None

    @property
    def name(self) -> str:
        return STANDARD.get(self.identifier, "maker's own")

    def text(self) -> str:
        """The value as readable text where it is text, with its bytes in hex."""
        if self.data is None:
            return f"refused: {REFUSALS.get(self.refusal, 'code %#04x' % (self.refusal or 0))}"
        printable = all(32 <= byte < 127 for byte in self.data.rstrip(b"\0 ")) and self.data.strip(b"\0 ")
        shown = self.data.hex(" ")
        if printable:
            return f'"{self.data.rstrip(bytes([0, 32])).decode("ascii")}"  [{shown}]'
        return f"[{shown}]"


def parse_answer(identifier: int, answer: bytes) -> Value:
    """Turn a control unit's answer to a read request into a Value."""
    if len(answer) >= 3 and answer[0] == 0x7F and answer[1] == READ_DATA:
        return Value(identifier, None, answer[2])
    if len(answer) >= 3 and answer[0] == READ_DATA + 0x40 and struct.unpack_from(">H", answer, 1)[0] == identifier:
        return Value(identifier, answer[3:])
    raise UdsError(f"an answer that does not belong to the request: {answer[:8].hex(' ')}")


def read(connection, target: int, identifier: int) -> Value:
    """Ask one control unit for one identifier."""
    return parse_answer(identifier, connection.request(target, read_request(identifier)))
