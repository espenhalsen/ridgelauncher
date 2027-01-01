# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""That every text of every language has room where it stands (app/lang, app/qml/Home.qml; from version 1.0).

Eight of the ten languages of version 1.0 are translated by machine and read by nobody who speaks them (decision D-131).
What a reader of a language would have seen at a glance, a text that is cut or that runs into its neighbour, has to be
seen here instead. So every page of the program is drawn in every language in a Qt on this PC (tests/qml_harness.py):
the first page with each sentence it can say, the settings, "About Ridge", the large view while it waits, and the list
of languages. For every text that is shown:

  - nothing of it is cut off (the page gives a title two lines, a sentence four, a name one);
  - it lies inside the button, the segment or the cell it stands in, with a little air on each side;
  - a text of one line fills its room to nine tenths at the most (asked at the car's own width);
  - it lies over no other text, and over no button it is not part of;
  - it lies inside the area the car gives the program.

And all of it once more in an area that is narrower than the car's by 48 points: a text that still has room there has a
margin where it is wrapped as well.

This is done with this PC's own type, and, where this PC has copies of them, with the car's own two type files, which
are never in the repository: then it says how wide the texts are in the car. Those copies also say whether the car's
type has every letter the ten languages are written with.

    python -m unittest app.tests.test_qml_fit
"""
from __future__ import annotations

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
APP = HERE.parent
REPO = APP.parent
sys.path.insert(0, str(APP))
import build  # noqa: E402
import texts  # noqa: E402

LANGUAGES = texts.languages()
#: Where the car lets the app draw: its large tile and its largest view (test T-0011), and both 48 points narrower.
TILE = dict(shown=1, state=3, x=8, y=320, w=748, h=576)
VIEW = dict(shown=1, state=5, x=0, y=64, w=768, h=848)
NARROWER = 48
#: The reason a test gives when it leaves itself out because this PC has no copy of the car's own type (app/check.py
#: lets a check pass with tests left out for this reason, and for the one about the car's libraries, and for no other).
WITHOUT_THE_CARS_TYPE = "the copy of the car's own type file is not on this PC"
CARS_TYPE = ("VolvoSansGlobalLight.ttf", "VolvoSansGlobalMedium.ttf")   # the first is the one the car's interface names as its default

AIR = 4            # points between a text and the edge of what it stands in
FILL = 0.92        # how much of its room a text of one line may fill
FADE_MS = 330      # a page gives way to another in the design system's 200 ms


def cars_type() -> dict[str, Path]:
    """The copies of the car's type files on this PC, by name: read from a unit and kept outside the repository."""
    found: dict[str, Path] = {}
    private = REPO / "private"
    for path in private.rglob("SD2/APL/RES/*.ttf") if private.is_dir() else []:
        if path.name in CARS_TYPE:
            found.setdefault(path.name, path)
    return found


def steps(narrower: int = 0) -> list[dict]:
    """Every page in every language, one language after another, each beginning and ending on the first page."""
    tile, view = dict(TILE, w=TILE["w"] - narrower), dict(VIEW, w=VIEW["w"] - narrower)
    out = []

    def line(language, **change) -> str:
        data = dict(version="1.0.0", large=1, home=1, says=0, sdown=0, sfull=1, smap=1, sended=0, sturn=0, slang=language.id, **tile)
        data.update(change)
        return json.dumps(data)

    def step(language, name, ms=70, **more) -> None:
        touch = {key: more.pop(key) for key in ("touch", "at", "after_ms") if key in more}
        out.append({"name": f"{language.id}/{name}", "data": line(language, **more), "ms": ms, "picture": False, **touch})

    for language in LANGUAGES:
        have = language.texts
        step(language, "begin", ms=FADE_MS)
        for says in range(8):
            step(language, f"says-{says}", says=says, **({"sfull": 0, "smap": 0} if says == 3 else {}))
        step(language, "full-off", sfull=0)
        step(language, "map-off", smap=0)
        step(language, "first-phone-map-alone", says=1, sfull=0)
        step(language, "cable-map-alone", says=2, sfull=0)
        step(language, "no-more-this-drive", says=5, sdown=1)
        step(language, "connected-map-alone", says=6, sfull=0)
        step(language, "list", touch=language.code, after_ms=FADE_MS)
        step(language, "list-closed", at=[tile["x"] + tile["w"] - 40, tile["y"] + 300], after_ms=FADE_MS)
        step(language, "settings", touch=have["button.settings"], after_ms=FADE_MS)
        step(language, "ended-by-ridge", smap=0, sended=1)
        step(language, "about", touch=have["button.about"], after_ms=FADE_MS)
        step(language, "back", touch=have["button.back"], after_ms=FADE_MS)
        step(language, "done", touch=have["button.done"], after_ms=FADE_MS)
        step(language, "view-connecting", ms=FADE_MS, **view, says=6, keep=7, ksession=2, kphase=1)
        step(language, "view-waiting", **view, says=6, keep=7, ksession=4, kphase=2)
        step(language, "view-lent", **view, says=6, keep=7, ksession=4, kphase=4)
        step(language, "view-left-out", **view, says=6, keep=7, ksession=4, kphase=2, fout=2)
        step(language, "view-no-phone", **view, says=0, keep=7, ksession=1, kphase=0)
        step(language, "end", ms=FADE_MS)
    return out


def over(a: list, b: list) -> bool:
    """Do two boxes [x, y, w, h] share more than the thinnest sliver?"""
    return a[0] + a[2] - 0.5 > b[0] and b[0] + b[2] - 0.5 > a[0] and a[1] + a[3] - 0.5 > b[1] and b[1] + b[3] - 0.5 > a[1]


def wrong(name: str, shown: dict, narrower: int, cell: int) -> list[str]:
    """Everything about the texts of one step that breaks a rule of this file's head."""
    found = []
    area = dict(VIEW if "/view-" in name else TILE)
    area["w"] -= narrower
    fits = shown["fits"]
    if name.endswith("/list"):
        fits = [fit for fit in fits if fit["room"] and fit["room"][2] == cell]      # the list lies over the page: only its own texts
    for fit in fits:
        text, box, room = fit["text"], [fit["x"], fit["y"], fit["w"], fit["h"]], fit["room"]
        if fit["cut"]:
            found.append(f"{name}: \"{text}\" is cut")
        if room:
            if box[0] < room[0] + AIR or box[0] + box[2] > room[0] + room[2] - AIR or box[1] < room[1] or box[1] + box[3] > room[1] + room[3]:
                found.append(f"{name}: \"{text}\" ({box[2]:.0f} wide) does not lie inside what it stands in ({room[2]} wide)")
        if not fit["wraps"] and not narrower:          # (in the narrower area the room itself is the margin)
            given = fit["iw"] if fit["iw"] > fit["w"] + 1 else (room[2] - 2 * AIR if room else 0)
            if given and fit["w"] > FILL * given:
                found.append(f"{name}: \"{text}\" is {fit['w']:.0f} wide in a room of {given:.0f}: more than nine tenths of it")
        if box[0] < area["x"] or box[0] + box[2] > area["x"] + area["w"] or box[1] < area["y"] or box[1] + box[3] > area["y"] + area["h"]:
            found.append(f"{name}: \"{text}\" lies outside the area the car gives")
    if name.endswith("/list"):
        return found
    for index, fit in enumerate(fits):
        box = [fit["x"], fit["y"], fit["w"], fit["h"]]
        for other in fits[index + 1:]:
            if over(box, [other["x"], other["y"], other["w"], other["h"]]):
                found.append(f"{name}: \"{fit['text']}\" lies over \"{other['text']}\"")
        for thing in shown["touched_things"]:
            if fit["room"] != thing and over(box, thing) and not (fit["room"] and over(fit["room"], thing)):
                found.append(f"{name}: \"{fit['text']}\" lies over a button it is not part of")
    return found


class Fit(unittest.TestCase):
    """The pages drawn with one type. A class below says which, and where its file is."""

    TYPE: str | None = None        # the file's name; None: this PC's own type
    results: dict = {}

    @classmethod
    def type_file(cls) -> Path | None:
        return cars_type().get(cls.TYPE) if cls.TYPE else None

    def drawn(self, narrower: int) -> dict:
        """What the harness says of every step, drawn once for each width and kept for the tests of the class."""
        kept = type(self).results.setdefault(type(self).__name__, {})
        if narrower in kept:
            return kept[narrower]
        qml = build.OUT / "standin" / "main.qml"
        if not qml.exists() or not (build.OUT / "standin" / build.TEXTS_FILE).exists():
            self.fail("build first: python app/build.py standin")
        if self.TYPE and self.type_file() is None:
            self.skipTest(WITHOUT_THE_CARS_TYPE)
        with tempfile.TemporaryDirectory(prefix="ridge-qml-fit-") as folder:
            file = Path(folder) / "steps.json"
            file.write_text(json.dumps(steps(narrower)), encoding="utf-8")
            command = [sys.executable, str(HERE / "qml_harness.py"), str(qml), folder, str(file)]
            if self.TYPE:
                command.append(str(self.type_file()))
            done = subprocess.run(command, capture_output=True, text=True, encoding="utf-8", timeout=600)
        if done.returncode != 0:
            self.fail("the harness failed:\n" + done.stderr[-2000:])
        kept[narrower] = json.loads(done.stdout)
        return kept[narrower]

    def fits(self, narrower: int) -> None:
        result = self.drawn(narrower)
        self.assertEqual(result["status"], 1, result["errors"])
        said = [text for step in result["steps"].values() for _, text in step["said"]
                if not text.startswith("RIDGE:") and not text.startswith("the page's Qt says its language is ")]
        self.assertEqual(said, [], "Qt or the QML said something that was not meant for the program")
        cell = json.loads(build.tokens_js().split("var layout = ")[1].split(";")[0])["langCellW"]
        found = [problem for name, shown in result["steps"].items() for problem in wrong(name, shown, narrower, cell)]
        self.assertEqual(found, [], f"{len(found)} texts without room, drawn with {result['type']}:\n  " + "\n  ".join(found[:40]))

    def every_text_was_shown(self) -> None:
        """What is tried above is every text of the page, in every language: none was left unseen."""
        result = self.drawn(0)
        for language in LANGUAGES:
            shown = {fit["text"] for name, step in result["steps"].items() if name.startswith(language.id + "/") for fit in step["fits"]}
            for key, text in language.texts.items():
                if not key.startswith("tile."):
                    self.assertIn(text, shown, f"{language.id}: '{key}' was never drawn")
            # And each touch found what it was meant for: the pages were really turned.
            for name in ("list", "settings", "about", "back", "done"):
                self.assertIsNotNone(result["steps"][f"{language.id}/{name}"]["touched"], f"{language.id}/{name}")
            self.assertIn(language.texts["settings.applies"], {fit["text"] for fit in result["steps"][f"{language.id}/settings"]["fits"]})
            self.assertIn(language.texts["about.disclaimer"], {fit["text"] for fit in result["steps"][f"{language.id}/about"]["fits"]})
            self.assertEqual(len([fit for fit in result["steps"][f"{language.id}/list"]["fits"] if fit["room"] and fit["room"][2] ==
                                  json.loads(build.tokens_js().split("var layout = ")[1].split(";")[0])["langCellW"]]), len(LANGUAGES))


class WithThisPCsType(Fit):
    """Drawn with the type of this PC: what anyone who builds the program can try."""

    @classmethod
    def setUpClass(cls):
        probe = subprocess.run([sys.executable, "-c", "import site, sys; sys.path.append(site.getusersitepackages()); import PyQt5.QtQuick"],
                               capture_output=True)
        if probe.returncode != 0:
            raise unittest.SkipTest("the Python package PyQt5 is not there: the QML is not run, only read")

    def test_every_text_of_every_language_has_room(self):
        self.fits(0)

    def test_and_has_room_in_an_area_that_is_narrower(self):
        self.fits(NARROWER)

    def test_every_text_of_every_language_was_drawn(self):
        self.every_text_was_shown()


class WithTheCarsLightType(Fit):
    """Drawn with a copy of the type the car's interface names as its default, where this PC has one."""

    TYPE = CARS_TYPE[0]

    def test_every_text_of_every_language_has_room(self):
        self.fits(0)

    def test_and_has_room_in_an_area_that_is_narrower(self):
        self.fits(NARROWER)


class WithTheCarsMediumType(Fit):
    """Drawn with a copy of the car's other type file, the heavier and wider of the two: which of them the car's Qt takes
    for a text that is asked to be bold is not known."""

    TYPE = CARS_TYPE[1]

    def test_every_text_of_every_language_has_room(self):
        self.fits(0)


class TheLetters(unittest.TestCase):
    def test_the_cars_type_has_every_letter_the_languages_are_written_with(self):
        """Both of the car's type files, asked sign by sign: also for the tile's two lines, which the car draws itself."""
        found = cars_type()
        if len(found) < len(CARS_TYPE):
            self.skipTest(WITHOUT_THE_CARS_TYPE)
        # Each sign as the files write it, and its capital form: the label style draws capitals (the state word, the two
        # words of a switch, the terms of "About Ridge"), and six capital forms are written in no file (the reader of the
        # page, 2026-12-31, who read the type's tables: all are there).
        written = {sign for language in LANGUAGES for text in [*language.texts.values(), language.name, language.code] for sign in text}
        signs = sorted(written | {capital for sign in written for capital in sign.upper()})
        self.assertGreater(len(signs), 90)
        self.assertGreater(len(set(signs) - written), 3)
        code = ("import json, os, site, sys\n"
                "sys.path.append(site.getusersitepackages())\n"
                "os.environ.setdefault('QT_QPA_PLATFORM', 'offscreen')\n"
                "from PyQt5.QtGui import QFont, QFontDatabase, QGuiApplication, QRawFont\n"
                "app = QGuiApplication([])\n"
                "signs = json.loads(sys.argv[1])\n"
                "out = {}\n"
                "for path in sys.argv[2:]:\n"
                "    family = QFontDatabase.applicationFontFamilies(QFontDatabase.addApplicationFont(path))[0]\n"
                "    for bold in (False, True):\n"
                "        font = QFont(family)\n"
                "        font.setBold(bold)\n"
                "        raw = QRawFont.fromFont(font)\n"
                "        out[os.path.basename(path) + (' bold' if bold else '')] = [s for s in signs if not raw.supportsCharacter(ord(s))]\n"
                "print(json.dumps(out))\n")
        done = subprocess.run([sys.executable, "-c", code, json.dumps(signs), *(str(found[name]) for name in CARS_TYPE)],
                              capture_output=True, text=True, encoding="utf-8", timeout=120)
        self.assertEqual(done.returncode, 0, done.stderr[-1500:])
        missing = json.loads(done.stdout)
        self.assertEqual(len(missing), 4)
        for which, signs_missing in missing.items():
            self.assertEqual(signs_missing, [], f"{which} has no letter for these")

    def test_the_languages_are_written_with_the_letters_the_build_allows_and_no_others(self):
        """The range the build lets through (app/texts.py): the letters of Western Europe, without what cannot be seen."""
        for language in LANGUAGES:
            for key, text in language.texts.items():
                self.assertRegex(text, texts.ALLOWED, (language.id, key))
                self.assertEqual(text, text.strip(), (language.id, key))


if __name__ == "__main__":
    unittest.main()
