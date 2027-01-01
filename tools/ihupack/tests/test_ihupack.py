# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
import codecs
import json
import os
import struct
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from ihupack import descriptor as desc
from ihupack.checksums import crc16, crc16_reference, crc32
from ihupack.ledger import Ledger, LedgerError
from ihupack.manifest import AppManifest, ManifestError, parse_manifest, png_size
from ihupack.package import PackageError, PackageSpec, build, inspect
from ihupack.vbf import Hex, Ident, VbfError, find_header_end, frame, parse_container, parse_header_text, render_header
from ihupack.winpath import PathError, app_directory, check_destination, check_file_name, destination_for, resolve

PACKAGE_ID = 0x48410001
DEST = destination_for(PACKAGE_ID)


def png(width, height):
    return b"\x89PNG\r\n\x1a\n" + struct.pack(">I", 13) + b"IHDR" + struct.pack(">II", width, height) + bytes(9)


def sample_files():
    manifest = AppManifest(package_id=PACKAGE_ID, part_number="48410001AA",
                           view_process="App.exe", name="Sample")
    return [
        ("ManifestFile.ini", manifest.encode()),
        ("App.exe", b"MZ" + bytes(range(256)) * 20),
        ("icon.png", png(84, 84)),
        ("otaicon.png", png(84, 84)),
        ("miniicon.png", png(80, 80)),
    ]


def sample(version="AB", files=None):
    return PackageSpec(files=files or sample_files(), destination=DEST, version=version, package_id=PACKAGE_ID)


class ChecksumTests(unittest.TestCase):
    def test_crc16_check_value(self):
        self.assertEqual(crc16(b"123456789"), 0x29B1)
        self.assertEqual(crc16(b""), 0xFFFF)

    def test_crc16_matches_bitwise_definition(self):
        for data in (b"", b"\x00", b"\xff" * 7, bytes(range(256)), os.urandom(1000)):
            self.assertEqual(crc16(data), crc16_reference(data))

    def test_crc32_check_value(self):
        self.assertEqual(crc32(b"123456789"), 0xCBF43926)


class HeaderTests(unittest.TestCase):
    def test_render_is_exact(self):
        text = render_header([
            ("sw_part_number", "32218469"),
            ("sw_version", "AO"),
            ("sw_part_type", Ident("DATA")),
            ("data_format_identifier", Hex(0, 2)),
            ("ecu_address", Hex(0x1201, 4)),
            ("file_checksum", Hex(0x1A2B3C4D, 8)),
        ])
        self.assertEqual(
            text,
            'vbf_version = 2.5;\r\n'
            'header {\r\n'
            '    sw_part_number = "32218469";\r\n'
            '    sw_version = "AO";\r\n'
            '    sw_part_type = DATA;\r\n'
            '    data_format_identifier = 0x00;\r\n'
            '    ecu_address = 0x1201;\r\n'
            '    file_checksum = 0x1A2B3C4D;\r\n'
            '}',
        )

    def test_parse_round_trip(self):
        fields = [("sw_part_number", "1"), ("list", ["a", "b"]), ("n", Hex(0x10, 4)), ("t", Ident("EXE"))]
        header = parse_header_text(render_header(fields))
        self.assertEqual(header.version, "2.5")
        self.assertEqual(header.fields, fields)

    def test_manufacturer_style_header(self):
        text = (
            "vbf_version = 2.6;\n"
            "header {\n"
            "    // a comment with a } brace\n"
            '    sw_part_number = "31494215";\n'
            '    description = {"line with } brace", "second"};\n'
            "    erase = {{0x00010000, 0x00020000}, {0x1, 0x2}};\n"
            "    call = 0x00010000;\n"
            "    file_checksum = 0xDEADBEEF;\n"
            "}"
        )
        raw = text.encode("ascii") + b"\x00" * 4
        end = find_header_end(raw)
        self.assertEqual(raw[end - 1:end], b"}")
        header = parse_header_text(text)
        self.assertEqual(header.get("description"), ["line with } brace", "second"])
        self.assertEqual(header.get_int("file_checksum"), 0xDEADBEEF)
        self.assertEqual([[int(x) for x in pair] for pair in header.get("erase")],
                         [[0x10000, 0x20000], [1, 2]])

    def test_missing_header_is_an_error(self):
        with self.assertRaises(VbfError):
            find_header_end(b"not a container at all")


class PathTests(unittest.TestCase):
    def test_published_form_resolves_to_app_directory(self):
        self.assertEqual(DEST, "HDD4\\z\\..\\..\\HDD3\\Qt\\0x48410001\\app\\")
        self.assertEqual(resolve(DEST).text, "\\HDD3\\Qt\\0x48410001\\app")
        self.assertEqual(app_directory(PACKAGE_ID), "\\HDD3\\Qt\\0x48410001\\app")

    def test_escape_above_root_is_detected(self):
        self.assertTrue(resolve("a\\..\\..\\b").escaped)
        with self.assertRaises(PathError):
            check_destination("HDD3\\..\\..\\Windows\\")

    def test_destination_policy(self):
        check_destination(DEST, PACKAGE_ID)
        for bad in (
            "HDD3\\Qt\\0x48410001\\app",            # no trailing backslash
            "HDD4\\CDDB\\",                          # not an app directory
            "HDD3\\Qt\\0x48410001\\app\\..\\..\\",  # climbs out of the app directory
            "HDD3\\Qt\\0x48410001\\app\\sub,x\\",   # comma would break the descriptor
            "SD\\APL\\",                             # the application partition
        ):
            with self.assertRaises(PathError, msg=bad):
                check_destination(bad, PACKAGE_ID)
        with self.assertRaises(PathError):
            check_destination(destination_for(0x00000014), PACKAGE_ID)

    def test_research_override_keeps_syntax_checks(self):
        self.assertEqual(check_destination("HDD4\\CDDB\\", allow_anywhere=True).text, "\\HDD4\\CDDB")
        with self.assertRaises(PathError):
            check_destination("..\\x\\", allow_anywhere=True)

    def test_file_names(self):
        check_file_name("App.exe")
        for bad in ("", "a\\b", "..", "x,y", "q=1", "a" * 65, "trailing.", "caf\u00e9.txt"):
            with self.assertRaises(PathError, msg=bad):
                check_file_name(bad)


class BuildTests(unittest.TestCase):
    def test_layout(self):
        spec = sample()
        raw = build(spec)
        container = parse_container(raw)
        self.assertEqual(len(container.blocks), len(spec.files) + 1)
        self.assertEqual(container.header.get_text("sw_part_type"), "DATA")
        self.assertEqual(container.header.get_int("file_checksum"), zlib.crc32(raw[container.header.end:]))
        for block in container.blocks:
            self.assertEqual(block.start_address, 0)
            self.assertEqual(crc16(container.data(block.index)), block.stored_crc16)
        block0 = bytes(container.data(0)).decode("ascii")
        self.assertTrue(block0.endswith("}\r\n"))
        self.assertIn('        "SPA_PPLICATION  ",\r\n', block0)
        self.assertIn("file_checksum = 0x00000000;", block0)
        rows = parse_header_text(block0.rstrip("\r\n")).get("description")
        self.assertTrue(all(len(row) <= 76 for row in rows[1:]))
        self.assertTrue(all(len(row) == 76 for row in rows[1:-1]))

    def test_descriptor_matches_payload(self):
        spec = sample()
        raw = build(spec)
        _, descriptor = desc.parse_block0(parse_container(raw).data(0))
        self.assertEqual(descriptor.summary_value("M"), "%02X" % len(spec.files))
        self.assertEqual(int(descriptor.summary_value("Z"), 16), sum(len(d) for _, d in spec.files))
        self.assertEqual(descriptor.summary_value("W"), "001")
        for module, (name, data) in zip(descriptor.modules, spec.files):
            self.assertEqual(module.sw_type, 0x46)
            self.assertEqual(module.block_name, "CDDB")
            self.assertEqual(module.path, DEST)
            self.assertEqual(module.crc32, zlib.crc32(data))
            record = module.files[0]
            self.assertEqual(record.name, name)
            self.assertEqual(raw[record.offset:record.offset + record.length], data)

    def test_first_offset_formula(self):
        spec = sample()
        raw = build(spec)
        container = parse_container(raw)
        expected = container.header.end + 10 + container.blocks[0].length + 8
        self.assertEqual(inspect(raw).files[0].offset, expected)

    def test_build_is_deterministic_and_version_only_changes_expected_bytes(self):
        a, b = build(sample("AB")), build(sample("AB"))
        self.assertEqual(a, b)
        c = build(sample("AC"))
        self.assertEqual(len(a), len(c))
        self.assertNotEqual(a, c)

    def test_inspect_reports_targets(self):
        report = inspect(build(sample()))
        self.assertFalse(report.errors, report.errors)
        self.assertFalse(report.warnings, report.warnings)
        self.assertEqual(report.files[1].target, "\\HDD3\\Qt\\0x48410001\\app\\App.exe")
        self.assertEqual(report.manifest["Common"]["PackageID"], "0x48410001")
        json.dumps(report.as_dict())

    def test_damage_is_detected_everywhere(self):
        raw = build(sample())
        container = parse_container(raw)
        positions = [container.header.end + 3,                      # block 0 frame
                     container.blocks[0].data_offset + 40,          # descriptor text
                     container.blocks[2].data_offset + 5,           # a file
                     len(raw) - 1]                                  # last CRC
        for position in positions:
            damaged = bytearray(raw)
            damaged[position] ^= 0x01
            try:
                report = inspect(bytes(damaged))
            except VbfError:
                continue
            self.assertTrue(report.errors, "damage at %d went unnoticed" % position)

    def test_rejects_bad_specs(self):
        for change in (
            dict(files=[]),
            dict(files=[("a\\b.exe", b"x")]),
            dict(files=[("A.exe", b"x"), ("a.EXE", b"y")]),
            dict(version=""),
            dict(version='A"'),
            dict(ecu_address=0),
            dict(destination="HDD4\\CDDB\\"),
        ):
            spec = sample()
            for key, value in change.items():
                setattr(spec, key, value)
            with self.assertRaises((PackageError, PathError), msg=str(change)):
                build(spec)

    def test_module_count_limit(self):
        files = [("f%03d.bin" % i, b"x") for i in range(256)]
        with self.assertRaises(VbfError):
            build(sample(files=files))
        self.assertFalse(inspect(build(sample(files=files[:255]))).errors)

    def test_the_count_of_modules_is_written_in_hexadecimal_as_the_unit_reads_it(self):
        """Test T-0024, 2027-01-01: the first package with ten files said "M=10", the unit read sixteen, looked for
        sixteen module records and could not read the file. Up to nine files the decimal and the hexadecimal text are
        the same, which is why no package before it showed it."""
        for count, text in ((1, "01"), (9, "09"), (10, "0A"), (11, "0B"), (15, "0F"), (16, "10"), (26, "1A"), (255, "FF")):
            with self.subTest(count=count):
                files = [("f%03d.bin" % i, b"x%d" % i) for i in range(count)]
                raw = build(sample(files=files))
                _, descriptor = desc.parse_block0(parse_container(raw).data(0))
                self.assertEqual(descriptor.summary_value("M"), text)
                self.assertEqual(int(descriptor.summary_value("M"), 16), len(descriptor.modules))
                self.assertEqual(len(descriptor.modules), count)
                self.assertFalse(inspect(raw).errors)

    def test_a_count_written_in_decimal_is_found_to_be_wrong(self):
        """The package of version 1.0.0 as it was made on 2026-12-31: ten modules under "M=10". The inspector read the
        count in decimal then and found no problem; it reads it as the unit does now."""
        from unittest import mock
        real = desc.descriptor_text

        def as_it_was(entries, destination, **more):
            text = real(entries, destination, **more)
            self.assertTrue(text.startswith("M=0A,"))
            return "M=10," + text[5:]

        files = [("f%03d.bin" % i, b"x%d" % i) for i in range(10)]
        with mock.patch.object(desc, "descriptor_text", as_it_was):
            with self.assertRaises(PackageError) as refused:        # the builder holds what it built against the inspector
                build(sample(files=files))
        self.assertIn("summary says 16 modules (M=10, read in hexadecimal as the unit reads it), descriptor lists 10",
                      str(refused.exception))
        # Nine files are the same text either way, and were never wrong.
        self.assertFalse(inspect(build(sample(files=files[:9]))).errors)

    def test_empty_file_is_carried(self):
        report = inspect(build(sample(files=[("empty.txt", b"")])))
        self.assertFalse(report.errors, report.errors)
        self.assertEqual(report.files[0].length, 0)


class TolerantParsingTests(unittest.TestCase):
    def test_manufacturer_like_descriptor(self):
        strings = [
            "SPA_APPLICATION ",
            "M=01,Z=00000030,W=002,V=050806110F00,S=46,N=00000002,B=CDDB_17_13_300,L=0000",
            "0030,A=00000000,C=0BADF00D,P=,F=one.gdb,a=00000400,l=00000010,i=00000000,F=",
            "two.gdb,a=00000410,l=00000020,i=00000001,X=unknown",
        ]
        descriptor = desc.parse_descriptor_strings(strings)
        self.assertEqual(descriptor.banner, "SPA_APPLICATION ")
        module = descriptor.modules[0]
        self.assertEqual(module.path, "")
        self.assertEqual(module.file_count, 2)
        self.assertEqual([f.name for f in module.files], ["one.gdb", "two.gdb"])
        self.assertEqual(module.files[1].index, 1)

    def test_container_without_descriptor(self):
        header = render_header([("sw_part_number", "31494215"), ("sw_part_type", Ident("EXE")),
                                ("file_checksum", Hex(0, 8))]).encode("ascii")
        body = frame(b"\x01\x02\x03\x04", 0x8000)
        raw = header.replace(b"0x00000000", b"0x%08X" % zlib.crc32(body)) + body
        report = inspect(raw)
        self.assertFalse(report.has_descriptor)
        self.assertFalse(report.errors, report.errors)


class PackingTests(unittest.TestCase):
    """The packing of a manufacturer's blocks (data_format_identifier 0x10)."""

    def test_what_is_packed_unpacks_to_itself(self):
        from ihupack import lzss
        samples = [b"", b"a", b"abcabcabcabcabcabc", b" " * 100, bytes(range(256)) * 3, os.urandom(700),
                   (b"vbf_version = 2.5;\r\nheader {\r\n    //" + b"*" * 74 + b"\r\n") * 4, b"  ab  ab" * 50]
        for sample_ in samples:
            packed = lzss.pack(sample_)
            self.assertEqual(lzss.unpack(packed), sample_, sample_[:16])
        self.assertLess(len(lzss.pack(b"*" * 500)), 80)          # repeats are found
        self.assertGreater(len(lzss.pack(os.urandom(500))), 500)  # and what has none grows by a bit a byte

    def test_the_form_bit_by_bit(self):
        from ihupack import lzss
        # 1 'a' as it is; then 0, place 2, count 9: eleven bytes from place 2 of a window that is all spaces
        # but for the 'a' at place 1.
        stream = bytes([0b10110000, 0b10000000, 0b00101001, 0b00000000])
        self.assertEqual(lzss.unpack(stream), b"a" + b" " * 11)
        # a repeat that starts at the byte just written and runs into what it is itself writing
        stream = bytes([0b10110001, 0b00000000, 0b00010011])     # 'b'; then place 1, count 3: five more
        self.assertEqual(lzss.unpack(stream), b"bbbbbb")
        self.assertEqual(lzss.unpack(b"\xff"), b"")             # a 1 with fewer than eight bits after it: the end
        with self.assertRaises(lzss.PackingError):
            lzss.unpack(lzss.pack(b"x" * 100), limit=10)

    def test_a_package_laid_out_like_a_manufacturers_is_read(self):
        import packed
        files = [("Version.txt", b"VERSION_INFO_Ver1.0\r\n\r\n[Version]\r\nDataName=TEST\r\n"), ("one.gdb", os.urandom(900)),
                 ("two.gdb", b"two " * 300)]
        raw = packed.package(files)
        report = inspect(raw)
        self.assertEqual(report.findings, [])
        self.assertEqual((report.part_type, report.data_format, report.has_descriptor), ("EXE", 0x10, True))
        self.assertEqual([(f.name, f.length, f.resolved) for f in report.files],
                         [(name, len(data), "\\HDD4\\CDDB\\LocalDB") for name, data in files])
        self.assertEqual({f.sw_type for f in report.files}, {0x46})
        text = "\n".join(str(line) for line in [report.as_dict()["data_format_identifier"]])
        self.assertEqual(text, "0x10")

    def test_damage_to_a_packed_package_is_found(self):
        import packed
        files = [("one.gdb", os.urandom(600)), ("two.gdb", b"two " * 200)]
        raw = bytearray(packed.package(files))
        container = parse_container(bytes(raw))
        # one bit of a packed block: the whole-body checksum and that block's own both say so
        hit = bytearray(raw)
        hit[container.blocks[1].data_offset + 5] ^= 0x10
        errors = inspect(bytes(hit)).errors
        self.assertTrue(any("file_checksum" in e for e in errors), errors)
        self.assertTrue(any("block 1" in e for e in errors), errors)
        # a stored block checksum that is wrong, with the body's checksum put right again
        hit = bytearray(raw)
        at = container.blocks[2].data_offset + container.blocks[2].length
        hit[at] ^= 0xFF
        body = bytes(hit[container.header.end:])
        hit = bytes(hit).replace(b"0x%08X" % zlib.crc32(bytes(raw[container.header.end:])), b"0x%08X" % zlib.crc32(body), 1)
        errors = inspect(hit).errors
        self.assertEqual(len(errors), 1, errors)
        self.assertIn("block 2 stores CRC-16", errors[0])
        # offsets that do not point at blocks
        report = inspect(packed.package(files, offset_error=1))
        self.assertEqual(len([w for w in report.warnings if "start of a block" in w]), 2)
        self.assertFalse(report.errors)

    def test_blocks_too_large_to_unpack_here_are_said_to_be_unchecked(self):
        import packed
        from ihupack import vbf
        files = [("one.gdb", b"x" * 4000)]
        raw = packed.package(files)
        before = vbf.UNPACK_TO_CHECK
        try:
            vbf.UNPACK_TO_CHECK = 16
            report = inspect(raw)
        finally:
            vbf.UNPACK_TO_CHECK = before
        self.assertFalse(report.errors)
        self.assertTrue(any("too large to unpack" in str(f) for f in report.findings), report.findings)


class ManifestTests(unittest.TestCase):
    def test_encoding(self):
        data = AppManifest(package_id=PACKAGE_ID, part_number="48410001AA",
                           view_process="App.exe", name="Sample").encode()
        self.assertTrue(data.startswith(codecs.BOM_UTF16_LE))
        text = data[2:].decode("utf-16-le")
        self.assertNotIn("\n", text.replace("\r\n", ""))
        self.assertIn("PackageID               = 0x48410001\r\n", text)
        sections, problems = parse_manifest(data)
        self.assertEqual(problems, [])
        self.assertEqual(sections["Common"]["ViewProcessName"], "App.exe")

    def test_utf8_manifest_is_flagged(self):
        _, problems = parse_manifest(b"[Common]\nFormatVersion = 4\n")
        self.assertTrue(any("byte-order mark" in p for p in problems))
        self.assertTrue(any("CRLF" in p for p in problems))

    def test_validation(self):
        with self.assertRaises(ManifestError):
            AppManifest(package_id=1, part_number="X", view_process="App.dll", name="n").render()
        with self.assertRaises(ManifestError):
            AppManifest(package_id=1, part_number="X", view_process="A.exe", name="n", category=9).render()

    def test_wrong_icon_size_is_reported(self):
        files = sample_files()
        files[2] = ("icon.png", png(64, 64))
        report = inspect(build(sample(files=files)))
        self.assertTrue(any("84x84" in w for w in report.warnings), report.warnings)

    def test_png_size(self):
        self.assertEqual(tuple(png_size(png(176, 176))), (176, 176))
        with self.assertRaises(ManifestError):
            png_size(b"GIF89a" + bytes(30))


class LedgerTests(unittest.TestCase):
    def test_versions_are_never_reused(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "ledger.json")
            ledger = Ledger(path)
            self.assertEqual(ledger.next_version("32218469"), "AA")
            ledger.record("32218469", "AA", "0" * 64)
            ledger.record("32218469", "AZ", "1" * 64)
            self.assertEqual(ledger.next_version("32218469"), "BA")
            with self.assertRaises(LedgerError):
                ledger.record("32218469", "AA", "2" * 64)
            ledger.save()
            self.assertEqual(Ledger(path).used("32218469"), ["AA", "AZ"])
            self.assertEqual(Ledger(path).next_version("other"), "AA")


if __name__ == "__main__":
    unittest.main()
