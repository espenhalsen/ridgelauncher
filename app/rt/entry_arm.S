@ SPDX-License-Identifier: GPL-3.0-or-later
@ Copyright (C) 2026 Halsen Utvikling
@
@ Every place where the head unit's system calls into this program at an
@ address the program itself handed over: the start of the program, the start
@ of a thread, the callback used when listing windows, and the function that is
@ told of a fault. Each gets the same eight words. (The program has no window of its own on the unit, so there is
@ no window procedure and nothing that draws; see decision D-051.)
@
@ From version 0.4 the car's own libraries call into the program too, when it
@ shows its face through them (src/face.c): Qt hands it its messages, and the
@ car's interface library calls one of fifteen functions of an object the
@ program gave it. Those callers are ARM code like the system, and each of the
@ sixteen functions gets a stub of the same eight words.
@
@ Why they are needed. Everything the compiler produces for this target is
@ Thumb code, and it assumes that the stack pointer is a multiple of eight
@ whenever a function is entered. The unit's kernel is said to start a
@ program's first thread in ARM state, and the unit's calling convention
@ promises only a multiple of four. So each stub is ARM code, written out as
@ data, that keeps the old stack pointer in r4, rounds the stack pointer down
@ to a multiple of eight, calls the C function, and puts everything back:
@
@       push {r4, lr}
@       mov  r4, sp
@       bic  sp, sp, #7
@       ldr  r12, [pc, #8]      (the eighth word)
@       blx  r12
@       mov  sp, r4
@       pop  {r4, pc}
@       .long <the C function>
@
@ r0 to r3 pass through untouched, so the C function receives what the system
@ sent, and its return value in r0 goes back to the system. None of the
@ functions reads more than four arguments, so nothing is expected on the
@ stack.
@
@ The linker stores the address of anything in an executable section with its
@ lowest bit set. That bit is what makes blx enter Thumb state, and it is why
@ the C side clears it before handing a stub's own address to the system
@ (RT_ENTRY in rt.h). The build checks every stub in the finished image
@ (toolchain/pe.py). This file is linked first, so the stubs are the first
@ thing in the code.

        .syntax unified
        .text
        .p2align 2

        .macro  stub name, target
        .globl  \name
\name:
        .long   0xE92D4010
        .long   0xE1A0400D
        .long   0xE3CDD007
        .long   0xE59FC008
        .long   0xE12FFF3C
        .long   0xE1A0D004
        .long   0xE8BD8010
        .long   \target
        .endm

        stub    ridge_entry, ridge_start
        stub    ridge_thread_entry, ridge_thread
        stub    ridge_each_window_entry, ridge_each_window
        stub    ridge_fault_entry, ridge_fault
        stub    ridge_qt_message_entry, ridge_qt_message
        stub    ridge_car_0_entry, ridge_car_0
        stub    ridge_car_1_entry, ridge_car_1
        stub    ridge_car_2_entry, ridge_car_2
        stub    ridge_car_3_entry, ridge_car_3
        stub    ridge_car_4_entry, ridge_car_4
        stub    ridge_car_5_entry, ridge_car_5
        stub    ridge_car_6_entry, ridge_car_6
        stub    ridge_car_7_entry, ridge_car_7
        stub    ridge_car_8_entry, ridge_car_8
        stub    ridge_car_9_entry, ridge_car_9
        stub    ridge_car_10_entry, ridge_car_10
        stub    ridge_car_11_entry, ridge_car_11
        stub    ridge_car_12_entry, ridge_car_12
        stub    ridge_car_13_entry, ridge_car_13
        stub    ridge_car_14_entry, ridge_car_14
@ From version 0.8 the unit's own decoder calls into the program too, on threads
@ of its own (src/decode.c): three functions, each reading four arguments at most.
        stub    ridge_decoder_event_entry, ridge_decoder_event
        stub    ridge_decoder_emptied_entry, ridge_decoder_emptied
        stub    ridge_decoder_filled_entry, ridge_decoder_filled
@ From version 0.9 a second instance of the decoder's client has three of its
@ own (src/decode2.c), for the picture of the phone's second screen.
        stub    ridge_decoder2_event_entry, ridge_decoder2_event
        stub    ridge_decoder2_emptied_entry, ridge_decoder2_emptied
        stub    ridge_decoder2_filled_entry, ridge_decoder2_filled
@ And Qt calls one function more: when it has drawn a frame of the program's
@ view (src/face.c, src/picture.c). Qt hands it five arguments; the function
@ reads the first and no other.
        stub    ridge_qt_drawn_entry, ridge_qt_drawn

@ The one instruction that a copy of this program lets itself be changed at
@ (src/change.inc, rule 6; src/app.c). ARM code, written out as data like the
@ stubs above, so that the word that is changed is one whole instruction at an
@ address that is a multiple of four:
@
@       movw r0, #0x5A01        (changed to: movw r0, #0xA502)
@       bx   lr
@
@ The C side calls it at its address with the lowest bit cleared, which makes
@ the call enter ARM state; "bx lr" goes back to Thumb state by the bit the
@ caller's return address carries.

        .p2align 2
        .globl  ridge_proof_code
ridge_proof_code:
        .long   0xE3050A01
        .long   0xE12FFF1E

@ A probe for one thing the program cannot know about the unit: whether its
@ kernel keeps the state of conditional instructions when it interrupts a
@ thread or switches to another. In Thumb-2 an "it" instruction makes up to
@ four following instructions conditional, and what is left of that is kept in
@ the processor's status word. A kernel written before this instruction set
@ might not save all of it. If it did not, the instructions below that must
@ not run would now and then run.
@
@ u32 ridge_it_probe(u32 rounds): returns how many instructions ran that
@ should not have, plus one if the count of those that should run is off.
@ It is written here, by hand, so that no compiler can rearrange it.

        .thumb
        .p2align 2
        .globl  ridge_it_probe
        .def    ridge_it_probe
        .scl    2
        .type   32
        .endef
ridge_it_probe:
        movs    r2, #0                  @ ran, and should not have
        movs    r3, #0                  @ ran, and should have
        mov     r12, r0
        cbz     r0, 2f
1:
        cmp     r2, r2                  @ equal: "ne" is false
        itttt   ne
        addne   r2, r2, #1
        addne   r2, r2, #1
        addne   r2, r2, #1
        addne   r2, r2, #1
        cmp     r3, r3                  @ equal: every second one runs
        itete   eq
        addeq   r3, r3, #1
        addne   r2, r2, #1
        addeq   r3, r3, #1
        addne   r2, r2, #1
        subs    r0, r0, #1
        bne     1b
2:
        sub     r3, r3, r12, lsl #1     @ two for every round, so this is zero
        cmp     r3, #0
        it      ne
        addne   r2, r2, #1
        mov     r0, r2
        bx      lr
