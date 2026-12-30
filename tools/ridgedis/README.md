# ridgedis

Reads the machine code of programs and libraries copied from the head unit: what a function does, who calls it, where a text or a number is used. Python 3.10 or newer. The instructions themselves are decoded by the Python package `capstone` (from PyPI; installed on 2026-12-27 under decision D-065); everything else is our own. It reads only and writes nothing.

**Status (2026-12-27): tested on a library made up in its tests, in all three forms. Used on the copies of T-0010 from the car the same day.**

It grew out of a script used in the working sessions of 2026-12-27 and was made a tool of its own when the copies of T-0010 came: most of them could not be opened by the script.

## Three kinds of copy

| Kind | Where it comes from | How it is read |
|---|---|---|
| A file | A program or library that lies as a file on the unit (`tree` and `file` in a plan) | By its header: where each part lies in the file. |
| A copy of memory with its header | A library the unit loaded from a file (`memory` and `loaded` in a plan) | By its header, with every part at the place it is loaded. |
| A copy of memory without a header | A program inside the unit's system image. Such a program cannot be opened as a file, and in memory it keeps no header. | By what things look like, see below. |

A copy of memory is named `NAME-PROGRAM-at-ADDRESS-for-SIZE.bin` by the program that made it. The address in the name is where the copy begins; every address the tool prints is the address in the running program.

## What is found without a header

- **The exported names.** The list of names says what the library itself is called. The tool looks for a text that ends as a library's name does and then for a list that points at it, and takes the one with the most names.
- **The function table**, if the copy holds one: a row of at least twelve pairs, each the start of a function inside the copy and its length, rising and never overlapping. The system library has it; the libraries of the phone picture do not.
- **Otherwise, where functions open.** This compiler opens a function that calls others in one of two ways (the return address is saved first, alone or after the stack's place is put aside). Each opening starts a function that lasts to the next. A function that calls nothing has no opening and is counted with the one before it, so a length is an upper bound and a "function" can hold a small one at its end. Only ARM code is looked for.
- **What is imported is not named**: only a header says that. A call into another library goes through a slot that the loader has filled with an address, and that address is explained from what lies beside the copy (next section).
- Pages of nothing but zeros are counted by `info`. In a copy of memory they are most often pages the unit would not let be read.

## The world beside a copy

Addresses outside the copy get names from two things in the same run: the other copies of memory in the same folder (with their exported names where those are found), and the run's `report.txt`, which lists every library of every program with its address and size. A library inside the system image lies at the same address in every program, so a copy made from another program serves as well. `coredll.dll+0x1234` means: known by place only.

## Use

```
cd tools\ridgedis
python -m ridgedis FILE info                    what kind of copy it is, its parts, and what was found in it
python -m ridgedis FILE exports [PART ...]      exported names and their addresses
python -m ridgedis FILE imports [PART ...]      imported names and the addresses of their slots (needs a header)
python -m ridgedis FILE strings [PART ...]      readable texts and their addresses (PART: any case)
python -m ridgedis FILE func WHERE [MORE]       the function at WHERE (an address in hex, or part of an exported name)
python -m ridgedis FILE at ADDRESS COUNT [arm|thumb]   COUNT instructions from ADDRESS, whatever the function table says
python -m ridgedis FILE words ADDRESS COUNT     COUNT 32-bit words from ADDRESS, each explained if it can be
python -m ridgedis FILE refs WHAT [...]         where an address is used: an address in hex, or part of an import, an export or a text
python -m ridgedis FILE callers WHAT [...]      who calls a function: an address in hex, or part of an export or an import
python -m unittest discover -s tests            20 tests
```

`refs` finds three ways of making an address: a word that holds it (and then the instructions that load that word), and a pair of instructions that puts its two halves in a register, in either instruction set. `callers` finds branches with a fixed target in either instruction set; a call through a register is not found that way, look for the address with `refs`.

Where a number such as a picture's height is used is a question for `tools/ridgescan` (`uses`, `sites`); this tool is for reading the code around the place.

## Rules

The copies from the car are the car maker's software and stay in the git-ignored `private/` folder (rule 7). What is learnt from them is written in our own words in `docs/vehicle/`; no listing of their code is kept in the repository.
