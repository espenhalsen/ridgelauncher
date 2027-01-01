# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""A record of which version strings have been used for which part number.

The unit skips a package whose version equals the one it has recorded, and
accepts any other. A version that has been installed must therefore never be
reused by accident. The ledger hands out fresh two-letter codes and remembers
every build.
"""

import json
import string
from pathlib import Path

_LETTERS = string.ascii_uppercase


class LedgerError(ValueError):
    pass


def _code(number):
    return _LETTERS[number // 26] + _LETTERS[number % 26]


def _number(code):
    if len(code) != 2 or code[0] not in _LETTERS or code[1] not in _LETTERS:
        return None
    return _LETTERS.index(code[0]) * 26 + _LETTERS.index(code[1])


class Ledger:
    def __init__(self, path):
        self.path = Path(path)
        self.data = {"parts": {}}
        if self.path.exists():
            self.data = json.loads(self.path.read_text(encoding="utf-8"))
            self.data.setdefault("parts", {})

    def builds(self, part_number):
        return self.data["parts"].setdefault(part_number, [])

    def used(self, part_number):
        return [entry["version"] for entry in self.builds(part_number)]

    def next_version(self, part_number):
        """The two-letter code after the highest one used so far."""
        numbers = [n for n in (_number(v) for v in self.used(part_number)) if n is not None]
        candidate = max(numbers) + 1 if numbers else 0
        if candidate >= 26 * 26:
            raise LedgerError("all two-letter versions are used for part %s" % part_number)
        return _code(candidate)

    def record(self, part_number, version, sha256, note=""):
        if version in self.used(part_number):
            raise LedgerError("version %s is already recorded for part %s" % (version, part_number))
        self.builds(part_number).append({"version": version, "sha256": sha256, "note": note})

    def save(self):
        self.path.parent.mkdir(parents=True, exist_ok=True)
        self.path.write_text(json.dumps(self.data, indent=2, sort_keys=True) + "\n", encoding="utf-8", newline="\n")
