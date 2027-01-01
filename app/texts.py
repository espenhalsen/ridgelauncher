# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""The texts a driver sees, in every language the program carries (from version 1.0).

One file for each language, in app/lang: en.txt, nb.txt and so on. The file's name is the
language's id: two small letters. It is what the program keeps as the driver's choice
(app/src/home.c) and what the page says to the program when a language is chosen
(app/qml/Home.qml: "lang" and the id, one word of small letters).

A file is plain text in UTF-8, one line for each text:

    # a line that begins with this sign is for whoever reads the file (only such a line: a sign
    # of this kind further in is part of the text)
    name = Norsk                    the language's own name, as the list shows it
    code = NO                       two capital letters, for the button
    flag = no                       which flag stands beside it (app/flags.py draws them)

    title.connect = Koble til telefonen
    ...

English (en.txt) is the source. Every other file has to have exactly its keys, each once, each
with a text; where one has not, nothing is built, and the build says which line of which file.
A text is one line of the letters of Western Europe (the range the Norwegian letters lie in,
which the car's own type has been seen to draw), with no sign that only a typesetter has.

From these files the build makes what the program reads (app/build.py), as it makes the colours
and sizes from the design system's tokens:

    Texts.js     for the page, beside its other files: every language's texts, and the list of
                 languages in the order the chooser shows them (English first, the others by
                 their own names).
    texts.h      for the program itself: the two lines of text it gives the car for the tile.
    flags.png    the flags, side by side in the order of the list.

A new language is a new file here and, where app/flags.py has not got it, a flag there. The page's
list holds ten as it is drawn, which is what version 1.0 has; an eleventh is refused until the list
has been drawn anew.

    python texts.py            say what the files hold, and whether they hold together
"""
from __future__ import annotations

import json
import re
import sys
from dataclasses import dataclass
from pathlib import Path

APP = Path(__file__).resolve().parent
FOLDER = APP / "lang"
SOURCE = "en"

sys.path.insert(0, str(APP))
import flags  # noqa: E402

#: What every file says of itself before its texts.
HEAD = ("name", "code", "flag")

#: The texts the program itself needs, for the tile's two lines (app/src/face.c): the upper line is the page's own title
#: for where things stand, the lower one a line written for the tile. In this order they are numbered in texts.h.
FOR_THE_TILE = ("title.connect", "title.cable", "title.off", "title.paused", "title.unknown_car", "title.next_drive", "title.stick",
                "state.connected", "tile.full", "tile.map", "tile.cable_full", "tile.cable_map", "tile.off", "tile.paused",
                "tile.next_drive", "tile.unknown_car", "tile.ready", "tile.map_only_connected", "tile.stick")
#: The car is handed each of the tile's lines in a field of the program's own (app/src/face.c, refresh): so many bytes,
#: the nought at the end counted. A text that does not fit would be cut in the middle of a word, or of a letter.
TILE_UPPER_BYTES, TILE_LOWER_BYTES = 96, 160
#: And how many letters a line of the tile may have. How the car draws a line that is longer than its room is not
#: known; this keeps every language near the Norwegian lines of version 0.10, the longest of which has 35 letters.
TILE_LETTERS = 44

#: How many languages the page's list holds as it is drawn: two columns of five, between the band the car writes in and the
#: button (app/qml/Home.qml; the design of version 1.0, section 2).
MOST = 10

#: The letters a text may be written with: from the space to the last letter of the range the Norwegian letters lie in,
#: without the two that cannot be seen (a space that does not break, and a hyphen that is only shown at a line's end).
ALLOWED = re.compile(r"^[\u0020-\u007e\u00a1-\u00ac\u00ae-\u00ff]+$")
KEY = re.compile(r"^[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)*$")
#: Signs that begin mark-up. A text item of the page leaves it to Qt whether a text is plain, and a text with a tag in it
#: would be drawn as marked-up text, its tag unseen; how the car draws such a line on the tile is not known either. No text
#: needs them.
MARK_UP = re.compile(r"[<>&]")


@dataclass
class Language:
    id: str                 # two small letters: the file's name
    name: str               # the language's own name
    code: str               # two capital letters for the button
    flag: str               # the flag beside it, by app/flags.py's name for it
    texts: dict             # key -> text, in the order of the file
    path: Path


def read(path: Path) -> tuple[Language, list[str]]:
    """One file, and everything that is wrong with it as it stands by itself."""
    found: list[str] = []
    head: dict[str, str] = {}
    texts: dict[str, str] = {}
    where = path.name
    try:
        lines = path.read_text(encoding="utf-8-sig").splitlines()   # (the mark some editors put at a file's head is passed over)
    except UnicodeDecodeError:
        return Language(path.stem, "", "", "", {}, path), [f"{where}: the file is not written in UTF-8"]
    for number, line in enumerate(lines, 1):
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        if " = " not in line:
            found.append(f"{where}, line {number}: no ' = ' between a key and its text")
            continue
        key, text = line.split(" = ", 1)
        key, text = key.strip(), text.strip()
        if not KEY.match(key):
            found.append(f"{where}, line {number}: '{key}' is no key (small letters, digits and _, in parts with a full stop between)")
            continue
        if key in head or key in texts:
            found.append(f"{where}, line {number}: the key '{key}' stands twice")
            continue
        if not text:
            found.append(f"{where}, line {number}: '{key}' has no text")
            continue
        if not ALLOWED.match(text):
            odd = sorted({"U+%04X" % ord(c) for c in text if not ALLOWED.match(c)})
            found.append(f"{where}, line {number}: '{key}' has a sign outside the letters of Western Europe ({', '.join(odd)})")
            continue
        if "  " in text:
            found.append(f"{where}, line {number}: '{key}' has two spaces in a row")
        if MARK_UP.search(text):
            found.append(f"{where}, line {number}: '{key}' has one of the signs < > &, which the car's Qt may take for mark-up and not draw")
            continue
        (head if key in HEAD else texts)[key] = text
    for key in HEAD:
        if key not in head:
            found.append(f"{where}: the file does not say its '{key}'")
    if not re.fullmatch(r"[a-z]{2}", path.stem):
        found.append(f"{where}: a language file is named by two small letters")
    if "code" in head and not re.fullmatch(r"[A-Z]{2}", head["code"]):
        found.append(f"{where}: the code '{head['code']}' is not two capital letters")
    if "flag" in head and head["flag"] not in flags.NAMES:
        found.append(f"{where}: no flag is drawn for '{head['flag']}' (app/flags.py has {', '.join(flags.NAMES)})")
    return Language(path.stem, head.get("name", ""), head.get("code", ""), head.get("flag", ""), texts, path), found


def load(folder: Path | None = None) -> tuple[list[Language], list[str]]:
    """Every language in the order the chooser shows them, and everything that keeps the files from being built from."""
    folder = FOLDER if folder is None else folder
    found: list[str] = []
    languages: list[Language] = []
    for path in sorted(folder.glob("*.txt")):
        language, wrong = read(path)
        languages.append(language)
        found += wrong
    source = next((language for language in languages if language.id == SOURCE), None)
    if source is None:
        return languages, found + [f"{folder.name}: the source of the texts, {SOURCE}.txt, is not there"]
    for language in languages:
        missing = [key for key in source.texts if key not in language.texts]
        extra = [key for key in language.texts if key not in source.texts]
        if missing:
            found.append(f"{language.path.name}: without a text for {', '.join(missing)}")
        if extra:
            found.append(f"{language.path.name}: with a key that {SOURCE}.txt has not got: {', '.join(extra)}")
        # A number in a text of the source stands in every language's text for it, and no other does: a number is a
        # measure or a count, never a word to translate.
        for key, text in language.texts.items():
            if key in source.texts and sorted(re.findall(r"\d+", text)) != sorted(re.findall(r"\d+", source.texts[key])):
                found.append(f"{language.path.name}: '{key}' has other numbers than the text of {SOURCE}.txt has")
        for key in FOR_THE_TILE:
            text = language.texts.get(key, "")
            upper = not key.startswith("tile.")
            room = TILE_UPPER_BYTES if upper else TILE_LOWER_BYTES
            if len(text.encode("utf-8")) + 1 > room:
                found.append(f"{language.path.name}: '{key}' is longer than the {room} bytes the tile's line is handed to the car in")
            elif len(text) > TILE_LETTERS:
                found.append(f"{language.path.name}: '{key}' has {len(text)} letters, and a line of the tile has {TILE_LETTERS} at most")
    for key in FOR_THE_TILE:
        if key not in source.texts:
            found.append(f"{SOURCE}.txt: without '{key}', which the program needs for the tile")
    for what in ("name", "code"):
        seen: dict[str, str] = {}
        for language in languages:
            value = getattr(language, what)
            if value and value in seen:
                found.append(f"{language.path.name}: the {what} '{value}' is the one {seen[value]} has")
            seen.setdefault(value, language.path.name)
    if len(languages) > MOST:
        found.append(f"there are {len(languages)} languages, and the page's list holds {MOST} as it is drawn (two columns of five): "
                     "an eleventh needs the list drawn anew")
    # English first; the others by their own names, as a reader of each would look for it.
    languages.sort(key=lambda language: (language.id != SOURCE, language.name.casefold(), language.id))
    return languages, found


def languages() -> list[Language]:
    """The languages, or the end of the build with every reason why not."""
    loaded, found = load()
    if found:
        sys.exit("the language files do not hold together:\n  " + "\n  ".join(found))
    return loaded


def texts_js(loaded: list[Language] | None = None) -> str:
    """Every language's texts as a JavaScript library for the program's QML, written with the letters of the first 127
    signs only (a letter outside them stands as its number), so that nothing rests on how the car's Qt reads a file."""
    loaded = languages() if loaded is None else loaded
    listed = [{"id": language.id, "name": language.name, "code": language.code, "flag": index}
              for index, language in enumerate(loaded)]
    lines = ["// Made by app/build.py from app/lang. Do not edit.", ".pragma library", "",
             "// The languages in the order the chooser shows them. \"flag\" is the place of the language's flag in flags.png.",
             "var languages = ["]
    lines += ["    " + json.dumps(entry, ensure_ascii=True) + ("," if entry is not listed[-1] else "") for entry in listed]
    lines += ["];", "", "var texts = {"]
    for language in loaded:
        page = {key: text for key, text in language.texts.items() if not key.startswith("tile.")}
        body = json.dumps(page, ensure_ascii=True, indent=4).replace("\n", "\n    ")
        lines.append(f'    "{language.id}": {body}' + ("," if language is not loaded[-1] else ""))
    lines += ["};", ""]
    return "\n".join(lines)


def c_text(text: str) -> str:
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def name_in_c(key: str) -> str:
    return "TEXT_" + key.upper().replace(".", "_")


def texts_h(loaded: list[Language] | None = None) -> str:
    """The texts the program itself gives the car, as C: one row for each language, in the order of the chooser's list."""
    loaded = languages() if loaded is None else loaded
    lines = ["/* Made by app/build.py from app/lang. Do not edit. */", "#ifndef RIDGE_TEXTS_H", "#define RIDGE_TEXTS_H", "",
             f"#define LANG_COUNT {len(loaded)}",
             "/* The languages by their two letters, in the order of the page's list. The first is the one a program speaks",
             " * that has been told nothing. */",
             "static const char *const lang_ids[LANG_COUNT] = {" + ", ".join(f'"{language.id}"' for language in loaded) + "};", "",
             "enum {"]
    lines += [f"    {name_in_c(key)}," for key in FOR_THE_TILE]
    lines += ["    TEXT_COUNT", "};", "", "static const char *const lang_texts[LANG_COUNT][TEXT_COUNT] = {"]
    for language in loaded:
        lines.append(f"    {{ /* {language.id} */")
        lines += [f"        {c_text(language.texts[key])}," for key in FOR_THE_TILE]
        lines.append("    },")
    lines += ["};", "", "#endif", ""]
    return "\n".join(lines)


def flags_png(loaded: list[Language] | None = None) -> bytes:
    loaded = languages() if loaded is None else loaded
    return flags.sheet([language.flag for language in loaded])


def main() -> int:
    loaded, found = load()
    for language in loaded:
        print(f"{language.id}  {language.code}  {language.flag}  {language.name}: {len(language.texts)} texts")
    for line in found:
        print("PROBLEM:", line)
    if not found:
        print(f"The {len(loaded)} files hold together: each has the {len(loaded[0].texts)} keys of {SOURCE}.txt.")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
