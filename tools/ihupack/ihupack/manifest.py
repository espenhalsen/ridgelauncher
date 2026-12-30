# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""``ManifestFile.ini``: the file the unit's app framework reads to register an app.

It is not part of the container format; it is one of the installed files.
It must be UTF-16LE with a byte-order mark and CRLF line endings.
"""

import codecs
import re
import struct
from dataclasses import dataclass, field
from typing import Dict, List, Tuple

from .winpath import format_package_id

CATEGORIES = {0: "NAVIGATION", 1: "MEDIA", 2: "TELEPHONY", 3: "OTHER"}
AUDIO_PRIORITIES = {
    0: "ENTERTAINMENT_MEDIA",
    1: "INFOTAINMENT_OTHER",
    2: "INFOTAINMENT_NAVI",
    3: "INFOTAINMENT_TEL",
}
SERVICE_PRIORITIES = {0: "High", 1: "Medium", 2: "Low"}

#: Pixel sizes the four icon slots expect.
ICON_SIZES = {
    "IconPath": (84, 84),
    "IconPathOTA": (84, 84),
    "IconPathMinimized": (80, 80),
    "AppIcon": (176, 176),
}

MANDATORY_COMMON = (
    "FormatVersion",
    "PackageID",
    "PartNumber",
    "QtVersionRequirement",
    "ApplicationCategory",
    "AudioOutputPriority",
    "ApplicationVersion",
    "UseApplicationMemory",
    "IconPath",
    "IconPathOTA",
    "IconPathMinimized",
    "ViewProcessName",
    "ApplicationName",
)

KEY_WIDTH = 24


class ManifestError(ValueError):
    pass


def _quoted(text):
    if '"' in text or "\r" in text or "\n" in text:
        raise ManifestError("manifest text values cannot contain quotes or line breaks: %r" % text)
    return '"%s"' % text


def _line(key, value):
    return "%-*s= %s" % (KEY_WIDTH, key, value)


@dataclass
class AppManifest:
    package_id: int
    part_number: str
    view_process: str
    name: str
    category: int = 3
    audio_priority: int = 1
    app_version: int = 100000
    memory_kb: int = 10240
    icon: str = "icon.png"
    icon_ota: str = "otaicon.png"
    icon_minimized: str = "miniicon.png"
    maximized_tile: bool = False
    app_icon: str = "appicon.png"
    format_version: int = 4
    #: ProjectApplicationName and ProjectName. The unit's own apps have the program's file name
    #: without its ending here, with no space in it, also where the name on the tile has spaces.
    #: None: the tile's name, as in the first package, where the two were the same word.
    project: str | None = None
    qt_requirement: int = 511
    names: Dict[str, str] = field(default_factory=dict)
    tts_names: Dict[str, str] = field(default_factory=dict)
    services: List[Tuple[str, int]] = field(default_factory=list)
    status: str = "Release"
    analytics: bool = False

    def check(self):
        if self.category not in CATEGORIES:
            raise ManifestError("ApplicationCategory must be one of %s" % sorted(CATEGORIES))
        if self.audio_priority not in AUDIO_PRIORITIES:
            raise ManifestError("AudioOutputPriority must be one of %s" % sorted(AUDIO_PRIORITIES))
        if self.format_version < 1:
            raise ManifestError("FormatVersion must be 1 or higher")
        if self.memory_kb <= 0:
            raise ManifestError("UseApplicationMemory must be positive")
        if len(self.services) > 4:
            raise ManifestError("at most four services can be registered")
        for _, priority in self.services:
            if priority not in SERVICE_PRIORITIES:
                raise ManifestError("service priority must be one of %s" % sorted(SERVICE_PRIORITIES))
        if self.status not in ("Release", "Debug"):
            raise ManifestError('AppStatus must be "Release" or "Debug"')
        if not self.view_process.lower().endswith(".exe"):
            raise ManifestError("ViewProcessName must name an .exe file")

    def render(self):
        self.check()
        lines = ["[Common]"]
        lines.append(_line("FormatVersion", self.format_version))
        lines.append(_line("PackageID", format_package_id(self.package_id)))
        lines.append(_line("PartNumber", _quoted(self.part_number)))
        lines.append(_line("QtVersionRequirement", self.qt_requirement))
        lines.append(_line("ApplicationCategory", self.category))
        lines.append(_line("AudioOutputPriority", self.audio_priority))
        lines.append(_line("ApplicationVersion", self.app_version))
        lines.append(_line("UseApplicationMemory", self.memory_kb))
        lines.append(_line("IconPath", _quoted(self.icon)))
        lines.append(_line("IconPathOTA", _quoted(self.icon_ota)))
        if self.maximized_tile:
            lines.append(_line("EnableMaximizedTile", 1))
        lines.append(_line("IconPathMinimized", _quoted(self.icon_minimized)))
        for number, (exe, priority) in enumerate(self.services, start=1):
            lines.append(_line("ServiceProcessName%d" % number, _quoted(exe)))
            lines.append(_line("ServicePriorityLevel%d" % number, priority))
        lines.append(_line("ViewProcessName", _quoted(self.view_process)))
        lines.append(_line("ApplicationName", _quoted(self.name)))
        for language in sorted(self.names):
            lines.append("")
            lines.append("[ApplicationName%s]" % language)
            lines.append(_line("ApplicationName", _quoted(self.names[language])))
        for language in sorted(self.tts_names):
            lines.append("")
            lines.append("[TTSName%s]" % language)
            lines.append(_line("ApplicationNameTTS", _quoted(self.tts_names[language])))
        lines.append("")
        lines.append("[Framework]")
        lines.append(_line("AppStatus", _quoted(self.status)))
        if self.maximized_tile:
            lines.append(_line("AppIcon", _quoted(self.app_icon)))
        lines.append(_line("EnableAnalytics", "true" if self.analytics else "false"))
        lines.append(_line("ProjectApplicationName", _quoted(self.project or self.name)))
        lines.append(_line("ProjectName", _quoted(self.project or self.name)))
        return "\r\n".join(lines) + "\r\n"

    def encode(self):
        return codecs.BOM_UTF16_LE + self.render().encode("utf-16-le")

    def icon_files(self):
        """Map of icon slot to file name, for the slots this manifest uses."""
        slots = {
            "IconPath": self.icon,
            "IconPathOTA": self.icon_ota,
            "IconPathMinimized": self.icon_minimized,
        }
        if self.maximized_tile:
            slots["AppIcon"] = self.app_icon
        return slots


_SECTION = re.compile(r"^\[(?P<name>[^\]]+)\]$")
_ASSIGN = re.compile(r"^(?P<key>[A-Za-z0-9_]+)\s*=\s*(?P<value>.*)$")


def parse_manifest(data):
    """Decode a manifest and return ``(sections, problems)``.

    ``sections`` maps section name to a dict of key to text value with quotes
    removed. ``problems`` lists departures from the encoding the unit expects.
    """
    problems = []
    if not data.startswith(codecs.BOM_UTF16_LE):
        problems.append("missing the UTF-16LE byte-order mark")
        try:
            text = data.decode("utf-8")
        except UnicodeDecodeError:
            raise ManifestError("manifest is neither UTF-16LE with a byte-order mark nor UTF-8")
    else:
        try:
            text = data[2:].decode("utf-16-le")
        except UnicodeDecodeError as exc:
            raise ManifestError("manifest is not valid UTF-16LE: %s" % exc)
    if "\n" in text.replace("\r\n", ""):
        problems.append("line endings are not all CRLF")
    sections: Dict[str, Dict[str, str]] = {}
    current = None
    for raw_line in text.splitlines():
        line = raw_line.strip()
        if not line or line.startswith(";"):
            continue
        match = _SECTION.match(line)
        if match:
            current = sections.setdefault(match.group("name"), {})
            continue
        match = _ASSIGN.match(line)
        if not match or current is None:
            problems.append("line not understood: %r" % raw_line)
            continue
        value = match.group("value").strip()
        if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
            value = value[1:-1]
        current[match.group("key")] = value
    common = sections.get("Common", {})
    for key in MANDATORY_COMMON:
        if key not in common:
            problems.append("mandatory key missing from [Common]: %s" % key)
    return sections, problems


def png_size(data):
    """Return ``(width, height)`` of a PNG image, read from its header."""
    if len(data) < 24 or data[:8] != b"\x89PNG\r\n\x1a\n" or data[12:16] != b"IHDR":
        raise ManifestError("not a PNG image")
    return struct.unpack(">II", data[16:24])
