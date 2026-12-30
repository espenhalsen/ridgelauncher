# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The packing a manufacturer's package uses for its blocks (data_format_identifier 0x10).

How it works was found by us on 2026-12-25, by trying the plausible variants
on the two small blocks at the start of the manufacturer's own Gracenote
package until the first block came out as text, and then checking the result
against the file itself: every block stores a CRC-16 of its unpacked bytes,
and for both blocks that checksum matched. It is verified by us for those two
blocks, 1123 and 72 bytes, and not for anything larger.

The packed form is a stream of bits, most significant bit of each byte first:

    1, then 8 bits                    one byte, as it is
    0, then 10 bits, then 4 bits      a place and a count: repeat count + 2 bytes
                                      from that place in the window

The window holds the last 1024 bytes written. It starts out filled with
spaces, and the first byte written goes to place 1. A repeat may run into the
bytes it is itself writing. The stream ends where the bits run out; a few
spare bits fill up the last byte.

`pack` is here for the tests and for completeness. It finds repeats by
plain search, which is slow, and makes no attempt to pack as tightly as the
manufacturer's tool does: only `unpack(pack(x)) == x` is promised.
"""

WINDOW = 1024
PLACE_BITS = 10
COUNT_BITS = 4
SHORTEST = 2
LONGEST = SHORTEST + (1 << COUNT_BITS) - 1
FIRST_PLACE = 1
FILL = 0x20


class PackingError(ValueError):
    """The bytes are not a stream this module can unpack."""


def unpack(data, limit=None):
    """The unpacked bytes. `limit` stops after so many bytes; more than that is an error."""
    window = bytearray([FILL]) * WINDOW
    at = FIRST_PLACE
    out = bytearray()
    data = bytes(data)
    total = len(data) * 8
    bit = 0

    def take(count):
        nonlocal bit
        if bit + count > total:
            return None
        value = 0
        for _ in range(count):
            value = (value << 1) | ((data[bit >> 3] >> (7 - (bit & 7))) & 1)
            bit += 1
        return value

    while True:
        flag = take(1)
        if flag is None:
            break
        if flag:
            byte = take(8)
            if byte is None:
                break
            out.append(byte)
            window[at] = byte
            at = (at + 1) % WINDOW
        else:
            place = take(PLACE_BITS)
            count = take(COUNT_BITS)
            if place is None or count is None:
                break
            for step in range(count + SHORTEST):
                byte = window[(place + step) % WINDOW]
                out.append(byte)
                window[at] = byte
                at = (at + 1) % WINDOW
        if limit is not None and len(out) > limit:
            raise PackingError("unpacks to more than %d bytes" % limit)
    return bytes(out)


def pack(data):
    """A packed form of the bytes that `unpack` turns back into them."""
    data = bytes(data)
    window = bytearray([FILL]) * WINDOW
    at = FIRST_PLACE
    bits = []

    def put(value, count):
        for shift in range(count - 1, -1, -1):
            bits.append((value >> shift) & 1)

    def write(byte):
        nonlocal at
        window[at] = byte
        at = (at + 1) % WINDOW

    index = 0
    while index < len(data):
        best_place, best_length = 0, 0
        longest = min(LONGEST, len(data) - index)
        if longest >= SHORTEST:
            for place in range(WINDOW):
                # Only repeats that do not read a place they are themselves writing: for those the
                # window as it stands now is what unpack will see.
                length = 0
                while (length < longest and (place + length - at) % WINDOW >= length
                       and window[(place + length) % WINDOW] == data[index + length]):
                    length += 1
                if length > best_length:
                    best_place, best_length = place, length
                    if length == longest:
                        break
        if best_length >= SHORTEST:
            put(0, 1)
            put(best_place, PLACE_BITS)
            put(best_length - SHORTEST, COUNT_BITS)
            for step in range(best_length):
                write(data[index + step])
            index += best_length
        else:
            put(1, 1)
            put(data[index], 8)
            write(data[index])
            index += 1
    while len(bits) % 8:
        bits.append(1)  # a 1 with fewer than eight bits after it: nothing more to read
    out = bytearray()
    for start in range(0, len(bits), 8):
        value = 0
        for one in bits[start:start + 8]:
            value = (value << 1) | one
        out.append(value)
    return bytes(out)
