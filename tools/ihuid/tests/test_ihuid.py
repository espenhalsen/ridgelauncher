# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Tests of ihuid against its own stand-in. No car is involved."""
from __future__ import annotations

import contextlib
import io
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from ihuid import cli, doip, standin, uds  # noqa: E402


class Frames(unittest.TestCase):
    def test_header(self):
        self.assertEqual(doip.frame(doip.IDENTIFY_REQUEST), bytes.fromhex("02fd000100000000"))
        self.assertEqual(doip.frame(doip.DIAGNOSTIC, b"\x0e\x80\x12\x01\x22\xf1\x90"),
                         bytes.fromhex("02fd8001000000070e80120122f190"))
        self.assertEqual(doip.parse_header(bytes.fromhex("02fd800100000007")), (2, 0x8001, 7))
        with self.assertRaises(doip.DoipError):
            doip.parse_header(bytes.fromhex("02fe800100000007"))
        with self.assertRaises(doip.DoipError):
            doip.parse_header(b"short")

    def test_identity_and_masking(self):
        payload = b"YV1ABCDEFGH123456" + bytes.fromhex("1fff") + bytes(12) + b"\0\0"
        entity = doip.parse_identity("169.254.1.2", payload)
        self.assertEqual((entity.vin, entity.logical_address), ("YV1ABCDEFGH123456", 0x1FFF))
        self.assertEqual(entity.masked_vin(), "YV1ABC***********")
        with self.assertRaises(doip.DoipError):
            doip.parse_identity("x", payload[:20])


class ReadsOnly(unittest.TestCase):
    def test_only_a_read_can_be_built(self):
        self.assertEqual(uds.read_request(0xF190), bytes.fromhex("22f190"))
        for service in (0x10, 0x11, 0x14, 0x27, 0x28, 0x2E, 0x2F, 0x31, 0x34, 0x36, 0x37, 0x3D, 0x3E, 0x85):
            with self.assertRaises(uds.UdsError, msg=hex(service)):
                uds.guard(bytes([service, 0x01, 0x02]))
        for wrong in (b"", b"\x22", b"\x22\xf1", b"\x22\xf1\x90\x00"):
            with self.assertRaises(uds.UdsError):
                uds.guard(wrong)
        with self.assertRaises(uds.UdsError):
            uds.read_request(0x10000)

    def test_nothing_else_leaves_the_pc(self):
        with standin.StandIn() as car, doip.Connection("127.0.0.1", port=car.port) as connection:
            connection.activate()
            for request in (bytes.fromhex("1003"), bytes.fromhex("2701"), bytes.fromhex("2ef19000"), bytes.fromhex("1101"),
                            bytes.fromhex("3101ff00"), bytes.fromhex("3e00")):
                with self.assertRaises(uds.UdsError):
                    connection.request(standin.HEAD_UNIT, request)
            self.assertEqual(car.requests, [])                       # not one byte of them arrived
            uds.read(connection, standin.HEAD_UNIT, 0xF188)
            self.assertEqual(car.requests, [bytes.fromhex("22f188")])


class Reading(unittest.TestCase):
    def test_values_refusals_and_slow_answers(self):
        with standin.StandIn() as car, doip.Connection("127.0.0.1", port=car.port) as connection:
            self.assertEqual(connection.activate(), standin.GATEWAY)
            software = uds.read(connection, standin.HEAD_UNIT, 0xF188)
            self.assertEqual(software.data, b"32141790 AB")
            self.assertIn('"32141790 AB"', software.text())
            binary = uds.read(connection, standin.HEAD_UNIT, 0xF12E)
            self.assertTrue(binary.text().startswith("[02 32 14"))
            absent = uds.read(connection, standin.HEAD_UNIT, 0xF199)
            self.assertEqual((absent.data, absent.refusal), (None, 0x31))
            self.assertIn("no such identifier", absent.text())
            self.assertEqual(uds.read(connection, standin.HEAD_UNIT, standin.SLOW).data, b"late")
            with self.assertRaises(doip.DoipError) as caught:
                uds.read(connection, 0x1234, 0xF188)
            self.assertIn("unknown target address", str(caught.exception))

    def test_routing_refused(self):
        with standin.StandIn(grant_routing=False) as car, doip.Connection("127.0.0.1", port=car.port) as connection:
            with self.assertRaises(doip.DoipError) as caught:
                connection.activate()
            self.assertIn("unsupported activation type", str(caught.exception))

    def test_an_answer_to_something_else_is_an_error(self):
        with self.assertRaises(uds.UdsError):
            uds.parse_answer(0xF188, bytes.fromhex("62f18900"))
        with self.assertRaises(uds.UdsError):
            uds.parse_answer(0xF188, bytes.fromhex("5003"))

    def test_discover(self):
        with standin.StandIn() as car:
            found = doip.discover(wait=1.0, targets=("127.0.0.1",), bind="127.0.0.1", port=car.udp_port)
        self.assertEqual([(e.vin, e.logical_address) for e in found], [(standin.VIN, standin.GATEWAY)])


class CommandLine(unittest.TestCase):
    def test_demo_hides_what_identifies(self):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(cli.main(["demo"]), 0)
        text = out.getvalue()
        self.assertIn('"32141790 AB"', text)
        self.assertIn("(hidden: 17 bytes)", text)
        self.assertNotIn(standin.VIN, text)
        self.assertNotIn("SN00012345", text)

    def test_read_with_chosen_identifiers(self):
        out = io.StringIO()
        with standin.StandIn() as car, contextlib.redirect_stdout(out):
            code = cli.main(["read", "--host", "127.0.0.1", "--port", str(car.port), "--id", "F191", "--id", "F190",
                             "--show-identifying"])
        self.assertEqual(code, 0)
        self.assertIn('"31466600 AA"', out.getvalue())
        self.assertIn(standin.VIN, out.getvalue())

    def test_nobody_there(self):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = cli.main(["read", "--host", "127.0.0.1", "--port", "9"])
        self.assertEqual(code, 1)
        self.assertIn("could not read", out.getvalue())


if __name__ == "__main__":
    unittest.main()
