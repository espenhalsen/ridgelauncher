# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The page of a program that runs with no stick in the car (app/qml/Home.qml; from version 0.10).

Read, as the picture's main file is (tests/test_qml.py): that it keeps to what the car's Qt knows, that every colour, size and
distance is the design system's, that what moves in it is a fade and nothing else, that it says to the program only the
words the program knows, and (from version 1.0) that no text is written in it: every text is asked for by its key from the
language files. And run in a Qt on this PC, when the Python package PyQt5 is there (tests/qml_harness.py): every
sentence the page can say, the three pages, the two switches, the large view before the phone's picture lies over it, and
the chooser of language: its button, its list, and what a choice does. (That every text of every language has room where it
stands is tests/test_qml_fit.py.)

The design is docs/plans/2026-12-31-version-0.10-design.md, section 5, docs/plans/2026-12-31-version-1.0-design.md, and
design/prototype-0.10 (docs/design/README.md).

    python -m unittest app.tests.test_qml_home
"""
from __future__ import annotations

import json
import re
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

SOURCE = (APP / "qml" / "Home.qml").read_text(encoding="utf-8")
LANGUAGES = texts.languages()                                   # in the order of the chooser's list: English first
BY_ID = {language.id: language for language in LANGUAGES}
PLACE = {language.id: index for index, language in enumerate(LANGUAGES)}
MAIN = (APP / "qml" / "main.qml").read_text(encoding="utf-8")
FACE = (APP / "src" / "face.c").read_text(encoding="utf-8")


def code_only(text: str) -> str:
    """The file without its comments and without what stands between double quotes."""
    text = re.sub(r"//[^\n]*", "", text)
    return re.sub(r'"(?:[^"\\]|\\.)*"', '""', text)


class TheFileItself(unittest.TestCase):
    def test_it_imports_only_what_the_cars_qt_has(self):
        self.assertEqual(re.findall(r"^import\s+(.+)$", SOURCE, re.M), ["QtQuick 2.0", '"Tokens.js" as T', '"Texts.js" as L'])

    def test_its_javascript_is_as_old_as_the_cars_qt(self):
        code = code_only(SOURCE)
        for later, what in ((r"=>", "an arrow function"), (r"\blet\s", "let"), (r"\bconst\s", "const"), (r"`", "a template text"),
                            (r"\bclass\s", "a class"), (r"\.\.\.", "a spread"), (r"\bfor\s*\([^)]*\bof\b", "for-of"),
                            (r"\?\.", "optional chaining"), (r"\?\?", "the ?? operator"), (r"\basync\b|\bawait\b", "async"),
                            # What a text or a list could not do in the car's Qt (the reader of the page, 2026-12-31: none was in
                            # the files, and the Qt of the tests knows them all, so a later line with one would pass here and
                            # fail in the car):
                            (r"\.(includes|startsWith|endsWith|find|findIndex|padStart|padEnd|repeat|fill|flat|flatMap)\(", "a newer method of a text or a list"),
                            (r"\bObject\.(assign|values|entries|fromEntries)\b|\bArray\.(from|of)\b", "a newer function of Object or Array"),
                            (r"\*\*", "the ** operator"), (r"\bfunction\s*\w*\s*\([^)]*=", "a default value of a parameter"),
                            (r"\{\s*\[", "a computed name in an object"), (r"\bnew\s+(Map|Set|Promise|Symbol)\b|\bSymbol\(", "Map, Set, Promise or Symbol"),
                            # (Two names or more with nothing behind them, between braces. One short name alone, "{ a }", reads
                            # as a block and is not looked for: the ninth reader of 2026-12-31, doubt 6.)
                            (r"\{\s*[A-Za-z_]\w*\s*(,\s*[A-Za-z_]\w*\s*)+\}", "short names in an object")):
            self.assertIsNone(re.search(later, code), f"Home.qml uses {what}, which the car's Qt does not know")
        for newer in ("Qt.labs", "QtQuick.Controls", "QtQuick.Layouts", "QtGraphicalEffects", "Connections {", "Binding {", "grabToImage"):
            self.assertNotIn(newer, code)

    def test_what_moves_in_it_is_a_fade_and_nothing_else(self):
        """The design system's rule on motion from version 0.10: everything that changes fades; nothing slides, grows, turns
        or loops, and nothing runs without a touch or a change in the car."""
        code = code_only(SOURCE)
        behaviours = re.findall(r"Behavior on (\w+) \{ (\w+) \{ ([^}]*)\}", code)
        self.assertTrue(behaviours)
        for what, kind, how in behaviours:
            self.assertIn((what, kind), {("opacity", "NumberAnimation"), ("color", "ColorAnimation")})
            self.assertRegex(how, r"duration: T\.duration\.(screen|press)\b")          # the design system's two times for a touch
        self.assertEqual(code.count("Behavior on"), len(behaviours))                    # none written another way
        self.assertEqual(code.count("Animation"), len(behaviours))                      # and no animation outside a behaviour
        for never in ("Transition", "Animator", "ParticleSystem", "SpringAnimation", "SequentialAnimation", "ParallelAnimation", "PauseAnimation",
                      "rotation", "scale", "loops", "running:", "Timer {", "Behavior on x", "Behavior on y", "Behavior on width",
                      "Behavior on height"):
            self.assertNotIn(never, code)
        self.assertEqual(set(re.findall(r"easing\.type: (\S+)", code)), {"Easing.OutQuad"})   # the design system's curve, as Qt names it

    def test_every_colour_size_and_distance_comes_from_the_design_system(self):
        code = code_only(SOURCE)
        self.assertIsNone(re.search(r"#[0-9a-fA-F]{3,8}\b", SOURCE.split("import QtQuick")[1]), "a colour written into the file")
        for line in code.splitlines():
            found = re.search(r"\b(color|border\.color|font\.pixelSize|font\.letterSpacing|spacing|lineHeight)\s*:\s*(.+)$", line)
            if found:
                self.assertRegex(found.group(2), r"home\.th\.|home\.labelColour\(\)|T\.|\"\"", line.strip())
        # The numbers that are written out: nought, one (a one-pixel step in from a border, and an opacity), two (rows, lines).
        loose = sorted(set(re.findall(r":\s*(\d+)\s*$", code, re.M)))
        self.assertLessEqual(set(loose), {"0", "1", "2", "4"})

    def test_no_corner_is_rounded_and_nothing_casts_a_shadow(self):
        code = code_only(SOURCE)
        for never in ("radius", "Shadow", "Gradient", "Blur", "gradient"):
            self.assertNotIn(never, code)

    def test_the_tokens_it_asks_for_are_the_design_systems(self):
        made = build.tokens_js()
        night = json.loads(re.search(r"var night = (\{.*?\});", made, re.S).group(1))
        for group, name in re.findall(r"\bT\.(\w+)\.(\w+)", SOURCE):
            if group in ("night", "day"):
                continue
            have = json.loads(re.search(r"var %s = (\{.*?\n\});" % group, made, re.S).group(1))
            self.assertIn(name, have, f"Home.qml asks for T.{group}.{name}, which the design system does not have")
        for name in set(re.findall(r"\bth\.(\w+)", SOURCE)):
            self.assertIn(name, night, f"Home.qml asks for the colour {name}")

    def test_every_touchable_thing_is_as_high_as_a_touch_needs(self):
        """The design system's touch-min, 72 points: every button and both segments of a switch."""
        code = code_only(SOURCE)
        # As written: five buttons in the tile's three pages, the two segments of a switch (written once, drawn for each
        # switch), the button that closes the large view, and the whole view for a press that is the phone's. From version
        # 1.0 three more: the button with the flag, a cell of the list (written once, drawn for each language), and the
        # ground beside the list, a touch on which closes it.
        self.assertEqual(code.count("MouseArea {"), 12)
        self.assertGreaterEqual(code.count("T.layout.touchMin"), 11)                    # each button's height, the switch's, a cell's
        self.assertNotRegex(code, r"height: \d+\s*$")                                   # no height written out as a number

    def test_it_says_to_the_program_only_the_words_the_program_knows(self):
        said = set(re.findall(r'"RIDGE:(\w*)"', SOURCE))
        self.assertEqual(said, {"again", "large", "close", "press", "", "lang"})         # "": a switch, the word and its number put together
        self.assertEqual(SOURCE.count('console.log("RIDGE:lang" + id)'), 1)              # "lang" and the two letters of a language
        self.assertEqual(SOURCE.count('console.log("RIDGE:" + modelData.word + "off")'), 1)
        self.assertEqual(SOURCE.count('console.log("RIDGE:" + modelData.word + "on")'), 1)
        # The program cuts a word of the picture's at the first sign that is no small letter (src/face.c): a word with a
        # number in it would reach it without the number. (Found by the tests of the start without a stick: "map0" came as "map".)
        for word in said | {"fullon", "fulloff", "mapon", "mapoff"} | {"lang" + language.id for language in LANGUAGES}:
            self.assertRegex(word, r"^[a-z]*$")
        self.assertEqual(set(re.findall(r'word: "(\w+)"', SOURCE)), {"full", "map"})
        for word in ("full", "map", "again", "large", "close", "press", "lang"):
            self.assertIn(f'starts(word, "{word}")', FACE, f"the program does not know the word {word}")
        # No language's word may be taken for another word of the page's: the program asks for "large" before it asks for "lang".
        for language in LANGUAGES:
            for other in ("large", "close", "press", "full", "map", "again", "drawn", "tick", "ready"):
                self.assertFalse(("lang" + language.id).startswith(other))

    def test_no_text_is_written_in_the_file(self):
        """From version 1.0: every text a driver reads comes from the language files (app/lang), by its key."""
        code = SOURCE.split('import "Texts.js" as L')[1]
        code = re.sub(r"//[^\n]*", "", code)
        source = BY_ID[texts.SOURCE].texts
        asked = set(re.findall(r'\btr\("([^"]+)"\)', code)) | set(re.findall(r'(?:name|about|term): "([^"]+)"', code))
        for key in asked:
            self.assertIn(key, source, f"Home.qml asks for the text '{key}', which {texts.SOURCE}.txt has not got")
        # And nothing that the files have for the page is left unasked: a text nobody shows would be translated for nothing.
        for key in source:
            if not key.startswith("tile."):
                self.assertIn(key, asked, f"no place in Home.qml shows '{key}'")
        # What stands between double quotes besides the keys: the words to the program, the names of pages and switches,
        # the two pictures, a colour that is none, the three things about the program that are the same in every language,
        # and the one line for the log about what the page's Qt takes the language to be (no driver reads it).
        allowed = asked | {"main", "settings", "about", "full", "map", "on", "off", "en", "", "transparent", "RIDGE:", "RIDGE:lang", "RIDGE:again",
                           "not asked", "not to be asked", "the page's Qt says its language is ",
                           "RIDGE:large", "RIDGE:close", "RIDGE:press", "flags.png", "appicon.png", "Ridgelauncher", "Halsen Utvikling",
                           "GPL-3.0"}
        for written in set(re.findall(r'"((?:[^"\\]|\\.)*)"', code)):
            self.assertIn(written, allowed, f"Home.qml has the text \"{written}\" written into it")
        # Every text item is given its text by a key, by the program's line, or by the language's own name and code.
        for given in re.findall(r"\btext: (.+)$", code, re.M):
            self.assertRegex(given, r"^(home\.(tr|label|title|sentence|doing|waitTitle|waitSentence)\(|home\.language\(\)\.code$|modelData\.name$|"
                                    r"row\.endedByRidge \? home\.tr\(|modelData\.value === \"\" \? home\.d\.version : modelData\.value$)", given)

    def test_the_main_file_shows_it_only_for_a_program_without_a_stick(self):
        self.assertIn("visible: root.d.home === 1", MAIN)
        self.assertIn("visible: root.d.home !== 1 && root.d.shown === 1", MAIN)        # and nothing of the picture for a stick's work then
        # The line is handed on under a name of its own, and the page's "d" is never without one (test T-0023: the car's Qt
        # read the page's handler before the main file's line was there, and said so once at every start).
        self.assertIn("line: root.d", MAIN)
        self.assertIn("property var d: line ? line : blank()", SOURCE)
        self.assertIn('slang: "en"', MAIN)                                               # a program that says no language gets the first
        self.assertIn('\\"slang\\":', FACE)
        for name in ("home", "says", "sfull", "smap", "sended", "hwork"):
            self.assertRegex(MAIN, rf"\b{name}: \d", f"the main file hands the page no {name} when the program says none")
            self.assertIn(f'\\"{name}\\":', FACE)

    def test_the_sentences_are_the_ones_the_program_numbers(self):
        """One number says which sentence stands (src/face.c, SAYS_...): the page has a title for each, and no other."""
        names = re.search(r"enum \{ (SAYS_[^}]+) \};", FACE).group(1).replace(" ", "").split(",")
        self.assertEqual(names, ["SAYS_CONNECT", "SAYS_MAP_NEXT", "SAYS_CABLE", "SAYS_OFF", "SAYS_PAUSED", "SAYS_UNKNOWN_CAR", "SAYS_CONNECTED",
                                 "SAYS_STICK"])
        title = SOURCE.split("function title()")[1].split("function sentence()")[0]
        self.assertEqual(sorted(int(n) for n in re.findall(r"d\.says === (\d)", title)), [2, 3, 4, 5, 6, 7])   # 0 and 1 share the last line


TILE = dict(shown=1, state=3, x=8, y=320, w=748, h=576)
VIEW = dict(shown=1, state=5, x=0, y=64, w=768, h=848)


def line(**change) -> str:
    """A line as the program hands it. The language is Norwegian where nothing else is said: most of what is tried below
    is what the page does, and it was written when the page had one language."""
    data = dict(version="1.0.0", large=1, home=1, says=0, sdown=0, sfull=1, smap=1, sended=0, sturn=0, slang="nb", **TILE)
    data.update(change)
    for name in [name for name, value in data.items() if value is None]:
        del data[name]                                              # a name the program does not say at all
    return json.dumps(data, ensure_ascii=False)


#: label, title, sentence, and the page's second button, for each number the program can say (with both switches on).
SENTENCES = {
    0: ("Ikke tilkoblet", "Koble til telefonen", "CarPlay åpnes i full høyde, og kartet kommer bak rattet.", None),
    1: ("Ikke tilkoblet", "Koble til telefonen", "CarPlay åpnes i full høyde. Kartet bak rattet kommer fra andre gang du kobler til.", None),
    2: ("Venter", "Ta kabelen ut og inn", "Telefonen ble koblet til før Ridge var klar. Sett den inn igjen, så åpnes CarPlay i full høyde.", None),
    3: ("Av", "Ridge er slått av", "Slå på fullskjerm eller kart bak rattet i innstillingene.", None),
    4: ("Stoppet", "Ridge er satt på pause", "Noe gikk galt to ganger på rad. Ridge endrer ingenting før du starter den igjen.",
        "Start igjen"),
    5: ("Av", "Ridge kjenner ikke bilen", "Programvaren i bilen er en annen enn den Ridge er laget for. Ingenting er endret.", None),
    6: ("Tilkoblet", "CarPlay er klar", "Trykk for å åpne CarPlay i full høyde.", "Åpne CarPlay"),
    7: ("Venter", "Minnepinnen står i", "Ridge starter igjen når minnepinnen er tatt ut.", None),
}

STEPS = [{"name": f"says-{n}", "data": line(says=n, **({"sfull": 0, "smap": 0} if n == 3 else {})), "ms": 450} for n in SENTENCES]
STEPS += [
    {"name": "full-off", "data": line(sfull=0), "ms": 300},
    {"name": "map-off", "data": line(smap=0), "ms": 300},
    {"name": "again", "data": line(says=4), "ms": 300, "touch": "Start igjen"},
    {"name": "open", "data": line(says=6), "ms": 300, "touch": "Åpne CarPlay"},
    {"name": "not-offered", "data": line(says=6, large=0), "ms": 300},
    {"name": "cable-map-alone", "data": line(says=2, sfull=0), "ms": 300},
    {"name": "next-map-alone", "data": line(says=1, sfull=0), "ms": 300},
    {"name": "down", "data": line(says=5, sdown=1), "ms": 300},
    {"name": "to-settings", "data": line(), "ms": 300, "touch": "Innstillinger"},
    {"name": "settings", "data": line(), "ms": 500},
    {"name": "switch-off", "data": line(), "ms": 200, "touch": "Av"},
    {"name": "switched", "data": line(sfull=0), "ms": 400},
    {"name": "switch-on", "data": line(sfull=0), "ms": 200, "touch": "På"},
    {"name": "not-written", "data": line(sfull=0, sturn=1), "ms": 400},
    {"name": "switch-on-again", "data": line(sfull=0, sturn=1), "ms": 200, "touch": "På"},
    {"name": "never-heard", "data": line(sfull=0, sturn=1), "ms": 1400},
    {"name": "ended-by-ridge", "data": line(smap=0, sended=1), "ms": 300},
    {"name": "to-about", "data": line(), "ms": 300, "touch": "Om Ridge"},
    {"name": "about", "data": line(), "ms": 500},
    {"name": "back", "data": line(), "ms": 200, "touch": "Tilbake"},
    {"name": "settings-again", "data": line(), "ms": 500, "touch": "Ferdig"},
    {"name": "first-again", "data": line(), "ms": 500},
    {"name": "to-settings-2", "data": line(), "ms": 300, "touch": "Innstillinger"},
    {"name": "a-phone-comes", "data": line(**VIEW, says=6, keep=7, ksession=2, kphase=1), "ms": 500},
    {"name": "waiting", "data": line(**VIEW, says=6, keep=7, ksession=4, kphase=2), "ms": 300},
    {"name": "lent", "data": line(**VIEW, says=6, keep=7, ksession=4, kphase=4), "ms": 300},
    {"name": "left-out", "data": line(**VIEW, says=6, keep=7, ksession=4, kphase=2, fout=2), "ms": 300},
    {"name": "no-phone", "data": line(**VIEW, says=0, keep=7, ksession=1, kphase=0), "ms": 300},
    {"name": "close", "data": line(**VIEW, says=6, keep=7, ksession=4, kphase=2), "ms": 300, "touch": "Lukk"},
    {"name": "pressed", "data": line(**VIEW, says=6, keep=7, ksession=4, kphase=3, fshow=1), "ms": 300, "touch": "Lukk"},
    {"name": "back-in-the-tile", "data": line(says=6), "ms": 500},
    # ---- the chooser of language (from version 1.0) ----
    # (Each of the two comes after a page that speaks Norwegian: a page that could not find its texts keeps the ones it
    # had, and after an English page that would look like English. The rule trial of 2026-12-31 showed it: with the fall
    # to the first language taken out, the test of these two steps passed while they stood one after the other.)
    {"name": "an-unknown-language", "data": line(slang="xx"), "ms": 300},
    {"name": "norwegian-between", "data": line(), "ms": 200},
    {"name": "no-language-said", "data": line(slang=None), "ms": 300},
    {"name": "norwegian", "data": line(), "ms": 300},
    {"name": "list-open", "data": line(), "ms": 200, "touch": "NO", "after_ms": 450},
    {"name": "beside-the-list", "data": line(), "ms": 100, "at": [TILE["x"] + 640, TILE["y"] + 300], "after_ms": 450},
    {"name": "list-open-again", "data": line(), "ms": 100, "touch": "NO", "after_ms": 450},
    {"name": "the-same-language", "data": line(), "ms": 100, "touch": "Norsk", "after_ms": 450},
    {"name": "list-open-third", "data": line(), "ms": 100, "touch": "NO", "after_ms": 450},
    # (Read 320 ms after the touch and with no picture taken: the list has faded by then, and the page holds a choice that
    # the program has not answered for two beats, which can be as little as half a second.)
    {"name": "german-chosen", "data": line(), "ms": 100, "touch": "Deutsch", "after_ms": 320, "picture": False},   # the program still says Norwegian
    {"name": "german-heard", "data": line(slang="de"), "ms": 300},
    {"name": "list-open-german", "data": line(slang="de"), "ms": 100, "touch": "DE", "after_ms": 450},
    {"name": "finnish-chosen", "data": line(slang="de"), "ms": 100, "touch": "Suomi", "after_ms": 300},
    {"name": "finnish-never-heard", "data": line(slang="de"), "ms": 1500},
    {"name": "list-open-fourth", "data": line(slang="de"), "ms": 100, "touch": "DE", "after_ms": 450},
    {"name": "a-phone-comes-over-the-list", "data": line(**VIEW, slang="de", says=6, keep=7, ksession=2, kphase=1), "ms": 500},
    {"name": "back-with-the-list-closed", "data": line(slang="de", says=6), "ms": 500},
    {"name": "list-open-fifth", "data": line(slang="de"), "ms": 100, "touch": "DE", "after_ms": 450},
    {"name": "to-settings-over-the-list", "data": line(slang="de"), "ms": 100, "at": [TILE["x"] + 640, TILE["y"] + 500], "after_ms": 450},
    {"name": "hidden", "data": line(shown=0), "ms": 300},
]
#: The first page in every language, as the files have it.
STEPS[-1:-1] = [{"name": f"first-page-{language.id}", "data": line(slang=language.id), "ms": 150} for language in LANGUAGES]


class WithSixLanguages(unittest.TestCase):
    """The measures of the list hold for any number of languages up to ten, and the ten of this version show one case of
    them only: with ten, two columns of five stand whether the room is counted under the car's band or up to the top of
    the tile. With six they differ: a list that counted its room to the top would be one column of six, over the band the
    car writes in. (The rule trial of 2026-12-31: with the band left out of the room, no test of the ten languages
    failed.) The page is drawn here with the texts and the flags of the first six languages and nothing else changed."""

    def test_six_languages_stand_in_two_columns_of_three_under_the_cars_band(self):
        source = build.OUT / "standin"
        if not (source / "main.qml").exists() or not (source / "Home.qml").exists():
            self.skipTest("build first: python app/build.py standin")
        probe = subprocess.run([sys.executable, "-c", "import site, sys; sys.path.append(site.getusersitepackages()); import PyQt5.QtQuick"],
                               capture_output=True)
        if probe.returncode != 0:
            self.skipTest("the Python package PyQt5 is not there: the QML is not run, only read")
        six = LANGUAGES[:6]
        self.assertEqual(six[0].id, "en")
        with tempfile.TemporaryDirectory(prefix="ridge-qml-six-") as folder:
            page = Path(folder) / "page"
            page.mkdir()
            for name in sorted(p.name for p in source.iterdir() if p.suffix in (".qml", ".js", ".png")):
                (page / name).write_bytes((source / name).read_bytes())
            (page / build.TEXTS_FILE).write_text(texts.texts_js(six), encoding="ascii", newline="\n")
            (page / build.FLAGS_PICTURE).write_bytes(texts.flags_png(six))
            steps = Path(folder) / "steps.json"
            steps.write_text(json.dumps([{"name": "closed", "data": line(slang="en"), "ms": 300},
                                         {"name": "open", "data": line(slang="en"), "ms": 200, "touch": "EN", "after_ms": 450}]), encoding="utf-8")
            done = subprocess.run([sys.executable, str(HERE / "qml_harness.py"), str(page / "main.qml"), folder, str(steps)],
                                  capture_output=True, text=True, encoding="utf-8", timeout=120)
            self.assertEqual(done.returncode, 0, done.stderr[-2000:])
            result = json.loads(done.stdout)
        self.assertEqual((result["status"], result["errors"]), (1, []))
        tokens = json.loads(re.search(r"var layout = (\{.*?\n\});", build.tokens_js(), re.S).group(1))
        space = json.loads(re.search(r"var space = (\{.*?\n\});", build.tokens_js(), re.S).group(1))
        self.assertEqual([thing for thing in result["steps"]["closed"]["touched_things"] if thing[2] == tokens["langCellW"]], [])
        shown = result["steps"]["open"]["texts"]
        for language in six:
            self.assertEqual(shown.count(language.name), 1, language.name)
        for language in LANGUAGES[6:]:
            self.assertNotIn(language.name, shown)
        cells = [thing for thing in result["steps"]["open"]["touched_things"] if thing[2] == tokens["langCellW"]]
        self.assertEqual(len(cells), 6)
        self.assertEqual((len({thing[1] for thing in cells}), len({thing[0] for thing in cells})), (3, 2))   # two columns of three
        top = min(thing[1] for thing in cells)
        self.assertGreaterEqual(top, TILE["y"] + tokens["carTileBandH"] + space["s2"])   # under the band the car writes in
        button_top = TILE["y"] + TILE["h"] - space["s6"] - tokens["touchMin"]
        self.assertLess(max(thing[1] + thing[3] for thing in cells), button_top)         # and above the button


class InAQt(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        qml = build.OUT / "standin" / "main.qml"
        if not qml.exists() or not (build.OUT / "standin" / "Home.qml").exists():
            raise unittest.SkipTest("build first: python app/build.py standin")
        probe = subprocess.run([sys.executable, "-c", "import site, sys; sys.path.append(site.getusersitepackages()); import PyQt5.QtQuick"],
                               capture_output=True)
        if probe.returncode != 0:
            raise unittest.SkipTest("the Python package PyQt5 is not there: the QML is not run, only read")
        cls.folder = tempfile.TemporaryDirectory(prefix="ridge-qml-home-")
        steps = Path(cls.folder.name) / "steps.json"
        steps.write_text(json.dumps(STEPS), encoding="utf-8")
        done = subprocess.run([sys.executable, str(HERE / "qml_harness.py"), str(qml), cls.folder.name, str(steps)],
                              capture_output=True, text=True, encoding="utf-8", timeout=180)
        if done.returncode != 0:
            raise AssertionError("the harness failed:\n" + done.stderr[-2000:])
        cls.result = json.loads(done.stdout)

    @classmethod
    def tearDownClass(cls):
        if getattr(cls, "folder", None):
            cls.folder.cleanup()

    def texts(self, name: str) -> list[str]:
        return self.result["steps"][name]["texts"]

    def said(self, name: str) -> list[str]:
        return [text for _, text in self.result["steps"][name]["said"] if text != "RIDGE:tick"]

    def test_it_loads_without_a_word_of_complaint(self):
        self.assertEqual(self.result["status"], 1, self.result["errors"])
        self.assertEqual(self.result["errors"], [])
        said = self.result["said_at_start"] + [s for step in self.result["steps"].values() for s in step["said"]]
        other = [text for kind, text in said if not text.startswith("RIDGE:")]
        # One line is for the log and not for the program: what the page's Qt says its language is, said once when the page
        # is made (for a later version that might follow the car's own language).
        self.assertEqual(len(other), 1, other)
        self.assertRegex(other[0], r"^the page's Qt says its language is \w+")
        self.assertEqual(SOURCE.count("console.log(\"the page's Qt says its language is \" + said)"), 1)

    def test_every_number_shows_its_own_word_title_and_sentence_and_nothing_of_the_runs(self):
        for number, (label, title, sentence, button) in SENTENCES.items():
            texts = self.texts(f"says-{number}")
            self.assertEqual(texts[:3], [label, title, sentence], number)
            self.assertEqual(texts[3:], ["Innstillinger"] + ([button] if button else []) + ["NO"], number)   # the last: the language's code, in the rail
        everything = " ".join(text for step in self.result["steps"].values() for text in step["texts"])
        for word in ("Filer", "Skrevet", "Feil", "minnepinnen.", "trinn", "dekodet"):         # the words of the runs are not on this page
            self.assertNotIn(word, everything)

    def test_a_switch_that_is_off_changes_the_sentence(self):
        self.assertEqual(self.texts("full-off")[2], "Kartet kommer bak rattet. Fullskjerm er slått av.")
        self.assertEqual(self.texts("map-off")[2], "CarPlay åpnes i full høyde. Kart bak rattet er slått av.")

    def test_the_two_buttons_of_the_first_page_say_their_words(self):
        self.assertIn("RIDGE:again", self.said("again"))
        self.assertIn("RIDGE:large", self.said("open"))
        self.assertNotIn("Åpne CarPlay", self.texts("not-offered"))                          # only while the program offers the large view

    def test_the_settings_page_has_two_switches_and_says_each_turn_at_once(self):
        texts = self.texts("settings")
        for word in ("Fullskjerm", "CarPlay i full høyde.", "Kart bak rattet", "Telefonens kart i førerdisplayet.",
                     "Gjelder fra neste gang telefonen kobles til.", "Om Ridge", "Ferdig"):
            self.assertIn(word, texts)
        self.assertEqual((texts.count("Av"), texts.count("På")), (2, 2))
        self.assertNotIn("Koble til telefonen", texts)                                       # the first page has given way
        self.assertEqual(self.said("switch-off"), ["RIDGE:fulloff"])                         # the first "Av" is the full height's
        self.assertIn("Slått av av Ridge. Slå på for å prøve igjen.", self.texts("ended-by-ridge"))   # whatever the reason was (the second reader, D3)

    def test_the_segment_that_holds_is_the_filled_one(self):
        """The design system's switch: of its two segments the one that holds is filled with the ink, and its word is dark."""
        night = json.loads(re.search(r"var night = (\{.*?\});", build.tokens_js(), re.S).group(1))
        filled = "#ff" + night["inverse"].lstrip("#")
        for name, wanted in (("settings", 2), ("switched", 2)):                              # two switches, one filled segment each ("Ferdig" is the third filled thing)
            fills = [box for box in self.result["steps"][name]["filled"] if box[4].lower() == filled and box[2] < 200 and box[3] < 80]
            self.assertEqual(len(fills), wanted, name)
        on = [box for box in self.result["steps"]["settings"]["filled"] if box[4].lower() == filled and box[2] < 200 and box[3] < 80]
        off = [box for box in self.result["steps"]["switched"]["filled"] if box[4].lower() == filled and box[2] < 200 and box[3] < 80]
        self.assertLess(min(box[0] for box in off), min(box[0] for box in on))               # the full height's filled segment moved to the left: "Av"

    def test_with_only_the_map_switched_on_the_sentences_speak_of_the_map(self):
        """The second reader of 2026-12-31, finding D2: a phone that is there and was not told of the second screen is asked to
        be plugged in again, in words about the map; and before the first phone the map is promised from the second one."""
        self.assertEqual(self.texts("cable-map-alone")[1:3], ["Ta kabelen ut og inn", "Sett telefonen inn igjen, så kommer kartet bak rattet."])
        self.assertEqual(self.texts("next-map-alone")[2], "Kartet bak rattet kommer fra andre gang du kobler til. Fullskjerm er slått av.")

    def test_a_program_that_does_no_more_in_this_drive_says_so_and_not_that_nothing_was_changed(self):
        self.assertEqual(self.texts("down")[:3], ["Av", "Ridge venter til neste tur",
                                                  "Noe i bilen var ikke slik Ridge kjenner det. Ridge gjør ikke mer på denne turen."])

    def test_a_switch_is_held_as_the_driver_set_it_only_until_the_program_has_heard_the_turn(self):
        """The second reader of 2026-12-31, finding C1: a setting that could not be written must not leave the page showing what
        does not hold. The program counts the turns it has heard; from then on the page shows what the program says."""
        night = json.loads(re.search(r"var night = (\{.*?\});", build.tokens_js(), re.S).group(1))
        filled = "#ff" + night["inverse"].lstrip("#")

        def full_height(name: str) -> int:
            fills = [box for box in self.result["steps"][name]["filled"] if box[4].lower() == filled and box[2] < 200 and box[3] < 80]
            return min(box[0] for box in fills)                                              # where the full height's filled segment stands
        self.assertEqual(self.said("switch-on"), ["RIDGE:fullon"])
        self.assertGreater(full_height("switch-on"), full_height("switched"))                # "På", as the driver set it, though the program says off
        self.assertEqual(full_height("not-written"), full_height("switched"))                # the turn was heard, and the program still says off: "Av"
        # A turn whose word the program never heard at all (the third reader of 2026-12-31, finding 6): held for two beats of the
        # picture's own, a second at the most, and then the page shows what the program says.
        self.assertEqual(self.said("switch-on-again"), ["RIDGE:fullon"])
        self.assertGreater(full_height("switch-on-again"), full_height("switched"))
        self.assertEqual(full_height("never-heard"), full_height("switched"))

    def test_the_third_page_says_what_the_program_is(self):
        texts = self.texts("about")
        for word in ("Navn", "Ridgelauncher", "Utvikler", "Halsen Utvikling", "Versjon", "1.0.0", "Lisens", "GPL-3.0", "Tilbake",
                     "Ridge er ikke laget av bilprodusenten eller telefonprodusenten, og er ikke tilknyttet dem."):
            self.assertIn(word, texts)
        self.assertNotIn("Fullskjerm", texts)
        self.assertIn("Fullskjerm", self.texts("settings-again"))                            # "Tilbake" leads to the settings
        self.assertEqual(self.texts("first-again")[1], "Koble til telefonen")                # and "Ferdig" to the first page

    def test_a_phone_that_comes_takes_the_driver_to_the_large_view_and_back_to_the_first_page(self):
        texts = self.texts("a-phone-comes")
        self.assertEqual(texts, ["Kobler til telefonen", "CarPlay åpnes her om et øyeblikk.", "Lukk"])
        self.assertEqual(self.texts("waiting")[0], "Venter på bildet fra telefonen")
        self.assertEqual(self.texts("lent")[:2], ["Bilen har lånt skjermen", "CarPlay kommer tilbake når bilen er ferdig."])
        self.assertEqual(self.texts("left-out")[0], "Telefonbildet kan ikke vises")
        self.assertEqual(self.texts("no-phone")[:2], ["Koble til telefonen", "CarPlay åpnes her når telefonen er koblet til."])
        self.assertEqual(self.texts("back-in-the-tile")[1], "CarPlay er klar")               # the first page, though the settings were open when the phone came

    def test_in_the_large_view_a_press_is_the_phones_when_the_phone_draws_and_the_buttons_when_it_does_not(self):
        self.assertEqual(self.said("close"), ["RIDGE:close"])
        self.assertEqual(self.said("pressed"), ["RIDGE:press"])

    def test_nothing_is_drawn_when_the_car_says_the_app_is_not_shown(self):
        self.assertEqual(self.texts("hidden"), [])

    def test_in_the_large_tile_the_band_and_the_rail_are_kept(self):
        tokens = json.loads(re.search(r"var layout = (\{.*?\n\});", build.tokens_js(), re.S).group(1))
        rail, band = tokens["carTileRailW"], tokens["carTileBandH"]
        for name in ("says-0", "says-4", "settings", "about"):
            for x, y, w, h, kind, what, *_ in self.result["steps"][name]["boxes"]:
                if kind == "picture":
                    self.assertLess(x + w, TILE["x"] + rail + 1, (name, what))               # the mark and the flag stand in the rail
                elif what == "NO":
                    self.assertLess(x + w, TILE["x"] + rail + 1, (name, what))               # and so does the language's code, beside its flag
                    self.assertGreaterEqual(y, TILE["y"] + band, (name, what))
                else:
                    self.assertGreaterEqual(x, TILE["x"] + rail, (name, what))               # every other word right of the rail
                    self.assertGreaterEqual(y, TILE["y"] + band, (name, what))               # and below the car's own band

    # ---- the chooser of language (from version 1.0; docs/plans/2026-12-31-version-1.0-design.md) ----

    def flags(self, name: str) -> list[list]:
        return [box for box in self.result["steps"][name]["boxes"] if box[4] == "picture" and box[5] == build.FLAGS_PICTURE]

    def list_box(self, name: str) -> list | None:
        """The list of languages as it is drawn: the one rectangle as wide as its columns."""
        tokens = json.loads(re.search(r"var layout = (\{.*?\n\});", build.tokens_js(), re.S).group(1))
        found = [box for box in self.result["steps"][name]["filled"] if box[2] > tokens["langCellW"] and box[3] > 2 * tokens["touchMin"]
                 and box[2] < TILE["w"] and box[0] < TILE["x"] + tokens["carTileRailW"]]
        return found[0] if found else None

    def test_a_program_that_says_no_language_is_given_the_first_which_is_english(self):
        self.assertEqual(LANGUAGES[0].id, "en")
        english = BY_ID["en"].texts
        for name in ("no-language-said", "an-unknown-language"):
            self.assertEqual(self.texts(name), [english["state.not_connected"], english["title.connect"], english["text.connect_both"],
                                                english["button.settings"], "EN"], name)
            self.assertEqual(self.said(name), [], name)                                  # and Qt has nothing to say about either
        self.assertEqual(self.texts("norwegian-between")[1], "Koble til telefonen")      # Norwegian stood between the two
        self.assertEqual(self.texts("no-language-said")[1], "Connect your phone")       # written out once, so that the files are not the only witness
        self.assertEqual(self.texts("norwegian")[1], "Koble til telefonen")

    def test_the_button_shows_the_flag_and_the_code_of_the_language_that_holds_at_the_foot_of_the_rail(self):
        tokens = json.loads(re.search(r"var layout = (\{.*?\n\});", build.tokens_js(), re.S).group(1))
        space = json.loads(re.search(r"var space = (\{.*?\n\});", build.tokens_js(), re.S).group(1))
        for name, language in (("norwegian", "nb"), ("no-language-said", "en"), ("german-heard", "de")):
            flags = self.flags(name)
            self.assertEqual(len(flags), 1, name)
            x, y, w, h, _, _, part_x, part_y = flags[0]
            self.assertEqual((w, h), (tokens["flagW"], tokens["flagH"]), name)           # never larger than the design system's flag
            self.assertEqual((part_x, part_y), (PLACE[language] * tokens["flagW"], 0), name)   # the language's own place in the row of flags
            self.assertEqual(self.texts(name)[-1], BY_ID[language].code, name)
            # The button: as high as a touch needs, in the rail, a space in from its edges and from the tile's foot.
            buttons = [box for box in self.result["steps"][name]["touched_things"] if box[0] < TILE["x"] + tokens["carTileRailW"] - box[2]]
            self.assertEqual(buttons, [[TILE["x"] + space["s6"], TILE["y"] + TILE["h"] - space["s6"] - tokens["touchMin"],
                                        tokens["carTileRailW"] - 2 * space["s6"], tokens["touchMin"]]], name)
            self.assertTrue(buttons[0][0] <= x and x + w <= buttons[0][0] + buttons[0][2], name)
        # It stands on a line with the buttons of the first page.
        page = [box for box in self.result["steps"]["norwegian"]["touched_things"] if box[0] >= TILE["x"] + tokens["carTileRailW"]]
        self.assertEqual({box[1] for box in page}, {TILE["y"] + TILE["h"] - space["s6"] - tokens["touchMin"]})

    def test_a_touch_opens_the_list_upward_with_every_language_under_the_cars_band(self):
        tokens = json.loads(re.search(r"var layout = (\{.*?\n\});", build.tokens_js(), re.S).group(1))
        space = json.loads(re.search(r"var space = (\{.*?\n\});", build.tokens_js(), re.S).group(1))
        self.assertIsNone(self.list_box("norwegian"))
        self.assertEqual(self.said("list-open"), [])                                     # opening it tells the program nothing
        box = self.list_box("list-open")
        self.assertIsNotNone(box)
        x, y, w, h = box[:4]
        button_top = TILE["y"] + TILE["h"] - space["s6"] - tokens["touchMin"]
        self.assertEqual(y + h, button_top - space["s2"])                                # it ends a small space above the button
        self.assertGreaterEqual(y, TILE["y"] + tokens["carTileBandH"] + space["s2"])     # and begins under the band the car writes in
        self.assertEqual(x, TILE["x"] + space["s6"])
        self.assertLessEqual(x + w, TILE["x"] + TILE["w"] - space["s6"])
        # Every language once, by its own name, each with its own flag, down the first column and then the next.
        texts_shown = self.texts("list-open")
        for language in LANGUAGES:
            self.assertEqual(texts_shown.count(language.name), 1, language.name)
        cells = [thing for thing in self.result["steps"]["list-open"]["touched_things"] if thing[2] == tokens["langCellW"]]
        self.assertEqual(len(cells), len(LANGUAGES))
        self.assertEqual({thing[3] for thing in cells}, {tokens["touchMin"]})            # each as high as a touch needs
        self.assertEqual(len({(thing[0], thing[1]) for thing in cells}), len(LANGUAGES))  # and none over another
        for thing in cells:
            self.assertTrue(x <= thing[0] and thing[0] + thing[2] <= x + w and y <= thing[1] and thing[1] + thing[3] <= y + h)
        down = len({thing[1] for thing in cells})
        self.assertEqual((down, len({thing[0] for thing in cells})), (5, 2))             # ten languages: two columns of five
        flags = [flag for flag in self.flags("list-open") if flag[1] < button_top]
        self.assertEqual(len(flags), len(LANGUAGES))
        by_place = {flag[6] // tokens["flagW"]: flag for flag in flags}
        self.assertEqual(sorted(by_place), list(range(len(LANGUAGES))))
        for place, flag in by_place.items():
            self.assertEqual((flag[2], flag[3]), (tokens["flagW"], tokens["flagH"]))
            column, row = divmod(place, down)
            self.assertEqual((flag[0] - x) // tokens["langCellW"], column, LANGUAGES[place].name)
            self.assertEqual((flag[1] - y) // tokens["touchMin"], row, LANGUAGES[place].name)
        # The language that holds is shown turned: its cell filled with the ink, as everything chosen is.
        night = json.loads(re.search(r"var night = (\{.*?\});", build.tokens_js(), re.S).group(1))
        filled = [f for f in self.result["steps"]["list-open"]["filled"] if f[2] == tokens["langCellW"] and f[3] == tokens["touchMin"]
                  and f[4].lower() == "#ff" + night["inverse"].lstrip("#")]
        self.assertEqual(len(filled), 1)
        column, row = divmod(PLACE["nb"], down)
        self.assertEqual(((filled[0][0] - x) // tokens["langCellW"], (filled[0][1] - y) // tokens["touchMin"]), (column, row))

    def test_a_touch_beside_the_list_closes_it_and_is_nothing_elses(self):
        self.assertIsNone(self.list_box("beside-the-list"))
        self.assertEqual(self.said("beside-the-list"), [])
        self.assertEqual(self.texts("beside-the-list")[1], "Koble til telefonen")        # the first page, as it was
        # Also where a button of the page lies under the touch: the list is closed, and the page is not left.
        self.assertIsNotNone(self.list_box("list-open-fifth"))
        self.assertIsNone(self.list_box("to-settings-over-the-list"))
        self.assertEqual(self.said("to-settings-over-the-list"), [])
        self.assertNotIn(BY_ID["de"].texts["settings.full.name"], self.texts("to-settings-over-the-list"))

    def test_the_language_that_holds_chosen_again_says_nothing(self):
        self.assertIsNotNone(self.list_box("list-open-again"))
        self.assertEqual(self.said("the-same-language"), [])
        self.assertIsNone(self.list_box("the-same-language"))

    def test_a_choice_changes_every_text_at_once_and_tells_the_program_its_two_letters(self):
        self.assertEqual(self.said("german-chosen"), ["RIDGE:langde"])
        german = BY_ID["de"].texts
        # The program still says Norwegian in this step: the page shows the driver's choice until the program has answered.
        self.assertEqual(self.texts("german-chosen"), [german["state.not_connected"], german["title.connect"], german["text.connect_both"],
                                                       german["button.settings"], "DE"])
        self.assertIsNone(self.list_box("german-chosen"))                                # and the list has gone
        self.assertEqual(self.texts("german-heard")[1], german["title.connect"])

    def test_a_choice_the_program_never_heard_is_let_go_after_two_beats(self):
        """As with a switch (the third reader of 2026-12-31, finding 6): the page must not go on showing what does not hold."""
        self.assertEqual(self.said("finnish-chosen"), ["RIDGE:langfi"])
        self.assertEqual(self.texts("finnish-chosen")[1], BY_ID["fi"].texts["title.connect"])
        self.assertEqual(self.texts("finnish-never-heard")[1], BY_ID["de"].texts["title.connect"])
        self.assertEqual(self.texts("finnish-never-heard")[-1], "DE")

    def test_the_list_is_closed_when_the_tile_is_no_longer_large(self):
        self.assertIsNotNone(self.list_box("list-open-fourth"))
        self.assertEqual(self.texts("a-phone-comes-over-the-list")[-1], BY_ID["de"].texts["button.close"])   # the large view, and nothing of the list
        self.assertIsNone(self.list_box("back-with-the-list-closed"))

    def test_the_button_stands_on_the_first_page_only(self):
        for name in ("settings", "about"):
            self.assertEqual(self.flags(name), [], name)
            self.assertNotIn("NO", self.texts(name), name)

    def test_the_first_page_in_every_language_is_what_its_file_says(self):
        self.assertEqual(len(LANGUAGES), 10)
        for language in LANGUAGES:
            have = language.texts
            self.assertEqual(self.texts(f"first-page-{language.id}"),
                             [have["state.not_connected"], have["title.connect"], have["text.connect_both"], have["button.settings"], language.code],
                             language.id)


if __name__ == "__main__":
    unittest.main()
