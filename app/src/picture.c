/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The phone's picture, drawn inside Qt's own drawing (from version 0.8).
 *
 * Until version 0.8 the unit's program asked the graphics library for nothing: its one start of
 * graphics of its own, with a window and a surface, took the unit down (test T-0006, decision
 * D-051). Decision D-098 changes that rule to this, and no further: the program makes no window
 * and no surface, and asks the graphics library for nothing but to draw one rectangle AT THE ONE
 * MOMENT QT HANDS IT: when Qt has drawn the frame of the program's own view and before it shows
 * it. The surface, and everything that says where the drawing goes, are Qt's; this file leaves
 * them as it found them.
 *
 * What it does at that moment (the calls are the published ones of the graphics standard; which
 * of Qt's settings have to be noted and put back is stated by a public description of a program
 * that draws the same way, the design's section 13):
 *
 *   1. notes what it is about to touch: where the drawing goes on the surface, which program
 *      of the graphics library is in use, which buffer of corners, which picture unit is the
 *      active one and which pictures units 0 and 1 hold, how rows of bytes are counted, whether
 *      the first list of corners is on, and whether five of the library's tests are on;
 *   2. puts the newest decoded picture into two pictures of the library, when it is a new one:
 *      the brightness, a byte a point; and the colours, a pair of bytes for every second point of
 *      every second row;
 *   3. draws one rectangle where the picture belongs, with a small program of its own that makes
 *      a colour of the brightness and the pair, by the published numbers for such pictures;
 *   4. puts everything of 1 back.
 *
 * No function is called that takes a decimal number by value: the unit's libraries take those in
 * other registers than this program gives them in (the build looks for such numbers and fails).
 * The corners are whole numbers, and the program of the graphics library works the rest out.
 *
 * Called on the thread that runs Qt's event loop: in a program like this one Qt draws there
 * (read in the car's own Qt; the design's section 13). */
#include "jobs.h"
#include "phone.h"
#include "second.h"

#if RIDGE_CE

#define GRAPHICS_LIBRARY L"libGLESv2.dll"

/* The standard's numbers. */
#define GL_TRIANGLE_STRIP 5u
#define GL_CULL_FACE 0x0B44u
#define GL_DEPTH_TEST 0x0B71u
#define GL_STENCIL_TEST 0x0B90u
#define GL_VIEWPORT 0x0BA2u
#define GL_BLEND 0x0BE2u
#define GL_SCISSOR_TEST 0x0C11u
#define GL_UNPACK_ALIGNMENT 0x0CF5u
#define GL_TEXTURE_2D 0x0DE1u
#define GL_BYTE 0x1400u
#define GL_UNSIGNED_BYTE 0x1401u
#define GL_LUMINANCE 0x1909u
#define GL_LUMINANCE_ALPHA 0x190Au
#define GL_LINEAR 0x2601u
#define GL_TEXTURE_MAG_FILTER 0x2800u
#define GL_TEXTURE_MIN_FILTER 0x2801u
#define GL_TEXTURE_WRAP_S 0x2802u
#define GL_TEXTURE_WRAP_T 0x2803u
#define GL_TEXTURE_BINDING_2D 0x8069u
#define GL_CLAMP_TO_EDGE 0x812Fu
#define GL_TEXTURE0 0x84C0u
#define GL_ACTIVE_TEXTURE 0x84E0u
#define GL_VERTEX_ATTRIB_ARRAY_ENABLED 0x8622u
#define GL_ARRAY_BUFFER 0x8892u
#define GL_ARRAY_BUFFER_BINDING 0x8894u
#define GL_FRAGMENT_SHADER 0x8B30u
#define GL_VERTEX_SHADER 0x8B31u
#define GL_COMPILE_STATUS 0x8B81u
#define GL_LINK_STATUS 0x8B82u
#define GL_CURRENT_PROGRAM 0x8B8Du

/* Every function of the graphics library this program may call: this list, and nothing else of it (the tests hold the program to it). */
enum {
    G_ERROR, G_NUMBERS, G_IS_ON, G_ON, G_OFF, G_WHERE, G_UNIT, G_PICTURE, G_PICTURES, G_WHOLE, G_PART, G_HOW, G_ROWS,
    G_SHADER, G_TEXT, G_COMPILE, G_SHADER_SAYS, G_SHADER_WORDS, G_PROGRAM, G_ATTACH, G_NAME, G_LINK, G_PROGRAM_SAYS, G_USE, G_PLACE, G_SET,
    G_CORNERS_ON, G_CORNERS_OFF, G_CORNERS, G_CORNERS_SAY, G_BUFFER, G_DRAW, G_COUNT
};
static const char *const graphics_wanted[G_COUNT] = {
    "glGetError", "glGetIntegerv", "glIsEnabled", "glEnable", "glDisable", "glViewport", "glActiveTexture", "glBindTexture", "glGenTextures",
    "glTexImage2D", "glTexSubImage2D", "glTexParameteri", "glPixelStorei",
    "glCreateShader", "glShaderSource", "glCompileShader", "glGetShaderiv", "glGetShaderInfoLog", "glCreateProgram", "glAttachShader",
    "glBindAttribLocation", "glLinkProgram", "glGetProgramiv", "glUseProgram", "glGetUniformLocation", "glUniform1i",
    "glEnableVertexAttribArray", "glDisableVertexAttribArray", "glVertexAttribPointer", "glGetVertexAttribiv", "glBindBuffer", "glDrawArrays",
};
static void *g[G_COUNT];

typedef u32 (*Call0)(void);
typedef u32 (*Call1)(uptr a);
typedef u32 (*Call2)(uptr a, uptr b);
typedef u32 (*Call3)(uptr a, uptr b, uptr c);
typedef u32 (*Call4)(uptr a, uptr b, uptr c, uptr d);
typedef u32 (*Call6)(uptr a, uptr b, uptr c, uptr d, uptr e, uptr f);
typedef u32 (*Call9)(uptr a, uptr b, uptr c, uptr d, uptr e, uptr f, uptr g, uptr h, uptr i);
#define G0(f) ((Call0)g[f])()
#define G1(f, a) ((Call1)g[f])((uptr)(a))
#define G2(f, a, b) ((Call2)g[f])((uptr)(a), (uptr)(b))
#define G3(f, a, b, c) ((Call3)g[f])((uptr)(a), (uptr)(b), (uptr)(c))
#define G4(f, a, b, c, d) ((Call4)g[f])((uptr)(a), (uptr)(b), (uptr)(c), (uptr)(d))

/* The small program of the graphics library: where a corner goes and which point of the picture belongs to it; and what colour a
 * point has, from its brightness and its pair of colour bytes (the numbers are the published ones for pictures whose brightness
 * runs from 16 to 235). Our own text. */
static const char corner_text[] = "attribute vec2 corner;\n"
                                  "varying vec2 point;\n"
                                  "void main() {\n"
                                  "    gl_Position = vec4(corner, 0.0, 1.0);\n"
                                  "    point = vec2(corner.x * 0.5 + 0.5, 0.5 - corner.y * 0.5);\n"
                                  "}\n";
static const char colour_text[] = "precision mediump float;\n"
                                  "varying vec2 point;\n"
                                  "uniform sampler2D brightness;\n"
                                  "uniform sampler2D colours;\n"
                                  "void main() {\n"
                                  "    float light = (texture2D(brightness, point).r - 0.0627) * 1.1644;\n"
                                  "    vec2 pair = texture2D(colours, point).ra - vec2(0.502, 0.502);\n"
                                  "    gl_FragColor = vec4(light + 1.596 * pair.y, light - 0.3918 * pair.x - 0.813 * pair.y, light + 2.0172 * pair.x, 1.0);\n"
                                  "}\n";
static const i8 corners[8] = {-1, -1, 1, -1, -1, 1, 1, 1};

static struct {
    int state; /* 0: not set up; 1: ready; -1: could not be set up, and nothing is drawn by this start */
    u32 program, pictures[2];
    u32 width, height, number; /* of the picture the two pictures of the library hold now */
    u32 drawn, said, refused, refused_said; /* refused: how many drawings in a row the library has said an error of */
    volatile u32 news, news_ms, news_ms_most; /* drawings that put a new picture into the library's two; how long those took, in all and the longest */
    i32 x, y; /* where the picture's upper left corner belongs, counted from the upper left of the view */
} drawing;

static u32 shader(u32 kind, const char *text)
{
    static char words[240];
    u32 made = G1(G_SHADER, kind);
    i32 ok = 0, length = 0;
    if (!made) return 0;
    G4(G_TEXT, made, 1, &text, NULL);
    G1(G_COMPILE, made);
    G3(G_SHADER_SAYS, made, GL_COMPILE_STATUS, &ok);
    if (ok) return made;
    words[0] = 0;
    G4(G_SHADER_WORDS, made, sizeof words - 1, &length, words);
    words[length >= 0 && length < (i32)sizeof words ? length : 0] = 0;
    log_line("picture: the graphics library does not take this program's %s part: %s", kind == GL_VERTEX_SHADER ? "corner" : "colour", words);
    return 0;
}

/* Once, at the first frame: the names, the small program, the two pictures. */
static void set_up(void)
{
    void *library = rt_library(GRAPHICS_LIBRARY);
    u32 corner_part, colour_part;
    i32 i, ok = 0;
    drawing.state = -1;
    if (!library) {
        log_line("picture: the graphics library is not there");
        return;
    }
    for (i = 0; i < G_COUNT; i++) {
        g[i] = rt_symbol(library, graphics_wanted[i]);
        if (!g[i]) {
            log_line("picture: the graphics library has no %s: nothing is drawn", graphics_wanted[i]);
            return;
        }
    }
    for (i = 0; G0(G_ERROR); i++) { /* whatever was said before this program came is not this program's */
        if (i >= 16) {
            /* An error at every asking, with nothing asked for: the graphics library is not this program's to use at this moment. */
            log_line("picture: the graphics library says an error at every asking, with nothing asked of it: nothing is drawn");
            return;
        }
    }
    corner_part = shader(GL_VERTEX_SHADER, corner_text);
    colour_part = shader(GL_FRAGMENT_SHADER, colour_text);
    drawing.program = corner_part && colour_part ? G0(G_PROGRAM) : 0;
    if (!drawing.program) return;
    G2(G_ATTACH, drawing.program, corner_part);
    G2(G_ATTACH, drawing.program, colour_part);
    G3(G_NAME, drawing.program, 0, "corner");
    G1(G_LINK, drawing.program);
    G3(G_PROGRAM_SAYS, drawing.program, GL_LINK_STATUS, &ok);
    if (!ok) {
        log_line("picture: the graphics library could not put this program's two parts together");
        return;
    }
    G2(G_PICTURES, 2, drawing.pictures);
    if (!drawing.pictures[0] || !drawing.pictures[1] || G0(G_ERROR)) {
        log_line("picture: the graphics library gave no pictures to draw from");
        return;
    }
    drawing.state = 1;
    log_line("picture: the drawing is set up inside Qt's own");
}

void picture_place(i32 x, i32 y)
{
    drawing.x = x;
    drawing.y = y;
}

/* The picture is drawn only while the face says so: its large view is up and the phone draws for the program. Without this the
 * last picture that came would be drawn over the program's own picture in every state, for as long as the face lives. */
static volatile int wanted;

void picture_want(int yes)
{
    wanted = yes;
}

/* At the moment Qt has drawn the frame: that picture, of that size and with that number, is drawn. 1 when it was. */
static int draw_do(const u8 *picture, u32 width, u32 height, u32 number)
{
    i32 where[4] = {0, 0, 0, 0}, program = 0, buffer = 0, unit = 0, held[2] = {0, 0}, rows = 4, corners_on = 0;
    static const u32 tests[5] = {GL_BLEND, GL_DEPTH_TEST, GL_SCISSOR_TEST, GL_CULL_FACE, GL_STENCIL_TEST};
    u32 on[5], i, error;
    if (!drawing.state) set_up();
    if (drawing.state != 1) return 0;
    for (i = 0; i < 4 && G0(G_ERROR); i++) { /* what someone else left said is not this drawing's */
    }

    /* 1. What is about to be touched, noted. */
    G2(G_NUMBERS, GL_VIEWPORT, where);
    G2(G_NUMBERS, GL_CURRENT_PROGRAM, &program);
    G2(G_NUMBERS, GL_ARRAY_BUFFER_BINDING, &buffer);
    G2(G_NUMBERS, GL_ACTIVE_TEXTURE, &unit);
    G1(G_UNIT, GL_TEXTURE0);
    G2(G_NUMBERS, GL_TEXTURE_BINDING_2D, &held[0]);
    G1(G_UNIT, GL_TEXTURE0 + 1);
    G2(G_NUMBERS, GL_TEXTURE_BINDING_2D, &held[1]);
    G2(G_NUMBERS, GL_UNPACK_ALIGNMENT, &rows);
    G3(G_CORNERS_SAY, 0, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &corners_on);
    for (i = 0; i < 5; i++) {
        on[i] = G1(G_IS_ON, tests[i]) & 0xFF;
        if (on[i]) G1(G_OFF, tests[i]);
    }

    /* 2. The newest picture into the library's two, when it is a new one. */
    G1(G_USE, drawing.program);
    G2(G_ROWS, GL_UNPACK_ALIGNMENT, 1);
    for (i = 0; i < 2; i++) {
        u32 w = i ? width / 2 : width, h = i ? height / 2 : height, kind = i ? GL_LUMINANCE_ALPHA : GL_LUMINANCE;
        const u8 *from = i ? picture + width * height : picture;
        G1(G_UNIT, GL_TEXTURE0 + i);
        G2(G_PICTURE, GL_TEXTURE_2D, drawing.pictures[i]);
        if (width != drawing.width || height != drawing.height) {
            G3(G_HOW, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            G3(G_HOW, GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            G3(G_HOW, GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            G3(G_HOW, GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            ((Call9)g[G_WHOLE])(GL_TEXTURE_2D, 0, kind, w, h, 0, kind, GL_UNSIGNED_BYTE, (uptr)from);
        } else if (number != drawing.number) {
            ((Call9)g[G_PART])(GL_TEXTURE_2D, 0, 0, 0, w, h, kind, GL_UNSIGNED_BYTE, (uptr)from);
        }
    }
    drawing.width = width;
    drawing.height = height;
    drawing.number = number;
    G2(G_SET, G2(G_PLACE, drawing.program, "brightness"), 0);
    G2(G_SET, G2(G_PLACE, drawing.program, "colours"), 1);

    /* 3. One rectangle where the picture belongs. The library counts rows from the bottom of the surface. */
    G4(G_WHERE, where[0] + drawing.x, where[1] + where[3] - drawing.y - (i32)height, width, height);
    G2(G_BUFFER, GL_ARRAY_BUFFER, 0);
    G1(G_CORNERS_ON, 0);
    ((Call6)g[G_CORNERS])(0, 2, GL_BYTE, 0, 0, (uptr)corners);
    G3(G_DRAW, GL_TRIANGLE_STRIP, 0, 4);

    /* 4. Everything back as it was found. */
    if (!corners_on) G1(G_CORNERS_OFF, 0);
    for (i = 0; i < 5; i++)
        if (on[i]) G1(G_ON, tests[i]);
    G2(G_ROWS, GL_UNPACK_ALIGNMENT, rows);
    G1(G_UNIT, GL_TEXTURE0 + 1);
    G2(G_PICTURE, GL_TEXTURE_2D, held[1]);
    G1(G_UNIT, GL_TEXTURE0);
    G2(G_PICTURE, GL_TEXTURE_2D, held[0]);
    G1(G_UNIT, unit);
    G2(G_BUFFER, GL_ARRAY_BUFFER, buffer);
    G1(G_USE, program);
    G4(G_WHERE, where[0], where[1], where[2], where[3]);
    /* What the graphics library says of this drawing is what the drawing answers: a rectangle the library refused is not a picture
     * that shows, and the picture file is not to be told that it does. Three in a row, and the drawing is given up by this start. */
    error = G0(G_ERROR);
    if (error) {
        /* What was put into the library's two pictures may not be there: the next drawing puts a whole picture in anew. */
        drawing.width = drawing.height = 0;
        if (!drawing.refused_said) {
            drawing.refused_said = 1;
            log_line("picture: the graphics library says %x of a drawing of %u by %u at %d,%d of a surface of %d by %d: it is not counted as drawn",
                     error, width, height, drawing.x, drawing.y, where[2], where[3]);
        }
        if (++drawing.refused >= 3) {
            drawing.state = -1;
            log_line("picture: the graphics library has said an error (%x the last) of three drawings in a row: nothing more is drawn by this start", error);
        }
        return 0;
    }
    if (!drawing.said) {
        drawing.said = 1;
        log_line("picture: the first picture is drawn, %u by %u at %d,%d of a surface of %d by %d; the graphics library says %x", width, height,
                 drawing.x, drawing.y, where[2], where[3], error);
    }
    drawing.refused = 0;
    drawing.drawn++;
    return 1;
}

/* At the moment Qt has drawn the frame. 1 when a picture was drawn. */
int picture_draw(void)
{
    u32 width = 0, height = 0, number = 0, began, took;
    const u8 *picture;
    int drew, new_one;
    if (!wanted) return 0;
    decode_forget_for(phone_face_ours_count()); /* asked at every frame: an old picture is never drawn as the phone's (decode.c) */
    picture = decode_newest(&width, &height, &number);
    if (!picture || !width || !height) return 0;
    new_one = number != drawing.number || width != drawing.width || height != drawing.height;
    began = os_ticks();
    part_enter(PART_DRAW); /* from here the graphics library is called (os.c, the marks) */
    drew = draw_do(picture, width, height, number);
    part_leave(PART_DRAW);
    if (drew && new_one) { /* for the log's account: what a drawing with a new picture costs the thread that draws */
        took = os_ticks() - began;
        drawing.news++;
        drawing.news_ms += took;
        if (took > drawing.news_ms_most) drawing.news_ms_most = took;
    }
    return drew;
}

u32 picture_drawn(void)
{
    return drawing.drawn;
}

/* ---- the way from the ring to the newest picture ----
 *
 * In the program that draws. The ring is read along on a thread of its own (ring.c), which hands each picture on to the function
 * below; that function opens the decoder for the size a parameter set says, begins at a picture that needs nothing before it, and
 * gives every picture after it to the decoder. A second thread hands the decoder's buffers back to it and copies the newest
 * picture out (decode.c says why only the newest). The drawing takes the newest. Nothing here writes anywhere but into this
 * program's own memory.
 *
 * How urgent the three are (the smaller number is the more urgent; a thread of the car's own programs has 251): the ring's
 * reader 249, the copying thread 250, the drawing as Qt has it. The reader is the one that must never fall behind, since what
 * it does not read in time is written over; the copying thread goes before ordinary work, since the decoder waits for the
 * buffers it hands back, and after the reader. */
#define URGENCY_OF_THE_COPYING 250

#define SETS_MOST 4096u

static struct {
    int open;            /* the decoder runs, for `size` */
    H264Size size;
    int wants_a_key;     /* nothing is given to the decoder before a picture that needs nothing before it */
    u8 *joined;          /* parameter sets that came alone, and the picture after them, as one */
    u32 sets_length;
    u32 refused_in_a_row;
    volatile int copying, stop;
    u32 given;
    u32 wanting_since;   /* since when pictures have gone by that build on one the decoder does not have; nought: not so */
    u32 asked, asked_at; /* how often the keeper was asked to have the stream begun anew, and when last */
    u32 given_then;      /* how many pictures the decoder had taken at the last asking */
    u32 not_opened;      /* how often the decoder could not be opened */
    u32 unwanted_since;  /* since when the phone has not drawn for the program, as the reader's thread saw it (nought while it does) */
} way;

/* The face asks the keeper to have the stream begun anew: the screen given back and asked for again, after which the phone
 * begins with its parameter sets and a picture that needs nothing before it. A running stream need send neither again, so a
 * decoder that was let go, a picture that was lost or one the decoder did not take cannot be made good from the stream itself.
 * Not more often than every three seconds. When six askings in a row have not brought a stream that holds, it is asked for
 * every half minute at most, and never given up for good: a picture that is gone until the program is started again is worse
 * than one that comes back late (test T-0018). An asking more than a minute after the last finds a stream that held that
 * long, and the count begins anew; so it does when the phone has not drawn for the program for a while (below). */
static void ask_anew(const char *why)
{
    u32 now = os_ticks();
    /* How long since the last asking, as a number with a sign: this is called on the ring's reader's thread and, for the face's
     * own look, on Qt's, and the one may have asked between the other's reading of the clock and this line. An asking that is
     * "later than now" is then one that was just made, and no second one follows it. */
    i32 ago = way.asked_at ? (i32)(now - way.asked_at) : 0x7FFFFFFF;
    if (way.asked && ago >= 60000) way.asked = 0;
    if (ago < (way.asked >= 6 ? 30000 : 3000)) return;
    way.asked_at = now ? now : 1;
    if (way.asked < 1000) way.asked++;
    way.given_then = way.given;
    log_line("picture: the keeper is asked to have the stream begun anew: %s", why);
    if (way.asked == 6)
        log_line("picture: the stream has been asked begun anew six times and does not hold: from here on it is asked for every half minute at "
                 "most");
    phone_face_wants_anew();
}

/* Where the pictures go, said in the log while the phone draws for the program: every five seconds in the first minute after
 * the phone was asked for its screen, and every minute after that; and when the phone has been asked anew, for the time up to
 * then (a stream that is lost every few seconds, as in test T-0018, is the one the log has to tell of). What came in the ring,
 * what the decoder was given and handed back, what was copied out and what was passed over, what was drawn; how long a copy
 * takes; how far the reader lay behind the writer, and how long it had to wait for the decoder. Each number is of the time
 * since the line before. Said once more, for the time that is left, at the moment the phone is seen to draw for the program no
 * more (`at_an_end`). On the reader's thread, as everything else here. */
static u32 since(u32 now, u32 then)
{
    return now >= then ? now - then : now; /* a count that began anew meanwhile (a decoder opened again, a phone connected again) */
}

static void account(int at_an_end)
{
    static u32 of, began, said_at;
    static u32 pictures_then, bytes_then, given_then, decoded_then, copied_then, passed_then, drawn_then, copy_ms_then, lost_then;
    static u32 news_then, news_ms_then;
    u32 now = os_ticks(), beginning = phone_face_ours_count();
    u32 pictures = 0, lost = 0, bytes = 0, behind = 0, given = 0, decoded = 0, errors = 0, refused = 0, sum = 0;
    u32 copied = 0, passed = 0, copy_ms = 0, copy_most = 0, wait_most = 0, copies, seconds, news = drawing.news, news_ms = drawing.news_ms;
    if (at_an_end ? !said_at : said_at && beginning == of && now - said_at < (now - began < 60000 ? 5000u : 60000u)) return;
    ring_counts(&pictures, NULL, &lost, NULL, NULL, NULL, NULL);
    ring_reader_counts(&bytes, &behind);
    decode_counts(&given, &decoded, &errors, &refused, &sum);
    decode_times(&copied, &passed, &copy_ms, &copy_most, &wait_most);
    if (said_at && now - said_at >= 1000) {
        copies = since(copied, copied_then);
        seconds = (now - said_at + 500) / 1000;
        log_line("picture: in %u s: %u pictures came (%u kB), %u given to the decoder, %u handed back, %u copied out (%u ms each; %u the longest "
                 "so far), %u passed over, %u drawn; the reader lay %u kB behind at most and was gone round %u times; the longest wait for the "
                 "decoder so far %u ms; %u errors, %u refused%s",
                 seconds, since(pictures, pictures_then), since(bytes, bytes_then) / 1024, since(given, given_then), since(decoded, decoded_then),
                 copies, copies ? since(copy_ms, copy_ms_then) / copies : 0, copy_most, since(passed, passed_then), drawing.drawn - drawn_then,
                 behind / 1024, since(lost, lost_then), wait_most, errors, refused,
                 at_an_end ? "; the phone draws for the program no more" : beginning == of ? "" : "; the phone has been asked anew since");
        log_line("picture:    of the drawings %u put a new picture into the graphics library's two (%u ms each; %u the longest so far)",
                 news - news_then, news - news_then ? (news_ms - news_ms_then) / (news - news_then) : 0, drawing.news_ms_most);
    }
    if (beginning != of || !said_at) {
        of = beginning; /* the phone was asked anew: the count of time begins here */
        began = now;
    }
    said_at = now ? now : 1;
    pictures_then = pictures;
    bytes_then = bytes;
    given_then = given;
    decoded_then = decoded;
    copied_then = copied;
    passed_then = passed;
    drawn_then = drawing.drawn;
    copy_ms_then = copy_ms;
    lost_then = lost;
    news_then = news;
    news_ms_then = news_ms;
}

/* The face's own look asks (face.c): pictures come in the ring and the decoder hands none back. */
void pictures_ask_anew(const char *why)
{
    ask_anew(why);
}

static void picture_in(u8 *picture, u32 length, const H264Seen *seen, u32 time_low, u32 time_high)
{
    H264Size size;
    /* Only while the phone draws for the program is anything given to the unit's decoder: at every other time what is in the ring
     * is the car's own business (a phone that was told the car's own size draws for the car's player, which has a decoder of its
     * own to open), and after two seconds of that, by the clock, the decoder is let go. Asked of the keeper's own word as it
     * stands at this moment (phone.c), not of the face's last look: the keeper says so before it asks the phone, and the
     * stream's first picture is the only one with its parameter sets. This function is called for every picture, when the
     * reader began anew, and, with no picture at all, a few times a second while nothing comes. */
    if (!phone_face_draws_for_us()) {
        u32 now = os_ticks();
        if (!way.unwanted_since) {
            account(1); /* what the log has not said yet of the time the phone drew for the program */
            way.unwanted_since = now ? now : 1;
        }
        if (way.open && now - way.unwanted_since >= 2000) {
            log_line("picture: the phone has not drawn for the program for two seconds: the decoder is let go until it does");
            decode_close();
            way.open = 0;
        }
        /* After five seconds of that the count of askings begins anew: the large view was left, or the car has the screen. (A
         * giving back for a new stream took 1.6 s in test T-0018, and may take two or three when a take has to be tried again:
         * that is no such pause.) */
        if (now - way.unwanted_since >= 5000) way.asked = 0;
        way.wants_a_key = 1;
        way.wanting_since = 0;
        way.sets_length = 0;
        return;
    }
    way.unwanted_since = 0;
    /* What was decoded before the keeper last asked the phone to draw for the program is an old picture. */
    decode_forget_for(phone_face_ours_count());
    account(0);
    if (!picture) return; /* the reader's word that nothing has come for a while: nothing to do while the phone draws for the program */
    if (!length || !seen) { /* the reader began anew: what comes next follows on nothing the decoder has */
        if (!way.wants_a_key)
            log_line("picture: the ring's reader had to begin anew (its writer went round it, or what stood at its place was no record): the "
                     "pictures that come build on some that were not read (%u given to the decoder so far)", way.given);
        way.wants_a_key = 1;
        way.wanting_since = os_ticks() | 1u;
        way.sets_length = 0;
        return;
    }
    if (seen->set_length && h264_size(picture + seen->set_at, seen->set_length, &size) &&
        (!way.open || size.width != way.size.width || size.height != way.size.height || size.coded_width != way.size.coded_width ||
         size.coded_height != way.size.coded_height)) {
        way.size = size;
        way.open = decode_open(&size);
        /* The first picture comes first (second_face.c, rule 2): where the unit has no decoder for it while the second
         * picture holds one, the second lets its own go, for the rest of this face, and this one is asked for again. */
        if (!way.open && second_face_yield()) way.open = decode_open(&size);
        way.wants_a_key = 1;
        way.wanting_since = 0;
        way.refused_in_a_row = 0;
        /* A decoder that cannot be had is not made good by a new stream; a new stream is what has the opening tried again. Twice
         * in a row: an opening that went well in between begins the count anew (until version 0.8.2 it was twice in the life
         * of the face, which a drive of hours could use up with nothing wrong at the end). */
        if (way.open) way.not_opened = 0;
        else if (way.not_opened++ < 2) ask_anew("the decoder could not be opened for the stream");
    }
    if (!way.open) return;
    if (seen->picture_at >= length) { /* parameter sets alone: kept, one after another, and put in front of the picture that follows */
        if (way.sets_length + length > SETS_MOST) way.sets_length = 0; /* the newest are the ones that count */
        if (way.joined && length <= SETS_MOST) {
            memcpy(way.joined + way.sets_length, picture, length);
            way.sets_length += length;
        }
        return;
    }
    if (way.wants_a_key && !(seen->kinds >> H264_KEY & 1)) {
        /* Pictures go by that build on one the decoder does not have. When that has gone on for a second, none that stands alone
         * is to be expected by itself. */
        if (!way.wanting_since) way.wanting_since = os_ticks() | 1u;
        else if (os_ticks() - way.wanting_since >= 1000) {
            ask_anew("pictures come that build on one the decoder does not have");
            way.wanting_since = os_ticks() | 1u;
        }
        return;
    }
    way.wants_a_key = 0;
    way.wanting_since = 0;
    if (way.sets_length && way.joined) {
        memcpy(way.joined + way.sets_length, picture, length);
        picture = way.joined;
        length += way.sets_length;
        way.sets_length = 0;
    }
    if (decode_give(picture, length, time_low, time_high)) {
        way.given++;
        way.refused_in_a_row = 0;
        if (way.asked && way.given - way.given_then >= 300) way.asked = 0; /* some seven seconds of pictures taken since, at the phone's pace: it holds, and the askings are counted anew */
        return;
    }
    /* The decoder did not take it, or took a part of it: every picture after it builds on one the decoder does not have whole. */
    way.wants_a_key = 1;
    way.wanting_since = 0;
    if (++way.refused_in_a_row > 3) {
        log_line("picture: the decoder has refused four pictures in a row: it is let go, and opened anew when the stream begins anew");
        decode_close();
        way.open = 0;
        way.refused_in_a_row = 0;
    }
    ask_anew("the decoder did not take a picture");
}

static u32 copier_run(void *unused)
{
    (void)unused;
    /* Before ordinary work and after the ring's reader (above). A unit that does not make it so is used as it is. */
    if (os.CeSetThreadPriority) os.CeSetThreadPriority(OWN_THREAD, URGENCY_OF_THE_COPYING);
    while (!way.stop)
        if (!decode_copy_out()) os_sleep(1);
    way.copying = 0;
    return 0;
}

/* 1: the decoder ended this program the last time it was asked, and is left out by this face (os.c, the marks). */
int pictures_left_out(void)
{
    static int asked, marked;
    if (!asked) {
        asked = 1;
        marked = part_marked("decode");
        if (marked)
            log_line("picture: the unit's decoder ended this program the last time it was asked (its mark stands): it is left out until a plan begins "
                     "the keeper anew");
    }
    return marked;
}

int pictures_start(void)
{
    static ThreadStart start = {copier_run, NULL};
    if (way.copying) return 1;
    if (pictures_left_out()) return 0;
    if (!decode_there()) return 0;
    if (!way.joined) way.joined = mem_get(RING_DATA + SETS_MOST);
    /* The ring was found in the phone program's memory by the keeper before this is asked for (phone.c, rule 4): here it is
     * opened by its name, for reading only. */
    if (!ring_open(0)) return 0;
    way.wants_a_key = 1;
    way.stop = 0;
    ring_hand_to(picture_in);
    if (!ring_read_start()) return 0;
    way.copying = 1;
    if (!os_thread(&start)) way.copying = 0;
    if (way.copying) log_line("picture: the ring is read, and what it carries is given to the unit's decoder");
    return way.copying;
}

void pictures_stop(void)
{
    u32 waited;
    picture_want(0);
    ring_hand_to(NULL);
    ring_read_stop();
    way.stop = 1;
    for (waited = 0; way.copying && waited < 2000; waited += 10) os_sleep(10);
    /* The reader may still be at a picture (a decoder that answers slowly holds it for seconds): it is waited for a while longer,
     * and if it has not ended, the decoder is left as it is. Two threads at the decoder's end is worse than a decoder not let go
     * by a program that is ending. */
    for (waited = 0; ring_is_reading() && waited < 6000; waited += 10) os_sleep(10);
    if (ring_is_reading() || way.copying) {
        log_line("picture: the reading has not ended: the decoder is not let go by this program");
        return;
    }
    decode_end();
    way.open = 0;
    ring_close();
}

void pictures_counts(u32 *given, u32 *decoded, u32 *drawn, u32 *width, u32 *height)
{
    u32 errors, refused, sum;
    decode_counts(given, decoded, &errors, &refused, &sum);
    *drawn = drawing.drawn;
    *width = way.size.width;
    *height = way.size.height;
}
#endif
