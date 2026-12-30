# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Copying a package to a USB stick and proving that it arrived whole.

A hash taken straight after a copy can be answered from the operating
system's write cache while the stick is still incomplete, and a half-written
package can be rejected by the unit or half-installed. The copy here forces
the data out and reads it back; the second check, after the stick has been
ejected and inserted again, is the one that counts.
"""

import hashlib
import os
import sys
from pathlib import Path

DRIVE_REMOVABLE = 2
_CHUNK = 1 << 20


class StickError(ValueError):
    pass


def drive_type(path):
    """Windows drive type of the volume holding ``path``, or ``None`` elsewhere."""
    if sys.platform != "win32":
        return None
    import ctypes

    root = os.path.splitdrive(os.path.abspath(str(path)))[0] + "\\"
    return ctypes.windll.kernel32.GetDriveTypeW(ctypes.c_wchar_p(root))


def sha256_file(path):
    digest = hashlib.sha256()
    with open(path, "rb", buffering=0) as handle:
        while True:
            chunk = handle.read(_CHUNK)
            if not chunk:
                break
            digest.update(chunk)
    return digest.hexdigest()


def copy_verified(data, target, require_removable=True):
    """Write ``data`` to ``target``, force it to the device and read it back.

    Returns the SHA-256 of what was read back.
    """
    target = Path(target)
    if require_removable:
        kind = drive_type(target.parent)
        if kind is not None and kind != DRIVE_REMOVABLE:
            raise StickError("%s is not on a removable drive" % target)
    expected = hashlib.sha256(data).hexdigest()
    with open(target, "wb") as handle:
        handle.write(data)
        handle.flush()
        os.fsync(handle.fileno())
    actual = sha256_file(target)
    if actual != expected:
        raise StickError("read-back differs from what was written: %s" % target)
    return actual


def check_copy(path, expected_sha256):
    actual = sha256_file(path)
    if actual.lower() != expected_sha256.lower():
        raise StickError("%s has SHA-256 %s, expected %s" % (path, actual, expected_sha256))
    return actual
