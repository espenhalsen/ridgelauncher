# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""ihupack: build, inspect and verify USB app packages for the Sensus head unit.

The package format is the unsigned DATA/CDDB VBF container that the head
unit's own software-download routine accepts from a USB stick. The format
facts come from the public description cited in docs/tools/usb-package-format.md;
the code here is written independently.

Nothing in this package talks to a car. It only reads and writes files.
"""

__version__ = "0.1.0"
