# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Building and inspecting USB app packages."""

import hashlib
from dataclasses import dataclass, field
from typing import List, Optional, Tuple

from . import descriptor as desc
from .checksums import crc32
from .manifest import ICON_SIZES, ManifestError, parse_manifest, png_size
from .vbf import (
    FRAME_HEAD,
    FRAME_OVERHEAD,
    Finding,
    Hex,
    Ident,
    VbfError,
    check_container,
    frame,
    parse_container,
    render_header,
)
from .winpath import PathError, check_destination, check_file_name, resolve
from .lzss import PackingError, unpack
from .vbf import FORMAT_PACKED

DEFAULT_PART_NUMBER = "32218469"
DEFAULT_ECU_ADDRESS = 0x1201
MANIFEST_NAME = "ManifestFile.ini"


class PackageError(ValueError):
    pass


@dataclass
class PackageSpec:
    """Everything that decides the bytes of a package."""

    files: List[Tuple[str, bytes]]
    destination: str
    version: str
    part_number: str = DEFAULT_PART_NUMBER
    ecu_address: int = DEFAULT_ECU_ADDRESS
    package_id: Optional[int] = None
    allow_any_destination: bool = False

    def check(self):
        if not self.files:
            raise PackageError("a package needs at least one file")
        seen = set()
        for name, data in self.files:
            check_file_name(name)
            if name.lower() in seen:
                raise PackageError("file name used twice: %s" % name)
            seen.add(name.lower())
            if len(data) > 0xFFFFFFFF:
                raise PackageError("file is too large for the format: %s" % name)
        for label, text in (("version", self.version), ("part number", self.part_number)):
            if not text or not text.isascii() or not text.isalnum():
                raise PackageError("%s must be letters and digits only, got %r" % (label, text))
        if not 0 < self.ecu_address <= 0xFFFF:
            raise PackageError("ECU address must be a non-zero 16-bit value")
        return check_destination(self.destination, self.package_id, self.allow_any_destination)


def _header_fields(spec, checksum):
    return [
        ("sw_part_number", spec.part_number),
        ("sw_version", spec.version),
        ("sw_part_type", Ident("DATA")),
        ("data_format_identifier", Hex(0, 2)),
        ("ecu_address", Hex(spec.ecu_address, 4)),
        ("file_checksum", Hex(checksum, 8)),
    ]


def build(spec):
    """Return the bytes of the package described by ``spec``.

    The result is re-read and checked before it is returned, so a package that
    fails its own checks is never produced.
    """
    spec.check()
    outer_length = len(render_header(_header_fields(spec, 0)))

    def block0(offsets):
        entries = [
            (name, len(data), crc32(data), offset)
            for (name, data), offset in zip(spec.files, offsets)
        ]
        text = desc.descriptor_text(entries, spec.destination)
        return desc.block0_bytes(_header_fields(spec, 0), text)

    sizing = block0([0] * len(spec.files))
    offset = outer_length + FRAME_OVERHEAD + len(sizing) + FRAME_HEAD
    offsets = []
    for _, data in spec.files:
        offsets.append(offset)
        offset += len(data) + FRAME_OVERHEAD
    first = block0(offsets)
    if len(first) != len(sizing):
        raise PackageError("internal error: descriptor length changed when offsets were filled in")

    body = frame(first) + b"".join(frame(data) for _, data in spec.files)
    raw = render_header(_header_fields(spec, crc32(body))).encode("ascii") + body

    report = inspect(raw)
    if report.errors:
        raise PackageError("built package fails its own checks: %s" % "; ".join(report.errors))
    got = {entry.name: entry for entry in report.files}
    for name, data in spec.files:
        entry = got.get(name)
        if entry is None or bytes(raw[entry.offset:entry.offset + entry.length]) != data:
            raise PackageError("built package does not carry %s unchanged" % name)
    return raw


@dataclass
class FileReport:
    name: str
    length: int
    offset: int
    crc32_declared: int
    crc32_actual: Optional[int]
    destination: str
    resolved: str
    sw_type: int
    block_name: str
    sha256: Optional[str] = None

    @property
    def target(self):
        return self.resolved.rstrip("\\") + "\\" + self.name


@dataclass
class Report:
    size: int
    sha256: str
    vbf_version: str
    part_number: Optional[str]
    version: Optional[str]
    part_type: Optional[str]
    ecu_address: Optional[int]
    file_checksum: Optional[int]
    block_count: int
    data_format: Optional[int] = None
    has_descriptor: bool = False
    banner: Optional[str] = None
    summary: Tuple[Tuple[str, str], ...] = ()
    files: List[FileReport] = field(default_factory=list)
    findings: List[Finding] = field(default_factory=list)
    manifest: Optional[dict] = None

    @property
    def errors(self):
        return [f.text for f in self.findings if f.level == "error"]

    @property
    def warnings(self):
        return [f.text for f in self.findings if f.level == "warning"]

    def as_dict(self):
        return {
            "size": self.size,
            "sha256": self.sha256,
            "vbf_version": self.vbf_version,
            "sw_part_number": self.part_number,
            "sw_version": self.version,
            "sw_part_type": self.part_type,
            "ecu_address": None if self.ecu_address is None else "0x%04X" % self.ecu_address,
            "file_checksum": None if self.file_checksum is None else "0x%08X" % self.file_checksum,
            "data_format_identifier": None if self.data_format is None else "0x%02X" % self.data_format,
            "blocks": self.block_count,
            "has_install_descriptor": self.has_descriptor,
            "banner": self.banner,
            "summary": dict(self.summary),
            "files": [
                {
                    "name": f.name,
                    "bytes": f.length,
                    "offset": f.offset,
                    "crc32": "0x%08X" % f.crc32_declared,
                    "sha256": f.sha256,
                    "sw_type": "0x%02X" % f.sw_type,
                    "block_name": f.block_name,
                    "destination": f.destination,
                    "resolved_directory": f.resolved,
                    "written_as": f.target,
                }
                for f in self.files
            ],
            "manifest": self.manifest,
            "findings": [{"level": f.level, "text": f.text} for f in self.findings],
        }


def inspect(raw, check_blocks=True, hash_files=True):
    """Parse a container and report what it holds and what it would install.

    Works on any VBF file. Files without an install descriptor are reported at
    container level only.
    """
    container = parse_container(raw)
    header = container.header
    part_type = header.get("sw_part_type")
    report = Report(
        size=len(raw),
        sha256=hashlib.sha256(raw).hexdigest(),
        vbf_version=header.version,
        part_number=header.get_text("sw_part_number"),
        version=header.get_text("sw_version"),
        part_type=None if part_type is None else str(part_type),
        ecu_address=header.get_int("ecu_address"),
        file_checksum=header.get_int("file_checksum"),
        block_count=len(container.blocks),
        data_format=header.get_int("data_format_identifier"),
    )
    packed = report.data_format == FORMAT_PACKED
    report.findings.extend(check_container(container, check_blocks=check_blocks))
    if not container.blocks:
        report.findings.append(Finding("error", "the file has a header but no blocks"))
        return report

    block0 = bytes(container.data(0))
    try:
        if packed:
            block0 = unpack(block0, limit=4 << 20)
        inner_header, descriptor = desc.parse_block0(block0)
    except (VbfError, PackingError) as exc:
        report.findings.append(Finding("info", "block 0 is not an install descriptor (%s)" % exc))
        return report
    # In a packed package the descriptor counts offsets as if block 0 lay there unpacked and the
    # other blocks packed, as they are (read by us out of a manufacturer's own package).
    shift = len(block0) - container.blocks[0].length

    report.has_descriptor = True
    report.banner = descriptor.banner
    report.summary = descriptor.summary
    _compare_headers(header, inner_header, report)
    _check_summary(descriptor, report)

    data_blocks = {block.data_offset + shift: block for block in container.blocks[1:]}
    view = memoryview(raw)
    for module in descriptor.modules:
        resolved = resolve(module.path) if module.path else None
        if module.path:
            try:
                check_destination(module.path, allow_anywhere=True)
            except PathError as exc:
                report.findings.append(Finding("error", str(exc)))
        if module.file_count != len(module.files):
            report.findings.append(
                Finding("warning", "module %s declares %d files but lists %d"
                        % (module.block_name, module.file_count, len(module.files)))
            )
        for record in module.files:
            end = record.offset + record.length
            actual = None
            digest = None
            if packed:
                # The file's bytes are packed: its length is the unpacked one, and its checksum
                # cannot be had without unpacking it. Only its place is checked.
                if data_blocks.get(record.offset) is None:
                    report.findings.append(
                        Finding("warning", "%s: offset does not sit at the start of a block" % record.name)
                    )
            elif end > len(raw):
                report.findings.append(
                    Finding("error", "%s: offset and length point past the end of the file" % record.name)
                )
            else:
                payload = view[record.offset:end]
                if len(module.files) == 1:
                    actual = crc32(payload)
                    if actual != module.crc32:
                        report.findings.append(
                            Finding("error", "%s: descriptor CRC-32 0x%08X but data gives 0x%08X"
                                    % (record.name, module.crc32, actual))
                        )
                    if record.length != module.length:
                        report.findings.append(
                            Finding("error", "%s: file length and module length differ" % record.name)
                        )
                if hash_files:
                    digest = hashlib.sha256(payload).hexdigest()
                block = data_blocks.get(record.offset)
                if block is None:
                    report.findings.append(
                        Finding("warning", "%s: offset does not sit at the start of a block" % record.name)
                    )
                elif block.length != record.length:
                    report.findings.append(
                        Finding("warning", "%s: length differs from its block" % record.name)
                    )
            report.files.append(
                FileReport(
                    name=record.name,
                    length=record.length,
                    offset=record.offset,
                    crc32_declared=module.crc32,
                    crc32_actual=actual,
                    destination=module.path,
                    resolved=resolved.text if resolved else "(fixed by the unit)",
                    sw_type=module.sw_type,
                    block_name=module.block_name,
                    sha256=digest,
                )
            )
    if not packed:
        _check_app_payload(report, view)
    return report


def _compare_headers(outer, inner, report):
    for name in ("sw_part_number", "sw_version", "sw_part_type", "ecu_address"):
        a, b = outer.get(name), inner.get(name)
        if str(a) != str(b):
            report.findings.append(
                Finding("warning", "block 0 repeats %s as %s, the outer header says %s" % (name, b, a))
            )


def _check_summary(descriptor, report):
    # The count is read as the unit reads it, in hexadecimal (descriptor.py says how that is known). Read in decimal,
    # as this check did until 2027-01-01, a count of ten written as "10" agreed with ten modules, and the package of
    # version 1.0.0 was found to have no problems; the unit took it for sixteen.
    count = descriptor.summary_value("M")
    if count is not None:
        try:
            declared = int(count, 16)
        except ValueError:
            declared = None
        if declared is None:
            report.findings.append(Finding("error", "the module count M=%s is no hexadecimal number" % count))
        elif declared != len(descriptor.modules):
            report.findings.append(
                Finding("error", "summary says %d modules (M=%s, read in hexadecimal as the unit reads it), descriptor lists %d"
                        % (declared, count, len(descriptor.modules)))
            )
    total = descriptor.summary_value("Z")
    if total is not None:
        try:
            declared = int(total, 16)
        except ValueError:
            declared = None
        actual = sum(module.length for module in descriptor.modules)
        if declared is not None and declared != actual:
            report.findings.append(
                Finding("error", "summary total is %d bytes, modules add up to %d" % (declared, actual))
            )


def _check_app_payload(report, view):
    """Look at the files as an app: manifest encoding, icons, the program it names."""
    names = {f.name.lower(): f for f in report.files}
    entry = names.get(MANIFEST_NAME.lower())
    if entry is None or entry.offset + entry.length > len(view):
        return
    try:
        sections, problems = parse_manifest(bytes(view[entry.offset:entry.offset + entry.length]))
    except ManifestError as exc:
        report.findings.append(Finding("error", "%s: %s" % (MANIFEST_NAME, exc)))
        return
    report.manifest = sections
    for problem in problems:
        report.findings.append(Finding("warning", "%s: %s" % (MANIFEST_NAME, problem)))
    common = sections.get("Common", {})
    package_id = common.get("PackageID")
    if package_id:
        for f in report.files:
            parts = resolve(f.destination).parts if f.destination else ()
            if len(parts) >= 3 and parts[2].lower() != package_id.lower():
                report.findings.append(
                    Finding("warning", "%s is written under %s but the manifest says PackageID %s"
                            % (f.name, parts[2], package_id))
                )
                break
    program = common.get("ViewProcessName")
    if program and program.lower() not in names:
        report.findings.append(
            Finding("warning", "manifest names %s as the program, but the package does not carry it" % program)
        )
    slots = {key: common.get(key) for key in ("IconPath", "IconPathOTA", "IconPathMinimized")}
    slots["AppIcon"] = sections.get("Framework", {}).get("AppIcon")
    for slot, file_name in slots.items():
        if not file_name:
            continue
        icon = names.get(file_name.lower())
        if icon is None:
            if slot != "AppIcon" or common.get("EnableMaximizedTile") == "1":
                report.findings.append(
                    Finding("warning", "manifest names %s for %s, but the package does not carry it"
                            % (file_name, slot))
                )
            continue
        try:
            size = png_size(bytes(view[icon.offset:icon.offset + min(icon.length, 32)]))
        except ManifestError:
            report.findings.append(Finding("warning", "%s is not a PNG image" % file_name))
            continue
        if tuple(size) != ICON_SIZES[slot]:
            report.findings.append(
                Finding("warning", "%s is %dx%d, the %s slot expects %dx%d"
                        % ((file_name,) + tuple(size) + (slot,) + ICON_SIZES[slot]))
            )


def describe(report):
    """Human-readable text for a report."""
    lines = [
        "size            %d bytes" % report.size,
        "sha256          %s" % report.sha256,
        "vbf_version     %s" % report.vbf_version,
        "sw_part_number  %s" % report.part_number,
        "sw_version      %s" % report.version,
        "sw_part_type    %s" % report.part_type,
        "ecu_address     %s" % ("-" if report.ecu_address is None else "0x%04X" % report.ecu_address),
        "file_checksum   %s" % ("-" if report.file_checksum is None else "0x%08X" % report.file_checksum),
        "data format     %s" % ("-" if report.data_format is None else "0x%02X%s" % (
            report.data_format, " (blocks are packed)" if report.data_format == FORMAT_PACKED else "")),
        "blocks          %d" % report.block_count,
    ]
    if report.has_descriptor:
        lines.append("descriptor      banner %r, %s"
                     % (report.banner, ", ".join("%s=%s" % kv for kv in report.summary)))
        lines.append("")
        lines.append("What the unit would write:")
        shared = {}
        for f in report.files:
            shared[(f.block_name, f.crc32_declared)] = shared.get((f.block_name, f.crc32_declared), 0) + 1
        for f in report.files:
            kind = desc.SW_TYPES.get(f.sw_type, ("unknown", "unknown"))
            lines.append("  %s" % f.target)
            if shared[(f.block_name, f.crc32_declared)] > 1:
                # several files under one record: the record's CRC-32 is for all of them together
                lines.append("      %d bytes, one of %d files of part %s (CRC-32 0x%08X for the part), type 0x%02X (%s, %s)"
                             % (f.length, shared[(f.block_name, f.crc32_declared)], f.block_name, f.crc32_declared,
                                f.sw_type, kind[0], kind[1]))
            else:
                lines.append("      %d bytes, CRC-32 0x%08X, type 0x%02X (%s, %s)"
                             % (f.length, f.crc32_declared, f.sw_type, kind[0], kind[1]))
        lines.append("")
        lines.append("Side effect on the unit, according to the published description:")
        lines.append("  the recorded version of part %s becomes %s, and the package is"
                     % (report.part_number, report.version))
        lines.append("  skipped if that version is already the recorded one.")
    if report.findings:
        lines.append("")
        lines.extend(str(f) for f in report.findings)
    else:
        lines.append("")
        lines.append("no problems found")
    return "\n".join(lines)
