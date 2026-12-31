# Building Ridge yourself

This page takes you from a fresh copy of the repository to a package you can put on a USB stick. You do not need a car to build Ridge or to run its tests: they run on a PC against a made-up head unit.

## What you need

- **A Windows PC.** The build makes test programs for the PC it runs on, and they are Windows programs. We build on Windows 11.
- **Python 3.10 or newer.** We use 3.14.
- **LLVM**: clang, lld-link, llvm-lib and llvm-objdump. We use version 23.1. The build looks in `C:\Program Files\LLVM\bin` and on the path. If yours is elsewhere, set `RIDGE_LLVM` to its `bin` folder.
- **The Python package PyQt5**, for the tests: they run the app's page in a Qt on the PC. `python -m pip install PyQt5` gets it. The build itself does not need it, but the whole check does not pass with those tests left out.

**Keep the repository in a short folder**, such as `C:\ridge`. The tests start the program with long command lines, and with the repository deep inside a user folder some of them no longer fit, and those tests fail. The limit is in the program, and only the tests' long command lines reach it: in a car the words are some forty characters.

That is all. There is no C library, no platform header and no third-party build kit. What the program shares with the head unit's system is declared in `app/src/os.h`, and the start-up code, the memory routines and the text formatter are in `app/rt/`.

## Build

From the top of the repository:

```
python app/build.py all
```

This makes four builds from the same sources, into `build/app/`:

| Build | What it is for |
|---|---|
| `unit` | The program for the head unit: 32-bit ARM, for any ARMv7-A processor |
| `pc` | The same program for the PC, so that it can be run and tested |
| `pcgl` | The PC program with the head unit's drawing code, for one test |
| `standin` | Everything as for the head unit, but running on the PC against a made-up head unit |

It also builds the small piece that runs inside the car's phone program, with test programs of its own.

The build checks its own result. It fails if the finished program holds anything the head unit's loader is known to refuse, a function that needs more than half a page of stack, or a floating-point instruction.

## Test

```
python app/check.py
```

This builds everything again, runs every test, and notes which program passed. It takes about a quarter of an hour on our PC. Windows of the test build open and close on the screen while it runs, and it prints its result at the end.

One test will be left out on your PC, and the check says so: `Passed, with 1 left out`. That test holds the names Ridge asks the car's own libraries for against copies of those libraries, and the copies are the car maker's files, which are not in this repository. Every other test has to run and pass. A group of tests that fails beside the others is run once more by itself, since some of them wait on times that a busy PC does not keep.

The program of release 0.10.0 passed 1,317 tests. The repository has two more since, tests of the check and of the package tool themselves. Most of them run the real program against the made-up head unit: a folder and a description that stand in for the unit's files, its running programs and their memory, its registry and its windows. A test can also make things go wrong there: a stick that is pulled, a write that is refused, a program that ends while it is being read.

To run one group while you work:

```
cd app
python -m unittest tests.test_standin_home
```

The made-up head unit shows that the program does what it should against a unit that behaves the way we think the unit behaves. It cannot show that the real unit behaves that way. Only a car can.

## The same program as the release

The build gives the same bytes from the same sources. The program inside release 0.10.0 has the SHA-256

```
5fc23ed7dd5f24255bbe97fde58c706d3df5ef819bbfa8b2910ac5f6e39af294
```

and `check.py` prints the sum of the program it tested when it passes. Built from the sources of the release with the same compiler version, yours should be that one. With another compiler version the bytes will differ.

## Make a package

```
python app/package.py                         show the package that would be made
python app/package.py --write --version XX    make it, with two letters of your own
```

`package.py` builds the program once more and refuses to write a package unless it is the very program that `check.py` tested. The package lands in `build/app/package/`.

Two things about a package matter to the car:

- **Its two letters.** The car remembers the letters of the last package it installed through this door, and skips a package that carries the same ones. `packages/ledger.json` records every pair we have used. A bare `--write` takes the next free pair of our own series, RA to RZ, and is refused on a PC where the check left a test out. So choose a pair of your own with `--version XX`, outside that series. We have only ever gone upward: whether the car takes letters that come before the ones it holds is not settled.
- **Its part number.** The car takes the package in as an update of its Gracenote database, and the package carries the part number of Volvo's own Gracenote update for our car. `python app/prepare.py --volvo FOLDER` reads Volvo's download for your market and labels the package to match it.

Read [Installing Ridge](install.md) before you install anything. It says what an install through this door costs.

## Put it on a stick

Copy the package to a FAT32 stick named the way Volvo's own file is, the part number followed by the two letters, in these two places. Here it is for a package with the letters XX:

```
31667039XX.vbf
Sensus Update SPA (Sensus Update SPA (Gracenote))\31667039XX.vbf
```

Then eject the stick, put it in again and check the copy before you go to the car:

```
cd tools/ihupack
python -m ihupack check-stick D:\31667039XX.vbf --against ..\..\build\app\package\ridge-0.10.0.vbf
python -m ihupack inspect D:\31667039XX.vbf
```

`inspect` lists every file the car would write and where. A sum taken straight after a copy can come from Windows' own cache, which is why the stick is taken out and put in first.

## If you change the program

We do not know whether the car's installer replaces files that are already there, and a program that is running cannot be replaced. So give a changed program its own identity before you install it, in `app/package.py` and `app/src/os.h`: the version, the name on the tile, the name of the program file and the package folder. Then it installs beside the release and not over it.

Run `check.py` after every change. `package.py` will not pack a program the tests have not passed.

## Bringing Ridge to another car

Ridge knows one build of the head unit's software, and this is where that knowledge lives:

| What | Where |
|---|---|
| The places in the car's phone program, and the checksum that says it is the build they belong to | `app/src/phone.h`, `app/src/phone.c` |
| The phone link's library: the stretches of instructions the piece is hooked into | `app/src/second.c`, `app/src/inside/` |
| The display unit's layers and registers | `app/src/planes.inc`, `app/src/plane2.inc` |

On another build Ridge changes nothing in the phone program. Bringing it to that build means reading that car first: copying its programs out with a version of Ridge that only reads, and finding the same places in them with the tools in `tools/`. That is how this car was done, and [How the work is done](method.md) and [the timeline](timeline.md) tell how it went. If you want to try, open an issue first and tell us the model, the model year and the software version.
