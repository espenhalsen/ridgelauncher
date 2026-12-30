# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The two checksums the container uses.

CRC-16 is CRC-16/CCITT-FALSE: polynomial 0x1021, initial value 0xFFFF, no
reflection, no final XOR. It guards every block.

CRC-32 is the common zlib/PKZIP CRC-32. It guards the whole body and each
installed file.
"""

import binascii
import zlib

CRC16_POLY = 0x1021
CRC16_INIT = 0xFFFF


def crc16(data, value=CRC16_INIT):
    """CRC-16/CCITT-FALSE, computed in C by the standard library."""
    return binascii.crc_hqx(data, value)


def crc16_reference(data, value=CRC16_INIT):
    """Bit-by-bit CRC-16/CCITT-FALSE.

    Slow. It exists so the tests can check the fast routine against the
    definition of the checksum, not against another table.
    """
    for byte in bytes(data):
        value ^= byte << 8
        for _ in range(8):
            if value & 0x8000:
                value = ((value << 1) ^ CRC16_POLY) & 0xFFFF
            else:
                value = (value << 1) & 0xFFFF
    return value


def crc32(data, value=0):
    return zlib.crc32(data, value) & 0xFFFFFFFF
