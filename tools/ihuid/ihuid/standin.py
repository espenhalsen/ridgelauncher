# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""A stand-in for a car, for the tests and for trying the tool without one.

It answers the way the standards describe. It is not a model of a Volvo: what
a real car answers, and to which identifiers, is exactly what the tool is for.
"""
from __future__ import annotations

import socket
import struct
import threading

from . import doip

GATEWAY = 0x1FFF
HEAD_UNIT = 0x1201
VIN = "YV1TESTSTANDIN0001"[:17]
VALUES = {
    HEAD_UNIT: {
        0xF190: VIN.encode("ascii"),
        0xF18C: b"SN00012345",
        0xF188: b"32141790 AB",
        0xF191: b"31466600 AA",
        0xF12E: bytes.fromhex("0232141790414132141792414200"),
        0xF186: b"\x01",
    },
}
SLOW = 0xF195            # answered with "still working" first


class StandIn:
    """Listens on a free local port. Use as a context manager."""

    def __init__(self, grant_routing: bool = True):
        self.grant_routing = grant_routing
        self.requests: list[bytes] = []          # every diagnostic request that arrived
        self.tcp = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.tcp.bind(("127.0.0.1", 0))
        self.tcp.listen(2)
        self.port = self.tcp.getsockname()[1]
        self.udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.udp.bind(("127.0.0.1", 0))
        self.udp_port = self.udp.getsockname()[1]
        self.running = True
        self.threads = [threading.Thread(target=self._serve_tcp, daemon=True),
                        threading.Thread(target=self._serve_udp, daemon=True)]
        for thread in self.threads:
            thread.start()

    def __enter__(self) -> "StandIn":
        return self

    def __exit__(self, *_) -> None:
        self.running = False
        for sock in (self.tcp, self.udp):
            try:
                sock.close()
            except OSError:
                pass

    def _serve_udp(self) -> None:
        while self.running:
            try:
                data, sender = self.udp.recvfrom(4096)
            except OSError:
                return
            if data[:8] == doip.frame(doip.IDENTIFY_REQUEST):
                payload = VIN.encode("ascii") + struct.pack(">H", GATEWAY) + bytes(6) + bytes(6) + b"\0\0"
                self.udp.sendto(doip.frame(doip.IDENTIFY_RESPONSE, payload), sender)

    def _serve_tcp(self) -> None:
        while self.running:
            try:
                client, _ = self.tcp.accept()
            except OSError:
                return
            threading.Thread(target=self._talk, args=(client,), daemon=True).start()

    def _talk(self, client: socket.socket) -> None:
        with client:
            routed = False
            while self.running:
                try:
                    header = client.recv(8)
                    if len(header) < 8:
                        return
                    _, kind, length = doip.parse_header(header)
                    payload = b""
                    while len(payload) < length:
                        payload += client.recv(length - len(payload))
                except (OSError, doip.DoipError):
                    return
                if kind == doip.ROUTING_REQUEST:
                    source, = struct.unpack_from(">H", payload)
                    code = doip.ROUTING_OK if self.grant_routing else 0x06
                    routed = self.grant_routing
                    client.sendall(doip.frame(doip.ROUTING_RESPONSE, struct.pack(">HHB4s", source, GATEWAY, code, bytes(4))))
                elif kind == doip.DIAGNOSTIC and routed:
                    source, target = struct.unpack_from(">HH", payload)
                    request = payload[4:]
                    self.requests.append(request)
                    if target not in VALUES:
                        client.sendall(doip.frame(doip.DIAGNOSTIC_NACK, struct.pack(">HHB", target, source, 0x03)))
                        continue
                    client.sendall(doip.frame(doip.DIAGNOSTIC_ACK, struct.pack(">HHB", target, source, 0x00)))
                    identifier, = struct.unpack_from(">H", request, 1)
                    back = struct.pack(">HH", target, source)
                    if identifier == SLOW:
                        client.sendall(doip.frame(doip.DIAGNOSTIC, back + bytes([0x7F, 0x22, 0x78])))
                        client.sendall(doip.frame(doip.DIAGNOSTIC, back + bytes([0x62]) + request[1:3] + b"late"))
                    elif identifier in VALUES[target]:
                        client.sendall(doip.frame(doip.DIAGNOSTIC, back + bytes([0x62]) + request[1:3] + VALUES[target][identifier]))
                    else:
                        client.sendall(doip.frame(doip.DIAGNOSTIC, back + bytes([0x7F, 0x22, 0x31])))
