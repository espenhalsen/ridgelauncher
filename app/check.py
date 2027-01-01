# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Build everything, run every test, and note which program passed.

    python app/check.py

The note is build/app/tested.json: the SHA-256 of the program for the unit
that the tests were run with. app/package.py reads it and will not write a
package for a stick unless the program it has just built is that very one.
The build gives the same bytes from the same sources, so "the same program"
can be checked exactly.

Every test is run and all of them have to pass in this one run; none is left
out but the few that need the car's own files, where this PC has no copies of
them (the paragraph after the next says which). From 2026-12-29 the tests
against the made-up unit are run several at a time, each small group in a
process of its own (every such test makes a unit of its own in a folder of its
own, so they do not meet); so are, from version 1.0, the tests that draw every
page in every language (tests/test_qml_fit.py); the other tests run one after
another beside them, as before. Run one after another the whole took
some fifty minutes; side by side it takes about a quarter of that. A group in
which a test fails is run once more by itself when the others are done: a
test that passes then failed for the load on this PC and not for the program,
and the run says so and notes it. A test that fails by itself fails the check.

A few tests cannot run on a PC that has no copies of the car's own files,
which are never in the repository. One holds the names the program asks the
car's libraries for against what those libraries export. From version 1.0
others draw every page in every language with the car's own type, and ask
that type for every letter the languages are written with. Where such a test
is left out, for one of those two reasons and no other, the check passes, and
says in its last lines and in its note which tests were left out. A test that
is left out for any other reason fails the check, and the run names it and
the reason it gave. On the PC a release is made on the copies are there, and
nothing is left out.

Windows of the test build open and close on the screen while it runs.
"""
from __future__ import annotations

import ast
import concurrent.futures
import datetime
import hashlib
import json
import re
import subprocess
import sys
import time
from pathlib import Path

APP = Path(__file__).resolve().parent
REPO = APP.parent
sys.path.insert(0, str(APP))

import build  # noqa: E402

NOTE = build.OUT / "tested.json"
TESTS = APP / "tests"
WORKERS = 6          # groups of tests run side by side (this PC has fourteen processors; a made-up unit mostly waits)
GROUP = 12           # the most tests of one class in a group: the longest group bounds how long the whole takes
#: The modules whose tests each make a unit, or a phone program, of their own, and the one whose classes each draw every
#: page in every language in a Qt of their own: only these are run side by side.
SIDE_BY_SIDE = ("test_standin", "test_second", "test_qml_fit")
#: The two reasons for which a test may be left out and the check still pass: this PC has no copies of the car's own
#: libraries, or none of the car's own type, which are never in the repository. A test says exactly one of these when it
#: leaves itself out (tests/test_standin_face.py; tests/test_qml_fit.py). A test that is left out for any other reason
#: fails the check.
WITHOUT_THE_CARS_FILES = "the copies of the unit's libraries are not on this PC"
WITHOUT_THE_CARS_TYPE = "the copy of the car's own type file is not on this PC"
FOR_WANT_OF = (WITHOUT_THE_CARS_FILES, WITHOUT_THE_CARS_TYPE)
LEFT_OUT = "left out for want of the car's own files"   # the note's word for the tests that were


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def state(image: Path) -> tuple[str, str]:
    """("tested", "untested" or "different", a sentence about it) for a program that has just been built."""
    if not NOTE.exists():
        return "untested", "no test run is on record: run python app/check.py"
    try:
        note = json.loads(NOTE.read_text(encoding="utf-8"))
        recorded = note["sha256"]
    except (ValueError, KeyError, TypeError):
        return "untested", f"{NOTE.name} cannot be read: run python app/check.py"
    if recorded != sha256(image):
        return "different", (f"the program is not the one that passed the tests on {note.get('when', '?')} "
                             "(the sources have changed since): run python app/check.py")
    # The files of the program's picture go into the package beside the program, and are noted with it.
    for name, noted in sorted(note.get("picture", {}).items()):
        beside = image.parent / name
        if not beside.exists() or sha256(beside) != noted:
            return "different", (f"{name} is not the one that passed the tests on {note.get('when', '?')}: "
                                 "run python app/check.py")
    if set(note.get("picture", {})) != set(build.QML_FILES):
        return "untested", "the note of the last test run does not name the files of the program's picture: run python app/check.py"
    out = note.get(LEFT_OUT, [])
    return "tested", (f"this program passed {note.get('tests', '?')} tests on {note.get('when', '?')}"
                      + (f", with {len(out)} left out for want of the car's own files" if out else ""))


def every_test() -> list[str]:
    """The full name of every test, as looking through the tests' folder finds them. A module that cannot be read shows
    here as a test of its own that fails, and is run (and fails) like any other."""
    code = ("import sys, unittest\n"
            "def walk(suite):\n"
            "    for item in suite:\n"
            "        if isinstance(item, unittest.TestSuite):\n"
            "            yield from walk(item)\n"
            "        else:\n"
            "            yield item.id()\n"
            "print('\\n'.join(walk(unittest.defaultTestLoader.discover(sys.argv[1]))))\n")
    found = subprocess.run([sys.executable, "-c", code, str(TESTS)], capture_output=True, text=True, cwd=REPO)
    if found.returncode != 0:
        raise SystemExit("the tests could not be listed:\n" + found.stderr[-3000:])
    return [line.strip() for line in found.stdout.splitlines() if line.strip()]


def groups(names: list[str]) -> list[tuple[str, list[str]]]:
    """(what to call it, the -k patterns that pick exactly its tests). One group for everything that is not run side by
    side, by its modules' names; and for the rest, each class in groups of GROUP tests at most, each test by its full name."""
    beside, rest, out = {}, set(), []
    for name in names:
        module = name.split(".", 1)[0]
        if module.startswith(SIDE_BY_SIDE):
            beside.setdefault(name.rsplit(".", 1)[0], []).append(name)
        else:
            rest.add(module)
    if rest:
        out.append(("the tests that run one after another (" + ", ".join(sorted(rest)) + ")", [module + "." for module in sorted(rest)]))
    for where, tests in sorted(beside.items(), key=lambda item: -len(item[1])):
        for at in range(0, len(tests), GROUP):
            part = tests[at:at + GROUP]
            out.append((where + (f" [{at // GROUP + 1}]" if len(tests) > GROUP else ""), ["*" + name for name in part]))  # "*": the whole name, not a part of one
    return out


def left_out(said: str) -> list[tuple[str, str]]:
    """(the test, the reason it gave) for every test the test runner says it left out, when it was asked to name each
    test as it ran (-v). A test with a text of its own is named on one line and judged on the next."""
    found, last = [], ""
    for line in said.splitlines():
        named = re.match(r"(\w+) \(([\w.]+)\)", line)
        if named:
            last = named.group(2) if named.group(2).endswith("." + named.group(1)) else named.group(2) + "." + named.group(1)
        skipped = re.search(r" \.\.\. skipped (.+)$", line)
        if skipped:
            try:
                reason = str(ast.literal_eval(skipped.group(1)))
            except (ValueError, SyntaxError):
                reason = skipped.group(1)
            found.append((last, reason))
    return found


def only_the_cars_files(why: list[tuple[str, str]], count: int) -> bool:
    """Whether everything a group left out was left out for want of the car's own files: every one that the runner
    counted is named, and every one gives that reason and no other."""
    return count > 0 and len(why) == count and all(reason in FOR_WANT_OF for _, reason in why)


def run_group(patterns: list[str]) -> tuple[bool, int, float, str, list[str]]:
    """(all passed and none left out but for want of the car's own files, how many ran, seconds, the end of what it
    said, the tests that were left out for that want)."""
    began = time.time()
    command = [sys.executable, "-m", "unittest", "discover", "-s", str(TESTS)]
    for pattern in patterns:
        command += ["-k", pattern]
    done = subprocess.run(command, capture_output=True, text=True, cwd=REPO)
    lines = done.stderr.strip().splitlines()
    ran = next((int(m.group(1)) for line in reversed(lines) for m in [re.match(r"Ran (\d+) tests? in ", line)] if m), 0)
    last = lines[-1] if lines else ""
    good, out = done.returncode == 0 and last.startswith("OK"), []
    if good and "skipped" in last:
        # Something was left out. The group is run once more with every test named, to hear why: only the tests that
        # need the car's own files may be left out, and only where every one that was left out says so.
        named = subprocess.run(command[:4] + ["-v"] + command[4:], capture_output=True, text=True, cwd=REPO)
        why, count = left_out(named.stderr), re.search(r"skipped=(\d+)", last)
        good = named.returncode == 0 and only_the_cars_files(why, int(count.group(1)) if count else 0)
        out = [name for name, _ in why] if good else []
        if not good:
            # Said in so many words: the runner's own last line says "OK", and whoever reads it has to be told what was wrong.
            other = [f"{name}: {reason}" for name, reason in why if reason not in FOR_WANT_OF]
            said = ("left out for another reason than the want of the car's own files:\n  " + "\n  ".join(other) if other
                    else "something was left out, and the runner did not name every test that was")
            return good, ran, time.time() - began, done.stderr[-5000:] + "\n" + said + "\n", out
    return good, ran, time.time() - began, done.stderr[-6000:], out


def run_tests() -> tuple[bool, int, list[str], list[str]]:
    """Every test, once. (all passed, how many ran, the groups that passed only when run by themselves, the tests that
    were left out for want of the car's own files)."""
    names = every_test()
    work = groups(names)
    print(f"{len(names)} tests in {len(work)} groups, {WORKERS} at a time", flush=True)
    began, results = time.time(), {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=WORKERS) as pool:
        waiting = {pool.submit(run_group, patterns): what for what, patterns in work}
        for done in concurrent.futures.as_completed(waiting):
            what = waiting[done]
            results[what] = done.result()
            good, ran, seconds = results[what][:3]
            print(f"  {'passed' if good else 'FAILED'}  {ran:4d} tests  {seconds:6.0f} s  {what}", flush=True)
    alone = []
    for what, patterns in work:
        if results[what][0]:
            continue
        # Once more, with nothing else running: a test that fails under load and passes alone says something about
        # this PC under load, not about the program. One that fails alone fails the check.
        again = run_group(patterns)
        print(f"  by itself: {'passed' if again[0] else 'FAILED'}  {again[1]:4d} tests  {again[2]:6.0f} s  {what}", flush=True)
        if again[0]:
            alone.append(what)
            sys.stdout.write("  what it said when it failed beside the others:\n" + results[what][3][-2500:] + "\n")
            results[what] = again
        else:
            sys.stdout.write(again[3])
    ran = sum(result[1] for result in results.values())
    good = all(result[0] for result in results.values())
    out = sorted(name for result in results.values() for name in result[4])
    print(f"Ran {ran} tests in {time.time() - began:.0f} s" + (f"; {len(alone)} groups passed only when run by themselves" if alone else ""), flush=True)
    if ran != len(names):
        print(f"{len(names)} tests were found and {ran} were run: the groups do not add up to the whole. Nothing is noted.")
        good = False
    return good, ran, alone, out


def main() -> int:
    NOTE.unlink(missing_ok=True)                 # whatever happens below, an old note must not outlive it
    tools = build.llvm()
    build.build_piece_image(tools)               # first: the unit's program carries the piece
    # The unit's program, before any program of the tests is built. It is built once more when they all are, from the
    # sources as they are then, and has to be these same bytes: a source that changes while the builds run is in the
    # program the tests run or in the unit's, and not in both (the ninth reader of 2026-12-31, finding 4: the made-up
    # unit's program was built some builds before the unit's, and only the unit's was held across the tests).
    before = build.build_unit(tools).read_bytes()
    build.build_pc(tools)
    build.build_pcgl(tools)
    build.build_standin(tools)
    build.build_piece(tools)                     # the piece for the car's phone program: its logic, as a test program for this PC
    build.build_second_test(tools)               # and the part that places it, with a made-up phone program around it
    build.build_face2_test(tools)                # the face's part of the second picture, with everything around it made up
    build.build_plane2_test(tools)               # the driver display's plane, with a made-up display driver
    build.build_piece_image(tools)               # (the piece once more: its test program above was built from the sources as they are now)
    image = build.build_unit(tools)
    first = image.read_bytes()                   # the program the tests below run beside; the file itself is rebuilt later
    if first != before:
        print("\nThe program built after the programs of the tests is not the one built before them: a source changed while "
              "the builds ran, or the build does not give the same bytes twice. Nothing was noted.")
        return 1
    # The files of the program's picture. The tests draw the ones in the made-up unit's folder; a package takes the ones in
    # the unit's folder. Both folders are made by one function from the same sources, a moment apart: they have to hold the
    # same five files now, and the unit's folder the same five still when the tests have run. (Until version 1.0 the note
    # took the sums of the unit's folder as it was built after the tests, and only the program was compared across the
    # run: a source of the page that changed while the tests ran, a text or a line of the QML, went into the note as
    # tested with no test having drawn it. Found by the reader of the page on 2026-12-31.)
    drawn = {name: sha256(build.OUT / "standin" / name) for name in build.QML_FILES}
    if {name: sha256(image.parent / name) for name in build.QML_FILES} != drawn:
        print("\nThe files of the program's picture in the unit's folder are not the ones the tests are about to draw: a source "
              "of the page changed between the two builds. Nothing was noted.")
        return 1
    good, ran, alone, out = run_tests()
    if not good:
        print("\nThe tests did not all run and pass. Nothing was noted, and no package can be written for a stick.")
        return 1
    build.build_piece_image(tools)
    if build.build_unit(tools).read_bytes() != first:
        print("\nThe program built after the tests is not the one built before them: the sources changed while "
              "the tests ran, or the build does not give the same bytes twice. Nothing was noted.")
        return 1
    if {name: sha256(image.parent / name) for name in build.QML_FILES} != drawn:
        print("\nThe files of the program's picture built after the tests are not the ones the tests drew: a source of the "
              "page changed while the tests ran. Nothing was noted.")
        return 1
    note = {"sha256": hashlib.sha256(first).hexdigest(), "tests": ran,
            "when": datetime.datetime.now().astimezone().isoformat(timespec="seconds"),
            "picture": drawn}
    if alone:
        note["passed only when run by themselves"] = alone
    if out:
        note[LEFT_OUT] = out
    NOTE.write_text(json.dumps(note, indent=1) + "\n", encoding="utf-8")
    print(f"\nPassed{', with ' + str(len(out)) + ' left out' if out else ''}. Noted in {NOTE}:\n"
          f"  program sha256 {note['sha256']}\n  {note['tests']} tests, {note['when']}")
    if out:
        print("  left out, because this PC has no copies of the car's own files (its libraries, its type: they are never in the "
              "repository):\n    " + "\n    ".join(out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
