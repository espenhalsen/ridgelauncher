/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* A press in the phone's picture, handed on to the phone program (from version 0.8).
 *
 * How touches reach the phone in the car (read in the car's own code; the design of version 0.8,
 * section 13): the phone program has a thread that is told of every touch on the screen by the
 * touch panel itself and keeps the last sixty, each with the finger's number, the time of the
 * panel's own frame, whether it touches, and where. It sends none of them to the phone by
 * itself. Whoever has the touched thing on the screen says so: with a notice that carries a
 * finger's number and a time. The phone program then looks among the touches it kept for the one
 * of that finger with exactly that time, and sends it and what follows of that finger to the
 * phone, each point counted from the left and top of its area for touches.
 *
 * When this program's own view is in front, the touches go to this program, and nobody gives
 * that notice. So this file gives it: when the view says that a press began in the picture, the
 * keeper finds, among the touches the phone program kept, the beginning of the newest press, and
 * gives the notice with that finger and that time, through the one function of the car's library
 * that is there for it. No point is sent by this program: the phone program uses its own.
 *
 * The library takes for granted that the program calling it has one object of the library's own.
 * A program that has none makes it first, in memory of its own (the library's own function for
 * making it says where it is); without it the notice reads through a pointer that is nought.
 *
 * Which program does what: the keeper, in the program that carries out the plan, has the hand on the phone program and finds
 * the touch (phone.c). The notice itself is given here, in the face: it is a call into a library of the car's, and a fault in it
 * ends the program it is given from. The face is the program that may end: the keeper takes that for a large view that is
 * left, gives the screen back and puts everything back. So nothing in this file is ever called from the keeper. */
#include "jobs.h"
#include "phone.h"

#if RIDGE_CE

#define TOUCH_LIBRARY L"IPILib.dll"

enum { T_NOTICE, T_THE_ONE, T_MAKE, T_COUNT };
static const char *const touch_wanted[T_COUNT] = {
    "?NotifyTouchEvent@IPI_DiPO@@SA?AW4IPI_RESULT@@EPAKK@Z",
    "?GetInstance@IPI_ExternalInterface@@KAPAV1@XZ",
    "??_FIPI_ExternalInterface@@QAAXXZ",
};
static void *touch_found[T_COUNT];
static u8 the_one[2048]; /* room for the library's one object: it is at least 0x26C bytes, as its own making writes it */
static int touch_state;  /* 0: not looked at; 1: the notice can be given; -1: it cannot, and none is ever given by this start */

/* 1 when the notice can be given: the library and its three functions are there, and its one object exists. */
int touch_there(void)
{
    void *library, *object;
    i32 i;
    if (touch_state) return touch_state == 1;
    touch_state = -1;
    library = rt_library(TOUCH_LIBRARY);
    if (!library) {
        log_line("touch: the car's library for it is not there: no press is handed on");
        return 0;
    }
    for (i = 0; i < T_COUNT; i++) {
        touch_found[i] = rt_symbol(library, touch_wanted[i]);
        if (!touch_found[i]) {
            log_line("touch: the car's library has no %s: no press is handed on", touch_wanted[i]);
            return 0;
        }
    }
    object = ((void *(*)(void))touch_found[T_THE_ONE])();
    if (!object) {
        memset(the_one, 0, sizeof the_one);
        ((void (*)(void *))touch_found[T_MAKE])(the_one);
        object = ((void *(*)(void))touch_found[T_THE_ONE])();
        log_line("touch: this program had none of the library's one object; made one, and the library %s", object ? "has it" : "still has none");
    }
    if (!object) return 0; /* without it the notice would read through a pointer that is nought */
    touch_state = 1;
    return 1;
}

/* The notice: this finger, whose touch the phone program kept with this time, began a press in the phone's picture. What the
 * library answers is handed back; nought is its word for "done". */
u32 touch_notice(u32 finger, u32 time)
{
    u32 fingers[4] = {finger, 0, 0, 0};
    if (!touch_there()) return 0xFFFFFFFFu;
    return ((u32 (*)(u32, const u32 *, u32))touch_found[T_NOTICE])(1, fingers, time);
}

/* 1: the touch library ended this program the last time a notice was given, and is left out by this face (os.c, the marks). */
int touch_left_out(void)
{
    static int asked, marked;
    if (!asked) {
        asked = 1;
        marked = part_marked("touch");
        if (marked)
            log_line("touch: the car's library ended this program the last time a notice was given (its mark stands): none is given until a plan begins "
                     "the keeper anew");
    }
    return marked;
}

/* The face's part: when the keeper has found a press, the notice of it is given, and the keeper told what the library answered. */
static void follow_once(void)
{
    static u32 given;
    u32 finger = 0, time = 0, answer;
    if (!phone_face_notice(&finger, &time)) return;
    if (touch_left_out()) {
        phone_face_noticed(0xFFFFFFFEu); /* left out */
        return;
    }
    part_enter(PART_TOUCH); /* for the fault handler's mark (os.c): a call into the car's library is being made */
    answer = touch_notice(finger, time);
    part_leave(PART_TOUCH);
    phone_face_noticed(answer);
    if (given++ < 4) log_line("touch: the notice of a press is given: finger %u, kept with the time %u; the car's library answers %u", finger, time, answer);
}

/* A thread of the face's that asks every few milliseconds, for as long as the face lives: a press is to reach the phone while the
 * finger is still down. */
static volatile int following, follow_stop;

static u32 follow_run(void *unused)
{
    (void)unused;
    while (!follow_stop) {
        follow_once();
        os_sleep(8);
    }
    following = 0;
    return 0;
}

int touch_follow_start(void)
{
    static ThreadStart start = {follow_run, NULL};
    if (following) return 1;
    follow_stop = 0;
    following = 1;
    if (!os_thread(&start)) following = 0;
    if (following) log_line("touch: the face follows the keeper's word of a press from now on");
    return following;
}

void touch_follow_stop(void)
{
    u32 waited;
    follow_stop = 1;
    for (waited = 0; following && waited < 500; waited += 10) os_sleep(10);
}
#endif
