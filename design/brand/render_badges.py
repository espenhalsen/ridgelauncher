"""Draw the small labels that stand at the top of the repository's front page.

    python design/brand/render_badges.py FOLDER

Each label is a picture of its own, drawn here from two words and the design system's slate colours, so that the front
page asks no other service for anything. The words are in LABELS below: change them there and draw again.
"""
import sys
from pathlib import Path

LABELS = [
    ("badge-status.svg", "status", "working prototype"),
    ("badge-car.svg", "runs in", "Volvo V90, 2020"),
    ("badge-unit.svg", "head unit", "Sensus Connect"),
    ("badge-licence.svg", "licence", "GPL-3.0-or-later"),
]
HIGH = 22


def label(name, value):
    left = round(len(name) * 6.4 + 18)
    right = round(len(value) * 6.6 + 18)
    wide = left + right
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{wide}" height="{HIGH}" viewBox="0 0 {wide} {HIGH}" role="img" aria-label="{name}: {value}">\n'
        f'<title>{name}: {value}</title>\n'
        f'<clipPath id="r"><rect width="{wide}" height="{HIGH}" rx="4"/></clipPath>\n'
        f'<g clip-path="url(#r)"><rect width="{left}" height="{HIGH}" fill="#475569"/><rect x="{left}" width="{right}" height="{HIGH}" fill="#0f172a"/></g>\n'
        f'<rect x="0.5" y="0.5" width="{wide - 1}" height="{HIGH - 1}" rx="3.5" fill="none" stroke="#64748b"/>\n'
        f'<g fill="#f8fafc" font-family="Segoe UI, Helvetica, Arial, sans-serif" font-size="11" text-anchor="middle">\n'
        f'<text x="{left / 2}" y="15">{name}</text><text x="{left + right / 2}" y="15" font-weight="600">{value}</text></g>\n'
        f'</svg>\n'
    )


def main(argv):
    if len(argv) != 1:
        print(__doc__)
        return 2
    folder = Path(argv[0])
    folder.mkdir(parents=True, exist_ok=True)
    for file, name, value in LABELS:
        (folder / file).write_text(label(name, value), encoding="utf-8", newline="\n")
        print(f"{folder / file}: {name}: {value}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
