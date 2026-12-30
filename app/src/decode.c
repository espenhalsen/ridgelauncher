/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The client of the unit's own decoder for the phone's picture stream (from version 0.8).
 *
 * The unit decodes this kind of stream in its processor's own hardware, reached through a library of
 * the maker's that follows a published standard for such components. The car's own player uses
 * it through a filter of the car's. How that filter drives it was read in our copy of the filter
 * (the design of version 0.8, section 13), and this file drives it the same way where it can:
 *
 *   - every structure is asked for first and then changed, so that what this program does not
 *     know of it, its version word above all, is the component's own;
 *   - the two ports are told the size before anything is decoded, and "the port's settings have
 *     changed" is not acted on;
 *   - the buffers are the component's own, as many and as large as it says;
 *   - the order is: the ports' numbers; each port's definition; the output's format; the two
 *     settings; the state "idle" asked for, then the buffers, then "idle" waited for; "running";
 *     then every output buffer handed over.
 *
 * Two settings are made that the car's own filter does not make in this way, as a public
 * description gives them: whole pictures in, and pictures out in the order they are decoded, so
 * that none is held back for one that might come before it. A decoder that refuses the second is
 * used as it is.
 *
 * What the car's own filter never does, and this file has to: read a decoded picture. The filter
 * hands the picture's place on to the renderer. Whether a program can read it at the address the
 * buffer's head gives is something only the car shows; this file says in its log what it read
 * (a sum of the first picture), and the stage that brings it to the car is there to find out.
 *
 * The component calls back on threads of its own, three functions. Each is reached through its
 * stub (rt/entry_arm.S), and a stub passes four arguments on and no more: so the state after a
 * command is asked for, not taken from the event that says it, and an event is known by its
 * kind and its first number alone.
 *
 * The stream is given with a start code in front of every unit (h264.c), a whole picture at a
 * time. A picture comes back as two planes: a byte of brightness for every point, then, at half
 * the width and half the height, a pair of bytes of colour.
 *
 * What the first visit with this file showed (test T-0018; the design of version 0.8, section
 * 23): the decoder's buffers lie in memory the processor keeps no copy of, where every read is a
 * turn on the memory's bus. Each picture was copied out a byte at a time, which took about a
 * seventh of a second, and its buffer went back to the decoder only after that; the decoder has
 * three. So seven pictures a second were decoded of the forty-odd the phone sent, the ring ran
 * over, and the stream was lost every few seconds. From version 0.8.1:
 *
 *   - the decoder has a buffer back at once when the picture in it is not the newest that has
 *     come: such a picture is passed over, uncopied (every picture is still decoded: each builds
 *     on the one before it);
 *   - the newest is copied out tight, a word at a time (rt/mem.c), a few rows at a go, and
 *     between the goes whatever else the decoder has handed back meanwhile is looked at;
 *   - so at most two of the decoder's buffers are away from it at any moment: the one being
 *     copied, and the newest that waits to be;
 *   - the last picture of a stream that then stands still is always copied: nothing newer comes
 *     that could pass it over. */
#include "jobs.h"
#include "phone.h"

#if RIDGE_CE

/* A SECOND INSTANCE (from version 0.9). The picture of the phone's second screen, the one for the driver display, has a
 * decoder of its own: this same file compiled once more (decode2.c), with every name another one, so that everything
 * below is that instance's own, its marks for the fault handler too. The two share the library: it is told to begin once,
 * by whichever opens first; a component is taken from it and given back to it by one instance at a time; and it is told
 * the end by the first instance, at the face's end, unless the second is opening or holds a component, or its threads could
 * not be ended (second_face.c). In a face in which the first picture's part was never begun nobody tells it the end: the
 * program ends, and the system takes what is left. */
#ifndef DECODE_SECOND
#define DECODE_SECOND 0
#endif
#if DECODE_SECOND
#include "second.h"
#define DECODE_NAME "decode2"
#define decode_there decode2_there
#define decode_open decode2_open
#define decode_close decode2_close
#define decode_end decode2_end
#define decode_give decode2_give
#define decode_copy_out decode2_copy_out
#define decode_newest decode2_newest
#define decode_counts decode2_counts
#define decode_times decode2_times
#define decode_forget_for decode2_forget_for
#define CALLED(what) ridge_decoder2_##what /* the three functions the component calls, by their names in this instance */
#define PART_DECODE PART_SECOND
#define PART_DECODE_OUT PART_SECOND_OUT
extern int decode_library_begun;
extern volatile int decode_library_lock, decode_second_open, decode_second_stays;
/* (Named whole: a name that is put together from parts is not one the lines above reach.) */
#define ENTRY_EVENT RT_ENTRY(ridge_decoder2_event)
#define ENTRY_EMPTIED RT_ENTRY(ridge_decoder2_emptied)
#define ENTRY_FILLED RT_ENTRY(ridge_decoder2_filled)
#else
#define DECODE_NAME "decode"
#define CALLED(what) ridge_decoder_##what
int decode_library_begun;                             /* the library was told to begin */
/* One instance at a time tells the library to begin or to end, and takes or gives back its component there (the lock). The
 * second instance is opening or holds a component (set before its opening begins); or its threads could not be ended, and
 * may still be at the library (second_face.c): in neither case does the first instance tell the library the end. */
volatile int decode_library_lock, decode_second_open, decode_second_stays;
#define ENTRY_EVENT RT_ENTRY(ridge_decoder_event)
#define ENTRY_EMPTIED RT_ENTRY(ridge_decoder_emptied)
#define ENTRY_FILLED RT_ENTRY(ridge_decoder_filled)
#endif

#define DECODER_LIBRARY L"libomxr_core.dll"
static const char decoder_name[] = "OMX.RENESAS.VIDEO.DECODER.H264";

/* What the standard gives numbers to. */
#define COMMAND_STATE 0u
#define STATE_LOADED 1u
#define STATE_IDLE 2u
#define STATE_RUNNING 3u
#define EVENT_ERROR 1u
#define ERROR_TO_PASS_OVER 0x80001005u /* said by the decoder now and then with nothing wrong after it */
#define ERROR_TRY_LATER 0x80001011u
#define INDEX_VIDEO_PORTS 0x01000004u
#define INDEX_PORT_DEFINITION 0x02000001u
#define INDEX_PORT_FORMAT 0x06000001u
#define INDEX_WHOLE_PICTURES 0x7F005000u /* the maker's own: what a buffer of input holds; nought is a whole picture */
#define INDEX_PICTURE_ORDER 0x7F004000u  /* the maker's own: nought is "as they are decoded" */
#define COLOUR_TWO_PLANES 0x15u
#define FLAG_END_OF_PICTURE 0x10u
#define BUFFERS_MOST 32
#define WAIT_FOR_A_STATE_MS 2000u
#define PICTURES 4 /* copies kept: the one being filled, the newest, the one the drawing has, and one more */

/* A structure of the standard begins with its size and its version; behind them, in the ones used here, the port. */
enum { S_SIZE, S_VERSION, S_PORT };
/* The words of a port's definition (0x60 bytes) that this file reads or sets. */
enum { PD_COUNT = 4, PD_LEAST = 5, PD_BYTES = 6, PD_WIDTH = 12, PD_HEIGHT = 13, PD_LINE = 14, PD_ROWS = 15, PD_COLOUR = 20, PD_WORDS = 24 };

/* The head of a buffer, as the standard lays it out for a unit whose addresses are four bytes. */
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
} BufferHead;

/* The component: its own table of functions, as the standard lays it out. */
typedef struct Component Component;
struct Component {
    u32 size, version;
    void *its_own, *of_the_program;
    void *get_version;
    u32 (*command)(Component *self, u32 command, u32 number, void *data);
    u32 (*get)(Component *self, u32 index, void *structure);
    u32 (*set)(Component *self, u32 index, void *structure);
    void *get_config, *set_config, *extension;
    u32 (*state)(Component *self, u32 *state);
    void *tunnel, *use_buffer;
    u32 (*buffer)(Component *self, BufferHead **head, u32 port, void *of_the_program, u32 bytes);
    u32 (*free_buffer)(Component *self, u32 port, BufferHead *head);
    u32 (*take_input)(Component *self, BufferHead *head);
    u32 (*fill_output)(Component *self, BufferHead *head);
};
#if !RIDGE_HOSTED
_Static_assert(sizeof(BufferHead) == 0x4C && __builtin_offsetof(BufferHead, ticks) == 0x30 && __builtin_offsetof(BufferHead, flags) == 0x40,
               "the layout of a buffer's head");
_Static_assert(__builtin_offsetof(Component, command) == 0x14 && __builtin_offsetof(Component, state) == 0x2C &&
               __builtin_offsetof(Component, buffer) == 0x38 && __builtin_offsetof(Component, fill_output) == 0x44,
               "the layout of the component's table of functions");
#endif

enum { L_INIT, L_DEINIT, L_HANDLE, L_FREE, L_LOG, L_COUNT };
static const char *const library_wanted[L_COUNT] = {"OMX_Init", "OMX_Deinit", "OMX_GetHandle", "OMX_FreeHandle", "OMXR_SetLogMode"};
static void *library_found[L_COUNT];
typedef u32 (*Plain)(void);
typedef u32 (*Number)(u32 n);
typedef u32 (*Handle)(Component **out, const char *name, void *of_the_program, void *answers);
typedef u32 (*Free)(Component *component);

static struct {
    int found;            /* the library and its five functions: 1 there, -1 not */
    Component *component;
    u32 in_port, out_port;
    u32 width, height, left, top; /* the picture as shown, and where it begins in what is decoded */
    u32 line, rows;               /* how the decoder lays a picture out: bytes a line, lines of brightness */
    BufferHead *in[BUFFERS_MOST], *out[BUFFERS_MOST];
    u32 in_count, out_count;
    volatile u32 in_free;         /* bit n: input buffer n is this program's to fill */
    BufferHead *volatile filled[64];
    volatile u32 filled_put, filled_got;
    /* Two threads have the component in hand: the one that gives it pictures and lets it go (the ring's reader), and the one
     * that copies its pictures out and hands their buffers back. The first says `closing` before it lets the component go and
     * waits until the second is outside; the second says `handing` before it looks at `closing`. */
    volatile int closing, handing;
    /* The copying thread's own, and nobody else's while it is at the component: the newest picture the decoder has handed
     * back and that is not copied yet, and which forgetting (below) it came after. */
    BufferHead *waits;
    u32 waits_after;
    /* Also the copying thread's own: buffers the decoder did not take when they were handed back. Each is handed back again at
     * the next look, for as long as it takes. */
    BufferHead *owed[BUFFERS_MOST];
    u32 owed_count, back_refused, back_said;
    int short_said;
    int late;                     /* the decoder did not take "pictures out as they are decoded": each comes back when the next has gone in */
    int forgot_known;             /* decode_forget_for has been asked at least once */
    u32 forgot, skip;             /* the asking it last forgot for; and how many pictures that come back next are of the stream before */
    u32 forgets;                  /* goes up at every forgetting: a picture that came back before the newest one is never shown */
    volatile u32 errors, given, decoded, refused;
    /* For the log's account of where the time goes: pictures copied out and pictures passed over; how long the copies took, in
     * all and the longest; and the longest wait for a buffer to give a picture in. */
    volatile u32 copied, passed_over, copy_ms, copy_ms_most, wait_ms_most;
    u32 refused_said;             /* how often the log has been told why a picture was not taken (the first few times only) */
    uptr first_at;                /* where the first picture's bytes lay: said once, for the unit's memory map */
    volatile int lock;
    volatile int copying, copy_stop;
    u8 *picture[PICTURES];
    volatile i32 newest, showing; /* which copy is the newest; which one the drawing has; -1: none */
    volatile u32 number;          /* goes up with every picture copied out */
    u32 first_sum;
    void *answers[3];
} decoder = {.newest = -1, .showing = -1};

static void locked(void)
{
    u32 turns = 0;
    /* A sleep of nought gives way only to threads as urgent or more; the holder may be less urgent than this one. After a few
     * turns the wait is a real one, so that the holder runs. */
    while (__sync_lock_test_and_set(&decoder.lock, 1)) os_sleep(turns++ < 4 ? 0 : 1);
}

static void unlocked(void)
{
    __sync_lock_release(&decoder.lock);
}

/* ---- what the component calls, on its own threads ---- */

u32 CALLED(event)(Component *component, void *of_the_program, u32 event, u32 first)
{
    (void)component;
    (void)of_the_program;
    if (event == EVENT_ERROR && first != ERROR_TO_PASS_OVER) decoder.errors++;
    return 0;
}

u32 CALLED(emptied)(Component *component, void *of_the_program, BufferHead *head)
{
    u32 i;
    (void)component;
    (void)of_the_program;
    for (i = 0; i < decoder.in_count; i++)
        if (decoder.in[i] == head) __sync_fetch_and_or(&decoder.in_free, 1u << i);
    return 0;
}

u32 CALLED(filled)(Component *component, void *of_the_program, BufferHead *head)
{
    u32 put = decoder.filled_put;
    (void)component;
    (void)of_the_program;
    decoder.filled[put & 63] = head; /* one caller: the component hands its pictures back one at a time */
    __sync_synchronize();
    decoder.filled_put = put + 1;
    return 0;
}

/* ---- opening ---- */

static int there_do(void)
{
    void *library;
    i32 i;
    if (decoder.found) return decoder.found == 1;
    decoder.found = -1;
    library = rt_library(DECODER_LIBRARY);
    if (!library) {
        log_line(DECODE_NAME ": the unit's decoder library is not there, or the system would not load it");
        return 0;
    }
    for (i = 0; i < L_COUNT; i++) {
        library_found[i] = rt_symbol(library, library_wanted[i]);
        if (!library_found[i]) {
            log_line(DECODE_NAME ": the decoder library has no %s: the decoder is not used", library_wanted[i]);
            return 0;
        }
    }
    decoder.answers[0] = ENTRY_EVENT;
    decoder.answers[1] = ENTRY_EMPTIED;
    decoder.answers[2] = ENTRY_FILLED;
    decoder.found = 1;
    return 1;
}

static int state_within(u32 wanted, u32 ms)
{
    u32 waited, state = 0;
    for (waited = 0; waited <= ms; waited += 10) {
        if (decoder.component->state(decoder.component, &state) == 0 && state == wanted) return 1;
        os_sleep(10);
    }
    log_line(DECODE_NAME ": the decoder did not come to state %u within %u ms (it says %u)", wanted, ms, state);
    return 0;
}

/* One port's definition asked for, changed and set; then asked for once more, for what the component made of it. */
static int port_set(u32 port, int output, u32 coded_width, u32 coded_height, u32 *definition)
{
    Component *c = decoder.component;
    u32 answer;
    memset(definition, 0, PD_WORDS * 4);
    definition[S_SIZE] = PD_WORDS * 4;
    definition[S_PORT] = port;
    answer = c->get(c, INDEX_PORT_DEFINITION, definition);
    if (answer) {
        log_line(DECODE_NAME ": the definition of port %u could not be had: %08x", port, answer);
        return 0;
    }
    definition[PD_WIDTH] = coded_width;
    definition[PD_HEIGHT] = coded_height;
    if (output) {
        definition[PD_LINE] = (coded_width + 31) & ~31u;
        definition[PD_ROWS] = (coded_height + 31) & ~31u;
        definition[PD_COLOUR] = COLOUR_TWO_PLANES;
    }
    answer = c->set(c, INDEX_PORT_DEFINITION, definition);
    if (answer) {
        log_line(DECODE_NAME ": port %u did not take %u by %u: %08x", port, coded_width, coded_height, answer);
        return 0;
    }
    answer = c->get(c, INDEX_PORT_DEFINITION, definition);
    if (answer || !definition[PD_COUNT] || definition[PD_COUNT] > BUFFERS_MOST || !definition[PD_BYTES]) {
        log_line(DECODE_NAME ": port %u says %u buffers of %u bytes (%08x): not used", port, definition[PD_COUNT], definition[PD_BYTES], answer);
        return 0;
    }
    return 1;
}

/* A setting of the maker's own: asked for, made nought, set. 1 when the component took it. */
static int setting_nought(u32 index, u32 port)
{
    Component *c = decoder.component;
    u32 words[4] = {16, 0, port, 0};
    if (c->get(c, index, words)) return 0;
    words[3] = 0;
    return c->set(c, index, words) == 0;
}

static void close_do(void);

/* Open the decoder for pictures of that size. 1 when it runs. */
static int open_do(const H264Size *size)
{
    static u32 in_port[PD_WORDS], out_port[PD_WORDS];
    Component *c;
    u32 ports[4] = {16, 0, 0, 0}, format[7], answer, i, began = os_ticks();
    if (!there_do()) return 0;
    if (decoder.component) close_do();
    if (!size || !size->width || !size->height || size->width > 748 || size->height > 856 || !size->frames_only) {
        log_line(DECODE_NAME ": pictures of %u by %u are not taken", size ? size->width : 0, size ? size->height : 0);
        return 0;
    }
    /* The beginning is told once, by whichever instance opens first, and a component is taken from the library by one
     * instance at a time: the other waits here for that to be done. */
    while (__sync_lock_test_and_set(&decode_library_lock, 1)) os_sleep(1);
    answer = 0;
    if (!decode_library_begun) {
        ((Number)library_found[L_LOG])(0);
        answer = ((Plain)library_found[L_INIT])();
        if (!answer) decode_library_begun = 1;
    }
    if (answer) {
        __sync_lock_release(&decode_library_lock);
        log_line(DECODE_NAME ": the decoder library did not begin: %08x", answer);
        return 0;
    }
    answer = ((Handle)library_found[L_HANDLE])(&decoder.component, decoder_name, NULL, decoder.answers);
    __sync_lock_release(&decode_library_lock);
    c = decoder.component;
    if (answer || !c) {
        log_line(DECODE_NAME ": the unit did not give this program a decoder: %08x (the car's own player may have the only one)", answer);
        decoder.component = NULL;
        return 0;
    }
    decoder.width = size->width;
    decoder.height = size->height;
    decoder.left = size->left;
    decoder.top = size->top;
    answer = c->get(c, INDEX_VIDEO_PORTS, ports);
    if (answer || ports[2] < 2) {
        log_line(DECODE_NAME ": the decoder's ports could not be had: %08x, %u ports", answer, ports[2]);
        goto failed;
    }
    decoder.in_port = ports[3];
    decoder.out_port = ports[3] + 1;
    if (!port_set(decoder.in_port, 0, size->coded_width, size->coded_height, in_port) ||
        !port_set(decoder.out_port, 1, size->coded_width, size->coded_height, out_port))
        goto failed;
    decoder.line = out_port[PD_LINE] ? out_port[PD_LINE] : ((size->coded_width + 31) & ~31u);
    decoder.rows = out_port[PD_ROWS] ? out_port[PD_ROWS] : size->coded_height;
    /* The output's format: asked for, and its colours set to two planes. */
    memset(format, 0, sizeof format);
    format[S_SIZE] = sizeof format;
    format[S_PORT] = decoder.out_port;
    c->get(c, INDEX_PORT_FORMAT, format);
    format[3] = 0;
    format[4] = 0;
    format[5] = COLOUR_TWO_PLANES;
    c->set(c, INDEX_PORT_FORMAT, format);
    if (!setting_nought(INDEX_WHOLE_PICTURES, decoder.in_port)) log_line(DECODE_NAME ": the decoder did not take \"whole pictures in\"");
    if (!setting_nought(INDEX_PICTURE_ORDER, decoder.out_port)) {
        decoder.late = 1;
        log_line(DECODE_NAME ": the decoder did not take \"pictures out as they are decoded\": each may come a picture late");
    }

    decoder.in_count = in_port[PD_COUNT];
    decoder.out_count = out_port[PD_COUNT];
    decoder.in_free = 0;
    decoder.filled_put = decoder.filled_got = 0;
    answer = c->command(c, COMMAND_STATE, STATE_IDLE, NULL);
    for (i = 0; !answer && i < decoder.in_count; i++) answer = c->buffer(c, &decoder.in[i], decoder.in_port, NULL, in_port[PD_BYTES]);
    for (i = 0; !answer && i < decoder.out_count; i++) answer = c->buffer(c, &decoder.out[i], decoder.out_port, NULL, out_port[PD_BYTES]);
    if (answer || !state_within(STATE_IDLE, WAIT_FOR_A_STATE_MS)) {
        log_line(DECODE_NAME ": the decoder's buffers could not be had: %08x", answer);
        goto failed;
    }
    decoder.in_free = decoder.in_count >= 32 ? 0xFFFFFFFFu : (1u << decoder.in_count) - 1;
    answer = c->command(c, COMMAND_STATE, STATE_RUNNING, NULL);
    if (answer || !state_within(STATE_RUNNING, WAIT_FOR_A_STATE_MS)) goto failed;
    for (i = 0; i < PICTURES; i++)
        if (!decoder.picture[i]) decoder.picture[i] = mem_get(748u * 856u * 3 / 2);
    for (i = 0; i < PICTURES; i++)
        if (!decoder.picture[i]) {
            /* Without them every picture would go back to the decoder uncopied and nothing would ever be drawn, with nothing to say why. */
            log_line(DECODE_NAME ": no memory for the program's own copies of the pictures: the decoder is not used");
            goto failed;
        }
    for (i = 0; i < decoder.out_count; i++) {
        decoder.out[i]->filled = decoder.out[i]->offset = decoder.out[i]->flags = 0;
        answer = c->fill_output(c, decoder.out[i]);
        if (answer) log_line(DECODE_NAME ": the decoder answered %08x to buffer %u for output at its start", answer, i);
    }
    decoder.errors = decoder.given = decoder.decoded = decoder.refused = 0;
    decoder.copied = decoder.passed_over = decoder.copy_ms = decoder.copy_ms_most = decoder.wait_ms_most = 0;
    decoder.first_sum = 0;
    log_line(DECODE_NAME ": the decoder runs for %u by %u (decoded %u by %u, %u bytes a line, %u lines); %u buffers of %u bytes in, %u of %u out; "
             "opened in %u ms",
             size->width, size->height, size->coded_width, size->coded_height, decoder.line, decoder.rows, decoder.in_count, in_port[PD_BYTES],
             decoder.out_count, out_port[PD_BYTES], os_ticks() - began);
    return 1;
failed:
    close_do();
    return 0;
}

/* Idle, loaded, the buffers given back, the component let go. The library itself stays begun for the next time. */
static void close_do(void)
{
    Component *c = decoder.component;
    u32 i, waited;
    if (!c) return;
    /* Nobody begins anything with the component from here on, and whoever is at it is waited for: a buffer handed back to a
     * component that is going idle, or gone, is a call into something that is no longer there. */
    decoder.closing = 1;
    __sync_synchronize();
    for (waited = 0; decoder.handing && waited < 6000; waited++) os_sleep(1); /* longer than a line of the log can wait for the log */
    locked();
    decoder.newest = decoder.showing = -1;
    unlocked();
    c->command(c, COMMAND_STATE, STATE_IDLE, NULL);
    state_within(STATE_IDLE, WAIT_FOR_A_STATE_MS);
    c->command(c, COMMAND_STATE, STATE_LOADED, NULL);
    for (i = 0; i < decoder.in_count; i++)
        if (decoder.in[i]) c->free_buffer(c, decoder.in_port, decoder.in[i]);
    for (i = 0; i < decoder.out_count; i++)
        if (decoder.out[i]) c->free_buffer(c, decoder.out_port, decoder.out[i]);
    state_within(STATE_LOADED, WAIT_FOR_A_STATE_MS);
    while (__sync_lock_test_and_set(&decode_library_lock, 1)) os_sleep(1); /* given back by one instance at a time, as it is taken */
    ((Free)library_found[L_FREE])(c);
    __sync_lock_release(&decode_library_lock);
    memset(decoder.in, 0, sizeof decoder.in);
    memset(decoder.out, 0, sizeof decoder.out);
    decoder.in_count = decoder.out_count = 0;
    decoder.in_free = 0;
    decoder.component = NULL;
    decoder.filled_put = decoder.filled_got = 0; /* what it had handed back is gone with it */
    memset((void *)decoder.filled, 0, sizeof decoder.filled); /* (no head of a decoder that is gone stands in the line for the next one) */
    decoder.waits = NULL;                        /* and so is the picture that waited to be copied */
    decoder.owed_count = 0;                      /* and what it did not take back */
    decoder.late = 0;
    decoder.skip = 0;
    __sync_synchronize(); /* the thread that copies out sees all of the above before it sees that the closing is over */
    decoder.closing = 0;
    log_line(DECODE_NAME ": the decoder is let go: %u pictures given, %u decoded, %u errors (%u copied out, %u passed over)", decoder.given,
             decoder.decoded, decoder.errors, decoder.copied, decoder.passed_over);
}

/* ---- pictures in ---- */

/* One whole picture, each of its units with a start code in front. 1 when the decoder has all of it. */
int decode_give(const u8 *data, u32 length, u32 time_low, u32 time_high)
{
    Component *c = decoder.component;
    u32 at = 0, began, waited = 0, tries, i, n, answer, taken = 0;
    if (!c || !length) return 0;
    while (at < length) {
        BufferHead *head = NULL;
        /* Up to a second and a half, by the clock, for a buffer the decoder has read. (The ring holds some two seconds of the
         * stream: a decoder that stands still for a moment is waited for as long as that costs nothing. In test T-0018 it once
         * took nothing back for a whole second, and the picture given up for that cost a new stream.) */
        for (began = os_ticks(), waited = 0; !head; waited = os_ticks() - began) {
            u32 free = decoder.in_free;
            for (i = 0; i < decoder.in_count && !head; i++)
                if (free >> i & 1) {
                    __sync_fetch_and_and(&decoder.in_free, ~(1u << i));
                    head = decoder.in[i];
                    taken = i;
                }
            if (head || waited >= 1500) break;
            os_sleep(1);
        }
        if (waited > decoder.wait_ms_most) decoder.wait_ms_most = waited;
        if (!head) {
            decoder.refused++;
            /* The decoder has taken nothing back for that long. Why a picture was not taken is said, the first few times, with
             * who had the decoder's buffers for output at that moment: in test T-0018 it happened once, and the log of version
             * 0.8.0 could not say which of the two ways it was, nor whether the decoder stood still by itself. */
            if (decoder.refused_said++ < 8)
                log_line(DECODE_NAME ": no buffer to give a picture in came back from the decoder in %u ms (%u pictures given, %u handed back so far; "
                         "of its buffers for output the program had %u, one of them waiting: %d; at the copying: %d; owed: %u)",
                         waited, decoder.given, decoder.decoded, decoder.decoded - decoder.copied - decoder.passed_over, decoder.waits != NULL,
                         (int)decoder.handing, decoder.owed_count);
            return 0;
        }
        n = length - at < head->room ? length - at : head->room;
        part_enter(PART_DECODE); /* from here the decoder's own memory is written and its library called (os.c, the marks) */
        mem_copy_words(head->data, data + at, n); /* the decoder's memory: a word at a time (rt/mem.c) */
        head->filled = n;
        head->offset = 0;
        head->ticks = 0;
        /* What the car's own filter hands the decoder as a picture's time is its sample's time as it is, nought if it has none
         * (read in the filter). Here: the eight bytes the ring has in front of the picture, as they are. */
        head->time_low = time_low;
        head->time_high = time_high;
        head->flags = at + n == length ? FLAG_END_OF_PICTURE : 0;
        for (tries = 0; tries < 100; tries++) {
            answer = c->take_input(c, head);
            if (answer != ERROR_TRY_LATER) break;
            os_sleep(5);
        }
        part_leave(PART_DECODE);
        if (answer) {
            __sync_fetch_and_or(&decoder.in_free, 1u << taken); /* the buffer that was taken is free again: the decoder did not take it */
            decoder.refused++;
            if (decoder.refused_said++ < 8)
                log_line(DECODE_NAME ": the decoder answered %08x to a picture, asked %u times (%u pictures given, %u handed back so far; of its "
                         "buffers for output the program had %u, one of them waiting: %d; at the copying: %d; owed: %u)",
                         answer, tries < 100 ? tries + 1 : tries, decoder.given, decoder.decoded,
                         decoder.decoded - decoder.copied - decoder.passed_over, decoder.waits != NULL, (int)decoder.handing, decoder.owed_count);
            return 0;
        }
        at += n;
    }
    decoder.given++;
    return 1;
}

/* ---- pictures out ----
 *
 * One thread does all of this (whoever calls decode_copy_out; picture.c has a thread for it). The component's own thread only
 * puts what it hands back into a line (its function for a picture that is filled, above). */

#define ROWS_A_GO 32u /* rows copied between two looks at what else the decoder has handed back: about a millisecond of copying */

#define LOOKS_AT_A_GO 32u /* how many buffers one look takes out of the line before it ends: the caller comes again at once */

/* A buffer goes back to the decoder. What the decoder answers is looked at: one it does not take (it answers "try later" to a
 * picture given in often enough) is kept and handed back again at the next look, so that no buffer is ever with nobody. */
static void handed_back(Component *c, BufferHead *head)
{
    u32 answer;
    head->filled = head->offset = head->flags = 0;
    answer = c->fill_output(c, head);
    if (!answer) return;
    decoder.back_refused++;
    if (decoder.owed_count < BUFFERS_MOST) decoder.owed[decoder.owed_count++] = head;
    if (decoder.back_said++ < 8)
        log_line(DECODE_NAME ": the decoder answered %08x to a buffer handed back: it is handed back again at the next look (%u such answers so far)",
                 answer, decoder.back_refused);
}

/* What the decoder has handed back since the last look, in its order. A picture behind which a newer one has come goes
 * straight back to the decoder, uncopied; the newest stays out and waits to be copied. How many were looked at. */
static u32 looked(Component *c)
{
    u32 n = 0, need = decoder.line * decoder.rows + decoder.line * ((decoder.top + decoder.height + 1) / 2);
    if (decoder.owed_count && !decoder.closing) {
        /* What the decoder did not take back at an earlier look: once more, each of them. */
        BufferHead *again[BUFFERS_MOST];
        u32 owed = decoder.owed_count, i;
        for (i = 0; i < owed; i++) again[i] = decoder.owed[i];
        decoder.owed_count = 0;
        for (i = 0; i < owed; i++) handed_back(c, again[i]);
    }
    /* Not for ever, and not into a closing: a decoder that hands a buffer straight back each time it is handed one would keep
     * this thread here, more urgent than ordinary work, with the closing waiting for it. */
    while (n < LOOKS_AT_A_GO && !decoder.closing) {
        u32 got = decoder.filled_got, after;
        BufferHead *head;
        int old;
        if (got == decoder.filled_put) return n;
        /* The count first and the place after it, in that order also on a processor that would read the two the other way
         * round: the decoder's thread writes the place, then the count. */
        __sync_synchronize();
        head = decoder.filled[got & 63];
        decoder.filled_got = got + 1;
        n++;
        if (!head) continue;
        if (!head->data || !head->filled || head->filled + head->offset > head->room || need > head->filled) {
            if (!decoder.short_said) {
                decoder.short_said = 1;
                log_line(DECODE_NAME ": a picture came back that is not as large as worked out, and is left out: %u bytes from %u in a buffer of %u, "
                         "where %u were looked for (said once)", head->filled, head->offset, head->room, need);
            }
            handed_back(c, head);
            continue;
        }
        decoder.decoded++;
        locked();
        old = decoder.skip != 0; /* the last picture of the stream before, which a decoder that is one late hands back now: not shown */
        if (old) decoder.skip--;
        after = decoder.forgets;
        unlocked();
        if (old) {
            handed_back(c, head);
            continue;
        }
        if (decoder.waits) {
            handed_back(c, decoder.waits); /* a newer one has come behind it */
            decoder.passed_over++;
        }
        decoder.waits = head;
        decoder.waits_after = after;
    }
    return n;
}

/* One picture copied out tight, a few rows at a go. Between the goes the decoder gets back whatever else it has handed over
 * meanwhile, but for the newest. 0: a closing began, and nothing of the copy is used. */
static int copied_out(Component *c, const BufferHead *head, u8 *to)
{
    const u8 *from = head->data + head->offset + decoder.top * decoder.line + decoder.left;
    u32 y;
    for (y = 0; y < decoder.height; y++) {
        mem_copy_words(to + y * decoder.width, from + y * decoder.line, decoder.width);
        if (y % ROWS_A_GO == ROWS_A_GO - 1) {
            if (decoder.closing) return 0;
            looked(c);
        }
    }
    to += decoder.width * decoder.height;
    from = head->data + head->offset + decoder.line * decoder.rows + (decoder.top / 2) * decoder.line + (decoder.left & ~1u);
    for (y = 0; y < decoder.height / 2; y++) {
        mem_copy_words(to + y * decoder.width, from + y * decoder.line, decoder.width);
        if (y % ROWS_A_GO == ROWS_A_GO - 1) {
            if (decoder.closing) return 0;
            looked(c);
        }
    }
    return 1;
}

/* What the decoder has handed back is looked at, and the newest picture copied out. Called by whoever wants pictures, on its own
 * thread, as often as it likes; 1 when there was anything to do. */
int decode_copy_out(void)
{
    Component *c;
    BufferHead *head;
    u32 began, took = 0, after, first_filled = 0, first_offset = 0;
    uptr first_at = 0;
    i32 target, first = -1;
    int did;
    /* Said first, looked second (decode_close does the same the other way round): one of the two always sees the other. */
    decoder.handing = 1;
    __sync_synchronize();
    /* Whether a closing is on is asked FIRST, and what the decoder is only after: a closing that began before this thread said
     * `handing` is seen here; one that begins after it waits for this thread; and one that was over before leaves no component. */
    if (decoder.closing) {
        decoder.handing = 0;
        return 0;
    }
    __sync_synchronize(); /* (so also on a processor that would read the next two before the one above) */
    c = decoder.component;
    if (!c) {
        decoder.handing = 0;
        return 0;
    }
    part_enter(PART_DECODE_OUT); /* from here the decoder's own memory is read and its library called (os.c, the marks) */
    did = looked(c) != 0;
    head = decoder.waits;
    if (head) {
        after = decoder.waits_after;
        decoder.waits = NULL;
        did = 1;
        locked();
        for (target = 0; target < PICTURES - 1 && (target == decoder.newest || target == decoder.showing); target++) {
        }
        unlocked();
        began = os_ticks();
        if (decoder.picture[target] && copied_out(c, head, decoder.picture[target])) {
            took = os_ticks() - began;
            if (!decoder.copied) { /* a decoder's first picture: said below, when the buffer is back with the decoder */
                first = target;
                first_at = (uptr)head->data;
                first_filled = head->filled;
                first_offset = head->offset;
            }
            locked();
            if (decoder.forgets == after) { /* else it came back before the phone was last asked to draw: an old picture, not shown */
                decoder.newest = target;
                decoder.number++;
            }
            unlocked();
            decoder.copy_ms += took;
            if (took > decoder.copy_ms_most) decoder.copy_ms_most = took;
            decoder.copied++;
        }
        /* Back to the decoder, unless a closing has begun: then the component is not called any more, and has its buffers
         * given back by the closing itself. */
        if (!decoder.closing) handed_back(c, head);
    }
    part_leave(PART_DECODE_OUT);
    decoder.handing = 0;
    if (first >= 0) {
        /* Outside the decoder: the sum of 640,000 bytes and two lines of the log are nothing the decoder, or a closing, should
         * wait for. (The copy is this program's own memory; a picture copied behind it goes into another of the four.) */
        decoder.first_at = first_at;
        decoder.first_sum = phone_code_sum(decoder.picture[first], decoder.width * decoder.height & ~3u);
        log_line(DECODE_NAME ": the first picture is out: %u bytes in the buffer from %u, and the sum of its brightness as read is %08x", first_filled,
                 first_offset, decoder.first_sum);
        log_line(DECODE_NAME ": its buffer lies at %P, and the copy out of it took %u ms", first_at, took);
    }
    return did;
}

/* The newest picture, for the drawing: its bytes (brightness, then the pairs of colour), and its number. NULL when there is none.
 * What is handed out stays as it is until this is asked again. */
const u8 *decode_newest(u32 *width, u32 *height, u32 *number)
{
    const u8 *picture = NULL;
    locked();
    if (decoder.newest >= 0) {
        decoder.showing = decoder.newest;
        picture = decoder.picture[decoder.showing];
        *number = decoder.number;
    }
    unlocked();
    *width = decoder.width;
    *height = decoder.height;
    return picture;
}

/* What was decoded before the phone was last asked to draw for the program is an old picture: it is forgotten, once for each
 * such asking (the keeper counts them, phone.c). The ring's reader asks before it gives a picture, and the drawing asks before it
 * draws one; whichever comes first does it, and the other finds it done. A decoder that hands each picture back one late still
 * holds the last picture of the stream before: that one is passed over when it comes. */
void decode_forget_for(u32 beginning)
{
    locked();
    /* Only for an asking that is newer than the one last forgotten for: the ring's reader and the drawing each read the
     * keeper's count and come here a moment apart, and the one that read it before a take must not undo the other's. */
    if (!decoder.forgot_known || (i32)(beginning - decoder.forgot) > 0) {
        decoder.forgot_known = 1;
        decoder.forgot = beginning;
        decoder.forgets++; /* a picture that waits to be copied, or is being copied, came back before this: it is not shown */
        decoder.newest = decoder.showing = -1;
        decoder.skip = decoder.late && decoder.component && decoder.given > decoder.decoded ? 1u : 0u;
    }
    unlocked();
}

void decode_counts(u32 *given, u32 *decoded, u32 *errors, u32 *refused, u32 *first_sum)
{
    *given = decoder.given;
    *decoded = decoder.decoded;
    *errors = decoder.errors;
    *refused = decoder.refused;
    *first_sum = decoder.first_sum;
}

/* Where the time goes, for the log: how many pictures were copied out and how many passed over; how long the copies took, in all
 * and the longest; the longest wait for a buffer to give a picture in; and where the first picture's bytes lay. */
void decode_times(u32 *copied, u32 *passed_over, u32 *copy_ms, u32 *copy_ms_most, u32 *wait_ms_most)
{
    *copied = decoder.copied;
    *passed_over = decoder.passed_over;
    *copy_ms = decoder.copy_ms;
    *copy_ms_most = decoder.copy_ms_most;
    *wait_ms_most = decoder.wait_ms_most;
}

/* When the program ends: the decoder let go, and the library told the end. */
static void end_do(void)
{
    close_do();
#if !DECODE_SECOND
    /* Not while the second instance is opening or holds a component, and not when its threads could not be ended
     * (second_face.c says so in the log): they may be inside the library. */
    while (__sync_lock_test_and_set(&decode_library_lock, 1)) os_sleep(1);
    if (decode_library_begun && !decode_second_open && !decode_second_stays && library_found[L_DEINIT]) {
        ((Plain)library_found[L_DEINIT])();
        decode_library_begun = 0;
    }
    __sync_lock_release(&decode_library_lock);
#endif
}
/* ---- what the rest of the program calls to open and to let go ----
 *
 * Each says for its length that calls into the decoder's library are being made, for the fault handler's mark (os.c). The
 * giving of a picture and the copying out say it themselves, around what touches the decoder: the thread that gives and the
 * thread that copies out each have a bit of their own. */
int decode_there(void)
{
    int answer;
    part_enter(PART_DECODE);
    answer = there_do();
    part_leave(PART_DECODE);
    return answer;
}

int decode_open(const H264Size *size)
{
    int answer;
    part_enter(PART_DECODE);
#if DECODE_SECOND
    decode_second_open = 1; /* before the opening begins: the first instance's end looks at this word under the library's lock */
#endif
    answer = open_do(size);
#if DECODE_SECOND
    decode_second_open = decoder.component != NULL;
#endif
    part_opened(PART_DECODE, decoder.component != NULL);
    part_leave(PART_DECODE);
    return answer;
}

void decode_close(void)
{
    part_enter(PART_DECODE);
    close_do();
#if DECODE_SECOND
    decode_second_open = 0;
#endif
    part_opened(PART_DECODE, 0);
    part_leave(PART_DECODE);
}

void decode_end(void)
{
    part_enter(PART_DECODE);
    end_do();
#if DECODE_SECOND
    decode_second_open = 0;
#endif
    part_opened(PART_DECODE, 0);
    part_leave(PART_DECODE);
}
#endif
