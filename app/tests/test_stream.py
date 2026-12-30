# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""What the program reads of the phone's picture stream itself (src/h264.c, src/ring.c).

No decoder and no car here: the ring through which the phone program hands the video on is made
up as files, each the ring as it stands at one moment, and the PC build reads them the way the
unit's program reads the ring in the car (`--ring FOLDER`), saying what it finds.

  - a parameter set says how large the pictures are: made bit by bit here, by the published
    form of such a stream, for the sizes the car meets and for the forms that are easy to get
    wrong (a crop, half pictures, the profiles with more in front of the size, the byte that is
    put in so that nothing inside a unit looks like the start of one);
  - a parameter set that is cut short, or says something impossible, is refused and nothing is
    read past its end;
  - the lengths in front of a picture's units are made start codes, in place, and only when the
    data is a run of whole units;
  - the ring is read along without anything being taken: a picture is seen at the look after
    the one that first saw it there, a record that goes over the end of the data is read whole,
    a length whose data has not come is waited for, and a writer that has gone round the reader
    is noticed, as is a place that holds no record.

    python -m unittest app.tests.test_stream     (from the repository; or discover -s app/tests)
"""
from __future__ import annotations

import re
import struct
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import support  # noqa: E402

RING_MARK, RING_HEAD, RING_DATA = 0x11435612, 0x18, 0x70800
MORE_BEFORE_THE_SIZE = (100, 110, 122, 244, 44, 83, 86, 118, 128, 138, 139, 134, 135)


# ---- a parameter set, made bit by bit ----

class Bits:
    def __init__(self) -> None:
        self.bits: list[int] = []

    def put(self, value: int, count: int) -> "Bits":
        self.bits += [(value >> (count - 1 - i)) & 1 for i in range(count)]
        return self

    def number(self, value: int) -> "Bits":
        """The stream's own code for a number: so many noughts, a one, as many bits again."""
        width = (value + 1).bit_length()
        return self.put(0, width - 1).put(value + 1, width)

    def signed(self, value: int) -> "Bits":
        return self.number(2 * value - 1 if value > 0 else -2 * value)

    def bytes(self) -> bytes:
        bits = self.bits + [1]                       # the stop bit, then noughts to a whole byte
        bits += [0] * (-len(bits) % 8)
        return bytes(int("".join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8))


def guarded(raw: bytes) -> bytes:
    """With a 3 put in wherever two noughts would be followed by a byte of 3 or less."""
    out, noughts = bytearray(), 0
    for value in raw:
        if noughts >= 2 and value <= 3:
            out.append(3)
            noughts = 0
        out.append(value)
        noughts = noughts + 1 if value == 0 else 0
    return bytes(out)


def parameter_set(width: int, height: int, profile: int = 66, level: int = 31, frames_only: bool = True, chroma: int = 1,
                  order: int = 2, number_bits: int = 0, lists: tuple = (), kept: int = 1, crop_left_top: tuple = (0, 0),
                  first_byte: int = 0x67) -> bytes:
    """A sequence parameter set for pictures of that size, from the byte that says its kind."""
    step_x = 1 if chroma in (0, 3) else 2
    step_y = (2 if chroma == 1 else 1) * (1 if frames_only else 2)
    blocks_wide = -(-(width + step_x * crop_left_top[0]) // 16)
    rows = -(-(height + step_y * crop_left_top[1]) // (16 if frames_only else 32))
    coded_w, coded_h = 16 * blocks_wide, rows * (16 if frames_only else 32)
    right = (coded_w - width) // step_x - crop_left_top[0]
    bottom = (coded_h - height) // step_y - crop_left_top[1]
    assert coded_w - step_x * (crop_left_top[0] + right) == width and coded_h - step_y * (crop_left_top[1] + bottom) == height
    b = Bits().put(profile, 8).put(0, 8).put(level, 8).number(0)
    if profile in MORE_BEFORE_THE_SIZE:
        b.number(chroma)
        if chroma == 3:
            b.put(0, 1)
        b.number(0).number(0).put(0, 1)
        b.put(1 if lists else 0, 1)
        if lists:
            for i in range(8 if chroma != 3 else 12):
                steps = lists[i] if i < len(lists) else None
                b.put(0 if steps is None else 1, 1)
                if steps is not None:
                    last = following = 8
                    for j in range(16 if i < 6 else 64):
                        if following:
                            delta = steps[j] if j < len(steps) else 0
                            b.signed(delta)
                            following = (last + delta + 256) % 256
                        if following:
                            last = following
    b.number(number_bits).number(order)
    if order == 0:
        b.number(2)
    elif order == 1:
        b.put(0, 1).signed(-3).signed(5).number(3).signed(1).signed(-2).signed(700)
    b.number(kept).put(0, 1).number(blocks_wide - 1).number(rows - 1).put(1 if frames_only else 0, 1)
    if not frames_only:
        b.put(0, 1)
    b.put(1, 1)
    cropped = bool(right or bottom or crop_left_top != (0, 0))
    b.put(1 if cropped else 0, 1)
    if cropped:
        b.number(crop_left_top[0]).number(right).number(crop_left_top[1]).number(bottom)
    b.put(0, 1)                                      # nothing more about how it is to be shown
    return bytes([first_byte]) + guarded(b.bytes())


PICTURE_SET = bytes([0x68, 0xCE, 0x3C, 0x80])


def slice_unit(key: bool, size: int = 40, fill: int = 0x55) -> bytes:
    return bytes([0x65 if key else 0x41]) + bytes([0x88]) + bytes([fill]) * (size - 2)


def with_lengths(units: list[bytes]) -> bytes:
    return b"".join(struct.pack(">I", len(u)) + u for u in units)


def with_start_codes(units: list[bytes]) -> bytes:
    return b"".join(b"\0\0\0\1" + u for u in units)


def sum_of(data: bytes) -> int:
    value = 0x811C9DC5
    for byte in data:
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return value


# ---- a ring, made up ----

class Ring:
    def __init__(self, put: int = 0) -> None:
        self.data = bytearray(RING_DATA)
        self.put = put
        self.mark = RING_MARK

    def write(self, payload: bytes) -> None:
        for i, value in enumerate(payload):
            self.data[(self.put + i) % RING_DATA] = value
        self.put = (self.put + len(payload)) % RING_DATA

    def length_only(self, payload: bytes) -> bytes:
        """The length of a record without its data, as the writer leaves it for a moment."""
        self.write(struct.pack("<I", len(payload)))
        return payload

    def data_of(self, payload: bytes) -> None:
        self.write(payload + bytes(-len(payload) % 4))

    def record(self, payload: bytes) -> None:
        self.data_of(self.length_only(payload))

    def picture(self, time: int, payload: bytes) -> None:
        self.record(struct.pack("<Q", time))
        self.record(payload)

    def image(self, put: int | None = None) -> bytes:
        return struct.pack("<6I", self.mark, self.put if put is None else put, self.put, 0, 2, 0) + bytes(self.data)


def read(images: list[bytes], *options: str, ring_at: int = 0) -> tuple[int, str]:
    """What the program says of those copies of a ring, read one after the other."""
    with tempfile.TemporaryDirectory() as folder:
        for i, image in enumerate(images):
            (Path(folder) / f"{i:02d}.bin").write_bytes(bytes(ring_at) + image)
        code, log, _ = support.run("--ring", folder, "--ring-at", str(ring_at), *options)
    return code, "\n".join(line for line in log.splitlines() if "ring:" in line)


PICTURE = re.compile(r"a picture of (\d+) bytes at ([0-9a-f]+), time (\d+) (\d+), sum ([0-9a-f]{8}): ([^,]+), (\d+) units \((\d+) bad\), "
                     r"kinds \[([0-9 ]*)\](, needs nothing before it)?(, with a parameter set)?, first part of a picture at (\d+), sum now ([0-9a-f]{8})")
SIZE = re.compile(r"its parameter set: (\d+) by (\d+), coded (\d+) by (\d+), shown from (\d+),(\d+); profile (\d+), level (\d+), (\d+) pictures kept, (whole|half) pictures")


def pictures(log: str) -> list[dict]:
    found = []
    for m in PICTURE.finditer(log):
        found.append({"bytes": int(m[1]), "at": int(m[2], 16), "time": int(m[3]) | int(m[4]) << 32, "sum": int(m[5], 16), "how": m[6],
                      "units": int(m[7]), "bad": int(m[8]), "kinds": [int(k) for k in m[9].split()], "key": bool(m[10]),
                      "set": bool(m[11]), "picture_at": int(m[12]), "sum_now": int(m[13], 16)})
    return found


def one_picture(payload: bytes) -> tuple[str, list[dict]]:
    ring = Ring()
    first = ring.image()
    ring.picture(1000, payload)
    code, log = read([first, ring.image()])
    return log, pictures(log)


def size_said(unit: bytes) -> tuple | None:
    log, found = one_picture(with_lengths([unit, PICTURE_SET, slice_unit(True)]))
    m = SIZE.search(log)
    return None if not m else tuple(int(m[i]) for i in range(1, 10)) + (m[10],)


# ---- the tests ----

class TheSizeOfThePictures(unittest.TestCase):
    def test_the_sizes_the_car_meets(self):
        for width, height in ((748, 480), (748, 848), (748, 856), (640, 384), (1280, 720), (16, 16), (4096, 4096)):
            with self.subTest(width=width, height=height):
                said = size_said(parameter_set(width, height))
                self.assertIsNotNone(said)
                self.assertEqual(said[:2], (width, height))
                self.assertEqual(said[2:4], (-(-width // 16) * 16, -(-height // 16) * 16))
                self.assertEqual(said[4:6], (0, 0))

    def test_the_large_view_is_coded_in_whole_blocks_and_cut(self):
        self.assertEqual(size_said(parameter_set(748, 856))[:6], (748, 856, 752, 864, 0, 0))

    def test_what_stands_beside_the_size_is_said_too(self):
        said = size_said(parameter_set(748, 856, profile=77, level=40, kept=3))
        self.assertEqual(said[6:], (77, 40, 3, "whole"))

    def test_a_crop_at_the_left_and_the_top(self):
        said = size_said(parameter_set(748, 856, crop_left_top=(1, 2)))
        self.assertEqual(said[:2], (748, 856))
        self.assertEqual(said[4:6], (2, 4))            # counted in steps of two points, as the colours are kept

    def test_half_pictures_are_twice_as_high_as_their_rows_say(self):
        said = size_said(parameter_set(720, 576, frames_only=False))
        self.assertEqual(said[:4] + (said[9],), (720, 576, 720, 576, "half"))
        said = size_said(parameter_set(720, 572, frames_only=False))
        self.assertEqual(said[:4], (720, 572, 720, 576))   # a cut of one step is four lines then

    def test_the_three_ways_a_stream_may_order_its_pictures(self):
        for order in (0, 1, 2):
            with self.subTest(order=order):
                self.assertEqual(size_said(parameter_set(748, 856, order=order))[:2], (748, 856))

    def test_the_profiles_with_more_in_front_of_the_size(self):
        for profile in MORE_BEFORE_THE_SIZE:
            with self.subTest(profile=profile):
                said = size_said(parameter_set(748, 856, profile=profile))
                self.assertEqual(said[:2] + (said[6],), (748, 856, profile))

    def test_how_the_colours_are_kept_decides_the_step_of_a_cut(self):
        for chroma, width, height in ((0, 747, 855), (1, 748, 856), (2, 748, 855), (3, 747, 855)):
            with self.subTest(chroma=chroma):
                self.assertEqual(size_said(parameter_set(width, height, profile=100, chroma=chroma))[:4], (width, height, 752, 864))

    def test_lists_of_scaling_numbers_are_come_past(self):
        lists = ((1, -2, 3), None, tuple([0] * 16), (-8,), None, (5,) * 16, (2, 2, -3) + (1,) * 61, (-8, 9))
        self.assertEqual(size_said(parameter_set(748, 856, profile=100, lists=lists))[:2], (748, 856))
        self.assertEqual(size_said(parameter_set(748, 856, profile=244, chroma=3, lists=lists + ((1,), None, (0,), (3, 3))))[:2], (747 + 1, 856))

    def test_the_byte_put_in_between_noughts_is_no_part_of_the_numbers(self):
        # A number with many bits of nought in front of the size makes two bytes of nought followed by a small one.
        tried = 0
        for number_bits in [2 ** k + d for k in range(16, 32) for d in (-2, 0, 5)]:
            unit = parameter_set(748, 856, number_bits=number_bits)
            if b"\0\0\3" not in unit or tried >= 4:
                continue
            tried += 1
            with self.subTest(number_bits=number_bits):
                self.assertEqual(size_said(unit)[:2], (748, 856))
        self.assertGreaterEqual(tried, 2, "no parameter set here had the byte put in")

    def test_a_parameter_set_cut_short_is_refused_at_every_length(self):
        unit = parameter_set(748, 856, profile=100, order=1, lists=((1, 2, 3),), crop_left_top=(1, 1))
        whole = size_said(unit)
        self.assertEqual(whole[:2], (748, 856))
        refused = 0
        for length in range(1, len(unit)):
            log, found = one_picture(with_lengths([unit[:length], PICTURE_SET, slice_unit(True)]))
            self.assertEqual(len(found), 1, log)
            said = SIZE.search(log)
            if said is None:
                refused += 1
                if length >= 1:
                    self.assertIn("could not be read", log)
            else:
                # A cut that takes only noughts off the end leaves every number where it was.
                self.assertEqual((int(said[1]), int(said[2])), (748, 856), f"cut to {length} bytes it says another size")
        self.assertGreaterEqual(refused, len(unit) - 4)

    def test_what_a_parameter_set_may_not_say(self):
        good = parameter_set(748, 856)
        self.assertIsNotNone(size_said(good))
        self.assertIsNone(size_said(parameter_set(4112, 856)))                    # wider than anything this program takes
        self.assertIsNone(size_said(parameter_set(748, 4112)))
        self.assertIsNone(size_said(parameter_set(748, 856, order=3)))            # no such order
        self.assertIsNone(size_said(parameter_set(748, 856, profile=100, chroma=4)))
        # A cut that leaves nothing: 47 blocks wide, 376 steps of two points cut away.
        b = Bits().put(66, 8).put(0, 8).put(31, 8).number(0).number(0).number(2).number(1).put(0, 1)
        b.number(46).number(53).put(1, 1).put(1, 1).put(1, 1).number(200).number(176).number(0).number(4).put(0, 1)
        self.assertIsNone(size_said(bytes([0x67]) + guarded(b.bytes())))
        # A number with more noughts in front than any number has.
        b = Bits().put(66, 8).put(0, 8).put(31, 8).put(0, 40).put(1, 1).put(0, 64)
        self.assertIsNone(size_said(bytes([0x67]) + guarded(b.bytes())))

    def test_a_unit_marked_forbidden_is_no_parameter_set(self):
        log, found = one_picture(with_lengths([parameter_set(748, 856, first_byte=0xE7), PICTURE_SET, slice_unit(True)]))
        self.assertEqual(found[0]["bad"], 1)
        self.assertFalse(found[0]["set"])
        self.assertNotIn("its parameter set", log)


class TheUnitsOfAPicture(unittest.TestCase):
    def test_lengths_are_made_start_codes_in_place(self):
        units = [parameter_set(748, 856), PICTURE_SET, slice_unit(True, 300)]
        payload = with_lengths(units)
        log, found = one_picture(payload)
        self.assertEqual(len(found), 1, log)
        p = found[0]
        self.assertEqual((p["bytes"], p["sum"]), (len(payload), sum_of(payload)))
        self.assertEqual(p["how"], "lengths made start codes")
        self.assertEqual(p["sum_now"], sum_of(with_start_codes(units)))
        self.assertEqual((p["units"], p["bad"], p["kinds"], p["key"], p["set"]), (3, 0, [5, 7, 8], True, True))
        self.assertEqual(p["picture_at"], 4 + len(units[0]) + 4 + len(units[1]))

    def test_a_picture_that_builds_on_the_one_before(self):
        payload = with_lengths([slice_unit(False, 90)])
        log, found = one_picture(payload)
        p = found[0]
        self.assertEqual((p["units"], p["kinds"], p["key"], p["set"], p["picture_at"]), (1, [1], False, False, 0))
        self.assertNotIn("its parameter set", log)

    def test_parameter_sets_alone_hold_no_part_of_a_picture(self):
        payload = with_lengths([parameter_set(748, 856), PICTURE_SET])
        p = one_picture(payload)[1][0]
        self.assertEqual((p["kinds"], p["key"], p["set"], p["picture_at"]), ([7, 8], False, True, len(payload)))

    def test_data_that_has_start_codes_already_is_left_as_it_is(self):
        units = [parameter_set(748, 480), PICTURE_SET, slice_unit(True, 61)]
        for payload in (with_start_codes(units), b"\0\0\1" + units[0] + b"\0\0\1" + units[1] + b"\0\0\0\1" + units[2]):
            with self.subTest(length=len(payload)):
                log, found = one_picture(payload)
                p = found[0]
                self.assertEqual(p["how"], "start codes already")
                self.assertEqual(p["sum_now"], p["sum"])
                self.assertEqual((p["units"], p["kinds"], p["key"]), (3, [5, 7, 8], True))
                self.assertIn("its parameter set: 748 by 480", log)

    def test_what_is_no_run_of_whole_units_is_left_alone(self):
        units = [parameter_set(748, 856), slice_unit(True, 100)]
        good = with_lengths(units)
        for name, payload in (("a length of nought", struct.pack(">I", 0) + good),
                              ("a length past the end", good[:-1]),
                              ("bytes left over", good + b"\x09\x10"),
                              ("a length larger than everything", struct.pack(">I", 0x7FFFFFFF) + units[1]),
                              ("nothing that looks like either", bytes([0x21, 0x43, 0x65, 0x87, 0x99, 0xAA]))):
            with self.subTest(name):
                log, found = one_picture(payload)
                self.assertEqual(len(found), 1, log)
                self.assertEqual(found[0]["how"], "NOT a run of whole units")
                self.assertEqual(found[0]["sum_now"], found[0]["sum"])

    def test_an_empty_unit_between_start_codes_is_counted_bad(self):
        payload = b"\0\0\0\1" + PICTURE_SET + b"\0\0\0\1" + b"\0\0\0\1" + slice_unit(False, 33)
        p = one_picture(payload)[1][0]
        self.assertEqual((p["units"], p["bad"], p["kinds"]), (3, 1, [1, 8]))


class ReadingAlong(unittest.TestCase):
    def setUp(self):
        self.key = with_lengths([parameter_set(748, 856), PICTURE_SET, slice_unit(True, 500)])
        self.next = [with_lengths([slice_unit(False, 60 + 7 * i, fill=i)]) for i in range(12)]

    def test_nothing_that_was_there_before_the_beginning_is_read(self):
        ring = Ring()
        ring.picture(1, self.key)
        code, log = read([ring.image(), ring.image()])
        self.assertEqual(code, 0)
        self.assertEqual(pictures(log), [])
        self.assertIn("0 pictures", log)

    def test_pictures_are_read_in_order_each_with_its_time(self):
        ring = Ring(put=0x1000)
        images = [ring.image()]
        ring.picture(5_000_000_123, self.key)
        images.append(ring.image())
        for i in range(3):
            ring.picture(5_000_000_200 + i, self.next[i])
        images.append(ring.image())
        ring.picture(77, self.next[3])
        images.append(ring.image())
        code, log = read(images)
        found = pictures(log)
        self.assertEqual([p["time"] for p in found], [5_000_000_123, 5_000_000_200, 5_000_000_201, 5_000_000_202, 77])
        self.assertEqual([p["sum"] for p in found], [sum_of(x) for x in (self.key, *self.next[:4])])
        self.assertEqual([p["key"] for p in found], [True, False, False, False, False])
        self.assertEqual(found[0]["at"], 0x1000)      # where the reader stood: at the picture's time
        self.assertIn("5 pictures, 0 times gone round, 0 times no record, 0 too large", log)

    def test_a_record_that_goes_over_the_end_of_the_data_is_read_whole(self):
        for back in (4, 8, 12, 16, 20, 200, len(self.key) + 16 - 4, len(self.key) + 16):
            with self.subTest(back=back):
                ring = Ring(put=RING_DATA - back)
                images = [ring.image()]
                ring.picture(9, self.key)
                ring.picture(10, self.next[0])
                images.append(ring.image())
                found = pictures(read(images)[1])
                self.assertEqual([(p["time"], p["sum"]) for p in found], [(9, sum_of(self.key)), (10, sum_of(self.next[0]))])
                self.assertTrue(found[0]["key"])

    def test_a_writer_whose_place_stands_at_the_very_end_is_at_the_beginning(self):
        ring = Ring(put=RING_DATA - (len(self.key) + 3 & ~3) - 16)
        images = [ring.image()]
        ring.picture(4, self.key)
        self.assertEqual(ring.put, 0)
        images.append(ring.image(put=RING_DATA))
        ring.picture(5, self.next[1])
        images.append(ring.image())
        found = pictures(read(images)[1])
        self.assertEqual([p["time"] for p in found], [4, 5])

    def test_a_length_whose_data_has_not_come_is_waited_for(self):
        ring = Ring(put=0x200)
        images = [ring.image()]
        ring.record(struct.pack("<Q", 31))
        rest = ring.length_only(self.key)
        images.append(ring.image())                 # the time is there, and the picture's length, and nothing more
        code, log = read(images)
        self.assertEqual(pictures(log), [])
        self.assertIn("waiting at 20c", log)
        ring.data_of(rest)
        images.append(ring.image())
        found = pictures(read(images)[1])
        self.assertEqual([(p["time"], p["sum"]) for p in found], [(31, sum_of(self.key))])

    def test_a_picture_is_seen_at_the_look_after_the_one_that_first_saw_it_there(self):
        # One copy, looked at twice by the reading run: the first look only notes where the writer is.
        ring = Ring()
        images = [ring.image()]
        ring.picture(1, self.key)
        images.append(ring.image())
        log = read(images)[1]
        self.assertLess(log.index("file 1:"), log.index("a picture of"))
        self.assertEqual(len(pictures(log)), 1)

    def behind(self, more: int) -> tuple[str, list[dict], list[bytes]]:
        """A reader kept from reading: six large pictures come, it takes one; then `more` come; then a small one."""
        ring = Ring(put=0x4000)
        images = [ring.image()]
        large = [with_lengths([slice_unit(False, 60000, fill=i + 1)]) for i in range(6 + more)]
        for i in range(6):
            ring.picture(100 + i, large[i])
        images.append(ring.image())
        for i in range(6, 6 + more):
            ring.picture(100 + i, large[i])
        images.append(ring.image())
        ring.picture(900, self.next[2])
        images.append(ring.image())
        code, log = read(images, "--ring-takes", "1")
        self.assertEqual(code, 0)
        return log, pictures(log), large

    def test_a_writer_that_has_gone_round_the_reader_is_noticed(self):
        # The reader stands 300,000 bytes behind; the ring has room for 160,000 more before the writer meets it.
        log, found, large = self.behind(3)
        self.assertIn("begun anew", log)
        self.assertIn("1 times gone round", log)
        self.assertEqual([p["time"] for p in found], [100, 900])
        self.assertEqual(found[-1]["sum"], sum_of(self.next[2]))

    def test_a_reader_far_behind_reads_on_while_the_writer_has_not_met_it(self):
        # The writer may come as near as it likes; only coming round is the end.
        log, found, large = self.behind(2)
        self.assertNotIn("begun anew", log)
        self.assertEqual([p["time"] for p in found], [100, 101, 102])
        self.assertEqual([p["sum"] for p in found], [sum_of(x) for x in large[:3]])

    def test_what_is_no_record_is_left_and_the_reading_begins_anew(self):
        for name, bad in (("a length of nought", 0), ("a length longer than the ring", RING_DATA), ("a length of all ones", 0xFFFFFFFF)):
            with self.subTest(name):
                ring = Ring(put=0x800)
                images = [ring.image()]
                ring.write(struct.pack("<I", bad) + bytes(60))
                images.append(ring.image())
                ring.picture(8, self.key)
                images.append(ring.image())
                code, log = read(images)
                self.assertIn("1 times no record", log)
                self.assertEqual([p["time"] for p in pictures(log)], [8])

    def test_what_has_no_mark_is_no_ring(self):
        ring = Ring()
        ring.mark = 0x11435613
        code, log = read([ring.image()])
        self.assertEqual(code, 1)
        self.assertIn("no ring", log)
        self.assertEqual(pictures(log), [])
        ring = Ring()
        code, log = read([ring.image(put=RING_DATA + 4)])
        self.assertEqual(code, 1)

    def test_a_ring_that_loses_its_mark_is_left(self):
        ring = Ring()
        images = [ring.image()]
        ring.picture(1, self.key)
        ring.mark = 0
        images.append(ring.image())
        code, log = read(images)
        self.assertEqual(code, 1)
        self.assertEqual(pictures(log), [])
        self.assertIn("no ring any more", log)

    def test_the_ring_inside_a_larger_file_as_a_visit_brings_it(self):
        ring = Ring()
        images = [ring.image()]
        ring.picture(6, self.key)
        images.append(ring.image())
        found = pictures(read([i + bytes(0x100000 - 0x30000 - len(i)) for i in images], ring_at=0x30000)[1])
        self.assertEqual([p["sum"] for p in found], [sum_of(self.key)])

    def test_one_copy_read_from_a_place_the_desk_names(self):
        ring = Ring()
        ring.picture(1, self.key)
        second = ring.put
        ring.picture(2, self.next[0])
        ring.picture(3, self.next[1])
        found = pictures(read([ring.image()], "--ring-from", "0")[1])
        self.assertEqual([p["time"] for p in found], [1, 2, 3])
        found = pictures(read([ring.image()], "--ring-from", str(second))[1])
        self.assertEqual([p["time"] for p in found], [2, 3])

    def test_a_file_too_short_to_hold_a_ring(self):
        ring = Ring()
        code, log = read([ring.image()[:-1]])
        self.assertEqual(code, 1)
        self.assertIn("no whole ring", log)


if __name__ == "__main__":
    unittest.main()
