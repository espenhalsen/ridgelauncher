# ridgescan

Reads and analyses what Ridgelauncher brings back from the head unit. Python 3.10 or newer, standard library only.

**Status (2026-12-27): tested on made-up data, on output of the app's PC build, and on whole runs of version 0.2 against the app's stand-in for the unit. From the car it has read the seven-line log of the first run (T-0006) and the whole copies of the second and third runs (T-0007, cut short; T-0008, run to its end).**

Copy the output folder from the stick (`RIDGE\out\<date-time>`) into the git-ignored `private\` folder first. It holds Volvo's software and data about the car, which never go into the repository (rules 7 and 8).

```
cd tools\ridgescan
python -m ridgescan runs    <stick>       every start on the stick, in order, and how each one ended
python -m ridgescan check   <folder>      is the copy complete and correct?
python -m ridgescan map     <folder>      what the unit said about every program's addresses
python -m ridgescan written <folder> [2026-12-25]   what was last written when, from the list of all files
python -m ridgescan summary <folder>      the facts from the report, without anything that identifies the car
python -m ridgescan sites   <folder>      are the places that fix the picture size there?
python -m ridgescan programs <folder>     what do the unit's own programs look like?
python -m ridgescan exports <folder> coredll.dll ..\..\app\src\os_api.inc
                                          which of the functions our app asks for does the unit's library have?
python -m ridgescan uses    <file> 480 748 0x70818      where does a program use these numbers?
python -m unittest discover -s tests      46 tests
```

## runs

From version 0.2 the program shows nothing on the unit's screen, so what happened at each touch of the tile can only be read from the stick. Every start leaves a folder below `RIDGE\out` with its log. A piece of work also leaves `work.txt` when it begins and `ended.txt` when it reaches an end by itself (`done`, `stopped`, `failed`, `left behind`, `not started`). `runs` takes the stick, its `RIDGE` folder or `RIDGE\out`, puts the folders in the order of the unit's clock, and says for each one what it was:

- a start that did no work itself: how it was started (the arguments the car's interface gave it), which start on the stick it was, whether it started a second copy of the program and saw it, or why it started nothing;
- a piece of work: how it ended, or that it **did not reach an end** (no `ended.txt`: the program was ended from outside, the unit went down, or the stick was pulled), with the last line of its log, which says where it stood.

Words in capitals are the things to look at first: a second copy that could not be started or gave no sign, work that began and did not end, window questions that did not finish, a proof read that failed, and `CHANGED BY READING?` when the number of pages in use in another program was not the same after an image was read as before.

## check

First it prints what `ridge.log` says about the run as a whole: how the work of that folder ended, the sentences the program showed, the result of every self-check, and system functions that were not found. If the log went on in `ridge-2.log` because the first file stopped taking lines, the files are read as one and that is said; lines that waited in memory from an earlier piece of work without a folder are not taken for this one's; and a line saying that the work showed no sign of life is brought forward. A self-check with anything wrong means the unit did not run the program reliably, and nothing else is trusted until that is understood.

Then it compares every copied file and memory image with the size and CRC-32 the unit wrote into `files.tsv` while copying. A mismatch means the stick or the copy is damaged and the item cannot be trusted. It also counts what was not copied, by reason, and lists memory images that may be incomplete: ones where more memory followed right after (`more-follows`), and ones where most pages could not be read.

From version 0.2 `check` also understands the run's own new files and lines: the row for `memory-map.tsv` is checked by the file's length; `have-the-file`, `left-alone`, `proof-read-failed`, `answers-not-trusted` and `left-out-after-a-cut-run` are counted with the other reasons something was not copied; an image whose reading was given up on the way is listed as doubtful. On a folder that holds only a log (a start that did no work) it prints what the log says and compares nothing.

## map

Reads `memory-map.tsv`, in which the program wrote what the unit's system said about every stretch of every program's addresses, without reading any of it. The rules for reading other programs' memory (decision D-053) were written from public pages about the platform; this is what the unit itself says. It prints every kind of answer (state, kind of access, marks, type) by how many pages it covers, how many of the pages in use the rule for reading lets be read, the stretches in use that carry a mark (the end of a stack, memory that must not be cached), the views of files, a line for each program, and for each program the piece its first stretch in use was set aside with, which is what the rule for "how far a program reaches" rests on.

## written

Reads `tree.txt`, the list of all files, which from version 0.2 ends every line with the time the entry was last written. With a date it lists everything written on or after it, oldest first; without one, the 200 entries written most lately. That is how to see which files a package wrote and when, where the home screen keeps what it knows about installed apps, and what the unit wrote around a restart. The times are the unit's own count; whether it counts in local or in world time is not known, so they are printed as they stand. It also counts the entries below each top folder and repeats the lines where the list says it left something out.

## summary

Picks out of `report.txt` what decides the next step: system version, memory, the drawing surface, the programs and libraries the full-screen work concerns, fonts, and the top-level windows with their positions. It leaves out the registry, window titles and file lists, so its output can be kept in the project's documents.

## sites

The size of the phone picture is fixed in about a dozen places across the phone client, the video chain, the home-screen program and the layout file. A public description lists them for the first hardware generation ([source review](../../research_notes/Full-screen%20method%20and%20app%20platform/source-review-2026-12-25.md)). `sites` looks for the same combinations of numbers in the copy from our car: each place is a set of constants that must be used close together, or a number stored as data, or a size stored as two 16-bit values, or a size as text.

The result is the first real evidence of how alike the two generations are. "Found" means the numbers occur together; it does not yet mean the code does the same thing. "Not found" for a program that was copied means that place is built differently in our car's software.

## programs

Reads the header of every program and library in the copy, files and memory images alike, and prints one line for each and a summary. The summary answers the questions our own build of the app rests on and could not check before the first run:

| Question | What in the summary answers it |
|---|---|
| Are the unit's own programs ARM code or Thumb-2 code? Ours is Thumb-2 behind ARM entry stubs. | "instruction set of the body" and "at the entry point", guessed from the code itself |
| How are they marked? Ours is marked `0x01c2`, subsystem 9, version 7.0, loader flags 0. | "machine marking", "subsystem and version", "loader flags" |
| Do they carry a signature? Ours does not. | "signed" |
| Are their sections marked to be kept in memory? Ours are. | "with a section marked to be kept in memory" |
| How much stack do they ask for? Ours asks for 1 MB. | "stack set aside by programs" |
| Do they find system functions by name or by number? Ours uses names only. | "imports" |

A program inside the system image has no header in memory. Those are counted, and only their instruction set is guessed.

## exports

Lists the names a copied library gives out. With more arguments it answers which of those names the library has; an argument that is a file is read for names, and the app's own list of system functions (`app/src/os_api.inc`) is understood. This shows before the next version is written which functions the unit really has.

## uses

Lists where a program uses given constants: as an operand of an ARM or Thumb-2 instruction, through a load from the literal pool, or as a data word. It recognises the instruction forms that carry a constant and nothing else; it is not a disassembler.
