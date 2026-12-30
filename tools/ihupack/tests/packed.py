# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Make a package the way a manufacturer's own is laid out, for the tests.

One record with several files, every block packed, the CRC-16 of each block
taken over its unpacked bytes, and the offsets in the descriptor counted with
block 0 unpacked and the other blocks packed. That layout was read by us out
of a manufacturer's own Gracenote package on 2026-12-25; nothing of that
package is here, only its shape.
"""
import struct

from ihupack import descriptor as desc
from ihupack import lzss
from ihupack.checksums import crc16, crc32
from ihupack.vbf import FRAME_HEAD, FRAME_OVERHEAD, Hex, Ident, render_header


def fields(checksum, part_number, version, ecu):
    return [("sw_part_number", part_number), ("sw_version", version), ("sw_part_type", Ident("EXE")),
            ("data_format_identifier", Hex(0x10, 2)), ("ecu_address", Hex(ecu, 4)), ("file_checksum", Hex(checksum, 8))]


def frame_packed(plain, start):
    body = lzss.pack(plain)
    return struct.pack(">II", start, len(body)) + body + struct.pack(">H", crc16(plain))


def package(files, part_number="31234567", version="AA", ecu=0x1201, destination="HDD4\\CDDB\\LocalDB\\",
            sw_type=0x46, offset_error=0):
    """The bytes of a packed package that installs `files`, a list of (name, bytes)."""
    outer = len(render_header(fields(0, part_number, version, ecu)))
    packed = [lzss.pack(data) for _, data in files]
    total = sum(len(data) for _, data in files)

    def block0(offsets):
        text = ("M=01,Z=%08X,W=001,V=050806110F00,S=%02X,N=%08X,B=CDDB_TEST,L=%08X,A=00000000,C=%08X,P=%s"
                % (total, sw_type, len(files), total, crc32(b"".join(data for _, data in files)), destination))
        for (name, data), offset in zip(files, offsets):
            text += ",F=%s,a=%08X,l=%08X,i=00000000" % (name, offset, len(data))
        return desc.block0_bytes(fields(0, part_number, version, ecu), text)

    first = block0([0] * len(files))
    offset = outer + FRAME_OVERHEAD + len(first) + FRAME_HEAD + offset_error
    offsets = []
    for body in packed:
        offsets.append(offset)
        offset += len(body) + FRAME_OVERHEAD
    first = block0(offsets)
    body = frame_packed(first, 0)
    address = 0
    for _, data in files:
        body += frame_packed(data, address)
        address += len(data)
    return render_header(fields(crc32(body), part_number, version, ecu)).encode("ascii") + body
