# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Destination paths as the head unit resolves them.

The installer is described as joining the destination and the file name as
plain text and letting the file system resolve ``..``. This module performs
that resolution ahead of time, so that a package states exactly where its
files will land and can be refused if that is anywhere unexpected.
"""

import re
from dataclasses import dataclass
from typing import Tuple

APP_VOLUME = "HDD3"
APP_ROOT = ("HDD3", "Qt")
APP_LEAF = "app"

# The published method writes the destination with this prefix in front. It
# resolves to nothing; it is kept so that packages match what is known to work.
COMPAT_PREFIX = "HDD4\\z\\..\\..\\"


class PathError(ValueError):
    """A destination or file name is not acceptable."""


@dataclass(frozen=True)
class Resolved:
    parts: Tuple[str, ...]
    escaped: bool

    @property
    def text(self):
        return "\\" + "\\".join(self.parts)

    @property
    def volume(self):
        return self.parts[0] if self.parts else ""


def resolve(path):
    """Resolve ``.`` and ``..`` the way a rooted Windows path does.

    ``escaped`` is true when a ``..`` tried to climb above the root.
    """
    parts = []
    escaped = False
    for part in path.replace("/", "\\").split("\\"):
        if part in ("", "."):
            continue
        if part == "..":
            if parts:
                parts.pop()
            else:
                escaped = True
            continue
        parts.append(part)
    return Resolved(tuple(parts), escaped)


def format_package_id(package_id):
    if not 0 <= package_id <= 0xFFFFFFFF:
        raise PathError("package id must fit in 32 bits")
    return "0x%08X" % package_id


def parse_package_id(text):
    if not re.fullmatch(r"0[xX][0-9A-Fa-f]{1,8}", text):
        raise PathError("package id must look like 0x1234ABCD, got %r" % text)
    return int(text, 16)


def app_directory(package_id):
    """Resolved directory an app with this id lives in."""
    return "\\" + "\\".join(APP_ROOT + (format_package_id(package_id), APP_LEAF))


def destination_for(package_id):
    """Destination string for an app, in the form the published method uses."""
    return COMPAT_PREFIX + "\\".join(APP_ROOT + (format_package_id(package_id), APP_LEAF)) + "\\"


_FORBIDDEN_IN_FIELD = re.compile(r'[,"\x00-\x1F\x7F]')


def check_destination(destination, package_id=None, allow_anywhere=False):
    """Validate a destination string and return how it resolves.

    By default the resolved path must be exactly the app directory of
    ``package_id``, or of whichever id the path itself names when no id is
    given. ``allow_anywhere`` lifts that restriction for research on a bench
    unit; the syntax checks stay.
    """
    if not destination:
        raise PathError("destination is empty")
    try:
        destination.encode("ascii")
    except UnicodeEncodeError:
        raise PathError("destination must be ASCII")
    if _FORBIDDEN_IN_FIELD.search(destination):
        raise PathError("destination contains a comma, a quote or a control character")
    if not destination.endswith("\\"):
        raise PathError("destination must end with a backslash; the file name is appended as text")
    resolved = resolve(destination)
    if resolved.escaped:
        raise PathError("destination climbs above the root: %s" % destination)
    if not resolved.parts:
        raise PathError("destination resolves to the root")
    if allow_anywhere:
        return resolved
    parts = resolved.parts
    shape_ok = (
        len(parts) == 4
        and tuple(p.upper() for p in parts[:2]) == tuple(p.upper() for p in APP_ROOT)
        and parts[3].lower() == APP_LEAF
        and re.fullmatch(r"0x[0-9A-Fa-f]{8}", parts[2]) is not None
    )
    if not shape_ok:
        raise PathError(
            "destination resolves to %s, which is not an app directory (\\HDD3\\Qt\\0xXXXXXXXX\\app)"
            % resolved.text
        )
    if package_id is not None and int(parts[2], 16) != package_id:
        raise PathError(
            "destination resolves to the directory of %s, not of package %s"
            % (parts[2], format_package_id(package_id))
        )
    return resolved


def check_file_name(name):
    if not name:
        raise PathError("file name is empty")
    try:
        name.encode("ascii")
    except UnicodeEncodeError:
        raise PathError("file name must be ASCII: %r" % name)
    if len(name) > 64:
        raise PathError("file name is longer than 64 characters: %r" % name)
    if _FORBIDDEN_IN_FIELD.search(name) or re.search(r'[\\/:*?<>|=]', name):
        raise PathError("file name contains a character that is not allowed: %r" % name)
    if name in (".", "..") or name.endswith((" ", ".")):
        raise PathError("file name is not usable on the target file system: %r" % name)
    return name
