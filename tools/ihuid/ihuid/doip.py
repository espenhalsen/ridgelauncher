# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Diagnostics over Ethernet (DoIP, ISO 13400-2), as far as reading identity needs it.

A car with an Ethernet pair in its diagnostic socket answers on port 13400.
Every message is an eight-byte header and a payload:

    version, inverted version, payload type (2 bytes), payload length (4 bytes)

This module can do four things and no more: ask who is there (over UDP), ask
for a connection to be routed to the control units (over TCP), send one
diagnostic request to a control unit, and read the answer. What may be sent
as a diagnostic request is limited in uds.py, not here.
"""
from __future__ import annotations

import socket
import struct
from dataclasses import dataclass

PORT = 13400
VERSION = 0x02                      # the 2012 edition, which cars of this age speak

IDENTIFY_REQUEST = 0x0001
IDENTIFY_RESPONSE = 0x0004          # also sent unasked when the link comes up
ROUTING_REQUEST = 0x0005
ROUTING_RESPONSE = 0x0006
ALIVE_REQUEST = 0x0007
ALIVE_RESPONSE = 0x0008
HEADER_NACK = 0x0000
DIAGNOSTIC = 0x8001
DIAGNOSTIC_ACK = 0x8002
DIAGNOSTIC_NACK = 0x8003

ROUTING_OK = 0x10
ROUTING_CODES = {
    0x00: "unknown source address", 0x01: "all sockets in use", 0x02: "source address differs from the one registered",
    0x03: "source address already in use", 0x04: "authentication missing", 0x05: "confirmation rejected",
    0x06: "unsupported activation type", 0x10: "activated", 0x11: "activated, confirmation required",
}
NACK_CODES = {
    0x02: "invalid source address", 0x03: "unknown target address", 0x04: "message too large", 0x05: "out of memory",
    0x06: "target unreachable", 0x07: "unknown network", 0x08: "transport protocol error",
}


class DoipError(Exception):
    pass


def frame(kind: int, payload: bytes = b"", version: int = VERSION) -> bytes:
    return struct.pack(">BBHI", version, version ^ 0xFF, kind, len(payload)) + payload


def parse_header(header: bytes) -> tuple[int, int, int]:
    """(version, payload type, payload length) of an eight-byte header."""
    if len(header) != 8:
        raise DoipError("a header is eight bytes")
    version, inverse, kind, length = struct.unpack(">BBHI", header)
    if version ^ inverse != 0xFF:
        raise DoipError(f"not a DoIP header: version {version:#04x} and its inverse {inverse:#04x} do not match")
    return version, kind, length


@dataclass(frozen=True)
class Entity:
    """What a car says about itself when asked who is there."""
    address: str
    vin: str
    logical_address: int
    entity_id: bytes
    group_id: bytes
    further_action: int

    def masked_vin(self) -> str:
        """The VIN with its last eleven characters hidden; the first six say maker and model only."""
        return self.vin[:6] + "*" * max(0, len(self.vin) - 6)


def parse_identity(address: str, payload: bytes) -> Entity:
    if len(payload) < 32:
        raise DoipError(f"an identification answer is at least 32 bytes, got {len(payload)}")
    vin = payload[:17].decode("ascii", "replace")
    logical, = struct.unpack_from(">H", payload, 17)
    return Entity(address, vin, logical, payload[19:25], payload[25:31], payload[31])


def discover(wait: float = 3.0, targets: tuple[str, ...] = ("255.255.255.255",), bind: str = "",
             port: int = PORT) -> list[Entity]:
    """Ask on the local network who is there, and also hear announcements sent unasked."""
    found: dict[str, Entity] = {}
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        sock.bind((bind, 0))
        sock.settimeout(0.25)
        for target in targets:
            try:
                sock.sendto(frame(IDENTIFY_REQUEST), (target, port))
            except OSError:
                pass
        import time
        end = time.monotonic() + wait
        while time.monotonic() < end:
            try:
                data, (address, _) = sock.recvfrom(4096)
            except socket.timeout:
                continue
            except OSError:
                break
            try:
                _, kind, length = parse_header(data[:8])
                if kind == IDENTIFY_RESPONSE and len(data) >= 8 + length:
                    found[address] = parse_identity(address, data[8:8 + length])
            except DoipError:
                continue
    return list(found.values())


class Connection:
    """One TCP connection to a car, with routing to its control units switched on."""

    def __init__(self, host: str, source: int = 0x0E80, port: int = PORT, timeout: float = 5.0):
        self.source = source
        self.timeout = timeout
        self.sock = socket.create_connection((host, port), timeout=timeout)
        self.entity_address: int | None = None

    def close(self) -> None:
        try:
            self.sock.close()
        except OSError:
            pass

    def __enter__(self) -> "Connection":
        return self

    def __exit__(self, *_) -> None:
        self.close()

    def _read_exactly(self, count: int) -> bytes:
        data = b""
        while len(data) < count:
            part = self.sock.recv(count - len(data))
            if not part:
                raise DoipError("the car closed the connection")
            data += part
        return data

    def receive(self) -> tuple[int, bytes]:
        """The next message: (payload type, payload)."""
        try:
            _, kind, length = parse_header(self._read_exactly(8))
            if length > 1 << 20:
                raise DoipError(f"a message of {length} bytes is not believable")
            return kind, self._read_exactly(length)
        except socket.timeout as error:
            raise DoipError("no answer in time") from error

    def activate(self, activation_type: int = 0x00) -> int:
        """Ask for routing. Returns the address of the car's gateway."""
        self.sock.sendall(frame(ROUTING_REQUEST, struct.pack(">HB4s", self.source, activation_type, b"\0" * 4)))
        while True:
            kind, payload = self.receive()
            if kind == ROUTING_RESPONSE:
                break
            if kind == HEADER_NACK:
                raise DoipError(f"the car rejected the message header, code {payload[:1].hex()}")
        if len(payload) < 5:
            raise DoipError("the routing answer is too short")
        _, entity, code = struct.unpack_from(">HHB", payload)
        if code != ROUTING_OK:
            raise DoipError(f"routing was not granted: {ROUTING_CODES.get(code, 'code %#04x' % code)}")
        self.entity_address = entity
        return entity

    def request(self, target: int, data: bytes) -> bytes:
        """Send one diagnostic request to a control unit and return its answer bytes.

        The request passes uds.guard first: this is the one place a request
        leaves the PC, so nothing but a read can leave it.
        """
        from .uds import guard
        data = guard(data)
        self.sock.sendall(frame(DIAGNOSTIC, struct.pack(">HH", self.source, target) + data))
        acknowledged = False
        while True:
            kind, payload = self.receive()
            if kind == DIAGNOSTIC_NACK:
                code = payload[4] if len(payload) > 4 else 0xFF
                raise DoipError(f"the gateway did not pass the request on: {NACK_CODES.get(code, 'code %#04x' % code)}")
            if kind == DIAGNOSTIC_ACK:
                acknowledged = True
                continue
            if kind == ALIVE_REQUEST:
                self.sock.sendall(frame(ALIVE_RESPONSE, struct.pack(">H", self.source)))
                continue
            if kind != DIAGNOSTIC or len(payload) < 4:
                continue
            source, _ = struct.unpack_from(">HH", payload)
            if source != target:
                continue                      # an answer from another unit; not ours
            answer = payload[4:]
            if len(answer) >= 3 and answer[0] == 0x7F and answer[2] == 0x78:
                continue                      # "still working on it": the real answer follows
            if not acknowledged:
                pass                          # some gateways answer without acknowledging first
            return answer
