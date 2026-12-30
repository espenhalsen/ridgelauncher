@ SPDX-License-Identifier: GPL-3.0-or-later
@ Copyright (C) 2026 Halsen Utvikling
@
@ The places where the car's phone link library calls into the piece (version
@ 0.9; docs/plans/2026-12-29-version-0.9-design.md, section 2), and the place
@ where the piece's reader thread begins.
@
@ The library is ARM code and calls through plain pointers, with a stack
@ pointer that is promised to be a multiple of four only; what the compiler
@ makes of the piece's own C is Thumb code that wants a multiple of eight. So
@ each entry is ARM code, written out as data like the program's own entries
@ (rt/entry_arm.S), that keeps the old stack pointer in a register it has put
@ away, rounds the stack pointer down, calls the C function, and puts
@ everything back.
@
@ Two of the three entries are not the last to act: the library called a
@ function of the car's own through the pointer the piece now stands at, and
@ that function is gone on into afterwards, with every register and the stack
@ exactly as the library left them. Its address is in the piece's table, where
@ our program writes it from outside before any pointer is led here
@ (piece.h: original_property at 0x18, original_session at 0x1C,
@ original_setup at 0x20; piece_unit.c fails the build if they move).
@
@ THE ENTRY FOR A SINGLE VALUE (led from the server). The C function is told
@ the stack pointer as it was at the entry, the key (r1, untouched) and where
@ the library will be returned to (lr).
@
@       push {r0, r1, r2, r3, r4, lr}
@       add  r0, sp, #24
@       mov  r2, lr
@       mov  r4, sp
@       bic  sp, sp, #7
@       ldr  r12, [pc, #16]     (the twelfth word: the C function)
@       blx  r12
@       mov  sp, r4
@       pop  {r0, r1, r2, r3, r4, lr}
@       ldr  r12, [pc, #4]      (the thirteenth word: the table)
@       ldr  pc, [r12, #0x18]   (the car's own function)
@
@ THE ENTRY FOR A NEW SESSION (led from the server). The car's own function
@ first, with r0 to r2 as they came; then the C function with the server and
@ the session, which were kept in r4 and r5.
@
@       push {r4, r5, r6, lr}
@       mov  r4, r0
@       mov  r5, r1
@       ldr  r12, [pc, #36]     (the fifteenth word: the table)
@       ldr  r12, [r12, #0x1C]  (the car's own function)
@       blx  r12
@       mov  r0, r4
@       mov  r1, r5
@       mov  r6, sp
@       bic  sp, sp, #7
@       ldr  r12, [pc, #12]     (the sixteenth word: the C function)
@       blx  r12
@       mov  sp, r6
@       pop  {r4, r5, r6, pc}
@
@ THE ENTRY AT THE END OF A SET-UP (led from a session). The C function is
@ told the stack pointer as it was, the request (the library keeps it in r9),
@ where the library will be returned to, and the session (r0).
@
@       push {r0, r1, r2, r3, r4, lr}
@       mov  r3, r0
@       add  r0, sp, #24
@       mov  r1, r9
@       mov  r2, lr
@       mov  r4, sp
@       bic  sp, sp, #7
@       ldr  r12, [pc, #16]     (the fourteenth word: the C function)
@       blx  r12
@       mov  sp, r4
@       pop  {r0, r1, r2, r3, r4, lr}
@       ldr  r12, [pc, #4]      (the fifteenth word: the table)
@       ldr  pc, [r12, #0x20]   (the car's own function)
@
@ The build reads every word of the three back out of the finished image and
@ compares it with the list above (app/build.py).

        .syntax unified
        .text
        .p2align 2

        .globl  piece_entry_property
piece_entry_property:
        .long   0xE92D401F
        .long   0xE28D0018
        .long   0xE1A0200E
        .long   0xE1A0400D
        .long   0xE3CDD007
        .long   0xE59FC010
        .long   0xE12FFF3C
        .long   0xE1A0D004
        .long   0xE8BD401F
        .long   0xE59FC004
        .long   0xE59CF018
        .long   piece_property_c
        .long   piece_table

        .globl  piece_entry_session
piece_entry_session:
        .long   0xE92D4070
        .long   0xE1A04000
        .long   0xE1A05001
        .long   0xE59FC024
        .long   0xE59CC01C
        .long   0xE12FFF3C
        .long   0xE1A00004
        .long   0xE1A01005
        .long   0xE1A0600D
        .long   0xE3CDD007
        .long   0xE59FC00C
        .long   0xE12FFF3C
        .long   0xE1A0D006
        .long   0xE8BD8070
        .long   piece_table
        .long   piece_session_c

        .globl  piece_entry_setup
piece_entry_setup:
        .long   0xE92D401F
        .long   0xE1A03000
        .long   0xE28D0018
        .long   0xE1A01009
        .long   0xE1A0200E
        .long   0xE1A0400D
        .long   0xE3CDD007
        .long   0xE59FC010
        .long   0xE12FFF3C
        .long   0xE1A0D004
        .long   0xE8BD401F
        .long   0xE59FC004
        .long   0xE59CF020
        .long   piece_setup_c
        .long   piece_table

@ Where the reader thread begins: the system calls it like any thread's start,
@ with one word. The same eight words as the program's own entries.
        .globl  piece_entry_thread
piece_entry_thread:
        .long   0xE92D4010
        .long   0xE1A0400D
        .long   0xE3CDD007
        .long   0xE59FC008
        .long   0xE12FFF3C
        .long   0xE1A0D004
        .long   0xE8BD8010
        .long   piece_thread_c
