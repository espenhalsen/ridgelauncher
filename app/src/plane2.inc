/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Included by planes.inc, at its end, and by nothing else in the program (a test program of its own includes it too:
 * tests/plane2_harness.c). It stands on what planes.inc has: the driver's name and the version it is asked for, the
 * driver's numbers for its calls and for a plane's registers, and the one function through which a register is read. */

/* ---- plane 2: the driver display's map, led to a picture of this program's own (from version 0.9; decision D-105) ----
 *
 * The phone's own view for the driver display is decoded by the face and drawn into two pictures of memory the car's
 * graphics library gave it (second_face.c). This part leads the display unit's plane 2 to the newest of them, for the
 * second keeper (second.c), which calls it from its own thread and from no other while it runs. The method is the
 * published one for this head unit (the design of version 0.9, section 4): both address registers written in one call to
 * the one picture just drawn, the car's own two noted on storage first and written back by whoever is left. The code and
 * its rules are ours, and so is everything below that the method does not say.
 *
 * THE RULES OF THIS PART, beside the ones at the head of planes.inc, which stand for everything else in that file:
 *
 *  A. ONLY PLANE 2, AND OF IT ONLY THE TWO REGISTERS THAT SAY WHERE ITS PICTURE LIES, with a mask of all ones. Leading: both
 *     to one picture of ours, so that whichever of its two the car's own turning has the display unit read, it reads the
 *     same; in one call, the published way, or, where the driver does not take the two in one call (the first write is read
 *     back to see), one a call, the form this program has used in the car for other registers of the same driver. The way
 *     back: each register that holds an address of ours to the car's own for it, one a call. Its size, its place and whether
 *     it is shown are never written here.
 *  B. ONLY WHERE THE PLANE IS FOUND AS THE CAR SETS IT UP: shown 640 by 480 at 0,0 with a line of 640, and, at the first
 *     leading, its two addresses not nought, not the same, and a whole picture or more apart. Looked at before the first
 *     write and again at every sixty-fourth asking; a plane that is no longer so has ours taken out of it and is left.
 *  C. ONLY TO AN ADDRESS OF THE UNIT'S OWN MEMORY as the display unit counts it: a multiple of a page, in the part the
 *     car's own two lie in, and neither of those two.
 *  D. ON RECORD FIRST: the car's two addresses, AND EVERY ADDRESS OF OURS before it is written (four at most at a time), in
 *     the program's data folder: plane2.txt and plane2.2.txt, written in turn, each whole, pushed down to storage and read
 *     back, and never over the newest whole one, so that a writing that is cut short leaves the record before it standing.
 *     Put back by whoever is left: when the face is gone, at the second keeper's end, at the plan's "restore", and at the
 *     next start. Two records that are there and can neither be read mean that nothing is led and nothing put back; one that
 *     cannot be read with no other beside it is the first writing ever made, cut short before anything was written to the
 *     plane, and counts as none.
 *  E. LOOKED AT BEFORE EVERY WRITE, AND ONLY WHAT IS OURS IS EVER WRITTEN OVER. A register holds ours when it holds an
 *     address the record names as ours; that is known after a new start of the program as well. Registers that hold the
 *     car's two again after ours stood there: the car has set the plane up anew, which is counted, and ours are written
 *     again; more than ten times within a minute, and the plane is left to the car. A register that holds anything else is
 *     someone else's: it is left as it stands, on the way back too, and this part gives the plane up for this start.
 *  F. WHAT THE DRIVER REFUSES IS SAID, ONCE FOR EACH KIND, WITH THE SYSTEM'S ERROR, and tried again half a second later;
 *     twenty refusals in a row, and the plane is left for this start. A driver that does not speak the version this program
 *     knows is asked nothing more. The first write is read back, and what the registers hold then is said.
 *  G. ITS OWN HANDLE ON THE DRIVER, asked the same question as the plan's (planes.inc, rule 2), so that the two threads
 *     share none. */
#define SECOND_PLANE 2u
#define SECOND_ACROSS 640u
#define SECOND_DOWN 480u
#define SECOND_MEMORY_FROM 0x40000000u /* the unit's own memory, as the display unit counts it */
#define SECOND_MEMORY_TO 0xC0000000u
#define LED2_FILE 8 /* plane2.txt, and plane2.2.txt behind it (os.c) */
#define LED2_OURS 4u
#define LED2_REFUSALS_MOST 20u
#define LED2_WAIT_MS 500u

static HANDLE led2_display = BAD_HANDLE;
static struct {
    u32 there;           /* the car's two addresses are on record: plane 2 may be led away from them */
    u32 car[2];
    u32 ours[LED2_OURS]; /* every address of this program's that may stand in a register of the plane; nought: none */
} led2, led2_saved;
static u32 led2_turn;    /* the number of the newest whole record */
static int led2_in = -1; /* which of the two files holds it; -1: neither */
static int led2_state;   /* 0: not looked for; 1: read in, or none was there; -1: two records are there and neither can be read */
static u32 led2_taken_back, led2_minute_from, led2_refused, led2_wait_from, led2_calls, led2_error;
static int led2_given_up, led2_said, led2_stands, led2_first_said, led2_one_a_call, led2_kind, led2_refusal_said, led2_back_said;

/* ---- the record (rule D) ---- */

static i32 led2_text(char *text, i32 cap, u32 turn)
{
    i32 n = fmt(text, cap, "ridge plane two 1\nturn %x\nthere %x\ncar %x %x\nours %x %x %x %x\n", turn, led2.there, led2.car[0], led2.car[1],
                led2.ours[0], led2.ours[1], led2.ours[2], led2.ours[3]);
    return n + fmt(text + n, cap - n, "sum %x\n", crc32_update(0, text, (uptr)n));
}

static int led2_write(void)
{
    static char text[240], back[260];
    HANDLE file;
    int which = led2_in == 0 ? 1 : 0, ok; /* never over the newest whole record */
    i32 n, m;
    if (led2_state == 1 && memcmp(&led2, &led2_saved, sizeof led2) == 0) return 1;
    n = led2_text(text, (i32)sizeof text, led2_turn + 1);
    file = changes_create(LED2_FILE + which);
    if (file == BAD_HANDLE) return 0;
    ok = file_write(file, text, (u32)n);
    if (os.FlushFileBuffers && !os.FlushFileBuffers(file)) ok = 0;
    file_close(file);
    if (ok) {
        m = changes_load(LED2_FILE + which, back, (i32)sizeof back);
        ok = m == n && memcmp(text, back, (uptr)n) == 0;
    }
    if (!ok) return 0; /* (the next writing goes to the same file again: the other one holds the record before this) */
    led2_turn++;
    led2_in = which;
    led2_saved = led2;
    led2_state = 1;
    return 1;
}

/* One of the two files read into `led2`. 1 when it holds a whole record: read as written, number for number, with its sum. */
static int led2_record(int which, u32 *turn)
{
    static char text[260], again[240];
    u32 values[8], count = 0, value, digits;
    i32 n = changes_load(LED2_FILE + which, text, (i32)sizeof text), m, i;
    if (n < 18 || n >= (i32)sizeof again || memcmp(text, "ridge plane two 1\n", 18) != 0) return 0;
    for (i = 18; i < n && count < 8; i++) { /* the eight numbers, each behind a space; the sum is the ninth */
        if (text[i] != ' ') continue;
        value = digits = 0;
        for (i++; i < n && ((text[i] >= '0' && text[i] <= '9') || (text[i] >= 'a' && text[i] <= 'f')); i++, digits++)
            value = value * 16 + (u32)(text[i] <= '9' ? text[i] - '0' : text[i] - 'a' + 10);
        if (!digits) return 0;
        values[count++] = value;
        i--;
    }
    if (count != 8) return 0;
    *turn = values[0];
    led2.there = values[1];
    led2.car[0] = values[2];
    led2.car[1] = values[3];
    memcpy(led2.ours, values + 4, sizeof led2.ours);
    m = led2_text(again, (i32)sizeof again, *turn);
    return m == n && memcmp(text, again, (uptr)n) == 0;
}

static void led2_load(void)
{
    u32 turn[2] = {0, 0};
    int there[2], whole[2], i, newest;
    if (led2_state) return;
    for (i = 0; i < 2; i++) {
        there[i] = changes_there(LED2_FILE + i);
        whole[i] = there[i] && led2_record(i, &turn[i]);
    }
    memset(&led2, 0, sizeof led2);
    memset(&led2_saved, 0, sizeof led2_saved);
    led2_turn = 0;
    led2_in = -1;
    if (whole[0] || whole[1]) {
        newest = whole[1] && (!whole[0] || turn[1] > turn[0]);
        if (!led2_record(newest, &led2_turn)) { /* (it was whole a moment ago) */
            memset(&led2, 0, sizeof led2);
            led2_state = -1;
            return;
        }
        led2_in = newest;
        led2_saved = led2;
        led2_state = 1;
    } else if (there[0] && there[1]) {
        led2_state = -1; /* one writing that was cut short cannot have done that (rule D) */
    } else {
        led2_state = 1; /* none was ever written, or the first one ever was cut short: nothing had been written to the plane */
    }
}

/* ---- the driver (rules F and G) ---- */

static void led2_close(void)
{
    if (led2_display != BAD_HANDLE && led2_display && os.CloseHandle) os.CloseHandle(led2_display);
    led2_display = BAD_HANDLE;
}

/* 1: open, and it speaks the version. 0: it could not be opened now. -1: it speaks another version. */
static int led2_open(void)
{
    HANDLE display;
    if (led2_display != BAD_HANDLE) return 1;
    if (!os.CreateFileW || !os.DeviceIoControl || !os.CloseHandle) return 0;
    led2_kind = 0;
    display = os.CreateFileW(display_name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, ATTR_NORMAL, NULL);
    if (display == BAD_HANDLE || !display) {
        led2_error = os.GetLastError ? os.GetLastError() : 0;
        return 0;
    }
    if (!os.DeviceIoControl(display, DISPLAY_SPEAKS, display_version, (u32)sizeof display_version, NULL, 0, NULL, NULL)) {
        os.CloseHandle(display);
        return -1;
    }
    led2_display = display;
    return 1;
}

/* So many of plane 2's registers from that one on, one call each. A call that fails lets the handle go: it is opened anew
 * at the next asking. 1, 0 or -1 as the opening. */
static int led2_registers(u32 from, u32 count, u32 *r)
{
    u32 i, returned;
    int open = led2_open();
    if (open <= 0) return open;
    for (i = 0; i < count; i++) {
        returned = 0;
        if (!register_ask(led2_display, plane_register(SECOND_PLANE, from + i), &r[from + i], &returned) || returned != 4u) {
            led2_error = os.GetLastError ? os.GetLastError() : 0;
            led2_kind = 1;
            led2_close();
            return 0;
        }
    }
    return 1;
}

/* One call into the driver: so many groups of a register of the two, a value and a mask of all ones (rule A). */
static int led2_call(u32 groups, const u32 *which, const u32 *values)
{
    u32 in[7], out[4], returned = 0, i;
    int open = led2_open();
    if (open <= 0) return open;
    in[0] = groups;
    for (i = 0; i < groups && i < 2; i++) {
        in[1 + 3 * i] = plane_register(SECOND_PLANE, PR_PICTURE_0 + which[i]);
        in[2 + 3 * i] = values[i];
        in[3 + 3 * i] = 0xFFFFFFFFu;
    }
    memset(out, 0, sizeof out);
    if (os.DeviceIoControl(led2_display, DISPLAY_WRITE, in, 4u + 12u * groups, out, (u32)sizeof out, &returned, NULL)) return 1;
    led2_error = os.GetLastError ? os.GetLastError() : 0;
    led2_kind = 2;
    led2_close();
    return 0;
}

/* Both registers to that one picture. */
static int led2_put(u32 address)
{
    static const u32 both[2] = {0, 1};
    u32 values[2], one;
    int took;
    values[0] = values[1] = address;
    if (!led2_one_a_call) return led2_call(2, both, values);
    for (one = 0; one < 2; one++)
        if ((took = led2_call(1, &one, &address)) <= 0) return took;
    return 1;
}

static int led2_fit(u32 address)
{
    return address >= SECOND_MEMORY_FROM && address < SECOND_MEMORY_TO - SECOND_ACROSS * SECOND_DOWN * 4u && !(address & 0xFFFu);
}

/* Rule E: does that register hold an address of this program's? */
static int led2_mine(const u32 *r, u32 which)
{
    u32 value = r[PR_PICTURE_0 + which], i;
    if (!led2.there || !value || value == led2.car[which]) return 0;
    for (i = 0; i < LED2_OURS; i++)
        if (led2.ours[i] == value) return 1;
    return 0;
}

/* Each register that holds ours gets the car's own for it, one a call; a register that holds anything else is not touched.
 * 1 when no register holds ours afterwards. */
static int led2_ours_out(u32 *r)
{
    u32 which;
    int any = 0;
    for (which = 0; which < 2; which++) {
        if (!led2_mine(r, which)) continue;
        any = 1;
        if (led2_call(1, &which, &led2.car[which]) <= 0) return 0;
    }
    if (!any) return 1;
    if (led2_registers(PR_PICTURE_0, 2, r) <= 0) return 0;
    return !led2_mine(r, 0) && !led2_mine(r, 1);
}

/* Which plane goes to which of the display unit's two outputs, four bits a plane: for the log. 1 when both were read. */
int plane2_shown(u32 *first, u32 *second)
{
    u32 returned = 0;
    *first = *second = 0;
    if (led2_open() <= 0) return 0;
    if (!register_ask(led2_display, REGISTER_SHOWN_FIRST, first, &returned) || returned != 4u ||
        !register_ask(led2_display, REGISTER_SHOWN_SECOND, second, &returned) || returned != 4u) {
        led2_close();
        return 0;
    }
    return 1;
}

/* 1 while something of this program's may stand in the plane, or the record cannot say. */
int plane2_on_record(void)
{
    led2_load();
    return led2_state < 0 || led2.there ? 1 : 0;
}

/* This part gives the plane up for this start: what is ours in it is taken out first, where the registers were read. What
 * could not be taken out stays on record, and the way back is asked for again by whoever leads (second.c goes by the record). */
static int led2_gives_up(u32 *r)
{
    led2_given_up = 1;
    if (led2.there && r) led2_ours_out(r);
    return -1;
}

/* Rule F: the driver said no. -1 when the plane is given up over it; 0: asked again later. */
static int led2_no(int took, u32 now)
{
    static const char *const what[3] = {"could not be opened", "refused the read of a register of plane 2", "refused the write of plane 2's addresses"};
    if (took < 0) {
        log_line("planes: the display driver does not speak the version this program knows: plane 2 is left alone by this start");
        led2_given_up = 1;
        return -1;
    }
    led2_wait_from = now ? now : 1;
    if (!(led2_refusal_said >> led2_kind & 1)) {
        led2_refusal_said |= 1 << led2_kind;
        log_line("planes: the display driver %s (error %u): it is tried again every half second, twenty times at most", what[led2_kind], led2_error);
    }
    if (++led2_refused < LED2_REFUSALS_MOST) return 0;
    log_line("planes: the display driver has said no %u times in a row: plane 2 is left alone by this start", led2_refused);
    led2_given_up = 1;
    return -1;
}

/* Plane 2's two address registers led to that picture. 1 when they hold it. 0: not now (asked again with the next picture).
 * -1: this part has given the plane up for this start, or may not touch it; the log says why, once. */
int plane2_lead(u32 address)
{
    u32 r[PLANE_READ], now = os_ticks(), i, free_at = LED2_OURS;
    int whole, took, known = 0;
    led2_load();
    if (led2_given_up) return -1;
    if (led2_state != 1) {
        if (!led2_said)
            log_line("planes: THE TWO RECORDS OF PLANE 2 ARE THERE AND NEITHER CAN BE READ: plane 2 is not led and not put back by this program; a "
                     "restart of the unit sets up every plane anew");
        led2_said = led2_given_up = 1;
        return -1;
    }
    if (led2_wait_from && now - led2_wait_from < LED2_WAIT_MS) return 0; /* rule F */
    /* Rule B: all twelve before the first write and at every sixty-fourth asking; the two addresses every time. */
    whole = !led2.there || !(led2_calls++ & 63u);
    memset(r, 0, sizeof r);
    took = whole ? led2_registers(0, PLANE_READ, r) : led2_registers(PR_PICTURE_0, 2, r);
    if (took <= 0) return led2_no(took, now);
    if (whole && (r[PR_SIZE_X] != SECOND_ACROSS || r[PR_SIZE_Y] != SECOND_DOWN || r[PR_PLACE_X] || r[PR_PLACE_Y] || r[PR_LINE] != SECOND_ACROSS)) {
        log_line("planes: plane 2 is not as the car sets it up for the driver display's map (shown %u by %u at %u,%u, a line of %u, its pictures "
                 "at %x and %x): it is left alone", r[PR_SIZE_X], r[PR_SIZE_Y], r[PR_PLACE_X], r[PR_PLACE_Y], r[PR_LINE], r[PR_PICTURE_0],
                 r[PR_PICTURE_1]);
        return led2_gives_up(r);
    }
    if (!led2.there) {
        u32 apart = r[PR_PICTURE_1] > r[PR_PICTURE_0] ? r[PR_PICTURE_1] - r[PR_PICTURE_0] : r[PR_PICTURE_0] - r[PR_PICTURE_1];
        if (!r[PR_PICTURE_0] || !r[PR_PICTURE_1] || apart < SECOND_ACROSS * SECOND_DOWN * 4u) {
            log_line("planes: plane 2's two pictures lie at %x and %x, which is not two pictures of the car's own: it is left alone", r[PR_PICTURE_0],
                     r[PR_PICTURE_1]);
            return led2_gives_up(NULL);
        }
        if (!led2_fit(address) || address == r[PR_PICTURE_0] || address == r[PR_PICTURE_1]) { /* rule C, before anything goes on record */
            log_line("planes: the picture handed over for plane 2 lies at %x, which is no address of the unit's memory this part may lead a plane "
                     "to: plane 2 is left alone", address);
            return led2_gives_up(NULL);
        }
        /* Rule D: the car's two, and ours, on record before the first write. */
        led2.there = 1;
        led2.car[0] = r[PR_PICTURE_0];
        led2.car[1] = r[PR_PICTURE_1];
        memset(led2.ours, 0, sizeof led2.ours);
        led2.ours[0] = address;
        if (!led2_write()) {
            led2 = led2_saved; /* as the newest whole record says: nothing has been written to the plane */
            log_line("planes: the car's two addresses of plane 2 could not be put on record: the plane is left alone");
            return led2_gives_up(NULL);
        }
        log_line("planes: plane 2 is shown %u by %u at %u,%u, its two pictures at %x and %x (mode %x): on record, and led to a picture of this "
                 "program's own from here", r[PR_SIZE_X], r[PR_SIZE_Y], r[PR_PLACE_X], r[PR_PLACE_Y], r[PR_PICTURE_0], r[PR_PICTURE_1], r[PR_MODE]);
    } else {
        if (r[PR_PICTURE_0] == led2.car[0] && r[PR_PICTURE_1] == led2.car[1]) {
            /* The car's own two stand there. After ours stood there, the car has set the plane up anew (rule E): counted once. */
            if (led2_stands) {
                led2_stands = 0;
                if (!led2_minute_from || now - led2_minute_from >= 60000) led2_minute_from = now ? now : 1, led2_taken_back = 0;
                if (++led2_taken_back > 10) {
                    log_line("planes: the car has set plane 2's two addresses back more than ten times within a minute: the plane is the car's, "
                             "and is left to it by this start");
                    return led2_gives_up(NULL);
                }
            }
        } else {
            for (i = 0; i < 2; i++)
                if (!led2_mine(r, i) && r[PR_PICTURE_0 + i] != led2.car[i]) {
                    /* Neither the car's own nor this program's (rule E). */
                    log_line("planes: plane 2's two addresses hold %x and %x, of which one is neither the car's own (%x, %x) nor an address this "
                             "program has on record as its own: someone else has the plane, and it is left alone by this start", r[PR_PICTURE_0],
                             r[PR_PICTURE_1], led2.car[0], led2.car[1]);
                    return led2_gives_up(r);
                }
            if (r[PR_PICTURE_0] == address && r[PR_PICTURE_1] == address) { /* it holds this very picture already */
                if (!led2_first_said) {
                    led2_first_said = 1;
                    log_line("planes: plane 2's two addresses hold %x in both: the first write was taken", address);
                }
                led2_refused = led2_wait_from = 0;
                led2_stands = 1;
                return 1;
            }
        }
        /* Rule C. */
        if (!led2_fit(address) || address == led2.car[0] || address == led2.car[1]) {
            log_line("planes: the picture handed over for plane 2 lies at %x, which is no address of the unit's memory this part may lead a plane "
                     "to: plane 2 is left alone", address);
            return led2_gives_up(r);
        }
        /* Rule D: an address of ours that is not on record yet goes there before it is written. */
        for (i = 0; i < LED2_OURS; i++) {
            if (led2.ours[i] == address) known = 1;
            else if (!led2.ours[i] && free_at == LED2_OURS) free_at = i;
        }
        if (!known) {
            if (free_at == LED2_OURS) {
                log_line("planes: a fifth picture of this program's was handed over for plane 2 within one leading (%x): more than this part keeps "
                         "on record; the plane is left alone by this start", address);
                return led2_gives_up(r);
            }
            led2.ours[free_at] = address;
            if (!led2_write()) {
                led2.ours[free_at] = 0;
                log_line("planes: the picture at %x could not be put on record: plane 2 gets the car's own two back and is left alone by this start", address);
                return led2_gives_up(r);
            }
        }
    }
    took = led2_put(address);
    if (!took && led2_kind == 2 && !led2_first_said && !led2_one_a_call) {
        /* The first write, both in one call, was refused: the other form at once (rule A). */
        led2_one_a_call = 1;
        log_line("planes: the display driver refused plane 2's two addresses in one call (error %u): they are written one a call from here", led2_error);
        took = led2_put(address);
    }
    if (took <= 0) return led2_no(took, now);
    if (!led2_first_said) {
        /* Rule F: the first write is read back, and what stands there decides. */
        if ((took = led2_registers(PR_PICTURE_0, 2, r)) <= 0) return led2_no(took, now);
        if ((r[PR_PICTURE_0] != address || r[PR_PICTURE_1] != address) && !led2_one_a_call) {
            log_line("planes: after the first write, both in one call, plane 2's two addresses hold %x and %x, not %x in both: the display driver "
                     "did not take the two in one call; they are written one a call from here", r[PR_PICTURE_0], r[PR_PICTURE_1], address);
            led2_one_a_call = 1;
            if ((took = led2_put(address)) <= 0 || (took = led2_registers(PR_PICTURE_0, 2, r)) <= 0) return led2_no(took, now);
        }
        led2_first_said = 1;
        log_line("planes: after the first write (%s) plane 2's two addresses hold %x and %x", led2_one_a_call ? "one a call" : "both in one call",
                 r[PR_PICTURE_0], r[PR_PICTURE_1]);
        if (r[PR_PICTURE_0] != address || r[PR_PICTURE_1] != address) {
            log_line("planes: that is not what was written (%x in both): plane 2 gets the car's own back where it holds this program's, and is left "
                     "alone by this start", address);
            return led2_gives_up(r);
        }
    }
    led2_refused = led2_wait_from = 0;
    led2_stands = 1;
    return 1;
}

/* Rule D: what is ours in the plane taken out, and the record emptied. 1 when nothing is left on record. */
int plane2_back(void)
{
    u32 r[PLANE_READ];
    int took;
    led2_load();
    if (led2_state != 1) return 0;
    if (!led2.there) {
        led2_close();
        return 1;
    }
    memset(r, 0, sizeof r);
    if ((took = led2_registers(PR_PICTURE_0, 2, r)) <= 0) {
        if (!led2_back_said)
            log_line("planes: PLANE 2 WAS NOT PUT BACK: the display driver %s (error %u); it stays on record", took < 0 ? "speaks another version"
                     : led2_kind ? "refused the read of its two addresses" : "could not be opened", led2_error);
        led2_back_said = 1;
        return 0;
    }
    if (r[PR_PICTURE_0] == led2.car[0] && r[PR_PICTURE_1] == led2.car[1]) {
        log_line("planes: plane 2's two addresses are the car's own, %x and %x: nothing to write, and it is taken off the record", led2.car[0], led2.car[1]);
    } else if (led2_mine(r, 0) || led2_mine(r, 1)) {
        if (!led2_ours_out(r)) {
            if (!led2_back_said)
                log_line("planes: PLANE 2 WAS NOT PUT BACK: its two addresses hold %x and %x, and the car's own are %x and %x; it stays on record",
                         r[PR_PICTURE_0], r[PR_PICTURE_1], led2.car[0], led2.car[1]);
            led2_back_said = 1;
            return 0;
        }
        if (r[PR_PICTURE_0] == led2.car[0] && r[PR_PICTURE_1] == led2.car[1])
            log_line("planes: plane 2 is put back: its two addresses are the car's own again, %x and %x", led2.car[0], led2.car[1]);
        else
            log_line("planes: this program's address is out of plane 2; its two addresses hold %x and %x, of which one is someone else's and is "
                     "left as it stands (the car's own were %x and %x)", r[PR_PICTURE_0], r[PR_PICTURE_1], led2.car[0], led2.car[1]);
    } else {
        /* Rule E: what is neither the car's nor ours is not written over on the way back either. */
        log_line("planes: plane 2's two addresses hold %x and %x, which this program did not write: they are left as they stand, and the plane "
                 "is taken off the record (the car's own were %x and %x)", r[PR_PICTURE_0], r[PR_PICTURE_1], led2.car[0], led2.car[1]);
    }
    led2.there = 0;
    memset(led2.ours, 0, sizeof led2.ours);
    led2_stands = led2_back_said = 0; /* (a plane given up stays given up by this start, and what was learnt of the driver stays) */
    led2_write();
    led2_close();
    return 1;
}

