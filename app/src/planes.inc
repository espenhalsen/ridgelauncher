/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The planes of the display unit: reading where each one is shown, and moving one of them
 * (decision D-079; docs/vehicle/display-planes.md; docs/tests/T-0015).
 *
 * Included by copy.c, after change.inc, and by nothing else. It exists in the unit's program
 * only. What the centre screen shows is put together from up to eight planes. Each has a size
 * and a place on the screen, kept in registers of the display unit, and the car's display driver
 * reads and writes those registers for any program that asks, by numbers of its own. This file
 * asks the driver and nothing else: no graphics library is loaded, no window is made, nothing is
 * drawn (decision D-051 stands).
 *
 * Nothing here lasts. A register holds what was written until someone writes it again; a
 * restart of the unit sets every plane up anew.
 *
 * THE RULES. Each is kept by the code below, not by whoever writes the plan.
 *
 * 1. THE STICK'S WORD. No register is written unless the stick holds RIDGE\write.txt, the same
 *    word that lets memory be changed (change.inc, rule 1). Reading needs no word.
 *
 * 2. THE DRIVER HAS TO BE THE ONE THAT WAS READ. The driver is opened by its name and asked
 *    whether it speaks version 11.103, with the same call the car's own graphics library opens
 *    it with. A driver that says no, or that cannot be asked, is closed again and asked nothing
 *    more: its numbers for the registers may be other ones. It is opened once for a plan, at the
 *    first line that needs it, and kept until the plan has ended, as each of the car's own
 *    programs keeps one handle for as long as it runs: a plan that reads the planes every ten
 *    seconds for an hour does not open and close the car's driver hundreds of times. A handle
 *    over which a call failed is let go when the line it failed in is done, and the next line
 *    opens the driver anew and asks it again; but for a reading that got an answer for another
 *    plane over the same handle, which keeps it: one plane the driver does not give must not
 *    have the driver opened and closed at every reading either. What the driver hands back
 *    where it is not what this file knows is written to the log, with what the system said.
 *
 * 3. ONLY WHAT A LINE NAMES, AND ONLY THE PHONE PICTURE'S PLANE.
 *
 *      planes
 *          read, for each of the eight planes, how it is mixed, the line length of its picture,
 *          its size and place on the screen, where its picture lies and where in it the shown
 *          part begins, and write that down; nothing is written to the display, but for rule 8
 *      stick SECONDS planes EVERY
 *          (copy.c) while the plan waits for the phone cable to be taken out, the same reading
 *          every so many seconds: what the planes hold through the whole of a phone session
 *      plane 4 from W,H to W2,H2 top Y
 *          if plane 4 is shown W by H now, show W2 by H2 of it, with its top edge Y down the
 *          screen; how far in from the left it lies is left as it is
 *      restore
 *          (with the words that were changed) put the plane back where it was
 *
 *    Half a line is never acted on. Plane 4 is the phone picture's; no line moves another.
 *
 * 4. ONLY WHERE WHAT IS EXPECTED IS FOUND, AND ONLY INSIDE THE SCREEN. The plane's registers
 *    are read first. If the plane is not shown at the size the line expects, or does not lie
 *    inside the screen of 768 by 1024 as it is found, nothing is written. What is asked for has
 *    to lie inside the screen as a whole, and the plane's own picture is that large, so that
 *    nothing beyond it can be shown. Of the plane's registers only four are ever written: its
 *    size and its place, each across and down, each with the mask the car's own library uses
 *    for them, and each in a call of its own, so that their order does not rest on how the
 *    driver takes several at once. When a plane is made larger it is moved first and made
 *    larger then, and the other way round when it is made smaller: what stands in the registers
 *    between the two is inside the screen too.
 *
 * 5. READ BACK, WRITTEN DOWN. After the writes the four registers are read again, and once more
 *    a moment later if they do not hold what was written yet; what they hold then decides, not
 *    what the driver said of the writes. The log and the list get what stood there and what
 *    stands there now.
 *
 * 6. A WAY BACK. Before a register is written, where the plane was is put on record: in memory,
 *    and in the program's data folder (planes.txt), written whole, pushed down to storage and
 *    read back. A plane that cannot be put on record is not moved. One plane is on record at a
 *    time: a second move waits for "restore". Once a write has been tried the record stays,
 *    whatever the registers said right afterwards: a driver may carry a write out a moment
 *    later. The move on record made again is no second move: where a line asks for exactly
 *    what is on record, and every register of the plane holds either what it held before or
 *    what the move was to give (the driver refused a write for a moment, or the car set the
 *    plane back), the line writes what is missing, and the record stays as it was written
 *    before the first try. "restore" reads the plane and goes register by register: one that
 *    holds what this program wrote is put back to what it held before; one that holds what it
 *    held before is
 *    as it should be; one that holds a third number has been set by someone else since and is
 *    the car's own again, left alone. So a plane of which the car has moved one edge still gets
 *    this program's other numbers taken out of it. Only where its old numbers, with what someone
 *    else has set, would make the plane reach further beyond the screen than it does as it
 *    stands is nothing written, and the record stays: a plane the car has itself put so that it
 *    reaches beyond the screen is the car's, and this program's numbers are taken out of it
 *    where that makes it reach no further. A plane the car has given a size of nothing, as it
 *    may to hide it, reaches nowhere: this program's place is taken out of it like any other
 *    number. When no register
 *    holds a number of this program's any more, the record is empty. A record that is there and
 *    cannot be read means that nothing is moved and nothing is put back.
 *
 * 7. NOTHING ELSE THAT CHANGES ANYTHING. No other call is made into the driver that does
 *    anything: no picture is turned, no plane is shown or hidden, no address is written. One
 *    more call only asks (rule 9): which of its two pictures each plane shows, the question the
 *    renderer of the phone picture itself puts to the driver before every picture it draws.
 *
 *    What was changed in a program's memory because the plane stood moved ("needs plane N",
 *    change.inc rule 7) goes back as soon as a reading finds the plane no longer standing as
 *    this program put it, or no longer on record: three tries in a plan at most, and from the
 *    first of them no later line of that plan changes anything.
 *
 * 8. A PLANE THIS PROGRAM MOVED IS NOT LEFT OUTSIDE THE SCREEN. The car may set a register of the
 *    plane while it stands moved: its place and not its size, for one. Then a height of this
 *    program's and a place of the car's can reach below the screen's last line together, which
 *    neither wrote. Every reading of the planes looks at the plane on record, and so does the
 *    line that moved it, after its own read-back. If the plane reaches beyond the screen, this
 *    program's numbers are taken out of it at once, by the way back of rule 6 and under its
 *    rules, without waiting for the line "restore". It is tried three times in a plan at most;
 *    after that the record stays for "restore". A plane of no size reaches nowhere and is left
 *    for "restore".
 *
 * 9. EVERY REGISTER THE CAR'S OWN LIBRARY NAMES IS READ, AND NO OTHER. The car's graphics library
 *    holds a table of 208 registers of the display unit by the driver's numbers, and a function
 *    that reads each of them with one call, for its makers (docs/vehicle/display-planes.md). A
 *    reading of the planes reads the same ones in the same way: the twelve of each plane first,
 *    as the rules above need them, and then the rest, among them the one that says which plane
 *    lies over which. A number the library has no name for is never asked for, but two (from
 *    version 0.8.3, decision D-105): 0x27C and 0x27D, which the library itself writes when it
 *    shows and hides a plane, four bits a plane, one register for each of the display unit's two
 *    outputs (read from the library's own code; docs/vehicle/display-planes.md). They say which
 *    plane goes to which screen, and they are read like every other, one number a call. Then four of
 *    them, the unit's status and where the phone plane's picture lies, are read eight times
 *    more, and each time the driver is asked which of its two pictures each plane shows (the
 *    renderer draws every new picture into the one that is not shown, and has the plane
 *    turned): whether these change within a moment is the sign of pictures still coming. The
 *    eight looks lie unevenly apart, 7 to 29 ms, so that no steady rate of pictures falls in
 *    step with them: at sixty pictures a second a plane is turned twice in 33 ms, and looks 30
 *    ms apart would find it the same every time. What all of this gives, or does not give,
 *    changes nothing in what the rules above go by: it is written down and no more, with how
 *    many bytes the driver handed back; a driver that gives none of the registers, or refuses
 *    the question, is not asked for them again in that plan. */

#if RIDGE_CE

#define DISPLAY_SPEAKS 0x12090003u /* "do you speak this version": the text is handed in, with its end mark */
#define DISPLAY_READ 0x8000000Cu   /* one register number in, four bytes; its value out, four bytes (as the car answered in T-0015) */
#define DISPLAY_WRITE 0x80000008u  /* a count and that many groups of register number, value and mask in */
#define DISPLAY_SHOWN 0x80000018u  /* "which of its two pictures does each plane show": twelve bytes out, one bit a plane in the first four */
#define PLANES 8u
#define PLANE_FIRST 0x197u /* the driver's number for the first register of plane 1 */
#define PLANE_STEP 24u     /* and how many numbers each plane has */
#define PLANE_READ 12u     /* the registers read of each plane: the ones the car's own set-up writes, in the driver's order */
enum { PR_MODE, PR_LINE, PR_ALPHA, PR_SIZE_X, PR_SIZE_Y, PR_PLACE_X, PR_PLACE_Y, PR_PICTURE_0, PR_PICTURE_1, PR_PICTURE_2, PR_START_X, PR_START_Y };
#define PLANE_MASK 0xFFFu /* what the car's own library writes a size or a place with */
#define SCREEN_ACROSS 768u
#define SCREEN_DOWN 1024u
#define PHONE_PLANE 4u
#define PLANES_TEXT 400
#define PLANES_HEAD "ridge moved plane 1 "

static const wch display_name[] = {'D', 'T', 'D', '1', ':', 0};
static const wch display_version[] = {'1', '1', '.', '1', '0', '3', 0};

/* The plane this program has moved and not put back: at most one. */
static struct {
    int there;
    u32 plane;
    u32 was[4], is[4]; /* size across and down, place across and down */
} moved;
static int moved_state; /* 0 not looked for yet; 1 read in, or none was there; -1 a record is there and cannot be read */

/* Does a plane with this size and place lie inside the screen as a whole (rule 4)? */
static int four_inside(const u32 *four)
{
    return four[0] && four[1] && four[0] <= SCREEN_ACROSS && four[1] <= SCREEN_DOWN && four[2] <= SCREEN_ACROSS && four[3] <= SCREEN_DOWN &&
           four[0] + four[2] <= SCREEN_ACROSS && four[1] + four[3] <= SCREEN_DOWN;
}

/* Does it reach beyond the screen (rules 6 and 8)? Not the question above turned round: a plane of
 * no size shows nothing and reaches nowhere, and the car may set one so to hide it. What this
 * program writes has to lie inside the screen and have a size; what it finds and what it leaves
 * must not reach beyond it. */
static int four_beyond(const u32 *four)
{
    return four[0] > SCREEN_ACROSS || four[1] > SCREEN_DOWN || four[2] > SCREEN_ACROSS || four[3] > SCREEN_DOWN || four[0] + four[2] > SCREEN_ACROSS ||
           four[1] + four[3] > SCREEN_DOWN;
}

/* How far a plane reaches beyond the screen, across and down (rule 6): nought and nought for one that
 * lies inside it. */
static void four_reach(const u32 *four, u32 *across, u32 *down)
{
    /* What a register hands back is taken as it comes: a number far beyond any screen must not carry a sum round to a small one. */
    u32 a = (four[0] > 0xFFFFu ? 0xFFFFu : four[0]) + (four[2] > 0xFFFFu ? 0xFFFFu : four[2]);
    u32 d = (four[1] > 0xFFFFu ? 0xFFFFu : four[1]) + (four[3] > 0xFFFFu ? 0xFFFFu : four[3]);
    *across = a > SCREEN_ACROSS ? a - SCREEN_ACROSS : 0;
    *down = d > SCREEN_DOWN ? d - SCREEN_DOWN : 0;
}

/* ---- the record (rule 6) ---- */

static i32 moved_build(char *text, i32 cap)
{
    i32 n = fmt(text, cap, "%s\r\n", PLANES_HEAD);
    if (moved.there)
        n += fmt(text + n, cap - n, "plane %u was %u %u %u %u is %u %u %u %u\r\n", moved.plane, moved.was[0], moved.was[1], moved.was[2], moved.was[3],
                 moved.is[0], moved.is[1], moved.is[2], moved.is[3]);
    n += fmt(text + n, cap - n, "end %d %08x\r\n", moved.there ? 1 : 0, crc32_update(0, (const u8 *)text, (uptr)n));
    return n;
}

static int decimal_of(const char **p, u32 *out)
{
    const char *s = *p;
    u32 v = 0;
    i32 digits = 0;
    while (*s == ' ') s++;
    for (; *s >= '0' && *s <= '9' && digits < 9; s++, digits++) v = v * 10 + (u32)(*s - '0');
    if (!digits || (*s >= '0' && *s <= '9')) return 0;
    *out = v;
    *p = s;
    return 1;
}

/* 1 when the text is a whole record, as moved_build writes it. */
static int moved_parse(const char *text, i32 n)
{
    const char *p = text, *last;
    u32 plane = 0, v[8], count = 0, sum = 0;
    i32 i;
    int there = 0;
    memset(v, 0, sizeof v);
    if (!text_is(&p, PLANES_HEAD) || !text_is(&p, "\r\n")) return 0;
    if (text_is(&p, "plane ")) {
        if (!decimal_of(&p, &plane) || !text_is(&p, " was")) return 0;
        for (i = 0; i < 4; i++)
            if (!decimal_of(&p, &v[i])) return 0;
        if (!text_is(&p, " is")) return 0;
        for (i = 4; i < 8; i++)
            if (!decimal_of(&p, &v[i])) return 0;
        if (!text_is(&p, "\r\n")) return 0;
        there = 1;
    }
    last = p;
    if (!text_is(&p, "end ") || !decimal_of(&p, &count) || !text_is(&p, " ") || !hex8(&p, &sum) || !text_is(&p, "\r\n")) return 0;
    if (p != text + n || count != (u32)there || sum != crc32_update(0, (const u8 *)text, (uptr)(last - text))) return 0;
    if (there && (plane != PHONE_PLANE || !four_inside(v) || !four_inside(v + 4))) return 0;
    moved.there = there;
    moved.plane = plane;
    memcpy(moved.was, v, sizeof moved.was);
    memcpy(moved.is, v + 4, sizeof moved.is);
    /* And byte for byte what this program writes for those numbers, with nothing spelt another way. */
    {
        static char again[PLANES_TEXT];
        if (moved_build(again, (i32)sizeof again) != n || memcmp(again, text, (uptr)n) != 0) {
            moved.there = 0;
            return 0;
        }
    }
    return 1;
}

static int moved_write(void)
{
    static char text[PLANES_TEXT], back[PLANES_TEXT];
    i32 n = moved_build(text, (i32)sizeof text);
    HANDLE file = changes_create(2);
    int good = 1;
    if (file == BAD_HANDLE) {
        log_line("planes: the record of the moved plane could not be made in the data folder");
        return 0;
    }
    if (!file_write(file, text, (u32)n)) good = 0;
    if (os.FlushFileBuffers && !os.FlushFileBuffers(file)) good = 0;
    file_close(file);
    if (good && (changes_load(2, back, (i32)sizeof back) != n || memcmp(back, text, (uptr)n) != 0)) good = 0;
    if (!good) log_line("planes: the record of the moved plane was not written whole in the data folder");
    return good;
}

static void moved_load(void)
{
    static char text[PLANES_TEXT];
    i32 n;
    if (moved_state) return;
    moved_state = 1;
    moved.there = 0;
    if (!changes_there(2)) return;
    n = changes_load(2, text, (i32)sizeof text);
    if (n <= 0 || n >= (i32)sizeof text - 1 || !moved_parse(text, n)) {
        moved_state = -1;
        moved.there = 0;
        log_line("planes: THE RECORD OF THE MOVED PLANE IS THERE AND CANNOT BE READ: no plane is moved and none is put back by this program; a "
                 "restart of the unit sets up every plane anew");
        return;
    }
    if (moved.there)
        log_line("planes: an earlier start left on record that plane %u was moved: it was shown %u by %u at %u,%u", moved.plane, moved.was[0],
                 moved.was[1], moved.was[2], moved.was[3]);
}

/* ---- the driver (rule 2) ---- */

/* One handle for a plan (rule 2). */
static HANDLE display_kept = BAD_HANDLE;
static int display_failed; /* a call over the handle did not go through: it is let go when the line is done */

/* The plan has ended, or the handle is not to be gone by any more: the driver is closed. */
static void display_done(void)
{
    if (display_kept != BAD_HANDLE && display_kept && os.CloseHandle) os.CloseHandle(display_kept);
    display_kept = BAD_HANDLE;
    display_failed = 0;
}

/* A line is done with the driver. The handle stays for the next line, unless a call over it failed. */
static void display_close(HANDLE display)
{
    (void)display;
    if (display_failed) display_done();
}

/* The display driver, opened and found to speak the version this file was written from.
 * BAD_HANDLE when not; the log says why. */
static HANDLE display_open(const char *line)
{
    HANDLE display;
    if (!os.CreateFileW || !os.DeviceIoControl || !os.CloseHandle) {
        writer_put(&list, "no-system-function\t\t\t\t%s\r\n", line);
        job_item(0);
        return BAD_HANDLE;
    }
    if (display_kept != BAD_HANDLE) return display_kept;
    display = os.CreateFileW(display_name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, ATTR_NORMAL, NULL);
    if (display == BAD_HANDLE || !display) {
        log_line("planes: the display driver could not be opened, error %u", os.GetLastError ? os.GetLastError() : 0);
        writer_put(&list, "no-display-driver\t\t\t\t%s\r\n", line);
        job_item(0);
        return BAD_HANDLE;
    }
    if (!os.DeviceIoControl(display, DISPLAY_SPEAKS, display_version, (u32)sizeof display_version, NULL, 0, NULL, NULL)) {
        log_line("planes: the display driver does not say that it speaks version %w (error %u): it is closed again and asked nothing more",
                 display_version, os.GetLastError ? os.GetLastError() : 0);
        os.CloseHandle(display);
        writer_put(&list, "another-display-driver\t\t\t\t%s\r\n", line);
        job_item(0);
        return BAD_HANDLE;
    }
    display_kept = display;
    display_failed = 0;
    return display;
}

static u32 plane_register(u32 plane, u32 which)
{
    return PLANE_FIRST + (plane - 1) * PLANE_STEP + which;
}

/* Rule 9: is this one of the 208 numbers the car's own graphics library has a name for? Its table, as read
 * from the library (docs/vehicle/display-planes.md): the unit's own registers, 33 of them; 18 of each plane;
 * two planes that only say how see-through a point is, 13 each; three for capturing and two for outer signals. */
#define REGISTER_FIRST 0x170u
#define REGISTER_LAST 0x27Au
#define REGISTER_STATUS 0x172u
#define REGISTER_SHOWN_FIRST 0x27Cu  /* which plane is shown where, four bits a plane: the display unit's first output, */
#define REGISTER_SHOWN_SECOND 0x27Du /* and its second */
static int register_named(u32 number)
{
    if (number >= REGISTER_FIRST && number <= 0x192u) return number != 0x17Bu && number != 0x17Cu;
    if (number >= PLANE_FIRST && number < PLANE_FIRST + PLANES * PLANE_STEP) {
        u32 which = (number - PLANE_FIRST) % PLANE_STEP;
        return which <= 16u || which == 18u;
    }
    if (number >= 0x257u && number <= 0x270u) return 1;
    if (number == REGISTER_SHOWN_FIRST || number == REGISTER_SHOWN_SECOND) return 1; /* no name in the table, and written by the library all the same */
    return (number >= 0x272u && number <= 0x274u) || number == 0x279u || number == REGISTER_LAST;
}

/* One register, in the one form the car's driver answers: four bytes in, the register's number, and four
 * back, its value. Only a number the car's own library names is ever handed over (rule 9). What the call
 * gave is the caller's to judge: whether it went through, and how many bytes came back. */
static i32 register_ask(HANDLE display, u32 number, u32 *out, u32 *returned)
{
    u32 in = number;
    *out = 0;
    *returned = 0;
    if (!register_named(number)) return 0;
    return os.DeviceIoControl(display, DISPLAY_READ, &in, (u32)sizeof in, out, (u32)sizeof *out, returned, NULL);
}

/* The twelve registers of one plane, in the driver's order, one call for each. The car's driver reads one
 * register a call: four bytes in, the register's number, and four back, its value. Handed a count and twelve
 * numbers in one call, as this file did until test T-0015, it took the count for a register's number and
 * handed back four bytes (the library holds a function of that form under the same control code, and the
 * driver does not answer it; docs/vehicle/display-planes.md). 1 when the driver gave all twelve. Where it
 * did not, what came back is written to the log: a driver that answers in another form than the one this
 * file was written from can say so nowhere else, and what it said is what the next version is written from. */
static int plane_read(HANDLE display, u32 plane, u32 *values)
{
    u32 i;
    for (i = 0; i < PLANE_READ; i++) {
        u32 out = 0, returned = 0, error = 0;
        i32 took = register_ask(display, plane_register(plane, i), &out, &returned);
        if (!took || returned != (u32)sizeof out) {
            if (!took && os.GetLastError) error = os.GetLastError();
            log_line("planes: the driver's answer for register %u of plane %u is not the one this file knows: the call %s, error %u; %u bytes came "
                     "back, and they hold %08x", i, plane, took ? "went through" : "was refused", error, returned, out);
            if (os.SetLastError) os.SetLastError(error); /* for the line that called: the log has written its file in between */
            display_failed = 1; /* refused, or not the answer this file knows: nothing of it is gone by */
            return 0;
        }
        values[i] = out;
    }
    return 1;
}

/* Write one register of a plane, in a call of its own. Only a size or a place can be named here (rule 4). */
static int plane_write(HANDLE display, u32 plane, u32 which, u32 value)
{
    u32 in[4], out[4], returned = 0;
    if (which < PR_SIZE_X || which > PR_PLACE_Y) return 0;
    in[0] = 1;
    in[1] = plane_register(plane, which);
    in[2] = value;
    in[3] = PLANE_MASK;
    memset(out, 0, sizeof out);
    if (os.DeviceIoControl(display, DISPLAY_WRITE, in, (u32)sizeof in, out, (u32)sizeof out, &returned, NULL)) return 1;
    display_failed = 1;
    return 0;
}

/* Take a plane from where it is to where it is to be: only the registers that differ, one in each
 * call, a move before a growth and a shrinking before a move (rule 4). now and to: size across
 * and down, place across and down. *tried: how many writes were handed to the driver. 1 when the
 * driver took every one of them; the first it refuses ends it. */
static int plane_take(HANDLE display, u32 plane, const u32 *now, const u32 *to, u32 *tried)
{
    u32 which[4], values[4], count = 0, i;
    /* down the screen, then across: each axis by itself */
    static const u32 size_of[2] = {PR_SIZE_Y, PR_SIZE_X}, place_of[2] = {PR_PLACE_Y, PR_PLACE_X};
    static const i32 size_at[2] = {1, 0}, place_at[2] = {3, 2};
    i32 axis;
    *tried = 0;
    for (axis = 0; axis < 2; axis++) {
        u32 size_now = now[size_at[axis]], size_to = to[size_at[axis]], place_now = now[place_at[axis]], place_to = to[place_at[axis]];
        int grows = size_to > size_now;
        if (grows && place_to != place_now) which[count] = place_of[axis], values[count++] = place_to;
        if (size_to != size_now) which[count] = size_of[axis], values[count++] = size_to;
        if (!grows && place_to != place_now) which[count] = place_of[axis], values[count++] = place_to;
    }
    for (i = 0; i < count; i++) {
        ++*tried;
        if (!plane_write(display, plane, which[i], values[i])) return 0;
    }
    return 1;
}

#define SETTLE_MS 150u /* some pictures of the screen: a driver may carry a write out at the screen's next picture */

static void four_of(const u32 *registers, u32 *four);
static int four_same(const u32 *a, const u32 *b);

/* The plane read after a write. If it does not hold what was written, it is read once more a moment
 * later, and that second look is what counts. 1 when the last read gave all twelve registers. */
static int plane_read_after(HANDLE display, u32 plane, u32 *registers, const u32 *wanted)
{
    u32 four[4];
    if (!plane_read(display, plane, registers)) return 0;
    four_of(registers, four);
    if (four_same(four, wanted)) return 1;
    os_sleep(SETTLE_MS);
    job_alive();
    return plane_read(display, plane, registers);
}

static void four_of(const u32 *registers, u32 *four)
{
    four[0] = registers[PR_SIZE_X];
    four[1] = registers[PR_SIZE_Y];
    four[2] = registers[PR_PLACE_X];
    four[3] = registers[PR_PLACE_Y];
}

static int four_same(const u32 *a, const u32 *b)
{
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

/* ---- "planes" ---- */

static void planes_restore(void);

/* Rule 8: the plane on record was found outside the screen. This program's numbers are taken out of it now. */
#define OUTSIDE_TRIES 3u
static u32 outside_tried; /* in the plan in hand */
static u32 with_the_plane_tried; /* in the plan in hand: how often what was changed for the moved plane was put back early */

static void planes_outside(const u32 *four)
{
    if (outside_tried >= OUTSIDE_TRIES) return; /* said and tried: the record stays for "restore" */
    outside_tried++;
    log_line("planes: PLANE %u, WHICH THIS PROGRAM MOVED, DOES NOT LIE INSIDE THE SCREEN ANY MORE (shown %u by %u at %u,%u): a register of it has been "
             "set by someone else since; this program's numbers are taken out of it now", moved.plane, four[0], four[1], four[2], four[3]);
    writer_put(&list, "outside-the-screen-now\t\t\t\tplane %u: shown %u by %u at %u,%u; this program's numbers are taken out of it\r\n", moved.plane, four[0],
               four[1], four[2], four[3]);
    job_item(0);
    planes_restore();
}

/* Rule 9: the registers the car's own library names beyond the twelve of each plane, written down and no
 * more. One line for each stretch of numbers; a register the driver did not give stands as dashes. */
#define REST_GIVES_UP 3u /* so many in a row from the start that the driver does not give, and this reading asks for no more */
#define LOOKS 8u         /* how often the four that tell of pictures coming are read once more */
static int rest_off; /* in the plan in hand: the driver gave none of them when it was asked, and is asked for none again */
static int shown_off; /* in the plan in hand: the driver did not answer which picture each plane shows, and is not asked again */

/* Rule 9: which of its two pictures each plane shows. The call the car's own graphics library makes for it: sixteen
 * bytes handed in that are never looked at (the renderer hands in none), twelve back. It asks and changes nothing.
 * 1 when the call went through. */
static int shown_ask(HANDLE display, u32 *three, u32 *returned)
{
    u32 nothing[4] = {0, 0, 0, 0};
    three[0] = three[1] = three[2] = 0;
    *returned = 0;
    if (os.DeviceIoControl(display, DISPLAY_SHOWN, nothing, (u32)sizeof nothing, three, 12u, returned, NULL)) return 1;
    log_line("planes: the driver did not say which picture each plane shows: error %u, %u bytes came back; it is not asked again in this plan",
             os.GetLastError ? os.GetLastError() : 0, *returned);
    shown_off = 1;
    return 0;
}

static u32 rest_stretch(HANDLE display, const char *what, const u32 *numbers, u32 count, u32 *asked, u32 *refused)
{
    static char text[640];
    i32 n = 0;
    u32 i, got = 0;
    text[0] = 0;
    for (i = 0; i < count; i++) {
        u32 out = 0, returned = 0;
        int gave = 0;
        if (!(*asked >= REST_GIVES_UP && *refused == *asked)) {
            ++*asked;
            gave = register_ask(display, numbers[i], &out, &returned) && returned == (u32)sizeof out;
            if (!gave) ++*refused;
        }
        if (gave) got++;
        n += gave ? fmt(text + n, (i32)sizeof text - n, " %08x", out) : fmt(text + n, (i32)sizeof text - n, " --------");
    }
    log_line("planes: %s:%s", what, text);
    writer_put(&list, "registers\t\t\t\tplanes: %s:%s\r\n", what, text);
    return got;
}

static void planes_rest(HANDLE display)
{
    u32 numbers[26], asked = 0, refused = 0, got = 0, i, k, plane, error;
    if (rest_off) return;
    for (i = 0; i < 11; i++) numbers[i] = REGISTER_FIRST + i;
    got += rest_stretch(display, "registers 170 to 17a", numbers, 11, &asked, &refused);
    for (i = 0; i < 22; i++) numbers[i] = 0x17Du + i;
    got += rest_stretch(display, "registers 17d to 192", numbers, 22, &asked, &refused);
    for (plane = 1; plane <= PLANES; plane += 4) {
        for (i = 0, k = 0; i < 4; i++) {
            u32 which;
            for (which = PLANE_READ; which <= 18u; which++)
                if (which != 17u) numbers[k++] = plane_register(plane + i, which);
        }
        got += rest_stretch(display, plane == 1 ? "registers 12 to 16 and 18 of planes 1 to 4" : "registers 12 to 16 and 18 of planes 5 to 8", numbers, k, &asked,
                            &refused);
    }
    for (i = 0; i < 26; i++) numbers[i] = 0x257u + i;
    got += rest_stretch(display, "registers 257 to 270", numbers, 26, &asked, &refused);
    numbers[0] = 0x272u, numbers[1] = 0x273u, numbers[2] = 0x274u, numbers[3] = 0x279u, numbers[4] = REGISTER_LAST;
    got += rest_stretch(display, "registers 272 to 274, 279 and 27a", numbers, 5, &asked, &refused);
    numbers[0] = REGISTER_SHOWN_FIRST, numbers[1] = REGISTER_SHOWN_SECOND;
    got += rest_stretch(display, "registers 27c and 27d", numbers, 2, &asked, &refused);
    error = os.GetLastError ? os.GetLastError() : 0;
    if (refused) log_line("planes: the driver did not give %u of the %u further registers it was asked for (the last error %u)", refused, asked, error);
    if (!got) {
        /* A driver that gives the planes and none of the rest is asked for the planes alone from here on. */
        rest_off = 1;
        log_line("planes: the driver gave none of the registers beyond the twelve of each plane: they are not asked for again in this plan");
        return;
    }
    {
        /* Whether pictures are still coming: the unit's status and where the phone plane's picture lies, read
         * again and again within a quarter of a second. A plane that is turned between its two pictures shows
         * it in one of these; what is written down is each look, and how often one look differed from the last. */
        static char text[640], answers[640], gaps[64];
        /* Milliseconds between one look and the next: uneven, so that no steady rate of pictures falls in step with them. */
        static const u32 gap[LOOKS - 1] = {7, 11, 13, 17, 19, 23, 29};
        u32 before[4] = {0, 0, 0, 0}, bits = 0, different = 0, turned = 0, look, three[3], answered = 0, bytes = 0, odd = 0, began = os_ticks();
        i32 n = 0, m = 0, g = 0;
        text[0] = answers[0] = gaps[0] = 0;
        for (look = 0; look + 1 < LOOKS; look++) g += fmt(gaps + g, (i32)sizeof gaps - g, look ? ", %u" : "%u", gap[look]);
        numbers[0] = REGISTER_STATUS;
        for (i = 0; i < 3; i++) numbers[1 + i] = plane_register(PHONE_PLANE, PR_PICTURE_0 + i);
        for (look = 0; look < LOOKS; look++) {
            u32 now[4], returned = 0, at = os_ticks() - began;
            int whole = 1;
            for (i = 0; i < 4; i++)
                if (!(register_ask(display, numbers[i], &now[i], &returned) && returned == (u32)sizeof now[i])) whole = 0;
            if (!whole) {
                n += fmt(text + n, (i32)sizeof text - n, " (not given)");
                break;
            }
            if (look && memcmp(now, before, sizeof now) != 0) different++;
            memcpy(before, now, sizeof before);
            n += fmt(text + n, (i32)sizeof text - n, " +%u:%08x/%08x/%08x/%08x", at, now[0], now[1], now[2], now[3]);
            if (!shown_off && shown_ask(display, three, &returned)) {
                /* What the driver handed back is written down as it came, with how many bytes: an answer of another
                 * length than the twelve this file knows is said to be one, and its numbers are not counted as turns. */
                if (returned != 12u) odd++;
                else if (answered && ((three[0] ^ bits) & (1u << (PHONE_PLANE - 1)))) turned++;
                if (returned == 12u) {
                    bits = three[0];
                    answered++;
                }
                bytes = returned;
                m += fmt(answers + m, (i32)sizeof answers - m, " +%u:%08x/%08x/%08x", at, three[0], three[1], three[2]);
            }
            if (look + 1 < LOOKS) os_sleep(gap[look]);
        }
        log_line("planes: the status and where plane %u's picture lies, %u looks %s ms apart (and each time how many ms into the looks), changed %u "
                 "times:%s", PHONE_PLANE, LOOKS, gaps, different, text);
        writer_put(&list, "looks\t\t\t\tplanes: status and picture of plane %u, %u looks %s ms apart, changed %u times:%s\r\n", PHONE_PLANE, LOOKS, gaps,
                   different, text);
        if (m) {
            log_line("planes: which picture each plane shows (ms into the looks, and the driver's three numbers; %u bytes came back%s): plane %u was "
                     "turned %u times in %u answers:%s", bytes, odd ? ", WHICH IS NOT THE TWELVE THIS FILE KNOWS: the numbers are not gone by" : "",
                     PHONE_PLANE, turned, answered, answers);
            writer_put(&list, "shown\t\t\t\tplanes: which picture each plane shows, %u bytes back, plane %u turned %u times in %u answers:%s\r\n", bytes,
                       PHONE_PLANE, turned, answered, answers);
        }
        job_alive();
    }
}

/* How many of the eight planes were read. */
static u32 planes_line(void)
{
    HANDLE display = display_open("planes");
    u32 r[PLANE_READ], plane, read = 0, four[4], found[4];
    int outside = 0, not_as_put = 0;
    if (display == BAD_HANDLE) return 0;
    moved_load();
    for (plane = 1; plane <= PLANES; plane++) {
        if (!plane_read(display, plane, r)) {
            log_line("planes: plane %u could not be read, error %u", plane, os.GetLastError ? os.GetLastError() : 0);
            writer_put(&list, "not-read\t\t\t\tplanes: plane %u\r\n", plane);
            continue;
        }
        read++;
        log_line("planes: plane %u is shown %u by %u at %u,%u; mode %08x, line %u, alpha %08x; its picture at %08x %08x %08x, from %u,%u in it", plane,
                 r[PR_SIZE_X], r[PR_SIZE_Y], r[PR_PLACE_X], r[PR_PLACE_Y], r[PR_MODE], r[PR_LINE], r[PR_ALPHA], r[PR_PICTURE_0], r[PR_PICTURE_1],
                 r[PR_PICTURE_2], r[PR_START_X], r[PR_START_Y]);
        writer_put(&list, "plane\t\t\t\tplane %u: shown %u by %u at %u,%u; mode %08x line %u alpha %08x; picture %08x %08x %08x from %u,%u\r\n", plane,
                   r[PR_SIZE_X], r[PR_SIZE_Y], r[PR_PLACE_X], r[PR_PLACE_Y], r[PR_MODE], r[PR_LINE], r[PR_ALPHA], r[PR_PICTURE_0], r[PR_PICTURE_1],
                   r[PR_PICTURE_2], r[PR_START_X], r[PR_START_Y]);
        if (moved_state == 1 && moved.there && plane == moved.plane) {
            four_of(r, four);
            if (!four_same(four, moved.is)) not_as_put = 1;
            if (four_beyond(four)) {
                outside = 1;
                memcpy(found, four, sizeof found);
            }
        }
        job_alive();
    }
    if (read) display_failed = 0; /* rule 2: the handle gave answers; a plane it did not give is no reason to let it go */
    display_close(display);
    if (read != PLANES) job_item(0);
    /* Rule 8 first, before anything that only reads: a plane of this program's that reaches beyond the screen has this
     * program's numbers taken out of it now. */
    if (outside) planes_outside(found);
    /* What was changed because the plane stood moved (the area the phone program counts touches against) goes back as
     * soon as the plane is seen not to stand so any more, whoever set it, or is no longer on record at all (rule 8 has
     * just taken it off, or did at an earlier reading): it is wrong for the picture from then on. And what this plan
     * needed is no longer there: no later line of it changes anything. */
    if ((not_as_put || (moved_state == 1 && !moved.there)) && with_the_plane_tried < OUTSIDE_TRIES && change_with_the_plane()) {
        with_the_plane_tried++; /* three times in a plan at most; what is left then waits for "restore" */
        if (!changes_barred) {
            changes_barred = 1;
            log_line("planes: the plane this plan needed moved does not stand so any more: no later line of this plan changes memory or moves a plane");
        }
        programs_anew(); /* the programs may be other ones than when the words were changed: an hour may have passed */
        change_restore(1);
    }
    if (read) {
        /* Rule 9, behind the planes and apart from them: what it gives or does not give is written down, and
         * neither lets the handle go nor counts as a plane that was not read. */
        display = display_open("planes");
        if (display != BAD_HANDLE) {
            planes_rest(display);
            display_close(display);
        }
    }
    return read;
}

/* ---- "plane 4 from W,H to W2,H2 top Y" ---- */

static void plane_refused(const char *why, const char *line)
{
    writer_put(&list, "%s\t\t\t\tplane %s\r\n", why, line);
    job_item(0);
}

static void plane_line(const char *text)
{
    const char *p = text;
    HANDLE display;
    u32 plane = 0, from[2], to[2], top = 0, r[PLANE_READ], now[4], want[4], after[4], tried = 0;
    int good, took, again = 0;
    i32 i;
    good = number_of(&p, &plane) && word_after(&p, "from") && numbers_of(&p, from, 2) == 2 && word_after(&p, "to") && numbers_of(&p, to, 2) == 2 &&
           word_after(&p, "top") && number_of(&p, &top) && !*p;
    if (!good) {
        /* Half a line is never acted on. */
        plane_refused("bad-line", text);
        return;
    }
    if (change_barred("plane", text)) return;
    change_look_at_the_stick();
    if (!change_word_on_stick) {
        log_line("planes: the stick does not hold RIDGE\\write.txt: no plane is moved");
        plane_refused("not-allowed", text);
        return;
    }
    if (plane != PHONE_PLANE) {
        log_line("planes: plane %u is not the phone picture's: this program moves no other plane", plane);
        plane_refused("left-alone", text);
        return;
    }
    if (!to[0] || !to[1] || to[0] > SCREEN_ACROSS || to[1] > SCREEN_DOWN || top > SCREEN_DOWN || top + to[1] > SCREEN_DOWN) {
        log_line("planes: %u by %u with its top %u down does not lie inside the screen of %u by %u: nothing is written", to[0], to[1], top,
                 SCREEN_ACROSS, SCREEN_DOWN);
        plane_refused("outside-the-screen", text);
        return;
    }
    moved_load();
    if (moved_state != 1) {
        plane_refused("record-not-readable", text);
        return;
    }
    display = display_open("plane");
    if (display == BAD_HANDLE) return;
    if (!plane_read(display, plane, r)) {
        log_line("planes: plane %u could not be read, error %u: nothing is written", plane, os.GetLastError ? os.GetLastError() : 0);
        display_close(display);
        plane_refused("not-read", text);
        return;
    }
    four_of(r, now);
    log_line("planes: plane %u is shown %u by %u at %u,%u", plane, now[0], now[1], now[2], now[3]);
    want[0] = to[0];
    want[1] = to[1];
    want[2] = now[2];
    want[3] = top;
    if (four_same(now, want)) {
        /* A line may stand in a plan twice, so that a second try is made where the first came too early. */
        log_line("planes: it stands as the line wants it already: nothing is written");
        display_close(display);
        writer_put(&list, "as-wanted-already\t\t\t\tplane %s\r\n", text);
        return;
    }
    if (moved.there) {
        /* On record as moved, and not standing as this line wants it. One thing is no second move: the move on record
         * itself, where it did not come about or was undone. If every register of the plane holds either what it held
         * before that move or what the move was to give, and this line asks for exactly what is on record, the line
         * writes what is missing, under the record that is there (rule 6). Anything else waits for "restore". */
        again = moved.plane == plane && four_same(want, moved.is);
        for (i = 0; i < 4 && again; i++)
            if (now[i] != moved.was[i] && now[i] != moved.is[i]) again = 0;
        if (!again) {
            log_line("planes: plane %u is on record as moved already, and does not stand as this line wants it; it is put back by \"restore\" before it "
                     "is moved again", moved.plane);
            display_close(display);
            plane_refused("moved-already", text);
            return;
        }
        log_line("planes: plane %u is on record as moved and does not stand so (shown %u by %u at %u,%u): the move on record did not come about, or "
                 "was undone, and is made again", plane, now[0], now[1], now[2], now[3]);
    }
    if (now[0] != from[0] || now[1] != from[1]) {
        log_line("planes: the line expects it to be shown %u by %u: nothing is written", from[0], from[1]);
        display_close(display);
        plane_refused("not-as-expected", text);
        return;
    }
    if (!four_inside(now)) {
        /* Where it stands is what the way back would write again: a place this program would not write is not taken down as one. */
        log_line("planes: as it is found it does not lie inside the screen of %u by %u: nothing is written", SCREEN_ACROSS, SCREEN_DOWN);
        display_close(display);
        plane_refused("found-outside-the-screen", text);
        return;
    }
    if (!four_inside(want)) {
        log_line("planes: it lies %u in from the left, and %u across from there does not lie inside the screen: nothing is written", now[2], to[0]);
        display_close(display);
        plane_refused("outside-the-screen", text);
        return;
    }
    /* Rule 6: on record before a register is written. A move that is made again goes by the record that is there: what
     * the plane held before the first try is what the way back has to give it, not what stands there half moved now. */
    if (!again) {
        moved.there = 1;
        moved.plane = plane;
        memcpy(moved.was, now, sizeof moved.was);
        memcpy(moved.is, want, sizeof moved.is);
        if (!moved_write()) {
            moved.there = 0;
            display_close(display);
            plane_refused("no-record", text);
            return;
        }
    }
    took = plane_take(display, plane, now, want, &tried);
    if (!took) log_line("planes: the display driver refused write %u of this move, error %u", tried, os.GetLastError ? os.GetLastError() : 0);
    /* Rule 5: what the registers hold decides. From here on the record stays whatever they hold: a
     * driver may carry a write out a moment later, and "restore" goes by what stands there then. */
    if (!plane_read_after(display, plane, r, want)) {
        log_line("planes: plane %u could not be read after the write: what it holds now is not known, and the record is kept", plane);
        display_close(display);
        plane_refused("not-read-after-the-write", text);
        return;
    }
    four_of(r, after);
    display_close(display);
    if (four_same(after, want)) {
        log_line("planes: plane %u was shown %u by %u at %u,%u and is shown %u by %u at %u,%u now", plane, now[0], now[1], now[2], now[3], after[0],
                 after[1], after[2], after[3]);
        writer_put(&list, "moved\t\t\t\tplane %u: was %u by %u at %u,%u, is %u by %u at %u,%u\r\n", plane, now[0], now[1], now[2], now[3], after[0],
                   after[1], after[2], after[3]);
        return;
    }
    if (four_same(after, now)) {
        log_line("planes: plane %u stands as it stood (%u by %u at %u,%u): the display driver %s; the record is kept until \"restore\" has looked",
                 plane, after[0], after[1], after[2], after[3], took ? "said it wrote, and nothing has changed" : "did not write");
        plane_refused(took ? "write-did-nothing" : "write-refused", text);
        return;
    }
    log_line("planes: PLANE %u IS NEITHER AS IT WAS NOR AS THE LINE WANTS IT: shown %u by %u at %u,%u; the record is kept, and \"restore\" takes this "
             "program's numbers out of it", plane, after[0], after[1], after[2], after[3]);
    plane_refused("moved-in-part", text);
    if (four_beyond(after)) planes_outside(after); /* rule 8: not until "restore" */
}

/* ---- "needs plane N": what follows changes something only if this program has moved that plane ----
 *
 * A change may have sense only where the plane was moved (in the car: the area the phone program
 * counts touches against, which has to lie where the enlarged picture lies). The line holds if the
 * plane is on record as moved by this program and its four registers hold what this program put
 * there; if not, no line after it in the same plan changes memory or moves a plane (change.inc,
 * "needs NAME"). It reads the record and the registers and nothing else. */
static void planes_needs(const char *text)
{
    const char *p = text;
    HANDLE display;
    u32 plane = 0, r[PLANE_READ], now[4];
    if (!number_of(&p, &plane) || *p) {
        changes_barred = 1; /* half a line: what it was to ask for cannot be said to be there */
        writer_put(&list, "bad-line\t\t\t\tneeds plane %s\r\n", text);
        job_item(0);
        return;
    }
    moved_load();
    if (moved_state == 1 && moved.there && moved.plane == plane) {
        display = display_open("needs plane");
        if (display != BAD_HANDLE) {
            int read = plane_read(display, plane, r);
            display_close(display);
            four_of(r, now);
            if (read && four_same(now, moved.is)) {
                plane_needed = 1; /* change.inc: what is changed from here on goes back when this plane does */
                log_line("planes: plane %u stands where this program put it (%u by %u at %u,%u): the lines after this one are carried out", plane,
                         now[0], now[1], now[2], now[3]);
                writer_put(&list, "there\t\t\t\tneeds plane %u: it stands where this program put it\r\n", plane);
                return;
            }
        }
    }
    changes_barred = 1;
    log_line("planes: plane %u does not stand moved by this program: no line after this one in this plan changes memory or moves a plane", plane);
    writer_put(&list, "not-there\t\t\t\tneeds plane %u: it does not stand moved by this program; what follows changes nothing\r\n", plane);
}

/* ---- "restore": the plane back where it was, register by register (rule 6) ---- */

static void planes_restore(void)
{
    HANDLE display;
    u32 r[PLANE_READ], now[4], to[4], after[4], tried = 0, ours = 0, others = 0, left = 0, plane;
    i32 i;
    int took;
    moved_load();
    if (moved_state != 1) {
        writer_put(&list, "record-not-readable\t\t\t\trestore: the plane\r\n");
        job_item(0);
        return;
    }
    if (!moved.there) return; /* nothing was moved: nothing to say */
    plane = moved.plane;
    change_look_at_the_stick();
    if (!change_word_on_stick) {
        log_line("planes: the stick does not hold RIDGE\\write.txt: the plane is not put back");
        writer_put(&list, "not-allowed\t\t\t\trestore: the plane\r\n");
        job_item(0);
        return;
    }
    display = display_open("restore: the plane");
    if (display == BAD_HANDLE) {
        restore_again = 1;
        return;
    }
    if (!plane_read(display, plane, r)) {
        log_line("planes: plane %u could not be read, error %u: it is not put back, and stays on record", plane, os.GetLastError ? os.GetLastError() : 0);
        restore_again = 1;
        display_close(display);
        writer_put(&list, "not-read\t\t\t\trestore: plane %u\r\n", plane);
        job_item(0);
        return;
    }
    four_of(r, now);
    /* Register by register: one that holds what this program wrote goes back to what it held; any other is left as it is. */
    for (i = 0; i < 4; i++) {
        to[i] = now[i];
        if (moved.is[i] == moved.was[i]) continue; /* this program never changed it */
        if (now[i] == moved.is[i]) {
            to[i] = moved.was[i];
            ours++;
        } else if (now[i] != moved.was[i]) {
            others++;
        }
    }
    if (!ours) {
        display_close(display);
        moved.there = 0;
        moved_write();
        if (others) {
            log_line("planes: plane %u is shown %u by %u at %u,%u, and no register of it holds a number of this program's any more: someone else has "
                     "set it since; it is left alone and taken off the record", plane, now[0], now[1], now[2], now[3]);
            writer_put(&list, "set-by-another\t\t\t\trestore: plane %u is %u by %u at %u,%u\r\n", plane, now[0], now[1], now[2], now[3]);
        } else {
            log_line("planes: plane %u stands as it was before this program moved it (%u by %u at %u,%u): nothing to put back", plane, now[0], now[1],
                     now[2], now[3]);
            writer_put(&list, "as-it-was-already\t\t\t\trestore: plane %u\r\n", plane);
        }
        return;
    }
    if (four_beyond(to)) {
        /* With what someone else has set, this program's old numbers would leave the plane beyond the screen. Where that is
         * further beyond it than the plane reaches as it stands, nothing is written: rule 4 holds on the way back too. Where
         * it is no further (the car has put the plane low itself, and this program's height on top of that reaches lower
         * still), the numbers are taken out: what is left is the car's own doing. A plane the car has given a size of nothing
         * reaches nowhere: this program's place is taken out of it like any other number. */
        u32 now_across, now_down, to_across, to_down;
        four_reach(now, &now_across, &now_down);
        four_reach(to, &to_across, &to_down);
        if (to_across > now_across || to_down > now_down) {
            log_line("planes: plane %u is shown %u by %u at %u,%u; with what someone else has set since, this program's old numbers would leave it "
                     "%u by %u at %u,%u, outside the screen: nothing is written, and it stays on record", plane, now[0], now[1], now[2], now[3], to[0],
                     to[1], to[2], to[3]);
            display_close(display);
            writer_put(&list, "not-put-back\t\t\t\trestore: plane %u is %u by %u at %u,%u\r\n", plane, now[0], now[1], now[2], now[3]);
            job_item(0);
            return;
        }
        log_line("planes: plane %u is shown %u by %u at %u,%u and reaches beyond the screen by what someone else has set; without this program's "
                 "numbers it is %u by %u at %u,%u and reaches no further: they are taken out of it", plane, now[0], now[1], now[2], now[3], to[0], to[1],
                 to[2], to[3]);
    }
    if (others)
        log_line("planes: plane %u is shown %u by %u at %u,%u: %u of its registers hold this program's numbers and %u have been set by someone else "
                 "since; this program's are put back, the others are left as they are", plane, now[0], now[1], now[2], now[3], ours, others);
    took = plane_take(display, plane, now, to, &tried);
    if (!took) log_line("planes: the display driver refused write %u of the way back, error %u", tried, os.GetLastError ? os.GetLastError() : 0);
    if (!plane_read_after(display, plane, r, to)) {
        log_line("planes: plane %u could not be read after the write: it stays on record", plane);
        restore_again = 1;
        display_close(display);
        writer_put(&list, "not-read-after-the-write\t\t\t\trestore: plane %u\r\n", plane);
        job_item(0);
        return;
    }
    four_of(r, after);
    display_close(display);
    for (i = 0; i < 4; i++)
        if (moved.is[i] != moved.was[i] && after[i] == moved.is[i]) left++;
    if (left) {
        log_line("planes: PLANE %u WAS NOT PUT BACK: it is shown %u by %u at %u,%u, and %u of its registers still hold this program's numbers; it "
                 "stays on record", plane, after[0], after[1], after[2], after[3], left);
        writer_put(&list, "not-put-back\t\t\t\trestore: plane %u is %u by %u at %u,%u\r\n", plane, after[0], after[1], after[2], after[3]);
        job_item(0);
        restore_again = 1;
        return;
    }
    moved.there = 0;
    moved_write();
    if (four_same(after, moved.was)) {
        log_line("planes: plane %u is put back: shown %u by %u at %u,%u", plane, after[0], after[1], after[2], after[3]);
        writer_put(&list, "put-back\t\t\t\trestore: plane %u is %u by %u at %u,%u\r\n", plane, after[0], after[1], after[2], after[3]);
    } else {
        log_line("planes: this program's numbers are out of plane %u; with what someone else has set it is shown %u by %u at %u,%u", plane, after[0],
                 after[1], after[2], after[3]);
        writer_put(&list, "put-back-in-part\t\t\t\trestore: plane %u is %u by %u at %u,%u\r\n", plane, after[0], after[1], after[2], after[3]);
    }
}

#include "plane2.inc" /* the driver display's plane, led to a picture of this program's own (from version 0.9) */

#endif
