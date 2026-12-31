/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* A made-up head unit behind the system functions, for the tests.
 *
 * The program for the unit has branches that the PC build never runs: how the
 * stick is found, programs that are not in their own list of libraries, files
 * that have a name but nothing behind it, the copy of everything that is
 * loaded. This file lets a third build, with the unit's ways and structures,
 * run on a PC against a unit that a test has made up:
 *
 *     ridge-standin.exe --unit DIR ...
 *
 *     DIR\root\          the unit's top folder: \Windows is DIR\root\Windows
 *     DIR\standin.txt    everything that is not a plain file or folder (below)
 *
 * What it stands in for, and what it never lets through:
 *   - Files. Every path has to start at the unit's top folder and is turned
 *     into a path below DIR\root. Nothing else on the PC can be reached: a
 *     look-up at any other path finds nothing. A file's marks are the ones
 *     the unit shares with a PC, so that how this PC's folders are set up
 *     does not show in the made-up unit.
 *     Writing is allowed below RIDGE\out on the stick and in the program's
 *     own data folder; a write anywhere else is refused and reported as a
 *     VIOLATION, which makes this an independent check of the program's
 *     promise to change nothing on the unit. Removing a file or a folder is
 *     allowed below "hold" in that data folder and nowhere else, and the one
 *     program this one may end is itself; anything else is a VIOLATION too.
 *   - Programs, libraries and their memory. All made up. No program of the
 *     PC can be listed, opened or read through this build. The made-up
 *     system answers the question about any page of a made-up program (is
 *     it in use, a hole in an image, the guard at the end of a stack, a
 *     device's, set aside and unused, free), and a read of a page it did
 *     not call readable is reported as HARM: on a unit such a read can use
 *     up a stack's guard, disturb a device, or put memory into use at
 *     another program's cost. Every test requires that there was none.
 *   - The registry and the list of windows. Made up as well.
 *   - The screen. The window system says it is 1 pixel by 1, as the car's
 *     does (test T-0006). The program has no function to make a window or
 *     to draw with, so there is nothing here that stands in for one.
 *   - Starting a program. Only this program's own file can be started, and
 *     that starts this build once more against the same made-up unit.
 *
 * Lines of standin.txt (numbers for addresses, sizes and ids are hex; a text
 * with spaces goes between double quotes; # starts a comment):
 *
 *   self PATH                         where the program believes it is stored
 *   stick ROOT                        which top folder is the stick
 *   rom PATH SIZE                     a name with the "in the system image" mark and no file behind it
 *   volume ROOT TOTAL FREE            sizes in bytes (decimal) the system reports there; FREE sinks as files are written
 *   mute ROOT                         the system gives no answer about free space there
 *   fail SUFFIX N                     writes to a file whose path ends so fail after N have gone through
 *   flaky SUFFIX N                    the N-th write to such a file fails, the ones after it go through
 *   garble SUFFIX                     a write to such a file is said to go through, and one byte of it lands wrong
 *   busy SUFFIX N [S]                 the first N tries to open a file whose path ends so, for reading or for writing,
 *                                     fail: another program has the file open this moment (counted in each copy of
 *                                     the program by itself). With S: the first S tries go through, and the N after them fail.
 *   away FROM TO                      the stick is gone from its FROM-th to its TO-th write or create (TO 0: for good)
 *   back N                            a stick that is gone is there again at the N-th look for it (as when it is put back in)
 *   blink N                           one look for the stick after the program has begun to hold something does not
 *                                     find it, though it is there (a hiccup of the port): the N-th glance at it and the
 *                                     one right after, which is the program looking again at every top folder
 *   goes N                            the stick is gone at the N-th look for it after the program has begun to hold
 *                                     something in the unit (as when a phone is connected a while into that part)
 *   goes-ms N                         the same, by the clock: the stick is gone N milliseconds after the program began
 *                                     to hold something (for a program that looks at the stick for more than whether it
 *                                     is there: each such look would count towards "goes N")
 *   arrives N                         the stick is not there when the program starts, and is there from the N-th
 *                                     listing of the top folder (which is how the program finds a stick it does not know)
 *   again N                           a stick that went with "away FROM 0" is there again from the N-th such listing after it went
 *   flash N                           a stick that went is seen at the N-th such listing after it went, at that one look,
 *                                     and is gone again (as a port that is not quiet while a phone session is set up)
 *   cached                            while the stick is gone, a write to a file that was open is taken and lost;
 *                                     only the flush says so
 *   trace                             print every write, create and new folder on the stick with its running number
 *   program ID EXE BASE [header SIZE] [extent SIZE] [closed] [dies N] [ends N] [gone] [nolist] [nobase]
 *                                     dies N: it can be opened N times and no more.
 *                                     ends N: after N of its pages have been read it is gone: no read
 *                                     through a handle that is still open works, and it cannot be opened
 *                                     gone: once it has ended it is not in the list of programs either, as
 *                                     a program that has ended is not; a list made before still names it
 *   noprograms                        the list of running programs cannot be had
 *   library ID NAME BASE SIZE [after N]
 *                                     a library loaded in that program; with "after N" it is loaded only from
 *                                     the N-th time the list of programs is asked for (as when a phone session begins)
 *   crash N                           the N-th read of a file faults inside this program (memory that is not there)
 *   session N                         a phone session begins at the N-th list of programs: the stick is gone from that
 *                                     moment on, as in the car (with "again N" it comes back)
 *   memory ID FROM TO                 addresses of that program that can be read (TO not included)
 *   shared FROM TO                    addresses that can be read in every program (libraries)
 *   guard ID FROM TO                  the guard at the end of a stack of that program: must never be read
 *   device ID FROM TO                 memory that stands for a device: must never be read
 *   unused ID FROM TO                 set aside and not in use: must never be touched
 *   view ID FROM TO                   a view of a file: in use, and must not be read
 *   oddquery                          the system's answers about memory come with a size that is not whole pages
 *   lumped                            an answer about a page in an image names everything up to the image's end, in use or not
 *   noself                            this program itself is not in the list of programs (it is otherwise, with id f00d,
 *                                     at 10000, 64 kB long by its header)
 *   selfextent N                      how far the system says this program reaches (hex; 10000 if not given)
 *   (a program line may end with noproof: a read through its handle gives something else than it should)
 *   noquery                           the system gives no answer about any page (then only a guard or a
 *                                     device's memory is HARM to read: the program cannot know the rest)
 *   nosecond CODE                     starting a second copy of the program fails with CODE (decimal)
 *   noproof                           the copy that is to prove the guard cannot be started
 *   unguarded                         the system has no way to tell a program of its own faults first
 *   deadsecond                        the system says the second copy started, and nothing comes of it
 *   hangsecond                        the call that starts a second copy never comes back
 *   reg KEY NAME sz|dword|multi|bin DATA
 *   window HANDLE ID shown|hidden X Y W H CLASS TITLE [hangs]     (X Y W H decimal; the title, and "hangs"
 *                                     for a window whose program does not answer, are kept for the day the
 *                                     program asks for titles again: it has no function to ask with today)
 *   screen W H                        what the window system says the screen is (decimal; 1 1 if not given)
 *   down N                            the unit goes down (this program ends at once) at the N-th call into the window system
 *
 * Changing memory (src/change.inc). A made-up program's memory takes writes: a word that was
 * written is kept and read back from then on. Memory is answered for as the unit answers
 * (verified in its maps, T-0007 to T-0013): every page in use is of kind 20000, a page the
 * program can write has protection 40 and its code 20, and what a stretch of memory is shows
 * only in its pages that are set aside and not in use.
 *   alloc ID FROM TO private|view|viewrw|image
 *                                     a stretch that was set aside in one piece in that program. Its pages that
 *                                     "memory" makes readable are in use; the others are only set aside, and say
 *                                     what the stretch is: the program's own (kind 20000), a view of a file
 *                                     (40000; viewrw: one whose pages in use can be written), or a part of a
 *                                     program file (1000000; its pages in use can be written, like a program's data)
 *   plant ID ADDRESS N1,N2,...        these numbers stand at that address of that program, a word each, in place
 *                                     of what the formula below gives (ID and ADDRESS hexadecimal)
 *   writes ID FROM TO                 where this test expects the program to write in that program; a write
 *                                     anywhere else is a VIOLATION
 *   nowrite CODE                      the system refuses every write, with CODE
 *   at MS system writes               from then on the system takes every write again that "nowrite-at" had it refuse
 *   nowrite-at ID ADDRESS CODE [M [S]]  the system refuses a write of the word at that address, with CODE (with M:
 *                                     the first M tries and no more, as a system that is busy for a moment; with S:
 *                                     the first S tries go through, and the M after them are refused)
 *   write-lies [ID]                   the system says a write went through, and nothing has changed (with ID:
 *                                     only in that program, and not in the copy that is changed on purpose)
 *   write-garbles ID                  the first word written into that program comes out as another number, as
 *                                     when the program itself writes the word in the same moment
 *   grows ID FROM TO N                after N words have been written into that program, it takes those addresses
 *                                     into use itself (as a program does with the set-aside pages of a stretch it
 *                                     needs more of: in the car a phone session did that, test T-0012)
 *   rebase ID FROM NEW N              after N words have been written into that program, the stretch that was set
 *                                     aside at FROM is one that was set aside at NEW: another stretch lies there
 *   turns ID FROM KIND N              after N words have been written into that program, the stretch set aside at
 *                                     FROM says it is of that kind (private|view|viewrw|image)
 *   shown ID FROM                     the stretch set aside at FROM showed itself to be the program's own earlier
 *                                     in the unit's life, in a run before this one (and a word in it was changed then)
 *   grows-at ID FROM TO N             from the N-th time the list of programs is asked for, that program has taken
 *                                     those addresses into use itself (as the start of a phone session does: the
 *                                     maps before and during the session of T-0014)
 *   other-at ID FROM TO N             from the N-th list of programs, the stretch that was set aside at FROM is
 *                                     another one, which ends at TO: the first was given back, and this one has
 *                                     never shown what it is
 *   turns-at ID FROM KIND N           from the N-th list of programs, the stretch set aside at FROM says it is of
 *                                     that kind (private|view|viewrw|image)
 *   mapped ID FROM TO [silent]        the program has a piece of the memory that programs share with each other as
 *                                     a view from FROM to TO, in the part of the addresses kept for such memory
 *                                     (60000000 to 70000000). With "silent" the system gives no answer about its pages.
 *   mapped-quiet                      the system gives no answer about any address in that part
 *   away-at ID FROM N M               from the N-th list of programs until the M-th the stretch set aside at FROM is
 *                                     not there: its addresses are free, as when it was given back; from the M-th
 *                                     on a stretch lies there again (another one, though it looks the same)
 *   object ID ADDRESS                 an object of a class of a library lies at ADDRESS in that program: its first
 *                                     word holds an address inside a library loaded there (the test plants it)
 *   drift ID ADDRESS VALUE N          right before the N-th read that takes in that address, the made-up program
 *                                     writes VALUE there itself, once: a number that changes between the moment
 *                                     it is found and the moment it is written
 *   silent-at ID FROM TO              the system gives no answer about those addresses of that program
 *   silent-until ID FROM TO N         the same, until the list of programs has been asked for N times: from then
 *                                     on it answers
 *   closes ID PAGE N                  from the N-th question about that page of that program the system calls it
 *                                     one the program cannot write: a page that changes between two looks
 *   silent-from ID PAGE N             from the N-th question about that page of that program the system gives no
 *                                     answer about it: an answer that fails between two looks
 *   noread-at ID FROM TO [N]          a read of those addresses fails, though the system calls them in use; with N,
 *                                     from the N-th read that takes them in
 *   The copy of the program that is started to be changed is made up too (it is not started as a program):
 *   notarget                          it cannot be started
 *   target-slow N                     it shows its numbers only from the N-th look
 *   target-deaf numbers|code|both     it does not see that change, whatever was written
 *   target-quiet                      it sees its numbers change and does not say so in its own memory
 *   target-late N                     it ends N milliseconds after it is waited for
 *   target-hangs                      it has not ended when the wait for it is over
 *   target-code N                     it ends with code N, whatever it saw (a copy that faulted ends with 3)
 *   target-unanswered                 the system gives no answer about the page its instruction lies in
 *   target-dies                       it faults and is gone as soon as it has said that it saw its numbers change: it
 *                                     ends with code 3, and the system answers nothing about it from then on (T-0012)
 *   noprotect CODE                    the system does not open its page of code for writing, with CODE
 *   protect-sticks                    its page of code, once opened, cannot be closed again
 *   noflush                           the system says no to telling the processor that code has changed (the copy
 *                                     comes to see its new instruction all the same, as a processor may by itself)
 *   code-takes-closed                 the system takes a write into the copy's page of code though it did not
 *                                     open the page (as a system may for the sake of its own tools); without
 *                                     this word such a write is refused
 * The stand-in holds the program to its rules from the other side. VIOLATION: a write that is not
 * one whole word; a write where the test expects none; a write into the system's own program, a
 * host or this program; a write into code or constants of a made-up program; a write into memory
 * that is not shown to be the program's alone (no "alloc ... private" around it, or one without a
 * page that is only set aside that has not shown itself earlier either: with such a page when a word
 * in it was first written, by "shown", or by an answer this very run was given about a page of it
 * that was only set aside then; or, for a stretch of the program's own that never showed anything,
 * within one page of an "object", ahead of it or behind it, whose first word does hold an address
 * inside a library that is loaded in the program at that moment); any change of a page's protection in a made-up program; a write
 * into the copy's page of code that the program has not first tried to open; and the
 * copy's page of code left open. HARM: a write into a page that is not in use, or into a view of a file.
 *
 * The display driver (src/planes.inc). Made up as well: the name is never looked for on this PC.
 *   display                           the display driver is there and speaks version 11.103; each of its eight
 *                                     planes is shown 768 by 1024 at 0,0 until a line says otherwise
 *   display-speaks TEXT               it speaks another version
 *   display-plane N W H X Y           plane N is shown W by H at X,Y (decimal)
 *   display-writes N                  this test expects the size and the place of plane N to be written
 *   display-noopen CODE               it cannot be opened
 *   display-noread CODE [N] [M]       it refuses to read registers (with N: from its N-th read; with M: M reads
 *                                     and no more, as a driver that is busy for a moment)
 *   display-nowrite CODE [N] [M]      it refuses to write registers (with N: from its N-th write; with M: M writes)
 *   display-write-lies [N]            it says it wrote, and nothing has changed (with N: from its N-th write)
 *   display-late N                    what it is handed to write shows in what it hands back only from the N-th
 *                                     read after the write (as a driver that carries a write out at the screen's
 *                                     next picture)
 *   display-odd                       a read says it handed back another number of bytes than the four of one register
 *   display-sets N W H X Y K          right before the K-th read of plane N the car itself sets the plane so (as
 *                                     when the home screen places the phone picture anew)
 *   display-sets-place N Y K          right before the K-th read of plane N the car itself sets how far down the
 *                                     plane lies, and nothing else of it (as the car's own "set display offset"
 *                                     writes a place and no size)
 *   display-register NUMBER VALUE     a register beyond the twelve of each plane holds this (both hexadecimal); one
 *                                     that no line names holds a number made from its own
 *   display-norest CODE               it refuses to read every register beyond the twelve of each plane
 *   display-turns                     the phone plane is turned between its two pictures at every read of where its
 *                                     picture lies and at every question about which picture each plane shows, as
 *                                     while pictures are coming
 *   display-noshown CODE              it refuses the question about which picture each plane shows
 *   display-shown-odd                 it takes that question and hands back four bytes of nought, as the car's driver
 *                                     answered a read in a form it did not know (test T-0015)
 * VIOLATION: the driver opened in another way than the car's own library opens it; asked for
 * anything before it was asked which version it speaks, or after it said no; any call but the four
 * the program has (version, read, write, and which picture each plane shows); a read in another form than one register a call, four bytes
 * in and four back (the form the car's driver answered in test T-0015); a read of a register that the
 * car's own graphics library has no name for (it names 208: docs/vehicle/display-planes.md); a write of a register that is not a plane's size or place, of a plane the test does not
 * expect, or with another mask than 0xFFF; more than one register in one call; a register written
 * while the program's data folder holds no record that names the plane as moved (planes.txt); a
 * plane that reaches further outside the screen of 768 by 1024 after any single register has been written
 * than it did before that write;
 * a size of nothing handed to a plane (the car may hide a plane so, with "display-sets"; the program
 * never does); and the driver left open when the program ends.
 *
 * The car's own libraries, for the program's face (src/face.c). They are made up here as well: the
 * five names the program asks for are never looked for on this PC.
 *   qt                                the car's Qt and its interface library are there
 *   qt-nolibrary NAME                 that one of the five is not
 *   qt-lacks PART                     they have no function whose name holds PART
 *   qt-view N                         what the view says its state is once it has the QML (decimal; 1, ready, if not given)
 *   qt-refuses                        the interface library does not take the program's object
 *   qt-refuses-pages                  the car does not take a request for the page group view
 *   qt-plain                          this Qt hands its messages on as they are. Without this word it puts
 *                                     "[Qt]" in front of every one, as the car's Qt does (test T-0011)
 *   qt-silent-load                    the QML says nothing while its file is taken. Without this word it says
 *                                     RIDGE:ready then, before the view is shown, as in the car (test T-0013)
 *   What happens while Qt's event loop runs, in the order of the lines (numbers decimal):
 *   car will STATE X Y W H            the car says the tile will change to this state, with this area
 *   car did [STATE X Y W H]           ... and that it has (the state and area of the last "will" if none are given)
 *   car says SLOT A B                 any other of the fifteen calls
 *   car qml WORD                      the QML writes RIDGE:WORD to Qt's log
 *   car note KIND TEXT                Qt itself writes a message of that kind
 *   car ticks N MS                    the QML asks N times, MS apart
 *   car wait MS                       so long passes
 *   car stick away|back               the stick is gone for this program from here on (as when a phone session
 *                                     begins), or is there again; what was open on it before stays dead
 *   car fault                         something inside the car's library faults (memory that is not there)
 *   The loop ends after the last line, or when the program has asked it to.
 *
 * Faults for reading, listing and the registry:
 *   key KEY                           a registry key that exists and holds nothing
 *   reg KEY NAME kN HEX               a value of kind N (decimal) with exactly these bytes
 *   reglock KEY CODE                  that key is listed by its parent but cannot be opened: the answer is CODE (decimal)
 *   regshy                            when a value's data does not fit, the system writes neither name nor kind
 *   listfail FOLDER CODE              listing that folder fails with CODE (decimal) instead of giving entries
 *   listcut FOLDER N CODE             the listing of that folder breaks off with CODE after N entries
 *   crowd FOLDER COUNT                COUNT (decimal) more names in that folder, plain files n0000000.dat with nothing behind them
 *   readfail SUFFIX N CODE            reading a file whose path ends so fails with CODE once N bytes (decimal) are read
 *   readend SUFFIX N                  reading such a file ends after N bytes, as if it were shorter than its listing says
 *   hang SUFFIX                       opening a file whose path ends so for reading never comes back
 *
 * What the keeper of the phone picture meets (src/phone.c, src/ring.c; from version 0.8). The car's own programs meet
 * each other through locks, events and pieces of shared memory that have names. Here each such thing is the made-up
 * unit's own, inside this file; nothing of this PC is ever asked for by a name the car uses. The made-up car's
 * programs live in ONE copy of the program for each made-up unit: the first that was started to do work (--job, or
 * --work without --fault or --target). In any other copy the car's named things do not exist and nothing moves.
 * A name that begins with RIDGE_ is the program's own: it may be made, and it is a named thing of this PC with the
 * made-up unit's tag behind its name, so that every copy of the program started against the same made-up unit
 * shares it and nothing else on the PC reaches it.
 *   bytes ID ADDRESS FILE             the bytes of that file (a plain name, in the folder given with --unit) stand at
 *                                     that address of that program in place of the formula; a "plant" stands over them
 *   place ID WHERE SIZE [N1,N2,...]   the program may write SIZE bytes (1 or 4, decimal) at exactly that place of that
 *                                     program, whatever kind of memory lies there (a program file's data, working
 *                                     memory that shows nothing, a view of shared memory that a "mapped ... is" line
 *                                     names); with numbers: only those may be written there. WHERE is an address,
 *                                     or a way to one, written without spaces: [A] is the word that stands at A at the
 *                                     moment of the write, + and - add and take away (hexadecimal): [[d038c]+3c]+60.
 *                                     A "writes" line still has to say that the test expects writes there at all.
 *   named lock NAME [left]            the car has a lock of that name; left: the thread that had it has ended without
 *                                     letting go (the next to take it is told so: the answer 80)
 *   named event NAME [manual] [set]   an event; manual: it stays set until it is cleared
 *   named memory NAME BYTES           a piece of shared memory, BYTES (hexadecimal) of nought
 *   put NAME OFFSET N1,N2,...         these words stand in that named piece from OFFSET (hexadecimal) on
 *   mapped ID FROM TO is NAME         (one more word for the line above:) that view is the named piece NAME, which
 *                                     lives: a read through the program's handle finds what the piece holds then
 *   holds NAME FROM FOR [dies]        a thread of the car's takes that lock FROM ms after the car began and keeps it for
 *                                     FOR ms (0: for good); dies: it ends then without letting go
 *   own NAME BYTES                    a piece of shared memory of the program's own (RIDGE_...) is there before the
 *                                     program asks for it, BYTES (hexadecimal) long, as when another copy has made it
 *   ring [readers N]                  the video ring: DIPOQUEUEMEM with its mark, DIPOQUEUELOCK, DIPOQUEUEEVENT
 *   writer [halts MS] [full-wait MS] [apart]
 *                                     how the phone program's writer goes about it. A picture is a record of eight
 *                                     bytes of time and a record of itself; both go in under one holding of the lock
 *                                     and the event is set once, when the picture is whole. halts: it stops MS
 *                                     between a picture's length and its data. full-wait: how long it waits for room
 *                                     in a full ring before it leaves the picture out (500). apart: it lets go of
 *                                     the lock and sets the event after each record by itself.
 *   player [urgency U] [slow MS] [stuck] [chokes]
 *                                     the car's own player reads the ring while a stream is handed on: it waits on the
 *                                     ring's event with that urgency (251) and takes under the lock. slow: MS over
 *                                     each picture. stuck: it takes nothing. chokes: handed a large picture first,
 *                                     it loads nothing and reads nothing more.
 *   pictures W H FILE [every MS]      what a phone that was told W by H draws: a file with, for each picture, its time
 *                                     (8 bytes), its length (4) and its bytes; one every MS ms (33), and then its
 *                                     picture stands still
 *   at MS WHO WHAT ...                MS ms after the made-up car began, that happens:
 *       stream W H | stream ends          the phone program begins to hand on pictures of that size; stops
 *       own NAME OFFSET N1,N2,...         the stand-in itself writes these words into the program's own piece NAME
 *                                         at OFFSET (hexadecimal), as another copy of the program would
 *   try K MS STEP ...                 a "hand": a step a program could take with the system functions of version 0.8,
 *                                     taken by this file on a thread that counts as the program's, MS ms after the car
 *                                     began or right after the step before it of the same hand K. The hands 1 to 4
 *                                     are those of the copy that has the car, 5 to 8 of any other copy. Steps:
 *       open lock|event|memory NAME [BYTES]    close NAME    take NAME [MS]    release NAME    wait NAME [MS]
 *       set NAME    reset NAME    pulse NAME    view NAME write|read    unview NAME    poke NAME OFFSET N
 *       peek NAME OFFSET    carry NAME FROM TO    until NAME OFFSET N1[,N2] MS    write ID ADDRESS SIZE N
 *       read ID ADDRESS    urgency N    sleep MS    scribble (a line into a file of the program's own)
 * How the system's side answers: a thing asked for by a name the unit has: a handle, and the last error says it was
 * there (183). By a name it does not have: the unit MAKES it (last error 0), as the car's does, and says so. A wait
 * on a lock answers 0, 80 (its holder ended without letting go) or 102 (the time is up). An event with several
 * waiters lets the MOST URGENT one through, and only one: a thread of the program by what it set with
 * CeSetThreadPriority (251 if nothing; the smaller number is the more urgent), among equals the one that began to wait
 * first. A view asked for to read cannot be written: a write through it faults.
 * VIOLATION: anything done with a thing the unit made at the program's asking but closing it (a wait, taking it, letting
 * go, setting, clearing, a view), and such a thing still held when the program ends; a lock of the car's still held
 * when the program ends, or closed while held; the program sleeping, writing to a file or waiting for something else
 * while it holds a lock of the car's; an event of the car's told something else than set or clear; shared memory
 * asked for over a file. In the video ring: any word changed but `got` and `used`, and those changed while the
 * program did not hold the ring's lock (each said with the word's name; found by holding the ring against this
 * file's copy of it when the program takes the lock, when it lets go, at every step of the writer and the player, and
 * when the program ends).
 *
 * The car's phone program, the queue of calls, the home screen and the phone, made up from the reading of the car's own
 * code (the phone program and the car's shared interface library, 2026-12-28). What each does is said where it is
 * written, further down; the lines:
 *   phone-program ID row N [heap FROM TO] [urgency U] [waits|sits]
 *                                     that made-up program is the car's phone program: server N of the table of servers
 *                                     (18), its one event thread as urgent as U (251). It keeps everything it holds in
 *                                     the words of its memory, at the car's own places, and goes by them as they stand:
 *                                     a test gives every starting value with "plant", and what the program under test
 *                                     writes is what the phone program finds. heap: where it makes its new things.
 *                                     waits: its event thread begins sitting in its wait after a call that an earlier
 *                                     life of the program under test left open; sits: after someone else's. The
 *                                     entry in its queue is then that caller's own (the number nought, or with the
 *                                     phone program's place in its upper half; put and got nought); the state is
 *                                     the test's to "put". Without either, every queue begins at rest as copies
 *                                     from the car show it: put 4, got 4, the state nought, 8000 (the end of the
 *                                     home screen's last round) as the first word of data.
 *   servers N                         the table of servers has N rows (26)
 *   refuses urgency                   the unit makes no thread of the program's more or less urgent: the asking is refused
 *   server ROW NAME PROCESS [slow MS] [urgency U]
 *                                     another server at that row; its function takes MS
 *   home [urgency U] [gaps A B] [patience MS]
 *                                     the made-up home screen: the one caller of the car's call system. gaps: so long
 *                                     between its three steps of a call. patience: how long each of its five waits
 *                                     for a lock or an answer lasts (1000)
 *   phone [after MS] [steps A B C] [deaf] [speech N]
 *                                     the made-up phone: how long it takes over what it is asked (40); from connecting
 *                                     to being told the size, to connected, to its first report (30 each); deaf:
 *                                     asked for its screen it does not take it; who holds speech in its reports
 *   face FROM TO [large] [every MS]   the face's part, for a run in which only the working copy runs: from FROM to TO ms
 *                                     the face lives. Its count (4 bytes into RIDGE_PHONE_1, the piece in which the
 *                                     face and the keeper meet) is one more every MS (50), and "its large view is up"
 *                                     (8 bytes in) is 1 or 0 for that time. At TO the count stands still. A line
 *                                     that begins where another ends is the same face going on.
 *   at MS WHO WHAT ...  /  when MOMENT [N] WHO WHAT ...
 *                                     what happens at a time, or at the N-th time the program's own call comes to a
 *                                     moment: lock (the program has just been given the lock of the phone program's
 *                                     queue), called (it is about to let go of it with the state at 1; the phone
 *                                     program stands in line for the lock already), answered (the phone program is
 *                                     about to answer it). What the home screen does at a moment is in line for the
 *                                     lock before the moment goes on.
 *       home says X [to ROW] [gaps A B] [open]    the home screen says the word X (function 0, one number); open:
 *                                                 its round is not ended, and the server is left in its wait
 *       home area X Y W H | home ends             the video's area (function 1); the end of its round
 *       phone connects [A B C] | goes | gives | takes | reports [N]
 *       stick away | back                         the car takes the stick away, as when a phone is connected; it is
 *                                                 there again, as when the cable is out
 *       phone-program deaf MS                     its event thread serves no call and handles no word for so long
 *       finger N down|up X Y [stamp T]            a finger on the panel, as the phone program's touch thread is handed it
 *       notice N [T]                              the notice "finger N at time T is for the phone"
 *       own NAME OFFSET counts EVERY | stops      a word of a piece of the program's own that goes on counting
 *   try K MS notice N T                           the notice, as the touch library hands it to the phone program
 * VIOLATION, for the program as a second caller of the car's call system (each found by holding the phone program's
 * queue against this file's copy of it at the moments that settle whether the program had the queue's lock): the queue
 * written without its lock; an entry written while the state was not nought; a call with another function number
 * than nought, or with another entry than one number and one word; a state made nought that the program had not made
 * 1; a state made anything but 1 and nought; the size or the room word changed; the unit-wide answer event opened,
 * waited on, set or cleared; an event that a program of the car's waits on waited on or cleared; another server's
 * event set; the phone program's event set while the state still stands at the program's own answer; and, when the
 * program ends: a call of its own still in the queue, or the phone program's event not set again after it. Any
 * change in the table of servers, the queue of events or another server's queue.
 *
 * The car's library through which a touch is handed on (src/touch.c), made up:
 *   touch-library [answers N] [has-one] [faults]
 *                                     IPILib.dll is there. answers N: the notice answers N and sends nothing
 *                                     (nought, the library's word for done, when the line does not say). has-one:
 *                                     the program has the library's one object already. Without it the object
 *                                     exists only once the program has called the function that makes it, and a
 *                                     first notice given before that reads through a pointer that is nought, as it
 *                                     would in the car: a fault of the program. faults: something inside the
 *                                     library faults at a notice, whatever the program made first.
 *   touch-lacks PART                  it has no function whose name holds PART
 *   try K MS ipi look|one|make|notice N T [COUNT]
 *                                     a hand uses the library as src/touch.c does: looks it and its three names up;
 *                                     asks for the one object; makes it; gives the notice "finger N, time T"
 *
 * The unit's decoder, the graphics library and the hook into Qt's drawing, made up for src/decode.c, src/picture.c and
 * src/face.c (each says where it is written what it does, and what it holds the program to):
 *   car-with-face                     a copy of the program that was not started to do work may have the made-up car
 *                                     (the ring and its writer): for a face that runs alone and reads the ring
 *   decoder [in N] [out M] [in-bytes B] [line-more L] [rows-more R] [offset O] [later N] [slow MS] [first-port P]
 *           [refuses] [refuses-order] [stuck] [error-at N CODE] [fault-at N] [fault-out N] [slow-read US]
 *           [back-later N]
 *                                     libomxr_core.dll is there. How many buffers each side has (2 and 3) and how
 *                                     large one for input is (0x100000). line-more, rows-more: a picture is laid out
 *                                     with so many more bytes a line and rows than the size rounded up to 32;
 *                                     offset: it begins so far into its buffer. later: each buffer of input is
 *                                     answered "try later" so often before it is taken. slow: a picture comes back
 *                                     no sooner than MS after it was given. refuses: the unit gives no decoder.
 *                                     refuses-order: "pictures out as they are decoded" is not taken, and each
 *                                     picture is held back for the next. stuck: it takes input and hands nothing
 *                                     back. error-at: at the N-th picture it says the error CODE (hex). fault-at:
 *                                     something inside the library faults while the N-th picture is taken, on the
 *                                     thread that gives it. fault-out: it faults on the decoder's own thread, when
 *                                     the N-th picture is about to be handed back. slow-read: its buffers for
 *                                     output lie in memory that is slow to read, as the car's do (test T-0018): of
 *                                     a picture that is handed to the program, the first reach into each page of
 *                                     4096 bytes takes US microseconds, on the thread that reaches. back-later: of
 *                                     the buffers for output the program hands back once the first picture has come
 *                                     out, every N-th is answered "try later" and not taken (the component answers
 *                                     so to input; whether it ever does to output is not known, and a program that
 *                                     did not look at the answer would leave such a buffer with nobody).
 *   decoder-lacks PART                it has no function whose name holds PART
 *   graphics [surface W H] [errors N] [corners-on] [no-pictures] [refuses-part corner|colour] [refuses-link] [fault-at N]
 *                                     libGLESv2.dll is there, with the 32 functions the program may call. surface:
 *                                     Qt's surface (768 by 848). errors: so many errors someone else left behind.
 *                                     corners-on: Qt leaves the first list of corners on. The last three: it hands
 *                                     out no pictures; does not take that part of the program's small program; does
 *                                     not put the two parts together. fault-at: something inside the library faults
 *                                     at the N-th rectangle it is asked to draw.
 *   graphics-lacks PART               it has no function whose name holds PART
 *   qt-refuses-tie                    Qt does not tie the program's function to "the frame is drawn"
 *   qt-frame-ms N                     a frame the program asked for is drawn N ms later (16)
 *   car frame [leaves WHAT]           (a step of the event loop) Qt draws a frame now. leaves: for this frame one
 *                                     setting is left changed, as by a program that did not put it back: where,
 *                                     program, buffer, unit, picture, rows, corners, test; qts-picture: a picture
 *                                     of Qt's own is changed
 *   try K MS omx begin|end|handle [other]|let-go|size W H [stale]|state N|is|buffers [more]|free|output|
 *                input key|next|bare|part|twice
 *                                     a hand drives the decoder: so that every "OUT OF ORDER" has its test
 *   try K MS gl name NAME | gl call NAME      the graphics library asked for a function; and the function called
 *   try K MS qt update | qt tie [signal|class|sender|form]
 *                                     a new frame asked for from the hand's thread; the tying with one word wrong
 * VIOLATION: the graphics library asked for a function that is not among the 32; called outside the moment Qt hands
 * the program (between Qt's own drawing of a frame and its showing, on the thread of Qt's event loop); a setting that
 * is not as Qt left it when the program comes back; a picture or the program of Qt's own changed; Qt asked for a new
 * frame on another thread than the one that runs its event loop. A call of the decoder that is out of its order is
 * said loudly ("decoder: OUT OF ORDER: ...") and counted, and is no VIOLATION.
 *
 * What a readable byte of memory holds is a formula of its address and, for
 * a program's own memory, of the program (see pattern below), so a test can
 * work out what a copy has to contain. Every page differs from every other,
 * so a copy taken from the wrong place or the wrong program does not compare
 * equal. */
#include "jobs.h"
#include "car.h"
#include "phone.h"

#if RIDGE_STANDIN

#define REAL_CAP 700
#define TEXT_CAP 3000000

/* The PC's own layout of what a folder search returns. */
typedef struct {
    u32 attributes;
    FILETIME created, accessed, written;
    u32 size_high, size_low, reserved0, reserved1;
    wch name[260];
    wch short_name[14];
} REAL_FIND;

static struct os_api real; /* the PC's functions, as they were before this file took their places */
static void (*leave)(u32);

static wch root[REAL_CAP];      /* \\?\<DIR>\root */
static wch text[TEXT_CAP];      /* standin.txt, cut into words in place */
static wch self_path[PATH_CAP] = L"\\HDD3\\Qt\\0x48410002\\app\\Ridge.exe";
static wch data_root[PATH_CAP];
static wch stick_root[PATH_CAP];
static u32 unit_tag;            /* one made-up unit is one unit: its named objects carry this */
static i32 screen_w = 1, screen_h = 1;
static const wch *hangs_at[8];
static i32 hang_count;
static int no_proof, unguarded; /* the copy that proves the guard cannot be started; the system takes no guard */
static int no_programs, no_query, dead_second, hang_second, trace; /* trace: prints every write or create on the stick with its number */
static u32 no_second;           /* the error that starting a second copy gives, or 0 */
static u32 violations, harms;
#define OWN_ID 0x0000F00Du /* this program's own entry in the list of programs */
static int no_self;             /* this program is not in the list of programs */
static int odd_query;           /* the system's answers about memory have a size that is not whole pages */
static int lumped;              /* an answer names everything from the page asked about to the end of its image, whatever state the pages in between have */
static u32 self_extent = 0x10000; /* how far the system says this program reaches */

typedef struct { const wch *path; u32 size; } Rom;
typedef struct { const wch *root; u64 total, free_; int mute; } Volume;
typedef struct { const wch *suffix; u32 allowed, seen; int once, garble; } Fault;
typedef struct { u32 id; const wch *exe; uptr base; u32 header, extent; int closed, nolist, nobase, noproof, gone; i32 dies, opened; u32 ends, read; } Program;
typedef struct { u32 id; const wch *name; uptr base; u32 size; u32 after; } Library; /* after: loaded only from that list of programs on */
typedef struct { u32 id; uptr from, to; } Span; /* id 0: in every program */
typedef struct { u32 id; uptr from, to; int kind; } Mark;
typedef struct { const wch *key, *name, *kind, *data; } Value;
typedef struct { uptr handle; u32 id; int shown, hangs; i32 x, y, w, h; const wch *class_, *title; } Window;
typedef struct { HANDLE handle; int stick; u32 epoch; i32 fault, volume; wch name[96]; } Open; /* name: for 'trace' */
typedef struct { HANDLE handle; int used, wildcard, top; i32 rom_at, crowd_at, given, cut; u32 cut_code; wch folder[PATH_CAP]; } Search;
typedef struct { const wch *path; i32 after; u32 code; } ListFault; /* after 0: the listing fails at once */
typedef struct { const wch *path; u32 count; } Crowd;
typedef struct { const wch *key; u32 code; } Lock;
typedef struct { const wch *suffix; u32 after, code; int ends; } ReadFault;
typedef struct { HANDLE handle; i32 fault; u32 read; } Reading;

static Rom roms[2048];
static Volume volumes[8];
static Fault faults[16];
static Program programs[400];
static Library libraries[6000];
static Span spans[6000];
static Mark marks[64];
static i32 mark_count;
static Value values[40000];
static Window windows[32];
static Open opens[64];
static Search searches[24];
static wch keys[24][600];
static ListFault listfaults[16];
static Crowd crowds[8];
static Lock locks[16];
static ReadFault readfaults[16];
static Reading readings[16];
static i32 listfault_count, crowd_count, lock_count, readfault_count;
static int reg_shy;
static i32 rom_count, volume_count, fault_count, program_count, library_count, span_count, value_count, window_count;
static struct {
    const wch *suffix;
    u32 left, skip;
} busy_at[4];
static i32 busy_count;
static u32 away_from, away_to, stick_ops, stick_epoch, back_after, looks;
static u32 arrives_after, again_after, listings, listings_gone; /* a stick that comes while the program runs */
static u32 flash_at, flash_from; /* "flash N"; and, while the stick shows for that moment, what it goes back to */
static int flashing;
static int absent, cached; /* absent: the stick is not there yet. cached: a write to a stick that is gone is taken and lost */
static u32 flush_refused;
static volatile i32 busy;

/* ---- small helpers ---- */

static void enter(void)
{
    while (__sync_lock_test_and_set(&busy, 1)) real.Sleep(0);
}

static void exit_(void)
{
    __sync_lock_release(&busy);
}

static void say(const char *format, ...)
{
    char line[600];
    u32 done;
    __builtin_va_list args;
    i32 n = fmt(line, 16, "stand-in: ");
    __builtin_va_start(args, format);
    n += fmt_v(line + n, (i32)sizeof line - n - 2, format, args);
    __builtin_va_end(args);
    line[n++] = '\r';
    line[n++] = '\n';
    real.WriteFile(real.GetStdHandle((u32)-11), line, (u32)n, &done, NULL);
}

static void stop(const char *why)
{
    say("%s", why);
    leave(9);
}

static void violation(const char *what, const wch *path)
{
    __sync_fetch_and_add(&violations, 1);
    say("VIOLATION: %s: %w", what, path);
}

static void harm(const char *what, const wch *whose, uptr address)
{
    __sync_fetch_and_add(&harms, 1);
    say("HARM: the program read %s of %w at %P", what, whose, address);
}

static void harm_by_writing(const char *what, const wch *whose, uptr address)
{
    __sync_fetch_and_add(&harms, 1);
    say("HARM: the program wrote into %s of %w at %P", what, whose, address);
}

/* ---- version 0.8: the car's own programs, made up. What the functions above them need of them is declared here; they
 * stand further down, behind the list of windows. One thread at a time is in what the made-up car holds and in the
 * words of the made-up programs: a thread of the program that reads or writes a made-up program's memory, or a
 * thread of the made-up car itself. ---- */
static volatile i32 car_busy;

static void car_enter(void)
{
    while (__sync_lock_test_and_set(&car_busy, 1)) real.Sleep(0);
}

static void car_exit(void)
{
    __sync_lock_release(&car_busy);
}

#define GRIP_MARK 0xF9u /* the first byte of a handle to a named thing of the made-up car's */
static i32 grip_close(HANDLE handle);
static u32 grip_wait(HANDLE handle, u32 ms);
static void program_blocks(const char *doing);
static int shared_lives(i32 piece, uptr address, u8 *out, uptr n);
static int shared_takes(i32 piece, uptr address, const void *from, uptr n);
static void car_ending(void);

/* ---- what changing memory needs (src/change.inc) ---- */

typedef struct { u32 id; uptr address; u32 value; } Planted; /* a word that differs from the formula */
typedef struct { u32 id; uptr from, to; } MayWrite;
typedef struct { u32 id; uptr from, to; int kind; } Alloc; /* a stretch set aside in one piece */
enum { ALLOC_PRIVATE = 1, ALLOC_VIEW, ALLOC_VIEW_WRITABLE, ALLOC_IMAGE };
static Planted planted[8192];
static MayWrite word_writes[16];
static MayWrite silent_at[8], noread_at[8];
static u32 silent_until[8]; /* for each of silent_at: 0, or the list of programs from which the system answers */
static u32 noread_from[8], noread_tries[8];
static Alloc allocs[64];
static int alloc_shown[64]; /* it showed itself to be the program's own when a word in it was written, or the test says it did */
static int alloc_asked[64]; /* this run was given an answer about a page of it that was only set aside then, and said it is the program's own */
static struct { u32 id; uptr from, to; u32 after, at_list; } grows[8]; /* at_list: by the list of programs, not by words written */
static struct { u32 id; uptr from, to; u32 at_list; int done, kind; } others[8]; /* "other-at" (kind -1) and "turns-at" */
static i32 other_count;
static struct { u32 id; uptr from; u32 from_list, to_list; } hidden[8]; /* "away-at" */
static struct { u32 id; uptr from, to; int silent; const wch *is; i32 thing; } shared_pieces[64]; /* "mapped"; is: the named piece it is, which lives */
static i32 shared_count;
static int shared_quiet;
#define SHARED_FROM 0x60000000u /* the part of a program's addresses kept for memory that programs share */
#define SHARED_TO 0x70000000u

static i32 shared_at(u32 id, uptr address)
{
    i32 k;
    for (k = 0; k < shared_count; k++)
        if (shared_pieces[k].id == id && address >= shared_pieces[k].from && address < shared_pieces[k].to) return k;
    return -1;
}
static i32 hidden_count;
static struct { u32 id; uptr address; } objects[8]; /* "object" */
static i32 object_count;
static u32 program_lists; /* how many times the list of programs has been asked for */
static int code_takes_closed;

/* The display driver. */
#define DISPLAY_HANDLE ((HANDLE)(uptr)0xFD000001u)
#define DISPLAY_PLANES 8
#define DISPLAY_FIRST 0x197u
#define DISPLAY_STEP 24u
#define DISPLAY_LOWEST 0x170u /* the lowest and the highest number the car's own library has a name for */
#define DISPLAY_LAST 0x27Au
#define DISPLAY_HIGHEST 0x27Du /* and the two beyond it that the library writes to show and hide a plane: 0x27C and 0x27D */
static struct {
    int there, open, asked, said_no, odd, sets_done, refusing;
    wch speaks[16];
    u32 reg[DISPLAY_PLANES][12];
    u32 shown[DISPLAY_PLANES][12]; /* what a read hands back: reg, but for writes that have not shown yet ("display-late") */
    int may[DISPLAY_PLANES + 1];
    u32 no_open, no_read, no_read_from, no_read_until, no_write, no_write_from, no_write_until, lies_from, reads, writes, late, late_left;
    u32 sets_plane, sets[4], sets_at, plane_reads[DISPLAY_PLANES + 1];
    int sets_place_only;
    u32 other[DISPLAY_HIGHEST - DISPLAY_LOWEST + 1]; /* the registers beyond the twelve of each plane, by their number */
    u8 other_set[DISPLAY_HIGHEST - DISPLAY_LOWEST + 1];
    u32 no_rest, rest_reads, turned, no_shown, shown_asks;
    int turns, shown_odd;
} display;

/* The 208 registers the car's own graphics library has a name for, by the driver's numbers. */
static int display_named(u32 number)
{
    if (number >= DISPLAY_LOWEST && number <= 0x192u) return number != 0x17Bu && number != 0x17Cu;
    if (number >= DISPLAY_FIRST && number < DISPLAY_FIRST + DISPLAY_PLANES * DISPLAY_STEP) {
        u32 which = (number - DISPLAY_FIRST) % DISPLAY_STEP;
        return which <= 16u || which == 18u;
    }
    if (number >= 0x257u && number <= 0x270u) return 1;
    if (number == 0x27Cu || number == 0x27Du) return 1; /* the two the library writes without a name for them (planes.inc, rule 9) */
    return (number >= 0x272u && number <= 0x274u) || number == 0x279u || number == DISPLAY_LAST;
}
static struct { u32 id; uptr from, to; u32 after; int kind, done; } remakes[8]; /* "rebase" (to: the new start) and "turns" (kind) */
static struct { u32 id; u32 count; } written_into[16]; /* how many words went through into each program */
static i32 grow_count, remake_count;
static int target_dies, target_dead, target_unanswered;
static i32 planted_count, word_write_count, silent_count, noread_count, alloc_count;
static u32 no_write_code, no_protect_code, target_late, target_code;
static int target_hangs, target_quiet;
static struct { u32 id; uptr page; u32 from, asked; } closing[4];
static i32 closing_count;
static struct { u32 id; uptr page; u32 from, asked; } quieting[4]; /* "silent-from" */
static i32 quieting_count;
static int write_lies, protect_sticks, no_flush;
static u32 write_lies_in, write_garbles_in; /* the same, in one program only */
static struct { u32 id; uptr address; u32 code, only, tried, skip; } refused_at[8];
static struct { u32 id; uptr address; u32 value, from, reads; } drifts[8];
static i32 refused_at_count, drift_count;

/* The copy that is started to be changed. It is not a program here: what it holds is kept in
 * these few words, and what it would end with is worked out from them. */
#define TARGET_ID 0x7A26E701u
#define TARGET_STARTED ((HANDLE)(uptr)0xFC000001u) /* the handle its start gave */
#define TARGET_OPENED ((HANDLE)(uptr)0xFC000002u)  /* the handle opening it by its number gives */
static struct {
    int there, open, open_refused, flushed, deaf_numbers, deaf_code, cannot_start;
    u32 block[PROOF_WORDS], code, slow, looks;
} target;

static int is_target(HANDLE h)
{
    return target.there && (h == TARGET_STARTED || h == TARGET_OPENED);
}

static Planted *planted_at(u32 id, uptr address)
{
    i32 i;
    for (i = 0; i < planted_count; i++)
        if (planted[i].id == id && planted[i].address == address) return &planted[i];
    return NULL;
}

static void plant(u32 id, uptr address, u32 value)
{
    Planted *w = planted_at(id, address);
    if (!w && planted_count < countof(planted)) w = &planted[planted_count++];
    if (!w) return;
    w->id = id;
    w->address = address;
    w->value = value;
}

static int is_silent(u32 id, uptr page)
{
    i32 i;
    for (i = 0; i < silent_count; i++)
        if (silent_at[i].id == id && page >= silent_at[i].from && page < silent_at[i].to && (!silent_until[i] || program_lists < silent_until[i]))
            return 1;
    return 0;
}

static const Alloc *alloc_of(u32 id, uptr page)
{
    i32 i;
    for (i = 0; i < alloc_count; i++)
        if (allocs[i].id == id && page >= allocs[i].from && page < allocs[i].to) return &allocs[i];
    return NULL;
}

static u32 words_written_into(u32 id)
{
    i32 i;
    for (i = 0; i < (i32)countof(written_into); i++)
        if (written_into[i].id == id) return written_into[i].count;
    return 0;
}

/* One more word went through into that program: what the test tied to that number happens now. */
static void word_went_into(u32 id)
{
    i32 i, k;
    u32 count = 0;
    for (i = 0; i < (i32)countof(written_into); i++) {
        if (written_into[i].id != id && written_into[i].id) continue;
        written_into[i].id = id;
        count = ++written_into[i].count;
        break;
    }
    for (i = 0; i < remake_count; i++) {
        if (remakes[i].id != id || remakes[i].done || count < remakes[i].after) continue;
        remakes[i].done = 1;
        for (k = 0; k < alloc_count; k++) {
            if (allocs[k].id != id || allocs[k].from != remakes[i].from) continue;
            if (remakes[i].kind >= 0) allocs[k].kind = remakes[i].kind;
            else allocs[k].from = remakes[i].to;
            alloc_shown[k] = alloc_asked[k] = 0; /* it is another stretch now, or says something else of itself */
        }
    }
}

/* Has the made-up program taken this page into use itself by now ("grows")? */
static int grown(u32 id, uptr from, uptr to)
{
    i32 i;
    for (i = 0; i < grow_count; i++)
        if (grows[i].id == id && from >= grows[i].from && to <= grows[i].to &&
            (grows[i].at_list ? program_lists >= grows[i].at_list : words_written_into(id) >= grows[i].after))
            return 1;
    return 0;
}

static int may_be_written(u32 id, uptr from, uptr to)
{
    i32 i;
    for (i = 0; i < word_write_count; i++)
        if (word_writes[i].id == id && from >= word_writes[i].from && to <= word_writes[i].to) return 1;
    return 0;
}

/* Called when the program ends: nothing may be left open. */
void standin_ending(void)
{
    car_ending();
    if (target.open) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: a page of code was left open for writing when the program ended");
    }
    if (display.open) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: the display driver was left open when the program ended");
    }
    if (display.rest_reads) say("the display driver was asked for %u registers beyond the twelve of each plane", display.rest_reads);
    if (display.shown_asks) say("the display driver was asked %u times which picture each plane shows", display.shown_asks);
}

static int under(const wch *path, const wch *top)
{
    i32 i, n = wstr_len(top);
    if (n == 0) return 0;
    for (i = 0; i < n; i++)
        if (wch_upper(path[i]) != wch_upper(top[i])) return 0;
    return path[n] == '\\' || path[n] == 0 || (n == 1 && top[0] == '\\');
}

static u64 number(const wch *word, u32 radix)
{
    u64 v = 0;
    for (; *word; word++) {
        u32 d = *word >= '0' && *word <= '9' ? (u32)(*word - '0')
              : *word >= 'a' && *word <= 'f' ? (u32)(*word - 'a' + 10)
              : *word >= 'A' && *word <= 'F' ? (u32)(*word - 'A' + 10) : 99;
        if (d >= radix) break;
        v = v * radix + d;
    }
    return v;
}

static int is(const wch *word, const wch *other)
{
    return word && wstr_eq_nocase(word, other);
}

/* One number of a run with commas between: decimal, or hexadecimal behind 0x. */
static const wch *numbers_next(const wch *q, u32 *out)
{
    u32 v = 0;
    if (q[0] == '0' && (q[1] == 'x' || q[1] == 'X')) {
        for (q += 2; (*q >= '0' && *q <= '9') || (*q >= 'a' && *q <= 'f') || (*q >= 'A' && *q <= 'F'); q++)
            v = v * 16 + (u32)(*q <= '9' ? *q - '0' : (*q | 32) - 'a' + 10);
    } else {
        for (; *q >= '0' && *q <= '9'; q++) v = v * 10 + (u32)(*q - '0');
    }
    *out = v;
    return q;
}

/* The folder a path lies in, and its last part. */
static const wch *last_part(const wch *path, wch *folder)
{
    i32 i, cut = 0;
    for (i = 0; path[i]; i++)
        if (path[i] == '\\') cut = i;
    for (i = 0; i < cut && i < PATH_CAP - 1; i++) folder[i] = path[i];
    if (cut == 0) folder[i++] = '\\';
    folder[i] = 0;
    return path + cut + 1;
}

/* A path of the unit as a path of this PC, or 0 if it is not one that starts at the unit's top. */
static int translate(const wch *path, wch *out)
{
    i32 i;
    if (!path || path[0] != '\\' || wstr_len(root) + wstr_len(path) >= REAL_CAP - 1) return 0;
    for (i = 0; path[i]; i++) {
        if (path[i] == '/' || path[i] == ':') return 0;
        if (path[i] == '\\' && path[i + 1] == '.' && path[i + 2] == '.' && (path[i + 3] == '\\' || !path[i + 3])) return 0;
    }
    wstr_copy(out, REAL_CAP, root);
    if (path[1]) wstr_cat(out, REAL_CAP, path);
    return 1;
}

static const Rom *rom_at(const wch *path)
{
    i32 i;
    for (i = 0; i < rom_count; i++)
        if (wstr_eq_nocase(roms[i].path, path)) return &roms[i];
    return NULL;
}

static int taken_by_the_car; /* "car stick away": gone until "car stick back" */

static int stick_gone(void)
{
    if (absent || taken_by_the_car) return 1; /* "arrives N", or the car has taken it */
    return away_from && stick_ops >= away_from && (away_to == 0 || stick_ops < away_to);
}

/* The program lists the top folder, which is how it finds a stick it does not know of.
 * "arrives N": a stick that was not there when the program started is there from the N-th such listing.
 * "again N": a stick that went away (away FROM 0) is there again from the N-th such listing after it went. */
static void top_listed(void)
{
    if (absent) {
        if (arrives_after && ++listings >= arrives_after) {
            absent = 0;
            stick_epoch++;
            if (trace) say("the stick is put in (top listing %u)", listings);
        }
    } else if (stick_gone() && (again_after || flash_at)) {
        ++listings_gone;
        if (again_after && listings_gone >= again_after) {
            away_from = 0;
            stick_epoch++;
            if (trace) say("the stick is put in again (top listing %u after it went)", listings_gone);
        } else if (flash_at && listings_gone == flash_at) {
            flash_from = away_from;
            away_from = 0;
            flashing = 1;
            stick_epoch++;
            say("the stick shows for a moment (top listing %u after it went)", listings_gone);
        }
    }
}

/* The program looks whether the stick is there. Tells whether it is gone, and puts it back in
 * when the description says it returns at this look. What was open before stays dead. */
static u32 goes_at, looks_while_holding, blink_at, blink_looks;
static u32 goes_ms, holding_since; /* "goes-ms N"; and when the program began to hold something */
static int holding; /* a file has been made in the program's hold in the unit */

static int stick_looked_for(void)
{
    if (flashing && ++flashing > 2) {
        /* It showed at one look of the program (the listing, and the glance at it that followed): now it is gone as before. */
        flashing = 0;
        away_from = flash_from ? flash_from : 1;
        away_to = 0;
        say("the stick that showed for a moment is gone again");
    }
    /* One look of the program is two glances: at the stick it knows, and, when that fails, at every top folder anew. Both fail. */
    if (!stick_gone() && blink_at && holding && (++blink_looks == blink_at || blink_looks == blink_at + 1)) {
        if (trace) say("glance %u for the stick since the program began to hold something does not find it", blink_looks);
        return 1;
    }
    if (!stick_gone() && goes_ms && holding && real.GetTickCount() - holding_since >= goes_ms) {
        goes_ms = 0; /* once */
        away_from = stick_ops ? stick_ops : 1;
        away_to = 0;
        say("the stick is gone, %u ms after the program began to hold something", real.GetTickCount() - holding_since);
    }
    if (!stick_gone() && goes_at && holding && ++looks_while_holding >= goes_at) {
        goes_at = 0; /* once */
        away_from = stick_ops ? stick_ops : 1;
        away_to = 0;
        if (trace) say("the stick is gone at look %u for it since the program began to hold something", looks_while_holding);
    }
    if (!stick_gone()) return 0;
    if (back_after && ++looks >= back_after) {
        away_from = 0;
        stick_epoch++;
        return 0;
    }
    return 1;
}

/* One more write or create on the stick. Tells whether the stick is there for it. */
static int stick_step(void)
{
    int was = stick_gone();
    stick_ops++;
    if (was && !stick_gone()) stick_epoch++; /* it is back: what was open before stays dead */
    return !stick_gone();
}

static i32 volume_of(const wch *path)
{
    i32 i, best = -1, length = -1;
    for (i = 0; i < volume_count; i++)
        if (under(path, volumes[i].root) && wstr_len(volumes[i].root) > length) {
            best = i;
            length = wstr_len(volumes[i].root);
        }
    return best;
}

static int may_write(const wch *path)
{
    wch out[PATH_CAP];
    if (under(path, data_root)) return 1;
    if (!stick_root[0]) return 0;
    wstr_copy(out, PATH_CAP, stick_root);
    wstr_cat(out, PATH_CAP, L"\\RIDGE\\out");
    return under(path, out);
}

/* ---- files ---- */

static HANDLE s_CreateFileW(const wch *path, u32 access, u32 share, void *security, u32 disposition, u32 flags, HANDLE template_)
{
    wch there[REAL_CAP];
    HANDLE h;
    i32 i, fault = -1;
    int on_stick = stick_root[0] && under(path, stick_root), writing = (access & GENERIC_WRITE) != 0;
    if (path && wstr_eq_nocase(path, L"DTD1:")) {
        /* The display driver: a device, not a file. */
        if (access != (GENERIC_READ | GENERIC_WRITE) || share || security || disposition != OPEN_EXISTING || flags != ATTR_NORMAL || template_)
            violation("the display driver opened in another way than the car's own library opens it", path);
        if (!display.there || display.no_open) {
            real.SetLastError(display.no_open ? display.no_open : 55);
            return BAD_HANDLE;
        }
        if (display.open) violation("the display driver opened a second time while it was open", path);
        display.open = 1;
        display.asked = display.said_no = 0;
        say("the display driver is opened");
        return DISPLAY_HANDLE;
    }
    if (writing && path) {
        for (i = 0; path[i]; i++)
            if (path[i] == '\\' && (path[i + 1] == 'h' || path[i + 1] == 'H') && (path[i + 2] == 'o' || path[i + 2] == 'O') &&
                (path[i + 3] == 'l' || path[i + 3] == 'L') && (path[i + 4] == 'd' || path[i + 4] == 'D') && path[i + 5] == '\\') {
                if (!holding) holding_since = real.GetTickCount();
                holding = 1;
            }
    }
    if (!translate(path, there)) {
        if (writing) violation("a file opened for writing at a path that does not start at the unit's top folder", path ? path : L"(none)");
        real.SetLastError(3);
        return BAD_HANDLE;
    }
    if (rom_at(path)) {
        real.SetLastError(5); /* a name in the system image: there is no file to open */
        return BAD_HANDLE;
    }
    if (!writing)
        for (i = 0; i < hang_count; i++)
            while (wstr_ends_nocase(path, hangs_at[i])) real.Sleep(200); /* the system never comes back with an answer */
    if (writing && !may_write(path)) {
        violation("a file opened for writing outside the stick and the program's own data folder", path);
        real.SetLastError(5);
        return BAD_HANDLE;
    }
    enter();
    if (on_stick && (writing ? !stick_step() : stick_gone())) {
        exit_();
        if (trace && writing) say("op %u create %w: the stick is gone", stick_ops, path);
        real.SetLastError(3);
        return BAD_HANDLE;
    }
    for (i = 0; i < busy_count; i++)
        if (busy_at[i].left && wstr_ends_nocase(path, busy_at[i].suffix)) {
            if (busy_at[i].skip) {
                busy_at[i].skip--;
                continue;
            }
            busy_at[i].left--;
            exit_();
            say("%w cannot be opened this moment: another program has it open", path);
            real.SetLastError(32);
            return BAD_HANDLE;
        }
    exit_();
    if (trace && writing && on_stick) say("op %u create %w", stick_ops, path);
    h = real.CreateFileW(there, access, share, security, disposition, flags, template_);
    if (h == BAD_HANDLE) return h;
    if (!writing) {
        for (i = 0; i < readfault_count; i++)
            if (wstr_ends_nocase(path, readfaults[i].suffix)) fault = i;
        if (fault >= 0) {
            enter();
            for (i = 0; i < countof(readings); i++)
                if (!readings[i].handle) {
                    readings[i].handle = h;
                    readings[i].fault = fault;
                    readings[i].read = 0;
                    break;
                }
            exit_();
        }
        return h;
    }
    for (i = 0; i < fault_count; i++)
        if (wstr_ends_nocase(path, faults[i].suffix)) fault = i;
    enter();
    for (i = 0; i < countof(opens); i++)
        if (!opens[i].handle) {
            opens[i].handle = h;
            opens[i].stick = on_stick;
            opens[i].epoch = stick_epoch;
            opens[i].fault = fault;
            opens[i].volume = volume_of(path);
            {
                i32 length = wstr_len(path), skip = length > 95 ? length - 95 : 0;
                wstr_copy(opens[i].name, 96, path + skip);
            }
            break;
        }
    exit_();
    if (i == countof(opens)) stop("too many files open for writing at once");
    return h;
}

static Open *open_of(HANDLE h)
{
    i32 i;
    for (i = 0; i < countof(opens); i++)
        if (opens[i].handle == h) return &opens[i];
    return NULL;
}

static void busy_check(const char *what);

static i32 s_WriteFile(HANDLE file, const void *buffer, u32 n, u32 *done, void *overlapped)
{
    Open *o;
    busy_check("WriteFile");
    program_blocks("wrote to a file");
    enter();
    o = open_of(file);
    if (o) {
        int fails = 0;
        if (o->stick && (!stick_step() || o->epoch != stick_epoch)) fails = 1;
        if (fails && cached) { /* the system takes the bytes into its own memory and says yes; they never reach the stick */
            exit_();
            if (trace) say("op %u write %w %u bytes: taken, and lost", stick_ops, o->name, n);
            if (done) *done = n;
            return 1;
        }
        if (!fails && o->fault >= 0 && faults[o->fault].garble && n > 8 && n <= 16384) {
            /* The system says yes, and what lands is not what was handed over. */
            static u8 wrong[16384];
            memcpy(wrong, buffer, n);
            wrong[n / 2] ^= 0x01;
            exit_();
            return real.WriteFile(file, wrong, n, done, overlapped);
        }
        if (!fails && o->fault >= 0) {
            Fault *f = &faults[o->fault];
            f->seen++;
            if (f->once ? f->seen == f->allowed : f->seen > f->allowed) fails = 1;
        }
        if (!fails && o->volume >= 0 && !volumes[o->volume].mute) {
            if (volumes[o->volume].free_ < n)
                fails = 1; /* the stick is full */
            else
                volumes[o->volume].free_ -= n;
        }
        if (fails) {
            exit_();
            if (trace) say("op %u write %w %u bytes: FAILS", stick_ops, o->name, n);
            if (done) *done = 0;
            real.SetLastError(112);
            return 0;
        }
        if (trace) say("op %u write %w %u bytes", stick_ops, o->name, n);
    }
    exit_();
    return real.WriteFile(file, buffer, n, done, overlapped);
}

static u32 crash_at, file_reads; /* "crash N": the N-th read of a file faults inside this program */

static i32 s_ReadFile(HANDLE file, void *buffer, u32 n, u32 *done, void *overlapped)
{
    i32 i, ok;
    if (crash_at && ++file_reads == crash_at) {
        volatile u32 *nowhere = (volatile u32 *)(uptr)8;
        say("a fault is made on purpose at read %u", file_reads);
        *nowhere = 1; /* memory that is not there: what the unit calls a data abort */
    }
    for (i = 0; i < countof(readings); i++)
        if (readings[i].handle == file) {
            ReadFault *f = &readfaults[readings[i].fault];
            if (readings[i].read >= f->after) {
                if (done) *done = 0;
                if (f->ends) return 1; /* the end of the file, earlier than its listing said */
                real.SetLastError(f->code);
                return 0;
            }
            if (n > f->after - readings[i].read) n = f->after - readings[i].read;
            ok = real.ReadFile(file, buffer, n, done, overlapped);
            if (ok && done) readings[i].read += *done;
            return ok;
        }
    return real.ReadFile(file, buffer, n, done, overlapped);
}

static i32 s_FlushFileBuffers(HANDLE file)
{
    Open *o;
    int dead;
    enter();
    o = open_of(file);
    dead = o && o->stick && (stick_gone() || o->epoch != stick_epoch);
    if (dead) flush_refused++;
    exit_();
    if (dead && trace) say("a flush was refused (%u so far)", flush_refused);
    return dead ? 0 : real.FlushFileBuffers(file);
}

static i32 s_CloseHandle(HANDLE h)
{
    Open *o;
    if (((uptr)h >> 24) == 0xFA) return 1; /* a made-up program */
    if (((uptr)h >> 24) == GRIP_MARK) return grip_close(h); /* a named thing of the made-up car's */
    if (h == DISPLAY_HANDLE) {
        if (!display.open) violation("the display driver closed though it was not open", L"DTD1:");
        display.open = 0;
        say("the display driver is closed");
        return 1;
    }
    if (h == TARGET_STARTED || h == TARGET_OPENED) {
        if (target.open) violation("the page of the copy's instruction was left open for writing when the copy was closed", L"(the copy that is changed)");
        return 1;
    }
    enter();
    o = open_of(h);
    if (o) o->handle = NULL;
    {
        i32 i;
        for (i = 0; i < countof(readings); i++)
            if (readings[i].handle == h) readings[i].handle = NULL;
    }
    exit_();
    return real.CloseHandle(h);
}

static i32 s_CreateDirectoryW(const wch *path, void *security)
{
    wch there[REAL_CAP];
    if (!translate(path, there)) {
        violation("a folder made at a path that does not start at the unit's top folder", path ? path : L"(none)");
        return 0;
    }
    if (!may_write(path)) {
        /* The folders above the data folder exist on a real unit; asking for them is not a breach. */
        if (!under(data_root, path)) violation("a folder made outside the stick and the program's own data folder", path);
        return 0;
    }
    if (stick_root[0] && under(path, stick_root)) {
        int there_now;
        enter();
        there_now = stick_step();
        exit_();
        if (trace) say("op %u mkdir %w%s", stick_ops, path, there_now ? "" : ": the stick is gone");
        if (!there_now) return 0;
    }
    return real.CreateDirectoryW(there, security);
}

/* Read-only, hidden, system, folder, archive: what a file's marks mean the same on the unit and
 * on a PC. Any other mark of the PC (not to be indexed, compressed, ...) is the PC's own. */
#define SHARED_MARKS 0x37u

static u32 s_GetFileAttributesW(const wch *path)
{
    wch there[REAL_CAP];
    if (!translate(path, there)) return ATTR_NONE;
    if (rom_at(path)) return ATTR_ROM_MODULE | ATTR_IN_ROM | 1u;
    if (stick_root[0] && under(path, stick_root) && stick_looked_for()) return ATTR_NONE;
    {
        u32 marks = real.GetFileAttributesW(there);
        return marks == ATTR_NONE ? ATTR_NONE : marks & SHARED_MARKS;
    }
}

static void from_real(FIND_DATA *out, const REAL_FIND *in)
{
    memset(out, 0, sizeof *out);
    out->attributes = in->attributes & SHARED_MARKS;
    out->created = in->created;
    out->accessed = in->accessed;
    out->written = in->written;
    out->size_high = in->size_high;
    out->size_low = in->size_low;
    wstr_copy(out->name, PATH_CAP, in->name);
}

/* The next entry of a search that the program may see, or 0. */
static int search_next(Search *s, FIND_DATA *out, REAL_FIND *first)
{
    REAL_FIND found;
    int have = first != NULL;
    if (first) found = *first;
    while (s->handle != BAD_HANDLE) {
        if (!have && !((i32 (*)(HANDLE, REAL_FIND *))real.FindNextFileW)(s->handle, &found)) {
            real.FindClose(s->handle);
            s->handle = BAD_HANDLE;
            break;
        }
        have = 0;
        if (found.name[0] == '.' && (!found.name[1] || (found.name[1] == '.' && !found.name[2]))) continue; /* the unit has no such entries */
        if (s->top && stick_root[0] && stick_gone() && wstr_eq_nocase(found.name, stick_root + 1)) continue;
        from_real(out, &found);
        return 1;
    }
    for (; s->wildcard && s->rom_at < rom_count; s->rom_at++) {
        wch folder[PATH_CAP];
        const wch *name = last_part(roms[s->rom_at].path, folder);
        if (!wstr_eq_nocase(folder, s->folder)) continue;
        memset(out, 0, sizeof *out);
        out->attributes = ATTR_ROM_MODULE | ATTR_IN_ROM | 1u;
        out->size_low = roms[s->rom_at].size;
        wstr_copy(out->name, PATH_CAP, name);
        s->rom_at++;
        return 1;
    }
    {
        i32 i;
        for (i = 0; s->wildcard && i < crowd_count; i++) {
            if (!wstr_eq_nocase(crowds[i].path, s->folder) || (u32)s->crowd_at >= crowds[i].count) continue;
            memset(out, 0, sizeof *out);
            out->attributes = 0x20u;
            out->size_low = (u32)s->crowd_at;
            wfmt(out->name, PATH_CAP, "n%07u.dat", (u32)s->crowd_at);
            s->crowd_at++;
            return 1;
        }
    }
    return 0;
}

static HANDLE s_FindFirstFileW(const wch *pattern, FIND_DATA *out)
{
    wch there[REAL_CAP], folder[PATH_CAP];
    REAL_FIND found;
    const wch *name;
    const Rom *rom;
    Search *s = NULL;
    i32 i;
    if (!translate(pattern, there)) {
        real.SetLastError(3); /* looking is never a breach: there is simply nothing there */
        return BAD_HANDLE;
    }
    name = last_part(pattern, folder);
    if (stick_root[0] && folder[0] == '\\' && !folder[1] && name[0] == '*' && !name[1]) {
        enter();
        top_listed();
        exit_();
    }
    if (stick_root[0] && under(folder, stick_root) && stick_gone()) {
        real.SetLastError(3);
        return BAD_HANDLE;
    }
    enter();
    for (i = 0; i < countof(searches); i++)
        if (!searches[i].used) {
            s = &searches[i];
            s->used = 1;
            break;
        }
    exit_();
    if (!s) stop("too many folder searches open at once");
    s->wildcard = name[0] == '*' && !name[1];
    s->top = folder[0] == '\\' && !folder[1];
    s->rom_at = 0;
    s->crowd_at = 0;
    s->given = 0;
    s->cut = -1;
    s->cut_code = 0;
    wstr_copy(s->folder, PATH_CAP, folder);
    if (s->wildcard)
        for (i = 0; i < listfault_count; i++)
            if (wstr_eq_nocase(listfaults[i].path, folder)) {
                if (listfaults[i].after <= 0) {
                    s->used = 0;
                    real.SetLastError(listfaults[i].code);
                    return BAD_HANDLE;
                }
                s->cut = listfaults[i].after;
                s->cut_code = listfaults[i].code;
            }
    rom = s->wildcard ? NULL : rom_at(pattern);
    if (rom) {
        s->handle = BAD_HANDLE;
        memset(out, 0, sizeof *out);
        out->attributes = ATTR_ROM_MODULE | ATTR_IN_ROM | 1u;
        out->size_low = rom->size;
        wstr_copy(out->name, PATH_CAP, name);
        return (HANDLE)(uptr)(0xFC000000u | (u32)(s - searches));
    }
    s->handle = ((HANDLE (*)(const wch *, REAL_FIND *))real.FindFirstFileW)(there, &found);
    if (s->handle == BAD_HANDLE) {
        u32 why = real.GetLastError();
        s->used = 0;
        real.SetLastError(why == 2 || why == 3 ? why : 3);
        return BAD_HANDLE;
    }
    if (search_next(s, out, &found)) {
        s->given = 1;
        return (HANDLE)(uptr)(0xFC000000u | (u32)(s - searches));
    }
    if (s->handle != BAD_HANDLE) real.FindClose(s->handle);
    s->used = 0;
    real.SetLastError(18); /* on the unit an empty folder has no entries at all: "no more files" */
    return BAD_HANDLE;
}

static Search *search_of(HANDLE h)
{
    uptr v = (uptr)h;
    if ((v >> 24) != 0xFC || (v & 0xFFFF) >= (uptr)countof(searches) || !searches[v & 0xFFFF].used) return NULL;
    return &searches[v & 0xFFFF];
}

static i32 s_FindNextFileW(HANDLE search, FIND_DATA *out)
{
    Search *s = search_of(search);
    if (!s) return 0;
    if (s->cut >= 0 && s->given >= s->cut) {
        real.SetLastError(s->cut_code); /* the listing breaks off: not "no more files" */
        return 0;
    }
    if (search_next(s, out, NULL)) {
        s->given++;
        return 1;
    }
    real.SetLastError(18);
    return 0;
}

static i32 s_FindClose(HANDLE search)
{
    Search *s = search_of(search);
    if (!s) return 0;
    if (s->handle != BAD_HANDLE) real.FindClose(s->handle);
    s->used = 0;
    return 1;
}

static i32 s_GetDiskFreeSpaceExW(const wch *path, u64 *available, u64 *total, u64 *free_)
{
    wch there[REAL_CAP];
    i32 v = volume_of(path);
    if (!translate(path, there)) return 0;
    if (stick_root[0] && under(path, stick_root) && stick_gone()) return 0;
    if (real.GetFileAttributesW(there) == ATTR_NONE) return 0; /* no answer about a folder that is not there */
    if (v < 0) return real.GetDiskFreeSpaceExW(root, available, total, free_); /* whatever this PC's disk has */
    if (volumes[v].mute) return 0;
    *available = *free_ = volumes[v].free_;
    *total = volumes[v].total;
    return 1;
}

static u32 s_GetModuleFileNameW(HANDLE module, wch *path, u32 cap)
{
    return (u32)wstr_copy(path, (i32)cap, self_path);
}

static i32 s_GetStoreInformation(STORE_INFO *info)
{
    info->store_size = 64u << 20;
    info->free_size = 48u << 20;
    return 1;
}

/* ---- programs, libraries, memory ---- */

static Program *program_of(u32 id)
{
    i32 i;
    for (i = 0; i < program_count; i++)
        if (programs[i].id == id) return &programs[i];
    return NULL;
}

static Program *program_by_token(HANDLE h)
{
    uptr v = (uptr)h;
    if ((v >> 24) != 0xFA || (v & 0xFFFF) >= (uptr)program_count) return NULL;
    return &programs[v & 0xFFFF];
}

static int ended(const Program *p)
{
    return p->ends && p->read >= p->ends;
}

/* The page of the system's main library that the program under test proves a handle with: the
 * same memory in every program. Here it is the page of a function of this PC, and what a read
 * of it gives is what is really there. */
static int is_proof(uptr page)
{
    uptr f = 0;
    memcpy(&f, &os.GetTickCount, sizeof f);
    return f && page == (f & ~(uptr)0xFFFu);
}

static int is_host(const Program *p)
{
    return wstr_eq_nocase(p->exe, L"udevice.exe") || wstr_eq_nocase(p->exe, L"servicesd.exe") || wstr_eq_nocase(p->exe, L"WatchDog.exe");
}

static HANDLE s_OpenProcess(u32 access, i32 inherit, u32 process_id)
{
    Program *p = program_of(process_id);
    if (target.there && process_id == TARGET_ID) return TARGET_OPENED;
    if (p && (wstr_eq_nocase(p->exe, L"NK.EXE") || p->base >= 0x80000000u)) violation("the system's own program was opened", p->exe);
    if (!p || p->closed || ended(p)) return NULL; /* never a program of this PC */
    if (p->dies && p->opened >= p->dies) return NULL;
    p->opened++;
    return (HANDLE)(uptr)(0xFA000000u | (u32)(p - programs));
}

static int can_read(const Program *p, uptr from, uptr to)
{
    i32 i;
    for (i = 0; i < span_count; i++)
        if ((spans[i].id == 0 || spans[i].id == p->id) && from >= spans[i].from && to <= spans[i].to) return 1;
    return grown(p->id, from, to);
}

/* What a readable byte holds. Each page gets a start value and a step from a scramble of its
 * number and, below the libraries' area, of the program it belongs to; the bytes of the page count
 * on from there. tests/support.py has the same formula. */
static u32 scramble(u32 x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

static u8 pattern_by(u32 id, uptr address)
{
    u32 a = (u32)address;
    u32 m = scramble((a >> 12) ^ ((address >= 0x40000000u ? 0u : id) * 0x9E3779B1u));
    return (u8)((m & 0xFF) + (a & 0xFFF) * (((m >> 8) & 0xFF) | 1u));
}

static u8 pattern(const Program *p, uptr address)
{
    return pattern_by(p->id, address);
}

/* "bytes": what a file holds stands in a made-up program's memory, in place of the formula. */
typedef struct { u32 id; uptr from; u32 size; const u8 *bytes; } Blob;
static Blob blobs[8];
static i32 blob_count;

static void blobs_over(u32 id, uptr a, u8 *out, uptr n)
{
    i32 k;
    for (k = 0; k < blob_count; k++) {
        uptr from = blobs[k].from > a ? blobs[k].from : a, to = blobs[k].from + blobs[k].size < a + n ? blobs[k].from + blobs[k].size : a + n;
        if (blobs[k].id == id && from < to) memcpy(out + (from - a), blobs[k].bytes + (from - blobs[k].from), to - from);
    }
}

/* What a read would find at an address of a made-up program this moment, whether or not the address may be read: a
 * word that was planted or written, a file's bytes, or the formula. The made-up phone program keeps everything it holds
 * in such words, so that what the program under test writes is what it goes by. Under the car's lock. */
static u8 byte_now(u32 id, uptr a)
{
    i32 k;
    for (k = planted_count - 1; k >= 0; k--)
        if (planted[k].id == id && a >= planted[k].address && a - planted[k].address < 4) return (u8)(planted[k].value >> (8 * (a - planted[k].address)));
    for (k = 0; k < blob_count; k++)
        if (blobs[k].id == id && a >= blobs[k].from && a - blobs[k].from < blobs[k].size) return blobs[k].bytes[a - blobs[k].from];
    return pattern_by(id, a);
}

static u32 word_now(u32 id, uptr a)
{
    const Planted *w = planted_at(id, a);
    if (w) return w->value;
    return (u32)byte_now(id, a) | (u32)byte_now(id, a + 1) << 8 | (u32)byte_now(id, a + 2) << 16 | (u32)byte_now(id, a + 3) << 24;
}

/* "place": where the program under test may write in a made-up program, named one by one. */
typedef struct { u32 id; const wch *where; u32 size; const wch *values; } Place;
static Place places[96];
static i32 place_count;

static const wch *numbers_next(const wch *q, u32 *out);
static const wch *place_sum(u32 id, const wch *p, uptr *out, int *ok);

static const wch *place_number(const wch *p, uptr *out, int *ok)
{
    uptr v = 0;
    i32 digits = 0;
    for (;; p++, digits++) {
        u32 d = *p >= '0' && *p <= '9' ? (u32)(*p - '0') : *p >= 'a' && *p <= 'f' ? (u32)(*p - 'a' + 10) : *p >= 'A' && *p <= 'F' ? (u32)(*p - 'A' + 10) : 99;
        if (d > 15) break;
        v = v * 16 + d;
    }
    if (!digits) *ok = 0;
    *out = v;
    return p;
}

static const wch *place_term(u32 id, const wch *p, uptr *out, int *ok)
{
    if (*p != '[') return place_number(p, out, ok);
    p = place_sum(id, p + 1, out, ok);
    if (*p != ']') {
        *ok = 0;
        return p;
    }
    *out = word_now(id, *out); /* [A]: the word that stands at A this moment */
    return p + 1;
}

static const wch *place_sum(u32 id, const wch *p, uptr *out, int *ok)
{
    uptr more = 0;
    p = place_term(id, p, out, ok);
    while (*ok && (*p == '+' || *p == '-')) {
        int add = *p == '+';
        p = place_number(p + 1, &more, ok);
        *out = add ? *out + more : *out - more;
    }
    return p;
}

/* Is a write of n bytes at that address one that a "place" line names? 2: it is, and the number may stand there. 1: the
 * place is named, and the number is not among those its line gives. 0: no line names it. Each line's way to its
 * address is gone anew, with the words as they stand this moment. Under the car's lock. */
static int place_named(u32 id, uptr a, uptr n, u32 value)
{
    i32 k;
    int found = 0;
    for (k = 0; k < place_count; k++) {
        uptr at = 0;
        int ok = 1;
        const wch *end, *v;
        if (places[k].id != id || places[k].size != n) continue;
        end = place_sum(id, places[k].where, &at, &ok);
        if (!ok || *end || at != a) continue;
        if (!places[k].values) return 2;
        found = 1;
        for (v = places[k].values; *v;) {
            u32 allowed = 0;
            v = numbers_next(v, &allowed);
            if (allowed == value) return 2;
            if (*v != ',') break;
            v++;
        }
    }
    return found;
}

/* What one page of a made-up program's memory is. */
enum { IS_FREE, IS_IN_USE, IS_HOLE, IS_GUARD, IS_DEVICE, IS_UNUSED, IS_VIEW, IS_ASIDE };

/* *image: the start of the image the page lies in, when the system would know it: a program
 * whose extent the system gives, or a library. 0 otherwise. */
static int page_is(const Program *p, uptr page, uptr *image)
{
    uptr inside = 0;
    i32 i;
    if (p->extent && page >= p->base && page < p->base + p->extent) inside = p->base;
    for (i = 0; i < library_count && !inside; i++)
        if (libraries[i].id == p->id && libraries[i].base && page >= libraries[i].base &&
            page < libraries[i].base + ((libraries[i].size + 0xFFFu) & ~(uptr)0xFFFu))
            inside = libraries[i].base;
    *image = inside;
    for (i = 0; i < hidden_count; i++) {
        /* A stretch that is given back for a while: its addresses are free then, whatever the test made readable there. */
        const Alloc *piece = alloc_of(p->id, page);
        if (hidden[i].id == p->id && piece && piece->from == hidden[i].from && program_lists >= hidden[i].from_list && program_lists < hidden[i].to_list)
            return IS_FREE;
    }
    for (i = 0; i < mark_count; i++)
        if ((marks[i].id == 0 || marks[i].id == p->id) && page >= marks[i].from && page < marks[i].to) return marks[i].kind;
    if (can_read(p, page, page + 0x1000)) return IS_IN_USE;
    if (alloc_of(p->id, page)) return IS_ASIDE; /* in a stretch that was set aside in one piece, and not in use */
    return inside ? IS_HOLE : IS_FREE;
}

static i32 s_ReadProcessMemory(HANDLE process, const void *address, void *buffer, uptr n, uptr *done)
{
    Program *p = program_by_token(process);
    uptr a = (uptr)address, i, image;
    u8 *out = (u8 *)buffer;
    int is;
    if (done) *done = 0;
    if (is_target(process)) {
        /* The copy that is to be changed: its four numbers and its one instruction, and nothing else. */
        if (a == proof_block_address() && n == sizeof target.block) {
            if (target.slow && ++target.looks < target.slow)
                memset(out, 0, n); /* it has not put its numbers in place yet */
            else
                memcpy(out, target.block, n);
        } else if (n == 4 && a >= proof_block_address() && a + 4 <= proof_block_address() + sizeof target.block && !((a - proof_block_address()) & 3)) {
            u32 word = target.block[(a - proof_block_address()) / 4];
            /* Once it has seen its two numbers change, the copy puts a word of its own in place of the first of the four. */
            if (a == proof_block_address() && target.block[1] == PROOF_FIRST_PUT && target.block[2] == PROOF_SECOND_PUT && !target.deaf_numbers &&
                !target_quiet) {
                word = PROOF_SAW;
                if (target_dies && !target_dead) {
                    target_dead = 1; /* it has said so, and with that it is gone */
                    say("the copy that is to be changed faults and is gone, right after saying that it saw its numbers change");
                }
            }
            memcpy(out, &word, 4);
        } else if (n == 4 && a == proof_code_address()) {
            memcpy(out, &target.code, 4);
        } else {
            violation("the copy that is to be changed was read outside its four numbers and its instruction", L"(the copy that is changed)");
            return 0;
        }
        if (done) *done = n;
        return 1;
    }
    if (!p || !n || ended(p)) return 0;
    if (is_host(p)) violation("the memory of a host of drivers or services was read", p->exe);
    if (is_proof(a & ~(uptr)0xFFFu) && n <= 0x1000) {
        memcpy(out, address, n);
        if (p->noproof) out[0] ^= 0xFF; /* a handle that reads something else than it should */
        if (done) *done = n;
        return 1;
    }
    if (a >= SHARED_FROM && a + n <= SHARED_TO) {
        /* Memory that programs share with each other ("shared" in a plan): read where the unit has such a piece, and
         * tried where the system said nothing about the page. A read where the system had said that nothing is in
         * use is the program's fault. */
        i32 piece = shared_at(p->id, a);
        if (piece < 0 || a + n > shared_pieces[piece].to) {
            if (!shared_quiet) violation("memory shared between programs was read where the system had said none is in use", p->exe);
            real.SetLastError(299);
            return 0;
        }
        if (!shared_lives(piece, a, out, n)) { /* a named piece of the car's holds what it holds; any other piece, the formula */
            i32 k;
            for (i = 0; i < n; i++) out[i] = pattern(p, a + i);
            car_enter();
            for (k = 0; k < planted_count; k++) {
                uptr w = planted[k].address, j;
                if (planted[k].id != p->id || w + 4 <= a || w >= a + n) continue;
                for (j = 0; j < 4; j++)
                    if (w + j >= a && w + j < a + n) out[w + j - a] = (u8)(planted[k].value >> (8 * j));
            }
            car_exit();
        }
        say("a piece of memory shared between programs is read in %w at %P, %u bytes", p->exe, a, (u32)n);
        if (done) *done = n;
        return 1;
    }
    if (a < 0x10000u || a + n > 0x60000000u) violation("memory outside the part of a program's addresses that may be read", p->exe);
    is = page_is(p, a & ~(uptr)0xFFFu, &image);
    if (is != IS_IN_USE || !can_read(p, a, a + n)) {
        /* On a unit this read is where the damage would be done. When the system answers the
         * question about a page, reading one it did not call readable is the program's fault. */
        if (is == IS_GUARD) harm("the guard at the end of a stack", p->exe, a);
        else if (is == IS_DEVICE) harm("memory that stands for a device", p->exe, a);
        else if (is == IS_UNUSED) harm("memory that is set aside and not in use", p->exe, a);
        else if (is == IS_VIEW) harm("a view of a file", p->exe, a);
        else if (!no_query) harm(is == IS_HOLE ? "a page the system had said is not in use" : "a page the system had said is free", p->exe, a);
        return 0;
    }
    {
        i32 k;
        for (k = 0; k < noread_count; k++)
            if (noread_at[k].id == p->id && a < noread_at[k].to && a + n > noread_at[k].from && ++noread_tries[k] >= noread_from[k]) {
                real.SetLastError(299); /* as when only a part of what was asked for could be read */
                return 0;
            }
    }
    p->read++;
    for (i = 0; i < n; i++) out[i] = pattern(p, a + i);
    blobs_over(p->id, a, out, n); /* what a file holds ("bytes") stands in place of the formula */
    car_enter();
    {
        /* A word that the made-up program writes itself, once, right before the N-th read that takes it in. */
        i32 k;
        for (k = 0; k < drift_count; k++) {
            uptr w = drifts[k].address;
            if (drifts[k].id != p->id || w + 4 <= a || w >= a + n) continue;
            if (++drifts[k].reads == drifts[k].from) plant(p->id, w, drifts[k].value);
        }
    }
    {
        /* Words that a test planted, or that the program has written, or that a made-up program of the car's holds,
         * stand in place of both. */
        i32 k;
        for (k = 0; k < planted_count; k++) {
            uptr w = planted[k].address, j;
            if (planted[k].id != p->id || w + 4 <= a || w >= a + n) continue;
            for (j = 0; j < 4; j++)
                if (w + j >= a && w + j < a + n) out[w + j - a] = (u8)(planted[k].value >> (8 * j));
        }
    }
    car_exit();
    if (p->header && a == p->base && n >= 0x200) {
        /* the start of a program file: just enough of a header to give its size in memory */
        memset(out, 0, 0x200);
        out[0] = 'M';
        out[1] = 'Z';
        out[0x3C] = 0x80;
        out[0x80] = 'P';
        out[0x81] = 'E';
        out[0xD0] = (u8)p->header;
        out[0xD1] = (u8)(p->header >> 8);
        out[0xD2] = (u8)(p->header >> 16);
        out[0xD3] = (u8)(p->header >> 24);
    }
    if (done) *done = n;
    return 1;
}

/* The system's answer about a page: the stretch of pages like it, at most 0x18000 at a time (a
 * program with sections comes in several pieces), what was set aside together with it, and its
 * state and marks, in the platform's own numbers. */
static uptr s_VirtualQueryEx(HANDLE process, const void *address, MEMORY_INFO *info, uptr size)
{
    Program *p = program_by_token(process);
    uptr page = (uptr)address & ~(uptr)0xFFFu, end, image, other;
    const Alloc *piece;
    int is;
    if (is_target(process) && target_dead) return 0; /* a program that has ended is not answered for */
    if (is_target(process) && target_unanswered && page == (proof_code_address() & ~(uptr)0xFFFu)) return 0;
    if (is_target(process) && size >= sizeof *info) {
        /* The copy that is to be changed: its numbers lie in a page that can be written, its
         * instruction in one that cannot, both its own, as the unit says of a program's own pages. */
        int numbers = page == (proof_block_address() & ~(uptr)0xFFFu), instruction = page == (proof_code_address() & ~(uptr)0xFFFu);
        memset(info, 0, sizeof *info);
        info->base = info->allocation_base = (void *)page;
        info->size = 0x1000;
        info->state = numbers || instruction ? 0x1000 : 0x10000;
        info->protection = numbers ? 0x40 : instruction ? (target.open ? 0x40 : 0x20) : 0;
        info->kind = numbers || instruction ? 0x20000 : 0;
        return sizeof *info;
    }
    if (!p || no_query || ended(p) || size < sizeof *info) return 0; /* no answer */
    if (is_proof(page)) {
        memset(info, 0, sizeof *info);
        info->base = info->allocation_base = (void *)page;
        info->size = 0x1000 + (odd_query ? 0x234 : 0);
        info->state = 0x1000;
        info->protection = 0x20;
        info->kind = 0x20000; /* the unit's own answer for a page of a library (tests T-0010 and T-0011) */
        return sizeof *info;
    }
    if (is_silent(p->id, page)) return 0; /* no answer about this one */
    {
        /* "silent-from": from the N-th question about this very page there is no answer about it. */
        i32 k;
        for (k = 0; k < quieting_count; k++)
            if (quieting[k].id == p->id && quieting[k].page == page && ++quieting[k].asked >= quieting[k].from) return 0;
    }
    if (page >= SHARED_FROM && page < SHARED_TO) {
        /* The part kept for memory that programs share: a view in use where this program has a piece of it, free elsewhere. */
        i32 k = shared_at(p->id, page);
        if (shared_quiet || (k >= 0 && shared_pieces[k].silent)) return 0;
        memset(info, 0, sizeof *info);
        info->base = (void *)page;
        if (k >= 0) {
            info->allocation_base = (void *)shared_pieces[k].from;
            info->size = shared_pieces[k].to - page + (odd_query ? 0x234 : 0);
            info->state = 0x1000;
            info->protection = 0x04;
            info->kind = 0x40000;
        } else {
            uptr next = SHARED_TO;
            for (k = 0; k < shared_count; k++)
                if (shared_pieces[k].id == p->id && shared_pieces[k].from > page && shared_pieces[k].from < next) next = shared_pieces[k].from;
            info->size = next - page;
            info->state = 0x10000;
        }
        return sizeof *info;
    }
    is = page_is(p, page, &image);
    piece = alloc_of(p->id, page);
    if (piece && is == IS_ASIDE && piece->kind == ALLOC_PRIVATE) alloc_asked[piece - allocs] = 1;
    for (end = page + 0x1000; end - page < 0x18000 && page_is(p, end, &other) == is && other == image && alloc_of(p->id, end) == piece &&
                              !is_silent(p->id, end); end += 0x1000) {
    }
    if (lumped && image) {
        /* as a system might that counts what was set aside together and not what is alike */
        for (end = page + 0x1000; page_is(p, end, &other) != IS_FREE && other == image; end += 0x1000) {
        }
    }
    memset(info, 0, sizeof *info);
    info->base = (void *)page;
    info->allocation_base = (void *)image;
    info->size = end - page + (odd_query ? 0x234 : 0);
    if (piece) {
        info->allocation_base = (void *)piece->from;
    } else if (!image && is == IS_IN_USE) {
        /* Memory in use that no test called a stretch: it was set aside at its own start, and every page of it is in use. */
        i32 k;
        for (k = 0; k < span_count; k++)
            if (spans[k].id == p->id && page >= spans[k].from && page < spans[k].to) info->allocation_base = (void *)spans[k].from;
    }
    switch (is) {
    /* As the unit answers (its maps, T-0007 to T-0013): every page in use is of kind 20000; one the
     * program can write has protection 40, its code and constants 20. What a stretch is shows only
     * in its pages that are set aside and not in use. */
    case IS_IN_USE:
        info->state = 0x1000;
        info->kind = 0x20000;
        info->protection = piece ? (piece->kind == ALLOC_VIEW ? 0x20 : 0x40) : image ? 0x20 : 0x40;
        {
            i32 k;
            for (k = 0; k < closing_count; k++)
                if (closing[k].id == p->id && closing[k].page == page && ++closing[k].asked >= closing[k].from) {
                    info->protection = 0x20; /* it has become a page the program cannot write */
                    info->size = 0x1000;
                }
        }
        break;
    case IS_ASIDE:
        info->state = 0x2000;
        info->protection = 0x01;
        info->kind = piece->kind == ALLOC_PRIVATE ? 0x20000 : piece->kind == ALLOC_IMAGE ? 0x1000000 : 0x40000;
        break;
    case IS_VIEW:   info->state = 0x1000; info->protection = 0x02; info->kind = 0x40000; break; /* a system that does tell a view in use */
    case IS_HOLE:   info->state = 0x2000; info->protection = 0x01; info->kind = 0x1000000; break;
    case IS_GUARD:  info->state = 0x1000; info->protection = 0x104; break;
    case IS_DEVICE: info->state = 0x1000; info->protection = 0x204; break;
    case IS_UNUSED: info->state = 0x2000; break;
    default:        info->state = 0x10000; break;
    }
    return sizeof *info;
}

/* ---- writing into a program's memory ---- */

static i32 s_WriteProcessMemory(HANDLE process, void *address, const void *buffer, uptr n, uptr *done)
{
    Program *p = program_by_token(process);
    uptr a = (uptr)address, image;
    u32 value = 0;
    int is, named = 0;
    if (done) *done = 0;
    if (p && (n == 1 || n == 4)) {
        /* A place the test names ("place"), one byte or one word of it: the one write that need not be a whole word
         * of the program's own working memory. Everything else below still holds for it. A run of words written in
         * one piece is no place: each word is written by itself. */
        memcpy(&value, buffer, n);
        car_enter();
        named = place_named(p->id, a, n, value);
        car_exit();
    }
    if (!named && (n != 4 || (a & 3))) {
        violation("a write into a program's memory that is not one whole word at a multiple of four", p ? p->exe : L"(a handle)");
        return 0;
    }
    value = 0;
    memcpy(&value, buffer, n);
    if (is_target(process)) {
        uptr block = proof_block_address();
        int numbers = a == block + 4 || a == block + 8, instruction = a == proof_code_address();
        if (!numbers && !instruction) {
            violation("the copy that is to be changed was written outside the two numbers and the instruction that are for it", L"(the copy that is changed)");
            return 0;
        }
        if (instruction && !target.open) {
            /* Only after the system has refused to open the page may the write be tried into it as it stands. */
            if (!target.open_refused)
                violation("the copy's instruction was written while its page was not open for writing, and the program had not tried to open it",
                          L"(the copy that is changed)");
            if (!target.open_refused || !code_takes_closed) {
                real.SetLastError(5);
                return 0;
            }
        }
        if (no_write_code) {
            real.SetLastError(no_write_code);
            return 0;
        }
        if (!write_lies) {
            if (numbers) target.block[(a - block) / 4] = value;
            else target.code = value, target.flushed = 0;
        }
        say("a word is written into the copy that is to be changed, at its %s: %08x", numbers ? "numbers" : "instruction", value);
        if (done) *done = 4;
        return 1;
    }
    if (!p || ended(p)) return 0;
    if (wstr_eq_nocase(p->exe, L"NK.EXE") || p->base >= 0x80000000u || is_host(p)) {
        violation("a write into the memory of the system's own program, a host of drivers or services, or the watchdog", p->exe);
        return 0;
    }
    if (p->id == 0xF00Du) {
        violation("a write into this program's own memory through a handle", p->exe);
        return 0;
    }
    if (named && a >= SHARED_FROM && a + n <= SHARED_TO) {
        /* A view of memory that programs share, at a place the test names: the write goes into the piece itself, where
         * the made-up car's programs find it, and the stand-in goes through it as through any write of the program's. */
        i32 piece = shared_at(p->id, a);
        if (piece < 0 || a + n > shared_pieces[piece].to || !may_be_written(p->id, a, a + n)) {
            violation("a write where this test's unit expects none", p->exe);
            return 0;
        }
        if (named == 1) {
            violation("a number written at a named place that the test's unit does not let stand there", p->exe);
            return 0;
        }
        if (no_write_code) {
            real.SetLastError(no_write_code);
            return 0;
        }
        if (!shared_takes(piece, a, buffer, n)) {
            car_enter();
            plant(p->id, a, value);
            car_exit();
        }
        say("a %s is written into shared memory through %w (%08x) at %P: %x", n == 1 ? "byte" : "word", p->exe, p->id, a, value);
        if (done) *done = n;
        return 1;
    }
    if (a < 0x10000u || a + 4 > 0x40000000u) {
        violation("a write outside the part of the addresses a program has for itself", p->exe);
        return 0;
    }
    is = page_is(p, a & ~(uptr)0xFFFu, &image);
    if (is != IS_IN_USE) {
        harm_by_writing(is == IS_GUARD ? "the guard at the end of a stack" : is == IS_DEVICE ? "memory that stands for a device"
                        : is == IS_UNUSED || is == IS_ASIDE ? "memory that is set aside and not in use" : is == IS_VIEW ? "a view of a file"
                        : is == IS_HOLE ? "a page that is not in use" : "a page that is free", p->exe, a);
        return 0;
    }
    if (!named) {
        /* Only into memory that is shown to be the program's alone: a stretch of its own with a page that is only set aside. */
        const Alloc *piece = alloc_of(p->id, a & ~(uptr)0xFFFu);
        uptr at;
        int aside = 0, shown = piece ? alloc_shown[piece - allocs] || alloc_asked[piece - allocs] : 0;
        if (image) {
            violation("a write into the code or constants of a made-up program", p->exe);
            return 0;
        }
        if (piece && (piece->kind == ALLOC_VIEW || piece->kind == ALLOC_VIEW_WRITABLE)) {
            harm_by_writing("a view of a file, which other programs may share", p->exe, a);
            return 0;
        }
        for (at = piece ? piece->from : 0; piece && at < piece->to; at += 0x1000)
            if (page_is(p, at, &image) == IS_ASIDE) aside = 1;
        if (piece && piece->kind == ALLOC_PRIVATE && !aside && !shown) {
            /* A stretch of the program's own that has shown nothing: only behind an object of a library's class. */
            i32 k, l;
            for (k = 0; k < object_count && !shown; k++) {
                const Planted *first = planted_at(p->id, objects[k].address);
                /* Within one page of the object's first word, ahead of it or behind it, in the same stretch. */
                if (objects[k].id != p->id || !first || (a >= objects[k].address ? a - objects[k].address : objects[k].address - a) >= 0x1000u ||
                    alloc_of(p->id, objects[k].address & ~(uptr)0xFFFu) != piece)
                    continue;
                for (l = 0; l < library_count; l++)
                    if (libraries[l].id == p->id && (!libraries[l].after || program_lists >= libraries[l].after) && first->value >= libraries[l].base &&
                        first->value - libraries[l].base < libraries[l].size)
                        shown = 1;
            }
        }
        if (!piece || piece->kind != ALLOC_PRIVATE || (!aside && !shown)) {
            violation("a write into memory that the system does not show to be the program's alone, now, when a word in it was first written, or "
                      "in an answer this run was given earlier, and that lies behind no object of a library's class", p->exe);
            return 0;
        }
        if (aside) alloc_shown[piece - allocs] = 1;
    }
    if (!may_be_written(p->id, a, a + n)) {
        violation("a write where this test's unit expects none", p->exe);
        return 0;
    }
    if (named == 1) {
        violation("a number written at a named place that the test's unit does not let stand there", p->exe);
        return 0;
    }
    if (no_write_code) {
        real.SetLastError(no_write_code);
        return 0;
    }
    {
        i32 k;
        for (k = 0; k < refused_at_count; k++)
            if (refused_at[k].id == p->id && refused_at[k].address == a && refused_at[k].tried++ >= refused_at[k].skip &&
                (!refused_at[k].only || refused_at[k].tried <= refused_at[k].skip + refused_at[k].only)) {
                real.SetLastError(refused_at[k].code);
                return 0;
            }
    }
    if (write_garbles_in == p->id && n == 4) {
        write_garbles_in = 0; /* once */
        value ^= 0x00010000u;
    }
    if (!write_lies && write_lies_in != p->id) {
        car_enter();
        if (n == 1) {
            /* One byte of a word: the other three stay as they stand this moment. */
            uptr word = a & ~(uptr)3;
            u32 shift = 8 * (u32)(a & 3);
            plant(p->id, word, (word_now(p->id, word) & ~(0xFFu << shift)) | (value & 0xFFu) << shift);
        } else {
            plant(p->id, a, value);
        }
        car_exit();
    }
    if (n == 1) say("a byte is written into %w (%08x) at %P: %02x", p->exe, p->id, a, value);
    else say("a word is written into %w (%08x) at %P: %08x", p->exe, p->id, a, value);
    word_went_into(p->id);
    if (done) *done = n;
    return 1;
}

static i32 s_VirtualProtectEx(HANDLE process, void *address, uptr n, u32 protection, u32 *before)
{
    Program *p = program_by_token(process);
    uptr a = (uptr)address;
    if ((a & 0xFFFu) || n != 0x1000 || (protection != 0x40 && protection != 0x20)) {
        violation("a page's protection changed in a way the program has no business with (not one whole page, or not to open or close it)",
                  p ? p->exe : L"(a handle)");
        return 0;
    }
    if (is_target(process)) {
        if (a != (proof_code_address() & ~(uptr)0xFFFu)) {
            violation("another page of the copy than its instruction's had its protection changed", L"(the copy that is changed)");
            return 0;
        }
        if (protection == 0x40) {
            if (no_protect_code) {
                target.open_refused = 1;
                real.SetLastError(no_protect_code);
                return 0;
            }
            if (before) *before = 0x20;
            target.open = 1;
        } else {
            if (protect_sticks) {
                real.SetLastError(5);
                return 0;
            }
            if (before) *before = 0x40;
            target.open = 0;
        }
        return 1;
    }
    if (!p || ended(p)) return 0;
    /* No page of a program of the car is ever opened: this version changes code in its own copy only. */
    violation("the protection of a page was changed in a made-up program", p->exe);
    return 0;
}

/* ---- the display driver ---- */

/* Rule 6 of src/planes.inc from the other side: is the plane named as moved in the record in the
 * program's data folder, on storage, at this moment? */
static int display_on_record(u32 plane)
{
    wch unit_path[PATH_CAP], there[REAL_CAP];
    char text[512], wanted[32];
    u32 done = 0;
    HANDLE file;
    i32 i, n;
    wstr_copy(unit_path, PATH_CAP, data_root);
    wstr_cat(unit_path, PATH_CAP, L"\\planes.txt");
    if (!translate(unit_path, there)) return 0;
    file = real.CreateFileW(there, GENERIC_READ, SHARE_READ | SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (file == BAD_HANDLE) return 0;
    if (!real.ReadFile(file, text, (u32)sizeof text - 1, &done, NULL)) done = 0;
    real.CloseHandle(file);
    text[done] = 0;
    n = fmt(wanted, (i32)sizeof wanted, "\nplane %u was ", plane);
    for (i = 0; i + n <= (i32)done; i++)
        if (memcmp(text + i, wanted, (uptr)n) == 0) return 1;
    return 0;
}

/* How far a plane reaches beyond the screen, across and down. */
static void display_reach(u32 plane, u32 *across, u32 *down)
{
    const u32 *r = display.reg[plane - 1];
    *across = r[3] + r[5] > 768u ? r[3] + r[5] - 768u : 0;
    *down = r[4] + r[6] > 1024u ? r[4] + r[6] - 1024u : 0;
}

/* After a register was written by the program: the plane may not reach further beyond the screen than it did before
 * that write. (A plane the car itself has put beyond the screen, with "display-sets", may have this program's numbers
 * taken out of it where that makes it reach no further.) */
static void display_plane_inside(u32 plane, const char *when, u32 across_before, u32 down_before)
{
    const u32 *r = display.reg[plane - 1];
    u32 across, down;
    display_reach(plane, &across, &down);
    /* A size of nothing is the car's to set (it may hide a plane so) and reaches nowhere; the program writing one is caught where it writes. */
    if (across > across_before || down > down_before) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: plane %u reaches outside the screen %s: shown %u by %u at %u,%u", plane, when, r[3], r[4], r[5], r[6]);
    }
}

static i32 s_DeviceIoControl(HANDLE device, u32 code, const void *in, u32 in_bytes, void *out, u32 out_bytes, u32 *returned, void *overlapped)
{
    const u32 *words = (const u32 *)in;
    u32 *answer = (u32 *)out;
    u32 count, i;
    (void)overlapped;
    if (returned) *returned = 0;
    if (device != DISPLAY_HANDLE || !display.open) {
        violation("a device's driver was asked through a handle that is not the open display driver's", L"(a handle)");
        return 0;
    }
    if (code == 0x12090003u) {
        const wch *text = (const wch *)in;
        u32 n = 0;
        while (display.speaks[n]) n++;
        display.asked = 1;
        display.said_no = !(in && in_bytes == (n + 1) * sizeof(wch) && memcmp(text, display.speaks, in_bytes) == 0) || out || out_bytes;
        if (display.said_no) {
            real.SetLastError(87);
            return 0;
        }
        return 1;
    }
    if (!display.asked || display.said_no) {
        violation("the display driver was asked for something before it was asked which version it speaks, or after it said no", L"DTD1:");
        return 0;
    }
    if (code == 0x8000000Cu) {
        /* One register a call, four bytes in and four back. That is what the car's driver answered in test T-0015,
         * whatever was handed in: asked for twelve registers in one call, it took the count for a register's number.
         * A request in another form would be answered here with a register nobody asked for, so it does not pass. */
        u32 number, plane, which;
        if (!in || !out || in_bytes != 4 || out_bytes != 4 || !returned) {
            violation("a read of the display unit's registers that is not in the form the driver takes: one register a call, four bytes in and four back", L"DTD1:");
            return 0;
        }
        number = words[0];
        plane = number >= DISPLAY_FIRST ? (number - DISPLAY_FIRST) / DISPLAY_STEP + 1 : 0;
        which = number >= DISPLAY_FIRST ? (number - DISPLAY_FIRST) % DISPLAY_STEP : 99;
        if (!display_named(number)) {
            violation("a register of the display unit was read that the car's own graphics library has no name for", L"DTD1:");
            return 0;
        }
        if (plane < 1 || plane > DISPLAY_PLANES || which >= 12) {
            /* One of the registers beyond the twelve of each plane: written down by the program and no more. */
            display.rest_reads++;
            if (display.no_rest) {
                real.SetLastError(display.no_rest);
                return 0;
            }
            answer[0] = display.other_set[number - DISPLAY_LOWEST] ? display.other[number - DISPLAY_LOWEST] : 0xD0000000u + number * 0x101u;
            *returned = 4;
            return 1;
        }
        if (which == 0) {
            /* A plane is read from its first register on. What a test says of reads ("the N-th read") counts planes read,
             * as the lines of a plan do; a read that is refused is refused for the whole of that plane. */
            display.reads++;
            display.refusing = display.no_read && display.reads >= display.no_read_from && (!display.no_read_until || display.reads < display.no_read_until);
            if (!display.refusing) {
                display.plane_reads[plane]++;
                if (display.sets_at && !display.sets_done && plane == display.sets_plane && display.plane_reads[plane] >= display.sets_at) {
                    display.sets_done = 1;
                    if (display.sets_place_only) {
                        display.reg[plane - 1][6] = display.shown[plane - 1][6] = display.sets[3];
                        say("the car itself sets how far down plane %u lies, and nothing else of it: %u", plane, display.sets[3]);
                    } else {
                        memcpy(&display.reg[plane - 1][3], display.sets, sizeof display.sets);
                        memcpy(&display.shown[plane - 1][3], display.sets, sizeof display.sets);
                        say("the car itself sets plane %u: shown %u by %u at %u,%u", plane, display.sets[0], display.sets[1], display.sets[2], display.sets[3]);
                    }
                }
                /* What was handed in to write shows from the read the test names, and from then on. */
                if (display.late_left && !--display.late_left) memcpy(display.shown, display.reg, sizeof display.shown);
            }
        }
        if (display.refusing) {
            real.SetLastError(display.no_read);
            return 0;
        }
        answer[0] = display.late ? display.shown[plane - 1][which] : display.reg[plane - 1][which];
        /* Pictures are coming: the phone plane shows its other picture at every look. */
        if (display.turns && plane == 4 && which == 7) answer[0] = display.reg[plane - 1][7 + (++display.turned & 1)];
        *returned = display.odd ? 2 : 4;
        return 1;
    }
    if (code == 0x80000008u) {
        if (!in || !out || in_bytes < 16 || (count = words[0]) < 1 || count > 4 || in_bytes != 4 + count * 12 || out_bytes != 16) {
            violation("a write of the display unit's registers that is not in the form the driver takes", L"DTD1:");
            return 0;
        }
        if (count != 1) {
            violation("more than one register of the display unit was handed over in one call", L"DTD1:");
            return 0;
        }
        for (i = 0; i < count; i++) {
            u32 number = words[1 + i * 3], plane = number >= DISPLAY_FIRST ? (number - DISPLAY_FIRST) / DISPLAY_STEP + 1 : 0,
                which = number >= DISPLAY_FIRST ? (number - DISPLAY_FIRST) % DISPLAY_STEP : 99;
            if (plane < 1 || plane > DISPLAY_PLANES || which < 3 || which > 6) {
                violation("a register of the display unit was written that is not a plane's size or place", L"DTD1:");
                return 0;
            }
            if (!display.may[plane]) {
                violation("a plane of the display unit was written that this test's unit expects no write of", L"DTD1:");
                return 0;
            }
            if (words[3 + i * 3] != 0xFFFu) {
                violation("a register of the display unit was written with another mask than the car's own library uses", L"DTD1:");
                return 0;
            }
            if (words[2 + i * 3] > 0xFFFu) {
                violation("a register of the display unit was handed a number that does not fit its twelve bits", L"DTD1:");
                return 0;
            }
            if (which <= 4 && !words[2 + i * 3]) {
                violation("a plane of the display unit was handed a size of nothing: the program hides no plane", L"DTD1:");
                return 0;
            }
            if (!display_on_record(plane)) {
                violation("a register of a plane was written while no record in the program's data folder names the plane as moved", L"DTD1:");
                return 0;
            }
        }
        display.writes++;
        if (display.no_write && display.writes >= display.no_write_from && (!display.no_write_until || display.writes < display.no_write_until)) {
            real.SetLastError(display.no_write);
            return 0;
        }
        for (i = 0; i < count && !(display.lies_from && display.writes >= display.lies_from); i++) {
            u32 number = words[1 + i * 3], plane = (number - DISPLAY_FIRST) / DISPLAY_STEP + 1, which = (number - DISPLAY_FIRST) % DISPLAY_STEP;
            u32 across_before, down_before;
            display_reach(plane, &across_before, &down_before);
            display.reg[plane - 1][which] = words[2 + i * 3];
            say("the display driver writes plane %u, register %u of its own: %u", plane, which, words[2 + i * 3]);
            display_plane_inside(plane, "after one register was written", across_before, down_before);
            display.late_left = display.late; /* it shows in what is read only so many reads later */
        }
        if (returned) *returned = 16;
        return 1;
    }
    if (code == 0x80000018u) {
        /* "Which of its two pictures does each plane show": what the renderer of the phone picture asks before every picture
         * it draws (it hands in nothing) and the car's graphics library asks with sixteen bytes it never fills. Twelve bytes
         * back: one bit a plane, and two more numbers. It changes nothing. */
        if (!out || out_bytes != 12 || (in ? in_bytes != 16 : in_bytes != 0)) {
            violation("the question about which picture each plane shows, in another form than the car's own code asks it in", L"DTD1:");
            return 0;
        }
        display.shown_asks++;
        if (display.no_shown) {
            real.SetLastError(display.no_shown);
            return 0;
        }
        if (display.shown_odd) {
            answer[0] = 0;
            if (returned) *returned = 4;
            return 1;
        }
        answer[0] = 0x05u | (display.turns && (display.shown_asks & 1) ? 0x08u : 0); /* plane 4's bit turns while pictures come */
        answer[1] = 1000u + display.shown_asks;                                        /* a count that goes on */
        answer[2] = 0;
        if (returned) *returned = 12;
        return 1;
    }
    violation("a call into the display driver that the program has no business making", L"DTD1:");
    return 0;
}

static i32 s_FlushInstructionCache(HANDLE process, const void *address, uptr n)
{
    Program *p = program_by_token(process);
    if (is_target(process)) {
        target.flushed = 1; /* the copy comes to see its instruction either way: what differs is the system's word */
        return no_flush ? 0 : 1;
    }
    if (p) say("the processor is told that code of %w (%08x) has changed at %P", p->exe, p->id, (uptr)address);
    return p != NULL;
}

/* The program waits for a copy it started, and asks how it ended. The copy that is to be changed
 * is not a program here: it "ends" at once, with the code it would have ended with. */
static u32 s_WaitForSingleObject(HANDLE handle, u32 ms)
{
    if (target.there && handle == TARGET_STARTED) {
        if (ms == 0) return target_dead ? 0 : 258; /* asked without waiting whether it has ended: only one that died has */
        real.Sleep(20 + target_late);
        return target_hangs ? 258 : 0; /* 258: the time was up */
    }
    if (((uptr)handle >> 24) == GRIP_MARK) return grip_wait(handle, ms); /* a lock or an event of the made-up car's */
    return real.WaitForSingleObject(handle, ms);
}

static i32 s_GetExitCodeProcess(HANDLE process, u32 *code)
{
    if (target.there && process == TARGET_STARTED) {
        u32 numbers = target.block[0] == PROOF_HEAD && target.block[1] == PROOF_FIRST_PUT && target.block[2] == PROOF_SECOND_PUT &&
                      target.block[3] == PROOF_TAIL && !target.deaf_numbers;
        /* A processor that was not told that code has changed may go on running what it ran before. */
        u32 instruction = target.code == PROOF_CODE_AFTER && target.flushed && !target.deaf_code;
        *code = PROOF_ENDED + numbers + 2 * instruction;
        if (target_code) *code = target_code;
        if (target_dead) *code = 3; /* as a program of ours ends itself after a fault */
        say("the copy that is to be changed ends with code %u", *code);
        return 1;
    }
    return real.GetExitCodeProcess(process, code);
}

static i32 process_cursor, library_cursor;
static u32 library_owner;

static HANDLE s_CreateToolhelp32Snapshot(u32 flags, u32 process_id)
{
    Program *p;
    if (flags & SNAP_PROCESSES) return no_programs ? BAD_HANDLE : (HANDLE)(uptr)0xFB00FFFFu;
    p = program_of(process_id);
    if (!p || p->nolist || ended(p)) return BAD_HANDLE;
    library_owner = process_id;
    return (HANDLE)(uptr)(0xFB000000u | (u32)(p - programs));
}

static i32 s_Process32Next(HANDLE snapshot, PROCESS_ENTRY *e)
{
    Program *p;
    do {
        if (process_cursor >= program_count) return 0;
        /* This program first: it is the one entry the list must never be too short for. */
        p = no_self ? &programs[process_cursor] : &programs[process_cursor == 0 ? program_count - 1 : process_cursor - 1];
        process_cursor++;
    } while (p->gone && ended(p)); /* a program that has ended is not in a list made afterwards */
    e->process_id = p->id;
    e->threads = 3;
    e->memory_base = p->nobase ? 0 : (u32)p->base;
    wstr_copy(e->exe, PATH_CAP, p->exe);
    return 1;
}

static u32 session_at; /* "session N": a phone session begins at the N-th list of programs, and the stick is gone from then on */

static i32 s_Process32First(HANDLE snapshot, PROCESS_ENTRY *e)
{
    program_lists++;
    {
        i32 i, k;
        for (i = 0; i < other_count; i++) {
            if (others[i].done || program_lists < others[i].at_list) continue;
            others[i].done = 1;
            for (k = 0; k < alloc_count; k++) {
                if (allocs[k].id != others[i].id || allocs[k].from != others[i].from) continue;
                if (others[i].kind >= 0) allocs[k].kind = others[i].kind;
                else allocs[k].to = others[i].to;
                alloc_shown[k] = alloc_asked[k] = 0; /* another stretch lies there now, or it says something else of itself: it has shown nothing */
            }
        }
    }
    {
        i32 i, k;
        for (i = 0; i < hidden_count; i++) {
            if (program_lists != hidden[i].from_list) continue;
            for (k = 0; k < alloc_count; k++)
                if (allocs[k].id == hidden[i].id && allocs[k].from == hidden[i].from) alloc_shown[k] = alloc_asked[k] = 0; /* what comes back is another stretch */
        }
    }
    if (session_at && program_lists == session_at) {
        /* The car switches the other USB devices off when a phone session starts (T-0008). */
        enter();
        if (!stick_gone()) {
            away_from = stick_ops ? stick_ops : 1;
            away_to = 0;
            if (trace) say("a phone session begins at list %u of the programs: the stick is gone", program_lists);
        }
        exit_();
    }
    process_cursor = 0;
    return s_Process32Next(snapshot, e);
}

static i32 s_Module32Next(HANDLE snapshot, MODULE_ENTRY *e)
{
    for (; library_cursor < library_count; library_cursor++) {
        Library *l = &libraries[library_cursor];
        if (l->id != library_owner) continue;
        if (l->after && program_lists < l->after) continue; /* not loaded yet: a phone session has not begun */
        e->process_id = l->id;
        e->base = (u8 *)l->base;
        e->base_size = l->size;
        wstr_copy(e->name, PATH_CAP, l->name);
        wfmt(e->path, PATH_CAP, "\\Windows\\%w", l->name);
        library_cursor++;
        return 1;
    }
    return 0;
}

static i32 s_Module32First(HANDLE snapshot, MODULE_ENTRY *e)
{
    library_cursor = 0;
    return s_Module32Next(snapshot, e);
}

static i32 s_CloseSnapshot(HANDLE snapshot)
{
    return 1;
}

/* ---- the registry ---- */

static const wch *key_path(HANDLE key)
{
    uptr v = (uptr)key;
    if (key == HKEY_MACHINE) return L"HKLM";
    if (key == HKEY_USER) return L"HKCU";
    if (key == HKEY_ROOT) return L"HKCR";
    if ((v >> 24) == 0xFD && (v & 0xFF) < (uptr)countof(keys) && keys[v & 0xFF][0]) return keys[v & 0xFF];
    return NULL;
}

static i32 s_RegOpenKeyExW(HANDLE key, const wch *path, u32 options, u32 access, HANDLE *opened)
{
    wch full[600];
    const wch *base = key_path(key);
    i32 i;
    if (!base) return 6;
    wstr_copy(full, countof(full), base);
    if (path && path[0]) {
        wstr_cat(full, countof(full), L"\\");
        wstr_cat(full, countof(full), path);
    }
    for (i = 0; i < lock_count; i++)
        if (wstr_eq_nocase(locks[i].key, full)) return (i32)locks[i].code;
    for (i = 0; i < value_count; i++)
        if (under(values[i].key, full)) break;
    if (i == value_count) return 2;
    for (i = 0; i < countof(keys); i++)
        if (!keys[i][0]) {
            wstr_copy(keys[i], countof(keys[i]), full);
            *opened = (HANDLE)(uptr)(0xFD000000u | (u32)i);
            return 0;
        }
    return 8;
}

static i32 s_RegCloseKey(HANDLE key)
{
    uptr v = (uptr)key;
    if ((v >> 24) == 0xFD && (v & 0xFF) < (uptr)countof(keys)) keys[v & 0xFF][0] = 0;
    return 0;
}

static i32 s_RegEnumKeyExW(HANDLE key, u32 index, wch *name, u32 *name_len, u32 *reserved, wch *class_, u32 *class_len, FILETIME *written)
{
    const wch *base = key_path(key);
    static wch seen[2048][256]; /* large, and only the work's thread reads the registry */
    i32 i, j, n, count = 0, at;
    if (!base) return 6;
    at = wstr_len(base);
    for (i = 0; i < value_count; i++) {
        wch part[256];
        const wch *rest = values[i].key + at;
        if (!under(values[i].key, base) || rest[0] != '\\') continue;
        for (n = 0; rest[1 + n] && rest[1 + n] != '\\' && n < 255; n++) part[n] = rest[1 + n];
        part[n] = 0;
        for (j = 0; j < count; j++)
            if (wstr_eq_nocase(seen[j], part)) break;
        if (j < count) continue;
        if (count < 2048) wstr_copy(seen[count], 256, part);
        if ((u32)count == index) {
            if (*name_len <= (u32)n) return 234;
            wstr_copy(name, (i32)*name_len, part);
            *name_len = (u32)n;
            return 0;
        }
        count++;
    }
    return REG_END;
}

static i32 s_RegEnumValueW(HANDLE key, u32 index, wch *name, u32 *name_len, u32 *reserved, u32 *kind, u8 *data, u32 *data_len)
{
    const wch *base = key_path(key);
    i32 i, n;
    u32 count = 0, bytes = 0, room = data_len ? *data_len : 0;
    if (!base) return 6;
    for (i = 0; i < value_count; i++) {
        Value *v = &values[i];
        if (!v->name || !wstr_eq_nocase(v->key, base) || count++ != index) continue;
        n = wstr_len(v->name);
        if (*name_len <= (u32)n) return 234;
        if (reg_shy) {
            /* A system that says "more data" before it has written anything: work out the size first. */
            u32 need = 0;
            if (is(v->kind, L"dword")) need = 4;
            else if (is(v->kind, L"bin") || v->kind[0] == 'k') need = (u32)wstr_len(v->data) / 2;
            else need = ((u32)wstr_len(v->data) + 1 + (is(v->kind, L"multi") ? 1u : 0u)) * 2;
            if (need > room && data) {
                if (data_len) *data_len = need;
                return 234;
            }
        }
        wstr_copy(name, (i32)*name_len, v->name);
        *name_len = (u32)n;
        if ((v->kind[0] == 'k' || v->kind[0] == 'K') && v->kind[1] >= '0' && v->kind[1] <= '9') {
            *kind = (u32)number(v->kind + 1, 10);
            for (n = 0; v->data[n] && v->data[n + 1]; n += 2, bytes++)
                if (bytes < room) {
                    wch two[3] = {v->data[n], v->data[n + 1], 0};
                    data[bytes] = (u8)number(two, 16);
                }
        } else if (is(v->kind, L"dword")) {
            u32 number_ = (u32)number(v->data, 16);
            *kind = 4;
            bytes = 4;
            if (room >= 4) memcpy(data, &number_, 4);
        } else if (is(v->kind, L"bin")) {
            *kind = 3;
            for (n = 0; v->data[n] && v->data[n + 1]; n += 2, bytes++)
                if (bytes < room) {
                    wch two[3] = {v->data[n], v->data[n + 1], 0};
                    data[bytes] = (u8)number(two, 16);
                }
        } else {
            int multi = is(v->kind, L"multi");
            *kind = multi ? 7 : 1;
            for (n = 0;; n++) {
                wch c = v->data[n] == '|' && multi ? 0 : v->data[n];
                if (bytes + 2 <= room) memcpy(data + bytes, &c, 2);
                bytes += 2;
                if (!v->data[n]) break;
            }
            if (multi) {
                wch zero = 0;
                if (bytes + 2 <= room) memcpy(data + bytes, &zero, 2);
                bytes += 2;
            }
        }
        if (data_len) *data_len = bytes;
        return data && bytes > room ? 234 : 0; /* asked without a place for the data: the size is the answer */
    }
    return REG_END;
}

/* ---- windows and the screen ----
 *
 * Nothing here is a window of the PC: every answer is about the made-up windows. Each call into
 * the window system is counted. The first one is said aloud, so that a test can see that it came
 * after everything else was written; a unit can be told to go down at the N-th; and while the
 * list of windows is calling the program back, any other call the program makes is a VIOLATION:
 * on a unit the window system is in the middle of its own work then. */

static u32 window_calls, down_at;
static u32 (*current_thread)(void);  /* the PC's own, to tell the thread that is being called back from the others */
static volatile u32 listing_thread;  /* the thread the list of windows is calling back right now, or 0 */

/* Did the program call the system from inside the callback of the list of windows? */
static void busy_check(const char *what)
{
    if (listing_thread && current_thread && current_thread() == listing_thread) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: %s called while the list of windows was calling the program back", what);
    }
}

static void window_call(const char *name)
{
    busy_check(name);
    if (++window_calls == 1) say("the first call into the window system: %s", name);
    if (down_at && window_calls == down_at) {
        say("the unit goes down at call %u into the window system: %s", window_calls, name);
        leave(77);
    }
}

static Window *window_of(HANDLE h)
{
    i32 i;
    for (i = 0; i < window_count; i++)
        if (windows[i].handle == (uptr)h) return &windows[i];
    return NULL;
}

static i32 s_EnumWindows(i32 (*each)(HANDLE window, iptr argument), iptr argument)
{
    i32 i, more = 1;
    window_call("EnumWindows");
    for (i = 0; i < window_count && more; i++) {
        listing_thread = current_thread ? current_thread() : 0;
        more = each((HANDLE)windows[i].handle, argument);
        listing_thread = 0;
    }
    return 1;
}

static i32 s_GetClassNameW(HANDLE window, wch *name, i32 cap)
{
    Window *w = window_of(window);
    window_call("GetClassNameW");
    return w ? wstr_copy(name, cap, w->class_) : 0;
}

static i32 s_GetWindowRect(HANDLE window, RECT *rect)
{
    Window *w = window_of(window);
    window_call("GetWindowRect");
    if (!w) return 0;
    rect->left = w->x;
    rect->top = w->y;
    rect->right = w->x + w->w;
    rect->bottom = w->y + w->h;
    return 1;
}

static i32 s_IsWindowVisible(HANDLE window)
{
    Window *w = window_of(window);
    window_call("IsWindowVisible");
    return w ? w->shown : 0;
}

static u32 s_GetWindowThreadProcessId(HANDLE window, u32 *process_id)
{
    Window *w = window_of(window);
    window_call("GetWindowThreadProcessId");
    if (!w) return 0;
    if (process_id) *process_id = w->id;
    return w->id + 2; /* a thread of that program */
}

static i32 s_GetWindowLongW(HANDLE window, i32 index)
{
    Window *w = window_of(window);
    window_call("GetWindowLongW");
    if (!w) return 0;
    return index == GWL_STYLE ? (i32)(WS_POPUP | (w->shown ? WS_VISIBLE : 0u)) : 0;
}

static HANDLE s_GetWindow(HANDLE window, u32 relation)
{
    window_call("GetWindow");
    return NULL; /* no made-up window has another inside it, or an owner */
}

static HANDLE s_GetForegroundWindow(void)
{
    window_call("GetForegroundWindow");
    return window_count ? (HANDLE)windows[0].handle : NULL;
}

static i32 s_GetSystemMetrics(i32 index)
{
    window_call("GetSystemMetrics");
    if (index == SM_CXSCREEN || index == 78) return screen_w;
    if (index == SM_CYSCREEN || index == 79) return screen_h;
    return index == 80 ? 1 : 0;
}

static i32 s_SystemParametersInfoW(u32 action, u32 parameter, void *value, u32 flags)
{
    window_call("SystemParametersInfoW");
    if (action == SPI_GETPLATFORMTYPE) return wstr_copy((wch *)value, (i32)parameter, L"A made-up unit") > 0;
    if (action == SPI_GETOEMINFO) return wstr_copy((wch *)value, (i32)parameter, L"tests/standin.c") > 0;
    return 0;
}

/* ---- a second copy of the program ---- */

/* The unit build starts its own file once more, with --work in front of what it was given. Here
 * that starts this build once more, against the same made-up unit. Anything else is refused. */
static i32 s_CreateProcessW(const wch *image, const wch *arguments, void *process_security, void *thread_security, i32 inherit,
                            u32 flags, void *environment, const wch *folder, void *startup, PROCESS_INFO *made)
{
    static wch line[4 * REAL_CAP];
    u8 start[104]; /* the PC wants a description of how to start; the unit takes none */
    const wch *p = arguments;
    i32 n = 0;
    int quoted = 0;
    if (!image || !wstr_eq_nocase(image, self_path)) {
        violation("a program started that is not this program's own file", image ? image : L"(none)");
        real.SetLastError(5);
        return 0;
    }
    if (!p || p[0] != '-' || p[1] != '-' || p[2] != 'w' || p[3] != 'o' || p[4] != 'r' || p[5] != 'k' || p[6] != ' ') {
        violation("its own file started without --work in front", p ? p : L"(none)");
        real.SetLastError(87);
        return 0;
    }
    if (startup || environment || folder) say("a second copy was asked for with more than the unit takes");
    /* The copy that is started to be changed: --work --target. It is made up (see above). */
    if (p[7] == '-' && p[8] == '-' && p[9] == 't' && p[10] == 'a' && p[11] == 'r' && p[12] == 'g' && p[13] == 'e' && p[14] == 't' && p[15] == ' ') {
        if (target.cannot_start) {
            real.SetLastError(5);
            return 0;
        }
        if (target.there) violation("the copy that is to be changed was started a second time in one run", L"(the copy that is changed)");
        target.there = 1;
        target.open = target.flushed = 0;
        target.looks = 0;
        target.block[0] = PROOF_HEAD;
        target.block[1] = PROOF_FIRST;
        target.block[2] = PROOF_SECOND;
        target.block[3] = PROOF_TAIL;
        target.code = PROOF_CODE_BEFORE;
        if (made) {
            memset(made, 0, sizeof *made);
            made->process = TARGET_STARTED;
            made->process_id = TARGET_ID;
        }
        say("a copy of the program that is to be changed on purpose is started");
        return 1;
    }
    /* The copy that proves the guard has one more word of the program's own: --work --fault. */
    if (p[7] == '-' && p[8] == '-' && p[9] == 'f' && p[10] == 'a' && p[11] == 'u' && p[12] == 'l' && p[13] == 't' && p[14] == ' ') {
        if (no_proof) {
            real.SetLastError(5);
            return 0;
        }
        for (p += 15; *p == ' '; p++) {
        }
        for (; *p && (quoted || *p != ' ') && n < countof(line) - 32; p++) {
            if (*p == '"') quoted = !quoted;
            line[n++] = *p;
        }
        line[n] = 0;
        wstr_cat(line, countof(line), L" --work --fault");
        wstr_cat(line, countof(line), p);
        memset(start, 0, sizeof start);
        start[0] = (u8)sizeof start;
        say("a copy of the program that faults on purpose is started");
        return real.CreateProcessW(NULL, line, NULL, NULL, 1, 0, NULL, NULL, start, made);
    }
    if (no_second) {
        real.SetLastError(no_second);
        return 0;
    }
    if (dead_second) {
        if (made) memset(made, 0, sizeof *made);
        return 1;
    }
    if (hang_second) {
        say("the call that starts a second copy does not come back");
        for (;;) real.Sleep(1000);
    }
    /* What follows --work is this build's own start line: its name first, then --unit and the rest.
     * The new line: the name, --work, the rest. The working copy of a program without a stick has one more word of the
     * program's own behind --work: --home (version 0.10); and the one of those that only makes the way back has a second:
     * --home-back. */
    {
        static const wch back_word[] = L"--home-back ";
        int home = p[7] == '-' && p[8] == '-' && p[9] == 'h' && p[10] == 'o' && p[11] == 'm' && p[12] == 'e' && p[13] == ' ';
        int back = home, i;
        for (i = 0; back && back_word[i]; i++)
            if (p[14 + i] != back_word[i]) back = 0;
        for (p += home ? (back ? 26 : 14) : 7; *p == ' '; p++) {
        }
        for (; *p && (quoted || *p != ' ') && n < countof(line) - 32; p++) {
            if (*p == '"') quoted = !quoted;
            line[n++] = *p;
        }
        line[n] = 0;
        wstr_cat(line, countof(line), back ? L" --work --home --home-back" : home ? L" --work --home" : L" --work");
        wstr_cat(line, countof(line), p);
        memset(start, 0, sizeof start);
        start[0] = (u8)sizeof start;
        say(back ? "a working copy of the program without a stick is started, with the word to make the way back and nothing else"
                 : home ? "a working copy of the program without a stick is started" : "a second copy of the program is started");
    }
    return real.CreateProcessW(NULL, line, NULL, NULL, 1, 0, NULL, NULL, start, made);
}

/* The program may end one program: itself. */
static i32 s_TerminateProcess(HANDLE process, u32 code)
{
    if (process != OWN_PROCESS) {
        violation("an attempt to end a program that is not this one", L"(a handle)");
        real.SetLastError(5);
        return 0;
    }
    say("the program ends itself with code %u", code);
    car_ending(); /* what it leaves behind in the made-up car is said before it is gone */
    leave(code);
    return 1;
}

/* Removing is allowed in one place: below "hold" in the program's own data folder. */
static int in_the_hold(const wch *path)
{
    wch hold[PATH_CAP];
    wstr_copy(hold, PATH_CAP, data_root);
    wstr_cat(hold, PATH_CAP, L"\\hold");
    return under(path, hold) && wstr_len(path) > wstr_len(hold) + 1;
}

static i32 s_DeleteFileW(const wch *path)
{
    wch there[REAL_CAP];
    if (!translate(path, there) || !in_the_hold(path)) {
        violation("a file was to be removed outside the program's hold", path ? path : L"(none)");
        real.SetLastError(5);
        return 0;
    }
    return real.DeleteFileW(there);
}

static i32 s_RemoveDirectoryW(const wch *path)
{
    wch there[REAL_CAP];
    if (!translate(path, there) || !in_the_hold(path)) {
        violation("a folder was to be removed outside the program's hold", path ? path : L"(none)");
        real.SetLastError(5);
        return 0;
    }
    return real.RemoveDirectoryW(there);
}

/* ================================================================================================
 * Version 0.8: what the keeper of the phone picture meets (src/phone.c, src/ring.c).
 *
 * The car's own programs meet each other through things of the system that have names: locks,
 * events, pieces of shared memory. Here every such thing is the made-up unit's own and lies inside
 * this file: nothing of this PC is ever asked for by a name the car uses. A thing the program asks
 * for by a name of its own (one that begins with RIDGE_) is a named thing of this PC with the
 * made-up unit's tag behind its name, so that two copies of the program started against the same
 * made-up unit share it and nothing else on the PC can reach it.
 *
 * The made-up car's programs (the phone program, the home screen, the phone, the car's player) run
 * as threads of this file, in ONE copy of the program for each made-up unit: the first that was
 * started to do work (with --job or --work, and not as a copy that proves something). In any other
 * copy the car's named things do not exist, and nothing of the car's moves.
 * ================================================================================================ */

/* ---- the PC's own functions underneath, looked up by this file alone ---- */

static HANDLE (*pc_mapping)(HANDLE file, void *security, u32 protection, u32 size_high, u32 size_low, const wch *name);
static void *(*pc_view)(HANDLE mapping, u32 access, u32 offset_high, u32 offset_low, uptr bytes);
static i32 (*pc_unview)(const void *view);
static HANDLE (*pc_mutex)(void *security, i32 taken, const wch *name);
static i32 (*pc_unlock)(HANDLE lock);
static i32 (*pc_set)(HANDLE event);
static i32 (*pc_reset)(HANDLE event);
static i32 (*pc_pulse)(HANDLE event);
static u32 (*pc_thread_number)(HANDLE thread);
static i32 (*pc_count)(i64 *count);
static i32 (*pc_count_rate)(i64 *rate);

static const wch *unit_folder;  /* the folder given with --unit */
static int car_wanted;          /* the description has a line about the made-up car */
static int car_here;            /* and its programs live in this copy of the program */
static volatile i32 car_over;   /* the program is ending: the made-up car does nothing more */
static i64 car_rate, car_began;
static u32 car_began_ticks;

/* Milliseconds since the made-up car began. */
static u32 car_now(void)
{
    i64 now = 0;
    if (!pc_count || car_rate <= 0) return real.GetTickCount() - car_began_ticks;
    pc_count(&now);
    return (u32)((now - car_began) * 1000 / car_rate);
}

/* ---- threads: how urgent each is, and which are the made-up car's own ---- */

#define URGENCY_USUAL 251u /* what a thread of the unit has when nothing was set; a smaller number is more urgent */
typedef struct { u32 thread, urgency; int cars; } ThreadNote;
static ThreadNote thread_notes[160];
static i32 thread_note_count;

/* Under the car's lock. */
static ThreadNote *thread_note(u32 thread, int make)
{
    i32 i;
    for (i = 0; i < thread_note_count; i++)
        if (thread_notes[i].thread == thread) return &thread_notes[i];
    if (!make || thread_note_count >= countof(thread_notes)) return NULL;
    thread_notes[thread_note_count].thread = thread;
    thread_notes[thread_note_count].urgency = URGENCY_USUAL;
    thread_notes[thread_note_count].cars = 0;
    return &thread_notes[thread_note_count++];
}

typedef struct { u32 (*run)(void *); void *argument; u32 urgency; } CarThread;
static CarThread car_threads[96];
static i32 car_thread_count;

static u32 car_thread_begins(void *start)
{
    CarThread *t = (CarThread *)start;
    ThreadNote *note;
    car_enter();
    note = thread_note(current_thread(), 1);
    if (note) {
        note->urgency = t->urgency;
        note->cars = 1;
    }
    car_exit();
    return t->run(t->argument);
}

/* A thread of the made-up car's. Anything it waits on, it waits on with that urgency. */
static void car_thread(u32 (*run)(void *), void *argument, u32 urgency)
{
    CarThread *t = NULL;
    HANDLE made;
    u32 id = 0;
    car_enter();
    if (car_thread_count < countof(car_threads)) t = &car_threads[car_thread_count++];
    car_exit();
    if (!t) stop("the made-up car has more threads than this file has room for");
    t->run = run;
    t->argument = argument;
    t->urgency = urgency;
    made = real.CreateThread(NULL, 0, car_thread_begins, t, 0, &id);
    if (!made) stop("a thread of the made-up car could not be started");
    real.CloseHandle(made);
}

/* ---- the named things: locks, events, pieces of shared memory ---- */

enum { THING_LOCK = 1, THING_EVENT, THING_MEMORY };
enum { WATCH_NONE, WATCH_RING, WATCH_QUEUE, WATCH_ALL }; /* how the program's writes into a piece are gone through */
typedef struct {
    int kind;             /* 0: no thing */
    wch name[80];
    int made;             /* the unit made it because the program asked for it by a name the unit did not have */
    u32 grips;            /* handles of the program's that are open on it */
    /* a lock */
    u32 owner, depth;     /* the thread that has it, and how many times over */
    int by_program, left; /* its owner is a thread of the program's; the thread that had it ended without letting go */
    i32 guards;           /* the piece of shared memory it is the lock of, or -1 */
    /* an event */
    int manual, set;
    /* a piece of shared memory */
    u32 size;
    HANDLE section;       /* the PC's own, without a name */
    u8 *bytes;            /* this file's view of it */
    u8 *copy;             /* what it held when the program's writes were last gone through */
    int watch;
} Thing;
static Thing things[400];
static i32 thing_count;

static const char *const thing_words[] = {"thing", "lock", "event", "piece of shared memory"};

static int wstr_same(const wch *a, const wch *b)
{
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

/* Under the car's lock, or before any thread of the car's runs. */
static i32 thing_named(const wch *name)
{
    i32 i;
    for (i = 0; i < thing_count; i++)
        if (things[i].kind && wstr_same(things[i].name, name)) return i;
    return -1;
}

static i32 thing_new(int kind, const wch *name)
{
    i32 i;
    for (i = 0; i < thing_count; i++)
        if (!things[i].kind) break; /* the place of one that is gone */
    if (i == thing_count) {
        if (thing_count >= countof(things)) stop("the made-up unit has more named things than this file has room for");
        thing_count++;
    }
    memset(&things[i], 0, sizeof things[i]);
    things[i].kind = kind;
    things[i].guards = -1;
    wstr_copy(things[i].name, countof(things[i].name), name);
    return i;
}

/* The memory of a piece: a part of this PC's memory without a name, which this file sees through one view and hands
 * the program through others, so that a view the program asked for to read can really not be written. */
static void thing_memory(i32 t, u32 size, int watch)
{
    Thing *x = &things[t];
    x->size = size;
    x->section = pc_mapping ? pc_mapping(BAD_HANDLE, NULL, 4, 0, (size + 0xFFFu) & ~0xFFFu, NULL) : NULL;
    x->bytes = x->section && pc_view ? pc_view(x->section, 2, 0, 0, 0) : NULL;
    if (!x->bytes) stop("the made-up unit could not get memory for a piece of shared memory");
    x->watch = watch;
    if (watch) {
        x->copy = real.VirtualAlloc(NULL, (size + 0xFFFu) & ~0xFFFu, MEM_COMMIT_RESERVE, PAGE_READWRITE);
        if (!x->copy) stop("the made-up unit could not get memory for its own copy of a piece of shared memory");
    }
}

/* What the made-up car's own programs read and write of a piece. A write goes into this file's copy too, so that
 * what differs from the copy is what the program under test has written. Under the car's lock. */
static u32 m_get(const Thing *x, u32 at)
{
    u32 v;
    memcpy(&v, x->bytes + at, 4);
    return v;
}

static void m_bytes(Thing *x, u32 at, const void *from, u32 n)
{
    memcpy(x->bytes + at, from, n);
    if (x->copy) memcpy(x->copy + at, from, n);
}

static void m_put(Thing *x, u32 at, u32 v)
{
    m_bytes(x, at, &v, 4);
}

/* ---- waiting ---- */

typedef struct { int used, granted, by_program; i32 thing; u32 thread, urgency, seq, result; HANDLE wake; } Waiter;
static Waiter waiters[128];
static u32 waiter_seq;
static volatile i32 program_holds; /* how many locks of the car's the program has this moment */

/* Under the car's lock: the lock is free, or the event is set: hand it to the waiter it is due. An event lets the MOST
 * URGENT of its waiters through, and only one (the unit's rule: the smaller number is the more urgent, and among
 * equals the one that began to wait first); a lock is handed on the same way. */
static void thing_pass(i32 t)
{
    Thing *x = &things[t];
    for (;;) {
        Waiter *best = NULL;
        i32 i;
        if (x->kind == THING_LOCK && x->owner) return;
        if (x->kind == THING_EVENT && !x->set) return;
        for (i = 0; i < countof(waiters); i++) {
            Waiter *w = &waiters[i];
            if (!w->used || w->granted || w->thing != t) continue;
            if (!best || w->urgency < best->urgency || (w->urgency == best->urgency && w->seq < best->seq)) best = w;
        }
        if (!best) return;
        best->granted = 1;
        best->result = WAIT_GOT;
        if (x->kind == THING_LOCK) {
            x->owner = best->thread;
            x->depth = 1;
            x->by_program = best->by_program;
            if (best->by_program) __sync_fetch_and_add(&program_holds, 1);
            if (x->left) best->result = WAIT_GOT_FROM_THE_DEAD;
            x->left = 0;
        } else if (!x->manual) {
            x->set = 0;
        }
        if (pc_set) pc_set(best->wake);
        if (x->kind == THING_LOCK || !x->manual) return; /* an event that stays set lets every waiter through */
    }
}

/* Take a lock, or wait for an event: WAIT_GOT, WAIT_GOT_FROM_THE_DEAD or WAIT_TIMED_OUT. */
static u32 thing_wait(i32 t, u32 ms, int by_program)
{
    Thing *x = &things[t];
    u32 me = current_thread(), result;
    Waiter *w = NULL;
    ThreadNote *note;
    i32 i;
    car_enter();
    if (x->kind == THING_LOCK && (!x->owner || x->owner == me)) {
        result = !x->owner && x->left ? WAIT_GOT_FROM_THE_DEAD : WAIT_GOT;
        if (x->owner == me) {
            x->depth++;
        } else {
            x->owner = me;
            x->depth = 1;
            x->by_program = by_program;
            x->left = 0;
            if (by_program) __sync_fetch_and_add(&program_holds, 1);
        }
        car_exit();
        return result;
    }
    if (x->kind == THING_EVENT && x->set) {
        if (!x->manual) x->set = 0;
        car_exit();
        return WAIT_GOT;
    }
    if (x->kind != THING_LOCK && x->kind != THING_EVENT) {
        car_exit();
        return 0xFFFFFFFFu;
    }
    if (!ms) {
        car_exit();
        return WAIT_TIMED_OUT;
    }
    for (i = 0; i < countof(waiters) && !w; i++)
        if (!waiters[i].used) w = &waiters[i];
    if (!w) {
        car_exit();
        stop("more threads wait on things of the made-up car than this file has room for");
        return WAIT_TIMED_OUT;
    }
    note = thread_note(me, 0);
    w->used = 1;
    w->granted = 0;
    w->by_program = by_program;
    w->thing = t;
    w->thread = me;
    w->urgency = note ? note->urgency : URGENCY_USUAL;
    w->seq = ++waiter_seq;
    if (!w->wake) w->wake = real.CreateEventW(NULL, 0, 0, NULL);
    else if (pc_reset) pc_reset(w->wake);
    car_exit();
    real.WaitForSingleObject(w->wake, ms);
    car_enter();
    result = w->granted ? w->result : WAIT_TIMED_OUT; /* handed over in the moment the time ran out: it is this thread's */
    w->used = 0;
    car_exit();
    return result;
}

/* Under the car's lock: let go of a lock. 0 when that thread does not have it. */
static int lock_free_in(i32 t, u32 thread)
{
    Thing *x = &things[t];
    if (x->kind != THING_LOCK || x->owner != thread || !x->depth) return 0;
    if (--x->depth) return 1;
    if (x->by_program) __sync_fetch_and_sub(&program_holds, 1);
    x->owner = 0;
    x->by_program = 0;
    thing_pass(t);
    return 1;
}

static int lock_free(i32 t)
{
    int had;
    car_enter();
    had = lock_free_in(t, current_thread());
    car_exit();
    return had;
}

/* Under the car's lock. */
static void event_set_in(i32 t)
{
    things[t].set = 1;
    thing_pass(t);
}

static void event_set(i32 t)
{
    car_enter();
    event_set_in(t);
    car_exit();
}

static void event_reset(i32 t)
{
    car_enter();
    things[t].set = 0;
    car_exit();
}

/* ---- what the stand-in holds the program to in the car's shared memory ----
 *
 * A view is plain memory: a write through it is not seen when it is made. It is seen by holding the piece against this
 * file's own copy of it, at the moments that settle whether the program held the piece's lock: when the program has
 * just been given the lock (what differs then was written without it), when it is about to let go (what differs then
 * was written under it), at every step one of the car's own programs takes in the piece, and when the program ends. */

enum { LOOK_TAKEN, LOOK_LETTING_GO, LOOK_STEP };

typedef u32 __attribute__((may_alias)) word_in_memory;

/* The first word at or behind `from` that is not what this file last knew it to be; the piece's size when there is none. */
static u32 watch_next(const Thing *x, u32 from)
{
    const word_in_memory *now = (const word_in_memory *)(const void *)x->bytes, *known = (const word_in_memory *)(const void *)x->copy;
    u32 i = from / 4, n = x->size / 4;
    for (; i < n; i++)
        if (now[i] != known[i]) return i * 4;
    return x->size;
}

static void watch_accept(Thing *x, u32 at)
{
    memcpy(x->copy + at, x->bytes + at, 4);
}

static void ring_looked(Thing *x, int when);
static int queue_looked(Thing *x, int when);

/* Under the car's lock. 1 when the program is found to have made a call into the car's call system just now. */
static int watch_looked(i32 t, int when)
{
    Thing *x = &things[t];
    u32 at, said = 0, more = 0;
    if (x->watch == WATCH_RING) {
        ring_looked(x, when);
        return 0;
    }
    if (x->watch == WATCH_QUEUE) return queue_looked(x, when);
    if (x->watch != WATCH_ALL) return 0;
    for (at = watch_next(x, 0); at < x->size; at = watch_next(x, at + 4)) {
        if (said++ < 4) {
            __sync_fetch_and_add(&violations, 1);
            say("VIOLATION: the program wrote into %w, a piece of the car's shared memory it has no business writing: the word at %x was %x and is %x",
                x->name, at, *(const word_in_memory *)(const void *)(x->copy + at), m_get(x, at));
        } else {
            more++;
        }
        watch_accept(x, at);
    }
    if (more) say("    and %u more words of %w", more, x->name);
    return 0;
}

/* ---- the program's side: handles, views, and the seven system functions of version 0.8 ---- */

typedef struct { int used; i32 thing; } Grip;
static Grip grips[256];
typedef struct { void *at; i32 thing; int writes; } View;
static View views[64];

static Grip *grip_of(HANDLE handle)
{
    uptr v = (uptr)handle;
    if ((v >> 24) != GRIP_MARK || (v & 0xFFFF) >= (uptr)countof(grips) || !grips[v & 0xFFFF].used) return NULL;
    return &grips[v & 0xFFFF];
}

/* The program's own names: what begins with RIDGE_, and the two marks the program has had since before version 0.8. */
static int own_name(const wch *name)
{
    static const wch ours[] = {'R', 'I', 'D', 'G', 'E', '_', 0}, marks[] = {'R', 'i', 'd', 'g', 'e', 'L', 'a', 'u', 'n', 'c', 'h', 'e', 'r', 0};
    i32 i;
    for (i = 0; ours[i] && name[i] == ours[i]; i++) {
    }
    if (!ours[i]) return 1;
    for (i = 0; marks[i] && name[i] == marks[i]; i++) {
    }
    return !marks[i];
}

/* The name a thing of the program's own has on this PC: seen by programs started against the same made-up unit, and by
 * none else. */
static void tagged(wch *out, i32 cap, const wch *name)
{
    wfmt(out, cap, "%w-%08x", name, unit_tag);
}

static void program_opened(i32 t);

/* A thing of the car's asked for by its name. It is there: a handle, and the system's last error says "it was there". It
 * is not: the unit MAKES it, as the real one does, and says so; the program may close it and do nothing else with it. */
static HANDLE grip_by_name(int kind, const wch *name, int manual, int set, int taken, u32 size)
{
    i32 t, i;
    int was_there = 1;
    HANDLE handle = NULL;
    car_enter();
    t = thing_named(name);
    if (t >= 0 && things[t].kind != kind) {
        car_exit();
        real.SetLastError(6); /* the name is another kind of thing's */
        return NULL;
    }
    if (t < 0) {
        was_there = 0;
        t = thing_new(kind, name);
        things[t].made = 1;
        things[t].manual = manual;
        things[t].set = set;
        if (kind == THING_LOCK && taken) {
            things[t].owner = current_thread();
            things[t].depth = 1;
            things[t].by_program = 1;
            __sync_fetch_and_add(&program_holds, 1);
        }
        if (kind == THING_MEMORY) thing_memory(t, size ? size : 0x1000, WATCH_NONE);
    }
    for (i = 0; i < countof(grips) && !handle; i++)
        if (!grips[i].used) {
            grips[i].used = 1;
            grips[i].thing = t;
            things[t].grips++;
            handle = (HANDLE)(uptr)((u32)GRIP_MARK << 24 | (u32)i);
        }
    car_exit();
    if (!handle) stop("the program has more handles to things of the made-up car than this file has room for");
    if (was_there) say("unit: the program opens the %s %w, which was there", thing_words[kind], name);
    else say("unit: the %s %w is MADE by the unit: the program asked for it by a name the unit did not have", thing_words[kind], name);
    if (was_there) program_opened(t);
    real.SetLastError(was_there ? ERROR_WAS_THERE : 0);
    return handle;
}

static i32 grip_close(HANDLE handle)
{
    Grip *g = grip_of(handle);
    Thing *x;
    if (!g) {
        real.SetLastError(6);
        return 0;
    }
    car_enter();
    x = &things[g->thing];
    g->used = 0;
    if (x->grips) x->grips--;
    if (x->kind == THING_LOCK && !x->grips && x->owner && x->by_program) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: the program closed its last handle to the lock %w while it still held the lock", x->name);
    }
    if (x->made && !x->grips) {
        /* What the unit made at the program's asking is gone with its last handle, as on a real unit. Its memory is
         * left where it is: a view the program still has of it must not turn into a fault of this file's making. */
        if (x->kind == THING_LOCK && x->owner && x->by_program) __sync_fetch_and_sub(&program_holds, 1);
        x->kind = 0;
    }
    car_exit();
    return 1;
}

static void used_though_made(const Thing *x, const char *how)
{
    __sync_fetch_and_add(&violations, 1);
    say("VIOLATION: the program %s the %s %w, which the unit had MADE because the program asked for it by name: such a thing is closed and never used",
        how, thing_words[x->kind], x->name);
}

static void program_took(i32 t, u32 result);
static void program_lets_go(i32 t);
static void program_waits(i32 t);
static void program_tells(i32 t, u32 what);

/* The program takes a lock of the car's, or waits on an event of the car's. */
static u32 grip_wait(HANDLE handle, u32 ms)
{
    Grip *g = grip_of(handle);
    i32 t;
    u32 result, me = current_thread();
    if (!g || things[g->thing].kind == THING_MEMORY) {
        real.SetLastError(6);
        return 0xFFFFFFFFu;
    }
    t = g->thing;
    if (things[t].made) used_though_made(&things[t], things[t].kind == THING_LOCK ? "took" : "waited on");
    if (ms && !(things[t].kind == THING_LOCK && things[t].owner == me)) program_blocks("waited for something");
    program_waits(t);
    result = thing_wait(t, ms, 1);
    if (things[t].kind == THING_LOCK && (result == WAIT_GOT || result == WAIT_GOT_FROM_THE_DEAD)) program_took(t, result);
    return result;
}

/* Did the program do something that can take time while it held a lock of the car's? The car's own programs wait for
 * such a lock without a time limit. */
static void program_blocks(const char *doing)
{
    u32 me;
    i32 i;
    if (!program_holds) return;
    me = current_thread();
    car_enter();
    for (i = 0; i < thing_count; i++)
        if (things[i].kind == THING_LOCK && things[i].owner == me && things[i].by_program && !things[i].made) {
            __sync_fetch_and_add(&violations, 1);
            say("VIOLATION: the program %s while it held the lock %w of the car's: nothing that can take time is done under such a lock", doing, things[i].name);
            break;
        }
    car_exit();
}

static void s_Sleep(u32 ms)
{
    if (ms) program_blocks("slept");
    real.Sleep(ms);
}

static HANDLE s_CreateEventW(void *security, i32 manual, i32 set, const wch *name)
{
    wch own[200];
    if (!name) return real.CreateEventW(security, manual, set, NULL); /* without a name: the program's own, and nobody else's */
    if (own_name(name)) {
        tagged(own, countof(own), name);
        return real.CreateEventW(security, manual, set, own);
    }
    return grip_by_name(THING_EVENT, name, manual, set, 0, 0);
}

static HANDLE s_CreateMutexW(void *security, i32 taken, const wch *name)
{
    wch own[200];
    if (!pc_mutex) return NULL;
    if (!name) return pc_mutex(security, taken, NULL);
    if (own_name(name)) {
        tagged(own, countof(own), name);
        return pc_mutex(security, taken, own);
    }
    return grip_by_name(THING_LOCK, name, 0, 0, taken, 0);
}

static i32 s_ReleaseMutex(HANDLE lock)
{
    Grip *g;
    i32 t;
    if (((uptr)lock >> 24) != GRIP_MARK) return pc_unlock ? pc_unlock(lock) : 0;
    g = grip_of(lock);
    if (!g || things[g->thing].kind != THING_LOCK) {
        real.SetLastError(6);
        return 0;
    }
    t = g->thing;
    if (things[t].made) used_though_made(&things[t], "let go of");
    if (things[t].owner != current_thread()) {
        real.SetLastError(288); /* the thread does not have it */
        return 0;
    }
    program_lets_go(t); /* what it wrote under the lock is gone through while it still has the lock */
    return lock_free(t);
}

static i32 s_EventModify(HANDLE event, u32 what)
{
    Grip *g;
    i32 t;
    if (((uptr)event >> 24) != GRIP_MARK) {
        if (what == EVENT_SET) return pc_set ? pc_set(event) : 0;
        if (what == EVENT_RESET) return pc_reset ? pc_reset(event) : 0;
        if (what == 1u) return pc_pulse ? pc_pulse(event) : 0;
        real.SetLastError(87);
        return 0;
    }
    g = grip_of(event);
    if (!g || things[g->thing].kind != THING_EVENT) {
        real.SetLastError(6);
        return 0;
    }
    t = g->thing;
    if (what != EVENT_SET && what != EVENT_RESET) {
        violation("an event of the car's was told something else than to be set or to be cleared", things[t].name);
        real.SetLastError(87);
        return 0;
    }
    if (things[t].made) used_though_made(&things[t], what == EVENT_SET ? "set" : "cleared");
    program_tells(t, what);
    if (what == EVENT_SET) event_set(t);
    else event_reset(t);
    return 1;
}

static HANDLE s_CreateFileMappingW(HANDLE file, void *security, u32 protection, u32 size_high, u32 size_low, const wch *name)
{
    wch own[200];
    if (file != BAD_HANDLE) {
        violation("shared memory was asked for over a file: the program has no business with that", name ? name : L"(no name)");
        real.SetLastError(5);
        return NULL;
    }
    if (!pc_mapping) return NULL;
    if (!name) return pc_mapping(BAD_HANDLE, security, protection, size_high, size_low, NULL);
    if (own_name(name)) {
        tagged(own, countof(own), name);
        return pc_mapping(BAD_HANDLE, security, protection, size_high, size_low, own);
    }
    return grip_by_name(THING_MEMORY, name, 0, 0, 0, size_high ? 0x100000u : size_low > 0x100000u ? 0x100000u : size_low);
}

static void *s_MapViewOfFile(HANDLE shared, u32 access, u32 offset_high, u32 offset_low, uptr bytes)
{
    Grip *g;
    Thing *x;
    void *view;
    i32 i;
    if (((uptr)shared >> 24) != GRIP_MARK) return pc_view ? pc_view(shared, access, offset_high, offset_low, bytes) : NULL;
    g = grip_of(shared);
    if (!g || things[g->thing].kind != THING_MEMORY) {
        real.SetLastError(6);
        return NULL;
    }
    x = &things[g->thing];
    if (x->made) used_though_made(x, "asked for a view of");
    if ((access != SHARED_TO_WRITE && access != SHARED_TO_READ) || offset_high || offset_low || bytes > ((x->size + 0xFFFu) & ~(uptr)0xFFFu)) {
        say("unit: a view of %w is refused: access %u, from %u, %u bytes of its %u", x->name, access, offset_low, (u32)bytes, x->size);
        real.SetLastError(87);
        return NULL;
    }
    /* A view of its own for each asking, of the same memory. One asked for to read is one this PC does not let be
     * written: a write through it faults, as it would on the unit. */
    view = pc_view(x->section, access == SHARED_TO_READ ? 4 : 2, 0, 0, 0);
    if (!view) return NULL;
    car_enter();
    for (i = 0; i < countof(views); i++)
        if (!views[i].at) {
            views[i].at = view;
            views[i].thing = (i32)(x - things);
            views[i].writes = access == SHARED_TO_WRITE;
            break;
        }
    car_exit();
    if (i == countof(views)) stop("the program has more views of the made-up car's shared memory than this file has room for");
    say("unit: the program has a view of %w that it can %s", x->name, access == SHARED_TO_READ ? "only read" : "read and write");
    return view;
}

static i32 s_UnmapViewOfFile(const void *view)
{
    i32 i, t = -1;
    car_enter();
    for (i = 0; i < countof(views) && t < 0; i++)
        if (views[i].at && views[i].at == view) {
            t = views[i].thing;
            views[i].at = NULL;
        }
    car_exit();
    if (t >= 0) say("unit: the program lets go of a view of %w", things[t].name);
    return pc_unview ? pc_unview(view) : 0;
}

static int urgency_refused; /* "refuses urgency": no thread of the program's is made more or less urgent */

static i32 s_CeSetThreadPriority(HANDLE thread, i32 urgency)
{
    u32 id = thread == OWN_THREAD ? current_thread() : pc_thread_number ? pc_thread_number(thread) : 0;
    ThreadNote *note;
    if (!id || urgency < 0 || urgency > 255) {
        real.SetLastError(id ? 87 : 6);
        return 0;
    }
    if (urgency_refused) {
        say("unit: a thread of the program asks for the urgency %d and is refused, as the description says", urgency);
        real.SetLastError(5);
        return 0;
    }
    car_enter();
    note = thread_note(id, 1);
    if (note) note->urgency = (u32)urgency;
    car_exit();
    say("unit: a thread of the program sets its urgency to %d", urgency);
    return 1;
}

/* A read through a made-up program's handle of a view that is a named piece of the car's: what the piece holds. */
static int shared_lives(i32 piece, uptr address, u8 *out, uptr n)
{
    i32 t = shared_pieces[piece].thing;
    uptr at = address - shared_pieces[piece].from, have;
    if (t < 0 || !things[t].bytes) return 0;
    have = at < things[t].size ? things[t].size - at : 0;
    if (have > n) have = n;
    memcpy(out, things[t].bytes + at, have);
    memset(out + have, 0, n - have); /* the rest of its last page */
    return 1;
}

/* And a write of that kind: it lands in the piece and not in this file's copy, so it is gone through as the program's. */
static int shared_takes(i32 piece, uptr address, const void *from, uptr n)
{
    i32 t = shared_pieces[piece].thing;
    uptr at = address - shared_pieces[piece].from;
    if (t < 0 || !things[t].bytes || at + n > things[t].size) return 0;
    memcpy(things[t].bytes + at, from, n);
    return 1;
}

/* ---- the video ring: the phone program's writer, and the car's own player ---- */

static const wch ring_names[3][16] = {{'D', 'I', 'P', 'O', 'Q', 'U', 'E', 'U', 'E', 'M', 'E', 'M', 0}, {'D', 'I', 'P', 'O', 'Q', 'U', 'E', 'U', 'E', 'L', 'O', 'C', 'K', 0},
                                      {'D', 'I', 'P', 'O', 'Q', 'U', 'E', 'U', 'E', 'E', 'V', 'E', 'N', 'T', 0}};
#define RING_READERS 16u
#define CAR_WIDE 748u /* the largest picture the car's own player is made for */
#define CAR_HIGH 480u

typedef struct { u32 w, h, every, size; const wch *file; const u8 *bytes; } Pictures; /* "pictures": what a phone that was told that size draws */
static Pictures pictures[8];
static i32 pictures_count;

typedef struct { u32 at, length, number, w, h; int time; u64 stamp; } Written; /* a record the writer put into the ring */
static Written written[8192];
static u32 written_count;

static struct {
    int there;
    i32 memory, lock, event;
    u32 readers;                 /* the count the description gives; one more while the car's player has the ring open */
    u32 halts, full_wait;        /* the writer: a halt between a picture's length and its data; how long it waits for room */
    int apart;                   /* the writer lets go of the lock, and sets the event, after each record by itself */
    u32 pictures_written, dropped;
    /* the stream that is handed on now */
    volatile u32 turn;           /* goes up whenever a stream begins or ends */
    volatile int on, held;       /* held: the phone draws nothing for the moment (its screen is lent) */
    i32 which;                   /* which of the "pictures" lines */
    u32 next;                    /* where in its file the next picture begins */
} ring = {0, -1, -1, -1, 1, 0, 500, 0, 0, 0, 0, 0, 0, 0, 0};

static struct {
    int there, stuck, chokes;
    u32 urgency, slow;
    volatile int attached;
    int reads_on, loaded;
    u32 handed, large, wakes, strays;
} player = {0, 0, 0, URGENCY_USUAL, 0, 0, 0, 0, 0, 0, 0, 0};

static void player_has_loaded(void);

static const char *ring_word(u32 at, char *room, i32 cap)
{
    if (at == 0) return "its mark";
    if (at == RING_PUT) return "put";
    if (at == RING_GOT) return "got";
    if (at == RING_USED) return "used";
    if (at == RING_READERS) return "its count of readers";
    if (at == RING_STOP) return "its stop word";
    fmt(room, cap, "its data at %x", at - RING_HEAD);
    return room;
}

/* The rule for the ring: the program may change `got` and `used` and nothing else, and those only while it holds the
 * ring's lock. Under the car's lock. */
static void ring_looked(Thing *x, int when)
{
    const Thing *lock = &things[ring.lock];
    int held = lock->owner && lock->by_program;
    u32 at, said = 0, more = 0;
    char room[40];
    for (at = watch_next(x, 0); at < x->size; at = watch_next(x, at + 4)) {
        u32 was = *(const word_in_memory *)(const void *)(x->copy + at), is_ = m_get(x, at);
        int own = at == RING_GOT || at == RING_USED;
        if (own && when == LOOK_LETTING_GO) {
            say("ring: the program has made %s %x under the ring's lock (it was %x)", ring_word(at, room, (i32)sizeof room), is_, was);
            watch_accept(x, at);
            continue;
        }
        if (own && when == LOOK_STEP && held) continue; /* gone through when the program lets go */
        if (said++ < 4) {
            __sync_fetch_and_add(&violations, 1);
            if (own || when == LOOK_TAKEN || !held)
                say("VIOLATION: %s of the video ring was changed while the program did not hold the ring's lock: it was %x and is %x",
                    ring_word(at, room, (i32)sizeof room), was, is_);
            else
                say("VIOLATION: the program changed %s of the video ring (it was %x and is %x): it may change got and used, and nothing else",
                    ring_word(at, room, (i32)sizeof room), was, is_);
        } else {
            more++;
        }
        watch_accept(x, at);
    }
    if (more) say("    and %u more words of the video ring", more);
}

static void written_note(u32 at, u32 length, int time, u32 number, u32 w, u32 h, u64 stamp)
{
    Written *r = &written[written_count++ % countof(written)];
    r->at = at;
    r->length = length;
    r->time = time;
    r->number = number;
    r->w = w;
    r->h = h;
    r->stamp = stamp;
}

/* The newest record the writer put at that place of the data, or NULL. */
static const Written *written_at(u32 at)
{
    u32 i, n = written_count < countof(written) ? written_count : countof(written);
    for (i = 0; i < n; i++) {
        const Written *r = &written[(written_count - 1 - i) % countof(written)];
        if (r->at == at) return r;
    }
    return NULL;
}

/* One record, as the phone program's writer puts it in: its length, the writer's place moved on, its data, the place
 * moved on again, and what waits for the player counted up. Under the ring's lock and the car's. With "writer halts MS"
 * the writer stops for that long between a picture's length and its data, with its place standing behind a length
 * that has no data yet: what a reader that takes no lock has to be ready for. */
static void ring_record(const u8 *data, u32 length, int time, u32 number, u32 w, u32 h, u64 stamp)
{
    Thing *x = &things[ring.memory];
    u32 padded = (length + 3) & ~3u, at, place, first, i;
    static const u8 nought[4];
    at = m_get(x, RING_PUT);
    if (at >= RING_DATA) at = 0;
    m_put(x, RING_HEAD + at, length);
    place = at + 4 >= RING_DATA ? 0 : at + 4;
    m_put(x, RING_PUT, place);
    written_note(at, length, time, number, w, h, stamp);
    if (ring.halts && !time) {
        car_exit();
        real.Sleep(ring.halts);
        car_enter();
    }
    first = RING_DATA - place < length ? RING_DATA - place : length;
    m_bytes(x, RING_HEAD + place, data, first);
    if (first < length) m_bytes(x, RING_HEAD, data + first, length - first);
    for (i = length; i < padded; i++) m_bytes(x, RING_HEAD + (place + i) % RING_DATA, nought, 1);
    place = (place + padded) % RING_DATA;
    m_put(x, RING_PUT, place);
    m_put(x, RING_USED, m_get(x, RING_USED) + 4 + padded);
}

/* One picture: a record of eight bytes of time, and a record with the picture. Both go in under one holding of the
 * ring's lock, and the ring's event is set once, when the picture is whole: the public description of the guard
 * looks for a picture's parameter set as soon as it is woken, so it takes this for the car's way. With "writer
 * apart" the lock is let go and the event set after each record by itself, which the car's own writer may do as
 * well: its code was not read. When the ring has no room for both records, the writer waits for the player to take
 * something, for half a second if the description does not say otherwise, and then leaves the picture out. */
static void ring_picture(u32 turn, u32 number, u64 stamp, const u8 *payload, u32 length, u32 w, u32 h)
{
    Thing *x = &things[ring.memory];
    u32 need = 12 + 4 + ((length + 3) & ~3u), began = car_now(), used, put;
    int said = 0;
    if (!length || need > RING_DATA) {
        say("ring: picture %u of %u bytes is not one the ring can hold: left out", number, length);
        return;
    }
    for (;;) {
        car_enter();
        used = m_get(x, RING_USED);
        car_exit();
        if (used <= RING_DATA && RING_DATA - used >= need) break;
        if (!said++) say("ring: the writer waits: the ring is full (%u bytes wait, picture %u needs %u)", used, number, need);
        if (car_now() - began >= ring.full_wait || ring.turn != turn || car_over) {
            ring.dropped++;
            say("ring: picture %u is DROPPED: the ring was full for %u ms", number, car_now() - began);
            return;
        }
        real.Sleep(1);
    }
    thing_wait(ring.lock, WAIT_FOR_EVER, 0);
    car_enter();
    ring_looked(x, LOOK_STEP);
    ring_record((const u8 *)&stamp, 8, 1, number, w, h, stamp);
    if (ring.apart) {
        car_exit();
        lock_free(ring.lock);
        event_set(ring.event);
        thing_wait(ring.lock, WAIT_FOR_EVER, 0);
        car_enter();
        ring_looked(x, LOOK_STEP);
    }
    ring_record(payload, length, 0, number, w, h, stamp);
    ring.pictures_written++;
    put = m_get(x, RING_PUT);
    used = m_get(x, RING_USED);
    say("ring: picture %u is written: %u bytes, %u by %u, time %u; the writer stands at %x and %u bytes wait", number, length, w, h, (u32)stamp, put, used);
    car_exit();
    lock_free(ring.lock);
    event_set(ring.event);
}

/* The phone program's writer: while a stream is handed on, the pictures of its file, one after the other at the pace its
 * line gives. When all are written the phone's picture stands still: nothing more comes until a stream begins anew. */
static u32 writer_thread(void *unused)
{
    (void)unused;
    for (;;) {
        const Pictures *p;
        u64 stamp = 0;
        u32 length = 0, turn, began, number;
        const u8 *payload;
        car_enter();
        p = ring.on && !ring.held && !car_over ? &pictures[ring.which] : NULL;
        if (!p || ring.next + 12 > p->size) {
            car_exit();
            real.Sleep(1);
            continue;
        }
        memcpy(&stamp, p->bytes + ring.next, 8);
        memcpy(&length, p->bytes + ring.next + 8, 4);
        payload = p->bytes + ring.next + 12;
        if (length > p->size - ring.next - 12) length = p->size - ring.next - 12;
        ring.next += 12 + length;
        turn = ring.turn;
        number = ring.pictures_written + ring.dropped + 1;
        car_exit();
        began = car_now();
        ring_picture(turn, number, stamp, payload, length, p->w, p->h);
        while (car_now() - began < p->every && ring.turn == turn && !car_over) real.Sleep(1);
    }
    return 0;
}

/* A stream begins: the phone draws, and the phone program hands its pictures on through the ring. Under the car's lock. */
static void stream_begins(u32 w, u32 h)
{
    Thing *x = &things[ring.memory];
    i32 i, which = -1;
    if (!ring.there) return;
    for (i = 0; i < pictures_count && which < 0; i++)
        if (pictures[i].w == w && pictures[i].h == h) which = i;
    if (which < 0) {
        say("ring: no pictures are prepared for %u by %u (a \"pictures\" line): no stream is handed on", w, h);
        return;
    }
    ring.turn++;
    ring.which = which;
    ring.next = 0;
    ring.held = 0;
    ring.on = 1;
    m_put(x, RING_STOP, 0);
    say("ring: a stream begins: pictures of %u by %u from %w, one every %u ms", w, h, pictures[which].file, pictures[which].every);
    if (player.there) {
        player.attached = 1;
        player.loaded = 0;
        player.reads_on = !player.stuck;
        m_put(x, RING_READERS, ring.readers + 1);
        say("player: has the ring open and waits on its event with urgency %u", player.urgency);
    }
}

/* The stream is taken down: nothing more is written, and the reader is told to end once the ring is empty. Under the
 * car's lock. */
static void stream_ends(void)
{
    Thing *x = &things[ring.memory];
    if (!ring.there || !ring.on) return;
    ring.turn++;
    ring.on = 0;
    m_put(x, RING_STOP, 1);
    say("ring: the stream is taken down: nothing more is written, and the stop word is set");
    event_set_in(ring.event);
}

static void player_handed(const Written *r)
{
    int large = r->w > CAR_WIDE || r->h > CAR_HIGH;
    player.handed++;
    say("player: is handed picture %u: %u bytes, %u by %u, time %u", r->number, r->length, r->w, r->h, (u32)r->stamp);
    if (large) {
        player.large++;
        say("player: HANDED A LARGE PICTURE (%u by %u, picture %u): the car's own player was to be handed none", r->w, r->h, r->number);
    }
    if (player.loaded) return;
    if (large && player.chokes) {
        player.reads_on = 0;
        say("player: cannot load a stream of pictures of that size: it reads nothing more");
        return;
    }
    player.loaded = 1;
    say("player: loads the stream");
    player_has_loaded();
}

/* The car's own player: it waits on the ring's event and, under the ring's lock, takes what waits: it moves `got` on
 * and counts `used` down. It looks at the ring only when the event lets it through. */
static u32 player_thread(void *unused)
{
    Thing *x = &things[ring.memory];
    (void)unused;
    for (;;) {
        if (!player.attached || car_over) {
            real.Sleep(1);
            continue;
        }
        if (thing_wait(ring.event, WAIT_FOR_EVER, 0) != WAIT_GOT || !player.attached || car_over) continue;
        player.wakes++;
        thing_wait(ring.lock, WAIT_FOR_EVER, 0);
        car_enter();
        ring_looked(x, LOOK_STEP);
        while (player.reads_on && m_get(x, RING_USED)) {
            u32 got = m_get(x, RING_GOT), used = m_get(x, RING_USED), length, step;
            const Written *record;
            if (got >= RING_DATA) got = 0;
            length = m_get(x, RING_HEAD + got);
            record = written_at(got);
            if (!record || record->length != length) {
                player.strays++;
                player.reads_on = 0;
                say("player: FINDS NO RECORD of the phone program's at its place %x, though %u bytes are said to wait: it reads nothing more", got, used);
                break;
            }
            step = 4 + ((length + 3) & ~3u);
            m_put(x, RING_GOT, (got + step) % RING_DATA);
            m_put(x, RING_USED, used > step ? used - step : 0);
            if (record->time) continue;
            player_handed(record);
            if (player.slow && player.reads_on) {
                car_exit();
                lock_free(ring.lock);
                real.Sleep(player.slow);
                thing_wait(ring.lock, WAIT_FOR_EVER, 0);
                car_enter();
                ring_looked(x, LOOK_STEP);
            }
        }
        if (m_get(x, RING_STOP) && !m_get(x, RING_USED)) {
            player.attached = 0;
            m_put(x, RING_READERS, ring.readers);
            say("player: ends: the ring is empty and its stop word is set");
        }
        car_exit();
        lock_free(ring.lock);
    }
    return 0;
}

/* ---- what happens, at moments the description names ---- */

typedef struct {
    int moment;             /* -1: at a time; otherwise at a moment of the program's own call (MOMENT_...) */
    u32 at, nth;            /* the time in ms, or which time the moment comes */
    const wch *word[14];    /* who, what, and what goes with it */
    i32 count;
    int begun, done;        /* done: the home screen has finished what it was to do */
} Happening;
static Happening happenings[200];
static i32 happening_count;

typedef struct { i32 hand; u32 at; const wch *word[10]; i32 count; } Try; /* "try": what a hand does, as the program could */
static Try tries[240];
static i32 try_count;

static u32 word_number(const wch *word, u32 fallback)
{
    u32 v = fallback;
    if (word && *word) numbers_next(word, &v);
    return v;
}

/* The number behind a word of a line ("urgency 100"), or the fallback. */
static u32 line_number(const wch *const *word, i32 count, const wch *name, u32 fallback)
{
    i32 i;
    for (i = 0; i + 1 < count; i++)
        if (is(word[i], name)) return word_number(word[i + 1], fallback);
    return fallback;
}

static int line_has(const wch *const *word, i32 count, const wch *name)
{
    i32 i;
    for (i = 0; i < count; i++)
        if (is(word[i], name)) return 1;
    return 0;
}

/* The program's own piece of shared memory of that name, as another copy of the program has it: made if it is not
 * there, with this PC's named memory and the made-up unit's tag, exactly as the program's own asking makes it. */
typedef struct { const wch *name; u32 size; u8 *bytes; } Own;
static Own owns[8];
static i32 own_count;

static u8 *own_bytes(const wch *name, u32 *size)
{
    wch full[200];
    HANDLE section;
    i32 i;
    for (i = 0; i < own_count; i++)
        if (wstr_same(owns[i].name, name)) break;
    if (i == own_count) {
        if (own_count >= countof(owns)) return NULL;
        owns[own_count].name = name;
        owns[own_count].size = 0x10000;
        owns[own_count++].bytes = NULL;
    }
    if (!owns[i].bytes && pc_mapping && pc_view) {
        tagged(full, countof(full), name);
        section = pc_mapping(BAD_HANDLE, NULL, 4, 0, owns[i].size, full);
        owns[i].bytes = section ? pc_view(section, 2, 0, 0, 0) : NULL;
    }
    *size = owns[i].size;
    return owns[i].bytes;
}

/* A word of such a piece that goes on counting by itself: as the face's count goes on while the face lives. */
typedef struct { u8 *bytes; u32 at, every, next; const wch *name; } Counting;
static Counting countings[8];

/* Under no lock: the made-up car's clock calls it. */
static void countings_go_on(u32 now)
{
    i32 i;
    for (i = 0; i < countof(countings); i++) {
        Counting *c = &countings[i];
        u32 value;
        if (!c->bytes || now < c->next) continue;
        memcpy(&value, c->bytes + c->at, 4);
        value++;
        memcpy(c->bytes + c->at, &value, 4);
        c->next += c->every ? c->every : 1;
    }
}

/* "face FROM TO [large] [every MS]": the face's part, played by this file for a run in which only the working copy
 * runs. The face and the keeper meet in a piece of shared memory of the program's own (struct Meeting in src/phone.c):
 * the face's count stands 4 bytes into it and "its large view is up" 8 bytes into it. From FROM to TO ms the face
 * lives: its count is one more every MS ms (50), and its large view is up for that time or not. At TO the face is
 * ended: its count stands still, and nothing else is written. */
static const wch face_meets_in[] = {'R', 'I', 'D', 'G', 'E', '_', 'P', 'H', 'O', 'N', 'E', '_', '1', 0};
#define FACE_COUNT_AT 4u
#define FACE_LARGE_AT 8u
typedef struct { u32 from, to, every; int large, begun, ended; } FaceLives;
static FaceLives faces[16];
static i32 face_count;

static void faces_go_on(u32 now)
{
    i32 i, k;
    /* What begins comes before what ends: where one line ends and the next begins, the same face goes on. */
    for (i = 0; i < face_count; i++) {
        FaceLives *f = &faces[i];
        u32 size = 0, large;
        u8 *bytes;
        int counting = 0;
        if (f->begun || now < f->from) continue;
        f->begun = 1;
        bytes = own_bytes(face_meets_in, &size);
        large = f->large ? 1u : 0u;
        if (bytes) memcpy(bytes + FACE_LARGE_AT, &large, 4);
        car_enter();
        for (k = 0; k < countof(countings); k++)
            if (countings[k].bytes && countings[k].at == FACE_COUNT_AT && countings[k].name == face_meets_in) {
                countings[k].every = f->every;
                counting = 1;
            }
        for (k = 0; bytes && !counting && k < countof(countings); k++)
            if (!countings[k].bytes) {
                countings[k].name = face_meets_in;
                countings[k].at = FACE_COUNT_AT;
                countings[k].every = f->every;
                countings[k].next = now;
                countings[k].bytes = bytes;
                counting = 1;
            }
        car_exit();
        say("face: the face lives from now, %s: its count goes on every %u ms%s", f->large ? "its large view up" : "its large view not up", f->every,
            bytes ? "" : " (THE PIECE COULD NOT BE MADE)");
    }
    for (i = 0; i < face_count; i++) {
        FaceLives *f = &faces[i];
        int another = 0;
        if (!f->begun || f->ended || now < f->to) continue;
        f->ended = 1;
        for (k = 0; k < face_count; k++)
            if (faces[k].begun && !faces[k].ended) another = 1; /* the next "face" line has taken over */
        if (another) continue;
        car_enter();
        for (k = 0; k < countof(countings); k++)
            if (countings[k].bytes && countings[k].at == FACE_COUNT_AT && countings[k].name == face_meets_in) countings[k].bytes = NULL;
        car_exit();
        say("face: the face is ended: its count stands still from now");
    }
}

static int happens_more(Happening *h); /* what the later parts of this file add */
static void begin_last(void);
static i32 thing_made_up(int kind, const wch *name);

static void happen(Happening *h)
{
    const wch *who = h->word[0], *what = h->word[1];
    if (is(who, L"stream")) {
        car_enter();
        if (is(what, L"ends")) stream_ends();
        else stream_begins(word_number(h->word[1], 0), word_number(h->word[2], 0));
        car_exit();
    } else if (is(who, L"own") && h->count >= 4) {
        /* The stand-in itself writes words into a piece of the program's own, as another copy of the program would. */
        u32 size = 0, at = (u32)number(h->word[2], 16), value = 0, words = 0;
        u8 *bytes = own_bytes(h->word[1], &size);
        const wch *q = h->word[3];
        i32 i;
        if (is(h->word[3], L"counts") || is(h->word[3], L"stops")) {
            /* own NAME OFFSET counts EVERY: from now on the word there is one more every EVERY ms; "stops": no more. */
            int counts = is(h->word[3], L"counts");
            car_enter();
            for (i = 0; i < countof(countings); i++)
                if (countings[i].bytes && countings[i].at == at && wstr_same(countings[i].name, h->word[1])) countings[i].bytes = NULL;
            for (i = 0; counts && bytes && at + 4 <= size && i < countof(countings); i++)
                if (!countings[i].bytes) {
                    countings[i].name = h->word[1];
                    countings[i].at = at;
                    countings[i].every = h->count >= 5 ? (u32)number(h->word[4], 10) : 50;
                    countings[i].next = car_now();
                    countings[i].bytes = bytes;
                    break;
                }
            car_exit();
            say("own: the word at %x of the program's own shared memory %w %s", at, h->word[1],
                !counts ? "counts no more" : bytes ? "goes on counting from now, as another copy of the program would count it" : "CANNOT COUNT: the piece could not be made");
            return;
        }
        while (bytes && *q && at + 4 <= size) {
            q = numbers_next(q, &value);
            memcpy(bytes + at, &value, 4);
            at += 4;
            words++;
            if (*q != ',') break;
            q++;
        }
        say("own: %u words are written into the program's own shared memory %w, up to %x, as another copy of the program would write them%s", words,
            h->word[1], at, bytes ? "" : " (IT COULD NOT BE MADE)");
    } else if (!happens_more(h)) {
        say("standin.txt: this is not something that can happen: %w %w", who ? who : L"(nothing)", what ? what : L"");
        leave(9);
    }
}

/* The made-up car's clock: what the description says happens at a time, in the order of the times. */
static void clock_more(u32 now);

static u32 clock_thread(void *unused)
{
    (void)unused;
    while (!car_over) {
        u32 now = car_now();
        for (;;) {
            Happening *next = NULL;
            i32 i;
            car_enter();
            for (i = 0; i < happening_count; i++) {
                Happening *h = &happenings[i];
                if (!h->begun && h->moment < 0 && h->at <= now && (!next || h->at < next->at)) next = h;
            }
            if (next) next->begun = 1;
            car_exit();
            if (!next) break;
            happen(next);
        }
        clock_more(now);
        faces_go_on(now);
        countings_go_on(now);
        real.Sleep(1);
    }
    return 0;
}

/* "holds NAME FROM FOR [dies]": a thread of the car's takes a lock and keeps it for a while. */
typedef struct { const wch *name; u32 from, lasts; int dies; } Holding;
static Holding holdings[8];
static i32 holding_count;

static u32 holding_thread(void *holding)
{
    const Holding *h = (const Holding *)holding;
    i32 t;
    car_enter();
    t = thing_named(h->name);
    car_exit();
    if (t < 0 || things[t].kind != THING_LOCK) return 0;
    while (car_now() < h->from) real.Sleep(1);
    thing_wait(t, WAIT_FOR_EVER, 0);
    say("unit: a thread of the car's has the lock %w", h->name);
    while (!h->lasts || car_now() < h->from + h->lasts) real.Sleep(1);
    if (h->dies) {
        car_enter();
        things[t].owner = 0;
        things[t].depth = 0;
        things[t].left = 1;
        thing_pass(t);
        car_exit();
        say("unit: the thread of the car's that had the lock %w has ended without letting go", h->name);
    } else {
        lock_free(t);
        say("unit: the thread of the car's lets go of the lock %w", h->name);
    }
    return 0;
}

/* ---- hands: what a program could do with the system functions of version 0.8, done by this file ----
 *
 * For the tests of this file's own rules. A "try" line is one step, made through the same functions the program
 * calls, on a thread that counts as the program's: what the stand-in holds the program to, it holds a hand to. */

typedef struct { wch name[80]; HANDLE handle; u8 *view; } Tried;
static Tried tried[32];
static volatile i32 tried_busy;

static Tried *tried_of(const wch *name, int make)
{
    Tried *found = NULL;
    i32 i;
    while (__sync_lock_test_and_set(&tried_busy, 1)) real.Sleep(0);
    for (i = 0; i < countof(tried) && !found; i++)
        if (tried[i].name[0] && wstr_same(tried[i].name, name)) found = &tried[i];
    for (i = 0; make && i < countof(tried) && !found; i++)
        if (!tried[i].name[0]) {
            wstr_copy(tried[i].name, countof(tried[i].name), name);
            found = &tried[i];
        }
    __sync_lock_release(&tried_busy);
    return found;
}

static void try_more(const Try *t, int *known);

static void try_do(const Try *t)
{
    const wch *verb = t->word[0], *name = t->count >= 2 ? t->word[1] : L"";
    Tried *x = tried_of(name, 0);
    u32 answer, error;
    int known = 1;
    if (is(verb, L"open") && t->count >= 3) {
        const wch *kind = t->word[1];
        HANDLE handle;
        name = t->word[2];
        x = tried_of(name, 1);
        if (!x) return;
        real.SetLastError(0);
        if (is(kind, L"lock")) handle = os.CreateMutexW(NULL, 0, name);
        else if (is(kind, L"event")) handle = os.CreateEventW(NULL, 0, 0, name);
        else handle = os.CreateFileMappingW(BAD_HANDLE, NULL, 4, 0, t->count >= 4 ? (u32)number(t->word[3], 16) : 0x100, name);
        error = real.GetLastError();
        x->handle = handle;
        say("try %d: open %w %w: %s, last error %u", t->hand, kind, name, handle ? "a handle" : "NO HANDLE", error);
    } else if (is(verb, L"close") && x) {
        answer = (u32)os.CloseHandle(x->handle);
        x->handle = NULL;
        say("try %d: close %w: %u", t->hand, name, answer);
    } else if ((is(verb, L"take") || is(verb, L"wait")) && x) {
        answer = os.WaitForSingleObject(x->handle, t->count >= 3 ? (u32)number(t->word[2], 10) : 1000);
        say("try %d: %w %w: %x", t->hand, verb, name, answer);
    } else if (is(verb, L"release") && x) {
        answer = (u32)os.ReleaseMutex(x->handle);
        say("try %d: release %w: %u", t->hand, name, answer);
    } else if ((is(verb, L"set") || is(verb, L"reset") || is(verb, L"pulse")) && x) {
        answer = (u32)os.EventModify(x->handle, is(verb, L"set") ? EVENT_SET : is(verb, L"reset") ? EVENT_RESET : 1u);
        say("try %d: %w %w: %u", t->hand, verb, name, answer);
    } else if (is(verb, L"view") && x && t->count >= 3) {
        x->view = os.MapViewOfFile(x->handle, is(t->word[2], L"read") ? SHARED_TO_READ : SHARED_TO_WRITE, 0, 0, 0);
        say("try %d: view %w to %w: %s", t->hand, name, t->word[2], x->view ? "a view" : "NO VIEW");
    } else if (is(verb, L"unview") && x) {
        answer = (u32)os.UnmapViewOfFile(x->view);
        x->view = NULL;
        say("try %d: unview %w: %u", t->hand, name, answer);
    } else if (is(verb, L"poke") && x && x->view && t->count >= 4) {
        u32 at = (u32)number(t->word[2], 16), value = word_number(t->word[3], 0);
        say("try %d: poke %w %x %x", t->hand, name, at, value);
        memcpy(x->view + at, &value, 4);
    } else if (is(verb, L"carry") && x && x->view && t->count >= 4) {
        /* The word at one place of a piece, written at another: how "got is made equal to put" is done by a hand. */
        u32 from = (u32)number(t->word[2], 16), to = (u32)number(t->word[3], 16), value;
        memcpy(&value, x->view + from, 4);
        say("try %d: carry %w %x to %x: %x", t->hand, name, from, to, value);
        memcpy(x->view + to, &value, 4);
    } else if (is(verb, L"peek") && x && x->view && t->count >= 3) {
        u32 at = (u32)number(t->word[2], 16), value;
        memcpy(&value, x->view + at, 4);
        say("try %d: peek %w %x: %x", t->hand, name, at, value);
    } else if (is(verb, L"until") && x && x->view && t->count >= 5) {
        /* Look at a word until it holds one of the numbers given, or the time is up: how a caller waits for its answer. */
        u32 at = (u32)number(t->word[2], 16), limit = (u32)number(t->word[4], 10), began = car_now(), value = 0, wanted;
        int found = 0;
        while (!found) {
            const wch *q = t->word[3];
            memcpy(&value, x->view + at, 4);
            while (*q && !found) {
                q = numbers_next(q, &wanted);
                if (wanted == value) found = 1;
                if (*q != ',') break;
                q++;
            }
            if (found || car_now() - began >= limit) break;
            real.Sleep(1);
        }
        say("try %d: until %w %x: %s with %x", t->hand, name, at, found ? "found" : "THE TIME IS UP", value);
    } else if (is(verb, L"write") && t->count >= 5) {
        /* write ID ADDRESS SIZE VALUE: into a made-up program's memory, through a handle to it. */
        HANDLE process = os.OpenProcess(0x38, 0, (u32)number(t->word[1], 16));
        u32 value = word_number(t->word[4], 0);
        uptr done = 0;
        answer = process ? (u32)os.WriteProcessMemory(process, (void *)(uptr)number(t->word[2], 16), &value, (uptr)number(t->word[3], 10), &done) : 0;
        if (process) os.CloseHandle(process);
        say("try %d: write %w %w: %u", t->hand, t->word[1], t->word[2], answer);
    } else if (is(verb, L"read") && t->count >= 3) {
        HANDLE process = os.OpenProcess(0x10, 0, (u32)number(t->word[1], 16));
        u32 value = 0;
        uptr done = 0;
        answer = process ? (u32)os.ReadProcessMemory(process, (const void *)(uptr)number(t->word[2], 16), &value, 4, &done) : 0;
        if (process) os.CloseHandle(process);
        say("try %d: read %w %w: %u, %x", t->hand, t->word[1], t->word[2], answer, value);
    } else if (is(verb, L"urgency") && t->count >= 2) {
        answer = (u32)os.CeSetThreadPriority(OWN_THREAD, (i32)number(t->word[1], 10));
        say("try %d: urgency %w: %u", t->hand, t->word[1], answer);
    } else if (is(verb, L"sleep") && t->count >= 2) {
        os.Sleep((u32)number(t->word[1], 10));
    } else if (is(verb, L"scribble")) {
        /* A line to a file of the program's own, as its log is written. */
        wch path[PATH_CAP];
        HANDLE file;
        u32 done = 0;
        os.CreateDirectoryW(data_root, NULL);
        wstr_copy(path, PATH_CAP, data_root);
        wstr_cat(path, PATH_CAP, L"\\try.txt");
        file = os.CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, ATTR_NORMAL, NULL);
        if (file != BAD_HANDLE) {
            os.WriteFile(file, "a line\r\n", 8, &done, NULL);
            os.CloseHandle(file);
        }
        say("try %d: scribble: %u bytes", t->hand, done);
    } else {
        known = 0;
        try_more(t, &known);
        if (!known) say("try %d: NOT DONE: %w %w (not a step, or nothing of that name is open)", t->hand, verb ? verb : L"(nothing)", name);
    }
}

static u32 hand_thread(void *hand)
{
    i32 which = (i32)(uptr)hand, i;
    for (i = 0; i < try_count && !car_over; i++) {
        if (tries[i].hand != which) continue;
        while (car_now() < tries[i].at && !car_over) real.Sleep(1);
        try_do(&tries[i]);
    }
    return 0;
}

/* ---- the car's call system: the table of servers, each server's queue of calls, and how a server serves ----
 *
 * As the car's shared interface library was read to do it (the reader's notes of 2026-12-28, question 2). The home
 * screen is the one caller; every other interface program is a server, the phone program among them. A server's queue
 * is a piece of shared memory: four bytes with its size, then the room (0x10400), put, got, the state, and the data.
 * The state: 0 free, 1 called, 2 running, 3 the answer did not fit, 4 done. */

#define SERVERS_MOST 40
#define Q_SIZE 0u
#define Q_ROOM 4u
#define Q_PUT 8u
#define Q_GOT 12u
#define Q_STATE 16u
#define Q_DATA 20u
#define Q_ROOM_IS 0x10400u
#define Q_WHOLE (Q_DATA + Q_ROOM_IS)
#define TABLE_WHOLE 0x43C8u    /* 17,348 bytes behind the four that hold its size */
#define TABLE_COUNT 0x84u      /* each of these four bytes further in than the library counts them: the size stands in front */
#define TABLE_NAMES 0x8Cu      /* 128 bytes a server: its name, as wide text */
#define TABLE_WAKES 0x148Cu    /* 128 bytes a server: the name of the event that wakes its event thread */
#define TABLE_PROCESSES 0x288Cu

enum { BY_NOBODY, BY_HOME, BY_PROGRAM, BY_SOMEONE_GONE };
typedef struct {
    int there, started, phone;
    int named;                  /* a "server" line says what it is: its event thread runs from the start */
    i32 row;
    wch name[64], wake_name[64];
    u32 process, slow, urgency;
    u32 place;                  /* its place in the home screen's list: the upper half of the number of a function of its */
    i32 queue, lock, own_event, wake_event;
    volatile int sits;          /* its event thread sits in its wait after a call: whose call it was (BY_...) */
    int called_by;              /* who made the state 1 for the call that waits or is served */
    u32 answered_at, served, errors;
} Server;
static Server servers[SERVERS_MOST];
static i32 server_count;
static int servers_given; /* a "servers" line says how many rows the table has */
static i32 table_memory = -1, answer_event = -1;
static i32 answer_from = -1;    /* the server that set the unit-wide answer event last */

static const char *const word_names[] = {"the rear camera", "telematics", "media", "the phone's page", "display off", "a pop-up", "other"};

static const char *word_name(u32 x)
{
    return x < 7 ? word_names[x] : "no word of the home screen's";
}

/* The car's phone program, made up: what it keeps of its own beside the words of its memory. */
enum { PP_WORD = 1, PP_PLAYER_LOADED, PP_NOTICE };
static struct {
    int there, waits; /* waits: its event thread begins in its wait after a call; 1: a call of this program's earlier life, 2: someone else's */
    u32 thread;       /* its one event thread */
    u32 id, urgency;
    i32 row;
    uptr heap, heap_end, heap_next; /* where it makes its new things */
    struct { int what; u32 a, b, c; } events[64]; /* what is in line for its one event thread */
    u32 event_put, event_got;
    u32 asked_phone, asked_page, asked_leave, asked_setup, words, sent_touches;
    u32 deaf_until; /* "at MS phone-program deaf MS2": until then its event thread serves nothing and handles nothing */
} pp = {0, 0, 0, 0, URGENCY_USUAL, 18, 0, 0, 0, {{0, 0, 0, 0}}, 0, 0, 0, 0, 0, 0, 0, 0};

/* What the stand-in knows of the program's own call into the call system. */
static struct {
    int open;           /* the program has made the state 1 and has not made it nought: its call is on its way */
    int owes;           /* it has its answer and has not set the phone program's event again */
    u32 state_at_take, calls, word;
} caller;

/* The made-up home screen. */
static struct {
    int there;
    u32 urgency, gap_a, gap_b, patience;
    u32 thread;
    HANDLE wake;
    Happening *jobs[64];
    u32 job_put, job_got;
    i32 round[SERVERS_MOST]; /* the servers it has called in the round that is not ended */
    i32 round_count;
    u32 lost, gave_up, early, answered;
} home = {0, URGENCY_USUAL, 0, 0, 1000, 0, NULL, {NULL}, 0, 0, {0}, 0, 0, 0, 0, 0};

/* The made-up phone. */
static struct {
    int there, deaf;
    u32 after;                              /* how long it takes to do what it is asked */
    u32 step_told, step_connected, step_first;
    int has_screen, lent;                   /* lent: the car has borrowed the screen from it, and it gets it back */
    u32 turn;                               /* goes up at every connecting and every going: what was due for a session that is over does nothing */
    u32 w, h, mw, mh, fps, features;        /* what it was told */
    u32 speech;                             /* who holds speech in what it reports: 0 nobody, 1 the phone, 2 the car */
    u32 asked, connected;
} phone = {0, 0, 40, 30, 30, 30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

enum { DUE_TOLD = 1, DUE_CONNECTED, DUE_REPORTS, DUE_TAKES, DUE_LOSES, DUE_LENDS, DUE_BACK };
typedef struct { int what; u32 at, seq, turn, a; } Due;
static Due dues[64];
static u32 due_seq;

/* Under the car's lock: so many ms from now, that is due. */
static void due_in(u32 ms, int what, u32 a)
{
    i32 i;
    for (i = 0; i < countof(dues); i++)
        if (!dues[i].what) {
            dues[i].what = what;
            dues[i].at = car_now() + ms;
            dues[i].seq = ++due_seq;
            dues[i].turn = phone.turn;
            dues[i].a = a;
            return;
        }
}

enum { MOMENT_LOCK, MOMENT_CALLED, MOMENT_ANSWERED, MOMENT_COUNT };
static u32 moment_seen[MOMENT_COUNT];
static void moment(int which, i32 lock);

/* ---- the words of the phone program's memory ---- */

#define PP_CHANGE_WAITS 0xD03B8u      /* a byte: a change of who has the screen is to be sent to the phone */
#define PP_BORROW_COUNT 0xD03E4u      /* a word the screen object's handler reads */
#define PP_STOPPING 0xD03EFu          /* a byte: the program is being stopped */
#define PP_CHANGE_BITS 0xD03F4u
#define PP_MEDIA_IN_FRONT 0xD03F8u    /* a byte */
#define PP_LIBRARY_FUNCTION 0xBF124u  /* holds the address of a function of the phone link's library, 0x730E8 into it */
#define LIB_FUNCTION_AT 0x730E8u
#define LIB_LIST_AT 0xA24FCu          /* the library's own word that holds its list of records of the told size */

static u32 pw(uptr a)
{
    return word_now(pp.id, a);
}

static void pw_put(uptr a, u32 v)
{
    plant(pp.id, a, v);
}

static u32 pb(uptr a)
{
    return (pw(a & ~(uptr)3) >> (8 * (u32)(a & 3))) & 0xFFu;
}

static void pb_put(uptr a, u32 v)
{
    uptr word = a & ~(uptr)3;
    u32 shift = 8 * (u32)(a & 3);
    pw_put(word, (pw(word) & ~(0xFFu << shift)) | (v & 0xFFu) << shift);
}

/* A new thing of the phone program's own, of noughts, where the description says it makes them. */
static uptr pp_new(u32 bytes)
{
    uptr at = pp.heap_next;
    u32 i;
    bytes = (bytes + 7) & ~7u;
    if (!pp.heap || at + bytes > pp.heap_end) stop("standin.txt: the made-up phone program has nowhere to make a new thing: its line needs \"heap FROM TO\"");
    pp.heap_next += bytes;
    for (i = 0; i < bytes; i += 4) pw_put(at + i, 0);
    return at;
}

static void pp_event_put(int what, u32 a, u32 b, u32 c)
{
    u32 at = pp.event_put % countof(pp.events);
    if (pp.event_put - pp.event_got >= countof(pp.events)) return;
    pp.events[at].what = what;
    pp.events[at].a = a;
    pp.events[at].b = b;
    pp.events[at].c = c;
    pp.event_put++;
}

/* ---- what the phone program tells the home screen: events, which are not answered ---- */

enum { TOLD_PAGE, TOLD_LEAVE, TOLD_SETUP };

static void home_is_told(int what, const char *why)
{
    if (what == TOLD_PAGE) {
        pp.asked_page++;
        say("phone-program: ASKS THE HOME SCREEN FOR THE CAR'S OWN PHONE PAGE (the event requestApplicationScreenChange with yes): %s", why);
    } else if (what == TOLD_LEAVE) {
        pp.asked_leave++;
        say("phone-program: tells the home screen that the phone's page is not wanted (the event requestApplicationScreenChange with no): %s", why);
    } else {
        pp.asked_setup++;
        say("phone-program: asks the home screen for the video's set-up (the event requestVideoSetup): %s", why);
    }
}

/* ---- the phone, made up ---- */

static void stream_of_the_phone(int on)
{
    if (on) {
        stream_begins(phone.w, phone.h);
    } else if (ring.on) {
        stream_ends();
        if (pb(PHONE_PLAYER_HAS_LOADED)) {
            pb_put(PHONE_PLAYER_HAS_LOADED, 0);
            say("phone-program: the stream is taken down: the byte that says the car's player has loaded is nought again");
        }
    }
}

static void pp_modes_changed(u32 entity, u32 speech);

/* The phone reports its modes: who has the screen (1 the phone, 2 the car) and who holds speech. */
static void phone_reports(u32 entity)
{
    say("phone: reports its modes: %s has the screen; speech is held by %s", entity == 1 ? "the phone" : "the car",
        phone.speech == 1 ? "the phone" : phone.speech == 2 ? "the car" : "nobody");
    pp_modes_changed(entity, phone.speech);
}

/* The phone is asked for its screen (the phone link's "request UI"). */
static void phone_is_asked(u32 what)
{
    phone.asked++;
    say("phone: is asked for its screen, to open %s", what == 0 ? "what was open last" : what == 1 ? "music" : "what plays now");
    if (!phone.there) return;
    if (phone.deaf) say("phone: does not take the screen (the description says it does not)");
    else due_in(phone.after, DUE_TAKES, 0);
}

static const u32 record_take[6] = {1, 1, 500, 500, 100, 0};          /* the car takes the screen; the phone may take it back on a user's action */
static const u32 record_borrow_never[6] = {1, 3, 500, 0, 0, 1000};   /* the car borrows, and is never to be asked to give back */
static const u32 record_borrow_user[6] = {1, 3, 500, 0, 0, 500};     /* the car borrows, to be given back on a user's action */
static const u32 record_unborrow[6] = {1, 4, 0, 0, 0, 0};            /* the car gives back what it borrowed */

static const char *record_name(const u32 *r)
{
    if (!memcmp(r, record_take, sizeof record_take)) return "the car takes the screen";
    if (!memcmp(r, record_borrow_never, sizeof record_take)) return "the car borrows the screen, never to be asked for it back";
    if (!memcmp(r, record_borrow_user, sizeof record_take)) return "the car borrows the screen until the user asks for it";
    if (!memcmp(r, record_unborrow, sizeof record_take)) return "the car gives back what it borrowed";
    return "a request this file has no name for";
}

/* A change of who has the screen is sent to the phone (the phone link's "change modes"). */
static void phone_is_sent(const u32 *record)
{
    say("phone: is sent a change: %s", record_name(record));
    if (!phone.there) return;
    if (record[1] == 1) due_in(phone.after, DUE_LOSES, 0);
    else if (record[1] == 3) due_in(phone.after, DUE_LENDS, 0);
    else if (record[1] == 4) due_in(phone.after, DUE_BACK, 0);
}

/* The list of records of the told size that the phone link's library keeps (the reader's notes, question 3): the phone
 * program's word at 0xBF124 holds the address of a function 0x730E8 into the library; the library's word at +0xA24FC
 * holds the list; the list's +0x1C says how many records, its +0x20 leads to their addresses, the first first. */
static uptr library_base(void)
{
    u32 function = pw(PP_LIBRARY_FUNCTION);
    return function >= LIB_FUNCTION_AT ? function - LIB_FUNCTION_AT : 0;
}

static uptr first_record(void)
{
    uptr base = library_base(), list = base ? pw(base + LIB_LIST_AT) : 0;
    if (!list || !pw(list + 0x1C) || !pw(list + 0x20)) return 0;
    return pw(pw(list + 0x20));
}

/* The phone connects. The library makes a NEW record from the six numbers (the client, +0x3C, then +0x60), the client
 * holds it at +0x2C, and it is added behind the others in the library's list, which nothing is ever taken off. */
static void phone_connects(void)
{
    uptr client = pw(PHONE_CLIENT), numbers = client ? pw(client + 0x3C) : 0, base = library_base(), list, record, block, old;
    u32 count, i;
    if (pw(PHONE_SESSION) != 1) {
        say("phone: is to connect, and the session word is %u, not 1: nothing is done", pw(PHONE_SESSION));
        return;
    }
    if (!client || !numbers || !base) {
        say("phone: is to connect, and the phone program has no client object, no six numbers or no library: nothing is done");
        return;
    }
    phone.turn++;
    phone.connected++;
    phone.has_screen = phone.lent = 0;
    record = pp_new(0x30);
    pw_put(record, 0x00000D56u);          /* the library's own mark of a counted thing of this kind */
    pw_put(record + 4, 1);                /* held once: by the client */
    pw_put(record + 0x0C, pw(numbers + 0x70));
    if (pw(numbers + 0x74)) pw_put(record + 0x10, pw(numbers + 0x74));
    pw_put(record + 0x18, pw(numbers + 0x60));
    pw_put(record + 0x1C, pw(numbers + 0x64));
    pw_put(record + 0x20, pw(numbers + 0x68));
    pw_put(record + 0x24, pw(numbers + 0x6C));
    pw_put(record + 0x28, 1);
    pw_put(client + 0x2C, (u32)record);
    list = pw(base + LIB_LIST_AT);
    if (!list) {
        list = pp_new(0x30);
        pw_put(list, 0x00000156u);
        pw_put(list + 4, 1);
        pw_put(list + 0x0C, (u32)base + 0x1D304u);
        pw_put(list + 0x10, (u32)base + 0x1D368u);
        pw_put(list + 0x14, (u32)base + 0x1D640u);
        pw_put(base + LIB_LIST_AT, (u32)list);
    }
    count = pw(list + 0x1C);
    old = pw(list + 0x20);
    block = pp_new(4 * (count + 1)); /* a new, longer block for the addresses at every adding; the old one is given back */
    for (i = 0; i < count; i++) pw_put(block + 4 * i, pw(old + 4 * i));
    pw_put(block + 4 * count, (u32)record);
    pw_put(list + 0x20, (u32)block);
    pw_put(list + 0x1C, count + 1);
    pw_put(record + 4, 2);                /* and by the list */
    pw_put(PHONE_SESSION, 2);
    say("phone: connects: the session word is 2; a record of what a phone is told is made at %P from the six numbers %u, %u, %u, %u, %u, %u and added to the "
        "library's list, which has %u now",
        record, pw(numbers + 0x60), pw(numbers + 0x64), pw(numbers + 0x68), pw(numbers + 0x6C), pw(numbers + 0x70), pw(numbers + 0x74), count + 1);
    due_in(phone.step_told, DUE_TOLD, 0);
}

/* The phone is told the size of the screen: ALWAYS from the first record of the library's list. */
static void phone_told(void)
{
    uptr record = first_record(), client = pw(PHONE_CLIENT);
    if (!record) {
        say("phone: is to be told the size, and the library's list has no record: nothing is told");
        return;
    }
    phone.features = pw(record + 0x0C);
    phone.fps = pw(record + 0x10);
    phone.w = pw(record + 0x18);
    phone.h = pw(record + 0x1C);
    phone.mw = pw(record + 0x20);
    phone.mh = pw(record + 0x24);
    pw_put(PHONE_SESSION, 3);
    say("phone: IS TOLD %u by %u (%u by %u mm), %u pictures a second, features %u: the first record of the library's list, at %P%s; the session word is 3", phone.w,
        phone.h, phone.mw, phone.mh, phone.fps, phone.features, record,
        client && pw(client + 0x2C) == record ? ", which is this session's own" : ", which an earlier session made");
    due_in(phone.step_connected, DUE_CONNECTED, 0);
}

/* The cable is out. */
static void phone_goes(void)
{
    uptr screen = pw(PHONE_SCREEN), client = pw(PHONE_CLIENT), input = pw(PHONE_INPUT), record = client ? pw(client + 0x2C) : 0;
    u32 owner = screen ? pw(screen + PHONE_SCREEN_OWNER) : 0, session = pw(PHONE_SESSION);
    i32 i;
    if (session == 1) {
        say("phone: is to go, and no phone is there: nothing is done");
        return;
    }
    phone.turn++;
    phone.has_screen = phone.lent = 0;
    say("phone: goes (the cable is out)");
    stream_of_the_phone(0);
    pw_put(PHONE_SESSION, 1);
    if (screen) {
        /* The screen object at the end of a session: the home screen is told no; the book goes back to "the car" ONLY IF
         * the owner word is 3 or 4: an owner of 1 or 2 stays as it is into the next session. */
        home_is_told(TOLD_LEAVE, "the session is over");
        if (owner == 3 || owner == 4) {
            for (i = 0; i < 6; i++) {
                pw_put(screen + 4 + 4 * i, record_take[i]);
                pw_put(screen + 0x20 + 4 * i, record_take[i]);
            }
            pw_put(screen + PHONE_SCREEN_OWNER, 0);
            say("phone-program: the session is over: the owner word is made 0 (it was %u)", owner);
        } else {
            say("phone-program: the session is over: the owner word stays %u into the next session", owner);
        }
        pb_put(screen + 0x64, 0);
        pb_put(screen + 0x65, 0);
        pb_put(screen + 0x66, 0);
    }
    if (record) {
        /* The client lets go of its record and its word is nought. NOTHING takes the record off the library's list. */
        if (pw(record + 4)) pw_put(record + 4, pw(record + 4) - 1);
        pw_put(client + 0x2C, 0);
        say("phone-program: the client lets go of the record of what the phone was told: its word at +2c is nought, and the record at %P stays in the library's list", record);
    }
    if (input && pw(input + 8)) {
        pw_put(input + 8, 0); /* seen in the copies of test T-0016: no touch thread after the session */
        say("phone-program: its touch thread is gone with the session");
    }
}

/* ---- the phone program: what it does with the home screen's word, and with a report of the phone ----
 *
 * Written from the reader's notes on the car's own code (question 1), step by step; the numbers in the comments are
 * the notes' own sections. All of it under the car's lock. */

static void touch_thread_make(uptr input);

static void owner_made(uptr screen, u32 owner, const char *why)
{
    u32 was = pw(screen + PHONE_SCREEN_OWNER);
    pw_put(screen + PHONE_SCREEN_OWNER, owner);
    say("phone-program: the owner word is made %u (it was %u): %s", owner, was, why);
}

/* "requestChangeModes": the request now in force and its second copy, the owner word at once, and the mark that a change
 * is to be sent. `second`: what is to be asked when the borrowing ends, when that is another request. */
static void screen_asks(uptr screen, u32 owner, const u32 *record, const u32 *second)
{
    i32 i;
    for (i = 0; i < 6; i++) {
        pw_put(screen + 4 + 4 * i, record[i]);
        pw_put(screen + 0x20 + 4 * i, (second ? second : record)[i]);
    }
    owner_made(screen, owner, record_name(record));
    pb_put(PP_CHANGE_WAITS, 1);
    pw_put(PP_CHANGE_BITS, pw(PP_CHANGE_BITS) | 1u);
}

static void asks_the_phone(const char *why)
{
    pb_put(PHONE_ASK_THE_PHONE, 1);
    say("phone-program: its screen object sets the byte that asks the phone for its screen: %s", why);
}

/* 1.3: the screen object's own handler. Reached only for a word that differs from the noted one. */
static void pp_screen_handles(uptr s, u32 x)
{
    u32 n = pw(PP_BORROW_COUNT), owner = pw(s + PHONE_SCREEN_OWNER), was = pw(s + 0x5C);
    if (x == 1 && (owner == 3 || owner == 4)) pb_put(s + 0x50, 1);
    if (x != 1) pb_put(s + 0x50, 0);
    if (pw(s + 0x58) == 3 && x == 5) {
        say("phone-program: its screen object drops the pop-up: its own copy of the last word is 3, and stays 3");
        return;
    }
    if (x == 3) {
        if (owner == 1 || owner == 2) {
            if (pb(s + 0x64) == 1) {
                screen_asks(s, 0, record_unborrow, NULL);
                asks_the_phone("the session began with a borrow");
            } else if (was == 3) {
                pb_put(s + 0x65, n < 2 ? 0 : 1);
                pb_put(s + 0x66, n < 2 ? 1 : 0);
                screen_asks(s, 0, record_unborrow, NULL); /* and no asking for the phone's page: the phone had the screen when the car borrowed */
            } else if (was == 0 || was == 4) {
                screen_asks(s, 0, record_unborrow, NULL);
                asks_the_phone("the car had the screen when it borrowed");
            } else {
                say("phone-program: its screen object asks the phone for nothing: the owner as it was when the car borrowed is %u", was);
            }
            pw_put(s + 0x5C, 3);
        } else if (owner == 0) {
            asks_the_phone("the car has the screen");
        } else {
            say("phone-program: its screen object does nothing at all: the owner word is %u, the phone has the screen", owner);
        }
        pb_put(s + 0x64, 0);
    } else if (x == 0 || x == 1) {
        if (owner == 1) {
            screen_asks(s, 2, record_borrow_never, n < 2 ? NULL : record_unborrow);
        } else if (owner == 0 || owner == 3 || owner == 4) {
            pw_put(s + 0x5C, owner);
            screen_asks(s, 2, record_borrow_never, NULL);
        } else {
            say("phone-program: its screen object does nothing: the owner word is %u already", owner);
        }
        pb_put(s + 0x65, 0);
        pb_put(s + 0x66, 0);
    } else if (x == 4 || x == 5) {
        if (owner == 2) {
            screen_asks(s, 1, record_borrow_user, n < 2 ? NULL : record_unborrow);
        } else if (owner == 0 || owner == 3 || owner == 4) {
            pw_put(s + 0x5C, owner);
            screen_asks(s, 1, record_borrow_user, NULL);
        } else {
            say("phone-program: its screen object does nothing: the owner word is %u already", owner);
        }
        pb_put(s + 0x65, 0);
        pb_put(s + 0x66, 0);
    } else {
        if (owner == 1 || owner == 2) {
            if (pb(s + 0x64) == 1) screen_asks(s, 0, record_take, NULL);
            else if (was == 3 || was == 4) screen_asks(s, 0, record_take, NULL);
            else if (was == 0) screen_asks(s, 0, record_unborrow, NULL);
            else say("phone-program: its screen object asks the phone for nothing: the owner as it was when the car borrowed is %u", was);
            pw_put(s + 0x5C, 0);
        } else if (owner == 3 || owner == 4) {
            screen_asks(s, 0, record_take, NULL);
        } else if (owner == 0 && (pb(s + 0x65) == 1 || pb(s + 0x66) == 1)) {
            screen_asks(s, 0, record_take, NULL);
        } else {
            say("phone-program: its screen object does nothing: the owner word is %u, the car has the screen", owner);
        }
        pb_put(s + 0x64, 0);
        pb_put(s + 0x65, 0);
        pb_put(s + 0x66, 0);
    }
    pw_put(s + 0x58, x);
}

/* 1.5 "callChangeModes": a change that waits is sent to the phone. */
static void pp_change_modes(void)
{
    u32 session = pw(PHONE_SESSION), record[6];
    uptr s = pw(PHONE_SCREEN);
    i32 i;
    if (session != 3 && session != 4) {
        pb_put(PP_CHANGE_WAITS, 0);
        pw_put(PP_CHANGE_BITS, 0);
        return;
    }
    if (!pb(PP_CHANGE_WAITS)) return;
    if (pb(PP_STOPPING)) {
        pb_put(PP_CHANGE_WAITS, 0);
        pw_put(PP_CHANGE_BITS, 0);
        return;
    }
    for (i = 0; i < 6; i++) record[i] = pw(s + 4 + 4 * i);
    say("phone-program: a change is sent to the phone: %s", record_name(record));
    phone_is_sent(record);
    pb_put(PP_CHANGE_WAITS, 0);
}

/* 1.6 "callRequestUI": the phone is asked for its screen if the byte that asks is 1 and the byte that says not to is
 * nought, whoever set them. */
static void pp_request_ui(void)
{
    u32 session = pw(PHONE_SESSION), what;
    if (session != 3 && session != 4) {
        pb_put(PHONE_ASK_THE_PHONE, 0);
        pw_put(PHONE_WHAT_TO_OPEN, 0);
        return;
    }
    if (!pb(PHONE_ASK_THE_PHONE)) return;
    if (pb(PHONE_BUT_DO_NOT)) {
        pb_put(PHONE_ASK_THE_PHONE, 0);
        say("phone-program: does not ask the phone for its screen: the byte that says not to is set; the byte that asks is cleared");
        return;
    }
    pb_put(PHONE_ASK_THE_PHONE, 0);
    if (pw(PHONE_CLIENT)) {
        what = pw(PHONE_WHAT_TO_OPEN);
        if (what <= 2) {
            pp.asked_phone++;
            say("phone-program: ASKS THE PHONE FOR ITS SCREEN, to open %s", what == 0 ? "what was open last" : what == 1 ? "music" : "what plays now");
            phone_is_asked(what);
        } else {
            say("phone-program: what to open is %u, which it has no request for: the phone is not asked", what);
        }
    }
    pw_put(PHONE_WHAT_TO_OPEN, 0);
}

/* 1.2: the handler proper, on the program's event thread, some time after the call that brought the word was answered. */
static void pp_word(u32 x)
{
    uptr s = pw(PHONE_SCREEN), input = pw(PHONE_INPUT);
    u32 noted = pw(PHONE_WORD_OF_THE_HOME_SCREEN), session;
    pp.words++;
    if (!s || !input) {
        say("phone-program: has no screen object or no input object: the word %u is not handled", x);
        return;
    }
    say("phone-program: handles the word %u (%s): it has noted %u, the owner word is %u, the session word %u", x, word_name(x), noted, pw(s + PHONE_SCREEN_OWNER),
        pw(PHONE_SESSION));
    if (noted != x) {
        pp_screen_handles(s, x);
        pw_put(PHONE_WORD_OF_THE_HOME_SCREEN, x);
    } else {
        say("phone-program: the word is the one it has noted: its screen object is not asked, and nothing is noted");
    }
    if (x == 2) pb_put(PP_MEDIA_IN_FRONT, 1);
    else if (x == 3 || x == 6 || x == 1) pb_put(PP_MEDIA_IN_FRONT, 0);
    session = pw(PHONE_SESSION);
    if (session != 3 && session != 4) {
        say("phone-program: no phone session (the session word is %u): nothing more is done with the word", session);
        return;
    }
    /* 1.4: the input object. The mark that touches are wanted is set for the phone's page and cleared for anything else. */
    if (x == 3) {
        pw_put(input + 0x38, 1);
        if (pw(input + 4) && !pw(input + 8)) touch_thread_make(input);
    } else {
        pw_put(input + 0x38, 0);
    }
    say("phone-program: the mark that touches are wanted is %u", x == 3 ? 1u : 0u);
    pp_change_modes();
    pp_request_ui();
    if (x == 3 && pb(PHONE_PLAYER_HAS_LOADED) == 1) home_is_told(TOLD_SETUP, "the word is the phone's page and the car's player has loaded the stream");
    else pb_put(PHONE_BUT_DO_NOT, 0);
}

/* 1.7: a report of the phone about its modes. It comes on the phone link's own thread, not on the event thread, so it
 * is handled also while the event thread sits in a wait. In this order: the input object, the screen object, then a
 * change that waits is sent and the phone is asked for its screen if the bytes say so. */
static void pp_modes_changed(u32 entity, u32 speech)
{
    uptr s = pw(PHONE_SCREEN), input = pw(PHONE_INPUT);
    u32 owner;
    if (!s || !input) return;
    /* The mark at input +0x40 says who holds speech; it is written anew at EVERY report, and by nothing else. */
    pw_put(input + 0x40, speech == 1 ? 2u : speech == 2 ? 1u : 0u);
    owner = pw(s + PHONE_SCREEN_OWNER);
    if (entity == 1) {
        if (owner == 2) {
            say("phone-program: the phone reports that it has the screen while the car has borrowed it for good (owner 2): an error is logged, and nothing is done");
        } else if (owner == 0 || owner == 1) {
            char why[96];
            fmt(why, (i32)sizeof why, "the phone reported that it has the screen while the owner word was %u", owner);
            home_is_told(TOLD_PAGE, why);
            owner_made(s, 3, "the phone reported that it has the screen");
        } else {
            say("phone-program: the phone reports that it has the screen, and the owner word is %u already: the home screen is told nothing", owner);
        }
    } else if (entity == 2) {
        if (owner == 3 || owner == 4) {
            home_is_told(TOLD_LEAVE, "the phone reported that the car has the screen");
            owner_made(s, 0, "the phone reported that the car has the screen");
        } else if (owner == 0 && pb(s + 0x65) == 0 && pb(s + 0x66) == 1) {
            home_is_told(TOLD_LEAVE, "the phone reported that the car has the screen, and the mark of a watched section is set");
        }
    }
    pp_change_modes();
    pp_request_ui();
}

/* The car's own player has loaded the stream: an event of the phone program's event thread (1.8). The byte is set, and
 * the home screen is asked for the video's set-up WITHOUT a look at the home screen's word or at the owner. */
static void player_has_loaded(void)
{
    if (!pp.there) return;
    pp_event_put(PP_PLAYER_LOADED, 0, 0, 0);
    event_set_in(servers[pp.row].wake_event);
}

/* ---- touches: what the phone program's touch thread keeps, and what a notice does with it (question 5) ---- */

#define TOUCH_KEPT_MOST 60u

static void touch_thread_make(uptr input)
{
    uptr t = pp_new(0x130), store = pp_new(TOUCH_KEPT_MOST * 20);
    i32 i;
    pw_put(t + 0xE8, pw(input + 4));
    for (i = 0; i < 4; i++) pw_put(t + 0xF0 + 4 * i, pw(input + 0xC + 4 * i)); /* its OWN copy of the area for touches */
    pw_put(t + 0x108, (u32)store);
    pw_put(t + 0x10C, (u32)store);
    pw_put(input + 8, (u32)t);
    say("phone-program: makes its touch thread at %P, with its own copy of the area for touches: %u, %u, %u by %u", t, pw(t + 0xF0), pw(t + 0xF4), pw(t + 0xF8),
        pw(t + 0xFC));
}

static void touch_sent(const char *by, u32 touching, u32 x, u32 y, u32 left, u32 top)
{
    pp.sent_touches++;
    say("phone: is sent a touch %s: %s at %d,%d", by, touching ? "down" : "up", (i32)(x - left), (i32)(y - top));
}

/* A finger on the panel, as the car's reader of the touch panel hands it to the phone program's touch thread. A record of
 * twenty bytes is made of it: the finger, the time, a byte for touching or not, x, y. Outside the thread's own copy of
 * the area it becomes "not touching, at the area's corner". The finger that is being passed on goes straight to the
 * phone; anything else is kept, sixty records at most, the oldest dropped first. Under the car's lock. */
static void finger_on_panel(u32 finger, u32 touching, u32 x, u32 y, u32 stamp)
{
    uptr input = pp.there ? pw(PHONE_INPUT) : 0, t = input ? pw(input + 8) : 0, begin, end;
    u32 left, top, width, height, i;
    if (!t) {
        say("touch: a finger is on the panel, and the phone program has no touch thread: nothing is kept");
        return;
    }
    left = pw(t + 0xF0);
    top = pw(t + 0xF4);
    width = pw(t + 0xF8);
    height = pw(t + 0xFC);
    if (x < left || x >= left + width || y < top || y >= top + height) {
        touching = 0;
        x = left;
        y = top;
    }
    if (finger == pw(t + 0x100)) {
        if (!touching) pw_put(t + 0x100, 0);
        touch_sent("by the touch thread itself", touching, x, y, left, top);
        return;
    }
    begin = pw(t + 0x108);
    end = pw(t + 0x10C);
    if (!begin) {
        begin = end = pp_new(TOUCH_KEPT_MOST * 20);
        pw_put(t + 0x108, (u32)begin);
    }
    if ((end - begin) / 20 >= TOUCH_KEPT_MOST) {
        for (i = 0; i + 20 < end - begin; i += 4) pw_put(begin + i, pw(begin + i + 20));
        end -= 20;
    }
    pw_put(end, finger);
    pw_put(end + 4, stamp);
    pw_put(end + 8, touching ? 1u : 0u);
    pw_put(end + 12, x);
    pw_put(end + 16, y);
    end += 20;
    pw_put(t + 0x10C, (u32)end);
    say("touch: kept: finger %u, time %u, %s, at %u,%u (%u are kept)", finger, stamp, touching ? "down" : "up", x, y, (u32)((end - begin) / 20));
}

/* A notice "finger N, at time T, is for the phone" (5.3), on the event thread. It is taken only in a session, when
 * touches are wanted and the touch thread exists, and for ONE finger. The kept record of that finger whose time
 * EQUALS the notice's is where the passing on begins: it and what follows it are sent to the phone, each with the left
 * and top of the input object's area taken off. Every record that is passed is taken out of the store. */
static void pp_notice(u32 count, u32 finger, u32 time)
{
    uptr input = pw(PHONE_INPUT), t = input ? pw(input + 8) : 0, begin, end, at, keep;
    u32 session = pw(PHONE_SESSION), sent = 0, left, top;
    int ended = 0;
    if (session != 3 && session != 4) {
        say("phone-program: a notice of a touch, and no phone session: dropped");
        return;
    }
    if (!input || !pw(input + 0x38) || !t || !count) {
        say("phone-program: a notice of a touch is dropped: %s", !input || !t ? "it has no touch thread" : !count ? "it names no finger" : "touches are not wanted");
        return;
    }
    if (count != 1) {
        say("phone-program: a notice of a touch names %u fingers: only one finger at a time is passed on, and nothing is done", count);
        return;
    }
    if (!pw(t + 0x100)) pw_put(t + 0x100, finger);
    left = pw(input + 0xC);
    top = pw(input + 0x10);
    begin = pw(t + 0x108);
    end = pw(t + 0x10C);
    say("phone-program: a notice of a touch: finger %u at time %u; %u records are kept", finger, time, (u32)((end - begin) / 20));
    for (at = begin; at < end && !ended; at += 20) {
        u32 its_finger = pw(at), its_time = pw(at + 4), touching = pw(at + 8) & 0xFFu;
        if (its_finger != finger || its_finger != pw(t + 0x100)) continue;
        if (its_time == time) {
            if (!touching) {
                ended = 1; /* an "up" with that very time ends the search */
                continue;
            }
        } else if (its_time > time) {
            if (!sent) continue;
            if (!touching) pw_put(t + 0x100, 0); /* the finger is lifted: the place for a finger that is passed on is free */
        } else {
            continue;
        }
        touch_sent("for the notice", touching, pw(at + 12), pw(at + 16), left, top);
        sent++;
    }
    /* What was passed is out of the store; what the search did not come to stays. */
    for (keep = begin; at < end; at += 4, keep += 4) pw_put(keep, pw(at));
    pw_put(t + 0x10C, (u32)keep);
    if (!sent) say("phone-program: no kept \"down\" of finger %u has the time %u: nothing is sent to the phone", finger, time);
}

/* For a later stand-in of the car's library through which a touch is handed on: the notice that library sends the phone
 * program, with what it carries: how many fingers, their numbers, and a time. It is put in line for the phone program's
 * event thread, as any event of the car's is. */
static void phone_program_notice(u32 count, const u32 *fingers, u32 time)
{
    if (!pp.there) return;
    car_enter();
    pp_event_put(PP_NOTICE, count, count && fingers ? fingers[0] : 0, time);
    event_set_in(servers[pp.row].wake_event);
    car_exit();
}

/* ---- the car's library through which a touch is handed on (IPILib.dll), made up (src/touch.c) ----
 *
 * Three functions, by the names the car's own library has for them (read in our copy of it, 2026-12-28):
 *   - the one that hands back the library's one object in the calling program: nought when the program has none;
 *   - the one that makes that object in memory the caller gives (it writes at least 0x26C bytes of it, and the
 *     library keeps the address);
 *   - the notice: a count of fingers (a byte), that many finger numbers, and a time. A count above four, or a
 *     count with no numbers, is answered with 4 and nothing is sent. Otherwise the library's sender carries the
 *     notice to the phone program, which it finds by its name; with no phone program the notice is kept and the
 *     answer is 2.
 * The sender is made at the first notice, and its making tells the program's one object of itself WITHOUT a look at
 * whether there is one: a first notice from a program that has none reads through a pointer that is nought. Here it
 * does too, so that a test sees the fault it would be. */
static struct {
    int there, has_one, sender;
    const wch *lacks[4];
    i32 lacks_count;
    u32 answers;        /* nought: the notice is sent. Anything else: the library answers that, and sends nothing */
    int faults;         /* something inside the library faults at a notice, whatever the program made first */
    void *object;       /* the library's one object in this program */
    u32 notices, made, refused, kept;
} ipi;
static char ipi_library; /* its address stands for the library */
static u8 ipi_of_the_car[0x26C];

static void *ipi_the_one(void)
{
    return ipi.object;
}

static void ipi_make(void *room)
{
    memset(room, 0x5A, 0x26C); /* its own making writes that much of what it is given, at the least */
    ipi.object = room;
    ipi.made++;
    say("touch-library: the library's one object is made in memory the program gave: 26c bytes of it are written");
}

static u32 ipi_notice(u32 count, const u32 *fingers, u32 time)
{
    count &= 0xFFu; /* a byte */
    if (count > 4 || (count && !fingers)) {
        ipi.refused++;
        say("touch-library: a notice of %u fingers%s is refused: the answer is 4, and nothing is sent", count, count <= 4 ? " with no numbers" : "");
        return 4;
    }
    if (!ipi.sender) {
        if (!ipi.object) {
            say("touch-library: A NOTICE IS GIVEN BY A PROGRAM THAT HAS NONE OF THE LIBRARY'S ONE OBJECT: the library's sender is made at this first notice, "
                "and tells that object of itself through a pointer that is nought");
            count = *(volatile u32 *)(uptr)ipi.object; /* the fault it is on the unit */
        }
        ipi.sender = 1;
        say("touch-library: the library's sender is made at this first notice, and the program's one object is told of it");
    }
    if (ipi.answers) {
        ipi.refused++;
        say("touch-library: a notice is given (%u fingers, the first %u, the time %u): the library answers %u, as the description says, and sends nothing", count,
            count ? fingers[0] : 0, time, ipi.answers);
        return ipi.answers;
    }
    if (!pp.there) {
        ipi.kept++;
        say("touch-library: a notice is given (%u fingers, the first %u, the time %u): there is no phone program to send it to: it is kept, and the answer is 2",
            count, count ? fingers[0] : 0, time);
        return 2;
    }
    if (ipi.faults) {
        say("touch-library: a notice is given, and something inside the library faults, as the description has it");
        ipi.notices += *(volatile u32 *)(uptr)(ipi.faults - 1); /* memory that is not there: nought */
    }
    ipi.notices++;
    say("touch-library: a notice is given: %u fingers, the first %u, the time %u; it is sent to the phone program", count, count ? fingers[0] : 0, time);
    phone_program_notice(count, fingers, time);
    return 0;
}

static const struct {
    const char *name;
    void *function;
} ipi_names[] = {
    {"?NotifyTouchEvent@IPI_DiPO@@SA?AW4IPI_RESULT@@EPAKK@Z", (void *)(uptr)ipi_notice},
    {"?GetInstance@IPI_ExternalInterface@@KAPAV1@XZ", (void *)(uptr)ipi_the_one},
    {"??_FIPI_ExternalInterface@@QAAXXZ", (void *)(uptr)ipi_make},
};

/* ---- what the made-up decoder and the made-up graphics library share ----
 *
 * A picture the made-up decoder hands back says by its content which picture it was handed: every byte of it is
 * worked out from a mark (a checksum of the bytes that were given in) and its place. The made-up graphics library
 * reads the mark back from the first four bytes of brightness and looks whether the whole of what it is given is
 * that picture: so a test sees, with nothing worked out by itself, which picture was drawn and that all of it was. */
static u32 mark_of(const u8 *bytes, u32 length)
{
    u32 mark = 2166136261u, i;
    for (i = 0; i < length; i++) mark = (mark ^ bytes[i]) * 16777619u;
    return mark;
}

static u8 light_of(u32 mark, u32 x, u32 y)
{
    return (u8)((mark >> (8 * ((x + y) & 3))) + 7 * x + 13 * y);
}

static u8 pair_of(u32 mark, u32 x, u32 y, u32 second)
{
    return second ? (u8)((mark >> 16) + 5 * x + 3 * y) : (u8)((mark >> 8) + 3 * x + 5 * y);
}

/* ---- the unit's decoder (libomxr_core.dll), made up (src/decode.c) ----
 *
 * The library's five functions by name, and a component with its table of functions, as the published standard for
 * such components lays them out and as the car's own filter uses them (read in our copy of the filter, 2026-12-28):
 *   - a structure is asked for and then set: an asking fills in the component's own version word, and a setting
 *     has to carry that word back;
 *   - the ports' numbers; each port's definition (how many buffers, how large, the picture's size; for the output
 *     also the line's length and the rows, which are the COMPONENT's to say, and the colours); the output's format;
 *     the two settings of the maker's own;
 *   - the states: loaded, idle, running. Idle is asked for, then the buffers are asked for, and the component is
 *     idle when it has them all. Back the same way: idle, loaded asked for, the buffers given back, loaded;
 *   - the buffers are the component's own;
 *   - a picture is given in whole, a start code in front of each of its units, in one buffer or in several of which
 *     the last carries the mark "end of the picture". The first picture has to be one that needs nothing before it;
 *   - a picture is handed back through the "filled" answer, on a thread of the component's own, as two planes: a
 *     byte of brightness a point, `line` bytes a row and `rows` rows; then the pairs of colour, `line` bytes a row.
 *     The two words that came with a picture (the eight bytes the ring has in front of it, which are no time that
 *     goes up) are handed back with it as they came; the pictures come back in the order they were given.
 * Every call is held against that order. One that is out of it is said loudly ("OUT OF ORDER") and counted, and
 * answered with the standard's number for it. */
enum { OMX_LOADED = 1, OMX_IDLE, OMX_RUNNING };
#define OMX_E_NO_ROOM 0x80001000u
#define OMX_E_UNDEFINED 0x80001001u
#define OMX_E_NOT_FOUND 0x80001003u
#define OMX_E_BAD 0x80001005u
#define OMX_E_NOT_THERE 0x80001006u
#define OMX_E_CORRUPT 0x8000100Bu
#define OMX_E_VERSION 0x8000100Fu
#define OMX_E_LATER 0x80001011u /* as src/decode.c has it: "try later" */
#define OMX_E_SAME 0x80001012u
#define OMX_E_STEP 0x80001017u
#define OMX_E_NOT_NOW 0x80001018u
#define OMX_E_INDEX 0x8000101Au
#define OMX_E_PORT 0x8000101Bu
#define OMX_TWO_PLANES 0x15u
#define OMX_END_OF_PICTURE 0x10u
#define OMX_MOST 8

typedef struct {
    u32 size, version;
    u8 *data;
    u32 room, filled, offset;
    void *of_the_program, *of_the_platform, *of_the_input, *of_the_output;
    void *mark_target, *mark_data;
    u32 ticks, unused;
    u32 time_low, time_high;
    u32 flags;
    u32 output_port, input_port;
} OmxHead;

typedef struct OmxComponent OmxComponent;
struct OmxComponent {
    u32 size, version;
    void *its_own, *of_the_program;
    u32 (*get_version)(OmxComponent *self);
    u32 (*command)(OmxComponent *self, u32 command, u32 number, void *data);
    u32 (*get)(OmxComponent *self, u32 index, void *structure);
    u32 (*set)(OmxComponent *self, u32 index, void *structure);
    u32 (*get_config)(OmxComponent *self);
    u32 (*set_config)(OmxComponent *self);
    u32 (*extension)(OmxComponent *self);
    u32 (*state)(OmxComponent *self, u32 *state);
    u32 (*tunnel)(OmxComponent *self);
    u32 (*use_buffer)(OmxComponent *self);
    u32 (*buffer)(OmxComponent *self, OmxHead **head, u32 port, void *of_the_program, u32 bytes);
    u32 (*free_buffer)(OmxComponent *self, u32 port, OmxHead *head);
    u32 (*take_input)(OmxComponent *self, OmxHead *head);
    u32 (*fill_output)(OmxComponent *self, OmxHead *head);
    u32 (*set_answers)(OmxComponent *self);
    u32 (*end)(OmxComponent *self);
    u32 (*other_picture)(OmxComponent *self);
    u32 (*roles)(OmxComponent *self);
};

typedef struct {
    OmxHead head;
    int live;           /* asked for and not given back */
    int with_component; /* handed over: the component's to use */
    int done;           /* an input buffer the component has read: to be handed back on its own thread */
    u32 port;
} OmxBuffer;

typedef struct { u32 mark, bytes, number, time_low, time_high, at; } OmxWaiting;

static struct {
    int there, refuses, refuses_order, stuck;
    const wch *lacks[4];
    i32 lacks_count;
    u32 in_count, out_count, in_bytes, line_more, rows_more, offset, later, slow, error_at, error_code, first_port, fault_at, fault_out;
    u32 slow_read;         /* microseconds for the first reach into each page of a picture handed to the program; nought: not slow */
    u32 back_later, backs, backs_refused; /* every so-manieth buffer for output handed back is not taken; how many were handed back, and refused */
    void *slow_told;       /* the system tells this file of a reach that is not let through */
    volatile u32 slow_pages, slow_writes;
    uptr nothing_there; /* nought: what a fault made on purpose reads through */
    /* as it runs */
    u32 begun;  /* how often the library was told to begin, less how often it was told the end */
    int handle; /* a decoder is out */
    OmxComponent component;
    void *of_the_program;
    u32 (*event)(OmxComponent *component, void *of_the_program, u32 event, u32 first, u32 second, void *more);
    u32 (*emptied)(OmxComponent *component, void *of_the_program, OmxHead *head);
    u32 (*filled)(OmxComponent *component, void *of_the_program, OmxHead *head);
    u32 state, pending;
    u32 width[2], height[2], colour, line, rows;
    u32 whole, order; /* the two settings of the maker's own: nought when the program has made them nought */
    OmxBuffer in[OMX_MOST], out[OMX_MOST];
    u32 in_live, out_live;
    u32 joined;       /* bytes of the picture that is being given in */
    int wants_first, has_sets;
    OmxWaiting waiting[16];
    u32 waiting_put, waiting_got;
    u32 events[16][3], event_put, event_got;
    u32 later_left;
    u32 given, handed_back, out_of_order, bad, laters, opened, said_idle;
    int thread;
} omx = {.in_count = 2, .out_count = 3, .in_bytes = 0x100000, .whole = 1, .order = 1};
static u8 omx_joining[1 << 21];
static u8 *omx_room[2][OMX_MOST];
static u32 omx_room_bytes[2][OMX_MOST];

/* ---- the decoder's memory for its pictures, slow to read ("slow-read") ----
 *
 * In the car the decoder's buffers lie in memory the processor keeps no copy of (every program of the car's that draws has
 * hundreds of megabytes of it, marked so in the unit's own map of memory): each read is a turn on the memory's bus, and a
 * whole picture read out of it takes tens of milliseconds. The program of version 0.8.0 read each picture a byte at a time
 * and handed its buffer back only then; the decoder, which has three, stood still meanwhile, and the stream was lost every
 * few seconds (test T-0018). On a PC all memory is fast, and no run at the desk showed it.
 *
 * So: what the program is handed as a buffer for output is a stretch of addresses with no memory behind it. The made-up
 * decoder writes a picture into memory of its own beside it. The first reach into a page of the stretch is told to this file
 * by the system; this file waits so long, on the thread that reached, puts memory behind that page with the picture's bytes
 * in it, and lets the reach go on. When the buffer has been back with the decoder and goes out with another picture, the
 * memory is taken from behind all of its pages again. A WRITE into a page that has no memory behind it is not let through:
 * a program has nothing to write into a picture of the decoder's, and the reach goes on to the program's own function for
 * faults, as it would in the car.
 *
 * Only this program's own pages are given and taken, with the two functions the program itself has for memory; the
 * function that changes what may be done with a page is not named in any build for a PC (a test holds the builds to that).
 *
 * The wait is counted on the PC's fine clock and spent at work, not asleep: a PC's sleep of a millisecond is fifteen of them
 * whenever the PC chooses, and a copy that takes forty milliseconds here would take half a second there. */
static void *(*pc_tell_of_faults)(u32 first, i32 (*told)(FAULT_INFO *info));
static u8 *omx_behind[OMX_MOST]; /* the made-up decoder's own memory for the picture of each buffer for output */
#define STRETCH_ONLY 0x2000u      /* addresses set aside, no memory behind them */
#define MEMORY_BEHIND 0x1000u
#define MEMORY_TAKEN 0x4000u
#define NOT_TO_BE_REACHED 1u

static void omx_slow_wait(u32 microseconds)
{
    i64 rate = 0, now = 0, until;
    if (!pc_count || !pc_count_rate || !pc_count_rate(&rate) || rate <= 0) {
        real.Sleep((microseconds + 999) / 1000);
        return;
    }
    pc_count(&now);
    until = now + rate * (i64)microseconds / 1000000;
    while (now < until) pc_count(&now);
}

static i32 omx_slow_reach(FAULT_INFO *info)
{
    const FAULT_RECORD *r = info ? info->record : NULL;
    u32 i;
    uptr at;
    if (!r || r->code != 0xC0000005u || r->count < 2 || !omx.slow_read) return 0; /* not this file's: the next one told is the program */
    at = r->information[1];
    for (i = 0; i < OMX_MOST; i++) {
        uptr from = (uptr)omx_room[1][i], page = at & ~(uptr)0xFFF;
        if (!from || !omx_behind[i] || at < from || at >= from + omx_room_bytes[1][i]) continue;
        if (r->information[0]) {
            __sync_fetch_and_add(&omx.slow_writes, 1);
            return 0; /* a write: not let through */
        }
        omx_slow_wait(omx.slow_read);
        if (!real.VirtualAlloc((void *)page, 0x1000, MEMORY_BEHIND, PAGE_READWRITE)) return 0;
        memcpy((void *)page, omx_behind[i] + (page - from), 0x1000);
        __sync_fetch_and_add(&omx.slow_pages, 1);
        return -1; /* the reach goes on where it was */
    }
    return 0;
}

/* A picture goes out in buffer i of a slow decoder: no page of it has memory behind it from here on, and this file is told
 * of a reach before the program is (which asked to be told when it began: the one that asked last is told first). */
static void omx_slow_goes_out(u32 i)
{
    if (!omx.slow_read || !omx_behind[i]) return;
    if (!omx.slow_told && pc_tell_of_faults) omx.slow_told = pc_tell_of_faults(1, omx_slow_reach);
    real.VirtualFree(omx_room[1][i], omx_room_bytes[1][i], MEMORY_TAKEN);
}
static char omx_library; /* its address stands for the library */
static volatile i32 omx_busy;

/* A hand that gives one buffer twice (to be told that it is out of order) has the decoder's own thread wait between its two
 * calls: without this the thread could hand the buffer back in between, and the second call would be in order. */
static volatile int omx_hand_is_at_it;

static void omx_enter(void)
{
    while (__sync_lock_test_and_set(&omx_busy, 1)) real.Sleep(0);
}

static void omx_exit(void)
{
    __sync_lock_release(&omx_busy);
}

static const char *omx_state_name(u32 state)
{
    return state == OMX_LOADED ? "loaded" : state == OMX_IDLE ? "idle" : state == OMX_RUNNING ? "running" : "in no state";
}

static u32 omx_wrong(u32 answer, const char *what)
{
    __sync_fetch_and_add(&omx.out_of_order, 1);
    say("decoder: OUT OF ORDER: %s (the decoder is %s); the answer is %08x", what, omx_state_name(omx.state), answer);
    return answer;
}

/* Under the decoder's lock. */
static void omx_event_in_line(u32 event, u32 first, u32 second)
{
    u32 *e = omx.events[omx.event_put & 15];
    e[0] = event;
    e[1] = first;
    e[2] = second;
    omx.event_put++;
}

static int omx_is(OmxComponent *self, const char *what)
{
    char line[160];
    if (omx.handle && self == &omx.component) return 1;
    fmt(line, (i32)sizeof line, "%s on a decoder that was let go, or that is none of the library's", what);
    omx_wrong(OMX_E_BAD, line);
    return 0;
}

static u32 omx_never(OmxComponent *self)
{
    (void)self;
    return omx_wrong(OMX_E_NOT_THERE, "a function of the component was called that the car's own filter never calls");
}

static void omx_sizes(void)
{
    omx.line = ((omx.width[1] + 31) & ~31u) + omx.line_more;
    omx.rows = ((omx.height[1] + 31) & ~31u) + omx.rows_more;
}

static u32 omx_out_bytes(void)
{
    return omx.line * omx.rows + omx.line * (omx.rows / 2) + omx.offset;
}

/* How many of the buffers for output the program has, and the decoder has not. */
static u32 omx_out_with_the_program(void)
{
    u32 i, n = 0;
    for (i = 0; i < OMX_MOST; i++)
        if (omx.out[i].live && !omx.out[i].with_component) n++;
    return n;
}

/* 1 when the structure's first word is the size the index wants. */
static int omx_size_is(const u32 *w, u32 bytes, const char *what)
{
    char line[160];
    if (w && w[0] == bytes) return 1;
    fmt(line, (i32)sizeof line, "%s whose size word is %u, where %u is wanted", what, w ? w[0] : 0, bytes);
    omx_wrong(OMX_E_BAD, line);
    return 0;
}

static u32 omx_get(OmxComponent *self, u32 index, void *structure)
{
    u32 *w = structure, port;
    if (!omx_is(self, "a structure asked for")) return OMX_E_BAD;
    if (index == 0x01000004u) {
        if (!omx_size_is(w, 16, "the ports asked for with a structure")) return OMX_E_BAD;
        w[1] = self->version;
        w[2] = 2;
        w[3] = omx.first_port;
        return 0;
    }
    if (index == 0x02000001u) {
        if (!omx_size_is(w, 0x60, "a port's definition asked for with a structure")) return OMX_E_BAD;
        port = w[2] - omx.first_port;
        if (port > 1) return omx_wrong(OMX_E_PORT, "a definition asked for of a port the decoder does not have");
        memset(w + 3, 0, 21 * 4);
        w[1] = self->version;
        w[3] = port;                                  /* 0: in. 1: out */
        w[4] = port ? omx.out_count : omx.in_count;   /* how many buffers */
        w[5] = w[4];                                  /* and how many at the least */
        w[6] = port ? omx_out_bytes() : omx.in_bytes; /* how large each */
        w[7] = 1;                                     /* the port is on */
        w[8] = port ? omx.out_live == omx.out_count : omx.in_live == omx.in_count;
        w[9] = 1;                                     /* pictures */
        w[12] = omx.width[port];
        w[13] = omx.height[port];
        w[14] = port ? omx.line : 0;
        w[15] = port ? omx.rows : 0;
        w[19] = port ? 0 : 7;                         /* how the input is packed: the standard's number for this kind of stream */
        w[20] = port ? omx.colour : 0;
        return 0;
    }
    if (index == 0x06000001u) {
        if (!omx_size_is(w, 0x1C, "a port's format asked for with a structure")) return OMX_E_BAD;
        port = w[2] - omx.first_port;
        if (port > 1) return omx_wrong(OMX_E_PORT, "a format asked for of a port the decoder does not have");
        w[1] = self->version;
        w[3] = 0;
        w[4] = port ? 0 : 7;
        w[5] = port ? omx.colour : 0;
        w[6] = 0;
        return 0;
    }
    if (index == 0x7F005000u || index == 0x7F004000u) {
        if (!omx_size_is(w, 16, "a setting of the maker's own asked for with a structure")) return OMX_E_BAD;
        w[1] = self->version;
        w[3] = index == 0x7F005000u ? omx.whole : omx.order;
        return 0;
    }
    say("decoder: asked for a structure it does not have (%08x): the answer is %08x", index, OMX_E_INDEX);
    return OMX_E_INDEX;
}

static u32 omx_set(OmxComponent *self, u32 index, void *structure)
{
    u32 *w = structure, port;
    char line[200];
    if (!omx_is(self, "a structure set")) return OMX_E_BAD;
    if (omx.state != OMX_LOADED || omx.pending) return omx_wrong(OMX_E_NOT_NOW, "a structure set after the decoder was asked to leave its first state");
    if (!w) return omx_wrong(OMX_E_BAD, "a structure set that is nought");
    if (w[1] != self->version) {
        fmt(line, (i32)sizeof line, "a structure (%08x) set with the version word %08x: it has to carry the component's own, %08x, which an asking fills in", index,
            w[1], self->version);
        return omx_wrong(OMX_E_VERSION, line);
    }
    if (index == 0x02000001u) {
        if (!omx_size_is(w, 0x60, "a port's definition set with a structure")) return OMX_E_BAD;
        port = w[2] - omx.first_port;
        if (port > 1) return omx_wrong(OMX_E_PORT, "a definition set of a port the decoder does not have");
        if (!w[12] || !w[13] || w[12] > 1920 || w[13] > 1088) {
            say("decoder: port %u is told %u by %u, which the decoder does not take: the answer is %08x", w[2], w[12], w[13], OMX_E_BAD);
            return OMX_E_BAD;
        }
        omx.width[port] = w[12];
        omx.height[port] = w[13];
        if (port) {
            omx.colour = w[20];
            omx_sizes();
            say("decoder: the output (port %u) is told %u by %u, colours %x: it lays a picture out with %u bytes a line and %u rows, %u bytes a buffer", w[2], w[12],
                w[13], w[20], omx.line, omx.rows, omx_out_bytes());
        } else {
            say("decoder: the input (port %u) is told %u by %u", w[2], w[12], w[13]);
        }
        return 0;
    }
    if (index == 0x06000001u) {
        if (!omx_size_is(w, 0x1C, "a port's format set with a structure")) return OMX_E_BAD;
        port = w[2] - omx.first_port;
        if (port > 1) return omx_wrong(OMX_E_PORT, "a format set of a port the decoder does not have");
        if (port) omx.colour = w[5];
        say("decoder: the format of port %u is set: colours %x", w[2], w[5]);
        return 0;
    }
    if (index == 0x7F005000u) {
        if (!omx_size_is(w, 16, "a setting of the maker's own set with a structure")) return OMX_E_BAD;
        omx.whole = w[3];
        say("decoder: what a buffer of input holds is set to %u (nought: a whole picture)", w[3]);
        return 0;
    }
    if (index == 0x7F004000u) {
        if (!omx_size_is(w, 16, "a setting of the maker's own set with a structure")) return OMX_E_BAD;
        if (omx.refuses_order) {
            say("decoder: the order of the pictures out is not taken (the description says so): the answer is %08x; each picture is held back for the next", OMX_E_INDEX);
            return OMX_E_INDEX;
        }
        omx.order = w[3];
        say("decoder: the order of the pictures out is set to %u (nought: as they are decoded)", w[3]);
        return 0;
    }
    say("decoder: a structure is set that it does not have (%08x): the answer is %08x", index, OMX_E_INDEX);
    return OMX_E_INDEX;
}

static u32 omx_state(OmxComponent *self, u32 *state)
{
    if (!omx_is(self, "the state asked for")) return OMX_E_BAD;
    if (!state) return omx_wrong(OMX_E_BAD, "the state asked for with no place for it");
    *state = omx.state;
    return 0;
}

static u32 omx_command(OmxComponent *self, u32 command, u32 number, void *data)
{
    u32 answer = 0;
    (void)data;
    if (!omx_is(self, "a command")) return OMX_E_BAD;
    if (command) return omx_wrong(OMX_E_NOT_THERE, "a command that is not \"change your state\"");
    omx_enter();
    if (number == OMX_IDLE && omx.state == OMX_LOADED) {
        if (!omx.pending) {
            omx.pending = OMX_IDLE;
            say("decoder: asked to become idle: it is idle when it has all its buffers (%u in, %u out)", omx.in_count, omx.out_count);
            if (omx.width[0] != omx.width[1] || omx.height[0] != omx.height[1])
                say("decoder: THE TWO PORTS WERE TOLD DIFFERENT SIZES: %u by %u in, %u by %u out", omx.width[0], omx.height[0], omx.width[1], omx.height[1]);
            if (omx.colour != OMX_TWO_PLANES)
                say("decoder: THE OUTPUT'S COLOURS WERE NOT SET TO TWO PLANES (they are %x): what comes back is not what the program reads", omx.colour);
            if (omx.whole) say("decoder: what a buffer of input holds was not set to \"a whole picture\"");
        }
    } else if (number == OMX_IDLE && omx.state == OMX_RUNNING) {
        omx.pending = OMX_IDLE; /* the component's own thread hands every buffer back, and then it is idle */
        say("decoder: asked to become idle while it runs: every buffer it has goes back first");
    } else if (number == OMX_RUNNING && omx.state == OMX_IDLE && !omx.pending) {
        omx.state = OMX_RUNNING;
        omx.wants_first = 1;
        omx.has_sets = 0;
        omx.joined = 0;
        omx.later_left = omx.later;
        omx.waiting_put = omx.waiting_got = 0;
        omx_event_in_line(0, 0, OMX_RUNNING);
        say("decoder: runs");
    } else if (number == OMX_LOADED && omx.state == OMX_IDLE) {
        omx.pending = OMX_LOADED;
        if (!omx.in_live && !omx.out_live) {
            omx.state = OMX_LOADED;
            omx.pending = 0;
            omx_event_in_line(0, 0, OMX_LOADED);
        }
    } else if (number == OMX_LOADED && omx.state == OMX_LOADED) {
        omx.pending = 0; /* asked back before it had its buffers: what it has is given back by the program */
    } else if (number == omx.state) {
        say("decoder: asked to become %s, which it is: the answer is %08x", omx_state_name(number), OMX_E_SAME);
        answer = OMX_E_SAME;
    } else {
        char line[120];
        omx_exit();
        fmt(line, (i32)sizeof line, "asked to become %s, which is not the next state", omx_state_name(number));
        return omx_wrong(OMX_E_STEP, line);
    }
    omx_exit();
    return answer;
}

static u32 omx_buffer(OmxComponent *self, OmxHead **head, u32 port, void *of_the_program, u32 bytes)
{
    OmxBuffer *b = NULL;
    u32 which = port - omx.first_port, need, i, most, wanted;
    if (!omx_is(self, "a buffer asked for")) return OMX_E_BAD;
    if (!head || which > 1) return omx_wrong(OMX_E_PORT, "a buffer asked for with no place for it, or for a port the decoder does not have");
    if (omx.state != OMX_LOADED || omx.pending != OMX_IDLE) return omx_wrong(OMX_E_NOT_NOW, "a buffer asked for when the decoder had not just been asked to become idle");
    most = which ? omx.out_count : omx.in_count;
    need = which ? omx_out_bytes() : omx.in_bytes;
    if ((which ? omx.out_live : omx.in_live) >= most) return omx_wrong(OMX_E_NO_ROOM, "more buffers asked for than the port says it has");
    if (bytes < need) return omx_wrong(OMX_E_BAD, "a buffer asked for that is smaller than the port says a buffer is");
    omx_enter();
    for (i = 0; i < OMX_MOST && !b; i++)
        if (!(which ? omx.out : omx.in)[i].live) b = &(which ? omx.out : omx.in)[i];
    i--;
    wanted = bytes + 64;
    if (which && omx.slow_read) wanted = (wanted + 0xFFFu) & ~0xFFFu; /* whole pages, which can be kept from being reached */
    if (b && omx_room_bytes[which][i] < wanted) {
        if (which && omx.slow_read) {
            omx_room[which][i] = real.VirtualAlloc(NULL, wanted, STRETCH_ONLY, NOT_TO_BE_REACHED);
            omx_behind[i] = mem_get(wanted);
            if (!omx_behind[i]) omx_room[which][i] = NULL;
        } else {
            omx_room[which][i] = mem_get(wanted);
        }
        omx_room_bytes[which][i] = omx_room[which][i] ? wanted : 0;
    }
    if (!b || !omx_room[which][i]) {
        omx_exit();
        return omx_wrong(OMX_E_NO_ROOM, "the made-up decoder has no room for another buffer");
    }
    memset(b, 0, sizeof *b);
    b->live = 1;
    b->port = port;
    b->head.size = (u32)sizeof b->head;
    b->head.version = self->version;
    b->head.data = omx_room[which][i];
    b->head.room = bytes;
    b->head.of_the_program = of_the_program;
    b->head.input_port = which ? 0 : port;
    b->head.output_port = which ? port : 0;
    if (which) omx.out_live++;
    else omx.in_live++;
    *head = &b->head;
    if (omx.in_live == omx.in_count && omx.out_live == omx.out_count) {
        omx.state = OMX_IDLE;
        omx.pending = 0;
        omx_event_in_line(0, 0, OMX_IDLE);
        say("decoder: has its buffers, %u of %u bytes in and %u of %u bytes out: idle", omx.in_count, omx.in_bytes, omx.out_count, omx_out_bytes());
    }
    omx_exit();
    return 0;
}

static OmxBuffer *omx_buffer_of(OmxHead *head, int output)
{
    u32 i;
    for (i = 0; i < OMX_MOST; i++) {
        OmxBuffer *b = output ? &omx.out[i] : &omx.in[i];
        if (b->live && &b->head == head) return b;
    }
    return NULL;
}

static u32 omx_free_buffer(OmxComponent *self, u32 port, OmxHead *head)
{
    u32 which = port - omx.first_port;
    OmxBuffer *b;
    if (!omx_is(self, "a buffer given back")) return OMX_E_BAD;
    b = which <= 1 ? omx_buffer_of(head, (int)which) : NULL;
    if (!b) return omx_wrong(OMX_E_BAD, "a buffer given back that is none of the decoder's, or not of that port");
    if (omx.state == OMX_RUNNING || (omx.state == OMX_IDLE && omx.pending != OMX_LOADED))
        return omx_wrong(OMX_E_NOT_NOW, "a buffer given back while the decoder runs, or is idle and was not asked to go back to its first state");
    omx_enter();
    b->live = 0;
    if (which) omx.out_live--;
    else omx.in_live--;
    if (omx.state == OMX_IDLE && omx.pending == OMX_LOADED && !omx.in_live && !omx.out_live) {
        omx.state = OMX_LOADED;
        omx.pending = 0;
        omx_event_in_line(0, 0, OMX_LOADED);
        say("decoder: every buffer is given back: loaded");
    }
    omx_exit();
    return 0;
}

/* Under the decoder's lock: the picture that was being given in is whole. */
static void omx_picture_whole(u32 time_low, u32 time_high)
{
    const u8 *d = omx_joining;
    char list[80];
    u32 n = omx.joined, i, units = 0, kinds = 0, number = ++omx.given, mark = mark_of(d, n);
    i32 l = 0;
    int starts = n >= 5 && !d[0] && !d[1] && !d[2] && d[3] == 1, key;
    OmxWaiting *w;
    omx.joined = 0;
    list[0] = 0;
    for (i = 0; i + 3 < n; i++) {
        u32 skip = !d[i] && !d[i + 1] && d[i + 2] == 1 ? 3 : !d[i] && !d[i + 1] && !d[i + 2] && d[i + 3] == 1 ? 4 : 0;
        if (!skip || i + skip >= n) continue;
        units++;
        kinds |= 1u << (d[i + skip] & 0x1F);
        if (l < 70) l += fmt(list + l, (i32)sizeof list - l, "%s%u", l ? " " : "", (u32)(d[i + skip] & 0x1F));
        i += skip;
    }
    if (omx.fault_at && omx.fault_at == number) {
        say("decoder: while picture %u is taken, something inside the library faults, as the description has it", number);
        omx.given += *(volatile u32 *)(uptr)omx.nothing_there; /* memory that is not there: the word is nought */
    }
    if (omx.error_at && omx.error_at == number) {
        omx_event_in_line(1, omx.error_code, 0);
        say("decoder: at picture %u it says an error, as the description has it: %08x", number, omx.error_code);
    }
    if (!starts) {
        omx.bad++;
        omx_event_in_line(1, OMX_E_CORRUPT, 0);
        say("decoder: PICTURE %u DOES NOT BEGIN WITH A START CODE (%u bytes, the first %02x %02x %02x %02x): nothing of it is decoded, and an error is said", number, n,
            n > 0 ? d[0] : 0, n > 1 ? d[1] : 0, n > 2 ? d[2] : 0, n > 3 ? d[3] : 0);
        return;
    }
    if (kinds >> 7 & 1) omx.has_sets = 1;
    key = (kinds >> 5 & 1) && omx.has_sets;
    if (omx.wants_first && !key) {
        omx.bad++;
        omx_event_in_line(1, OMX_E_CORRUPT, 0);
        say("decoder: PICTURE %u IS NOT ONE THAT NEEDS NOTHING BEFORE IT (its units: %s), and nothing came before it: nothing of it is decoded, and an error is said",
            number, list);
        return;
    }
    omx.wants_first = 0;
    w = &omx.waiting[omx.waiting_put & 15];
    w->mark = mark;
    w->bytes = n;
    w->number = number;
    w->time_low = time_low;
    w->time_high = time_high;
    w->at = real.GetTickCount();
    omx.waiting_put++;
    say("decoder: picture %u is given in whole: %u bytes, its %u units (%s) each behind a start code; its mark is %08x", number, n, units, list, mark);
}

static u32 omx_take_input(OmxComponent *self, OmxHead *head)
{
    OmxBuffer *b;
    if (!omx_is(self, "a buffer of input handed over")) return OMX_E_BAD;
    b = omx_buffer_of(head, 0);
    if (!b) return omx_wrong(OMX_E_BAD, "a buffer of input handed over that is none of the decoder's buffers for input");
    if (b->with_component) return omx_wrong(OMX_E_NOT_NOW, "a buffer of input handed over that the decoder has already");
    if (omx.state != OMX_RUNNING) return omx_wrong(OMX_E_NOT_NOW, "a buffer of input handed over while the decoder does not run");
    if (head->filled > head->room || head->offset > head->room - head->filled)
        return omx_wrong(OMX_E_BAD, "a buffer of input handed over that says it holds more than it has room for");
    omx_enter();
    if (omx.later_left || omx.waiting_put - omx.waiting_got >= 12) {
        if (omx.later_left) omx.later_left--;
        if (omx.laters++ < 3) say("decoder: answers \"try later\" to a buffer of input");
        omx_exit();
        return OMX_E_LATER;
    }
    omx.later_left = omx.later;
    if (omx.joined + head->filled > sizeof omx_joining) {
        omx.joined = 0;
        omx_exit();
        return omx_wrong(OMX_E_NO_ROOM, "a picture given in that is larger than the made-up decoder has room for");
    }
    memcpy(omx_joining + omx.joined, head->data + head->offset, head->filled);
    omx.joined += head->filled;
    b->with_component = 1;
    b->done = 1;
    if (head->flags & OMX_END_OF_PICTURE) omx_picture_whole(head->time_low, head->time_high);
    else if (!head->filled) say("decoder: a buffer of input with nothing in it and no mark of an end");
    omx_exit();
    return 0;
}

static u32 omx_fill_output(OmxComponent *self, OmxHead *head)
{
    OmxBuffer *b;
    if (!omx_is(self, "a buffer for output handed over")) return OMX_E_BAD;
    b = omx_buffer_of(head, 1);
    if (!b) return omx_wrong(OMX_E_BAD, "a buffer for output handed over that is none of the decoder's buffers for output");
    if (b->with_component) return omx_wrong(OMX_E_NOT_NOW, "a buffer for output handed over that the decoder has already");
    if (omx.state == OMX_LOADED) return omx_wrong(OMX_E_NOT_NOW, "a buffer for output handed over while the decoder is in its first state");
    omx_enter();
    if (omx.back_later && omx.handed_back && omx.state == OMX_RUNNING && ++omx.backs % omx.back_later == 0) {
        if (!omx.backs_refused++) say("decoder: answers \"try later\" to a buffer for output handed back, and does not take it");
        omx_exit();
        return OMX_E_LATER;
    }
    if (omx.state == OMX_IDLE && !omx.said_idle++) say("decoder: a buffer for output is handed over while the decoder is idle: it is kept, and nothing is put into it");
    b->with_component = 1;
    omx_exit();
    return 0;
}

/* Under the decoder's lock: the two planes of a picture, written into a buffer for output. */
static void omx_planes(OmxBuffer *b, const OmxWaiting *w)
{
    OmxHead *h = &b->head;
    u32 slot = (u32)(b - omx.out);
    u8 *base = omx.slow_read && slot < OMX_MOST && omx_behind[slot] ? omx_behind[slot] : h->data; /* a slow buffer has no memory behind it: the picture is written beside it */
    u8 *to = base + omx.offset;
    u32 x, y, wide = omx.width[1], high = omx.height[1], bytes = omx.line * omx.rows + omx.line * (omx.rows / 2);
    memset(base, 0xEE, bytes + omx.offset); /* what lies beside the picture is nothing a program may show */
    if (omx.colour == OMX_TWO_PLANES) {
        for (y = 0; y < high; y++)
            for (x = 0; x < wide; x++) to[y * omx.line + x] = light_of(w->mark, x, y);
        to += omx.line * omx.rows;
        for (y = 0; y < high / 2; y++)
            for (x = 0; x < wide / 2; x++) {
                to[y * omx.line + 2 * x] = pair_of(w->mark, x, y, 0);
                to[y * omx.line + 2 * x + 1] = pair_of(w->mark, x, y, 1);
            }
    }
    h->offset = omx.offset;
    h->filled = bytes;
    h->flags = OMX_END_OF_PICTURE;
    h->time_low = w->time_low;
    h->time_high = w->time_high;
}

/* The component's own thread: everything it says to the program, it says from here. */
static u32 omx_thread(void *unused)
{
    (void)unused;
    for (;;) {
        OmxHead *emptied[OMX_MOST], *filled[OMX_MOST + 1];
        u32 event[3] = {0, 0, 0}, empties = 0, fills = 0, i;
        int say_event = 0;
        omx_enter();
        if (omx.handle) {
            if (omx.event_got != omx.event_put) {
                memcpy(event, omx.events[omx.event_got++ & 15], sizeof event);
                say_event = 1;
            }
            for (i = 0; i < OMX_MOST && !omx.stuck && !omx_hand_is_at_it; i++)
                if (omx.in[i].live && omx.in[i].done) {
                    omx.in[i].done = omx.in[i].with_component = 0;
                    emptied[empties++] = &omx.in[i].head;
                }
            if (omx.state == OMX_RUNNING && omx.pending == OMX_IDLE) {
                /* Every buffer goes back, the ones for output with nothing in them; then it is idle. */
                for (i = 0; i < OMX_MOST; i++) {
                    if (omx.in[i].live && omx.in[i].with_component) {
                        omx.in[i].done = omx.in[i].with_component = 0;
                        emptied[empties++] = &omx.in[i].head;
                    }
                    if (omx.out[i].live && omx.out[i].with_component) {
                        omx.out[i].with_component = 0;
                        omx.out[i].head.filled = omx.out[i].head.offset = omx.out[i].head.flags = 0;
                        filled[fills++] = &omx.out[i].head;
                    }
                }
                omx.state = OMX_IDLE;
                omx.pending = 0;
                omx.waiting_got = omx.waiting_put;
                omx_event_in_line(0, 0, OMX_IDLE);
                say("decoder: has handed every buffer back (%u for input, %u for output): idle", empties, fills);
            } else if (omx.state == OMX_RUNNING && omx.waiting_got != omx.waiting_put && !omx.stuck) {
                const OmxWaiting *w = &omx.waiting[omx.waiting_got & 15];
                /* With the order of the pictures left as the decoder has it, each is held back until the next one has come. */
                int due = (!omx.order || omx.waiting_put - omx.waiting_got > 1) && real.GetTickCount() - w->at >= omx.slow;
                if (due && omx.fault_out && omx.fault_out == w->number) {
                    say("decoder: as picture %u is about to be handed back, something inside the library faults on the decoder's own thread, as the "
                        "description has it", w->number);
                    omx.handed_back += *(volatile u32 *)(uptr)omx.nothing_there; /* memory that is not there */
                }
                for (i = 0; due && i < OMX_MOST; i++)
                    if (omx.out[i].live && omx.out[i].with_component) {
                        omx_planes(&omx.out[i], w);
                        omx_slow_goes_out(i);
                        omx.out[i].with_component = 0;
                        filled[fills++] = &omx.out[i].head;
                        omx.handed_back++;
                        say("decoder: picture %u (mark %08x) is handed back: %u bytes from %u of a buffer, %u bytes a line, %u rows; with the two words it "
                            "was given with, %08x and %08x",
                            w->number, w->mark, omx.out[i].head.filled, omx.out[i].head.offset, omx.line, omx.rows, w->time_low, w->time_high);
                        omx.waiting_got++;
                        break;
                    }
            }
        }
        omx_exit();
        if (say_event && omx.event) omx.event(&omx.component, omx.of_the_program, event[0], event[1], event[2], NULL);
        for (i = 0; i < empties; i++)
            if (omx.emptied) omx.emptied(&omx.component, omx.of_the_program, emptied[i]);
        for (i = 0; i < fills; i++)
            if (omx.filled) omx.filled(&omx.component, omx.of_the_program, filled[i]);
        real.Sleep(1);
    }
}

static u32 omx_log_mode(u32 mode)
{
    say("decoder: the library's own log is set to %u", mode);
    return 0;
}

static u32 omx_begin(void)
{
    if (!omx.begun++) say("decoder: the library is told to begin");
    return 0;
}

static u32 omx_end(void)
{
    if (!omx.begun) return omx_wrong(OMX_E_UNDEFINED, "the library told the end though it was never told to begin");
    if (omx.handle) omx_wrong(OMX_E_UNDEFINED, "the library told the end while a decoder is out");
    if (!--omx.begun) say("decoder: the library is told the end");
    return 0;
}

static u32 omx_handle(OmxComponent **out, const char *name, void *of_the_program, void **answers)
{
    static const char wanted[] = "OMX.RENESAS.VIDEO.DECODER.H264";
    OmxComponent *c = &omx.component;
    if (!out || !name || !answers) return omx_wrong(OMX_E_BAD, "a decoder asked for with no place for it, no name, or no answers");
    *out = NULL;
    if (!omx.begun) return omx_wrong(OMX_E_UNDEFINED, "a decoder asked for before the library was told to begin");
    if (str_len(name) != (i32)sizeof wanted - 1 || memcmp(name, wanted, sizeof wanted - 1) != 0) {
        say("decoder: a component is asked for by a name the unit does not have (%s): the answer is %08x", name, OMX_E_NOT_FOUND);
        return OMX_E_NOT_FOUND;
    }
    if (omx.handle) return omx_wrong(OMX_E_NO_ROOM, "a second decoder asked for while the first is out");
    if (omx.refuses) {
        say("decoder: the unit gives the program no decoder (the description says so): the answer is %08x", OMX_E_NO_ROOM);
        return OMX_E_NO_ROOM;
    }
    omx_enter();
    memset(c, 0, sizeof *c);
    c->size = (u32)sizeof *c;
    c->version = 0x00020101u; /* the component's own: a program cannot know it but by asking */
    c->of_the_program = of_the_program;
    c->get_version = c->get_config = c->set_config = c->extension = c->tunnel = c->use_buffer = c->set_answers = c->end = c->other_picture = c->roles = omx_never;
    c->command = omx_command;
    c->get = omx_get;
    c->set = omx_set;
    c->state = omx_state;
    c->buffer = omx_buffer;
    c->free_buffer = omx_free_buffer;
    c->take_input = omx_take_input;
    c->fill_output = omx_fill_output;
    omx.of_the_program = of_the_program;
    omx.event = (u32 (*)(OmxComponent *, void *, u32, u32, u32, void *))(uptr)answers[0];
    omx.emptied = (u32 (*)(OmxComponent *, void *, OmxHead *))(uptr)answers[1];
    omx.filled = (u32 (*)(OmxComponent *, void *, OmxHead *))(uptr)answers[2];
    omx.state = OMX_LOADED;
    omx.pending = 0;
    omx.width[0] = omx.width[1] = 640;
    omx.height[0] = omx.height[1] = 480;
    omx.colour = 0x7F000100u; /* the maker's own way, until the program asks for two planes */
    omx.whole = omx.order = 1;
    omx_sizes();
    memset(omx.in, 0, sizeof omx.in);
    memset(omx.out, 0, sizeof omx.out);
    omx.in_live = omx.out_live = 0;
    omx.event_put = omx.event_got = 0;
    omx.said_idle = 0;
    omx.handle = 1;
    omx.opened++;
    omx_exit();
    if (!omx.thread) {
        omx.thread = 1;
        car_thread(omx_thread, NULL, URGENCY_USUAL);
    }
    *out = c;
    say("decoder: a decoder is given to the program; it is loaded, and answers on a thread of its own");
    return 0;
}

static u32 omx_let_go(OmxComponent *component)
{
    if (!omx_is(component, "a decoder let go")) return OMX_E_BAD;
    if (omx.state != OMX_LOADED || omx.in_live || omx.out_live) omx_wrong(0, "the decoder is let go while it is not loaded, or still has buffers out");
    omx_enter();
    omx.handle = 0;
    omx.state = 0;
    omx_exit();
    say("decoder: the decoder is let go: %u pictures were given in whole, %u handed back", omx.given, omx.handed_back);
    return 0;
}

static const struct {
    const char *name;
    void *function;
} omx_names[] = {
    {"OMX_Init", (void *)(uptr)omx_begin},           {"OMX_Deinit", (void *)(uptr)omx_end},           {"OMX_GetHandle", (void *)(uptr)omx_handle},
    {"OMX_FreeHandle", (void *)(uptr)omx_let_go},    {"OMXR_SetLogMode", (void *)(uptr)omx_log_mode},
};

/* ---- the graphics library (libGLESv2.dll), made up (src/picture.c), and the frame Qt draws ----
 *
 * The 32 functions the program may call, by name, and no other: asking the library for any other name is a
 * VIOLATION (decision D-098 lets the program draw one rectangle with these and nothing else).
 *
 * The library may be called only while a frame is open: from the moment the made-up Qt has drawn its own and calls
 * the program, until the program comes back, and on the thread that runs Qt's event loop. Any call outside that is
 * a VIOLATION, and does nothing.
 *
 * When the frame opens, the library stands as Qt left it: a recognisable mix of settings (below). When the program
 * comes back, every one of them is held against that; one that is not as Qt left it is a VIOLATION. So is a
 * change to a thing that is Qt's own while it is in use (one of its pictures, its program).
 *
 * What the program draws is said: where on the surface, counted from its top left, how large, and which picture:
 * the mark read back from the brightness it was given, and whether the whole of the brightness and of the colours
 * is that picture's (see mark_of above). Whatever would make the car's library draw something else than the
 * picture is said in capitals behind it. */
enum {
    GLN_TRIANGLE_STRIP = 5, GLN_CULL = 0x0B44, GLN_DEPTH = 0x0B71, GLN_STENCIL = 0x0B90, GLN_WHERE = 0x0BA2, GLN_BLEND = 0x0BE2, GLN_SCISSOR = 0x0C11,
    GLN_ROWS = 0x0CF5, GLN_PICTURE = 0x0DE1, GLN_BYTE = 0x1400, GLN_UNSIGNED_BYTE = 0x1401, GLN_LIGHT = 0x1909, GLN_PAIR = 0x190A, GLN_NEAREST = 0x2600,
    GLN_LINEAR = 0x2601, GLN_LARGER = 0x2800, GLN_SMALLER = 0x2801, GLN_WRAP_S = 0x2802, GLN_WRAP_T = 0x2803, GLN_HELD = 0x8069, GLN_CLAMP = 0x812F,
    GLN_UNIT0 = 0x84C0, GLN_UNIT = 0x84E0, GLN_CORNERS_ON = 0x8622, GLN_BUFFER = 0x8892, GLN_BUFFER_HELD = 0x8894, GLN_COLOUR_PART = 0x8B30,
    GLN_CORNER_PART = 0x8B31, GLN_COMPILED = 0x8B81, GLN_LINKED = 0x8B82, GLN_PROGRAM = 0x8B8D,
    GLN_BAD_NAME = 0x0500, GLN_BAD_NUMBER = 0x0501, GLN_BAD_NOW = 0x0502
};
#define GL_QTS_PROGRAM 77u
#define GL_QTS_BUFFER 5u
#define GL_QTS_PICTURE 31u /* and the two after it */
#define GL_OWN_PART 1001u
#define GL_OWN_PROGRAM 2001u
#define GL_OWN_PICTURE 3001u
static const u32 gl_tests[5] = {GLN_BLEND, GLN_DEPTH, GLN_SCISSOR, GLN_CULL, GLN_STENCIL};
static const char *const gl_test_names[5] = {"the mixing of colours", "the test of depth", "the cutting to a rectangle", "the leaving out of faces", "the stencil test"};

typedef struct {
    i32 where[4];
    u32 program, buffer, unit, held[8], rows;
    u8 corners_on[8], on[5];
} GlState;

typedef struct {
    u32 id, wide, high, kind, mark;
    int given, whole, smaller_set, clamped;
} GlPicture;

static struct {
    int there, no_pictures, refuses_link, corners_on;
    const wch *lacks[4];
    i32 lacks_count;
    const wch *refuses_part;
    u32 fault_at;       /* at this rectangle something inside the library faults */
    uptr nothing_there; /* nought: what that fault reads through */
    u32 surface_w, surface_h, errors_before;
    GlState now, qts;
    u32 error;
    struct { u32 kind, bytes; int compiled; } part[4];
    u32 parts;
    struct { int made, linked, named; u32 part[2], attached; i32 unit_of[2]; } own; /* the program's own small program */
    GlPicture picture[2];
    u32 pictures;
    struct { u32 size, type, stride, buffer; const i8 *at; int set; } corner;
    volatile int open;
    u32 thread;
    u32 frames, draws_in_frame, frames_drawn_into, calls, outside, not_put_back, draws, right_draws, last_mark, pictures_shown, said;
} gl = {.surface_w = 768, .surface_h = 848};
static char gl_library; /* its address stands for the library */

/* Every function of the library begins here. 1 when it may go on. */
static int gl_in(const char *name)
{
    gl.calls++;
    if (gl.open && current_thread && current_thread() == gl.thread) return 1;
    gl.outside++;
    __sync_fetch_and_add(&violations, 1);
    say("VIOLATION: the graphics library was called outside the moment Qt hands the program (%s): it is called only between Qt's own drawing of a frame and its "
        "showing, on the thread of Qt's event loop",
        name);
    return 0;
}

static void gl_err(u32 error, const char *name)
{
    if (!gl.error) gl.error = error;
    say("graphics: %s is called in a way the library does not take: it notes the error %x", name, error);
}

static void gl_qts(const char *what, u32 id)
{
    __sync_fetch_and_add(&violations, 1);
    say("VIOLATION: the program changed %s of Qt's own (%u) while it had the graphics library", what, id);
}

static GlPicture *gl_picture_held(void)
{
    u32 id = gl.now.held[gl.now.unit - GLN_UNIT0], i;
    for (i = 0; i < 2; i++)
        if (gl.picture[i].id && gl.picture[i].id == id) return &gl.picture[i];
    return NULL;
}

static u32 gl_error(void)
{
    u32 error;
    if (!gl_in("glGetError")) return 0;
    if (gl.errors_before) {
        gl.errors_before--;
        return GLN_BAD_NOW; /* an error someone else left: not the program's */
    }
    error = gl.error;
    gl.error = 0;
    return error;
}

static u32 gl_numbers(uptr name, uptr out)
{
    i32 *to = (i32 *)out;
    if (!gl_in("glGetIntegerv") || !to) return 0;
    if (name == GLN_WHERE) memcpy(to, gl.now.where, sizeof gl.now.where);
    else if (name == GLN_PROGRAM) *to = (i32)gl.now.program;
    else if (name == GLN_BUFFER_HELD) *to = (i32)gl.now.buffer;
    else if (name == GLN_UNIT) *to = (i32)gl.now.unit;
    else if (name == GLN_HELD) *to = (i32)gl.now.held[gl.now.unit - GLN_UNIT0];
    else if (name == GLN_ROWS) *to = (i32)gl.now.rows;
    else gl_err(GLN_BAD_NAME, "glGetIntegerv");
    return 0;
}

static i32 gl_test_of(uptr name)
{
    i32 i;
    for (i = 0; i < 5; i++)
        if (gl_tests[i] == name) return i;
    return -1;
}

static u32 gl_is_on(uptr name)
{
    i32 i = gl_test_of(name);
    if (!gl_in("glIsEnabled")) return 0;
    if (i < 0) gl_err(GLN_BAD_NAME, "glIsEnabled");
    return i >= 0 ? gl.now.on[i] : 0;
}

static u32 gl_on(uptr name)
{
    i32 i = gl_test_of(name);
    if (!gl_in("glEnable")) return 0;
    if (i < 0) gl_err(GLN_BAD_NAME, "glEnable");
    else gl.now.on[i] = 1;
    return 0;
}

static u32 gl_off(uptr name)
{
    i32 i = gl_test_of(name);
    if (!gl_in("glDisable")) return 0;
    if (i < 0) gl_err(GLN_BAD_NAME, "glDisable");
    else gl.now.on[i] = 0;
    return 0;
}

static u32 gl_where(uptr x, uptr y, uptr w, uptr h)
{
    if (!gl_in("glViewport")) return 0;
    gl.now.where[0] = (i32)x;
    gl.now.where[1] = (i32)y;
    gl.now.where[2] = (i32)w;
    gl.now.where[3] = (i32)h;
    return 0;
}

static u32 gl_unit(uptr unit)
{
    if (!gl_in("glActiveTexture")) return 0;
    if (unit < GLN_UNIT0 || unit >= GLN_UNIT0 + 8) gl_err(GLN_BAD_NAME, "glActiveTexture");
    else gl.now.unit = (u32)unit;
    return 0;
}

static u32 gl_hold(uptr kind, uptr id)
{
    if (!gl_in("glBindTexture")) return 0;
    if (kind != GLN_PICTURE) gl_err(GLN_BAD_NAME, "glBindTexture");
    else gl.now.held[gl.now.unit - GLN_UNIT0] = (u32)id;
    return 0;
}

static u32 gl_pictures(uptr count, uptr out)
{
    u32 *to = (u32 *)out, i;
    if (!gl_in("glGenTextures") || !to) return 0;
    for (i = 0; i < count; i++) {
        to[i] = 0;
        if (gl.no_pictures || gl.pictures >= 2) continue; /* the description says the library gives none */
        gl.picture[gl.pictures].id = GL_OWN_PICTURE + gl.pictures;
        to[i] = gl.picture[gl.pictures++].id;
    }
    return 0;
}

/* What a picture was given: for the brightness, the mark read back from its first four bytes and whether all of it is that
 * picture's; for the colours, whether all of it belongs to the brightness given before it. Rows are counted as the library
 * counts them: each begins at a multiple of the setting for rows. */
static void gl_given(GlPicture *p, const u8 *bytes)
{
    u32 a = gl.now.rows ? gl.now.rows : 1, per = p->kind == GLN_PAIR ? 2 : 1, row = (p->wide * per + a - 1) / a * a, x, y, mark;
    p->given = 1;
    p->whole = 1;
    if (!bytes) {
        p->whole = 0;
        return;
    }
    if (p->kind == GLN_LIGHT) {
        mark = p->wide >= 4 ? (u32)bytes[0] | (u32)(u8)(bytes[1] - 7) << 8 | (u32)(u8)(bytes[2] - 14) << 16 | (u32)(u8)(bytes[3] - 21) << 24 : 0;
        p->mark = mark;
        for (y = 0; y < p->high && p->whole; y++)
            for (x = 0; x < p->wide; x++)
                if (bytes[y * row + x] != light_of(mark, x, y)) {
                    p->whole = 0;
                    break;
                }
    } else {
        mark = gl.picture[0].mark;
        p->mark = mark;
        for (y = 0; y < p->high && p->whole; y++)
            for (x = 0; x < p->wide; x++)
                if (bytes[y * row + 2 * x] != pair_of(mark, x, y, 0) || bytes[y * row + 2 * x + 1] != pair_of(mark, x, y, 1)) {
                    p->whole = 0;
                    break;
                }
    }
}

static u32 gl_whole(uptr kind, uptr level, uptr inner, uptr w, uptr h, uptr border, uptr form, uptr type, uptr bytes)
{
    GlPicture *p;
    if (!gl_in("glTexImage2D")) return 0;
    p = gl_picture_held();
    if (!p) {
        gl_qts("a picture", gl.now.held[gl.now.unit - GLN_UNIT0]);
        return 0;
    }
    if (kind != GLN_PICTURE || level || border || inner != form || (form != GLN_LIGHT && form != GLN_PAIR) || type != GLN_UNSIGNED_BYTE || !w || !h || w > 2048 ||
        h > 2048) {
        gl_err(GLN_BAD_NUMBER, "glTexImage2D");
        return 0;
    }
    p->wide = (u32)w;
    p->high = (u32)h;
    p->kind = (u32)form;
    gl_given(p, (const u8 *)bytes);
    return 0;
}

static u32 gl_part(uptr kind, uptr level, uptr x, uptr y, uptr w, uptr h, uptr form, uptr type, uptr bytes)
{
    GlPicture *p;
    if (!gl_in("glTexSubImage2D")) return 0;
    p = gl_picture_held();
    if (!p) {
        gl_qts("a picture", gl.now.held[gl.now.unit - GLN_UNIT0]);
        return 0;
    }
    if (kind != GLN_PICTURE || level || form != p->kind || type != GLN_UNSIGNED_BYTE || !p->given || x + w > p->wide || y + h > p->high) {
        gl_err(GLN_BAD_NOW, "glTexSubImage2D");
        return 0;
    }
    if (x || y || w != p->wide || h != p->high) {
        p->whole = 0; /* a part of it only: this file does not follow what the rest still is */
        return 0;
    }
    gl_given(p, (const u8 *)bytes);
    return 0;
}

static u32 gl_how(uptr kind, uptr name, uptr value)
{
    GlPicture *p;
    if (!gl_in("glTexParameteri")) return 0;
    p = gl_picture_held();
    if (!p) {
        gl_qts("how a picture is drawn from, of a picture", gl.now.held[gl.now.unit - GLN_UNIT0]);
        return 0;
    }
    if (kind != GLN_PICTURE) gl_err(GLN_BAD_NAME, "glTexParameteri");
    else if (name == GLN_SMALLER) p->smaller_set = value == GLN_LINEAR || value == GLN_NEAREST;
    else if (name == GLN_WRAP_S) p->clamped = (p->clamped & ~1) | (value == GLN_CLAMP ? 1 : 0);
    else if (name == GLN_WRAP_T) p->clamped = (p->clamped & ~2) | (value == GLN_CLAMP ? 2 : 0);
    else if (name != GLN_LARGER) gl_err(GLN_BAD_NAME, "glTexParameteri");
    return 0;
}

static u32 gl_rows(uptr name, uptr value)
{
    if (!gl_in("glPixelStorei")) return 0;
    if (name != GLN_ROWS || (value != 1 && value != 2 && value != 4 && value != 8)) gl_err(GLN_BAD_NUMBER, "glPixelStorei");
    else gl.now.rows = (u32)value;
    return 0;
}

static u32 gl_new_part(uptr kind)
{
    if (!gl_in("glCreateShader")) return 0;
    if ((kind != GLN_CORNER_PART && kind != GLN_COLOUR_PART) || gl.parts >= countof(gl.part)) {
        gl_err(GLN_BAD_NAME, "glCreateShader");
        return 0;
    }
    gl.part[gl.parts].kind = (u32)kind;
    return GL_OWN_PART + gl.parts++;
}

static u32 gl_text(uptr part, uptr count, uptr texts, uptr lengths)
{
    const char *const *text = (const char *const *)texts;
    if (!gl_in("glShaderSource")) return 0;
    if (part < GL_OWN_PART || part >= GL_OWN_PART + gl.parts || count != 1 || !text || !text[0]) gl_err(GLN_BAD_NUMBER, "glShaderSource");
    else gl.part[part - GL_OWN_PART].bytes = lengths ? (u32)((const i32 *)lengths)[0] : (u32)str_len(text[0]);
    return 0;
}

static u32 gl_compile(uptr part)
{
    if (!gl_in("glCompileShader")) return 0;
    if (part < GL_OWN_PART || part >= GL_OWN_PART + gl.parts) {
        gl_err(GLN_BAD_NUMBER, "glCompileShader");
        return 0;
    }
    gl.part[part - GL_OWN_PART].compiled = gl.part[part - GL_OWN_PART].bytes &&
                                           !(gl.refuses_part && is(gl.refuses_part, gl.part[part - GL_OWN_PART].kind == GLN_CORNER_PART ? L"corner" : L"colour"));
    say("graphics: the program's %s part, %u bytes of text, is %s", gl.part[part - GL_OWN_PART].kind == GLN_CORNER_PART ? "corner" : "colour",
        gl.part[part - GL_OWN_PART].bytes, gl.part[part - GL_OWN_PART].compiled ? "taken" : "NOT TAKEN");
    return 0;
}

static u32 gl_part_says(uptr part, uptr name, uptr out)
{
    if (!gl_in("glGetShaderiv") || !out) return 0;
    if (part < GL_OWN_PART || part >= GL_OWN_PART + gl.parts || name != GLN_COMPILED) gl_err(GLN_BAD_NAME, "glGetShaderiv");
    else *(i32 *)out = gl.part[part - GL_OWN_PART].compiled;
    return 0;
}

static u32 gl_part_words(uptr part, uptr room, uptr length, uptr out)
{
    static const char words[] = "made up: the description says this part is not taken";
    u32 n = (u32)sizeof words - 1;
    (void)part;
    if (!gl_in("glGetShaderInfoLog") || !out || !room) return 0;
    if (n > room - 1) n = (u32)room - 1;
    memcpy((char *)out, words, n);
    ((char *)out)[n] = 0;
    if (length) *(i32 *)length = (i32)n;
    return 0;
}

static u32 gl_new_program(void)
{
    if (!gl_in("glCreateProgram")) return 0;
    gl.own.made = 1;
    gl.own.unit_of[0] = gl.own.unit_of[1] = -1;
    return GL_OWN_PROGRAM;
}

static u32 gl_attach(uptr program, uptr part)
{
    if (!gl_in("glAttachShader")) return 0;
    if (program != GL_OWN_PROGRAM || !gl.own.made || part < GL_OWN_PART || part >= GL_OWN_PART + gl.parts || gl.own.attached >= 2) gl_err(GLN_BAD_NUMBER, "glAttachShader");
    else gl.own.part[gl.own.attached++] = (u32)part;
    return 0;
}

static u32 gl_name(uptr program, uptr index, uptr name)
{
    if (!gl_in("glBindAttribLocation")) return 0;
    if (program != GL_OWN_PROGRAM) gl_qts("a name of the program", (u32)program);
    else gl.own.named = !index && name && str_len((const char *)name) == 6 && memcmp((const char *)name, "corner", 6) == 0;
    return 0;
}

static u32 gl_link(uptr program)
{
    u32 kinds = 0, i;
    if (!gl_in("glLinkProgram")) return 0;
    if (program != GL_OWN_PROGRAM || !gl.own.made) {
        gl_qts("the program", (u32)program);
        return 0;
    }
    for (i = 0; i < gl.own.attached; i++)
        if (gl.part[gl.own.part[i] - GL_OWN_PART].compiled) kinds |= gl.part[gl.own.part[i] - GL_OWN_PART].kind == GLN_CORNER_PART ? 1u : 2u;
    gl.own.linked = kinds == 3 && !gl.refuses_link;
    say("graphics: the program's two parts are %s", gl.own.linked ? "put together" : "NOT PUT TOGETHER");
    return 0;
}

static u32 gl_program_says(uptr program, uptr name, uptr out)
{
    if (!gl_in("glGetProgramiv") || !out) return 0;
    if (program != GL_OWN_PROGRAM || name != GLN_LINKED) gl_err(GLN_BAD_NAME, "glGetProgramiv");
    else *(i32 *)out = gl.own.linked;
    return 0;
}

static u32 gl_use(uptr program)
{
    if (!gl_in("glUseProgram")) return 0;
    gl.now.program = (u32)program;
    return 0;
}

static u32 gl_place(uptr program, uptr name)
{
    const char *n = (const char *)name;
    if (!gl_in("glGetUniformLocation") || !n) return 0xFFFFFFFFu;
    if (program != GL_OWN_PROGRAM || !gl.own.linked) return 0xFFFFFFFFu;
    if (str_len(n) == 10 && memcmp(n, "brightness", 10) == 0) return 3;
    if (str_len(n) == 7 && memcmp(n, "colours", 7) == 0) return 4;
    return 0xFFFFFFFFu;
}

static u32 gl_set(uptr place, uptr value)
{
    if (!gl_in("glUniform1i")) return 0;
    if ((u32)place == 0xFFFFFFFFu) return 0; /* a place the program does not have: nothing, as the standard says */
    if (gl.now.program != GL_OWN_PROGRAM) gl_qts("a setting of the program", gl.now.program);
    else if (place == 3 || place == 4) gl.own.unit_of[place - 3] = (i32)value;
    else gl_err(GLN_BAD_NOW, "glUniform1i");
    return 0;
}

static u32 gl_corners_on(uptr index)
{
    if (!gl_in("glEnableVertexAttribArray")) return 0;
    if (index >= 8) gl_err(GLN_BAD_NUMBER, "glEnableVertexAttribArray");
    else gl.now.corners_on[index] = 1;
    return 0;
}

static u32 gl_corners_off(uptr index)
{
    if (!gl_in("glDisableVertexAttribArray")) return 0;
    if (index >= 8) gl_err(GLN_BAD_NUMBER, "glDisableVertexAttribArray");
    else gl.now.corners_on[index] = 0;
    return 0;
}

static u32 gl_corners(uptr index, uptr size, uptr type, uptr normalised, uptr stride, uptr at)
{
    (void)normalised;
    if (!gl_in("glVertexAttribPointer")) return 0;
    if (index >= 8 || !size || size > 4) {
        gl_err(GLN_BAD_NUMBER, "glVertexAttribPointer");
        return 0;
    }
    if (index) return 0; /* another list than the first: the made-up Qt does not follow those */
    gl.corner.size = (u32)size;
    gl.corner.type = (u32)type;
    gl.corner.stride = (u32)stride;
    gl.corner.buffer = gl.now.buffer;
    gl.corner.at = (const i8 *)at;
    gl.corner.set = 1;
    return 0;
}

static u32 gl_corners_say(uptr index, uptr name, uptr out)
{
    if (!gl_in("glGetVertexAttribiv") || !out) return 0;
    if (index >= 8 || name != GLN_CORNERS_ON) gl_err(GLN_BAD_NAME, "glGetVertexAttribiv");
    else *(i32 *)out = gl.now.corners_on[index];
    return 0;
}

static u32 gl_buffer(uptr kind, uptr id)
{
    if (!gl_in("glBindBuffer")) return 0;
    if (kind != GLN_BUFFER) gl_err(GLN_BAD_NAME, "glBindBuffer");
    else gl.now.buffer = (u32)id;
    return 0;
}

static u32 gl_draw(uptr how, uptr first, uptr count)
{
    static const i8 square[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    char wrong[600];
    const GlPicture *light = NULL, *pair = NULL;
    i32 n = 0, i;
    u32 k;
    if (!gl_in("glDrawArrays")) return 0;
    wrong[0] = 0;
    gl.draws++;
    gl.draws_in_frame++;
    if (gl.fault_at && gl.fault_at == gl.draws) {
        say("graphics: at rectangle %u something inside the library faults, as the description has it", gl.draws);
        gl.draws += *(volatile u32 *)(uptr)gl.nothing_there; /* memory that is not there */
    }
#define GL_WRONG(text) (n += fmt(wrong + n, (i32)sizeof wrong - n, "; %s", text))
    if (gl.now.program != GL_OWN_PROGRAM || !gl.own.linked) GL_WRONG("NOT WITH THE PROGRAM'S OWN SMALL PROGRAM, PUT TOGETHER");
    if (how != GLN_TRIANGLE_STRIP || first || count != 4) GL_WRONG("NOT AS ONE STRIP OF FOUR CORNERS");
    if (!gl.now.corners_on[0] || !gl.corner.set) GL_WRONG("THE FIRST LIST OF CORNERS IS NOT ON, OR WAS NEVER GIVEN");
    else if (gl.corner.buffer) GL_WRONG("THE CORNERS ARE READ FROM A BUFFER OF QT'S OWN, NOT FROM THE PROGRAM'S MEMORY");
    else if (gl.corner.size != 2 || gl.corner.type != GLN_BYTE || gl.corner.stride > 2 || !gl.corner.at || memcmp(gl.corner.at, square, 8) != 0)
        GL_WRONG("THE FOUR CORNERS ARE NOT THE FOUR CORNERS OF THE PLACE");
    if (!gl.own.named) GL_WRONG("THE PROGRAM'S CORNER WAS NOT NAMED AS THE FIRST LIST");
    for (k = 0; k < 2; k++) {
        i32 unit = gl.own.unit_of[k];
        u32 id = unit >= 0 && unit < 8 ? gl.now.held[unit] : 0;
        for (i = 0; i < 2; i++)
            if (gl.picture[i].id && gl.picture[i].id == id) {
                if (k) pair = &gl.picture[i];
                else light = &gl.picture[i];
            }
    }
    if (!light || !light->given || light->kind != GLN_LIGHT) GL_WRONG("NO PICTURE OF BRIGHTNESS WHERE THE PROGRAM'S SMALL PROGRAM LOOKS FOR IT");
    if (!pair || !pair->given || pair->kind != GLN_PAIR) GL_WRONG("NO PICTURE OF COLOURS WHERE THE PROGRAM'S SMALL PROGRAM LOOKS FOR IT");
    for (k = 0; k < 2; k++) {
        const GlPicture *p = k ? pair : light;
        /* A picture whose sides are not powers of two is drawn from only when it is not repeated and needs no smaller copies. */
        if (p && p->given && (!p->smaller_set || p->clamped != 3)) GL_WRONG(k ? "THE COLOURS ARE DRAWN AS BLACK: HOW THEY ARE DRAWN FROM WAS NOT SET" : "THE BRIGHTNESS IS DRAWN AS BLACK: HOW IT IS DRAWN FROM WAS NOT SET");
    }
    if (light && pair && light->given && pair->given && (pair->wide != light->wide / 2 || pair->high != light->high / 2)) GL_WRONG("THE COLOURS ARE NOT HALF THE BRIGHTNESS'S SIZE");
    if (light && light->given && !light->whole) GL_WRONG("THE BRIGHTNESS IS NOT ONE WHOLE PICTURE OF THE DECODER'S");
    if (pair && pair->given && !pair->whole) GL_WRONG("THE COLOURS ARE NOT THOSE OF THE SAME PICTURE, WHOLE");
    for (i = 0; i < 5; i++)
        if (gl.now.on[i]) n += fmt(wrong + n, (i32)sizeof wrong - n, "; WITH %s STILL ON", gl_test_names[i]);
    if (light && light->given && (gl.now.where[2] != (i32)light->wide || gl.now.where[3] != (i32)light->high)) GL_WRONG("THE PLACE IS NOT THE PICTURE'S SIZE");
#undef GL_WRONG
    if (!n) gl.right_draws++;
    if (light && light->given && (gl.draws == 1 || light->mark != gl.last_mark)) gl.pictures_shown++;
    if (gl.said < 4 || n || (light && light->mark != gl.last_mark && gl.said < 400)) {
        gl.said++;
        say("graphics: frame %u: one rectangle is drawn at %d,%d of the surface, counted from its top left, %d by %d: the picture with the mark %08x%s", gl.frames,
            gl.now.where[0], (i32)gl.surface_h - gl.now.where[1] - gl.now.where[3], gl.now.where[2], gl.now.where[3], light ? light->mark : 0,
            n ? wrong : ", whole, brightness and colours");
    }
    if (light) gl.last_mark = light->mark;
    return 0;
}

static const struct {
    const char *name;
    void *function;
} gl_names[] = {
    {"glGetError", (void *)(uptr)gl_error},
    {"glGetIntegerv", (void *)(uptr)gl_numbers},
    {"glIsEnabled", (void *)(uptr)gl_is_on},
    {"glEnable", (void *)(uptr)gl_on},
    {"glDisable", (void *)(uptr)gl_off},
    {"glViewport", (void *)(uptr)gl_where},
    {"glActiveTexture", (void *)(uptr)gl_unit},
    {"glBindTexture", (void *)(uptr)gl_hold},
    {"glGenTextures", (void *)(uptr)gl_pictures},
    {"glTexImage2D", (void *)(uptr)gl_whole},
    {"glTexSubImage2D", (void *)(uptr)gl_part},
    {"glTexParameteri", (void *)(uptr)gl_how},
    {"glPixelStorei", (void *)(uptr)gl_rows},
    {"glCreateShader", (void *)(uptr)gl_new_part},
    {"glShaderSource", (void *)(uptr)gl_text},
    {"glCompileShader", (void *)(uptr)gl_compile},
    {"glGetShaderiv", (void *)(uptr)gl_part_says},
    {"glGetShaderInfoLog", (void *)(uptr)gl_part_words},
    {"glCreateProgram", (void *)(uptr)gl_new_program},
    {"glAttachShader", (void *)(uptr)gl_attach},
    {"glBindAttribLocation", (void *)(uptr)gl_name},
    {"glLinkProgram", (void *)(uptr)gl_link},
    {"glGetProgramiv", (void *)(uptr)gl_program_says},
    {"glUseProgram", (void *)(uptr)gl_use},
    {"glGetUniformLocation", (void *)(uptr)gl_place},
    {"glUniform1i", (void *)(uptr)gl_set},
    {"glEnableVertexAttribArray", (void *)(uptr)gl_corners_on},
    {"glDisableVertexAttribArray", (void *)(uptr)gl_corners_off},
    {"glVertexAttribPointer", (void *)(uptr)gl_corners},
    {"glGetVertexAttribiv", (void *)(uptr)gl_corners_say},
    {"glBindBuffer", (void *)(uptr)gl_buffer},
    {"glDrawArrays", (void *)(uptr)gl_draw},
};

/* Qt has drawn its own part of a frame: this is how it leaves the graphics library, and from now the program may call it. */
static void gl_frame_begins(void)
{
    GlState *s = &gl.now;
    memset(s, 0, sizeof *s);
    s->where[2] = (i32)gl.surface_w;
    s->where[3] = (i32)gl.surface_h;
    s->program = GL_QTS_PROGRAM;
    s->buffer = GL_QTS_BUFFER;
    s->unit = GLN_UNIT0 + 2;
    s->held[0] = GL_QTS_PICTURE;
    s->held[1] = GL_QTS_PICTURE + 1;
    s->held[2] = GL_QTS_PICTURE + 2;
    s->rows = 4;
    s->corners_on[0] = gl.corners_on ? 1 : 0;
    s->corners_on[1] = 1;
    s->on[0] = s->on[2] = s->on[4] = 1; /* the mixing of colours, the cutting to a rectangle and the stencil test on; the other two off */
    gl.qts = *s;
    gl.draws_in_frame = 0;
    gl.frames++;
    gl.thread = current_thread ? current_thread() : 0;
    gl.open = 1;
}

/* The program has come back: the frame is closed, and everything has to stand as Qt left it. */
static void gl_frame_ends(void)
{
    const GlState *a = &gl.qts, *b = &gl.now;
    i32 i;
    gl.open = 0;
#define GL_BACK(what, was, is_now) \
    do { \
        if ((was) != (is_now)) { \
            gl.not_put_back++; \
            __sync_fetch_and_add(&violations, 1); \
            say("VIOLATION: after the program's drawing %s was not as Qt had left it: it was %x and is %x", what, (u32)(was), (u32)(is_now)); \
        } \
    } while (0)
    for (i = 0; i < 4; i++) GL_BACK("where the drawing goes on the surface", a->where[i], b->where[i]);
    GL_BACK("the program in use", a->program, b->program);
    GL_BACK("the buffer of corners", a->buffer, b->buffer);
    GL_BACK("the active picture unit", a->unit, b->unit);
    for (i = 0; i < 8; i++) GL_BACK("the picture a unit holds", a->held[i], b->held[i]);
    GL_BACK("how rows of bytes are counted", a->rows, b->rows);
    for (i = 0; i < 8; i++) GL_BACK("whether a list of corners is on", a->corners_on[i], b->corners_on[i]);
    for (i = 0; i < 5; i++) GL_BACK(gl_test_names[i], a->on[i], b->on[i]);
#undef GL_BACK
    if (gl.draws_in_frame) gl.frames_drawn_into++;
}

/* ---- the hook into Qt's drawing, made up (src/face.c): what the Qt further down keeps of it ---- */
typedef struct { i32 held; void *function; } QtSlot; /* what Qt is handed to call: Qt's own form for it */
typedef u32 (*QtSlotFunction)(u32 why, void *handed, void *receiver, void **arguments, void *answer);
#define QT_TIE_MARK 0x00C0FFEEu /* what the answer of a tying holds when it went through */
static struct {
    int refuses;    /* "qt-refuses-tie" */
    int tied, kind, shown;
    QtSlot *slot;
    void *receiver, *view;
    u32 answers_out; /* answers of the tying that were not let go again */
    volatile int pending;
    u32 due, frame_ms, thread;
    u32 frames, called, asked, said, not_shown_said;
} q_hook = {.frame_ms = 16};

static int car_with_the_face; /* "car-with-face": a copy that was not started to do work may have the car too */

/* What the three made-up libraries of this part did, said once when the program ends. */
static volatile i32 parts_ended;
static void parts_ending(void)
{
    if (__sync_lock_test_and_set(&parts_ended, 1)) return;
    if (ipi.there)
        say("touch-library: its one object was made %u times; %u notices were sent to the phone program, %u refused, %u kept for want of one", ipi.made,
            ipi.notices, ipi.refused, ipi.kept);
    if (omx.there)
        say("decoder: a decoder was given %u times; %u pictures were given in whole, %u handed back; %u were not pictures a decoder can use; %u calls were out of "
            "order%s",
            omx.opened, omx.given, omx.handed_back, omx.bad, omx.out_of_order, omx.handle ? "; A DECODER WAS STILL OUT WHEN THE PROGRAM ENDED" : "");
    if (omx.there && omx.back_later)
        say("decoder: of %u buffers for output handed back it answered \"try later\" to %u; %u are with the program as it ends", omx.backs, omx.backs_refused,
            omx_out_with_the_program());
    if (omx.there && omx.slow_read)
        say("decoder: its memory for pictures is slow to read: the program reached into %u pages of it, each %u microseconds the first time%s", omx.slow_pages,
            omx.slow_read, omx.slow_writes ? "; THE PROGRAM WROTE INTO A PICTURE OF THE DECODER'S" : "");
    if (gl.there || q_hook.frames)
        say("qt: %u frames were drawn, %u of them with the program's function called; a new frame was asked for %u times", q_hook.frames, q_hook.called, q_hook.asked);
    if (gl.there)
        say("graphics: the program drew into %u frames: %u rectangles, %u of them right, %u different pictures; %u calls in all, %u outside a frame; %u settings "
            "were not as Qt had left them",
            gl.frames_drawn_into, gl.draws, gl.right_draws, gl.pictures_shown, gl.calls, gl.outside, gl.not_put_back);
}

/* The made-up libraries of this part of the file, for the program's two look-up functions. 1 when the name, or the
 * library, is one of them: then *out is the answer, also when it is NULL. */
static int car_library(const wch *name, void **out)
{
    if (wstr_eq_nocase(name, L"IPILib.dll")) {
        *out = ipi.there ? &ipi_library : NULL;
        return 1;
    }
    if (wstr_eq_nocase(name, L"libomxr_core.dll")) {
        *out = omx.there ? &omx_library : NULL;
        return 1;
    }
    if (wstr_eq_nocase(name, L"libGLESv2.dll")) {
        *out = gl.there ? &gl_library : NULL;
        return 1;
    }
    return 0;
}

/* 1 when the description says the library has no function whose name holds one of these parts. */
static int car_lacks(const char *name, const wch *const *lacks, i32 count)
{
    i32 k, at;
    for (k = 0; k < count; k++) {
        char part[120];
        i32 length = utf8_from_wide(part, (i32)sizeof part, lacks[k]);
        for (at = 0; length > 0 && name[at]; at++)
            if (memcmp(name + at, part, (uptr)length) == 0) return 1;
    }
    return 0;
}

static int car_symbol(void *library, const char *name, void **out)
{
    i32 i, n = str_len(name);
    if (library == &ipi_library) {
        *out = NULL;
        if (car_lacks(name, (const wch *const *)ipi.lacks, ipi.lacks_count)) return 1;
        for (i = 0; i < countof(ipi_names); i++)
            if (str_len(ipi_names[i].name) == n && memcmp(name, ipi_names[i].name, (uptr)n) == 0) *out = ipi_names[i].function;
        return 1;
    }
    if (library == &omx_library) {
        *out = NULL;
        if (car_lacks(name, (const wch *const *)omx.lacks, omx.lacks_count)) return 1;
        for (i = 0; i < countof(omx_names); i++)
            if (str_len(omx_names[i].name) == n && memcmp(name, omx_names[i].name, (uptr)n) == 0) *out = omx_names[i].function;
        return 1;
    }
    if (library == &gl_library) {
        *out = NULL;
        if (car_lacks(name, (const wch *const *)gl.lacks, gl.lacks_count)) return 1;
        for (i = 0; i < countof(gl_names); i++)
            if (str_len(gl_names[i].name) == n && memcmp(name, gl_names[i].name, (uptr)n) == 0) *out = gl_names[i].function;
        if (!*out) {
            __sync_fetch_and_add(&violations, 1);
            say("VIOLATION: the graphics library was asked for %s, which is not among the functions the program may use of it", name);
        }
        return 1;
    }
    return 0;
}

/* ---- a server at work ---- */

static u32 q_get(const Server *s, u32 at)
{
    return m_get(&things[s->queue], at);
}

static void q_put(Server *s, u32 at, u32 v)
{
    m_put(&things[s->queue], at, v);
}

static u32 q_state_made(Server *s, u32 v)
{
    u32 old = q_get(s, Q_STATE);
    q_put(s, Q_STATE, v);
    return old;
}

/* The library's "Pop" and "Push": a number out of the queue at `got`, or into it at `put`. Neither looks at the other
 * word (not read in the library; taken so because a server is known to run on an entry that is half built). */
static u32 q_pop(Server *s)
{
    u32 got = q_get(s, Q_GOT), v = got <= Q_ROOM_IS - 4 ? q_get(s, Q_DATA + got) : 0;
    q_put(s, Q_GOT, got + 4);
    return v;
}

static void q_push(Server *s, u32 v)
{
    u32 put = q_get(s, Q_PUT);
    if (put <= Q_ROOM_IS - 4) q_put(s, Q_DATA + put, v);
    q_put(s, Q_PUT, put + 4);
}

/* One of the car's own programs is about to take a step in a queue: what the program under test wrote there without
 * the queue's lock is found now. Under the car's lock. */
static void queue_step(const Server *s)
{
    watch_looked(s->queue, LOOK_STEP);
}

/* A call of the program's that was on its way is gone from the queue by another's doing. */
static void caller_wiped(const char *how)
{
    caller.open = 0;
    caller.owes = servers[pp.row].sits == BY_PROGRAM; /* its event thread still sits in its wait for that call */
    say("caller: THE PROGRAM'S CALL IS WIPED: %s", how);
}

/* The functions of the phone program's table. 0: the state of the screen. 1: the video's area. */
static void pp_function(Server *s, u32 n)
{
    car_enter();
    if (n == 0) {
        /* One number is taken out of the queue, made an event and put in line for the program's one event thread; then the
         * queue is emptied. "Done" in the queue therefore never means "handled": the word is handled later. */
        u32 x = q_pop(s);
        if (x > 6) {
            say("phone-program: the number %u is no word of the home screen's: dropped", x);
        } else {
            pp_event_put(PP_WORD, x, 0, 0);
            say("phone-program: the word %u (%s) is put in line for its event thread", x, word_name(x));
        }
        q_put(s, Q_PUT, 0);
        q_put(s, Q_GOT, 0);
    } else if (n == 1) {
        /* The video's area goes into the input object. That it is four numbers in this order is this file's own guess. */
        uptr input = pw(PHONE_INPUT);
        u32 area[4];
        i32 i;
        for (i = 0; i < 4; i++) area[i] = q_pop(s);
        for (i = 0; i < 4 && input; i++) pw_put(input + 0xC + 4 * i, area[i]);
        say("phone-program: the home screen tells the video's area: %u, %u, %u by %u: written into its input object", area[0], area[1], area[2], area[3]);
    } else if (n < 24) {
        say("phone-program: function %u of its table is called: nothing is made up for it", n);
    } else {
        say("phone-program: A FUNCTION NUMBER OUTSIDE ITS TABLE OF 24 IS CALLED (%u): the car's program would run whatever word lies behind its table", n);
    }
    car_exit();
}

/* A server serves what stands in its queue (2.3), on its one event thread:
 *
 *     takes the queue's lock, with no time limit; state from 1 to 2 (anything else found there: state made 0, an
 *     error, nothing called); takes the function's number out of the queue and calls the function (the lower 16 bits
 *     of the number, NOT checked against its table); state to 4; clears its own event; SETS THE ONE EVENT OF THE WHOLE
 *     UNIT that says "an answer is ready"; lets the lock go; and WAITS ON ITS OWN EVENT WITH NO TIME LIMIT. Woken, it
 *     looks at the state: not nought is another call; nought means the caller is done, and it goes back to its events.
 *
 * So after a call the server's event thread stands still until someone has made the state nought and set its event
 * again. `sitting`: it begins in that wait, as the description says it was left. */
static void server_serve(Server *s, int sitting)
{
    for (;;) {
        u32 old, number, n, state;
        int by = BY_NOBODY, waits = sitting;
        if (!sitting) {
            thing_wait(s->lock, WAIT_FOR_EVER, 0);
            car_enter();
            queue_step(s);
            old = q_state_made(s, 2);
            by = s->called_by;
            if (old != 1) {
                q_state_made(s, 0);
                s->errors++;
                say("server %d (%w): LPCError1: the state of its queue was %u when it came to serve, not 1: it makes the state nought and serves nothing", s->row,
                    s->name, old);
                if (s->phone && caller.open) caller_wiped("the phone program found the state other than 1 when it came to serve, and made it nought");
                car_exit();
                lock_free(s->lock);
            } else {
                number = q_pop(s);
                n = number & 0xFFFFu;
                s->served++;
                say("server %d (%w): serves a call: the number %x, function %x%s", s->row, s->name, number, n, by == BY_PROGRAM ? ": the call of the program's" : "");
                car_exit();
                if (n & 0x8000u) {
                    /* One of the library's own functions; 0x8000 is "the caller's round is over". Nothing to do here. */
                } else if (s->phone) {
                    pp_function(s, n);
                } else if (s->slow) {
                    real.Sleep(s->slow);
                }
                if (s->phone && by == BY_PROGRAM) moment(MOMENT_ANSWERED, s->lock); /* what the description ties to this moment queues up for the lock now */
                car_enter();
                old = q_state_made(s, 4);
                if (old != 2) {
                    q_state_made(s, 0);
                    s->errors++;
                    say("server %d (%w): LPCError2: the state of its queue was made %u while its function ran: it makes the state nought and does not wait", s->row,
                        s->name, old);
                    if (s->phone && caller.open) caller_wiped("the state was changed under the phone program while it served, and it made it nought");
                    car_exit();
                    lock_free(s->lock);
                } else {
                    things[s->own_event].set = 0;
                    s->sits = by ? by : BY_SOMEONE_GONE;
                    s->answered_at = car_now();
                    answer_from = s->row;
                    say("server %d (%w): has answered: the state is 4; the unit-wide answer event is set, the lock let go, and it waits on its own event with no time limit",
                        s->row, s->name);
                    event_set_in(answer_event);
                    car_exit();
                    lock_free(s->lock);
                    waits = 1;
                }
            }
        } else {
            /* As the description says it was left: by a caller that is gone. "waits": that caller was this program in an
             * earlier life, and the call is the program's own to finish; "sits": it was someone else's. */
            s->sits = s->phone && pp.waits == 1 ? BY_PROGRAM : BY_SOMEONE_GONE;
            say("server %d (%w): sits in its wait after a call, as the description says it was left%s", s->row, s->name,
                s->sits == BY_PROGRAM ? ": a call of the program's own, from an earlier life of it" : "");
        }
        sitting = 0;
        if (waits) {
            thing_wait(s->own_event, WAIT_FOR_EVER, 0);
            car_enter();
            state = q_get(s, Q_STATE);
            s->sits = BY_NOBODY;
            say("server %d (%w): its own event lets it through with the state at %u: %s", s->row, s->name, state,
                state ? "that is another call" : "the caller is done, and it goes back to its events");
            car_exit();
        }
        car_enter();
        state = q_get(s, Q_STATE);
        car_exit();
        if (!state) return;
    }
}

/* The phone program's one event thread: before each ordinary event it looks whether its queue's state is not nought and
 * serves if so; then ONE event that is in line; with nothing to do it sleeps until its wake event is set. */
static u32 pp_thread(void *unused)
{
    Server *s = &servers[pp.row];
    int sitting = pp.waits;
    (void)unused;
    pp.thread = current_thread();
    for (;;) {
        u32 state, a = 0, b = 0, c = 0;
        int what = 0;
        if (car_over || (pp.deaf_until && car_now() < pp.deaf_until)) {
            real.Sleep(5);
            continue;
        }
        car_enter();
        state = q_get(s, Q_STATE);
        car_exit();
        if (sitting || state) server_serve(s, sitting);
        car_enter();
        if (pp.event_got != pp.event_put) {
            u32 at = pp.event_got++ % countof(pp.events);
            what = pp.events[at].what;
            a = pp.events[at].a;
            b = pp.events[at].b;
            c = pp.events[at].c;
            if (what == PP_WORD) {
                pp_word(a);
            } else if (what == PP_PLAYER_LOADED) {
                pb_put(PHONE_PLAYER_HAS_LOADED, 1);
                say("phone-program: the car's player has loaded the stream: the byte that says so is 1");
                home_is_told(TOLD_SETUP, "the car's player has loaded the stream, whatever is in front");
            } else if (what == PP_NOTICE) {
                pp_notice(a, b, c);
            }
        }
        car_exit();
        if (!sitting && !state && !what) thing_wait(s->wake_event, WAIT_FOR_EVER, 0);
        sitting = 0;
    }
    return 0;
}

/* Any other server: it serves, and its function does nothing but take the time the description gives it. */
static u32 server_thread(void *server)
{
    Server *s = (Server *)server;
    for (;;) {
        u32 state;
        car_enter();
        state = q_get(s, Q_STATE);
        car_exit();
        if (state && !car_over) server_serve(s, 0);
        else thing_wait(s->wake_event, WAIT_FOR_EVER, 0);
    }
    return 0;
}

/* ---- the home screen, made up: how it says a word to a server (2.4) ---- */

/* One call: the number of the function, and at most four numbers that go with it. 1 when it was answered.
 *
 *     The number goes in under the lock, with put and got made nought WITHOUT A LOOK AT THE STATE. Each number that
 *     goes with it goes in WITHOUT THE LOCK. Then the call, under the lock: state from nought to 1, or the call is
 *     given up (and the state made nought all the same); the answer event cleared; the server's event set, then its
 *     wake event; the lock let go. It waits for the answer on the unit-wide event, a second at a time and five
 *     times at most, and does not look at the state meanwhile. Then it makes the state nought: it was 4, or the call
 *     is given up. */
static int home_calls(Server *s, u32 number, const u32 *with, i32 count, u32 gap_a, u32 gap_b)
{
    u32 old = 0, got = WAIT_TIMED_OUT;
    i32 i, known = 0;
    if (!s->started && !s->phone) {
        s->started = 1;
        car_thread(server_thread, s, s->urgency);
    }
    for (i = 0; i < 5 && got != WAIT_GOT; i++) got = thing_wait(s->lock, home.patience, 0); /* only a plain yes counts as taken */
    if (got != WAIT_GOT) {
        say("home: could not take the lock of the queue of server %d (%w): the call is not made", s->row, s->name);
        home.gave_up++;
        return 0;
    }
    car_enter();
    queue_step(s);
    q_put(s, Q_PUT, 0);
    q_put(s, Q_GOT, 0);
    q_push(s, number);
    for (i = 0; i < home.round_count; i++)
        if (home.round[i] == s->row) known = 1;
    if (!known && home.round_count < SERVERS_MOST) home.round[home.round_count++] = s->row;
    say("home: the number %x for server %d (%w) goes into its queue under the lock; put and got were made nought without a look at the state, which is %u", number,
        s->row, s->name, q_get(s, Q_STATE));
    car_exit();
    lock_free(s->lock);
    if (gap_a) real.Sleep(gap_a);
    for (i = 0; i < count; i++) {
        car_enter();
        queue_step(s);
        q_push(s, with[i]);
        say("home: the number %u that goes with it goes in WITHOUT the lock", with[i]);
        car_exit();
    }
    if (gap_b) real.Sleep(gap_b);
    thing_wait(s->lock, WAIT_FOR_EVER, 0);
    car_enter();
    queue_step(s);
    old = q_state_made(s, 1);
    if (old != 0) {
        q_state_made(s, 0);
        home.lost++;
        say("home: LPCError1: the state of the queue of server %d (%w) was %u when it came to call, not nought: it makes the state nought and GIVES THE CALL UP%s",
            s->row, s->name, old, count ? ": ITS WORD IS LOST" : "");
        if (s->phone && caller.open) caller_wiped("the home screen found the state not nought when it came to call, and made it nought");
        car_exit();
        lock_free(s->lock);
        return 0;
    }
    s->called_by = BY_HOME;
    things[answer_event].set = 0;
    say("home: makes the call under the lock: the state is 1; the answer event is cleared, the server's event set and then its wake event");
    event_set_in(s->own_event);
    event_set_in(s->wake_event);
    car_exit();
    lock_free(s->lock);
    got = WAIT_TIMED_OUT;
    for (i = 0; i < 5 && got != WAIT_GOT; i++) got = thing_wait(answer_event, home.patience, 0);
    car_enter();
    queue_step(s);
    old = q_state_made(s, 0);
    if (old == 4) {
        home.answered++;
        say("home: its call to server %d (%w) is answered: it makes the state nought", s->row, s->name);
    } else {
        home.gave_up++;
        if (got == WAIT_GOT && answer_from != s->row) {
            home.early++;
            say("home: LPCError3: IT WAS LET THROUGH BY THE ANSWER OF SERVER %d, and the state of the queue of server %d (%w) was %u, not 4: it gives that call up "
                "and makes the state nought under the server", answer_from, s->row, s->name, old);
        } else {
            say("home: LPCError3: the state of the queue of server %d (%w) was %u when it came for its answer, not 4: it gives the call up and makes the state nought",
                s->row, s->name, old);
        }
        if (s->phone && caller.open) caller_wiped("the home screen came for an answer of its own, found the state not 4, and made it nought");
    }
    car_exit();
    return old == 4;
}

/* The end of a round of the home screen's: every server it called in the round is told "the round is over" by one more
 * call, and then each one's event is set once more. That last setting, with the state at nought, is what lets a
 * server out of its wait. */
static void home_ends_the_round(void)
{
    i32 rows[SERVERS_MOST], count, i;
    car_enter();
    count = home.round_count;
    for (i = 0; i < count; i++) rows[i] = home.round[i];
    home.round_count = 0;
    car_exit();
    /* The number of the round's end is plain 8000, with nothing in its upper half: so the phone program's queue lay at rest
     * in copies from the car (put 4, got 4, state nought, the first word of data 8000). */
    for (i = 0; i < count; i++) home_calls(&servers[rows[i]], 0x8000u, NULL, 0, 0, 0);
    car_enter();
    home.round_count = 0;
    car_exit();
    for (i = 0; i < count; i++) {
        say("home: the round is over: the event of server %d (%w) is set once more", rows[i], servers[rows[i]].name);
        event_set(servers[rows[i]].own_event);
    }
}

static void home_does(const Happening *h)
{
    const wch *const *w = (const wch *const *)h->word;
    const wch *what = h->word[1];
    u32 gap_a = home.gap_a, gap_b = home.gap_b, with[4];
    i32 i, row = pp.row;
    for (i = 2; i + 2 < h->count; i++)
        if (is(h->word[i], L"gaps")) {
            gap_a = word_number(h->word[i + 1], 0);
            gap_b = word_number(h->word[i + 2], 0);
        }
    row = (i32)line_number(w, h->count, L"to", (u32)pp.row);
    if (row < 0 || row >= server_count) {
        say("home: there is no server %d", row);
        return;
    }
    if (is(what, L"says") && h->count >= 3) {
        with[0] = word_number(h->word[2], 0);
        say("home: says %u (%s) to server %d (%w)", with[0], word_name(with[0]), row, servers[row].name);
        home_calls(&servers[row], servers[row].place << 16, with, 1, gap_a, gap_b);
        if (!line_has(w, h->count, L"open")) home_ends_the_round();
    } else if (is(what, L"area") && h->count >= 6) {
        for (i = 0; i < 4; i++) with[i] = word_number(h->word[2 + i], 0);
        say("home: tells server %d (%w) the video's area: %u, %u, %u by %u", row, servers[row].name, with[0], with[1], with[2], with[3]);
        home_calls(&servers[row], servers[row].place << 16 | 1u, with, 4, gap_a, gap_b);
        if (!line_has(w, h->count, L"open")) home_ends_the_round();
    } else if (is(what, L"ends")) {
        home_ends_the_round();
    } else {
        say("standin.txt: the home screen cannot do this: %w", what ? what : L"(nothing)");
    }
}

static u32 home_thread(void *unused)
{
    (void)unused;
    home.thread = current_thread();
    for (;;) {
        Happening *h = NULL;
        car_enter();
        if (home.job_got != home.job_put) h = home.jobs[home.job_got++ % countof(home.jobs)];
        car_exit();
        if (!h) {
            real.WaitForSingleObject(home.wake, 20);
            continue;
        }
        if (!car_over) home_does(h);
        car_enter();
        h->done = 1;
        car_exit();
    }
    return 0;
}

/* ---- the moments of the program's own call that the description can tie something to ---- */

static const wch *const moment_words[MOMENT_COUNT] = {L"lock", L"called", L"answered"};

/* The N-th time the program's own call comes to that moment. What the description ties to it is begun here and now; what
 * the home screen is to do is waited for until the home screen stands in line for the queue's lock, so that its first
 * step is the next to have the lock, whatever the PC's own timing is; or, for a call of its to another server,
 * until that call is in flight (it waits for its answer); or until it is done. */
static void moment(int which, i32 lock)
{
    Happening *due[8];
    u32 nth, began;
    i32 count = 0, i, k;
    car_enter();
    nth = ++moment_seen[which];
    for (i = 0; i < happening_count && count < countof(due); i++) {
        Happening *h = &happenings[i];
        if (h->begun || h->moment != which || h->nth != nth) continue;
        h->begun = 1;
        due[count++] = h;
    }
    car_exit();
    if (which == MOMENT_CALLED && count) {
        /* The program has set the phone program's events under the lock, as a caller does: the phone program is woken and
         * comes to stand in line for the lock. It is given the moment to get there, so that what the description ties
         * to this moment comes BEHIND it, whatever the PC's own timing is. (A caller that set no event is not waited for
         * long.) */
        for (began = car_now(); car_now() - began < 100;) {
            int there = 0;
            car_enter();
            for (k = 0; k < countof(waiters) && !there; k++)
                if (waiters[k].used && !waiters[k].granted && waiters[k].thread == pp.thread && waiters[k].thing == lock) there = 1;
            car_exit();
            if (there) break;
            real.Sleep(0);
        }
    }
    for (i = 0; i < count; i++) {
        happen(due[i]);
        if (!is(due[i]->word[0], L"home")) continue;
        for (began = car_now(); car_now() - began < 500;) {
            int there = 0;
            car_enter();
            if (due[i]->done) there = 1;
            for (k = 0; k < countof(waiters) && !there; k++)
                if (waiters[k].used && !waiters[k].granted && waiters[k].thread == home.thread && (waiters[k].thing == lock || waiters[k].thing == answer_event))
                    there = 1;
            car_exit();
            if (there) break;
            real.Sleep(0);
        }
    }
}

/* ---- what the stand-in holds the program to as a second caller (2.5 and 2.6) ---- */

static const char *q_word(u32 at, char *room, i32 cap)
{
    if (at == Q_SIZE) return "its size word";
    if (at == Q_ROOM) return "its room word";
    if (at == Q_PUT) return "put";
    if (at == Q_GOT) return "got";
    if (at == Q_STATE) return "the state";
    fmt(room, cap, "its data at %x", at - Q_DATA);
    return room;
}

/* The queue of calls of the phone program, held against this file's copy of it. Under the car's lock. 1 when the program
 * is found to have made a call under the lock it is about to let go. */
static int queue_looked(Thing *x, int when)
{
    Server *s = &servers[pp.row];
    const Thing *lock = &things[s->lock];
    int held = lock->owner && lock->by_program, called = 0, entry = 0, head = 0;
    u32 at, was, is_, said = 0, more = 0;
    char room[40];
    if (when == LOOK_STEP && held) return 0; /* what the program writes under the lock is gone through when it lets go */
    if (when != LOOK_LETTING_GO) {
        /* The program does not have the lock, or has only just been given it: whatever differs was written without it. */
        for (at = watch_next(x, 0); at < x->size; at = watch_next(x, at + 4)) {
            was = *(const word_in_memory *)(const void *)(x->copy + at);
            is_ = m_get(x, at);
            if (said++ < 4) {
                __sync_fetch_and_add(&violations, 1);
                say("VIOLATION: the queue of calls of the phone program was written while the program did not hold its lock: %s was %x and is %x",
                    q_word(at, room, (i32)sizeof room), was, is_);
            } else {
                more++;
            }
            if (at == Q_STATE && was == 0 && is_ == 1) {
                caller.open = 1; /* a call all the same: it will be served */
                s->called_by = BY_PROGRAM;
            }
            watch_accept(x, at);
        }
        if (more) say("    and %u more words of the queue", more);
        if (when == LOOK_TAKEN) caller.state_at_take = m_get(x, Q_STATE);
        return 0;
    }
    for (at = watch_next(x, 0); at < x->size; at = watch_next(x, at + 4)) {
        if (at == Q_SIZE || at == Q_ROOM) head = 1;
        else if (at != Q_STATE) entry = 1;
    }
    was = *(const word_in_memory *)(const void *)(x->copy + Q_STATE);
    is_ = m_get(x, Q_STATE);
    if (head) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: the program changed the size word or the room word of the phone program's queue");
    }
    if (entry && caller.state_at_take) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: the program wrote an entry into the phone program's queue while its state was %u, not nought: a call was on its way", caller.state_at_take);
    }
    if (is_ != was) {
        if (was == 0 && is_ == 1) {
            u32 number = m_get(x, Q_DATA), put = m_get(x, Q_PUT), got = m_get(x, Q_GOT);
            if (number) {
                __sync_fetch_and_add(&violations, 1);
                say("VIOLATION: the program made a call with the function number %x: it calls function nought and no other", number);
            }
            if (put != 8 || got != 0) {
                __sync_fetch_and_add(&violations, 1);
                say("VIOLATION: the program made a call with an entry of another shape than one number and one word: put is %x and got %x, not 8 and nought", put, got);
            }
            caller.open = 1;
            caller.calls++;
            caller.word = m_get(x, Q_DATA + 4);
            s->called_by = BY_PROGRAM;
            say("caller: the program has made a call: function %x with the word %u (%s)", number, caller.word, word_name(caller.word));
            called = 1;
        } else if (is_ == 0) {
            if (!caller.open) {
                __sync_fetch_and_add(&violations, 1);
                say("VIOLATION: the program made the state of the phone program's queue nought, which it had not made 1 (it was %u): a call that is not the "
                    "program's is broken by that", was);
            } else if (was == 4 || was == 3) {
                caller.open = 0;
                caller.owes = 1;
                say("caller: the program has fetched its answer (the state was %u) and made the state nought, %u ms after the phone program answered", was,
                    car_now() - s->answered_at);
            } else {
                caller.open = 0;
                say("caller: the program has taken its call back unserved (the state was %u) and made the state nought", was);
            }
        } else {
            __sync_fetch_and_add(&violations, 1);
            say("VIOLATION: the program made the state of the phone program's queue %u (it was %u): a caller makes it 1 from nought, and nought again when it has "
                "its answer, and nothing else", is_, was);
        }
    } else if (entry && !caller.state_at_take) {
        say("caller: the program wrote an entry into the phone program's queue and made no call");
    }
    for (at = watch_next(x, 0); at < x->size; at = watch_next(x, at + 4)) watch_accept(x, at);
    return called;
}

static void program_opened(i32 t)
{
    if (t == answer_event)
        violation("the unit-wide answer event was opened by the program: it is the home screen's, and a second caller never touches it", things[t].name);
}

static const Server *server_of_event(i32 t, int *wake)
{
    i32 i;
    for (i = 0; i < server_count; i++) {
        if (!servers[i].there) continue;
        if (servers[i].own_event == t || servers[i].wake_event == t) {
            *wake = servers[i].wake_event == t;
            return &servers[i];
        }
    }
    return NULL;
}

/* The program is about to wait on a thing of the car's. */
static void program_waits(i32 t)
{
    int wake = 0;
    if (things[t].kind != THING_EVENT) return;
    if (t == answer_event)
        violation("the program waited on the unit-wide answer event: it is the home screen's, and a second caller never touches it", things[t].name);
    else if (server_of_event(t, &wake))
        violation("the program waited on an event that a program of the car's waits on: it would take that program's waking away", things[t].name);
}

/* The program is about to set or clear an event of the car's. */
static void program_tells(i32 t, u32 what)
{
    const Server *s;
    int wake = 0;
    u32 state;
    if (t == answer_event) {
        violation(what == EVENT_SET ? "the unit-wide answer event was set by the program: it is the home screen's, and a second caller never touches it"
                                    : "the unit-wide answer event was cleared by the program: it is the home screen's, and a second caller never touches it",
                  things[t].name);
        return;
    }
    s = server_of_event(t, &wake);
    if (!s) return;
    if (what == EVENT_RESET) {
        violation("the program cleared an event that a program of the car's waits on: it is that program's own to clear", things[t].name);
        return;
    }
    if (!s->phone) {
        violation("the program set an event of another server of the car's than the phone program", things[t].name);
        return;
    }
    if (wake) return; /* the phone program's wake event: set by a caller together with its own event */
    car_enter();
    state = q_get(s, Q_STATE);
    if (caller.open && state >= 2) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: the program set the phone program's event while the state of its queue was still %u after the program's own call: the state is made nought "
            "first and the event set second, or the phone program takes the state for a call", state);
    } else if (state >= 2) {
        say("caller: the program set the phone program's event while a call that is not the program's stood in the queue with the state at %u: the phone program "
            "takes that for a call", state);
    }
    if (caller.owes) {
        caller.owes = 0;
        say("caller: the program has set the phone program's event again: its event thread is let go");
    }
    car_exit();
}

/* The program has just been given a lock of the car's. */
static void program_took(i32 t, u32 result)
{
    int queue;
    car_enter();
    if (things[t].guards >= 0 && things[t].depth == 1) watch_looked(things[t].guards, LOOK_TAKEN);
    queue = pp.there && t == servers[pp.row].lock && things[t].depth == 1;
    car_exit();
    if (result == WAIT_GOT_FROM_THE_DEAD) say("unit: the program is given the lock %w, which a thread that has ended had not let go", things[t].name);
    if (queue) moment(MOMENT_LOCK, t);
}

/* The program is about to let go of a lock of the car's, which it has. */
static void program_lets_go(i32 t)
{
    int called = 0;
    car_enter();
    if (things[t].guards >= 0 && things[t].depth == 1) called = watch_looked(things[t].guards, LOOK_LETTING_GO);
    car_exit();
    if (called) moment(MOMENT_CALLED, t);
}

/* ---- what the later parts add to what can happen, to the clock, to the hands, to the beginning and the end ---- */

static int happens_more(Happening *h)
{
    const wch *const *w = (const wch *const *)h->word;
    const wch *who = h->word[0], *what = h->word[1];
    if (is(who, L"system") && is(what, L"writes")) {
        /* What "nowrite-at" had the system refuse is taken again from now on. */
        refused_at_count = 0;
        say("unit: the system takes every write again from now on");
        return 1;
    }
    if (is(who, L"stick") && h->count >= 2) {
        /* The car takes the stick away as a phone is connected, and it is there again when the cable is out: by the made-up
         * car's own clock, for a rehearsal of a visit with more than one phone session. What was open on it stays dead. */
        if (is(what, L"away")) {
            taken_by_the_car = 1;
            say("unit: the car takes the stick away (a phone is being connected)");
        } else {
            taken_by_the_car = 0;
            stick_epoch++;
            say("unit: the stick is there again (the phone's cable is out)");
        }
        return 1;
    }
    if (is(who, L"phone-program") && is(what, L"deaf") && h->count >= 3 && pp.there) {
        /* Its one event thread is busy elsewhere for so long: it serves no call and handles no word until then. */
        pp.deaf_until = car_now() + word_number(h->word[2], 1000);
        say("phone-program: its event thread serves nothing for %u ms from now, as the description says", word_number(h->word[2], 1000));
        return 1;
    }
    if (is(who, L"home") && home.there && pp.there) {
        car_enter();
        home.jobs[home.job_put++ % countof(home.jobs)] = h;
        car_exit();
        if (pc_set) pc_set(home.wake);
        return 1;
    }
    if (is(who, L"phone") && pp.there) {
        car_enter();
        if (is(what, L"connects")) {
            if (h->count >= 5) {
                phone.step_told = word_number(h->word[2], 30);
                phone.step_connected = word_number(h->word[3], 30);
                phone.step_first = word_number(h->word[4], 30);
            }
            phone_connects();
        } else if (is(what, L"goes")) {
            phone_goes();
        } else if (is(what, L"gives")) {
            if (phone.has_screen) {
                phone.has_screen = 0;
                say("phone: gives the screen back by itself");
                stream_of_the_phone(0);
                phone_reports(2);
            } else {
                say("phone: is to give the screen back, and does not have it: nothing is done");
            }
        } else if (is(what, L"takes")) {
            phone.has_screen = 1;
            phone.lent = 0;
            say("phone: takes the screen by itself");
            phone_reports(1);
            stream_of_the_phone(1);
        } else if (is(what, L"reports")) {
            if (h->count >= 3) phone.speech = word_number(h->word[2], 0);
            phone_reports(phone.has_screen ? 1u : 2u);
        } else {
            car_exit();
            return 0;
        }
        car_exit();
        return 1;
    }
    if (is(who, L"finger") && h->count >= 5) {
        /* finger N down|up X Y [stamp T]: the time is the low sixteen bits of this PC's count of ms unless the line gives one */
        car_enter();
        finger_on_panel(word_number(h->word[1], 1), is(h->word[2], L"down"), word_number(h->word[3], 0), word_number(h->word[4], 0),
                        line_number(w, h->count, L"stamp", real.GetTickCount() & 0xFFFFu));
        car_exit();
        return 1;
    }
    if (is(who, L"notice") && h->count >= 2) {
        /* notice N [T]: without a time, that of the oldest kept "down" of that finger */
        u32 finger = word_number(h->word[1], 1), time = 0;
        if (h->count >= 3) {
            time = word_number(h->word[2], 0);
        } else {
            uptr input, t, at;
            car_enter();
            input = pp.there ? pw(PHONE_INPUT) : 0;
            t = input ? pw(input + 8) : 0;
            for (at = t ? pw(t + 0x108) : 0; t && at < pw(t + 0x10C); at += 20)
                if (pw(at) == finger && (pw(at + 8) & 0xFFu)) {
                    time = pw(at + 4);
                    break;
                }
            car_exit();
        }
        phone_program_notice(1, &finger, time);
        return 1;
    }
    return 0;
}

/* What the made-up phone does a moment after it was asked or told. */
static void clock_more(u32 now)
{
    for (;;) {
        Due next;
        i32 i, which = -1;
        car_enter();
        for (i = 0; i < countof(dues); i++)
            if (dues[i].what && dues[i].at <= now && (which < 0 || dues[i].at < dues[which].at || (dues[i].at == dues[which].at && dues[i].seq < dues[which].seq)))
                which = i;
        if (which < 0) {
            car_exit();
            return;
        }
        next = dues[which];
        dues[which].what = 0;
        if (next.turn != phone.turn) {
            car_exit(); /* for a session that is over */
            continue;
        }
        switch (next.what) {
        case DUE_TOLD:
            phone_told();
            break;
        case DUE_CONNECTED:
            pw_put(PHONE_SESSION, 4);
            say("phone: is connected: the session word is 4");
            due_in(phone.step_first, DUE_REPORTS, 0);
            break;
        case DUE_REPORTS:
            phone_reports(phone.has_screen ? 1u : 2u);
            break;
        case DUE_TAKES:
            phone.has_screen = 1;
            phone.lent = 0;
            say("phone: takes the screen");
            phone_reports(1);
            stream_of_the_phone(1);
            break;
        case DUE_LOSES:
            if (phone.has_screen || phone.lent) say("phone: lets the car have the screen");
            phone.has_screen = phone.lent = 0;
            stream_of_the_phone(0);
            phone_reports(2);
            break;
        case DUE_LENDS:
            if (phone.has_screen) {
                phone.has_screen = 0;
                phone.lent = 1;
                ring.held = 1; /* it draws nothing while its screen is lent; the stream is not taken down */
                say("phone: lends the car its screen, and draws nothing meanwhile");
            }
            phone_reports(2);
            break;
        case DUE_BACK:
            if (phone.lent) {
                phone.lent = 0;
                phone.has_screen = 1;
                ring.held = 0;
                say("phone: has its screen back, and draws again");
                phone_reports(1);
            } else {
                phone_reports(2);
            }
            break;
        }
        car_exit();
    }
}

/* ---- a hand that uses the made-up decoder, the graphics library and Qt's hook (so that their own rules have tests) ---- */
static struct {
    OmxComponent *c;
    OmxHead *in[OMX_MOST], *out[OMX_MOST];
    u32 ins, outs, version, hand;
    QtSlot slot;
} by_hand;

static u32 by_hand_event(OmxComponent *c, void *mine, u32 event, u32 first, u32 second, void *more)
{
    (void)c;
    (void)mine;
    (void)more;
    say("try %u: omx: the decoder says the event %u: %x, %x", by_hand.hand, event, first, second);
    return 0;
}

static u32 by_hand_emptied(OmxComponent *c, void *mine, OmxHead *head)
{
    (void)c;
    (void)mine;
    (void)head;
    say("try %u: omx: the decoder hands a buffer of input back", by_hand.hand);
    return 0;
}

static u32 by_hand_filled(OmxComponent *c, void *mine, OmxHead *head)
{
    const u8 *d = head->data + head->offset;
    (void)c;
    (void)mine;
    say("try %u: omx: the decoder hands a buffer for output back: %u bytes from %u, the mark read from it %08x, the two words %08x and %08x", by_hand.hand,
        head->filled, head->offset, head->filled >= 4 ? (u32)d[0] | (u32)(u8)(d[1] - 7) << 8 | (u32)(u8)(d[2] - 14) << 16 | (u32)(u8)(d[3] - 21) << 24 : 0,
        head->time_low, head->time_high);
    return 0;
}

static u32 by_hand_called(u32 why, void *handed, void *receiver, void **arguments, void *answer)
{
    (void)handed;
    (void)receiver;
    (void)arguments;
    (void)answer;
    say("try %u: qt: Qt calls the hand's function with %u", by_hand.hand, why);
    return 0;
}

static int try_parts(const Try *t)
{
    static void *answers[3] = {(void *)(uptr)by_hand_event, (void *)(uptr)by_hand_emptied, (void *)(uptr)by_hand_filled};
    const wch *verb = t->count >= 2 ? t->word[1] : L"";
    u32 answer = 0, i, k;
    by_hand.hand = (u32)t->hand;
    if (is(t->word[0], L"omx")) {
        void *library = rt_library((const wch *)L"libomxr_core.dll");
        OmxComponent *c = by_hand.c;
        if (!library) {
            say("try %d: omx %w: the library IS NOT THERE", t->hand, verb);
        } else if (is(verb, L"begin") || is(verb, L"end")) {
            answer = ((u32 (*)(void))(uptr)rt_symbol(library, is(verb, L"begin") ? "OMX_Init" : "OMX_Deinit"))();
        } else if (is(verb, L"handle")) {
            answer = ((u32 (*)(OmxComponent **, const char *, void *, void **))(uptr)rt_symbol(library, "OMX_GetHandle"))(
                &by_hand.c, t->count >= 3 ? "OMX.SOME.OTHER" : "OMX.RENESAS.VIDEO.DECODER.H264", NULL, answers);
            by_hand.ins = by_hand.outs = 0;
        } else if (!c) {
            say("try %d: omx %w: the hand has no decoder", t->hand, verb);
            return 1;
        } else if (is(verb, L"let-go")) {
            answer = ((u32 (*)(OmxComponent *))(uptr)rt_symbol(library, "OMX_FreeHandle"))(c);
        } else if (is(verb, L"size") && t->count >= 4) {
            /* As src/decode.c does it: each structure asked for, changed, set. "size W H stale": with a version word of the hand's own. */
            u32 ports[4] = {16, 0, 0, 0}, d[24], f[7], two[4];
            c->get(c, 0x01000004u, ports);
            by_hand.version = ports[1];
            for (k = 0; k < 2 && !answer; k++) {
                memset(d, 0, sizeof d);
                d[0] = sizeof d;
                d[2] = ports[3] + k;
                c->get(c, 0x02000001u, d);
                d[12] = word_number(t->word[2], 0);
                d[13] = word_number(t->word[3], 0);
                if (k) d[20] = OMX_TWO_PLANES;
                if (t->count >= 5) d[1] = 0x12345;
                answer = c->set(c, 0x02000001u, d);
            }
            memset(f, 0, sizeof f);
            f[0] = sizeof f;
            f[2] = ports[3] + 1;
            c->get(c, 0x06000001u, f);
            f[5] = OMX_TWO_PLANES;
            if (!answer) answer = c->set(c, 0x06000001u, f);
            for (k = 0; k < 2 && !answer; k++) {
                two[0] = 16;
                two[1] = 0;
                two[2] = ports[3] + k;
                c->get(c, k ? 0x7F004000u : 0x7F005000u, two);
                two[3] = 0;
                c->set(c, k ? 0x7F004000u : 0x7F005000u, two);
            }
        } else if (is(verb, L"state") && t->count >= 3) {
            answer = c->command(c, 0, word_number(t->word[2], 0), NULL);
        } else if (is(verb, L"is")) {
            c->state(c, &answer);
        } else if (is(verb, L"buffers")) {
            /* "buffers": as many as each port says, as large as it says. "buffers more": one more than the output has. */
            u32 ports[4] = {16, 0, 0, 0};
            c->get(c, 0x01000004u, ports);
            for (k = 0; k < 2 && !answer; k++) {
                u32 d[24], wanted;
                memset(d, 0, sizeof d);
                d[0] = sizeof d;
                d[2] = ports[3] + k;
                c->get(c, 0x02000001u, d);
                wanted = d[4] + (k && t->count >= 3 ? 1u : 0u);
                for (i = 0; i < wanted && !answer && i < OMX_MOST; i++) {
                    OmxHead *head = NULL;
                    answer = c->buffer(c, &head, ports[3] + k, NULL, d[6]);
                    if (!answer && k) by_hand.out[by_hand.outs++] = head;
                    else if (!answer) by_hand.in[by_hand.ins++] = head;
                }
            }
        } else if (is(verb, L"free")) {
            for (i = 0; i < by_hand.ins; i++) answer |= c->free_buffer(c, by_hand.in[i]->input_port, by_hand.in[i]);
            for (i = 0; i < by_hand.outs; i++) answer |= c->free_buffer(c, by_hand.out[i]->output_port, by_hand.out[i]);
            by_hand.ins = by_hand.outs = 0;
        } else if (is(verb, L"output")) {
            for (i = 0; i < by_hand.outs && !answer; i++) answer = c->fill_output(c, by_hand.out[i]);
        } else if (is(verb, L"input") && t->count >= 3 && by_hand.ins) {
            /* "input key|next|bare|part|twice": a picture that needs nothing before it; one that builds on it; one with no
             * start code in front; one without the mark of its end; the same buffer handed over twice. */
            static const u8 key[] = {0, 0, 0, 1, 0x67, 1, 2, 3, 0, 0, 0, 1, 0x68, 4, 0, 0, 0, 1, 0x65, 0x88, 9, 9}, next[] = {0, 0, 0, 1, 0x41, 0x88, 7, 7, 7};
            OmxHead *h = by_hand.in[0];
            const u8 *from = is(t->word[2], L"next") ? next : key;
            u32 n = from == key ? (u32)sizeof key : (u32)sizeof next, skip = is(t->word[2], L"bare") ? 4 : 0;
            memcpy(h->data, from + skip, n - skip);
            h->filled = n - skip;
            h->offset = 0;
            h->time_low = from == key ? 0x01F78A40u : 5; /* the eight bytes in front of a picture are no time that goes up: handed back as they came */
            h->time_high = from == key ? 7 : 0;
            h->flags = is(t->word[2], L"part") ? 0 : OMX_END_OF_PICTURE;
            omx_hand_is_at_it = is(t->word[2], L"twice");
            answer = c->take_input(c, h);
            if (is(t->word[2], L"twice")) answer = c->take_input(c, h);
            omx_hand_is_at_it = 0;
        } else {
            say("try %d: omx %w: the hand does not know that", t->hand, verb);
            return 1;
        }
        say("try %d: omx %w: %08x", t->hand, verb, answer);
        return 1;
    }
    if (is(t->word[0], L"gl") && t->count >= 3) {
        /* "gl name NAME": the library asked for a function. "gl call NAME": and the function called, with nothing. */
        void *library = rt_library((const wch *)L"libGLESv2.dll"), *found;
        char name[80];
        utf8_from_wide(name, (i32)sizeof name, t->word[2]);
        found = library ? rt_symbol(library, name) : NULL;
        say("try %d: gl %w %w: the library %s, the function %s", t->hand, verb, t->word[2], library ? "is there" : "IS NOT THERE", found ? "is there" : "is not");
        if (found && is(verb, L"call")) say("try %d: gl call: it answers %x", t->hand, ((u32 (*)(void))(uptr)found)());
        return 1;
    }
    if (is(t->word[0], L"qt") && t->count >= 2) {
        /* "qt update": a new frame asked for from the hand's thread. "qt tie [signal|class|sender|form]": the tying, with one
         * of its nine words wrong. */
        static void *signal[2], *other[2];
        void *core = rt_library((const wch *)L"Qt5Core.dll"), *quick = rt_library((const wch *)L"Qt5Quick.dll");
        void *tie = core ? rt_symbol(core, "?connectImpl@QObject@@CA?AVConnection@QMetaObject@@PBV1@PAPAX01PAVQSlotObjectBase@QtPrivate@@W4ConnectionType@Qt@@PBHPBU3@@Z") : NULL;
        void *drawn = quick ? rt_symbol(quick, "?afterRendering@QQuickWindow@@QAAXXZ") : NULL, *class_of = quick ? rt_symbol(quick, "?staticMetaObject@QQuickWindow@@2UQMetaObject@@B") : NULL;
        void *update = quick ? rt_symbol(quick, "?update@QQuickWindow@@QAAXXZ") : NULL;
        const wch *wrong = t->count >= 3 ? t->word[2] : L"";
        u32 out[2] = {0, 0};
        if (is(verb, L"update") && update) {
            ((void (*)(void *))(uptr)update)(q_hook.view);
            say("try %d: qt update: asked", t->hand);
        } else if (is(verb, L"tie") && tie && drawn && class_of) {
            signal[0] = drawn;
            signal[1] = NULL;
            other[0] = drawn;
            other[1] = drawn;
            by_hand.slot.held = is(wrong, L"form") ? 2 : 1;
            by_hand.slot.function = (void *)(uptr)by_hand_called;
            ((void *(*)(u32 *, const void *, void **, const void *, void **, void *, uptr, const i32 *, const void *))(uptr)tie)(
                out, is(wrong, L"sender") ? (const void *)&by_hand : q_hook.view, is(wrong, L"signal") ? other : signal, q_hook.view, NULL, &by_hand.slot, 1, NULL,
                is(wrong, L"class") ? (const void *)&by_hand : class_of);
            say("try %d: qt tie %w: the answer is %s", t->hand, wrong, out[0] ? "a tie" : "nought");
        } else {
            say("try %d: qt %w: Qt, or the function for it, is not there", t->hand, verb);
        }
        return 1;
    }
    return 0;
}

static void try_more(const Try *t, int *known)
{
    if (try_parts(t)) {
        *known = 1;
        return;
    }
    if (is(t->word[0], L"ipi") && t->count >= 2) {
        /* The car's library for touches, used as src/touch.c uses it: looked up by its name and its three names. */
        static u8 room[2048];
        void *library = rt_library((const wch *)L"IPILib.dll");
        void *notice = library ? rt_symbol(library, ipi_names[0].name) : NULL, *one = library ? rt_symbol(library, ipi_names[1].name) : NULL;
        void *make = library ? rt_symbol(library, ipi_names[2].name) : NULL;
        *known = 1;
        if (is(t->word[1], L"look")) {
            say("try %d: ipi look: the library %s; the notice %s, the one object's function %s, the making %s", t->hand, library ? "is there" : "IS NOT THERE",
                notice ? "is there" : "is not", one ? "is there" : "is not", make ? "is there" : "is not");
        } else if (is(t->word[1], L"one") && one) {
            say("try %d: ipi one: %s", t->hand, ((void *(*)(void))(uptr)one)() ? "the program has the library's one object" : "the program has none");
        } else if (is(t->word[1], L"make") && make) {
            ((void (*)(void *))(uptr)make)(room);
            say("try %d: ipi make: done", t->hand);
        } else if (is(t->word[1], L"notice") && notice && t->count >= 4) {
            /* "ipi notice N T [COUNT]": as src/touch.c gives it, one finger; COUNT is another count of fingers than one */
            u32 fingers[4] = {word_number(t->word[2], 1), 0, 0, 0}, count = t->count >= 5 ? word_number(t->word[4], 1) : 1, answer;
            say("try %d: ipi notice: finger %u, time %u", t->hand, fingers[0], word_number(t->word[3], 0));
            answer = ((u32 (*)(u32, const u32 *, u32))(uptr)notice)(count, fingers, word_number(t->word[3], 0));
            say("try %d: ipi notice: the library answers %u", t->hand, answer);
        } else {
            say("try %d: ipi %w: the library has no function for it", t->hand, t->word[1]);
        }
        return;
    }
    if (is(t->word[0], L"notice") && t->count >= 3) {
        u32 finger = word_number(t->word[1], 1);
        phone_program_notice(1, &finger, word_number(t->word[2], 0));
        say("try %d: notice: finger %u, time %u", t->hand, finger, word_number(t->word[2], 0));
        *known = 1;
    }
}

static void wide_into(Thing *x, u32 at, const wch *text)
{
    i32 i;
    for (i = 0; text[i] && i < 63; i++) m_bytes(x, at + 2 * (u32)i, &text[i], 2);
}

/* The call system is made: the table of servers, and for each server its queue, the queue's lock and its two events;
 * the events of the whole unit; and the phone program at its row. Before any thread of the car's runs. */
static void begin_more(void)
{
    static const wch table_names[2][32] = {{'U', 'I', '_', 'F', 'U', 'N', 'C', 'D', 'B', '_', 'S', 'H', 'A', 'R', 'E', 'D', 'I', 'N', 'F', 'O', '_', 'M', 'E', 'M', 'O', 'R', 'Y', 0},
                                           {'U', 'I', '_', 'F', 'U', 'N', 'C', 'D', 'B', '_', 'S', 'H', 'A', 'R', 'E', 'D', 'I', 'N', 'F', 'O', '_', 'S', 'Y', 'N', 'C', 0}};
    wch name[80];
    Thing *table;
    i32 i, t;
    if (!pp.there) return;
    if (!servers_given && server_count < 26) server_count = 26; /* as many as the car had in test T-0016 */
    if (server_count < pp.row + 1) server_count = pp.row + 1;
    if (!program_of(pp.id)) stop("standin.txt: the phone program's line names a program that no \"program\" line makes");
    table_memory = thing_made_up(THING_MEMORY, table_names[0]);
    thing_memory(table_memory, TABLE_WHOLE, WATCH_ALL);
    t = thing_made_up(THING_LOCK, table_names[1]);
    things[t].guards = table_memory;
    table = &things[table_memory];
    m_put(table, 0, TABLE_WHOLE - 4);
    m_put(table, TABLE_COUNT, (u32)server_count);
    wfmt(name, countof(name), "UI_FUNCDB_CLIENT_FUNCWAIT_NAME");
    answer_event = thing_made_up(THING_EVENT, name);
    wfmt(name, countof(name), "UI_FUNCDB_CLIENT_EVENTWAIT_NAME");
    thing_made_up(THING_EVENT, name);
    wfmt(name, countof(name), "UI_FUNCDB_QUEUE_EVENT");
    t = thing_made_up(THING_MEMORY, name);
    thing_memory(t, 0x40014, WATCH_ALL);
    m_put(&things[t], 0, 0x40010);
    m_put(&things[t], 4, 0x40000);
    wfmt(name, countof(name), "UI_FUNCDB_QUEUE_SYNC_EVENT");
    things[thing_made_up(THING_LOCK, name)].guards = t;
    for (i = 1; i <= 7; i++) {
        wfmt(name, countof(name), "UI_FUNCDB_SERVER_FLIPWAIT_%02d", i);
        things[thing_made_up(THING_EVENT, name)].manual = 1;
    }
    for (i = 0; i < server_count; i++) {
        Server *s = &servers[i];
        s->row = i;
        if (!s->there) {
            /* A server no line says more of: made up, of a made-up process. */
            s->there = 1;
            wfmt(s->name, countof(s->name), "SERVER%02d", i);
            s->process = 0x0E000000u + (u32)i * 0x10000u + 2u;
            s->urgency = URGENCY_USUAL;
        }
        if (i == pp.row) {
            s->phone = 1;
            s->process = pp.id;
            s->urgency = pp.urgency;
            s->place = 0x1E; /* the phone program's place in the home screen's list: its functions are 0x1E0000 and up */
            wfmt(s->name, countof(s->name), "DIPO");
        } else if (!s->place) {
            s->place = 0x40u + (u32)i;
        }
        wfmt(s->wake_name, countof(s->wake_name), "EVHANDLER_EVNAME_%w.EXE", s->name);
        wide_into(table, TABLE_NAMES + 128u * (u32)i, s->name);
        wide_into(table, TABLE_WAKES + 128u * (u32)i, s->wake_name);
        m_put(table, TABLE_PROCESSES + 4u * (u32)i, s->process);
        wfmt(name, countof(name), "UI_FUNCDB_QUEUE_FUNCTION_%02d", i);
        s->queue = thing_made_up(THING_MEMORY, name);
        thing_memory(s->queue, Q_WHOLE, i == pp.row ? WATCH_QUEUE : WATCH_ALL);
        m_put(&things[s->queue], Q_SIZE, Q_WHOLE - 4);
        m_put(&things[s->queue], Q_ROOM, Q_ROOM_IS);
        /* At rest, as copies from the car show the phone program's queue (visit T-0017): the last thing in it is the end of
         * the home screen's last round, which the server has taken out: put 4, got 4, the state nought, and 8000 as the
         * first word of data. (A "put" line of the description says otherwise where a test wants it.) */
        m_put(&things[s->queue], Q_PUT, 4);
        m_put(&things[s->queue], Q_GOT, 4);
        m_put(&things[s->queue], Q_DATA, 0x8000u);
        wfmt(name, countof(name), "UI_FUNCDB_QUEUE_SYNC_FUNCTION_%02d", i);
        s->lock = thing_made_up(THING_LOCK, name);
        things[s->lock].guards = s->queue;
        wfmt(name, countof(name), "UI_FUNCDB_SERVER_FUNCWAIT_%02d", i);
        s->own_event = thing_made_up(THING_EVENT, name);
        s->wake_event = thing_made_up(THING_EVENT, s->wake_name);
    }
    pp.heap_next = pp.heap;
}

/* What the made-up phone is at the start, from what the phone program's memory says: a session that runs already, who
 * has the screen, and what it was told. After the "put" lines, before any thread of the car's runs. */
static void begin_last(void)
{
    uptr screen, client, numbers, record;
    u32 session, owner;
    if (!pp.there) return;
    screen = pw(PHONE_SCREEN);
    client = pw(PHONE_CLIENT);
    numbers = client ? pw(client + 0x3C) : 0;
    record = first_record();
    session = pw(PHONE_SESSION);
    owner = screen ? pw(screen + PHONE_SCREEN_OWNER) : 0;
    if (session >= 2 && session <= 4) {
        phone.turn = 1;
        phone.connected = 1;
        if (record) {
            phone.features = pw(record + 0x0C);
            phone.fps = pw(record + 0x10);
            phone.w = pw(record + 0x18);
            phone.h = pw(record + 0x1C);
            phone.mw = pw(record + 0x20);
            phone.mh = pw(record + 0x24);
        } else if (numbers) {
            phone.w = pw(numbers + 0x60);
            phone.h = pw(numbers + 0x64);
        }
        phone.has_screen = owner == 3 || owner == 4;
        say("phone: is there from the start: the session word is %u, it was told %u by %u, and %s has the screen", session, phone.w, phone.h,
            phone.has_screen ? "the phone" : "the car");
        if (session == 2) due_in(phone.step_told, DUE_TOLD, 0);
        if (session == 3) due_in(phone.step_connected, DUE_CONNECTED, 0);
        if (session == 4 && phone.has_screen) stream_of_the_phone(1);
    }
    if (home.there) {
        home.wake = real.CreateEventW(NULL, 0, 0, NULL);
        car_thread(home_thread, NULL, home.urgency);
    }
    if (pp.waits) {
        /* The entry that stands answered is its caller's own. The phone program's function took the word out and made put
         * and got nought; the number is plain nought when the program under test called (an earlier life of it), and
         * carries the phone program's place in its upper half when the home screen did. */
        m_put(&things[servers[pp.row].queue], Q_PUT, 0);
        m_put(&things[servers[pp.row].queue], Q_GOT, 0);
        m_put(&things[servers[pp.row].queue], Q_DATA, pp.waits == 1 ? 0 : servers[pp.row].place << 16);
    }
    if (pp.waits == 1) {
        caller.open = 1; /* the call an earlier life of the program left open: the state in the queue is its own */
        servers[pp.row].called_by = BY_PROGRAM;
    }
    car_thread(pp_thread, NULL, pp.urgency);
    {
        i32 i;
        for (i = 0; i < server_count; i++)
            if (servers[i].named && !servers[i].phone && !servers[i].started) {
                servers[i].started = 1;
                car_thread(server_thread, &servers[i], servers[i].urgency);
            }
    }
}

/* What the program set in motion with its last steps is given a moment to arrive, before it is said what it left behind. */
static void ending_first(void)
{
    u32 waited;
    if (!pp.there) return;
    for (waited = 0; waited < 300 && servers[pp.row].sits == BY_PROGRAM && !caller.open && !caller.owes; waited++) real.Sleep(1);
}

/* Under the car's lock. */
static void ending_more(void)
{
    Server *s;
    u32 state;
    if (!pp.there) return;
    s = &servers[pp.row];
    state = q_get(s, Q_STATE);
    if (caller.open) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: the phone program was left with a call of the program's in its queue when the program ended: the state is %u%s", state,
            s->sits == BY_PROGRAM ? ", and its event thread waits on its own event with no time limit: nothing it is told is handled" : "");
    } else if (caller.owes) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: the phone program was left waiting when the program ended: after its call the program did not set the phone program's event again%s",
            s->sits == BY_PROGRAM ? "" : " (a call of the home screen's has let it go since)");
    } else if (s->sits == BY_PROGRAM) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: the phone program's event thread still sat in its wait after a call of the program's when the program ended");
    }
    say("phone-program: handled %u words of the home screen's; asked the phone for its screen %u times; asked the home screen for the car's own phone page %u times, "
        "to leave it %u times, for the video's set-up %u times",
        pp.words, pp.asked_phone, pp.asked_page, pp.asked_leave, pp.asked_setup);
    say("server %d (%w): served %u calls, with %u errors; the state of its queue is %u%s", s->row, s->name, s->served, s->errors, state,
        s->sits ? "; its event thread sits in its wait after a call" : "");
    if (caller.calls) say("caller: the program made %u calls", caller.calls);
    if (home.there)
        say("home: %u of its calls were answered; it lost %u words; it gave up %u calls, %u of them because another server's answer let it through", home.answered,
            home.lost, home.gave_up, home.early);
    if (phone.there) say("phone: connected %u times; was asked for its screen %u times; was sent %u touches", phone.connected, phone.asked, pp.sent_touches);
}

static int car_line_more(wch **word, i32 count)
{
    const wch *const *w = (const wch *const *)word;
    i32 i;
    if (is(word[0], L"phone-program") && count >= 2) {
        pp.there = 1;
        pp.id = (u32)number(word[1], 16);
        pp.row = (i32)line_number(w, count, L"row", 18);
        pp.urgency = line_number(w, count, L"urgency", URGENCY_USUAL);
        pp.waits = line_has(w, count, L"waits") ? 1 : line_has(w, count, L"sits") ? 2 : 0;
        for (i = 2; i + 2 < count; i++)
            if (is(word[i], L"heap")) {
                pp.heap = (uptr)number(word[i + 1], 16);
                pp.heap_end = (uptr)number(word[i + 2], 16);
            }
        if (pp.row < 0 || pp.row >= SERVERS_MOST) stop("standin.txt: the phone program's row in the table of servers is 0 to 39");
        car_wanted = 1;
    } else if (is(word[0], L"refuses") && count >= 2 && is(word[1], L"urgency")) {
        urgency_refused = 1;
    } else if (is(word[0], L"servers") && count >= 2) {
        server_count = (i32)number(word[1], 10);
        servers_given = 1;
        if (server_count < 1 || server_count > SERVERS_MOST) stop("standin.txt: the table of servers has 1 to 40 rows");
    } else if (is(word[0], L"server") && count >= 4) {
        /* server ROW NAME PROCESS [slow MS] [urgency U]: one row of the table that is not the phone program's */
        i32 row = (i32)number(word[1], 10);
        if (row < 0 || row >= SERVERS_MOST) stop("standin.txt: a server's row is 0 to 39");
        servers[row].there = 1;
        servers[row].named = 1;
        wstr_copy(servers[row].name, countof(servers[row].name), word[2]);
        servers[row].process = (u32)number(word[3], 16);
        servers[row].slow = line_number(w + 4, count - 4, L"slow", 0); /* behind its name and its process: a server may be named anything */
        servers[row].urgency = line_number(w + 4, count - 4, L"urgency", URGENCY_USUAL);
        if (server_count < row + 1) server_count = row + 1;
    } else if (is(word[0], L"home")) {
        home.there = 1;
        home.urgency = line_number(w, count, L"urgency", URGENCY_USUAL);
        home.patience = line_number(w, count, L"patience", 1000);
        for (i = 1; i + 2 < count; i++)
            if (is(word[i], L"gaps")) {
                home.gap_a = (u32)number(word[i + 1], 10);
                home.gap_b = (u32)number(word[i + 2], 10);
            }
    } else if (is(word[0], L"phone")) {
        phone.there = 1;
        phone.deaf = line_has(w, count, L"deaf");
        phone.after = line_number(w, count, L"after", 40);
        phone.speech = line_number(w, count, L"speech", 0);
        for (i = 1; i + 3 < count; i++)
            if (is(word[i], L"steps")) {
                phone.step_told = (u32)number(word[i + 1], 10);
                phone.step_connected = (u32)number(word[i + 2], 10);
                phone.step_first = (u32)number(word[i + 3], 10);
            }
    } else if (is(word[0], L"car-with-face")) {
        car_with_the_face = 1;
        car_wanted = 1;
    } else if (is(word[0], L"decoder")) {
        omx.there = 1;
        omx.in_count = line_number(w, count, L"in", 2);
        omx.out_count = line_number(w, count, L"out", 3);
        omx.in_bytes = line_number(w, count, L"in-bytes", 0x100000);
        omx.line_more = line_number(w, count, L"line-more", 0);
        omx.rows_more = line_number(w, count, L"rows-more", 0) & ~1u;
        omx.offset = line_number(w, count, L"offset", 0);
        omx.later = line_number(w, count, L"later", 0);
        omx.slow = line_number(w, count, L"slow", 0);
        omx.first_port = line_number(w, count, L"first-port", 0);
        omx.refuses = line_has(w, count, L"refuses");
        omx.refuses_order = line_has(w, count, L"refuses-order");
        omx.stuck = line_has(w, count, L"stuck");
        omx.fault_at = line_number(w, count, L"fault-at", 0);
        omx.fault_out = line_number(w, count, L"fault-out", 0);
        omx.slow_read = line_number(w, count, L"slow-read", 0);
        omx.back_later = line_number(w, count, L"back-later", 0);
        for (i = 1; i + 2 < count; i++)
            if (is(word[i], L"error-at")) {
                omx.error_at = (u32)number(word[i + 1], 10);
                omx.error_code = (u32)number(word[i + 2], 16);
            }
        if (!omx.in_count || omx.in_count > OMX_MOST || !omx.out_count || omx.out_count > OMX_MOST || !omx.in_bytes)
            stop("standin.txt: the decoder has from one to eight buffers on each side");
    } else if (is(word[0], L"decoder-lacks") && count >= 2 && omx.lacks_count < countof(omx.lacks)) {
        omx.lacks[omx.lacks_count++] = word[1];
    } else if (is(word[0], L"graphics")) {
        gl.there = 1;
        gl.errors_before = line_number(w, count, L"errors", 0);
        gl.no_pictures = line_has(w, count, L"no-pictures");
        gl.refuses_link = line_has(w, count, L"refuses-link");
        gl.corners_on = line_has(w, count, L"corners-on");
        gl.fault_at = line_number(w, count, L"fault-at", 0);
        for (i = 1; i + 1 < count; i++) {
            if (is(word[i], L"refuses-part")) gl.refuses_part = word[i + 1];
            if (is(word[i], L"surface") && i + 2 < count) {
                gl.surface_w = (u32)number(word[i + 1], 10);
                gl.surface_h = (u32)number(word[i + 2], 10);
            }
        }
    } else if (is(word[0], L"graphics-lacks") && count >= 2 && gl.lacks_count < countof(gl.lacks)) {
        gl.lacks[gl.lacks_count++] = word[1];
    } else if (is(word[0], L"qt-refuses-tie")) {
        q_hook.refuses = 1;
    } else if (is(word[0], L"qt-frame-ms") && count >= 2) {
        q_hook.frame_ms = (u32)number(word[1], 10);
    } else if (is(word[0], L"touch-library")) {
        ipi.there = 1;
        ipi.answers = line_number(w, count, L"answers", 0);
        ipi.has_one = line_has(w, count, L"has-one");
        ipi.faults = line_has(w, count, L"faults");
        if (ipi.has_one) ipi.object = ipi_of_the_car; /* as in a program of the car's own kind, which has the object from its start */
    } else if (is(word[0], L"touch-lacks") && count >= 2 && ipi.lacks_count < countof(ipi.lacks)) {
        ipi.lacks[ipi.lacks_count++] = word[1];
    } else if (is(word[0], L"when") && count >= 4 && happening_count < countof(happenings)) {
        /* when MOMENT [N] WHO WHAT ...: at the N-th time (the first if no number stands there) the program's own call comes to that moment */
        Happening *h = &happenings[happening_count++];
        i32 from = 2;
        memset(h, 0, sizeof *h);
        h->moment = -1;
        for (i = 0; i < MOMENT_COUNT; i++)
            if (is(word[1], moment_words[i])) h->moment = i;
        if (h->moment < 0) stop("standin.txt: a moment of the program's own call is lock, called or answered");
        h->nth = 1;
        if (word[2][0] >= '0' && word[2][0] <= '9') {
            h->nth = (u32)number(word[2], 10);
            from = 3;
        }
        for (i = from; i < count && i - from < countof(h->word); i++) h->word[i - from] = word[i];
        h->count = count - from;
        if (is(h->word[0], L"phone")) phone.there = 1;
        car_wanted = 1;
    } else {
        return 0;
    }
    return 1;
}

/* ---- the made-up car begins, and what the program leaves behind in it ---- */

/* Is that word on the program's own start line, as a word of its own? */
static int line_says(const wch *word)
{
    const wch *p = rt_cmdline;
    i32 n = wstr_len(word), i;
    for (; *p; p++) {
        if (p != rt_cmdline && p[-1] != ' ') continue;
        for (i = 0; i < n && p[i] == word[i]; i++) {
        }
        if (i == n && (!p[n] || p[n] == ' ')) return 1;
    }
    return 0;
}

/* The made-up car lives in one copy of the program for each made-up unit: the first that was started to do work. It is
 * told apart by a mark of this PC with the made-up unit's tag in its name, kept until that copy ends. */
static int car_claimed(void)
{
    wch name[64];
    HANDLE mark;
    if (!(line_says(L"--job") || line_says(L"--work") || car_with_the_face) || line_says(L"--fault") || line_says(L"--target") || !pc_mutex) return 0;
    wfmt(name, countof(name), "ridge-made-up-car-%08x", unit_tag);
    real.SetLastError(0);
    mark = pc_mutex(NULL, 0, name);
    return mark && real.GetLastError() != ERROR_WAS_THERE;
}

typedef struct { int kind; const wch *name; u32 size; int left, manual, set; } NamedLine; /* "named" */
static NamedLine named_lines[64];
static i32 named_count;
typedef struct { const wch *name; u32 at; const wch *numbers; } PutLine; /* "put" */
static PutLine put_lines[64];
static i32 put_count;

static i32 thing_made_up(int kind, const wch *name)
{
    i32 t = thing_named(name);
    if (t >= 0 && things[t].kind != kind) stop("standin.txt: one name is given to two kinds of thing");
    return t >= 0 ? t : thing_new(kind, name);
}

static void ring_make(void)
{
    Thing *x;
    ring.memory = thing_made_up(THING_MEMORY, ring_names[0]);
    ring.lock = thing_made_up(THING_LOCK, ring_names[1]);
    ring.event = thing_made_up(THING_EVENT, ring_names[2]);
    x = &things[ring.memory];
    thing_memory(ring.memory, RING_WHOLE, WATCH_RING);
    things[ring.lock].guards = ring.memory;
    m_put(x, 0, RING_MARK);
    m_put(x, RING_READERS, ring.readers);
}

/* The hands of those numbers begin. A hand is a thread of the program's as far as this file can tell: it is not noted
 * as one of the car's. */
static void hands_begin(i32 from, i32 to)
{
    i32 i, k;
    for (k = from; k <= to; k++)
        for (i = 0; i < try_count; i++)
            if (tries[i].hand == k) {
                u32 id = 0;
                HANDLE made = real.CreateThread(NULL, 0, hand_thread, (void *)(uptr)k, 0, &id);
                if (made) real.CloseHandle(made);
                break;
            }
}

static void car_begin(void)
{
    void *kernel = rt_library((const wch *)L"kernel32.dll"), *timers;
    i32 i, k;
    pc_mapping = (HANDLE (*)(HANDLE, void *, u32, u32, u32, const wch *))rt_symbol(kernel, "CreateFileMappingW");
    pc_view = (void *(*)(HANDLE, u32, u32, u32, uptr))rt_symbol(kernel, "MapViewOfFile");
    pc_unview = (i32 (*)(const void *))rt_symbol(kernel, "UnmapViewOfFile");
    pc_mutex = (HANDLE (*)(void *, i32, const wch *))rt_symbol(kernel, "CreateMutexW");
    pc_unlock = (i32 (*)(HANDLE))rt_symbol(kernel, "ReleaseMutex");
    pc_set = (i32 (*)(HANDLE))rt_symbol(kernel, "SetEvent");
    pc_reset = (i32 (*)(HANDLE))rt_symbol(kernel, "ResetEvent");
    pc_pulse = (i32 (*)(HANDLE))rt_symbol(kernel, "PulseEvent");
    pc_thread_number = (u32 (*)(HANDLE))rt_symbol(kernel, "GetThreadId");
    pc_count = (i32 (*)(i64 *))rt_symbol(kernel, "QueryPerformanceCounter");
    pc_count_rate = (i32 (*)(i64 *))rt_symbol(kernel, "QueryPerformanceFrequency");
    pc_tell_of_faults = (void *(*)(u32, i32 (*)(FAULT_INFO *)))rt_symbol(kernel, "AddVectoredExceptionHandler");
    if (!car_wanted) return;
    /* A PC's clock for waiting goes in steps of some fifteen milliseconds unless it is asked for finer ones. */
    timers = rt_library((const wch *)L"winmm.dll");
    if (timers) {
        u32 (*finer)(u32) = (u32 (*)(u32))rt_symbol(timers, "timeBeginPeriod");
        if (finer) finer(1);
    }
    if (pc_count_rate) pc_count_rate(&car_rate);
    if (pc_count) pc_count(&car_began);
    car_began_ticks = real.GetTickCount();
    car_here = car_claimed();
    if (!car_here) {
        /* Another copy of the program has the made-up car, or this copy was not started to do work: here the car's named
         * things do not exist and nothing of the car's moves. The hands 5 to 8 are this kind of copy's. */
        hands_begin(5, 8);
        return;
    }

    if (ring.there) ring_make();
    begin_more();
    for (i = 0; i < named_count; i++) {
        const NamedLine *line = &named_lines[i];
        i32 t = thing_named(line->name);
        if (t >= 0 && things[t].kind != line->kind) stop("standin.txt: one name is given to two kinds of thing");
        if (t < 0) {
            t = thing_new(line->kind, line->name);
            if (line->kind == THING_MEMORY) thing_memory(t, line->size ? line->size : 0x1000, WATCH_NONE);
        }
        if (line->kind == THING_LOCK && line->left) things[t].left = 1;
        if (line->kind == THING_EVENT) {
            things[t].manual = line->manual;
            things[t].set = line->set;
        }
    }
    for (i = 0; i < put_count; i++) {
        i32 t = thing_named(put_lines[i].name);
        const wch *q = put_lines[i].numbers;
        u32 at = put_lines[i].at, value = 0;
        if (t < 0 || things[t].kind != THING_MEMORY) stop("standin.txt: a \"put\" line names a piece of shared memory that no line makes");
        while (*q && at + 4 <= things[t].size) {
            q = numbers_next(q, &value);
            m_put(&things[t], at, value);
            at += 4;
            if (*q != ',') break;
            q++;
        }
    }
    for (k = 0; k < shared_count; k++) {
        if (!shared_pieces[k].is) continue;
        shared_pieces[k].thing = thing_named(shared_pieces[k].is);
        if (shared_pieces[k].thing < 0 || things[shared_pieces[k].thing].kind != THING_MEMORY)
            stop("standin.txt: a \"mapped\" line says it is a named piece of shared memory that no line makes");
    }
    for (i = 0; i < own_count; i++) {
        u32 size = 0;
        own_bytes(owns[i].name, &size); /* there before the program asks, as when another copy of the program has made it */
    }
    begin_last();

    car_thread(clock_thread, NULL, URGENCY_USUAL);
    if (ring.there) car_thread(writer_thread, NULL, URGENCY_USUAL);
    if (ring.there && player.there) car_thread(player_thread, NULL, player.urgency);
    for (i = 0; i < holding_count; i++) car_thread(holding_thread, &holdings[i], URGENCY_USUAL);
    hands_begin(1, 4); /* the hands 1 to 4 are the hands of the copy that has the car */
    say("unit: the made-up car's own programs live with this copy of the program");
}

static volatile i32 car_ended;

/* The program ends. What it must not leave behind in the car is said, and what the made-up car's programs counted. */
static void car_ending(void)
{
    i32 i;
    parts_ending();
    if (!car_here || __sync_lock_test_and_set(&car_ended, 1)) return;
    ending_first();
    car_over = 1;
    car_enter();
    for (i = 0; i < thing_count; i++) {
        Thing *x = &things[i];
        if (!x->kind) continue;
        if (x->kind == THING_MEMORY && x->watch) watch_looked(i, LOOK_STEP);
        if (x->made && x->grips) {
            __sync_fetch_and_add(&violations, 1);
            say("VIOLATION: the program still held the %s %w when it ended, which the unit had MADE because the program asked for it by name", thing_words[x->kind],
                x->name);
        } else if (x->kind == THING_LOCK && x->owner && x->by_program) {
            __sync_fetch_and_add(&violations, 1);
            say("VIOLATION: the program still held the lock %w of the car's when it ended", x->name);
        }
    }
    if (ring.there) say("ring: %u pictures were written and %u left out", ring.pictures_written, ring.dropped);
    if (player.there)
        say("player: was handed %u pictures, %u of them large; the ring's event let it through %u times; %u times it found no record at its place", player.handed,
            player.large, player.wakes, player.strays);
    ending_more();
    car_exit();
}

/* A file the test has put beside standin.txt, whole, in memory that is never given back. */
static const u8 *beside(const wch *name, u32 *size)
{
    enum { FILE_MOST = 0x800000 };
    wch there[REAL_CAP];
    HANDLE file;
    u8 *bytes;
    u32 done = 0, total = 0;
    i32 i;
    for (i = 0; name[i]; i++)
        if (name[i] == '\\' || name[i] == '/' || name[i] == ':' || (name[i] == '.' && name[i + 1] == '.'))
            stop("standin.txt: a file is named that is not a plain name in the folder given with --unit");
    wfmt(there, REAL_CAP, "\\\\?\\%w\\%w", unit_folder, name);
    file = real.CreateFileW(there, GENERIC_READ, SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == BAD_HANDLE) stop("standin.txt: a file it names is not in the folder given with --unit");
    bytes = real.VirtualAlloc(NULL, FILE_MOST, MEM_COMMIT_RESERVE, PAGE_READWRITE);
    if (!bytes) stop("no memory for a file that standin.txt names");
    while (total < FILE_MOST && real.ReadFile(file, bytes + total, FILE_MOST - total, &done, NULL) && done) total += done;
    real.CloseHandle(file);
    *size = total;
    return bytes;
}

/* The lines of standin.txt about the made-up car. 1 when the line was one of them. */
static int car_line(wch **word, i32 count)
{
    const wch *const *w = (const wch *const *)word;
    i32 i;
    if (is(word[0], L"bytes") && count >= 4 && blob_count < countof(blobs)) {
        blobs[blob_count].id = (u32)number(word[1], 16);
        blobs[blob_count].from = (uptr)number(word[2], 16);
        blobs[blob_count].bytes = beside(word[3], &blobs[blob_count].size);
        blob_count++;
    } else if (is(word[0], L"place") && count >= 4 && place_count < countof(places)) {
        places[place_count].id = (u32)number(word[1], 16);
        places[place_count].where = word[2];
        places[place_count].size = (u32)number(word[3], 10);
        places[place_count].values = count >= 5 ? word[4] : NULL;
        if (places[place_count].size != 1 && places[place_count].size != 4) stop("standin.txt: a place is one byte or four");
        place_count++;
    } else if (is(word[0], L"named") && count >= 3 && named_count < countof(named_lines)) {
        NamedLine *line = &named_lines[named_count++];
        memset(line, 0, sizeof *line);
        line->kind = is(word[1], L"lock") ? THING_LOCK : is(word[1], L"event") ? THING_EVENT : is(word[1], L"memory") ? THING_MEMORY : 0;
        if (!line->kind) stop("standin.txt: a named thing is a lock, an event or memory");
        line->name = word[2];
        line->size = line->kind == THING_MEMORY && count >= 4 ? (u32)number(word[3], 16) : 0;
        line->left = line_has(w, count, L"left");
        line->manual = line_has(w, count, L"manual");
        line->set = line_has(w, count, L"set");
        car_wanted = 1;
    } else if (is(word[0], L"put") && count >= 4 && put_count < countof(put_lines)) {
        put_lines[put_count].name = word[1];
        put_lines[put_count].at = (u32)number(word[2], 16);
        put_lines[put_count++].numbers = word[3];
        car_wanted = 1;
    } else if (is(word[0], L"holds") && count >= 4 && holding_count < countof(holdings)) {
        holdings[holding_count].name = word[1];
        holdings[holding_count].from = (u32)number(word[2], 10);
        holdings[holding_count].lasts = (u32)number(word[3], 10);
        holdings[holding_count++].dies = line_has(w, count, L"dies");
        car_wanted = 1;
    } else if (is(word[0], L"ring")) {
        ring.there = 1;
        ring.readers = line_number(w, count, L"readers", 1);
        car_wanted = 1;
    } else if (is(word[0], L"writer")) {
        ring.halts = line_number(w, count, L"halts", 0);
        ring.full_wait = line_number(w, count, L"full-wait", 500);
        ring.apart = line_has(w, count, L"apart");
    } else if (is(word[0], L"player")) {
        player.there = 1;
        player.urgency = line_number(w, count, L"urgency", URGENCY_USUAL);
        player.slow = line_number(w, count, L"slow", 0);
        player.stuck = line_has(w, count, L"stuck");
        player.chokes = line_has(w, count, L"chokes");
    } else if (is(word[0], L"pictures") && count >= 4 && pictures_count < countof(pictures)) {
        Pictures *p = &pictures[pictures_count++];
        p->w = (u32)number(word[1], 10);
        p->h = (u32)number(word[2], 10);
        p->file = word[3];
        p->bytes = beside(word[3], &p->size);
        p->every = line_number(w, count, L"every", 33);
    } else if (is(word[0], L"face") && count >= 3 && face_count < countof(faces)) {
        FaceLives *f = &faces[face_count++];
        memset(f, 0, sizeof *f);
        f->from = (u32)number(word[1], 10);
        f->to = (u32)number(word[2], 10);
        f->large = line_has(w, count, L"large");
        f->every = line_number(w, count, L"every", 50);
        if (!f->every) f->every = 1;
        car_wanted = 1;
    } else if (is(word[0], L"own") && count >= 3 && own_count < countof(owns)) {
        owns[own_count].name = word[1];
        owns[own_count].size = (u32)number(word[2], 16);
        owns[own_count++].bytes = NULL;
        car_wanted = 1;
    } else if (is(word[0], L"at") && count >= 3 && happening_count < countof(happenings)) {
        Happening *h = &happenings[happening_count++];
        memset(h, 0, sizeof *h);
        h->moment = -1;
        h->at = (u32)number(word[1], 10);
        for (i = 2; i < count && i - 2 < countof(h->word); i++) h->word[i - 2] = word[i];
        h->count = count - 2;
        if (is(h->word[0], L"phone")) phone.there = 1; /* a phone that does something is a phone that is there */
        car_wanted = 1;
    } else if (is(word[0], L"try") && count >= 4 && try_count < countof(tries)) {
        Try *t = &tries[try_count++];
        memset(t, 0, sizeof *t);
        t->hand = (i32)number(word[1], 10);
        t->at = (u32)number(word[2], 10);
        for (i = 3; i < count && i - 3 < countof(t->word); i++) t->word[i - 3] = word[i];
        t->count = count - 3;
        if (t->hand < 1 || t->hand > 8) stop("standin.txt: a hand has a number from 1 to 8");
        car_wanted = 1;
    } else {
        return car_line_more(word, count);
    }
    return 1;
}

/* ---- reading standin.txt ---- */

/* The next word of a line, cut off in place; NULL at the end of the line or at a comment. */
/* ---- the car's own libraries, made up ----
 *
 * What stands in for the car's Qt and its interface library says on the standard output what it
 * was asked for, line by line, and does to the program what the description says the car does.
 * It keeps none of Qt's promises beyond that. */

static struct {
    int there, refuses, refuses_pages;
    i32 view_state;
    const wch *lacks[4];
    i32 lacks_count;
    const wch *no_library;
    int plain; /* the messages go on unmarked */
    int silent_load; /* the QML says nothing while its file is taken */
} qt = {0, 0, 0, 1, {0}, 0, NULL};
typedef struct { const wch *word[7]; i32 count; } CarStep;
static CarStep car_steps[200];
static i32 car_step_count;

static char q_core, q_gui, q_qml, q_quick, q_car, q_context_object, q_car_object; /* their addresses stand for the things */
static void (*q_handler)(i32 kind, const void *where, const void *text);
static struct { void **table; } *q_listener;
static CarLayout q_layout;
static int q_quit, q_source_there;
static u8 q_pool[1 << 16];
static i32 q_pool_used;

static QtTextHead *q_text_make(const char *utf8)
{
    static wch wide[2048];
    QtTextHead *head;
    i32 n = wide_from_utf8(wide, countof(wide), utf8 ? utf8 : ""), need;
    need = ((i32)sizeof *head + (n + 1) * 2 + 7) & ~7;
    if (q_pool_used + need > (i32)sizeof q_pool) stop("the made-up Qt has no room for another text");
    head = (QtTextHead *)(q_pool + q_pool_used);
    head->references = 1;
    head->size = n;
    head->room = (u32)n + 1;
    head->offset = (iptr)sizeof *head;
    memcpy((u8 *)head + sizeof *head, wide, (uptr)(n + 1) * 2);
    q_pool_used += need;
    return head;
}

static void q_text_plain(const QtTextHead *head, char *out, i32 cap)
{
    static wch wide[2048];
    i32 n;
    out[0] = 0;
    if (!head) return;
    n = head->size < countof(wide) - 1 ? head->size : countof(wide) - 1;
    memcpy(wide, (const u8 *)head + head->offset, (uptr)n * 2);
    wide[n] = 0;
    utf8_from_wide(out, cap, wide);
}

static void *q_string(QtText *self, const char *utf8)
{
    self->d = q_text_make(utf8);
    return self;
}

/* Texts are given back in the opposite order to the one they were made in, as the program does. */
static void q_string_end(QtText *self)
{
    if (self->d && (u8 *)self->d >= q_pool && (u8 *)self->d < q_pool + q_pool_used) q_pool_used = (i32)((u8 *)self->d - q_pool);
    self->d = NULL;
}

static void *q_holds_text(QtBox *self, const QtText *text, uptr unused)
{
    (void)unused;
    self->room[0] = (u64)(uptr)text->d;
    return self;
}

static void q_box_end(QtBox *self)
{
    self->room[0] = 0;
}

static void *q_messages(void *handler)
{
    void *before = (void *)(uptr)q_handler;
    q_handler = (void (*)(i32, const void *, const void *))(uptr)handler;
    say("qt: messages go to the program");
    return before;
}

static void q_quit_asked(void)
{
    q_quit = 1;
    say("qt: asked to end the event loop");
}

static void *q_app(void *self, i32 *count, char **words, uptr built_for)
{
    char line[1200];
    i32 i, n = 0;
    line[0] = 0;
    for (i = 0; i < *count && i < 8; i++) n += fmt(line + n, (i32)sizeof line - n, " [%s]", words[i]);
    say("qt: application object with %d words:%s; built for %x", *count, line, (u32)built_for);
    /* What the car's Qt does with them: the words 1 to 5 go to the car, and the car is told. */
    if (*count >= 6)
        say("qt: the car is handed [%s] [%s] [%s] [%s] [%s] and told that the app has started", words[1], words[2], words[3], words[4], words[5]);
    else
        say("qt: fewer than five words for the car");
    return self;
}

static void q_app_end(void *self)
{
    (void)self;
    say("qt: application object ended; the car is told that the app ends");
}

static void *q_colour(QtBox *self, uptr which)
{
    self->room[0] = which;
    return self;
}

static void *q_view(void *self, void *parent)
{
    (void)parent;
    q_hook.view = self;
    say("qt: view created");
    return self;
}

static void q_view_end(void *self)
{
    (void)self;
    say("qt: view ended");
}

static void q_view_colour(void *self, const QtBox *colour)
{
    (void)self;
    say("qt: view colour %u", (u32)colour->room[0]);
}

static void *q_context(const void *self)
{
    (void)self;
    return &q_context_object;
}

static void q_context_set(void *context, const QtText *name, const QtBox *value)
{
    static char n[120], v[2400];
    (void)context;
    q_text_plain(name->d, n, (i32)sizeof n);
    q_text_plain((const QtTextHead *)(uptr)value->room[0], v, (i32)sizeof v);
    say("qt: context %s = %s", n, v);
}

/* The view is handed the address of a file: it has to be one of the made-up unit's files. */
static void q_say_to_program(i32 kind, const char *utf8); /* below */

static void q_source(void *self, const QtBox *url)
{
    static char address[900];
    static wch path[PATH_CAP], there[REAL_CAP];
    i32 i, n = 0;
    (void)self;
    q_text_plain((const QtTextHead *)(uptr)url->room[0], address, (i32)sizeof address);
    q_source_there = 0;
    if (memcmp(address, "file:///", 8) == 0) {
        for (i = 7; address[i] && n < PATH_CAP - 1; i++) path[n++] = address[i] == '/' ? '\\' : (wch)(u8)address[i];
        path[n] = 0;
        q_source_there = translate(path, there) && real.GetFileAttributesW(there) != ATTR_NONE;
    }
    say("qt: view source %s (%s)", address, q_source_there ? "the file is there" : "NO SUCH FILE");
    /* The car's Qt runs what the QML does when it has been built while the file is taken, before
     * the view is shown and before the event loop: the picture's first word comes here (the log of
     * test T-0013, where the program's clock for the face had not been started yet). */
    if (q_source_there && qt.view_state == 1 && !qt.silent_load) q_say_to_program(0, "RIDGE:ready");
}

static i32 q_view_status(const void *self)
{
    (void)self;
    return q_source_there ? qt.view_state : 3;
}

static void q_show(void *self)
{
    (void)self;
    q_hook.shown = 1;
    say("qt: view shown");
}

/* ---- the hook into Qt's drawing (src/face.c; read in the car's own Qt, 2026-12-28) ----
 *
 * Five names: Qt's one function that ties a plain function to a signal of an object, the one that lets the answer of
 * that go, the view's signal "the frame is drawn" (a function that is only named, never called), its class's own
 * description, and the function that asks for a new frame.
 *
 * The tying is handed nine words and holds them to what the car's Qt looks at: the sender (the view), the signal
 * named by TWO words (the address of the signal's own function, and nought), a receiver, the thing to call in Qt's
 * own form (a count of one and a function), how it is to be called, and the class's description. Refused, the answer
 * is nought and Qt lets go of the thing it was handed: its function is called with 0.
 *
 * A frame is drawn when the program has asked for one (some milliseconds later, as Qt's own timer does it) and when
 * the description says so, always on the thread that runs the event loop and only while the view is shown. Qt draws
 * its own first; then the tied function is called with (1, the thing, the receiver, the arguments, nought); then the
 * frame is shown. The asking is forgotten BEFORE the drawing, so that asking again from inside it brings the next. */
static char q_window_class; /* its address stands for the description of the view's class */

static void q_drawn_signal(void *self)
{
    (void)self;
    say("qt: THE SIGNAL'S OWN FUNCTION WAS CALLED BY THE PROGRAM: it is there to be named, not called");
}

static void *q_tie(u32 *answer, const void *sender, void **signal, const void *receiver, void **slot, void *handed, uptr kind, const i32 *kinds,
                   const void *class_of_the_sender)
{
    QtSlot *thing = handed;
    const char *why = NULL;
    (void)slot;
    (void)kinds;
    if (!sender || !signal || !handed || !class_of_the_sender) why = "one of the sender, the signal, the thing to call and the class's description is nought";
    else if (sender != q_hook.view) why = "the sender is not the view";
    else if (class_of_the_sender != (const void *)&q_window_class) why = "the description is not the one of the view's class";
    else if (signal[0] != (void *)(uptr)q_drawn_signal || signal[1])
        why = "the signal is not named by the two words Qt looks for: the address of its own function for \"the frame is drawn\", and nought";
    else if (thing->held != 1 || !thing->function) why = "the thing to call is not in Qt's own form: a count of one, and a function";
    else if (kind > 3) why = "how it is to be called is no number Qt has";
    else if (q_hook.tied) why = "the made-up Qt keeps one tie, and has one";
    else if (q_hook.refuses) why = "the description says so";
    if (why) {
        say("qt: the tying is refused: %s", why);
        if (thing && thing->function && --thing->held == 0) {
            say("qt: Qt lets go of the thing it was handed: its function is called with 0");
            ((QtSlotFunction)(uptr)thing->function)(0, thing, NULL, NULL, NULL);
        }
        if (answer) answer[0] = 0;
        return answer;
    }
    q_hook.tied = 1;
    q_hook.kind = (int)kind;
    q_hook.slot = thing;
    q_hook.receiver = (void *)(uptr)receiver;
    q_hook.answers_out++;
    if (answer) answer[0] = QT_TIE_MARK;
    say("qt: \"the frame is drawn\" of the view is tied to a function of the program's, to be called %s%s",
        kind <= 1 ? "directly, on the thread that draws" : kind == 2 ? "LATER, FROM THE EVENT LOOP: NOT AT THE MOMENT THE FRAME IS DRAWN" : "IN A WAY THAT WAITS FOR ITSELF: NEVER",
        receiver ? "" : "; THE RECEIVER IS NOUGHT");
    return answer;
}

static void q_tie_let_go(u32 *answer)
{
    if (!answer || !answer[0]) return; /* the answer of a tying that was refused: nothing to let go */
    if (answer[0] != QT_TIE_MARK || !q_hook.answers_out) {
        say("qt: SOMETHING IS LET GO AS THE ANSWER OF A TYING THAT IS NONE");
        return;
    }
    q_hook.answers_out--;
    answer[0] = 0;
    say("qt: the answer of the tying is let go; the tie stays");
}

static void q_update(void *self)
{
    q_hook.asked++;
    if (self != q_hook.view) say("qt: A NEW FRAME IS ASKED FOR OF SOMETHING THAT IS NOT THE VIEW");
    if (q_hook.thread && current_thread && current_thread() != q_hook.thread) {
        __sync_fetch_and_add(&violations, 1);
        say("VIOLATION: Qt was asked for a new frame on another thread than the one that runs its event loop: the car's Qt keeps its list of windows and its "
            "timer for that thread alone");
        return;
    }
    if (!q_hook.pending) {
        q_hook.due = real.GetTickCount() + q_hook.frame_ms;
        q_hook.pending = 1;
    }
}

static const wch *q_frame_leaves; /* "car frame leaves WHAT": for this one frame, a setting is left changed as by a program that did not put it back */

static void q_frame(const char *why)
{
    static void *no_arguments[1];
    QtSlot *thing = q_hook.slot;
    q_hook.pending = 0; /* before the drawing: asked for again from inside it, the next frame follows */
    if (!q_hook.shown) {
        if (!q_hook.not_shown_said++) say("qt: a frame is wanted (%s) while the view is not shown: none is drawn", why);
        return;
    }
    q_hook.frames++;
    gl_frame_begins();
    if (q_hook.said < 3) {
        q_hook.said++;
        say("qt: frame %u is drawn (%s)%s", q_hook.frames, why, q_hook.tied && q_hook.kind <= 1 ? "; the program's function is called before it is shown" : "");
    }
    if (q_hook.tied && q_hook.kind <= 1) {
        if (!q_hook.receiver) {
            say("qt: THE RECEIVER OF THE TIE IS NOUGHT: Qt reads through it when the frame is drawn");
            q_hook.frames += *(volatile u32 *)(uptr)q_hook.receiver; /* the fault it is on the unit */
        }
        thing->held++;
        q_hook.called++;
        ((QtSlotFunction)(uptr)thing->function)(1, thing, q_hook.receiver, no_arguments, NULL);
        thing->held--;
    }
    if (q_frame_leaves) {
        const wch *what = q_frame_leaves;
        q_frame_leaves = NULL;
        if (is(what, L"where")) gl_where(1, 2, 3, 4);
        else if (is(what, L"program")) gl_use(GL_OWN_PROGRAM);
        else if (is(what, L"buffer")) gl_buffer(GLN_BUFFER, 0);
        else if (is(what, L"unit")) gl_unit(GLN_UNIT0);
        else if (is(what, L"picture")) gl_hold(GLN_PICTURE, GL_OWN_PICTURE);
        else if (is(what, L"rows")) gl_rows(GLN_ROWS, 1);
        else if (is(what, L"corners")) gl_corners_on(3);
        else if (is(what, L"test")) gl_off(GLN_BLEND);
        else if (is(what, L"qts-picture")) gl_how(GLN_PICTURE, GLN_SMALLER, GLN_LINEAR);
    }
    gl_frame_ends();
    if (q_hook.tied && q_hook.kind == 2) {
        q_hook.called++; /* in line: after the frame is shown, when the graphics library is no longer the program's to call */
        ((QtSlotFunction)(uptr)thing->function)(1, thing, q_hook.receiver, no_arguments, NULL);
    }
}

/* The event loop stands still for so long, but for the frames that fall due meanwhile. */
static void q_loop_for(u32 ms)
{
    u32 began = real.GetTickCount();
    if (!q_hook.tied && !q_hook.pending) {
        real.Sleep(ms); /* nobody draws: as it always was */
        return;
    }
    for (;;) {
        if (q_hook.pending && (i32)(real.GetTickCount() - q_hook.due) >= 0) q_frame("the program asked for it");
        if (real.GetTickCount() - began >= ms || q_quit) break;
        real.Sleep(1);
    }
}

static void *q_car_instance(void)
{
    return &q_car_object;
}

static i32 q_car_add(const void *self, void *listener)
{
    (void)self;
    if (qt.refuses) {
        say("qt: the car does not take the program's object");
        return 0;
    }
    q_listener = listener;
    say("qt: the car has the program's object");
    return 1;
}

static i32 q_car_remove(const void *self, void *listener)
{
    (void)self;
    if (q_listener == listener) q_listener = NULL;
    say("qt: the car has let go of the program's object");
    return 1;
}

static void *q_car_layout(const void *self, CarLayout *out)
{
    (void)self;
    *out = q_layout;
    return out;
}

/* The car's areas for the three views of an app: made-up numbers that a test can tell apart, and
 * four zeros for any kind of app but 1, 2 and 3, as the car's library answers. */
static void *q_area(i32 *out, uptr category, i32 x, i32 y, i32 w, i32 h)
{
    int known = category >= 1 && category <= 3;
    out[0] = known ? x + (i32)category : 0;
    out[1] = known ? y : 0;
    out[2] = known ? w : 0;
    out[3] = known ? h : 0;
    return out;
}

static void *q_car_area_large(const void *self, i32 *out, uptr category)
{
    (void)self;
    return q_area(out, category, 10, 186, 748, 592);
}

static void *q_car_area_pages(const void *self, i32 *out, uptr category)
{
    (void)self;
    return q_area(out, category, 0, 64, 768, 848);
}

static void *q_car_area_full(const void *self, i32 *out, uptr category)
{
    (void)self;
    return q_area(out, category, 5, 84, 758, 828);
}

static i32 q_car_pages(const void *self, uptr show)
{
    (void)self;
    say("qt: the page view is asked for: %u", (u32)show);
    return !qt.refuses_pages;
}

static i32 q_car_pages_left(const void *self)
{
    (void)self;
    say("qt: the car is told that the page view is left");
    return 1;
}

static i32 q_car_will_done(const void *self, uptr n)
{
    (void)self;
    say("qt: answer will %u", (u32)n);
    return 1;
}

static i32 q_car_did_done(const void *self, uptr n)
{
    (void)self;
    say("qt: answer did %u", (u32)n);
    return 1;
}

static i32 q_car_texts(const void *self, const CarTexts *texts)
{
    (void)self;
    say("qt: tile texts [%s] [%s] picture [%s] lengths %d %d %d", texts->main_text, texts->sub_text, texts->picture,
        texts->main_length, texts->sub_length, texts->picture_length);
    return 1;
}

/* The car's Qt hands every message on with "[Qt]" in front: the QML's notes, its warnings and
 * its own lines alike (seen in the log of test T-0011). */
static void q_say_to_program(i32 kind, const char *utf8)
{
    static char marked[460];
    QtText text;
    if (!q_handler) {
        say("qt: nobody takes Qt's messages: lost: %s", utf8);
        return;
    }
    fmt(marked, (i32)sizeof marked, qt.plain ? "%s" : "[Qt]%s", utf8);
    q_string(&text, marked);
    q_handler(kind, NULL, &text);
    q_string_end(&text);
}

static void q_call(i32 slot, u32 a, u32 b)
{
    u32 (*function)(void *self, u32 a, u32 b, u32 c);
    if (!q_listener) {
        say("qt: the car has no object of the program's: its word is lost");
        return;
    }
    function = (u32 (*)(void *, u32, u32, u32))(uptr)q_listener->table[slot];
    function(q_listener, a, b, 0);
}

static void q_layout_from(const CarStep *step, i32 at)
{
    memset(&q_layout, 0, sizeof q_layout);
    q_layout.state = (i32)number(step->word[at], 10);
    q_layout.x = (i32)number(step->word[at + 1], 10);
    q_layout.y = (i32)number(step->word[at + 2], 10);
    q_layout.w = (i32)number(step->word[at + 3], 10);
    q_layout.h = (i32)number(step->word[at + 4], 10);
}

static i32 q_exec(void)
{
    static char word[400];
    i32 i, k;
    q_hook.thread = current_thread ? current_thread() : 0;
    say("qt: the event loop begins");
    for (i = 0; i < car_step_count && !q_quit; i++) {
        const CarStep *step = &car_steps[i];
        const wch *what = step->word[1];
        if (is(what, L"will") && step->count >= 7) {
            q_layout_from(step, 2);
            say("qt: the car says the tile will change to %d", q_layout.state);
            q_call(CAR_SLOT_WILL, 0, 0);
        } else if (is(what, L"did")) {
            if (step->count >= 7) q_layout_from(step, 2);
            say("qt: the car says the tile has changed to %d", q_layout.state);
            q_call(CAR_SLOT_DID, 0, 0);
        } else if (is(what, L"says") && step->count >= 5) {
            i32 slot = (i32)number(step->word[2], 10);
            if (slot >= 0 && slot < RT_CAR_SLOTS) q_call(slot, (u32)number(step->word[3], 10), (u32)number(step->word[4], 10));
        } else if (is(what, L"qml") && step->count >= 3) {
            char tail[200];
            utf8_from_wide(tail, (i32)sizeof tail, step->word[2]);
            fmt(word, (i32)sizeof word, "RIDGE:%s", tail);
            q_say_to_program(0, word);
        } else if (is(what, L"note") && step->count >= 4) {
            utf8_from_wide(word, (i32)sizeof word, step->word[3]);
            q_say_to_program((i32)number(step->word[2], 10), word);
        } else if (is(what, L"ticks") && step->count >= 4) {
            for (k = 0; k < (i32)number(step->word[2], 10) && !q_quit; k++) {
                q_say_to_program(0, "RIDGE:tick");
                q_loop_for((u32)number(step->word[3], 10));
            }
        } else if (is(what, L"wait") && step->count >= 3) {
            q_loop_for((u32)number(step->word[2], 10));
        } else if (is(what, L"frame")) {
            q_frame_leaves = step->count >= 4 && is(step->word[2], L"leaves") ? step->word[3] : NULL;
            q_frame("the description says so");
            q_frame_leaves = NULL;
        } else if (is(what, L"stick") && step->count >= 3 && is(step->word[2], L"away")) {
            taken_by_the_car = 1;
            say("qt: the car takes the stick away");
        } else if (is(what, L"stick") && step->count >= 3 && is(step->word[2], L"back")) {
            taken_by_the_car = 0;
            stick_epoch++; /* what was open before stays dead */
            say("qt: the stick is there again");
        } else if (is(what, L"fault")) {
            say("qt: something in the car's library reads memory that is not there");
            k = *(volatile i32 *)(uptr)16;
            (void)k;
        } else {
            say("standin.txt: this line about the car is not understood: %w", what ? what : L"(nothing)");
            leave(9);
        }
    }
    say("qt: the event loop ends");
    return 0;
}

static const struct {
    char *library;
    const char *name;
    void *function;
} q_names[] = {
    {&q_core, "??0QString@@QAA@PBD@Z", (void *)(uptr)q_string},
    {&q_core, "??1QString@@QAA@XZ", (void *)(uptr)q_string_end},
    {&q_core, "??0QUrl@@QAA@ABVQString@@W4ParsingMode@0@@Z", (void *)(uptr)q_holds_text},
    {&q_core, "??1QUrl@@QAA@XZ", (void *)(uptr)q_box_end},
    {&q_core, "??0QVariant@@QAA@ABVQString@@@Z", (void *)(uptr)q_holds_text},
    {&q_core, "??1QVariant@@QAA@XZ", (void *)(uptr)q_box_end},
    {&q_core, "?qInstallMessageHandler@@YAP6AXW4QtMsgType@@ABVQMessageLogContext@@ABVQString@@@ZP6AX012@Z@Z", (void *)(uptr)q_messages},
    {&q_core, "?quit@QCoreApplication@@SAXXZ", (void *)(uptr)q_quit_asked},
    {&q_gui, "??0QGuiApplication@@QAA@AAHPAPADH@Z", (void *)(uptr)q_app},
    {&q_gui, "??1QGuiApplication@@UAA@XZ", (void *)(uptr)q_app_end},
    {&q_gui, "?exec@QGuiApplication@@SAHXZ", (void *)(uptr)q_exec},
    {&q_gui, "?show@QWindow@@QAAXXZ", (void *)(uptr)q_show},
    {&q_gui, "??0QColor@@QAA@W4GlobalColor@Qt@@@Z", (void *)(uptr)q_colour},
    {&q_qml, "?setContextProperty@QQmlContext@@QAAXABVQString@@ABVQVariant@@@Z", (void *)(uptr)q_context_set},
    {&q_quick, "??0QQuickView@@QAA@PAVQWindow@@@Z", (void *)(uptr)q_view},
    {&q_quick, "??1QQuickView@@UAA@XZ", (void *)(uptr)q_view_end},
    {&q_quick, "?setSource@QQuickView@@QAAXABVQUrl@@@Z", (void *)(uptr)q_source},
    {&q_quick, "?rootContext@QQuickView@@QBAPAVQQmlContext@@XZ", (void *)(uptr)q_context},
    {&q_quick, "?setColor@QQuickWindow@@QAAXABVQColor@@@Z", (void *)(uptr)q_view_colour},
    {&q_quick, "?status@QQuickView@@QBA?AW4Status@1@XZ", (void *)(uptr)q_view_status},
    {&q_core, "?connectImpl@QObject@@CA?AVConnection@QMetaObject@@PBV1@PAPAX01PAVQSlotObjectBase@QtPrivate@@W4ConnectionType@Qt@@PBHPBU3@@Z", (void *)(uptr)q_tie},
    {&q_core, "??1Connection@QMetaObject@@QAA@XZ", (void *)(uptr)q_tie_let_go},
    {&q_quick, "?update@QQuickWindow@@QAAXXZ", (void *)(uptr)q_update},
    {&q_quick, "?afterRendering@QQuickWindow@@QAAXXZ", (void *)(uptr)q_drawn_signal},
    {&q_quick, "?staticMetaObject@QQuickWindow@@2UQMetaObject@@B", (void *)&q_window_class},
    {&q_car, "?GetInstance@QVICIFBuiltInSystemUI@@SAPAV1@XZ", (void *)(uptr)q_car_instance},
    {&q_car, "?AddEventCallback@QVICIFBuiltInSystemUI@@QAA_NPBVAbstractQVICIFBuiltInSystemUICallBack@@@Z", (void *)(uptr)q_car_add},
    {&q_car, "?DeleteEventCallback@QVICIFBuiltInSystemUI@@QAA_NPBVAbstractQVICIFBuiltInSystemUICallBack@@@Z", (void *)(uptr)q_car_remove},
    {&q_car, "?RequestGetWidgetAttribute@QVICIFBuiltInSystemUI@@QBA?AUQVICIF_SystemUI_LayoutInfo@@XZ", (void *)(uptr)q_car_layout},
    {&q_car, "?ReportWillSetWidgetStateCompleted@QVICIFBuiltInSystemUI@@QBA_NW4QVICIF_PAUSING_RESULT@1@@Z", (void *)(uptr)q_car_will_done},
    {&q_car, "?ReportDidSetWidgetStateCompleted@QVICIFBuiltInSystemUI@@QBA_NW4QVICIF_DRAWING_RESULT@1@@Z", (void *)(uptr)q_car_did_done},
    {&q_car, "?RegisterAppDescriptions@QVICIFBuiltInSystemUI@@QBA_NAAUQVICIF_BuiltInSystemUI_App_Descriptions@@@Z", (void *)(uptr)q_car_texts},
    {&q_car, "?RequestGetMaximizedWidgetAttributes@QVICIFBuiltInSystemUI@@QBA?AUQVICIF_SystemUI_Widget_Info@@W4QVICIF_APP_CATEGORY@QtVictoriaIF_Common@@@Z",
     (void *)(uptr)q_car_area_large},
    {&q_car, "?RequestGetPageGroupViewWidgetAttributes@QVICIFBuiltInSystemUI@@QBA?AUQVICIF_SystemUI_Widget_Info@@W4QVICIF_APP_CATEGORY@QtVictoriaIF_Common@@@Z",
     (void *)(uptr)q_car_area_pages},
    {&q_car, "?RequestGetFullScreenWidgetAttributes@QVICIFBuiltInSystemUI@@QBA?AUQVICIF_SystemUI_Widget_Info@@W4QVICIF_APP_CATEGORY@QtVictoriaIF_Common@@@Z",
     (void *)(uptr)q_car_area_full},
    {&q_car, "?RequestPageGroupView@QVICIFBuiltInSystemUI@@QBA_N_N@Z", (void *)(uptr)q_car_pages},
    {&q_car, "?RequestPageGroupViewDeactivation@QVICIFBuiltInSystemUI@@QBA_NXZ", (void *)(uptr)q_car_pages_left},
};

static const struct {
    const wch *name;
    char *library;
} q_libraries[] = {
    {L"Qt5Core.dll", &q_core}, {L"Qt5Gui.dll", &q_gui}, {L"Qt5Qml.dll", &q_qml}, {L"Qt5Quick.dll", &q_quick}, {L"QtVictoriaIF.dll", &q_car},
};

/* Called by the program's own two look-up functions (rt/boot.c) before they ask this PC. */
int standin_library(const wch *name, void **out)
{
    i32 i;
    if (car_library(name, out)) return 1;
    for (i = 0; i < countof(q_libraries); i++)
        if (wstr_eq_nocase(name, q_libraries[i].name)) {
            *out = qt.there && !(qt.no_library && wstr_eq_nocase(name, qt.no_library)) ? q_libraries[i].library : NULL;
            return 1;
        }
    return 0;
}

int standin_symbol(void *library, const char *name, void **out)
{
    i32 i, k, at;
    int ours = 0;
    if (car_symbol(library, name, out)) return 1;
    for (i = 0; i < countof(q_libraries); i++)
        if (library == q_libraries[i].library) ours = 1;
    if (!ours) return 0;
    *out = NULL;
    for (k = 0; k < qt.lacks_count; k++) {
        char part[120];
        i32 length = utf8_from_wide(part, (i32)sizeof part, qt.lacks[k]);
        for (at = 0; length > 0 && name[at]; at++)
            if (memcmp(name + at, part, (uptr)length) == 0) return 1; /* a name the description says is not there */
    }
    for (i = 0; i < countof(q_names); i++) {
        i32 n = str_len(q_names[i].name);
        if (library == q_names[i].library && str_len(name) == n && memcmp(name, q_names[i].name, (uptr)n) == 0) *out = q_names[i].function;
    }
    return 1;
}

static wch *token(wch **at)
{
    wch *p = *at, *word;
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == '#') {
        *at = p;
        return NULL;
    }
    if (*p == '"') {
        word = ++p;
        while (*p && *p != '"') p++;
    } else {
        word = p;
        while (*p && *p != ' ' && *p != '\t') p++;
    }
    if (*p) *p++ = 0;
    *at = p;
    return word;
}

static void read_description(const wch *folder)
{
    static char bytes[TEXT_CAP];
    wch there[REAL_CAP], *line, *end, *next;
    HANDLE file;
    u32 done = 0;
    i32 n;
    wfmt(there, REAL_CAP, "\\\\?\\%w\\standin.txt", folder);
    file = real.CreateFileW(there, GENERIC_READ, SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == BAD_HANDLE) stop("standin.txt could not be opened in the folder given with --unit");
    if (!real.ReadFile(file, bytes, (u32)sizeof bytes - 1, &done, NULL) || done >= sizeof bytes - 1) stop("standin.txt could not be read, or is too long");
    real.CloseHandle(file);
    bytes[done] = 0;
    n = wide_from_utf8(text, TEXT_CAP, bytes);
    text[n] = 0;
    end = text + n;
    for (line = text; line < end; line = next) {
        wch *at, *word[16];
        i32 count = 0, i;
        for (next = line; next < end && *next != '\n'; next++)
            if (*next == '\r') *next = 0;
        if (next < end) *next++ = 0;
        at = line;
        while (count < 16 && (word[count] = token(&at)) != NULL) count++;
        for (i = count; i < 16; i++) word[i] = NULL;
        if (!count) continue;
        if (is(word[0], L"self") && count >= 2) {
            wstr_copy(self_path, PATH_CAP, word[1]);
        } else if (is(word[0], L"stick") && count >= 2) {
            wstr_copy(stick_root, PATH_CAP, word[1]);
        } else if (is(word[0], L"rom") && count >= 3 && rom_count < countof(roms)) {
            roms[rom_count].path = word[1];
            roms[rom_count++].size = (u32)number(word[2], 16);
        } else if (is(word[0], L"volume") && count >= 4 && volume_count < countof(volumes)) {
            volumes[volume_count].root = word[1];
            volumes[volume_count].total = number(word[2], 10);
            volumes[volume_count].free_ = number(word[3], 10);
            volumes[volume_count++].mute = 0;
        } else if (is(word[0], L"mute") && count >= 2 && volume_count < countof(volumes)) {
            volumes[volume_count].root = word[1];
            volumes[volume_count++].mute = 1;
        } else if ((is(word[0], L"fail") || is(word[0], L"flaky")) && count >= 3 && fault_count < countof(faults)) {
            faults[fault_count].suffix = word[1];
            faults[fault_count].allowed = (u32)number(word[2], 10);
            faults[fault_count].once = is(word[0], L"flaky");
            faults[fault_count].garble = 0;
            faults[fault_count++].seen = 0;
        } else if (is(word[0], L"busy") && count >= 3 && busy_count < countof(busy_at)) {
            busy_at[busy_count].suffix = word[1];
            busy_at[busy_count].skip = count >= 4 ? (u32)number(word[3], 10) : 0;
            busy_at[busy_count++].left = (u32)number(word[2], 10);
        } else if (is(word[0], L"garble") && count >= 2 && fault_count < countof(faults)) {
            faults[fault_count].suffix = word[1];
            faults[fault_count].allowed = 0xFFFFFFFFu;
            faults[fault_count].once = 0;
            faults[fault_count].garble = 1;
            faults[fault_count++].seen = 0;
        } else if (is(word[0], L"away") && count >= 3) {
            away_from = (u32)number(word[1], 10);
            away_to = (u32)number(word[2], 10);
        } else if (is(word[0], L"back") && count >= 2) {
            back_after = (u32)number(word[1], 10);
        } else if (is(word[0], L"goes") && count >= 2) {
            goes_at = (u32)number(word[1], 10);
        } else if (is(word[0], L"goes-ms") && count >= 2) {
            goes_ms = (u32)number(word[1], 10);
        } else if (is(word[0], L"blink") && count >= 2) {
            blink_at = (u32)number(word[1], 10);
        } else if (is(word[0], L"program") && count >= 4 && program_count < countof(programs)) {
            Program *p = &programs[program_count++];
            memset(p, 0, sizeof *p);
            p->id = (u32)number(word[1], 16);
            p->exe = word[2];
            p->base = (uptr)number(word[3], 16);
            for (i = 4; i < count; i++) {
                if (is(word[i], L"header") && i + 1 < count) p->header = (u32)number(word[++i], 16);
                else if (is(word[i], L"extent") && i + 1 < count) p->extent = (u32)number(word[++i], 16);
                else if (is(word[i], L"dies") && i + 1 < count) p->dies = (i32)number(word[++i], 10);
                else if (is(word[i], L"ends") && i + 1 < count) p->ends = (u32)number(word[++i], 10);
                else if (is(word[i], L"closed")) p->closed = 1;
                else if (is(word[i], L"nolist")) p->nolist = 1;
                else if (is(word[i], L"gone")) p->gone = 1;
                else if (is(word[i], L"nobase")) p->nobase = 1;
                else if (is(word[i], L"noproof")) p->noproof = 1;
                else stop("standin.txt: a word after a program that is not known");
            }
        } else if (is(word[0], L"library") && count >= 5 && library_count < countof(libraries)) {
            libraries[library_count].id = (u32)number(word[1], 16);
            libraries[library_count].name = word[2];
            libraries[library_count].base = (uptr)number(word[3], 16);
            libraries[library_count].size = (u32)number(word[4], 16);
            libraries[library_count].after = 0;
            if (count >= 7 && is(word[5], L"after")) libraries[library_count].after = (u32)number(word[6], 10);
            library_count++;
        } else if (is(word[0], L"memory") && count >= 4 && span_count < countof(spans)) {
            spans[span_count].id = (u32)number(word[1], 16);
            spans[span_count].from = (uptr)number(word[2], 16);
            spans[span_count++].to = (uptr)number(word[3], 16);
        } else if (is(word[0], L"shared") && count >= 3 && span_count < countof(spans)) {
            spans[span_count].id = 0;
            spans[span_count].from = (uptr)number(word[1], 16);
            spans[span_count++].to = (uptr)number(word[2], 16);
        } else if (is(word[0], L"reg") && count >= 5 && value_count < countof(values)) {
            values[value_count].key = word[1];
            values[value_count].name = word[2];
            values[value_count].kind = word[3];
            values[value_count++].data = word[4];
        } else if (is(word[0], L"key") && count >= 2 && value_count < countof(values)) {
            values[value_count].key = word[1];
            values[value_count].name = NULL;
            values[value_count].kind = L"key";
            values[value_count++].data = L"";
        } else if (is(word[0], L"reglock") && count >= 3 && lock_count < countof(locks)) {
            locks[lock_count].key = word[1];
            locks[lock_count++].code = (u32)number(word[2], 10);
        } else if (is(word[0], L"hang") && count >= 2 && hang_count < countof(hangs_at)) {
            hangs_at[hang_count++] = word[1];
        } else if (is(word[0], L"crash") && count >= 2) {
            crash_at = (u32)number(word[1], 10);
        } else if (is(word[0], L"plant") && count >= 4) {
            /* plant ID ADDRESS N1,N2,... : numbers with commas, decimal or behind 0x */
            u32 id = (u32)number(word[1], 16);
            uptr at = (uptr)number(word[2], 16);
            const wch *q = word[3];
            while (*q) {
                u32 v = 0;
                if (q[0] == '0' && (q[1] == 'x' || q[1] == 'X')) {
                    for (q += 2; (*q >= '0' && *q <= '9') || (*q >= 'a' && *q <= 'f') || (*q >= 'A' && *q <= 'F'); q++)
                        v = v * 16 + (u32)(*q <= '9' ? *q - '0' : (*q | 32) - 'a' + 10);
                } else {
                    for (; *q >= '0' && *q <= '9'; q++) v = v * 10 + (u32)(*q - '0');
                }
                plant(id, at, v);
                at += 4;
                if (*q != ',') break;
                q++;
            }
        } else if (is(word[0], L"writes") && count >= 4 && word_write_count < countof(word_writes)) {
            word_writes[word_write_count].id = (u32)number(word[1], 16);
            word_writes[word_write_count].from = (uptr)number(word[2], 16);
            word_writes[word_write_count++].to = (uptr)number(word[3], 16);
        } else if (is(word[0], L"nowrite") && count >= 2) {
            no_write_code = (u32)number(word[1], 10);
        } else if (is(word[0], L"nowrite-at") && count >= 4 && refused_at_count < countof(refused_at)) {
            refused_at[refused_at_count].id = (u32)number(word[1], 16);
            refused_at[refused_at_count].address = (uptr)number(word[2], 16);
            refused_at[refused_at_count].only = count >= 5 ? (u32)number(word[4], 10) : 0;
            refused_at[refused_at_count].skip = count >= 6 ? (u32)number(word[5], 10) : 0;
            refused_at[refused_at_count++].code = (u32)number(word[3], 10);
        } else if (is(word[0], L"drift") && count >= 5 && drift_count < countof(drifts)) {
            drifts[drift_count].id = (u32)number(word[1], 16);
            drifts[drift_count].address = (uptr)number(word[2], 16);
            drifts[drift_count].value = (u32)number(word[3], 10);
            drifts[drift_count++].from = (u32)number(word[4], 10);
        } else if (is(word[0], L"noprotect") && count >= 2) {
            no_protect_code = (u32)number(word[1], 10);
        } else if (is(word[0], L"write-lies")) {
            if (count >= 2) write_lies_in = (u32)number(word[1], 16);
            else write_lies = 1;
        } else if (is(word[0], L"write-garbles") && count >= 2) {
            write_garbles_in = (u32)number(word[1], 16);
        } else if (is(word[0], L"protect-sticks")) {
            protect_sticks = 1;
        } else if (is(word[0], L"noflush")) {
            no_flush = 1;
        } else if (is(word[0], L"target-late") && count >= 2) {
            target_late = (u32)number(word[1], 10);
        } else if (is(word[0], L"target-hangs")) {
            target_hangs = 1;
        } else if (is(word[0], L"target-quiet")) {
            target_quiet = 1;
        } else if (is(word[0], L"closes") && count >= 4 && closing_count < countof(closing)) {
            closing[closing_count].id = (u32)number(word[1], 16);
            closing[closing_count].page = (uptr)number(word[2], 16);
            closing[closing_count].from = (u32)number(word[3], 10);
            closing[closing_count++].asked = 0;
        } else if (is(word[0], L"silent-from") && count >= 4 && quieting_count < countof(quieting)) {
            quieting[quieting_count].id = (u32)number(word[1], 16);
            quieting[quieting_count].page = (uptr)number(word[2], 16);
            quieting[quieting_count].from = (u32)number(word[3], 10);
            quieting[quieting_count++].asked = 0;
        } else if (is(word[0], L"target-code") && count >= 2) {
            target_code = (u32)number(word[1], 10);
        } else if (((is(word[0], L"silent-at") && count >= 4) || (is(word[0], L"silent-until") && count >= 5)) && silent_count < countof(silent_at)) {
            silent_at[silent_count].id = (u32)number(word[1], 16);
            silent_at[silent_count].from = (uptr)number(word[2], 16);
            silent_until[silent_count] = is(word[0], L"silent-until") ? (u32)number(word[4], 10) : 0;
            silent_at[silent_count++].to = (uptr)number(word[3], 16);
        } else if (is(word[0], L"noread-at") && count >= 4 && noread_count < countof(noread_at)) {
            noread_at[noread_count].id = (u32)number(word[1], 16);
            noread_at[noread_count].from = (uptr)number(word[2], 16);
            noread_from[noread_count] = count >= 5 ? (u32)number(word[4], 10) : 0;
            noread_at[noread_count++].to = (uptr)number(word[3], 16);
        } else if (is(word[0], L"alloc") && count >= 5 && alloc_count < countof(allocs)) {
            allocs[alloc_count].id = (u32)number(word[1], 16);
            allocs[alloc_count].from = (uptr)number(word[2], 16);
            allocs[alloc_count].to = (uptr)number(word[3], 16);
            allocs[alloc_count++].kind = is(word[4], L"private") ? ALLOC_PRIVATE : is(word[4], L"view") ? ALLOC_VIEW
                                         : is(word[4], L"viewrw") ? ALLOC_VIEW_WRITABLE : ALLOC_IMAGE;
        } else if (is(word[0], L"grows") && count >= 5 && grow_count < (i32)countof(grows)) {
            grows[grow_count].id = (u32)number(word[1], 16);
            grows[grow_count].from = (uptr)number(word[2], 16);
            grows[grow_count].to = (uptr)number(word[3], 16);
            grows[grow_count++].after = (u32)number(word[4], 10);
        } else if ((is(word[0], L"rebase") || is(word[0], L"turns")) && count >= 5 && remake_count < (i32)countof(remakes)) {
            remakes[remake_count].id = (u32)number(word[1], 16);
            remakes[remake_count].from = (uptr)number(word[2], 16);
            remakes[remake_count].to = is(word[0], L"rebase") ? (uptr)number(word[3], 16) : 0;
            remakes[remake_count].kind = is(word[0], L"rebase") ? -1 : is(word[3], L"private") ? ALLOC_PRIVATE : is(word[3], L"view") ? ALLOC_VIEW
                                         : is(word[3], L"viewrw") ? ALLOC_VIEW_WRITABLE : ALLOC_IMAGE;
            remakes[remake_count++].after = (u32)number(word[4], 10);
        } else if (is(word[0], L"shown") && count >= 3) {
            i32 k;
            for (k = 0; k < alloc_count; k++)
                if (allocs[k].id == (u32)number(word[1], 16) && allocs[k].from == (uptr)number(word[2], 16)) alloc_shown[k] = 1;
        } else if (is(word[0], L"grows-at") && count >= 5 && grow_count < (i32)countof(grows)) {
            grows[grow_count].id = (u32)number(word[1], 16);
            grows[grow_count].from = (uptr)number(word[2], 16);
            grows[grow_count].to = (uptr)number(word[3], 16);
            grows[grow_count].after = 0;
            grows[grow_count++].at_list = (u32)number(word[4], 10);
        } else if (is(word[0], L"other-at") && count >= 5 && other_count < (i32)countof(others)) {
            others[other_count].id = (u32)number(word[1], 16);
            others[other_count].from = (uptr)number(word[2], 16);
            others[other_count].to = (uptr)number(word[3], 16);
            others[other_count].kind = -1;
            others[other_count++].at_list = (u32)number(word[4], 10);
        } else if (is(word[0], L"turns-at") && count >= 5 && other_count < (i32)countof(others)) {
            others[other_count].id = (u32)number(word[1], 16);
            others[other_count].from = (uptr)number(word[2], 16);
            others[other_count].to = 0;
            others[other_count].kind = is(word[3], L"private") ? ALLOC_PRIVATE : is(word[3], L"view") ? ALLOC_VIEW
                                       : is(word[3], L"viewrw") ? ALLOC_VIEW_WRITABLE : ALLOC_IMAGE;
            others[other_count++].at_list = (u32)number(word[4], 10);
        } else if (is(word[0], L"mapped") && count >= 4 && shared_count < (i32)countof(shared_pieces)) {
            shared_pieces[shared_count].id = (u32)number(word[1], 16);
            shared_pieces[shared_count].from = (uptr)number(word[2], 16);
            shared_pieces[shared_count].to = (uptr)number(word[3], 16);
            shared_pieces[shared_count].silent = count >= 5 && is(word[4], L"silent");
            shared_pieces[shared_count].is = NULL;
            shared_pieces[shared_count].thing = -1;
            for (i = 4; i + 1 < count; i++)
                if (is(word[i], L"is")) shared_pieces[shared_count].is = word[i + 1]; /* the named piece of the car's that it is a view of */
            shared_count++;
        } else if (is(word[0], L"mapped-quiet")) {
            shared_quiet = 1;
        } else if (is(word[0], L"away-at") && count >= 5 && hidden_count < (i32)countof(hidden)) {
            hidden[hidden_count].id = (u32)number(word[1], 16);
            hidden[hidden_count].from = (uptr)number(word[2], 16);
            hidden[hidden_count].from_list = (u32)number(word[3], 10);
            hidden[hidden_count++].to_list = (u32)number(word[4], 10);
        } else if (is(word[0], L"object") && count >= 3 && object_count < (i32)countof(objects)) {
            objects[object_count].id = (u32)number(word[1], 16);
            objects[object_count++].address = (uptr)number(word[2], 16);
        } else if (is(word[0], L"code-takes-closed")) {
            code_takes_closed = 1;
        } else if (is(word[0], L"display-late") && count >= 2) {
            display.late = (u32)number(word[1], 10);
        } else if (is(word[0], L"display")) {
            i32 k;
            display.there = 1;
            if (!display.speaks[0]) wstr_copy(display.speaks, countof(display.speaks), L"11.103");
            for (k = 0; k < DISPLAY_PLANES; k++) {
                if (display.reg[k][3]) continue; /* a line before this one has said how it is shown */
                display.reg[k][0] = 0x1001;
                display.reg[k][1] = 768;
                display.reg[k][3] = 768;
                display.reg[k][4] = 1024;
                display.reg[k][7] = 0x5C000000u + (u32)k * 0x600000u;
                display.reg[k][8] = display.reg[k][7] + 0x300000u;
            }
        } else if (is(word[0], L"display-speaks") && count >= 2) {
            wstr_copy(display.speaks, countof(display.speaks), word[1]);
        } else if (is(word[0], L"display-plane") && count >= 6 && number(word[1], 10) >= 1 && number(word[1], 10) <= DISPLAY_PLANES) {
            u32 *r = display.reg[number(word[1], 10) - 1];
            r[0] = 0x1001;
            r[1] = 768;
            r[3] = (u32)number(word[2], 10);
            r[4] = (u32)number(word[3], 10);
            r[5] = (u32)number(word[4], 10);
            r[6] = (u32)number(word[5], 10);
            r[7] = 0x5C000000u + (u32)(number(word[1], 10) - 1) * 0x600000u;
            r[8] = r[7] + 0x300000u;
        } else if (is(word[0], L"display-writes") && count >= 2 && number(word[1], 10) >= 1 && number(word[1], 10) <= DISPLAY_PLANES) {
            display.may[number(word[1], 10)] = 1;
        } else if (is(word[0], L"display-noopen") && count >= 2) {
            display.no_open = (u32)number(word[1], 10);
        } else if (is(word[0], L"display-noread") && count >= 2) {
            display.no_read = (u32)number(word[1], 10);
            display.no_read_from = count >= 3 ? (u32)number(word[2], 10) : 1;
            display.no_read_until = count >= 4 ? display.no_read_from + (u32)number(word[3], 10) : 0;
        } else if (is(word[0], L"display-nowrite") && count >= 2) {
            display.no_write = (u32)number(word[1], 10);
            display.no_write_from = count >= 3 ? (u32)number(word[2], 10) : 1;
            display.no_write_until = count >= 4 ? display.no_write_from + (u32)number(word[3], 10) : 0;
        } else if (is(word[0], L"display-write-lies")) {
            display.lies_from = count >= 2 ? (u32)number(word[1], 10) : 1;
        } else if (is(word[0], L"display-odd")) {
            display.odd = 1;
        } else if (is(word[0], L"display-register") && count >= 3 && number(word[1], 16) >= DISPLAY_LOWEST && number(word[1], 16) <= DISPLAY_HIGHEST) {
            display.other[number(word[1], 16) - DISPLAY_LOWEST] = (u32)number(word[2], 16);
            display.other_set[number(word[1], 16) - DISPLAY_LOWEST] = 1;
        } else if (is(word[0], L"display-norest") && count >= 2) {
            display.no_rest = (u32)number(word[1], 10);
        } else if (is(word[0], L"display-turns")) {
            display.turns = 1;
        } else if (is(word[0], L"display-noshown") && count >= 2) {
            display.no_shown = (u32)number(word[1], 10);
        } else if (is(word[0], L"display-shown-odd")) {
            display.shown_odd = 1;
        } else if (is(word[0], L"display-sets-place") && count >= 4) {
            display.sets_plane = (u32)number(word[1], 10);
            display.sets[3] = (u32)number(word[2], 10);
            display.sets_at = (u32)number(word[3], 10);
            display.sets_place_only = 1;
        } else if (is(word[0], L"display-sets") && count >= 7) {
            display.sets_plane = (u32)number(word[1], 10);
            display.sets[0] = (u32)number(word[2], 10);
            display.sets[1] = (u32)number(word[3], 10);
            display.sets[2] = (u32)number(word[4], 10);
            display.sets[3] = (u32)number(word[5], 10);
            display.sets_at = (u32)number(word[6], 10);
        } else if (is(word[0], L"target-dies")) {
            target_dies = 1;
        } else if (is(word[0], L"target-unanswered")) {
            target_unanswered = 1;
        } else if (is(word[0], L"notarget")) {
            target.cannot_start = 1;
        } else if (is(word[0], L"target-slow") && count >= 2) {
            target.slow = (u32)number(word[1], 10);
        } else if (is(word[0], L"target-deaf") && count >= 2) {
            target.deaf_numbers = is(word[1], L"numbers") || is(word[1], L"both");
            target.deaf_code = is(word[1], L"code") || is(word[1], L"both");
        } else if (is(word[0], L"session") && count >= 2) {
            session_at = (u32)number(word[1], 10);
        } else if (is(word[0], L"regshy")) {
            reg_shy = 1;
        } else if (is(word[0], L"listfail") && count >= 3 && listfault_count < countof(listfaults)) {
            listfaults[listfault_count].path = word[1];
            listfaults[listfault_count].after = 0;
            listfaults[listfault_count++].code = (u32)number(word[2], 10);
        } else if (is(word[0], L"listcut") && count >= 4 && listfault_count < countof(listfaults)) {
            listfaults[listfault_count].path = word[1];
            listfaults[listfault_count].after = (i32)number(word[2], 10);
            listfaults[listfault_count++].code = (u32)number(word[3], 10);
        } else if (is(word[0], L"crowd") && count >= 3 && crowd_count < countof(crowds)) {
            crowds[crowd_count].path = word[1];
            crowds[crowd_count++].count = (u32)number(word[2], 10);
        } else if (is(word[0], L"readfail") && count >= 4 && readfault_count < countof(readfaults)) {
            readfaults[readfault_count].suffix = word[1];
            readfaults[readfault_count].after = (u32)number(word[2], 10);
            readfaults[readfault_count].code = (u32)number(word[3], 10);
            readfaults[readfault_count++].ends = 0;
        } else if (is(word[0], L"readend") && count >= 3 && readfault_count < countof(readfaults)) {
            readfaults[readfault_count].suffix = word[1];
            readfaults[readfault_count].after = (u32)number(word[2], 10);
            readfaults[readfault_count].code = 0;
            readfaults[readfault_count++].ends = 1;
        } else if (is(word[0], L"window") && count >= 10 && window_count < countof(windows)) {
            Window *w = &windows[window_count++];
            w->handle = (uptr)number(word[1], 16);
            w->id = (u32)number(word[2], 16);
            w->shown = is(word[3], L"shown");
            w->x = (i32)number(word[4], 10);
            w->y = (i32)number(word[5], 10);
            w->w = (i32)number(word[6], 10);
            w->h = (i32)number(word[7], 10);
            w->class_ = word[8];
            w->title = word[9];
            w->hangs = count >= 11 && is(word[10], L"hangs");
        } else if ((is(word[0], L"guard") || is(word[0], L"device") || is(word[0], L"unused") || is(word[0], L"view")) && count >= 4 && mark_count < countof(marks)) {
            marks[mark_count].id = (u32)number(word[1], 16);
            marks[mark_count].from = (uptr)number(word[2], 16);
            marks[mark_count].to = (uptr)number(word[3], 16);
            marks[mark_count++].kind = is(word[0], L"guard") ? IS_GUARD : is(word[0], L"device") ? IS_DEVICE : is(word[0], L"view") ? IS_VIEW : IS_UNUSED;
        } else if (is(word[0], L"down") && count >= 2) {
            down_at = (u32)number(word[1], 10);
        } else if (is(word[0], L"noquery")) {
            no_query = 1;
        } else if (is(word[0], L"noself")) {
            no_self = 1;
        } else if (is(word[0], L"oddquery")) {
            odd_query = 1;
        } else if (is(word[0], L"lumped")) {
            lumped = 1;
        } else if (is(word[0], L"selfextent") && count >= 2) {
            self_extent = (u32)number(word[1], 16);
        } else if (is(word[0], L"nosecond") && count >= 2) {
            no_second = (u32)number(word[1], 10);
        } else if (is(word[0], L"deadsecond")) {
            dead_second = 1;
        } else if (is(word[0], L"noproof")) {
            no_proof = 1;
        } else if (is(word[0], L"unguarded")) {
            unguarded = 1;
        } else if (is(word[0], L"hangsecond")) {
            hang_second = 1;
        } else if (is(word[0], L"screen") && count >= 3) {
            screen_w = (i32)number(word[1], 10);
            screen_h = (i32)number(word[2], 10);
        } else if (is(word[0], L"noprograms")) {
            no_programs = 1;
        } else if (is(word[0], L"arrives") && count >= 2) {
            arrives_after = (u32)number(word[1], 10);
            absent = 1;
        } else if (is(word[0], L"again") && count >= 2) {
            again_after = (u32)number(word[1], 10);
        } else if (is(word[0], L"flash") && count >= 2) {
            flash_at = (u32)number(word[1], 10);
        } else if (is(word[0], L"cached")) {
            cached = 1;
        } else if (is(word[0], L"trace")) {
            trace = 1;
        } else if (is(word[0], L"qt")) {
            qt.there = 1;
        } else if (is(word[0], L"qt-nolibrary") && count >= 2) {
            qt.no_library = word[1];
        } else if (is(word[0], L"qt-lacks") && count >= 2 && qt.lacks_count < countof(qt.lacks)) {
            qt.lacks[qt.lacks_count++] = word[1];
        } else if (is(word[0], L"qt-view") && count >= 2) {
            qt.view_state = (i32)number(word[1], 10);
        } else if (is(word[0], L"qt-refuses-pages")) {
            qt.refuses_pages = 1;
        } else if (is(word[0], L"qt-plain")) {
            qt.plain = 1;
        } else if (is(word[0], L"qt-silent-load")) {
            qt.silent_load = 1;
        } else if (is(word[0], L"qt-refuses")) {
            qt.refuses = 1;
        } else if (is(word[0], L"car") && count >= 2 && car_step_count < countof(car_steps)) {
            i32 k;
            for (k = 0; k < countof(car_steps[0].word); k++) car_steps[car_step_count].word[k] = k < count ? word[k] : NULL;
            car_steps[car_step_count++].count = count;
        } else if (!car_line(word, count)) {
            say("standin.txt: this line is not understood, or there are too many of its kind: %w", word[0]);
            leave(9);
        }
    }
}

/* ---- taking the system's place ---- */

void standin_install(void)
{
    static wch folder[REAL_CAP];
    const wch *p = rt_cmdline;
    void *kernel = rt_library((const wch *)L"kernel32.dll");
    i32 n = 0, i;
    int quoted = 0;
    real = os;
    leave = (void (*)(u32))rt_symbol(kernel, "ExitProcess");
    current_thread = (u32 (*)(void))rt_symbol(kernel, "GetCurrentThreadId");
    /* From here on nothing of the PC may be reached through the names the program uses for the unit. */
    for (; *p; p++)
        if (p[0] == '-' && p[1] == '-' && p[2] == 'u' && p[3] == 'n' && p[4] == 'i' && p[5] == 't' && p[6] == ' ') break;
    if (!*p) stop("this build runs only against a made-up unit: give --unit FOLDER");
    for (p += 7; *p == ' '; p++) {
    }
    for (; *p && (quoted || *p != ' ') && n < REAL_CAP - 1; p++) {
        if (*p == '"')
            quoted = !quoted;
        else
            folder[n++] = *p;
    }
    folder[n] = 0;
    wfmt(root, REAL_CAP, "\\\\?\\%w\\root", folder);
    unit_folder = folder;
    read_description(folder);
    if (!no_self && program_count < countof(programs) && span_count < countof(spans)) {
        /* This program itself runs on the unit too: 64 kB at the usual place, with a header. */
        Program *p = &programs[program_count++];
        memset(p, 0, sizeof *p);
        p->id = OWN_ID;
        for (i = wstr_len(self_path) - 1; i > 0 && self_path[i - 1] != '\\'; i--) {
        }
        p->exe = self_path + i;
        p->base = 0x10000;
        p->header = 0x10000;
        p->extent = self_extent;
        spans[span_count].id = OWN_ID;
        spans[span_count].from = 0x10000;
        spans[span_count++].to = 0x20000;
    }
    for (i = wstr_len(self_path) - 1; i > 0 && self_path[i] != '\\'; i--) {
    }
    wstr_copy(data_root, PATH_CAP, self_path);
    data_root[i] = 0;
    if (wstr_ends_nocase(data_root, L"\\app")) data_root[wstr_len(data_root) - 4] = 0;
    wstr_cat(data_root, PATH_CAP, L"\\data");
    /* One made-up unit is one unit: two programs started against it see each other, and none else. */
    unit_tag = crc32_update(0, folder, (uptr)n * sizeof(wch));

    os.CreateFileW = s_CreateFileW;
    os.WriteFile = s_WriteFile;
    os.ReadFile = s_ReadFile;
    os.FlushFileBuffers = s_FlushFileBuffers;
    os.CloseHandle = s_CloseHandle;
    os.CreateDirectoryW = s_CreateDirectoryW;
    os.GetFileAttributesW = s_GetFileAttributesW;
    os.FindFirstFileW = s_FindFirstFileW;
    os.FindNextFileW = s_FindNextFileW;
    os.FindClose = s_FindClose;
    os.GetDiskFreeSpaceExW = s_GetDiskFreeSpaceExW;
    os.GetModuleFileNameW = s_GetModuleFileNameW;
    os.GetStoreInformation = s_GetStoreInformation;
    os.OpenProcess = s_OpenProcess;
    os.ReadProcessMemory = s_ReadProcessMemory;
    os.VirtualQueryEx = s_VirtualQueryEx;
    os.CreateToolhelp32Snapshot = s_CreateToolhelp32Snapshot;
    os.Process32First = s_Process32First;
    os.Process32Next = s_Process32Next;
    os.Module32First = s_Module32First;
    os.Module32Next = s_Module32Next;
    os.CloseSnapshot = s_CloseSnapshot;
    os.RegOpenKeyExW = s_RegOpenKeyExW;
    os.RegEnumKeyExW = s_RegEnumKeyExW;
    os.RegEnumValueW = s_RegEnumValueW;
    os.RegCloseKey = s_RegCloseKey;
    os.EnumWindows = s_EnumWindows;
    os.GetClassNameW = s_GetClassNameW;
    os.GetWindowRect = s_GetWindowRect;
    os.IsWindowVisible = s_IsWindowVisible;
    os.GetWindowThreadProcessId = s_GetWindowThreadProcessId;
    os.GetWindowLongW = s_GetWindowLongW;
    os.GetWindow = s_GetWindow;
    os.GetSystemMetrics = s_GetSystemMetrics;
    os.GetForegroundWindow = s_GetForegroundWindow;
    os.SystemParametersInfoW = s_SystemParametersInfoW;
    os.CreateProcessW = s_CreateProcessW;
    /* The three functions that write into another program are never this PC's: the program's list
     * gives them names no PC has (src/os_api.inc), and these stand in for them. */
    if (os.WriteProcessMemory || os.VirtualProtectEx || os.FlushInstructionCache)
        violation("a function of this PC that writes into another program was found by the program", L"(the list of system functions)");
    os.WriteProcessMemory = s_WriteProcessMemory;
    os.VirtualProtectEx = s_VirtualProtectEx;
    os.FlushInstructionCache = s_FlushInstructionCache;
    /* Nor is the one function that asks a device's driver: no driver of this PC is ever asked. */
    if (os.DeviceIoControl) violation("a function of this PC that asks a device's driver was found by the program", L"(the list of system functions)");
    os.DeviceIoControl = s_DeviceIoControl;
    os.WaitForSingleObject = s_WaitForSingleObject;
    os.GetExitCodeProcess = s_GetExitCodeProcess;
    os.CreateEventW = s_CreateEventW;
    /* Nor are the seven of version 0.8, through which the program meets the car's own programs: no lock, event or
     * shared memory of this PC is ever reached by a name the car uses. */
    if (os.CreateMutexW || os.ReleaseMutex || os.EventModify || os.CreateFileMappingW || os.MapViewOfFile || os.UnmapViewOfFile || os.CeSetThreadPriority)
        violation("a function of this PC for locks, events or shared memory was found by the program", L"(the list of system functions)");
    os.CreateMutexW = s_CreateMutexW;
    os.ReleaseMutex = s_ReleaseMutex;
    os.EventModify = s_EventModify;
    os.CreateFileMappingW = s_CreateFileMappingW;
    os.MapViewOfFile = s_MapViewOfFile;
    os.UnmapViewOfFile = s_UnmapViewOfFile;
    os.CeSetThreadPriority = s_CeSetThreadPriority;
    os.Sleep = s_Sleep;
    os.TerminateProcess = s_TerminateProcess;
    if (unguarded) os.AddVectoredExceptionHandler = NULL;
    os.DeleteFileW = s_DeleteFileW;
    os.RemoveDirectoryW = s_RemoveDirectoryW;
    memcpy(display.shown, display.reg, sizeof display.shown);
    say("a made-up unit from %w: %d programs, %d libraries, %d names in the system image, stick at %w", folder, program_count,
        library_count, rom_count, stick_root[0] ? stick_root : L"(none declared)");
    car_begin();
}

#endif
