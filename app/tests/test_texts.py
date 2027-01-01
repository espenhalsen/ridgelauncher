# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The language files, and what the build makes of them (app/texts.py, app/flags.py; from version 1.0).

The texts a driver sees lie in one file for each language (app/lang). These tests hold the reader of those files to what
its head says: that the ten files of the version hold together; that a file which does not is refused, with the file and
the line, for each reason there is; that what is made for the page (Texts.js) and for the program (texts.h) says exactly
what the files say, whatever signs a text has; and that each flag is the flag it is meant to be.

    python -m unittest app.tests.test_texts
"""
from __future__ import annotations

import json
import re
import shutil
import struct
import sys
import tempfile
import unittest
import xml.etree.ElementTree
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
APP = HERE.parent
sys.path.insert(0, str(APP))
sys.path.insert(0, str(HERE))       # (one test takes a list from a neighbour of this file: the ninth reader of 2026-12-31, finding 2)
import build  # noqa: E402
import flags  # noqa: E402
import texts  # noqa: E402


class TheFiles(unittest.TestCase):
    def test_the_files_of_the_version_hold_together(self):
        loaded, found = texts.load()
        self.assertEqual(found, [])
        self.assertEqual(len(loaded), 10)                                                # decision D-131
        self.assertEqual({language.id for language in loaded}, {"en", "nb", "sv", "da", "fi", "de", "nl", "fr", "it", "es"})
        for language in loaded:
            self.assertEqual(list(language.texts), list(loaded[0].texts), language.id)   # the same keys, in the same order
            self.assertEqual(len(language.texts), 67, language.id)

    def test_english_is_the_source_and_stands_first_and_the_others_by_their_own_names(self):
        loaded = texts.languages()
        self.assertEqual(texts.SOURCE, "en")
        self.assertEqual([language.name for language in loaded],
                         ["English", "Dansk", "Deutsch", "Español", "Français", "Italiano", "Nederlands", "Norsk", "Suomi", "Svenska"])
        self.assertEqual(loaded[0].flag, "gb")                                           # decision D-130
        self.assertEqual({language.id: language.code for language in loaded}["nb"], "NO")

    def test_the_program_gets_the_texts_of_the_tiles_two_lines_and_the_page_the_rest(self):
        source = texts.languages()[0].texts
        for key in texts.FOR_THE_TILE:
            self.assertIn(key, source)
        self.assertEqual({key for key in source if key.startswith("tile.")}, {key for key in texts.FOR_THE_TILE if key.startswith("tile.")})
        # The program's own list of them (src/face.c) names no text the table has not got.
        face = (APP / "src" / "face.c").read_text(encoding="utf-8")
        named = set(re.findall(r"\bTEXT_[A-Z_]+\b", face)) - {"TEXT_COUNT"}
        self.assertEqual(named, {texts.name_in_c(key) for key in texts.FOR_THE_TILE})

    def test_the_sentence_at_a_pause_says_no_more_than_holds(self):
        """Until version 1.0 it said that the car was as it left the factory, which the installing itself makes untrue (it
        takes the car's database of music titles away: the first reader of the public pages, 2026-12-31)."""
        loaded = {language.id: language.texts for language in texts.languages()}
        self.assertEqual(loaded["en"]["text.paused"], "Something went wrong twice in a row. Ridge changes nothing until you start it again.")
        self.assertEqual(loaded["nb"]["text.paused"], "Noe gikk galt to ganger på rad. Ridge endrer ingenting før du starter den igjen.")
        for texts_of in loaded.values():
            for text in texts_of.values():
                for word in ("fabrikk", "factory", "Werk", "usine", "fábrica", "fabbrica", "tehta"):
                    self.assertNotIn(word, text)


class WhatIsRefused(unittest.TestCase):
    """Each reason for which a language file is not built from. Tried on a copy of two of the files."""

    def setUp(self):
        self.folder = Path(tempfile.mkdtemp(prefix="ridge-lang-"))
        self.addCleanup(shutil.rmtree, self.folder, True)
        for name in ("en.txt", "nb.txt"):
            shutil.copyfile(texts.FOLDER / name, self.folder / name)

    def change(self, name: str, old: str, new: str) -> list[str]:
        path = self.folder / name
        text = path.read_text(encoding="utf-8")
        self.assertEqual(text.count(old), 1, old)
        path.write_bytes(text.replace(old, new).encode("utf-8"))
        return texts.load(self.folder)[1]

    def test_two_files_that_hold_together_are_taken(self):
        loaded, found = texts.load(self.folder)
        self.assertEqual(found, [])
        self.assertEqual([language.id for language in loaded], ["en", "nb"])

    def test_a_key_that_is_missing_is_named_with_its_file(self):
        found = self.change("nb.txt", "title.cable = Ta kabelen ut og inn\n", "")
        self.assertEqual(found, ["nb.txt: without a text for title.cable"])

    def test_a_key_the_source_has_not_got(self):
        found = self.change("nb.txt", "title.cable = ", "title.kabel = ")
        self.assertIn("nb.txt: without a text for title.cable", found)
        self.assertIn("nb.txt: with a key that en.txt has not got: title.kabel", found)

    def test_a_key_that_stands_twice(self):
        found = self.change("nb.txt", "title.cable = Ta kabelen ut og inn\n", "title.cable = Ta kabelen ut og inn\ntitle.cable = En gang til\n")
        self.assertEqual(len(found), 1)
        self.assertRegex(found[0], r"^nb\.txt, line \d+: the key 'title\.cable' stands twice$")

    def test_a_text_that_is_empty_and_a_line_without_its_sign(self):
        found = self.change("nb.txt", "title.cable = Ta kabelen ut og inn\n", "title.cable = \n")
        self.assertTrue(any(re.match(r"nb\.txt, line \d+: ", line) for line in found), found)
        self.assertTrue(any("title.cable" in line for line in found), found)
        found = self.change("en.txt", "title.cable = ", "title.cable: ")
        self.assertTrue(any(re.match(r"en\.txt, line \d+: no ' = ' between a key and its text", line) for line in found), found)

    def test_a_key_that_is_no_key(self):
        for bad in ("Title.cable", "title cable", "title..cable", "1title", "title.cable."):
            with self.subTest(bad=bad):
                self.setUp()
                found = self.change("en.txt", "title.cable = ", bad + " = ")
                self.assertTrue(any(f"'{bad}' is no key" in line for line in found), found)

    def test_a_sign_that_only_a_typesetter_has_or_that_cannot_be_seen_or_of_another_alphabet(self):
        for sign, number in (("\u2019", "U+2019"), ("\u2013", "U+2013"), ("\u2026", "U+2026"), ("\u00a0", "U+00A0"), ("\u00ad", "U+00AD"),
                             ("\u0142", "U+0142"), ("\u0416", "U+0416"), ("\t", "U+0009")):
            with self.subTest(sign=number):
                self.setUp()
                found = self.change("nb.txt", "title.cable = Ta kabelen ut og inn", "title.cable = Ta kabelen" + sign + "ut og inn")
                self.assertEqual(len(found), 2, found)                                # the sign, and then the key is without a text
                self.assertTrue(any(number in line and "outside the letters of Western Europe" in line for line in found), found)

    def test_every_letter_the_ten_languages_need_is_let_through(self):
        for letters in ("æøåÆØÅ", "äöÄÖ", "ßüÜ", "éèêëàâçîïôùûœ"[:-1], "ñáíóúü¿¡", "ìòù", "ij"):
            self.assertRegex(letters, texts.ALLOWED, letters)
        self.assertNotRegex("œ", texts.ALLOWED)                                          # (a letter French has, outside the range: a text with it is refused until it is seen in a car)

    def test_a_sign_that_begins_mark_up_is_refused(self):
        """A text item leaves it to Qt whether a text is plain: one with a tag in it would be drawn as marked-up text."""
        for odd in ("Ta <b>kabelen</b> ut og inn", "Ta kabelen ut &amp; inn", "Ta kabelen ut > inn"):
            with self.subTest(odd=odd):
                self.setUp()
                found = self.change("nb.txt", "title.cable = Ta kabelen ut og inn", "title.cable = " + odd)
                self.assertTrue(any("has one of the signs < > &" in line for line in found), found)

    def test_a_number_of_the_source_stands_in_every_language_and_no_other_does(self):
        self.change("en.txt", "title.cable = Unplug and replug the cable", "title.cable = Unplug the cable for 20 seconds")
        found = texts.load(self.folder)[1]
        self.assertEqual(found, ["nb.txt: 'title.cable' has other numbers than the text of en.txt has"])
        self.assertEqual(self.change("nb.txt", "title.cable = Ta kabelen ut og inn", "title.cable = Ta kabelen ut i 20 sekunder"), [])

    def test_the_mark_some_editors_put_at_a_files_head_is_passed_over_and_a_note_is_only_a_line_that_begins_as_one(self):
        path = self.folder / "nb.txt"
        path.write_bytes(b"\xef\xbb\xbf" + path.read_bytes())
        loaded, found = texts.load(self.folder)
        self.assertEqual(found, [])
        self.assertEqual([language.name for language in loaded], ["English", "Norsk"])
        # What stands behind the sign of a note further in is text, and each file says so at its head.
        self.change("nb.txt", "title.cable = Ta kabelen ut og inn", "title.cable = Ta kabelen ut og inn # en merknad")
        self.assertEqual(texts.load(self.folder)[0][1].texts["title.cable"], "Ta kabelen ut og inn # en merknad")
        for file in sorted(texts.FOLDER.glob("*.txt")):
            self.assertIn("# (Only a line that begins with this sign is a note.", file.read_text(encoding="utf-8"), file.name)

    def test_two_spaces_in_a_row(self):
        found = self.change("nb.txt", "Ta kabelen ut og inn", "Ta kabelen  ut og inn")
        self.assertTrue(any("two spaces in a row" in line for line in found), found)

    def test_a_file_that_does_not_say_its_name_its_code_or_its_flag(self):
        for what in ("name", "code", "flag"):
            with self.subTest(what=what):
                self.setUp()
                text = (self.folder / "nb.txt").read_text(encoding="utf-8")
                (self.folder / "nb.txt").write_bytes(re.sub(rf"(?m)^{what} = .*\n", "", text).encode("utf-8"))
                found = texts.load(self.folder)[1]
                self.assertIn(f"nb.txt: the file does not say its '{what}'", found)

    def test_a_code_that_is_not_two_capital_letters_and_a_flag_that_is_not_drawn(self):
        self.assertTrue(any("the code 'Nor' is not two capital letters" in line for line in self.change("nb.txt", "code = NO", "code = Nor")))
        self.setUp()
        self.assertTrue(any("no flag is drawn for 'xx'" in line for line in self.change("nb.txt", "flag = no", "flag = xx")))

    def test_a_file_named_otherwise_than_by_two_small_letters(self):
        (self.folder / "nb.txt").rename(self.folder / "nob.txt")
        found = texts.load(self.folder)[1]
        self.assertIn("nob.txt: a language file is named by two small letters", found)

    def test_two_languages_with_one_name_or_one_code(self):
        found = self.change("nb.txt", "name = Norsk", "name = English")
        self.assertTrue(any("the name 'English' is the one" in line for line in found), found)
        self.setUp()
        found = self.change("nb.txt", "code = NO", "code = EN")
        self.assertTrue(any("the code 'EN' is the one" in line for line in found), found)

    def test_without_the_source_nothing_is_built(self):
        (self.folder / "en.txt").unlink()
        found = texts.load(self.folder)[1]
        self.assertTrue(any("the source of the texts, en.txt, is not there" in line for line in found), found)

    def test_a_line_of_the_tile_that_is_too_long(self):
        long = "x" * (texts.TILE_LETTERS + 1)
        found = self.change("nb.txt", "tile.full = CarPlay åpnes i full høyde", "tile.full = " + long)
        self.assertEqual(found, [f"nb.txt: 'tile.full' has {len(long)} letters, and a line of the tile has {texts.TILE_LETTERS} at most"])
        self.setUp()
        # The upper line of the tile is one of the page's titles, and has the shorter field (src/face.c, refresh).
        found = self.change("nb.txt", "title.cable = Ta kabelen ut og inn", "title.cable = " + "å" * 48)
        self.assertEqual(found, [f"nb.txt: 'title.cable' is longer than the {texts.TILE_UPPER_BYTES} bytes the tile's line is handed to the car in"])
        face = (APP / "src" / "face.c").read_text(encoding="utf-8")
        self.assertIn(f"static char line[1400], main_line[{texts.TILE_UPPER_BYTES}], sub[{texts.TILE_LOWER_BYTES}];", face)

    def test_an_eleventh_language_is_refused_since_the_list_holds_ten(self):
        """The page's list has room for two columns of five (app/qml/Home.qml; the design of version 1.0, section 2)."""
        self.assertEqual(texts.MOST, 10)
        source = (self.folder / "nb.txt").read_text(encoding="utf-8")
        for index in range(9):
            letters = "abcdefghi"[index]
            (self.folder / f"x{letters}.txt").write_bytes(source.replace("name = Norsk", f"name = Norsk {letters}")
                                                          .replace("code = NO", f"code = X{letters.upper()}").encode("utf-8"))
        loaded, found = texts.load(self.folder)
        self.assertEqual(len(loaded), 11)
        self.assertEqual(found, ["there are 11 languages, and the page's list holds 10 as it is drawn (two columns of five): an eleventh needs the list drawn anew"])
        (self.folder / "xi.txt").unlink()
        self.assertEqual(texts.load(self.folder)[1], [])

    def test_the_build_ends_with_every_reason_when_the_files_do_not_hold_together(self):
        before = texts.FOLDER
        self.change("nb.txt", "title.cable = Ta kabelen ut og inn\n", "")
        texts.FOLDER = self.folder
        try:
            with self.assertRaises(SystemExit) as ended:
                texts.languages()
        finally:
            texts.FOLDER = before
        self.assertIn("the language files do not hold together", str(ended.exception))
        self.assertIn("nb.txt: without a text for title.cable", str(ended.exception))


def strings_of(row: str) -> list[str]:
    """The texts of one row of the table made for the program, read back as C reads them."""
    found = []
    for literal in re.findall(r'"((?:[^"\\]|\\.)*)"', row):
        found.append(re.sub(r"\\(.)", r"\1", literal))
    return found


class WhatIsMade(unittest.TestCase):
    def test_the_pages_texts_are_the_files_and_are_written_with_the_first_127_signs_only(self):
        loaded = texts.languages()
        made = texts.texts_js(loaded)
        self.assertTrue(made.isascii())
        self.assertIn(".pragma library", made.splitlines()[1])
        listed = json.loads("[" + re.search(r"var languages = \[(.*?)\n\];", made, re.S).group(1) + "]")
        self.assertEqual(listed, [{"id": language.id, "name": language.name, "code": language.code, "flag": index}
                                  for index, language in enumerate(loaded)])
        all_texts = json.loads(re.search(r"var texts = (\{.*\n\});", made, re.S).group(1))
        self.assertEqual(list(all_texts), [language.id for language in loaded])
        for language in loaded:
            self.assertEqual(all_texts[language.id], {key: text for key, text in language.texts.items() if not key.startswith("tile.")})
        self.assertNotIn("tile.", made)                                                  # the tile's own lines are the program's, not the page's

    def test_the_programs_table_is_the_files(self):
        loaded = texts.languages()
        made = texts.texts_h(loaded)
        self.assertEqual(int(re.search(r"#define LANG_COUNT (\d+)", made).group(1)), len(loaded))
        ids = re.search(r"lang_ids\[LANG_COUNT\] = \{([^}]*)\}", made).group(1)
        self.assertEqual(strings_of(ids), [language.id for language in loaded])
        names = re.search(r"enum \{\n(.*?)\n    TEXT_COUNT\n\};", made, re.S).group(1).replace(",", "").split()
        self.assertEqual(names, [texts.name_in_c(key) for key in texts.FOR_THE_TILE])
        rows = re.findall(r"    \{ /\* ([a-z]{2}) \*/\n(.*?)\n    \},", made, re.S)
        self.assertEqual([letters for letters, _ in rows], [language.id for language in loaded])
        for (letters, row), language in zip(rows, loaded):
            self.assertEqual(strings_of(row), [language.texts[key] for key in texts.FOR_THE_TILE], letters)
        # No text is taken for anything but a text by the C compiler or by the one function it is handed to.
        for language in loaded:
            for key in texts.FOR_THE_TILE:
                self.assertNotIn("??", language.texts[key], (language.id, key))          # (three such signs in a row can mean another sign in C)
        face = (APP / "src" / "face.c").read_text(encoding="utf-8")
        self.assertIn('fmt(main_line, main_cap, "%s", text[', face)                      # handed on as a text, never as the form of a line
        self.assertIn('fmt(sub, sub_cap, "%s", text[second]);', face)

    def test_no_text_of_the_programs_table_holds_a_name_the_program_must_not_hold(self):
        """The program for the unit is searched for the names of functions it must never call (tests/test_app.py, FORBIDDEN),
        and one of those names is an everyday word: a text for the tile that had it in small letters would be taken for the
        function. Seen here first, with the language and the key, and not as a count that is one too high."""
        import package
        import test_app
        # And the tool that packs the program has a list of its own, of names that make a window or draw (package.py,
        # NO_SCREEN): three of its small letters in a row stand inside everyday words of several languages, and a line of
        # the tile with them would be refused at the packing, with a reason about windows (the reader of the page).
        self.assertIn("egl", package.NO_SCREEN)
        for language in texts.languages():
            for key in texts.FOR_THE_TILE:
                for name in [*test_app.FORBIDDEN, *package.NO_SCREEN]:
                    self.assertNotIn(name, language.texts[key], (language.id, key))

    def test_a_text_with_a_quote_a_backslash_or_a_percent_sign_comes_out_whole(self):
        folder = Path(tempfile.mkdtemp(prefix="ridge-lang-"))
        self.addCleanup(shutil.rmtree, folder, True)
        odd = 'Say "yes" 100% \\ and it\'s done'
        source = (texts.FOLDER / "en.txt").read_text(encoding="utf-8")
        (folder / "en.txt").write_bytes(re.sub(r"(?m)^tile\.full = .*$", lambda m: "tile.full = " + odd, source)
                                        .replace("button.done = Done", "button.done = " + odd).encode("utf-8"))
        loaded, found = texts.load(folder)
        self.assertEqual(found, [])
        row = re.search(r"    \{ /\* en \*/\n(.*?)\n    \},", texts.texts_h(loaded), re.S).group(1)
        self.assertEqual(strings_of(row)[texts.FOR_THE_TILE.index("tile.full")], odd)
        page = json.loads(re.search(r"var texts = (\{.*\n\});", texts.texts_js(loaded), re.S).group(1))
        self.assertEqual(page["en"]["button.done"], odd)

    def test_the_build_puts_what_is_made_beside_the_program(self):
        self.assertEqual(build.QML_FILES, ["main.qml", "Home.qml", "Tokens.js", "Texts.js", "flags.png"])
        for folder in ("unit", "standin"):
            where = build.OUT / folder
            if (where / "Texts.js").exists():
                self.assertEqual((where / "Texts.js").read_text(encoding="ascii"), texts.texts_js())
                self.assertEqual((where / "texts.h").read_text(encoding="utf-8"), texts.texts_h())
                self.assertEqual((where / "flags.png").read_bytes(), texts.flags_png())
        source = (APP / "build.py").read_text(encoding="utf-8")
        for who in ("build_unit", "build_pc", "build_pcgl", "build_standin"):               # every build that compiles src/face.c
            body = source[source.index(f"def {who}("):]
            self.assertIn("write_texts(folder)", body[:body.index("\ndef ", 1)], who)


def read_png(data: bytes) -> tuple[int, int, list[list[tuple[int, int, int, int]]]]:
    """Width, height and rows of a picture as app/flags.py writes one: eight bits, four numbers to a point, no line worked on."""
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    at, packed, head = 8, b"", None
    while at < len(data):
        length, kind = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + length]
        assert struct.unpack(">I", data[at + 8 + length:at + 12 + length])[0] == zlib.crc32(kind + body) & 0xFFFFFFFF, kind
        if kind == b"IHDR":
            head = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            packed += body
        at += 12 + length
    width, height, depth, colour, way, filtering, interlace = head
    assert (depth, colour, way, filtering, interlace) == (8, 6, 0, 0, 0)
    raw = zlib.decompress(packed)
    rows = []
    for y in range(height):
        line = raw[y * (1 + 4 * width):(y + 1) * (1 + 4 * width)]
        assert line[0] == 0
        rows.append([tuple(line[1 + 4 * x:5 + 4 * x]) for x in range(width)])
    return width, height, rows


class TheFlags(unittest.TestCase):
    def test_every_language_has_a_flag_and_the_picture_is_the_row_of_them(self):
        loaded = texts.languages()
        width, height, rows = read_png(texts.flags_png(loaded))
        self.assertEqual((width, height), (flags.W * len(loaded), flags.H))
        self.assertEqual((flags.W, flags.H), (48, 32))                                   # the design system's flag: never larger
        tokens = json.loads(re.search(r"var layout = (\{.*?\n\});", build.tokens_js(), re.S).group(1))
        self.assertEqual((tokens["flagW"], tokens["flagH"]), (flags.W, flags.H))
        for place, language in enumerate(loaded):
            drawn = flags.pixels(language.flag)
            for y in range(flags.H):
                self.assertEqual([point[:3] for point in rows[y][place * flags.W:(place + 1) * flags.W]], drawn[y], language.flag)
        self.assertEqual({point[3] for row in rows for point in row}, {255})             # nothing of it is see-through

    def test_each_flag_is_the_flag_it_is_meant_to_be(self):
        """A few points of each, by the countries' own descriptions: which colour stands where."""
        red, white, black = (200, 16, 46), (255, 255, 255), (0, 0, 0)

        def at(name, x, y):
            return flags.pixels(name)[y][x]
        # Crosses: the bar down stands nearer the hoist, the left edge.
        for name, ground, cross in (("dk", red, white), ("se", (0, 106, 167), (254, 204, 2)), ("fi", white, (0, 47, 108))):
            self.assertEqual(at(name, 2, 2), ground, name)
            self.assertEqual(at(name, 45, 29), ground, name)
            self.assertEqual(at(name, 16, 2), cross, name)                               # the bar down, a third of the way in
            self.assertEqual(at(name, 40, 16), cross, name)                              # the bar across, half way down
            self.assertEqual(at(name, 30, 2), ground, name)                              # and no bar down in the middle of the fly
        self.assertEqual((at("no", 2, 2), at("no", 12, 2), at("no", 16, 2), at("no", 40, 16), at("no", 40, 12)),
                         ((186, 12, 47), white, (0, 32, 91), (0, 32, 91), white))        # red, a blue cross with a white edge
        # Stripes across, from the top.
        self.assertEqual([at("de", 24, y) for y in (2, 16, 29)], [black, (221, 0, 0), (255, 204, 0)])
        self.assertEqual([at("nl", 24, y) for y in (2, 16, 29)], [(174, 28, 40), white, (33, 70, 139)])
        self.assertEqual([at("es", 24, y) for y in (2, 16, 29)], [(170, 21, 27), (241, 191, 0), (170, 21, 27)])
        self.assertEqual([at("es", 24, y) for y in (7, 8, 23, 24)], [(170, 21, 27), (241, 191, 0), (241, 191, 0), (170, 21, 27)])   # the yellow twice as high
        # Stripes down, from the hoist.
        self.assertEqual([at("fr", x, 16) for x in (2, 24, 45)], [(0, 85, 164), white, (239, 65, 53)])
        self.assertEqual([at("it", x, 16) for x in (2, 24, 45)], [(0, 146, 70), white, (206, 43, 55)])

    def test_the_flag_of_the_united_kingdom_has_its_red_slanting_cross_on_the_right_side_of_each_arm(self):
        """The broad white stands uppermost at the hoist: in the upper quarter at the left the red lies under the middle line of
        the slanting cross, in the lower quarter at the right over it; in the upper right left of it, in the lower left
        right of it. Asked of points one and a half points to each side of the middle line of each arm."""
        blue, red, white = flags.GB_BLUE, flags.GB_RED, (255, 255, 255)
        self.assertEqual(flags._gb_at(24, 16), red)                                      # the middle of the upright cross
        self.assertEqual((flags._gb_at(24, 2), flags._gb_at(2, 16)), (red, red))
        self.assertEqual((flags._gb_at(20.5, 2), flags._gb_at(2, 12.5)), (white, white))   # its white edge
        self.assertEqual((flags._gb_at(12, 2.5), flags._gb_at(36, 29.5)), (blue, blue))  # the ground between the arms
        long = (flags.W ** 2 + flags.H ** 2) ** 0.5
        across, down = flags.H / long, flags.W / long                                    # one step at a right angle to the falling line
        for (x, y), under_is_red in (((9.0, 6.0), True), ((39.0, 26.0), False)):         # on the falling line: upper left, lower right
            below = flags._gb_at(x - 1.2 * across, y + 1.2 * down)
            above = flags._gb_at(x + 1.2 * across, y - 1.2 * down)
            self.assertEqual((below, above), (red, white) if under_is_red else (white, red), (x, y))
        for (x, y), left_is_red in (((39.0, 6.0), True), ((9.0, 26.0), False)):          # on the rising line: upper right, lower left
            left = flags._gb_at(x - 1.2 * across, y - 1.2 * down)
            right = flags._gb_at(x + 1.2 * across, y + 1.2 * down)
            self.assertEqual((left, right), (red, white) if left_is_red else (white, red), (x, y))
        # Turned half round about its middle the flag is itself (and it is not its own picture in a mirror).
        drawn = flags.pixels("gb")
        for y in range(flags.H):
            for x in range(flags.W):
                self.assertEqual(drawn[y][x], drawn[flags.H - 1 - y][flags.W - 1 - x])
        self.assertNotEqual(drawn, [list(reversed(row)) for row in drawn])

    def test_a_flag_that_is_not_drawn_is_asked_for_by_no_file_and_given_to_nobody(self):
        with self.assertRaises(KeyError):
            flags.pixels("xx")
        with self.assertRaises(KeyError):
            flags.svg("xx")
        self.assertEqual(set(flags.NAMES), {"gb", "no", "se", "dk", "fi", "de", "nl", "fr", "it", "es"})

    def test_the_drawing_for_a_page_has_the_same_measures(self):
        for name in flags.NAMES:
            drawing = xml.etree.ElementTree.fromstring(flags.svg(name, "t"))
            self.assertEqual(drawing.get("viewBox"), f"0 0 {flags.W} {flags.H}", name)
        self.assertIn('id="flag-gb-a"', flags.svg("gb", "a"))                            # two of them on one page do not share a name
        self.assertIn('url(#flag-gb-a)', flags.svg("gb", "a"))
        # A flag of rectangles is said to a browser rectangle by rectangle, as it is drawn point by point.
        ground, layers = flags.RECTS["no"]
        self.assertEqual(flags.svg("no").count("<rect"), 1 + len(layers))


if __name__ == "__main__":
    unittest.main()
