# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The program's picture: the QML the car's own Qt draws (app/qml/main.qml).

Two kinds of check.

Read from the file, and always run:
  - it uses only what the car's Qt has: QtQuick 2.0, and JavaScript without what came later;
  - its colours, sizes and distances are the design system's, and none is written into it;
  - it says in Norwegian what the tile's two lines say (src/face.c).

Run in a Qt on this PC, when the Python package PyQt5 is there (tests/qml_harness.py):
  - it loads without a word of complaint from Qt;
  - it asks the program for news and tells it when it has drawn;
  - for every phase of the work it shows the words it should, and nothing when it is told to
    show nothing.

    python -m unittest discover -s app/tests -v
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

SOURCE = (APP / "qml" / "main.qml").read_text(encoding="utf-8")
FACE = (APP / "src" / "face.c").read_text(encoding="utf-8")


def code_only(text: str) -> str:
    """The file without its comments and without what stands between double quotes."""
    text = re.sub(r"//[^\n]*", "", text)
    return re.sub(r'"(?:[^"\\]|\\.)*"', '""', text)


class TheFileItself(unittest.TestCase):
    def test_it_imports_only_what_the_cars_qt_has(self):
        imports = re.findall(r"^import\s+(.+)$", SOURCE, re.M)
        self.assertEqual(imports, ["QtQuick 2.0", '"Tokens.js" as T'])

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
            self.assertIsNone(re.search(later, code), f"main.qml uses {what}, which the car's Qt does not know")
        for newer in ("Qt.labs", "QtQuick.Controls", "QtQuick.Layouts", "QtGraphicalEffects", "Connections {", "Binding {", "grabToImage"):
            self.assertNotIn(newer, code)

    def test_nothing_in_it_moves_by_itself(self):
        code = code_only(SOURCE)
        for moving in ("Animation", "Behavior", "Transition", "Animator", "ParticleSystem", "SpringAnimation", "rotation:", "opacity:"):
            self.assertNotIn(moving, code)
        self.assertEqual(code.count("Timer {"), 2)        # one fetches what to show, one says that it was drawn

    def test_every_colour_size_and_distance_comes_from_the_design_system(self):
        code = code_only(SOURCE)
        self.assertIsNone(re.search(r"#[0-9a-fA-F]{3,8}\b", SOURCE.split("import QtQuick")[1]), "a colour written into the file")
        for line in code.splitlines():
            found = re.search(r"\b(color|font\.pixelSize|font\.letterSpacing|spacing|lineHeight)\s*:\s*(.+)$", line)
            if found:
                self.assertRegex(found.group(2), r"root\.th\.|root\.stateColour\(\)|T\.|\"\"", line.strip())
        # The numbers that are written out: the root's own start values, the two timers, the square of a state word, and one-pixel steps.
        loose = sorted(set(re.findall(r":\s*(\d+)\s*$", code, re.M)))
        self.assertEqual(loose, ["0", "1", "14", "3", "500", "60"])

    def test_no_corner_is_rounded_and_nothing_casts_a_shadow(self):
        code = code_only(SOURCE)
        for never in ("radius", "Shadow", "Gradient", "Blur", "gradient"):
            self.assertNotIn(never, code)

    def test_the_tokens_are_the_design_systems(self):
        tokens = json.loads(build.TOKENS.read_text(encoding="utf-8"))
        made = build.tokens_js()
        self.assertTrue(made.startswith("// Made by app/build.py"))
        self.assertIn(".pragma library", made)
        for token in tokens["color"]["tokens"]:
            if isinstance(token["value"], dict):
                for colour in token["value"].values():
                    self.assertIn('"' + colour + '"', made)
        night = json.loads(re.search(r"var night = (\{.*?\});", made, re.S).group(1))
        self.assertEqual(night["ground"], "#020617")
        self.assertEqual(night["signalInk"], "#60a5fa")
        kinds = json.loads(re.search(r"var type = (\{.*?\n\});", made, re.S).group(1))
        self.assertEqual(kinds["title"], {"size": 40, "line": 44, "weight": 700, "track": -0.8})
        self.assertEqual(kinds["label"]["track"], 1.44)
        space = json.loads(re.search(r"var space = (\{.*?\});", made, re.S).group(1))
        self.assertEqual((space["s6"], space["s16"]), (24, 64))
        for name in re.findall(r"\bT\.(\w+)\.(\w+)", SOURCE):
            group = json.loads(re.search(r"var %s = (\{.*?\n\});" % name[0], made, re.S).group(1))
            self.assertIn(name[1], group, f"main.qml asks for T.{name[0]}.{name[1]}, which the design system does not have")
        for name in set(re.findall(r"\bth\.(\w+)", SOURCE)):
            self.assertIn(name, night, f"main.qml asks for the colour {name}")

    def test_the_large_view_is_where_the_design_system_says_the_cars_own_apps_draw(self):
        # The program places its large view with four numbers of its own (src/face.c); the design system has
        # them as tokens, and the tests of the picture use them too. None of the three may drift from the others.
        layout = json.loads(re.search(r"var layout = (\{.*?\n\});", build.tokens_js(), re.S).group(1))
        face = (HERE.parent / "src" / "face.c").read_text(encoding="utf-8")
        numbers = {name: int(value) for name, value in re.findall(r"^#define PAGES_([XYWH]) (\d+)$", face, re.M)}
        self.assertEqual(numbers, {"X": 0, "Y": layout["carViewY"], "W": layout["screenW"], "H": layout["carViewH"]})
        self.assertEqual((VIEW["x"], VIEW["y"], VIEW["w"], VIEW["h"]), (0, layout["carViewY"], layout["screenW"], layout["carViewH"]))
        # It lies inside the stage, the area between the car's two bars, and ends where the stage ends.
        self.assertGreaterEqual(layout["carViewY"], layout["statusH"])
        self.assertEqual(layout["carViewY"] + layout["carViewH"], layout["statusH"] + layout["stageH"])
        self.assertEqual(layout["statusH"] + layout["stageH"] + layout["climateH"], layout["screenH"])
        self.assertEqual(layout["phoneFullH"], layout["stageH"])     # the target: the phone picture fills the stage

    def test_the_picture_and_the_tile_say_the_same_in_norwegian(self):
        for words in ("Leser fra bilen", "Koble til telefonen", "Ta ut telefonkabelen", "Flytter til minnepinnen", "Ferdig",
                      "Stoppet", "Feil", "Klar", "Arbeidet svarer ikke", "Sett inn minnepinnen", "Du kan ta ut minnepinnen",
                      "Se loggen på minnepinnen", "Noe holdes igjen i bilen til neste gang"):
            self.assertIn(words, SOURCE, words)
            self.assertIn(words, FACE, words)

    def test_two_things_can_be_touched_and_each_says_its_own_words_to_the_program(self):
        code = code_only(SOURCE)
        # The button; and, from version 0.8, the phone's picture while the phone draws for the program. Nothing else.
        self.assertEqual(code.count("MouseArea {"), 2)
        said = set(re.findall(r'"(RIDGE:\w+)"', SOURCE))
        self.assertEqual(said, {"RIDGE:ready", "RIDGE:tick", "RIDGE:drawn", "RIDGE:large", "RIDGE:close", "RIDGE:press"})
        for word in ("large", "close", "drawn", "tick", "ready", "press"):
            self.assertIn(f'starts(word, "{word}")', FACE, word)                     # and the program knows each
        # The press: only in the large view, only while the phone draws for the program, and only when the stick's stage
        # allows presses to be handed on. It says that a press began, and not where: the car's phone program knows where.
        press = SOURCE[SOURCE.rindex("MouseArea {"):]
        self.assertIn("visible: root.pressable()", press)
        self.assertIn('onPressed: console.log("RIDGE:press")', press)
        self.assertNotIn("mouse", press.replace("MouseArea", ""))
        when = SOURCE.split("function pressable()")[1].split("}")[0]
        for part in ("d.state === 5", "d.keep >= 6", "d.kphase === 3", "d.fshow === 1"):
            self.assertIn(part, when)
        # It lies over everything else in the area, as the phone's picture does: it is the last thing of the area.
        self.assertLess(SOURCE.index("id: action"), SOURCE.rindex("MouseArea {"))
        # The button is as high as a touch needs, by the design system's own number, and its words are the two.
        button = SOURCE[SOURCE.index("id: action"):]
        self.assertIn("height: T.layout.touchMin", button)
        words = set(re.findall(r'return "([^"]*)";', SOURCE.split("function button()")[1].split("function cramped()")[0]))
        self.assertEqual(words, {"Lukk", "Vis stort", ""})

    def test_the_state_words_are_the_design_systems(self):
        words = set(re.findall(r'return "(\w+)";', SOURCE.split("function stateWord()")[1].split("function stateColour()")[0]))
        self.assertEqual(words, {"Venter", "Kjører", "Ferdig", "Stoppet", "Feil"})
        readme = (REPO / "design" / "ridge-ds" / "project" / "README.md").read_text(encoding="utf-8")
        for word in words:
            self.assertIn("`" + word.upper() + "`", readme)

    def test_the_build_puts_the_files_of_the_picture_beside_the_program(self):
        self.assertIn('source: "%s"' % build.MARK_PICTURE, SOURCE)                   # the one picture the QML names
        for folder in ("unit", "standin"):
            for name in (*build.QML_FILES, build.MARK_PICTURE):
                path = build.OUT / folder / name
                if path.parent.exists():
                    self.assertTrue(path.exists(), path)
        if (build.OUT / "unit" / "main.qml").exists():
            self.assertEqual((build.OUT / "unit" / "main.qml").read_bytes(), (APP / "qml" / "main.qml").read_bytes())


#: Where the car lets the app draw when its tile is large, as it said in the car (test T-0011).
TILE = dict(x=8, y=320, w=748, h=576)
#: And where the car's own apps draw in the page group view.
VIEW = dict(state=5, x=0, y=64, w=768, h=848)


def line(**change) -> str:
    data = dict(version="0.8.3", shown=1, state=3, **TILE, have=1, phase=1, files=31, failed=0, kb=61204,
                seconds=74, wait=0, held=0, age=0, stick=1, current="Navi_Main.dll")
    data.update(change)
    return json.dumps(data, ensure_ascii=False)


def view(**change) -> str:
    return line(**{**VIEW, **change})


#: Every phase of the work, as a change to the line above.
PHASES = {
    "work": {},
    "wait-phone": dict(phase=2, wait=1140, current=""),
    "session": dict(phase=3, current="DipoSourceFilter.dll"),
    "wait-stick": dict(phase=4, held=13, current=""),
    "bring": dict(phase=5, current="report.txt"),
    "done": dict(phase=6, files=17, kb=20480, seconds=312, current=""),
    "done-held": dict(phase=6, held=4, current=""),
    "failed": dict(phase=7, current=""),
    "stopped": dict(phase=8, current=""),
    "stale": dict(age=45),
    "nothing": dict(have=0, phase=0, files=0, kb=0, seconds=0, stick=0, current=""),
    "nothing-stick": dict(have=0, phase=0, files=0, kb=0, seconds=0, stick=1, current=""),
}

STEPS = [
    # Each phase in the car's large tile, where the car writes the title itself, and in the large
    # view, where the picture has the whole area.
    *({"name": name, "data": line(**change)} for name, change in PHASES.items()),
    *({"name": name + "-view", "data": view(**change)} for name, change in PHASES.items()),
    {"name": "hidden", "data": line(shown=0)},
    {"name": "low", "data": line(y=496, h=400)},
    {"name": "small-numbers", "data": line(kb=900, seconds=5)},
    {"name": "not-json", "data": "this is no JSON"},
    {"name": "moved", "data": line(x=5, y=84, w=758, h=828, state=4)},
    # The large view: offered in the large tile, asked for with a touch, and left with a touch.
    {"name": "offered", "data": line(large=1)},
    {"name": "offered-touched", "data": line(large=1), "touch": "Vis stort"},
    {"name": "offered-hidden", "data": line(large=1, shown=0)},
    {"name": "offered-elsewhere", "data": line(large=1, x=5, y=84, w=758, h=828, state=4)},
    {"name": "large", "data": view()},
    {"name": "large-touched", "data": view(), "touch": "Lukk"},
    {"name": "not-offered-touched", "data": line(), "touch": "Vis stort"},
    # The part of the large view that is left undrawn when the program says so: what shows of the view's own colour, here a
    # colour the picture never uses, inside the area the picture has.
    {"name": "hole", "data": view(hole=1)},
    {"name": "hole-in-the-tile", "data": line(hole=1)},
    {"name": "hole-waiting", "data": view(hole=1, phase=4, held=13, current="")},
    # The keeper of the phone picture (from version 0.8): one sentence in the place of the note while the large view is up, and
    # a press that is the phone's while the phone draws for the program and the stick's stage allows it.
    {"name": "keeper", "data": view(keep=3, kbuild=1, kphase=2, kring=2)},
    {"name": "keeper-ours", "data": view(keep=5, kbuild=1, kphase=3, kring=2, kpics=120, kw=748, kh=856, fdec=118, fdrawn=117)},
    {"name": "keeper-no-ring", "data": view(keep=3, kbuild=1, kphase=0, kring=0)},
    {"name": "keeper-no-guard", "data": view(keep=3, kbuild=1, kphase=0, kring=1)},
    {"name": "keeper-reads-with-no-guard", "data": view(keep=1, kbuild=1, kphase=0, kring=1, kpics=12, kw=748, kh=480)},
    {"name": "keeper-other-build", "data": view(keep=3, kbuild=-1)},
    {"name": "keeper-stood-down", "data": view(keep=3, kbuild=1, kdown=1)},
    {"name": "keeper-in-the-tile", "data": line(keep=3, kbuild=1, kphase=2)},
    {"name": "keeper-plug-in-anew", "data": view(keep=3, kbuild=1, kphase=2, kring=2, ksession=4, ktw=748, kth=480)},
    {"name": "keeper-told-large", "data": view(keep=3, kbuild=1, kphase=2, kring=2, ksession=4, ktw=748, kth=856)},
    {"name": "keeper-reads-only", "data": view(keep=1, kbuild=1, ksession=4, ktw=748, kth=480)},
    {"name": "keeper-part-left-out", "data": view(keep=6, kbuild=1, kphase=3, kring=2, kpics=40, kw=748, kh=856, fout=1)},
    {"name": "keeper-parts-left-out", "data": view(keep=6, kbuild=1, kphase=3, kring=2, kpics=40, kw=748, kh=856, fout=6)},
    {"name": "pressed", "data": view(keep=6, kbuild=1, kphase=3, fshow=1), "touch": "Lukk"},
    {"name": "not-pressed-without-a-picture", "data": view(keep=6, kbuild=1, kphase=3, fshow=0), "touch": "Lukk"},
    {"name": "not-pressed-by-the-stage", "data": view(keep=5, kbuild=1, kphase=3), "touch": "Lukk"},
    {"name": "not-pressed-while-waiting", "data": view(keep=6, kbuild=1, kphase=2), "touch": "Lukk"},
]


class InAQt(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        qml = build.OUT / "standin" / "main.qml"
        if not qml.exists():
            raise unittest.SkipTest("build first: python app/build.py standin")
        probe = subprocess.run([sys.executable, "-c", "import site, sys; sys.path.append(site.getusersitepackages()); import PyQt5.QtQuick"],
                               capture_output=True)
        if probe.returncode != 0:
            raise unittest.SkipTest("the Python package PyQt5 is not there: the QML is not run, only read")
        cls.folder = tempfile.TemporaryDirectory(prefix="ridge-qml-")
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

    def test_it_loads_without_a_word_of_complaint(self):
        self.assertEqual(self.result["status"], 1, self.result["errors"])
        self.assertEqual(self.result["errors"], [])
        said = self.result["said_at_start"] + [s for step in self.result["steps"].values() for s in step["said"]]
        other = [text for kind, text in said if not text.startswith("RIDGE:")]
        # (One line from version 1.0: the page says once, for the log, what its Qt takes the language to be: Home.qml.)
        self.assertEqual([text for text in other if not text.startswith("the page's Qt says its language is ")], [],
                         "Qt or the QML said something that was not meant for the program")
        self.assertEqual(len(other), 1, other)

    def test_it_tells_the_program_that_it_is_there_asks_for_news_and_says_when_it_has_drawn(self):
        start = [text for _, text in self.result["said_at_start"]]
        self.assertEqual(start[0], "RIDGE:ready")
        self.assertIn("RIDGE:tick", start)
        self.assertIn("RIDGE:drawn", [text for _, text in self.result["steps"]["work"]["said"]] + start)
        # A new place is drawn and said; the same place with other numbers is not said again.
        self.assertIn("RIDGE:drawn", [text for _, text in self.result["steps"]["moved"]["said"]])
        self.assertNotIn("RIDGE:drawn", [text for _, text in self.result["steps"]["session"]["said"]])
        self.assertNotIn("RIDGE:drawn", [text for _, text in self.result["steps"]["hidden"]["said"]])

    WORDS = {
        "work": ("Leser fra bilen", "Kjører", "La minnepinnen stå i."),
        "wait-phone": ("Koble til telefonen", "Venter", "Svar ja når bilen spør om telefonen. Venter i 19:00 til."),
        "session": ("Leser under telefonøkten", "Kjører", "La telefonen være koblet til."),
        "wait-stick": ("Ta ut telefonkabelen", "Venter", "13 filer venter på minnepinnen."),
        "bring": ("Flytter til minnepinnen", "Kjører", "La minnepinnen stå i."),
        "done": ("Ferdig", "Ferdig", "Du kan ta ut minnepinnen."),
        "done-held": ("Ferdig", "Ferdig", "Noe holdes igjen i bilen til neste gang."),
        "failed": ("Feil", "Feil", "Se loggen på minnepinnen."),
        "stopped": ("Stoppet", "Stoppet", "Det som ble skrevet, ligger på minnepinnen."),
        "stale": ("Arbeidet svarer ikke", "Feil", "Sist hørt for 45 s siden."),
        "nothing": ("Klar", "Venter", "Sett inn minnepinnen."),
        "nothing-stick": ("Klar", "Venter", "Ingenting å gjøre med denne minnepinnen."),
    }

    def test_every_phase_shows_its_words_in_the_large_view(self):
        for name, (title, state, note) in self.WORDS.items():
            texts = self.texts(name + "-view")
            self.assertEqual(texts[:2], [title, state], name)
            self.assertEqual(texts[-2:], [note, "Lukk"], name)

    def test_in_the_large_tile_the_title_is_the_cars_to_write(self):
        """The car writes the tile's two lines in a band at the top of the large tile (T-0011): no title of ours there."""
        for name, (title, state, note) in self.WORDS.items():
            texts = self.texts(name)
            self.assertEqual(texts[0], state, name)                 # the state word comes first
            self.assertEqual(texts[-1], note, name)
            if title != state:
                self.assertNotIn(title, texts, name)

    def boxes(self, name: str) -> list[list]:
        return self.result["steps"][name]["boxes"]

    def test_in_the_large_tile_the_band_and_the_rail_are_kept(self):
        tokens = json.loads(re.search(r"var layout = (\{.*?\n\});", build.tokens_js(), re.S).group(1))
        rail, band, mark = tokens["carTileRailW"], tokens["carTileBandH"], tokens["carTileMark"]
        self.assertEqual((rail, band), (160, 88))                   # the car's own measures (docs/vehicle/app-platform.md)
        for name in ("work", "wait-phone", "done", "stale", "offered", "low"):
            top = 496 if name == "low" else TILE["y"]
            height = 400 if name == "low" else TILE["h"]
            pictures = [box for box in self.boxes(name) if box[4] == "picture"]
            self.assertEqual([box[5] for box in pictures], [build.MARK_PICTURE], name)
            x, y, w, h = pictures[0][:4]
            self.assertEqual((w, h), (mark, mark), name)
            self.assertEqual(x - TILE["x"], (rail - mark) // 2, name)          # in the middle of the rail
            self.assertGreaterEqual(y, top, name)
            self.assertLessEqual(y + h, top + band + mark, name)                # at its head
            for x, y, w, h, kind, text, *_ in self.boxes(name):
                if kind != "text":
                    continue
                self.assertGreaterEqual(y, top, (name, text))
                if name != "low":       # an area lower than the car gives: two rows are kept and the foot is cut off (the stage clips)
                    self.assertLessEqual(y + h, top + height, (name, text))
                if text == "Vis stort":
                    self.assertLessEqual(x + w, TILE["x"] + rail, name)         # the button stands in the rail
                    continue
                self.assertGreaterEqual(x, TILE["x"] + rail, (name, text))      # nothing else of ours is in the rail
                self.assertGreaterEqual(y, top + band, (name, text))            # and nothing at all in the car's band
                self.assertLessEqual(x + w, TILE["x"] + TILE["w"], (name, text))

    def test_outside_the_large_tile_there_is_no_rail_and_no_band(self):
        for name in ("work-view", "moved", "large"):
            boxes = self.boxes(name)
            self.assertEqual([box for box in boxes if box[4] == "picture"], [], name)
            self.assertEqual(boxes[0][5], "Leser fra bilen", name)
            self.assertLess(boxes[0][0], 160, name)                              # the column begins near the left edge

    def test_the_readouts_are_files_written_faults_and_time(self):
        texts = self.texts("work")
        for term, value in (("Filer", "31"), ("Skrevet", "59 MB"), ("Feil", "0"), ("Tid", "1:14")):
            self.assertIn(term, texts)
            self.assertIn(value, texts)
        self.assertIn("5:12", self.texts("done"))
        small = self.texts("small-numbers")
        self.assertIn("900 kB", small)
        self.assertIn("0:05", small)

    def test_what_is_worked_on_is_shown_only_while_something_is_worked_on(self):
        self.assertIn("Arbeider med", self.texts("work"))
        self.assertIn("Navi_Main.dll", self.texts("work"))
        for name in ("wait-phone", "done", "failed", "nothing"):
            self.assertNotIn("Arbeider med", self.texts(name), name)

    def test_told_to_show_nothing_it_shows_nothing(self):
        self.assertEqual(self.texts("hidden"), [])

    def test_a_low_area_gets_fewer_rows_and_never_fewer_than_two(self):
        low = self.texts("low")
        self.assertIn("Filer", low)
        self.assertIn("Skrevet", low)
        self.assertNotIn("Tid", low)
        self.assertEqual(low[0], "Kjører")

    def said(self, name: str) -> list[str]:
        return [text for _, text in self.result["steps"][name]["said"]]

    def test_the_large_view_is_offered_only_when_the_program_offers_it_and_only_in_the_large_tile(self):
        self.assertIn("Vis stort", self.texts("offered"))
        for name in ("work", "done", "moved", "offered-elsewhere"):
            self.assertNotIn("Vis stort", self.texts(name), name)
            self.assertNotIn("Lukk", self.texts(name), name)
        self.assertEqual(self.texts("offered-hidden"), [])
        # Nothing to touch where nothing is offered.
        self.assertIsNone(self.result["steps"]["not-offered-touched"]["touched"])
        self.assertNotIn("RIDGE:large", self.said("not-offered-touched"))

    def test_with_the_button_in_the_large_tile_nothing_gives_way_to_it(self):
        """The button stands in the rail, as the buttons of the car's own apps do: the column keeps all it has."""
        texts = self.texts("offered")
        for term in ("Filer", "Skrevet", "Feil", "Tid", "Arbeider med", "Navi_Main.dll", "La minnepinnen stå i.", "Vis stort"):
            self.assertIn(term, texts)
        self.assertEqual(texts[0], "Kjører")
        self.assertEqual(sorted(self.texts("offered")), sorted(self.texts("work") + ["Vis stort"]))

    def test_a_touch_on_the_button_asks_the_program_for_the_large_view(self):
        # The middle of the button: in the rail, at the foot of the tile.
        self.assertEqual(self.result["steps"]["offered-touched"]["touched"], [TILE["x"] + 160 // 2, TILE["y"] + TILE["h"] - 24 - 36])
        self.assertIn("RIDGE:large", self.said("offered-touched"))
        self.assertNotIn("RIDGE:close", self.said("offered-touched"))

    def test_in_the_large_view_everything_is_shown_and_it_can_be_left(self):
        texts = self.texts("large")
        for term in ("Filer", "Skrevet", "Feil", "Tid", "Arbeider med", "Navi_Main.dll"):
            self.assertIn(term, texts)
        self.assertEqual(texts[-1], "Lukk")
        self.assertEqual(self.result["steps"]["large-touched"]["touched"], [384, 64 + 848 - 24 - 36])
        self.assertIn("RIDGE:close", self.said("large-touched"))
        self.assertNotIn("RIDGE:large", self.said("large-touched"))

    def test_the_keeper_says_where_it_stands_in_one_sentence_in_the_large_view(self):
        self.assertIn("Telefonbilde, trinn 3. Venter på skjermen. 0 bilder, 0 dekodet, 0 tegnet.", self.texts("keeper"))
        self.assertNotIn("La minnepinnen stå i.", self.texts("keeper"))
        self.assertIn("Telefonbilde, trinn 5. Telefonen tegner for Ridge. 120 bilder (748 × 856), 118 dekodet, 117 tegnet.",
                      self.texts("keeper-ours"))
        self.assertTrue(any("en annen utgave" in text and "Ingenting endres" in text for text in self.texts("keeper-other-build")))
        self.assertTrue(any("annerledes enn ventet" in text for text in self.texts("keeper-stood-down")))
        # A phone that was told the car's own size is not asked for its screen: the sentence says what the user is to do. Not for
        # a phone that was told the large size, and not at the stage that only reads, where no size is told.
        self.assertIn("Telefonbilde, trinn 3. Telefonen var koblet til før Ridge var klar. Ta ut kabelen og sett den inn igjen.",
                      self.texts("keeper-plug-in-anew"))
        self.assertFalse(any("Ta ut kabelen" in text for text in self.texts("keeper-told-large")))
        self.assertFalse(any("Ta ut kabelen" in text for text in self.texts("keeper-reads-only")))
        # From stage 2 the keeper needs its guard in place before it tells a size or asks for the screen: when the ring was not
        # found, or is read and not guarded, the sentence says so, and that nothing is changed. Not at the stage that only reads.
        self.assertIn("Telefonbilde, trinn 3. Fant ikke videoringen i bilens telefonprogram. Ingenting endres.", self.texts("keeper-no-ring"))
        self.assertIn("Telefonbilde, trinn 3. Vakten for bilens avspiller kom ikke på plass. Ingenting endres.", self.texts("keeper-no-guard"))
        self.assertIn("Telefonbilde, trinn 1. Hviler. 12 bilder (748 × 480), 0 dekodet, 0 tegnet.", self.texts("keeper-reads-with-no-guard"))
        self.assertFalse(any("Vakten" in text or "videoringen" in text for name in ("keeper", "keeper-ours", "keeper-told-large") for text in self.texts(name)))
        # A part that ended the program the last time is left out, and the sentence says which; nothing of it otherwise.
        # (It stands right behind the stage: the note has three lines, and what does not fit is cut off at its end.)
        self.assertIn("Telefonbilde, trinn 6. Utelatt fordi det stoppet Ridge sist: dekoderen. Telefonen tegner for Ridge. 40 bilder (748 × 856), "
                      "0 dekodet, 0 tegnet.", self.texts("keeper-part-left-out"))
        self.assertTrue(any(text.startswith("Telefonbilde, trinn 6. Utelatt fordi det stoppet Ridge sist: tegningen, trykkene. Telefonen tegner for Ridge.")
                            for text in self.texts("keeper-parts-left-out")), self.texts("keeper-parts-left-out"))
        self.assertFalse(any("Utelatt" in text for text in self.texts("keeper-ours")))
        # In the tile the note is the work's own, as before, and nothing of the keeper is said.
        self.assertIn("La minnepinnen stå i.", self.texts("keeper-in-the-tile"))
        self.assertFalse(any("Telefonbilde" in text for text in self.texts("keeper-in-the-tile")))
        # Without a keeper nothing of it is said.
        self.assertFalse(any("Telefonbilde" in text for text in self.texts("large")))
        self.assertIn("La minnepinnen stå i.", self.texts("large"))

    def test_a_press_is_the_phones_only_while_the_phone_draws_for_the_program(self):
        # A touch where the button lies: the phone's picture lies over the button then, and the touch is the phone's.
        self.assertIn("RIDGE:press", self.said("pressed"))
        self.assertNotIn("RIDGE:close", self.said("pressed"))
        for name in ("not-pressed-by-the-stage", "not-pressed-while-waiting", "not-pressed-without-a-picture", "large-touched"):
            self.assertNotIn("RIDGE:press", self.said(name), name)
            self.assertIn("RIDGE:close", self.said(name), name)

    NIGHT = json.loads(re.search(r"var night = (\{.*?\n\});", build.tokens_js(), re.S).group(1))

    def ground(self, name: str) -> tuple[list[list], list[list]]:
        """(the rectangles of the ground's own colour, the large ones that draw nothing inside)."""
        colour = "#ff" + self.NIGHT["ground"].lstrip("#").lower()
        filled = self.result["steps"][name]["filled"]
        # The button is of the ground's colour too, with a line around it: the ground itself has none.
        # (A rectangle that was given no line says its line is black; the button's is the design system's strong line.)
        line = "#ff" + self.NIGHT["lineStrong"].lstrip("#").lower()
        return [f for f in filled if f[4] == colour and f[5] != line], [f for f in filled if f[4] == "#00000000" and f[2] > 100 and f[3] > 30]

    def test_in_the_large_view_a_part_of_the_ground_is_left_undrawn_when_the_program_says_so(self):
        space = json.loads(re.search(r"var space = (\{.*?\n\});", build.tokens_js(), re.S).group(1))["s6"]
        for name in ("hole", "hole-waiting"):
            ground, clear = self.ground(name)
            self.assertEqual(len(clear), 1, name)
            x, y, w, h = clear[0][:4]
            self.assertEqual((x, w), (space, 768 - 2 * space), name)      # a space in from each side
            self.assertGreaterEqual(h, 72, name)
            self.assertEqual(clear[0][5], "#ff" + self.NIGHT["lineStrong"].lstrip("#").lower(), name)   # and a line at its edge
            # The ground is drawn around it, and nowhere in it: four pieces that fill the area but for the part.
            pieces = sorted(g[:4] for g in ground if g[2] * g[3] > 4000)
            self.assertEqual(pieces, sorted([[0, 64, 768, y - 64], [0, y + h, 768, 64 + 848 - y - h], [0, y, x, h], [x + w, y, 768 - x - w, h]]), name)
            # It lies in the free ground: below every text but the button's, and above the button.
            for bx, by, bw, bh, kind, text in self.boxes(name):
                if text == "Lukk":
                    self.assertGreaterEqual(by, y + h + space, name)
                else:
                    self.assertLessEqual(by + bh, y - space + 1, (name, text))
        # The same texts as without it: nothing gives way to the hole.
        self.assertEqual(self.texts("hole"), self.texts("large"))

    def test_without_the_programs_word_and_outside_the_large_view_the_whole_ground_is_drawn(self):
        for name, area in (("large", [0, 64, 768, 848]), ("hole-in-the-tile", [TILE["x"], TILE["y"], TILE["w"], TILE["h"]])):
            ground, clear = self.ground(name)
            self.assertEqual(clear, [], name)
            self.assertIn(area, [g[:4] for g in ground], name)

    def test_a_line_that_is_no_json_shows_nothing_and_breaks_nothing(self):
        self.assertEqual(self.texts("not-json"), [])
        self.assertEqual(self.texts("moved")[0], "Leser fra bilen")   # and the next line is shown as usual


if __name__ == "__main__":
    unittest.main()
