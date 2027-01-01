/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The program's face: its picture on the car's screen, through the car's own Qt.
 *
 * The program draws nothing itself and makes no window (decision D-051 stands for that: the one
 * time it started graphics of its own, the unit went down). What it does here is what each of the
 * car's own downloaded apps does, read from the unit's files on 2026-12-27 and written out in
 * docs/vehicle/app-platform.md:
 *
 *   1. It creates Qt's application object. The car's Qt then reads the five words the car started
 *      this program with, from the program's own start line, hands them to the car's interface
 *      library, and tells the car that the app has started. So this must be the program the car
 *      started, with the start line the car gave it; a copy started by this program is not.
 *   2. It gives the car's interface library one object with fifteen functions. Through two of
 *      them the car says that the app's tile will change its state and that it has; the program
 *      answers each with the number the car's own apps answer.
 *   3. It creates a view, gives it the address of a file of QML (app/qml/main.qml, our own, which
 *      the package puts beside the program), shows it, and runs Qt's event loop. The picture is
 *      the QML's; Qt and the unit draw it.
 *   4. What the picture shows is where the work stands. The work is done by another copy of this
 *      program and tells of itself in a small file (status.c). The QML asks twice a second, by
 *      writing one word to Qt's log, which Qt hands to a function of ours; that function reads the
 *      file and hands the QML one line of text to show.
 *   5. It gives the car two lines of text for the tile, which the car shows by itself whenever the
 *      tile is not large.
 *   6. If the stick asks for it, and once the picture has been up whole for a while, the picture
 *      offers a button for the large view: the car's page group view, in which the car's own music
 *      app fills nearly the whole screen. A touch on it asks the car for that view with the one
 *      call the car's own apps make; a button there, or the car itself, ends it again.
 *   7. If the stick asks for that too, a part of the large view is left undrawn once the view has
 *      been up for a while: the picture draws around a rectangle, and the view's own colour, black
 *      until then, is made the one Qt calls transparent. What is then seen there is what the car
 *      puts under an app's picture: the thing to learn for a view that is to show something of the
 *      car's under it (test T-0016). The view is made as before and shown as before; the colour is
 *      set only once the large view has held, and set back when the view is left.
 *
 * Every function is looked up by name when it is needed, as everywhere in this program: if a
 * library or a name is not there, nothing is called at all. Every step before the event loop is
 * written to the log before it is taken. A fault anywhere in this, in our code or in the car's
 * libraries, ends this program and nothing else (os.c); the work is in another program and goes on.
 *
 * None of it has run on a unit. It can be tried nowhere else. */
#include "jobs.h"
#include "car.h"
#include "phone.h"
#include "second.h"
#include "texts.h" /* made by the build from app/lang: the tile's two lines in every language the program carries */

/* ---- what is asked of the car's libraries ---- */

enum { L_CORE, L_GUI, L_QML, L_QUICK, L_CAR, L_COUNT };
static const wch *const library_name[L_COUNT] = {
    L"Qt5Core.dll", L"Qt5Gui.dll", L"Qt5Qml.dll", L"Qt5Quick.dll", L"QtVictoriaIF.dll",
};

enum {
    F_TEXT, F_TEXT_END, F_URL, F_URL_END, F_VALUE, F_VALUE_END, F_MESSAGES, F_QUIT,
    F_APP, F_APP_END, F_RUN, F_SHOW, F_COLOR,
    F_CONTEXT_SET,
    F_VIEW, F_VIEW_END, F_SOURCE, F_CONTEXT, F_VIEW_COLOR, F_VIEW_STATUS,
    F_CAR, F_CAR_ADD, F_CAR_REMOVE, F_CAR_LAYOUT, F_CAR_WILL_DONE, F_CAR_DID_DONE, F_CAR_TEXTS,
    F_COUNT
};
static const struct {
    u8 library;
    const char *name;
} wanted[F_COUNT] = {
    [F_TEXT] = {L_CORE, "??0QString@@QAA@PBD@Z"},                                       /* a text from plain UTF-8 */
    [F_TEXT_END] = {L_CORE, "??1QString@@QAA@XZ"},
    [F_URL] = {L_CORE, "??0QUrl@@QAA@ABVQString@@W4ParsingMode@0@@Z"},                  /* an address from a text */
    [F_URL_END] = {L_CORE, "??1QUrl@@QAA@XZ"},
    [F_VALUE] = {L_CORE, "??0QVariant@@QAA@ABVQString@@@Z"},                            /* a value that holds a text */
    [F_VALUE_END] = {L_CORE, "??1QVariant@@QAA@XZ"},
    [F_MESSAGES] = {L_CORE, "?qInstallMessageHandler@@YAP6AXW4QtMsgType@@ABVQMessageLogContext@@ABVQString@@@ZP6AX012@Z@Z"},
    [F_QUIT] = {L_CORE, "?quit@QCoreApplication@@SAXXZ"},
    [F_APP] = {L_GUI, "??0QGuiApplication@@QAA@AAHPAPADH@Z"},
    [F_APP_END] = {L_GUI, "??1QGuiApplication@@UAA@XZ"},
    [F_RUN] = {L_GUI, "?exec@QGuiApplication@@SAHXZ"},
    [F_SHOW] = {L_GUI, "?show@QWindow@@QAAXXZ"},
    [F_COLOR] = {L_GUI, "??0QColor@@QAA@W4GlobalColor@Qt@@@Z"},
    [F_CONTEXT_SET] = {L_QML, "?setContextProperty@QQmlContext@@QAAXABVQString@@ABVQVariant@@@Z"},
    [F_VIEW] = {L_QUICK, "??0QQuickView@@QAA@PAVQWindow@@@Z"},
    [F_VIEW_END] = {L_QUICK, "??1QQuickView@@UAA@XZ"},
    [F_SOURCE] = {L_QUICK, "?setSource@QQuickView@@QAAXABVQUrl@@@Z"},
    [F_CONTEXT] = {L_QUICK, "?rootContext@QQuickView@@QBAPAVQQmlContext@@XZ"},
    [F_VIEW_COLOR] = {L_QUICK, "?setColor@QQuickWindow@@QAAXABVQColor@@@Z"},
    [F_VIEW_STATUS] = {L_QUICK, "?status@QQuickView@@QBA?AW4Status@1@XZ"},
    [F_CAR] = {L_CAR, "?GetInstance@QVICIFBuiltInSystemUI@@SAPAV1@XZ"},
    [F_CAR_ADD] = {L_CAR, "?AddEventCallback@QVICIFBuiltInSystemUI@@QAA_NPBVAbstractQVICIFBuiltInSystemUICallBack@@@Z"},
    [F_CAR_REMOVE] = {L_CAR, "?DeleteEventCallback@QVICIFBuiltInSystemUI@@QAA_NPBVAbstractQVICIFBuiltInSystemUICallBack@@@Z"},
    [F_CAR_LAYOUT] = {L_CAR, "?RequestGetWidgetAttribute@QVICIFBuiltInSystemUI@@QBA?AUQVICIF_SystemUI_LayoutInfo@@XZ"},
    [F_CAR_WILL_DONE] = {L_CAR, "?ReportWillSetWidgetStateCompleted@QVICIFBuiltInSystemUI@@QBA_NW4QVICIF_PAUSING_RESULT@1@@Z"},
    [F_CAR_DID_DONE] = {L_CAR, "?ReportDidSetWidgetStateCompleted@QVICIFBuiltInSystemUI@@QBA_NW4QVICIF_DRAWING_RESULT@1@@Z"},
    [F_CAR_TEXTS] = {L_CAR, "?RegisterAppDescriptions@QVICIFBuiltInSystemUI@@QBA_NAAUQVICIF_BuiltInSystemUI_App_Descriptions@@@Z"},
};
static void *found[F_COUNT];

/* Three more questions the car's interface library answers, asked once and only written down: the
 * area it has for an app in the large tile, in the page group view (the view the car's own music
 * app fills nearly the whole screen with) and on the full screen, for each of its kinds of app.
 * They are the same kind of question as the one about the tile's own area above, read from the
 * library on 2026-12-27: the object first, the place for four numbers second, the kind of app
 * third; any kind but 1, 2 and 3 is answered with four zeros. The face does not depend on them:
 * a library without one of them is asked nothing about that view. */
enum { AREA_KINDS = 3, AREA_CATEGORIES = 5 };
static const char *const area_wanted[AREA_KINDS] = {
    "?RequestGetMaximizedWidgetAttributes@QVICIFBuiltInSystemUI@@QBA?AUQVICIF_SystemUI_Widget_Info@@W4QVICIF_APP_CATEGORY@QtVictoriaIF_Common@@@Z",
    "?RequestGetPageGroupViewWidgetAttributes@QVICIFBuiltInSystemUI@@QBA?AUQVICIF_SystemUI_Widget_Info@@W4QVICIF_APP_CATEGORY@QtVictoriaIF_Common@@@Z",
    "?RequestGetFullScreenWidgetAttributes@QVICIFBuiltInSystemUI@@QBA?AUQVICIF_SystemUI_Widget_Info@@W4QVICIF_APP_CATEGORY@QtVictoriaIF_Common@@@Z",
};
static const char *const area_called[AREA_KINDS] = {"the large tile", "the page group view", "the full screen"};
static void *area_found[AREA_KINDS];

/* Two more, for the large view (docs/vehicle/app-platform.md, section 7b): the call with which an
 * app asks the car for the page group view or asks to leave it, and the call with which it answers
 * when the car asks it to leave. The face does not depend on them either: without both, the large
 * view is not offered. */
enum { PAGES_ASK, PAGES_LEFT, PAGES_COUNT };
static const char *const pages_wanted[PAGES_COUNT] = {
    "?RequestPageGroupView@QVICIFBuiltInSystemUI@@QBA_N_N@Z",
    "?RequestPageGroupViewDeactivation@QVICIFBuiltInSystemUI@@QBA_NXZ",
};
static void *pages_found[PAGES_COUNT];
/* Where the car's own apps draw in the page group view: their window for it has these numbers
 * written into it and does not ask the car. The design system has the second and the fourth as
 * car-view-y and car-view-h, and the first and third are the screen's edge and width; a test
 * holds these four to the tokens. */
#define PAGES_X 0
#define PAGES_Y 64
#define PAGES_W 768
#define PAGES_H 848

/* From version 0.8, for the phone's picture (picture.c): the one function of Qt's that ties a plain function to a signal of an
 * object, the one that lets its answer go, the signal "the frame is drawn" of the view's own class with that class's own
 * description, and the function that asks for a new frame. Read in the car's own Qt (the design of version 0.8, section 13). The
 * face does not depend on them: without all five, no picture of the phone's is drawn. */
enum { H_TIE, H_LET_GO, H_NEW_FRAME, H_DRAWN, H_CLASS, H_COUNT };
static const struct {
    u8 library;
    const char *name;
} hook_wanted[H_COUNT] = {
    [H_TIE] = {L_CORE, "?connectImpl@QObject@@CA?AVConnection@QMetaObject@@PBV1@PAPAX01PAVQSlotObjectBase@QtPrivate@@W4ConnectionType@Qt@@PBHPBU3@@Z"},
    [H_LET_GO] = {L_CORE, "??1Connection@QMetaObject@@QAA@XZ"},
    [H_NEW_FRAME] = {L_QUICK, "?update@QQuickWindow@@QAAXXZ"},
    [H_DRAWN] = {L_QUICK, "?afterRendering@QQuickWindow@@QAAXXZ"},
    [H_CLASS] = {L_QUICK, "?staticMetaObject@QQuickWindow@@2UQMetaObject@@B"},
};
static void *hook_found[H_COUNT];

/* How the functions are called. A function of an object gets the object first; one that gives a
 * record back gets the place for it second (docs/vehicle/app-platform.md, section 1). */
typedef void *(*Make1)(void *self, uptr a);
typedef void *(*Make2)(void *self, const void *a, uptr b);
typedef void *(*Make3)(void *self, void *a, void *b, uptr c);
typedef void (*Do0)(void *self);
typedef void (*Do1)(void *self, const void *a);
typedef void (*Do2)(void *self, const void *a, const void *b);
typedef void *(*Get0)(const void *self);
typedef void *(*Plain0)(void);
typedef i32 (*Run0)(void);
typedef void *(*Hand1)(void *function);
typedef i32 (*Count0)(const void *self);
typedef i32 (*Answer1)(const void *self, uptr a);
typedef void *(*Record0)(const void *self, void *out);
typedef void *(*Record1)(const void *self, void *out, uptr a);

/* ---- what the face holds ---- */

#define QT_BUILT_FOR 0x50100u  /* what the car's own smallest Qt program hands the application object */
#define QT_BLACK 2u            /* Qt's number for black, which the car's apps give their window */
#define QT_SEE_THROUGH 19u     /* Qt's number for the colour it calls transparent */
#define HOLE_AFTER_MS 20000u   /* how long the large view is up before a part of it is left undrawn */
#define VIEW_READY 1
#define DRAWN_WAIT_MS 700u     /* an answer that waits for the picture is given after this long whatever */
/* A face that has been up this long, with the QML answering, came up whole. Ten seconds until version 0.8.3; the large view is
 * offered only from then on, so every coming back to the program cost the driver that wait, and a first face often did not
 * live to it when the phone was connected soon after the touch. */
#define HEALTHY_MS 3000u
#define STALE_S 30u            /* work that has not written its record for so long is taken to be gone */
#define LARGE_HELD_MS 3000u    /* a large view that has been up this long, with the QML answering, held */
#define CAR_SLOT_LEAVE_PAGES 3 /* the car asks the app to leave the page group view */
#define MESSAGES_KEPT 120      /* so many of Qt's own messages go to the log, and no more */
#define AWAY_SAID_MS 30000u    /* while the stick is away the log says this often that the program is still here */
#define HOME_SAID_MS 300000u   /* and this often when the program runs with no stick in the car at all (version 0.10) */

static u64 app_room[8];   /* the application object: 8 bytes on the unit */
static u64 view_room[32]; /* the view: 20 bytes on the unit */
static void *app, *view, *context, *car;
static int app_words;
static char *app_word[8];
static char word_text[PATH_CAP * 3 + 6 * 96];

static struct { void *table; } listener; /* the object handed to the car: one address, of the table below */
static void *listener_table[RT_CAR_SLOTS];

static i32 tile_now, tile_coming;
static CarLayout area;
static int shown, did_owed, bridge_seen, healthy_told, quit_asked;
static u32 did_owed_at, began_at, stick_seen_at, said[RT_CAR_SLOTS], messages;
static char pushed[1400], tile_main[96], tile_sub[160];
static const FaceTold *told;
static int large_begun, large_held_told;
static u32 large_since, large_heard; /* when the large view began, and how often the QML has been heard from in it */
static int hole_made;                /* a part of the large view is left undrawn now */
static int hole_begun, hole_held_told;
static u32 hole_since;
#define HOLE_HELD_MS 3000u           /* a part left undrawn that has been so for this long, with the QML answering, held */
#define RECORD_KEPT_MS 3000u         /* a record of the work that cannot be read is taken to be the last one read, for this long */
u32 face_healthy_ms; /* for the tests: in place of HEALTHY_MS */
u32 face_away_said_ms; /* for the tests: in place of AWAY_SAID_MS */
u32 face_hole_ms; /* for the tests: in place of HOLE_AFTER_MS */

static void large_holds(const char *why);

#if RIDGE_CE
/* ---- the phone's picture in the large view (from version 0.8) ---- */

static u32 face_decoded, face_drawn; /* how many pictures this program has decoded and drawn, for its own picture's sentence */

/* What Qt is handed to call: Qt's own form for it is two words, a count of who holds it and the function. It lies in this
 * program's own memory and is never given back. */
static struct {
    i32 held;
    void *function;
} hook_slot;
static uptr hook_signal[2]; /* how the signal is named to Qt: the address of its own function, and nought */
static int hooked;          /* 1: Qt calls this program when it has drawn a frame; -1: that could not be arranged */
static int reading;         /* the ring is read here and what it carries decoded */
static int following;       /* the notice of a press that the keeper has found is given from here (touch.c) */
static int draw_asked, draw_left_out; /* the mark of the drawing (os.c): looked at once; the drawing ended a face before, and is left out */
static volatile int frame_has_picture; /* the newest frame Qt drew of the view has the phone's picture on it: what the picture file is told */
static int fresh_known, stale; /* pictures come in the ring and the decoder hands none back: what would be drawn is an old picture */
static u32 fresh_decoded, fresh_pictures;

/* Qt is asked for a new frame of the view. A call into the car's Qt that this program has never made in a car (os.c, the marks);
 * made on the thread of Qt's event loop only (the car's Qt keeps its list of windows and its timer for that thread alone). */
static void frame_asked(void)
{
    part_enter(PART_DRAW);
    ((Do0)hook_found[H_NEW_FRAME])(view);
    part_leave(PART_DRAW);
}
static CarLayout large_area; /* what the car named for the large view */

/* Called by Qt, on the thread of its event loop, when it has drawn a frame of the view and before it shows it. The first
 * argument says why: 1 the frame is drawn; 0 Qt lets go of what it was handed (which stays where it is); 2 a question nobody
 * asks. Of Qt's five arguments only that one is read: the stub this is reached through passes four on. */
u32 ridge_qt_drawn(u32 why, void *handed, void *receiver, void **arguments)
{
    (void)handed;
    (void)receiver;
    (void)arguments;
    if (why != 1 || !view) return 0;
    /* A picture was drawn: the next frame is asked for at once, so that the next picture is shown when it has come. (It is drawn
     * only while it is wanted: picture_want.) And the keeper is told that the face lives: while frames follow each other without
     * pause, the picture file's own tick may come late. */
    frame_has_picture = picture_draw();
    if (frame_has_picture) {
        phone_face_alive();
        frame_asked();
    }
    return 0;
}

static void hook_now(void)
{
    typedef void *(*Tie)(void *answer, const void *sender, void **signal, const void *receiver, void **slot, void *handed, uptr kind,
                         const i32 *kinds, const void *class_of_the_sender);
    u32 answer[2] = {0, 0};
    i32 i;
    int took;
    if (hooked || !view) return;
    hooked = -1;
    for (i = 0; i < H_COUNT; i++)
        if (!hook_found[i]) {
            log_line("face: the car's Qt has no %s: no picture of the phone's is drawn", hook_wanted[i].name);
            return;
        }
    hook_slot.held = 1;
    hook_slot.function = RT_ENTRY(ridge_qt_drawn);
    hook_signal[0] = (uptr)hook_found[H_DRAWN];
    hook_signal[1] = 0;
    log_line("face: asking Qt to call this program whenever it has drawn a frame of the view");
    part_enter(PART_DRAW); /* a call into the car's Qt that this program has never made in a car (os.c, the marks) */
    ((Tie)hook_found[H_TIE])(answer, view, (void **)hook_signal, view, NULL, &hook_slot, 1 /* called directly, on the thread that draws */, NULL,
                             hook_found[H_CLASS]);
    took = answer[0] != 0; /* looked at before the answer is let go: letting go may clear it */
    if (took) ((Do0)hook_found[H_LET_GO])(answer);
    part_leave(PART_DRAW);
    if (!took) {
        log_line("face: Qt did not take it: no picture of the phone's is drawn");
        return;
    }
    hooked = 1;
    log_line("face: Qt took it");
}

/* At every look: the keeper is told where this program stands, and what the keeper says decides what is done here. */
static void phone_picture_looked_after(void)
{
    PhoneStatus k;
    u32 given = 0, decoded = 0, drawn = 0, width = 0, height = 0;
    int large = shown && tile_now == TILE_PAGES, wanted = 0, ours = 0;
    second_face_start(); /* from version 0.9: the second picture's part, which waits by itself for a second keeper that allows it (second_face.c) */
    if (reading) pictures_counts(&given, &decoded, &drawn, &width, &height);
    face_decoded = decoded;
    face_drawn = drawn;
    phone_face_says(large, decoded, drawn);
    if (phone_face_hears(&k)) {
        /* From stage 4 the ring is read here and decoded; from stage 5 the picture is drawn in the large view; from stage 6 the
         * notice of a press that the keeper has found is given from here (touch.c says why from here). */
        if (k.stage >= 4 && k.ring && !reading) reading = pictures_start();
        if (k.stage >= 6 && !following) following = touch_follow_start();
        ours = k.phase == PHONE_OURS;
        /* Pictures that come in the ring while the decoder hands none back: what the decoder gave last is an old picture, and is
         * not drawn as the phone's. Sixty pictures are two seconds of a stream as the car carried it. The count of what has come
         * is the keeper's own, from its own reading of the ring. */
        if (!reading || !ours) fresh_known = 0;
        else if (!fresh_known || decoded != fresh_decoded || k.pictures < fresh_pictures) {
            fresh_known = 1;
            fresh_decoded = decoded;
            fresh_pictures = k.pictures;
            stale = 0;
        } else if (!stale && k.pictures - fresh_pictures >= 60) {
            stale = 1;
            log_line("face: sixty pictures have come in the ring and the decoder has handed back none of them: the phone's picture is not drawn until "
                     "it does (%u given, %u decoded)", given, decoded);
            pictures_ask_anew("pictures come in the ring and the decoder hands none back");
        }
        /* The picture is wanted only while the large view is up and the phone draws for the program: in every other state what
         * is drawn is the program's own picture, whole. */
        wanted = k.stage >= 5 && large && reading && ours && !stale;
    }
    /* What the second picture's part watches the first picture by (second_face.c, rule 2): the pictures that have come for it,
     * by the keeper's own count, and those its decoder has handed back. */
    second_face_first(reading && ours, ours ? k.pictures : 0, decoded);
    /* (What is given to the unit's decoder, and which picture is an old one, is not this look's to say: the ring's reader and
     * the drawing ask the keeper's own word at the moment itself: picture.c, decode.c.) */
    if (!ours) stale = 0;
    if (wanted && !draw_asked) {
        /* The drawing inside Qt's own drawing has its mark as the decoder and the touch library have theirs (os.c). */
        draw_asked = 1;
        draw_left_out = part_marked("draw");
        if (draw_left_out)
            log_line("face: the drawing of the phone's picture ended this program the last time (its mark stands): it is left out until a plan "
                     "begins the keeper anew");
    }
    if (draw_left_out) wanted = 0;
    picture_want(wanted);
    if (wanted) {
        hook_now();
        picture_place(large_area.x, large_area.y);
        if (hooked == 1) frame_asked(); /* so that frames come at all; the hook keeps them coming */
    } else if (frame_has_picture && hooked == 1 && view) {
        /* The phone's picture is still on the newest frame and is wanted no more: a frame is asked for, which Qt draws with the
         * program's own picture alone. Until that frame has been drawn the picture file is told that the phone's picture shows. */
        frame_asked();
    }
}

/* Which parts this face leaves out because they ended the face before it: 1 the decoder, 2 the drawing, 4 the touch library. */
static u32 parts_left_out(void)
{
    return (pictures_left_out() ? 1u : 0u) | (draw_left_out ? 2u : 0u) | (touch_left_out() ? 4u : 0u);
}
#endif

/* ---- small helpers ---- */

static int ready(void)
{
    i32 i;
    for (i = 0; i < F_COUNT; i++)
        if (!found[i]) return 0;
    return 1;
}

/* A text of Qt's as plain UTF-8. */
static void plain_text(const QtText *text, char *out, i32 cap)
{
    static wch wide[512];
    const wch *letters;
    i32 n, i;
    out[0] = 0;
    if (!text || !text->d || text->d->size <= 0) return;
    n = text->d->size < countof(wide) - 1 ? text->d->size : countof(wide) - 1;
    letters = (const wch *)((const char *)text->d + text->d->offset);
    for (i = 0; i < n; i++) wide[i] = letters[i];
    wide[n] = 0;
    utf8_from_wide(out, cap, wide);
}

static int starts(const char *text, const char *with)
{
    while (*with && *text == *with) {
        text++;
        with++;
    }
    return !*with;
}

/* Where the QML's word stands in a message of Qt's: what follows "RIDGE:", or NULL when the
 * message is not one of the QML's to this program. The car's Qt puts a marking of its own in
 * front of every message it hands on ("[Qt]", test T-0011: the program looked for the word at
 * the very start, found none of its picture's words, and the picture stood still). So a short
 * marking in front is let through, whatever it is; a "RIDGE:" further into a message is part of
 * something else. */
#define MARKING_AT_MOST 16
static const char *word_in(const char *line)
{
    i32 i;
    for (i = 0; i <= MARKING_AT_MOST && line[i]; i++)
        if (line[i] == 'R' && starts(line + i, "RIDGE:")) return line + i + 6;
    return NULL;
}

/* ---- at home (from version 0.10): the page of a program that runs with no stick in the car ----
 *
 * The face of such a start is told so (FaceTold.home), and shows another picture: three pages in the car's large tile, of
 * which the first says one sentence about where things stand (the design of version 0.10, section 5). Which sentence is
 * settled here, so that the tile's two lines and the page never say two things:
 *
 *   SAYS_PAUSED       the program rests after two starts in a row that went wrong (home.c); its button starts it again
 *   SAYS_OFF          both switches are off
 *   SAYS_STICK        a stick with a folder RIDGE is in the car: it rules from the next start
 *   SAYS_UNKNOWN_CAR  the car's phone program is another build than the one this program knows; nothing is changed. With
 *                     `home.down` it is said in another way: something in the car was not as this program knows it after it
 *                     had begun, or the display driver would not have its plane led; it does no more in this drive
 *   SAYS_CABLE        the phone was connected before the program was up and was told the car's own size; or, with full height
 *                     off, it is there and was not told of the second screen
 *   SAYS_CONNECTED    a phone is connected
 *   SAYS_MAP_NEXT     no phone; the second keeper's first step has not held yet, so the map comes from the connection after next
 *   SAYS_CONNECT      no phone
 *
 * With full height off the keeper of the phone picture is not at work, and what is said comes from the second keeper's own
 * words: whether a phone link is there at all, whether the phone has come to the second stream, whether the car is one this
 * program knows (the second reader of 2026-12-31, finding D2: until then a phone was known only by its second stream, and a
 * phone that was only counted, or that came before the program, stood under "Koble til telefonen").
 *
 * The large view by itself. In the versions before, the driver asked for the large view with a button. A program that is to
 * give full height at every drive asks for it itself, with the same call and from the same state of the tile, and no more
 * often than this: once for each phone that connects, and once for each time the tile becomes large from a smaller state
 * (the driver opened it). Never after the car has asked the app to leave the large view: the driver went somewhere else,
 * and a program that asked again at once would keep the driver from the car's own screens. The page's button asks then.
 * And only at a tick of the picture's own, with every word of the car's about the tile answered and none coming: the button
 * of the versions before could never be pressed from inside the car's own call, and the program does not ask from there
 * either (the second reader of 2026-12-31, finding B3). */
enum { SAYS_CONNECT, SAYS_MAP_NEXT, SAYS_CABLE, SAYS_OFF, SAYS_PAUSED, SAYS_UNKNOWN_CAR, SAYS_CONNECTED, SAYS_STICK };
static struct {
    Settings set;
    u32 set_at;       /* when the settings were last read; nought: read them at the next look */
    int state;        /* HOME_GO, or HOME_PAUSED when the program rests */
    int says;
    int armed;        /* the program itself may ask for the large view */
    u32 session;      /* the phone program's word about the session at the last look */
    i32 tile;         /* the tile's state at the last look */
    u32 work;         /* what the working copy says of itself (Status.home), while its record is fresh */
    u32 keeper_at;    /* when the keeper of the phone picture was last heard from; nought: never */
    u32 second_count, second_at;
    int second_there; /* a second keeper is alive, and `second` is where it stands */
    u32 stream;       /* its second stream: 0 not up; 1 a port was told; 2 the phone has connected to it */
    int counted;      /* its first step has held: the next phone is told of the second screen */
    int second_down;  /* it stood down, or the display driver's plane is left alone by its start */
    int second_unknown; /* the car's phone program or its library is not the build this program knows: nothing was written */
    int second_phone; /* a phone link is there, by the second keeper's own look */
    u32 untold_at;    /* since when a phone has been there with no second stream told; nought: not so */
    int down;         /* SAYS_UNKNOWN_CAR is said in its second way */
    int set_read;     /* the settings were read once: a look at which they cannot be read keeps what was read */
    int leave;        /* the phone has gone while the large view is up: the view is to be left at the next calm tick */
    u32 turns;        /* how many turns of a switch the page has sent and this program has dealt with */
    int lang;         /* the language the page and the tile speak: its place in the list the build made (texts.h) */
    int lang_known;   /* the record of the language was asked once */
} home;
static int at_a_tick; /* refresh was called for a tick of the picture's own, and not from inside a call of the car's */
static int in_a_car_word; /* how deep this program stands inside words of the car's (car_says): nought when the car is saying nothing */
static u32 tile_coming_at; /* when the car last said that the tile will change */
static u32 large_asked_at; /* when the car was last asked for the large view, or asked to take it back */
#define TILE_COMING_MS 3000u /* a "will change" this old with no "has changed" after it is waited for no longer */

/* Would the car be asked now, if this program asked for the large view or asked to leave it? Not within a moment of the last
 * asking (large_view_asked says why). */
static int large_view_can_ask(void)
{
    return !large_asked_at || os_ticks() - large_asked_at >= 1500;
}

static int large_offered(void);
static void large_view_asked(int show);

static void home_looked_after(const Status *s, int have, u32 age)
{
    u32 now = os_ticks(), session = 1, told_height = 0, stage = 0;
    int have_keeper = 0, build = 0, down = 0;
    if (told->home_look) told->home_look();
    home.state = told->home_state ? told->home_state() : HOME_GO;
    if (!home.set_at || now - home.set_at >= 1000) {
        Settings read;
        if (settings_read(&read) || !home.set_read) { /* (one look at which no file can be read is not "both on": finding C2) */
            home.set = read;
            home.set_read = 1;
        }
        home.set_at = now ? now : 1;
    }
    home.work = have && s->home && age < STALE_S ? s->home : 0;
#if RIDGE_CE
    {
        PhoneStatus k;
        SecondMeeting *m = second_meeting(0);
        have_keeper = phone_face_hears(&k);
        /* Inside a call and its waits the keeper's count stands still for several seconds (phone.c says so where the ring's
         * reader asks): what it last said holds for ten, so that a keeper that is busy is not taken for a phone that has gone. */
        if (have_keeper) home.keeper_at = now ? now : 1;
        else if (home.keeper_at && now - home.keeper_at < 10000 && k.stage) have_keeper = 1;
        if (have_keeper) {
            session = k.session ? k.session : 1;
            told_height = k.told_height;
            stage = k.stage;
            build = k.build;
            down = k.stood_down;
        }
        /* The second keeper says where it stands in its own meeting place, where there is one; one whose count has stood still
         * for five seconds is gone. */
        if (m) {
            u32 count = m->keeper_count;
            if (count != home.second_count || !home.second_at) {
                home.second_count = count;
                home.second_at = now ? now : 1;
            }
            home.second_there = count != 0 && now - home.second_at < 5000;
            home.counted = m->status.reached >= SECOND_COUNTS;
            home.stream = m->status.stream;
            home.second_down = m->status.stood_down || m->status.plane == 2;
            home.second_unknown = m->status.unknown;
            home.second_phone = m->status.phone;
        } else {
            home.second_there = 0;
        }
        if (!home.second_there) home.stream = 0, home.second_down = home.second_unknown = home.second_phone = 0;
        /* A phone that is there and is told of the second screen has its stream told within a moment. One that has stood
         * for five seconds with none told was not: it came before the program, or it was the first one, which is only counted. */
        if (home.second_there && home.second_phone && !home.stream) {
            if (!home.untold_at) home.untold_at = now ? now : 1;
        } else {
            home.untold_at = 0;
        }
    }
#endif
    {
        int map_alone = !home.set.full && home.set.map && home.second_there;
        int untold = map_alone && home.untold_at && now - home.untold_at >= 5000;
        home.down = 0;
        if (home.state != HOME_GO) home.says = SAYS_PAUSED;
        else if (!home.set.full && !home.set.map) home.says = SAYS_OFF;
        else if (path_stick[0]) home.says = SAYS_STICK;
        else if ((have_keeper && build < 0) || (map_alone && home.second_unknown)) home.says = SAYS_UNKNOWN_CAR;
        else if (map_alone && home.second_down) home.says = SAYS_UNKNOWN_CAR, home.down = 1;
        else if (have_keeper && home.set.full && session >= 2 && told_height > 0 && told_height <= 480) home.says = SAYS_CABLE;
        else if (untold) home.says = SAYS_CABLE;
        else if ((have_keeper && session >= 2) || (map_alone && home.stream >= 1)) home.says = SAYS_CONNECTED;
        else if (home.set.map && home.second_there && !home.counted) home.says = SAYS_MAP_NEXT;
        else home.says = SAYS_CONNECT;
    }
    /* The large view, asked for by the program itself. */
    if (home.session < 2 && session >= 2) home.armed = 1; /* a phone begins to connect */
    if (tile_now == TILE_MAXIMISED && home.tile != TILE_MAXIMISED && home.tile != TILE_PAGES) home.armed = 1; /* the driver opened the tile */
    if (session < 2) home.armed = 0;
    /* The phone has gone while the large view is up: the view is left, as its own button leaves it, and the page stands in
     * the tile again (the design of version 0.10, section 5). Noted here, and done at the next calm tick. */
    if (home.session >= 2 && session < 2 && shown && tile_now == TILE_PAGES) home.leave = 1;
    if (session >= 2 || !shown || tile_now != TILE_PAGES) home.leave = 0;
    home.session = session;
    home.tile = tile_now;
    /* The car is in the middle of a word about the tile: nothing is asked of it now. (A "will change" that no "has changed"
     * has followed for three seconds is waited for no longer; the car's order of these words is not always the same. And
     * a word of the car's that arrives while this program is inside one of its own calls to the car is a word as well: the
     * third reader of 2026-12-31, findings 5a and 5c.) */
    if (!at_a_tick || in_a_car_word || did_owed || (tile_coming && now - tile_coming_at < TILE_COMING_MS)) return;
    /* What is wanted stays wanted until the car can be asked (the same reader, 5b: an asking within a moment of the one
     * before is not made, and the wish was dropped with it). */
    if (home.leave) {
        if (!large_view_can_ask()) return;
        home.leave = 0;
        log_line("face: the phone has gone: the car is asked to take the large view back");
        large_view_asked(0);
        return;
    }
    if (home.armed && home.state == HOME_GO && home.set.full && have_keeper && stage >= 5 && !down && session >= 2 && told_height > 480 &&
        large_offered() && large_view_can_ask()) {
        home.armed = 0;
        /* (The words of these lines keep clear of one word, which is the name of a function this program must not have: a test
         * counts how often it stands in the program.) */
        log_line("face: a phone that was told the large size is %s and the tile is large: the program asks for the large view itself",
                 session >= 4 ? "there" : "coming");
        large_view_asked(1);
    }
}

/* ---- the language (from version 1.0) ---- */

/* The place of a language in the list the build made from the language files, by its two small letters; -1 when this
 * program carries no such language, or the word is anything else than two letters. */
static int language_place(const char *id)
{
    int i;
    for (i = 0; i < LANG_COUNT; i++)
        if (id[0] == lang_ids[i][0] && id[1] == lang_ids[i][1] && !id[2]) return i;
    return -1;
}

/* The language that holds. The record is asked once, at the first asking: only this face writes it. A program that was
 * told nothing speaks the first language of the list, which is the one the texts are written in; so does one whose
 * record names a language it does not carry (a record left by another version). */
static int home_language(void)
{
    if (!home.lang_known) {
        char id[3];
        int had = language_read(id), place = had > 0 ? language_place(id) : -1;
        home.lang_known = 1;
        home.lang = place < 0 ? 0 : place;
        if (place >= 0) log_line("face: the language is the driver's choice: %s", lang_ids[home.lang]);
        else if (had > 0) log_line("face: the record names the language %s, which this program does not carry: it speaks %s", id, lang_ids[0]);
        else if (had < 0) log_line("face: the record of the language is there and cannot be read now: this face speaks %s", lang_ids[0]);
        else log_line("face: no language was chosen: the program speaks %s", lang_ids[0]);
    }
    return home.lang;
}

/* The driver chose a language on the page ("lang" and its two letters). It holds from this moment, for the page and
 * for the tile, and is written down for the starts to come. One that cannot be written holds for as long as this
 * face lives, and the log says so. */
static void home_language_chosen(const char *id)
{
    int place = language_place(id);
    if (place < 0) {
        log_line("face: the page names a language this program does not carry: nothing is changed");
        return;
    }
    home_language();
    if (place == home.lang) return;
    home.lang = place;
    log_line(language_write(lang_ids[place]) ? "face: the driver chose the language %s"
                                               : "face: the driver chose the language %s, and it could not be written: it holds until this face ends",
             lang_ids[place]);
}

/* A word of the page's own: a switch that the driver turned (fullon, fulloff, mapon, mapoff: small letters and nothing else, since
 * every word of the picture's is cut at the first sign that is none), the button of a program that rests (again), or a
 * language that the driver chose (lang and its two letters). */
static void home_word(const char *word)
{
    int which = starts(word, "full") ? 0 : starts(word, "map") ? 1 : -1;
    if (which >= 0) {
        const char *turned = word + (which ? 3 : 4);
        int on = starts(turned, "on") && !turned[2], off = starts(turned, "off") && !turned[3];
        if ((on || off) && told->home_setting) {
            told->home_setting(which, on);
            home.set_at = 0; /* read anew at the next look, which follows at once */
            /* The page holds the switch as the driver set it until it hears this count move; from then on it shows what the
             * program says, which is what was written, or what stood before where it could not be written (finding C1). */
            home.turns++;
        }
    } else if (starts(word, "again") && told->home_start_again) {
        told->home_start_again();
    } else if (starts(word, "lang")) {
        home_language_chosen(word + 4);
    }
}

/* The tile's two lines at home: the page's own title for where things stand, and under it a line written for the tile,
 * both in the language that holds (texts.h, made by the build from app/lang). */
static void home_lines_for_the_tile(char *main_line, i32 main_cap, char *sub, i32 sub_cap)
{
    static const u8 first[] = {
        TEXT_TITLE_CONNECT, TEXT_TITLE_CONNECT, TEXT_TITLE_CABLE, TEXT_TITLE_OFF, TEXT_TITLE_PAUSED,
        TEXT_TITLE_UNKNOWN_CAR, TEXT_STATE_CONNECTED, TEXT_TITLE_STICK,
    };
    const char *const *text = lang_texts[home_language()];
    int second;
    switch (home.says) {
    case SAYS_CONNECT:
    case SAYS_MAP_NEXT: second = home.set.full ? TEXT_TILE_FULL : TEXT_TILE_MAP; break;
    case SAYS_CABLE: second = home.set.full ? TEXT_TILE_CABLE_FULL : TEXT_TILE_CABLE_MAP; break;
    case SAYS_OFF: second = TEXT_TILE_OFF; break;
    case SAYS_PAUSED: second = TEXT_TILE_PAUSED; break;
    case SAYS_UNKNOWN_CAR: second = home.down ? TEXT_TILE_NEXT_DRIVE : TEXT_TILE_UNKNOWN_CAR; break;
    case SAYS_CONNECTED: second = home.set.full ? TEXT_TILE_READY : TEXT_TILE_MAP_ONLY_CONNECTED; break;
    default: second = TEXT_TILE_STICK; break;
    }
    fmt(main_line, main_cap, "%s", text[home.says == SAYS_UNKNOWN_CAR && home.down ? TEXT_TITLE_NEXT_DRIVE : first[home.says]]);
    fmt(sub, sub_cap, "%s", text[second]);
}

/* ---- telling the QML ---- */

/* The large view is offered when the stick asks for it, the car's library has the two calls for
 * it, the picture has come up whole, and the picture is shown in the large tile: the state from
 * which the car's own apps ask for it. */
static int large_offered(void)
{
    return told && told->large && pages_found[PAGES_ASK] && pages_found[PAGES_LEFT] && healthy_told && shown && tile_now == TILE_MAXIMISED;
}

/* One line of text for the QML: where the tile is, and where the work stands. */
static i32 line_for_the_picture(char *out, i32 cap, const Status *s, int have, u32 age)
{
    char current[sizeof s->current * 2 + 2];
    i32 i, n = 0;
#if RIDGE_CE
    /* The keeper is told at every look whether this program's large view is up: when the telling stops, the face is gone. */
    phone_picture_looked_after();
#endif
    for (i = 0; have && s->current[i] && n < (i32)sizeof current - 3; i++) {
        char c = s->current[i];
        if (c == '"' || c == '\\') current[n++] = '\\';
        current[n++] = (u8)c < ' ' ? ' ' : c;
    }
    current[n] = 0;
    n = fmt(out, cap,
            "{\"version\":\"%s\",\"shown\":%d,\"state\":%d,\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d,\"large\":%d,\"hole\":%d,"
            "\"have\":%d,\"phase\":%d,\"files\":%u,\"failed\":%u,\"kb\":%u,\"seconds\":%u,\"wait\":%u,\"held\":%u,"
            "\"age\":%u,\"stick\":%d,\"current\":\"%s\"",
            RIDGE_VERSION, shown, tile_now, area.x, area.y, area.w, area.h, large_offered(), hole_made, have, have ? s->phase : 0,
            have ? s->files : 0, have ? s->failed : 0, have ? s->kilobytes : 0, have ? s->seconds : 0,
            have ? s->wait_left : 0, have ? s->held : 0, age, path_stick[0] != 0, current);
#if RIDGE_CE
    {
        /* Where the keeper of the phone picture stands (phone.c), when one is alive: it lives in the program that carries out the plan. */
        PhoneStatus k;
        if (phone_face_hears(&k))
            n += fmt(out + n, cap - n,
                     ",\"keep\":%u,\"kbuild\":%d,\"ksession\":%u,\"kword\":%u,\"kowner\":%u,\"kphase\":%d,\"ksize\":%d,\"ktw\":%u,\"kth\":%u,"
                     "\"kdown\":%d,\"kcalls\":%u,\"kfailed\":%u,\"kpics\":%u,\"kkeys\":%u,\"klost\":%u,\"kw\":%u,\"kh\":%u,\"khidden\":%u,"
                     "\"kring\":%u,\"fdec\":%u,\"fdrawn\":%u,\"fout\":%u,\"fshow\":%d",
                     k.stage, k.build, k.session, k.word, k.owner, k.phase, k.size_ours, k.told_width, k.told_height, k.stood_down, k.calls,
                     k.calls_failed, k.pictures, k.keys, k.lost, k.width, k.height, k.hidden, k.ring, face_decoded, face_drawn, parts_left_out(), frame_has_picture ? 1 : 0);
    }
#endif
    /* From version 0.10: the page of a program without a stick, and what it says (home_looked_after). */
    if (told && told->home)
        n += fmt(out + n, cap - n, ",\"home\":1,\"says\":%d,\"sdown\":%d,\"sfull\":%d,\"smap\":%d,\"sended\":%d,\"sturn\":%u,\"hwork\":%u,"
                 "\"slang\":\"%s\"",
                 home.says, home.down, home.set.full ? 1 : 0, home.set.map ? 1 : 0, home.set.map_ended == 1 ? 1 : 0, home.turns, home.work,
                 lang_ids[home_language()]);
    return n + fmt(out + n, cap - n, "}");
}

/* How deep the program stands in handing the picture a line: nought when it is handing none. Kept for the log alone (the
 * line right below, and qt_said_where): in test T-0023 the car's Qt said once in six starts that the page's line was
 * changed while it was being changed ("Binding loop detected for property d"), and nothing in any log said where this
 * program stood at that moment. */
static volatile i32 handing;

static void hand_to_the_picture(const char *line)
{
    QtBox name, text, value;
    if (!context) return;
    if (handing) {
        static int said;
        if (!said++)
            log_line("face: a line is handed to the picture while another is still being handed (inside a word of the car's: %d; at a tick: %d; "
                     "an answer owed: %d)", in_a_car_word, at_a_tick, did_owed);
    }
    handing++;
    memset(&name, 0, sizeof name);
    memset(&text, 0, sizeof text);
    memset(&value, 0, sizeof value);
    ((Make1)found[F_TEXT])(&name, (uptr) "ridgeData");
    ((Make1)found[F_TEXT])(&text, (uptr)line);
    ((Make1)found[F_VALUE])(&value, (uptr)&text);
    ((Do2)found[F_CONTEXT_SET])(context, &name, &value);
    ((Do0)found[F_VALUE_END])(&value);
    ((Do0)found[F_TEXT_END])(&text);
    ((Do0)found[F_TEXT_END])(&name);
    handing--;
}

/* The two lines for the tile, in Norwegian: what the driver should know or do now. */
static void lines_for_the_tile(const Status *s, int have, u32 age, char *main_line, i32 main_cap, char *sub, i32 sub_cap)
{
    u32 megabytes = have ? s->kilobytes / 1024 : 0;
    int running = have && (s->phase == PHASE_WORK || s->phase == PHASE_WAIT_PHONE || s->phase == PHASE_SESSION ||
                           s->phase == PHASE_WAIT_STICK || s->phase == PHASE_BRING);
    if (running && age >= STALE_S) {
        fmt(main_line, main_cap, "Arbeidet svarer ikke");
        fmt(sub, sub_cap, "Sist hørt for %u s siden", age);
    } else if (!have || s->phase == PHASE_NONE) {
        fmt(main_line, main_cap, "Klar");
        fmt(sub, sub_cap, path_stick[0] ? "Ingenting å gjøre med denne minnepinnen" : "Sett inn minnepinnen");
    } else if (s->phase == PHASE_WORK) {
        fmt(main_line, main_cap, "Leser fra bilen");
        fmt(sub, sub_cap, "%u filer, %u MB", s->files, megabytes);
    } else if (s->phase == PHASE_WAIT_PHONE) {
        fmt(main_line, main_cap, "Koble til telefonen");
        fmt(sub, sub_cap, "Venter i %u:%02u til", s->wait_left / 60, s->wait_left % 60);
    } else if (s->phase == PHASE_SESSION) {
        fmt(main_line, main_cap, "Leser mens telefonen er koblet til");
        fmt(sub, sub_cap, "%u filer, %u MB", s->files, megabytes);
    } else if (s->phase == PHASE_WAIT_STICK) {
        fmt(main_line, main_cap, "Ta ut telefonkabelen");
        fmt(sub, sub_cap, "%u filer venter på minnepinnen", s->held);
    } else if (s->phase == PHASE_BRING) {
        fmt(main_line, main_cap, "Flytter til minnepinnen");
        fmt(sub, sub_cap, "%u filer igjen i bilen", s->held);
    } else if (s->phase == PHASE_DONE) {
        fmt(main_line, main_cap, "Ferdig");
        fmt(sub, sub_cap, s->held ? "Noe holdes igjen i bilen til neste gang" : "Du kan ta ut minnepinnen");
    } else if (s->phase == PHASE_STOPPED) {
        fmt(main_line, main_cap, "Stoppet");
        fmt(sub, sub_cap, "Det som ble skrevet, ligger på minnepinnen");
    } else {
        fmt(main_line, main_cap, "Feil");
        fmt(sub, sub_cap, "Se loggen på minnepinnen");
    }
}

static void hand_to_the_tile(const char *main_line, const char *sub)
{
    CarTexts texts;
    i32 answer;
    if (!car) return;
    memset(&texts, 0, sizeof texts);
    texts.main_text = main_line;
    texts.main_length = str_len(main_line) + 1;
    texts.sub_text = sub;
    texts.sub_length = str_len(sub) + 1;
    texts.picture = "";
    texts.picture_length = 1;
    answer = ((Answer1)found[F_CAR_TEXTS])(car, (uptr)&texts) & 0xFF;
    if (!answer) log_line("face: the car did not take the tile's texts");
}

/* Read where the work stands and hand on what has changed: to the picture, and to the tile. */
static void refresh(void)
{
    static char line[1400], main_line[96], sub[160];
    Status s;
    u32 now = os_ticks(), age = 0;
    int have;
    if (now - stick_seen_at >= 2000 || !stick_seen_at) { /* the stick comes and goes with a phone session */
        static int away;
        static u32 away_since, away_said;
        int there;
        stick_seen_at = now ? now : 1;
        there = paths_find_stick();
        if (told && told->home) {
            /* At home no stick is waited for (version 0.10): the log says every five minutes that the face lives, and when a
             * stick with a folder RIDGE comes or goes. */
            static int stick_there;
            static u32 lives_said;
            if (there != stick_there) {
                stick_there = there;
                log_line(there ? "face: a stick with a folder RIDGE is in the car: it rules from the next start" : "face: the stick is gone again");
            }
            if (!lives_said) lives_said = now ? now : 1;
            if (now - lives_said >= (face_away_said_ms ? face_away_said_ms : HOME_SAID_MS)) {
                lives_said = now;
                log_line("face: still here, %u s after the event loop began; the tile is in state %d", began_at ? (now - began_at) / 1000 : 0, tile_now);
            }
        } else
        /* Said once each way, and every half minute while it is away: with those lines the log
         * tells how long the program lived through a phone session, whatever ended it. */
        if (!there && !away) {
            away = 1;
            away_since = away_said = now;
            log_line("face: the stick is away; the tile is in state %d", tile_now);
        } else if (!there && now - away_said >= (face_away_said_ms ? face_away_said_ms : AWAY_SAID_MS)) {
            away_said = now;
            log_line("face: still here, %u s after the stick went away; the tile is in state %d", (now - away_since) / 1000, tile_now);
        } else if (there && away) {
            away = 0;
            log_line("face: the stick is there again after %u s", (now - away_since) / 1000);
        }
        /* While the stick is away the log keeps its lines in memory, and in the unit (os.c).
         * When the folder of this start is there again, they go into a second file beside the
         * first. */
        if (!log_has_file()) job_log_goes_on();
    }
    memset(&s, 0, sizeof s);
    have = status_read(&s);
    {
        /* The working copy writes its record anew, whole, up to four times a second. A look that catches it half
         * written is no record; the one before it is gone by for a moment more, so that the tile does not say for a
         * second that there is nothing to do. A record that stays away longer than that is away. */
        static Status last;
        static u32 last_at;
        if (have) {
            last = s;
            last_at = now ? now : 1;
        } else if (last_at && now - last_at < RECORD_KEPT_MS) {
            s = last;
            have = 1;
        }
    }
    /* The record may have been written after `now` was read (the look for the stick above takes its time): its time is then
     * later than `now`, and their difference without a sign would be seven weeks, which the picture would show for a moment as
     * work that does not answer. */
    if (have) age = (i32)(now - s.ticks) < 0 ? 0 : (now - s.ticks) / 1000;
    if (told && told->home) home_looked_after(&s, have, age);
    line_for_the_picture(line, (i32)sizeof line, &s, have, age);
    /* A look that comes from inside the handing of a line hands nothing, and notes nothing as handed: the next look, half a
     * second on, finds the line other than the one that was handed, and hands it. In the car's Qt a Timer that is due runs
     * its handler at the moment another Timer or a fade is started, so the page's tick can come from inside the page's own
     * handler for a new line (the tile shown at a new place starts both). The line of that tick's look was then handed
     * inside the first; Qt refused it ("Binding loop detected for property d": tests T-0020 and T-0023, once in six starts),
     * this program took it for handed, and the page stood one line behind until the line next changed. (Found by the
     * reader of the page on 2026-12-31, in Qt 5.1's own source. The Qt of the tests posts its tick and has never shown
     * it; the made-up Qt can be told to do as the car's does: tests/standin.c, "car tick-inside".) */
    if (handing) {
        static int said;
        if (!said++) log_line("face: a look came from inside the handing of a line: its line waits for the next look");
    } else if (memcmp(line, pushed, (uptr)str_len(line) + 1) != 0) {
        memcpy(pushed, line, (uptr)str_len(line) + 1);
        hand_to_the_picture(line);
    }
    if (told && told->home) home_lines_for_the_tile(main_line, (i32)sizeof main_line, sub, (i32)sizeof sub);
    else lines_for_the_tile(&s, have, age, main_line, (i32)sizeof main_line, sub, (i32)sizeof sub);
    if (memcmp(main_line, tile_main, (uptr)str_len(main_line) + 1) != 0 || memcmp(sub, tile_sub, (uptr)str_len(sub) + 1) != 0) {
        memcpy(tile_main, main_line, (uptr)str_len(main_line) + 1);
        memcpy(tile_sub, sub, (uptr)str_len(sub) + 1);
        hand_to_the_tile(main_line, sub);
    }
}

/* ---- the hole (the head of this file, 7) ---- */

/* The view's own colour: what is seen wherever the picture draws nothing. */
static void view_colour(u32 which)
{
    QtBox colour;
    if (!view) return;
    memset(&colour, 0, sizeof colour);
    ((Make1)found[F_COLOR])(&colour, which);
    ((Do1)found[F_VIEW_COLOR])(view, &colour);
}

/* Tell whoever asked where the face stands now (app.c writes it down for the work). */
static void say_where(void)
{
    if (told && told->where) told->where(tile_now, hole_made);
}

/* The hole comes when the large view has been up for a while with the stick asking for it, and goes when
 * the view is left, whoever ends it. The picture is told first, so that it never draws ground over a place
 * the view's colour is meant to show through, and the colour is black again before the picture is whole. */
/* The part left undrawn held: it was so for a while with the picture answering, or went in order. Told once. */
static void hole_holds(const char *why)
{
    if (hole_held_told || !hole_begun) return;
    hole_held_told = 1;
    log_line("face: the part left undrawn held: %s", why);
    if (told && told->hole_held) told->hole_held();
}

static void hole_set(int on)
{
    if (hole_made == on) return;
    if (on) {
        if (!hole_begun) {
            hole_begun = 1;
            if (told && told->hole_began) told->hole_began(); /* said before the first step, as every try is */
        }
        hole_since = os_ticks();
        hole_made = 1;
        refresh();
        log_line("face: the large view has been up for %u s: a part of it is left undrawn from now on, and the view's own colour is the one Qt calls "
                 "transparent", (os_ticks() - large_since) / 1000);
        view_colour(QT_SEE_THROUGH);
    } else {
        log_line("face: the view's own colour is black again, and the picture is drawn whole");
        view_colour(QT_BLACK);
        hole_made = 0;
        refresh();
        hole_holds("it was there, and went in order");
    }
    say_where();
}

/* ---- answering the car ---- */

static void answer_did(i32 n)
{
    i32 took = ((Answer1)found[F_CAR_DID_DONE])(car, (uptr)n) & 0xFF;
    did_owed = 0;
    log_line("face: answered \"has changed\" with %d; the car %s", n, took ? "took it" : "did not take it");
}

static void read_area(CarLayout *out)
{
    u64 room[8]; /* the record is 28 bytes; twice that is set aside */
    memset(room, 0, sizeof room);
    ((Record0)found[F_CAR_LAYOUT])(car, room);
    memcpy(out, room, sizeof *out);
}

/* What the car has for the three views an app can be in, written down and nothing more. */
static void write_down_the_areas(void)
{
    i32 kind, category;
    for (kind = 0; kind < AREA_KINDS; kind++) {
        if (!area_found[kind]) {
            log_line("face: the car's library has no function that tells its area for %s", area_called[kind]);
            continue;
        }
        for (category = 0; category < AREA_CATEGORIES; category++) {
            i32 room[8]; /* the record is four numbers; twice that is set aside */
            memset(room, 0, sizeof room);
            ((Record1)area_found[kind])(car, room, (uptr)category);
            log_line("face: the car's area for %s, kind of app %d: %d %d %d %d", area_called[kind], category, room[0], room[1], room[2],
                     room[3]);
        }
    }
}

/* "The state of your tile will change." What a car's own app does and answers, change by change
 * (docs/vehicle/app-platform.md, section 6). */
static void will_change(void)
{
    CarLayout next;
    i32 answer = 1, took;
    int hide = 0;
    read_area(&next);
    /* No "has changed" came for the last one: the state it named is where the tile is taken to be. Not when this word names
     * that same state again: the car says "will change" twice for one change at some starts by a touch (0 to 3, and 0 to 3
     * once more), and the change is still from where it began. Taken as done, the first word made every such start read
     * "from 3 to 3", for which nothing is shown (the fifth reader of 2026-12-31, finding 5: this is the root of it, for
     * every state and not only the large tile). */
    /* (A word that names the pending state again long after it is a new word, and the first is taken as done after all.) */
    if (tile_coming && tile_coming != tile_now && (next.state != tile_coming || os_ticks() - tile_coming_at >= TILE_COMING_MS)) tile_now = tile_coming;
    log_line("face: the tile will change from %d to %d; area (%d,%d) %d x %d, second point (%d,%d)", tile_now, next.state, next.x,
             next.y, next.w, next.h, next.x2, next.y2);
    if (next.state <= TILE_UNKNOWN || next.state > TILE_ENDING) {
        log_line("face: that is no state: nothing is answered, as the car's own apps do");
        return;
    }
    /* On the way out of the large view the picture is taken away before the car is answered. The view's own colour is
     * black again before that: a view that is see-through with nothing drawn in it would be see-through all over. */
    if (tile_now == TILE_PAGES && next.state != TILE_PAGES) hole_set(0);
    if (tile_now == TILE_MAXIMISED && next.state != TILE_MAXIMISED) {
        /* (Not from the large tile to the large tile: the car's own app does nothing at that word, and a picture that was taken
         * away for it was not shown again at the "has changed" that followed. The car says it at some starts by a touch.) */
        hide = 1;
        if (next.state == TILE_MINIMISED || next.state == TILE_DEFAULT || next.state == TILE_PAGES || next.state == TILE_ENDING) answer = 0;
    } else if (tile_now == TILE_FULL && next.state == TILE_MAXIMISED) {
        hide = 1;
    } else if (tile_now == TILE_PAGES && next.state == TILE_MAXIMISED) {
        hide = 1;
        answer = 0;
    }
    if (hide && shown) {
        shown = 0;
        refresh();
    }
    tile_coming = next.state;
    tile_coming_at = os_ticks();
    took = ((Answer1)found[F_CAR_WILL_DONE])(car, (uptr)answer) & 0xFF;
    log_line("face: answered \"will change\" with %d; the car %s", answer, took ? "took it" : "did not take it");
}

/* "The state of your tile has changed." */
static void has_changed(void)
{
    CarLayout next;
    i32 before = tile_now;
    int shows;
    read_area(&next);
    log_line("face: the tile has changed from %d to %d; area (%d,%d) %d x %d, second point (%d,%d)", before, next.state, next.x,
             next.y, next.w, next.h, next.x2, next.y2);
    if (next.state <= TILE_UNKNOWN || next.state > TILE_ENDING) {
        log_line("face: that is no state: nothing is answered, as the car's own apps do");
        return;
    }
    if (tile_coming && tile_coming != next.state) log_line("face: the car named %d before and %d now", tile_coming, next.state);
    if (before == TILE_PAGES && next.state != TILE_PAGES) {
        large_holds("it was shown, and left in order");
        hole_set(0);
    }
    tile_now = next.state;
    tile_coming = 0;
    area = next;
    if (next.state == TILE_PAGES) {
#if RIDGE_CE
        large_area = next; /* the phone's picture belongs where the car says the view is */
#endif
        /* As the car's own apps: they do not ask where the page group view is. What the car gave
         * for it is in the line above. */
        area.x = PAGES_X;
        area.y = PAGES_Y;
        area.w = PAGES_W;
        area.h = PAGES_H;
        large_since = os_ticks();
        large_heard = 0;
        log_line("face: in the page group view the picture is drawn where the car's own apps draw: (%d,%d) %d x %d", area.x, area.y, area.w,
                 area.h);
    }
    /* Into the large tile from anywhere, or on from it to the full screen or the page group view:
     * the app shows its content there, and answers once that is drawn. (At a start by a touch the car's "will change" may
     * come twice; will_change says what is made of that, so that the state before is the one the change began in.) */
    shows = next.state == TILE_MAXIMISED ? before != TILE_MAXIMISED
                                         : before == TILE_MAXIMISED && (next.state == TILE_FULL || next.state == TILE_PAGES);
    if (shows) {
        shown = 1;
        refresh();
        if (bridge_seen) {
            did_owed = 1; /* the QML says when it has drawn; refresh_from_the_picture answers then */
            did_owed_at = os_ticks();
        } else {
            answer_did(0); /* the QML has not been heard from: nothing to wait for */
        }
        say_where();
        return;
    }
    /* Any other change: the app has nothing to draw for it. In a state where it does not draw at
     * all, what it showed is taken away; in one where it does, what is shown stays and moves with
     * the area. */
    if (next.state != TILE_MAXIMISED && next.state != TILE_FULL && next.state != TILE_PAGES) shown = 0;
    refresh();
    answer_did(before == TILE_BACKGROUND && next.state == TILE_DEFAULT ? 0 : 1);
    say_where();
    if (next.state == TILE_ENDING && !quit_asked) {
        quit_asked = 1;
        log_line("face: the car ends the app: leaving the event loop");
        ((Plain0)found[F_QUIT])();
    }
}

/* The car asks the app to leave the page group view (the driver went somewhere else). What the
 * car's own apps do: take their large view away and tell the car that it is left. The car then
 * says where the tile goes, in the two usual steps. */
static void leave_the_large_view(void)
{
    i32 took;
    log_line("face: the car asks the app to leave the page group view (the tile is in state %d)", tile_now);
    home.armed = 0; /* at home: the driver went somewhere else, and the program does not ask for the large view again by itself */
    if (!pages_found[PAGES_LEFT]) {
        log_line("face: the car's library has no call to answer that with: nothing is answered");
        return;
    }
    hole_set(0); /* black again before the picture is taken away */
    if (shown && tile_now == TILE_PAGES) {
        shown = 0;
        refresh();
    }
    took = ((Count0)pages_found[PAGES_LEFT])(car) & 0xFF;
    log_line("face: told the car that the page group view is left; the car %s", took ? "took it" : "did not take it");
}

/* The picture's two buttons. "large": the driver asks for the large view. "close": the driver
 * leaves it. Each is done only from the state the car's own apps do it from. */
static void large_view_asked(int show)
{
    u32 now = os_ticks();
    i32 took;
    if (!large_view_can_ask()) {
        log_line("face: the picture asks again within a moment: nothing more is asked");
        return;
    }
    if (!show) {
        if (tile_now != TILE_PAGES || !pages_found[PAGES_ASK]) {
            log_line("face: the picture asks to leave the large view, and the tile is in state %d: nothing is asked", tile_now);
            return;
        }
        log_line("face: asking the car to leave the page group view");
        large_asked_at = now ? now : 1;
        took = ((Answer1)pages_found[PAGES_ASK])(car, 0) & 0xFF;
        log_line("face: the car %s", took ? "took it" : "did not take it");
        return;
    }
    if (!large_offered()) {
        log_line("face: the picture asks for the large view, which is not offered now: nothing is asked");
        return;
    }
    if (!large_begun) {
        large_begun = 1;
        if (told->large_began) told->large_began();
    }
    log_line("face: asking the car for the page group view, as the car's own apps do from a button in the large tile");
    large_asked_at = now ? now : 1;
    took = ((Answer1)pages_found[PAGES_ASK])(car, 1) & 0xFF;
    log_line("face: the car %s", took ? "took it" : "did not take it");
}

static const char *const said_name[RT_CAR_SLOTS] = {
    "the object is no longer wanted", "the hard keys are held back or let go", "the display information can be fetched",
    "the app is asked to leave the page group view", "the app's settings", "a playing position", "the tile's state will change",
    "the tile's state has changed", "another sound source interrupts", "the mute status", "a button of a message",
    "picture operations on the tile are switched", "a picture operation on the tile", "the interruption has ended",
    "the setting for sharing data",
};

static u32 car_says(i32 slot, void *self, u32 a, u32 b)
{
    if (slot < 0 || slot >= RT_CAR_SLOTS) return 0;
    if (said[slot]++ < 8 && slot != CAR_SLOT_WILL && slot != CAR_SLOT_DID) log_line("face: the car says: %s (%u, %u)", said_name[slot], a, b);
    if (!car || !ready()) return 0;
    in_a_car_word++;
    if (slot == CAR_SLOT_WILL) will_change();
    if (slot == CAR_SLOT_DID) has_changed();
    if (slot == CAR_SLOT_LEAVE_PAGES) leave_the_large_view();
    in_a_car_word--;
    return slot == 0 ? (u32)(uptr)self : 0;
}

/* The fifteen functions of the object the car calls. On the unit each is reached through its
 * stub in rt/entry_arm.S. */
#define CAR_SLOT(n) \
    u32 ridge_car_##n(void *self, u32 a, u32 b, u32 c) \
    { \
        (void)c; \
        return car_says(n, self, a, b); \
    }
CAR_SLOT(0) CAR_SLOT(1) CAR_SLOT(2) CAR_SLOT(3) CAR_SLOT(4) CAR_SLOT(5) CAR_SLOT(6) CAR_SLOT(7)
CAR_SLOT(8) CAR_SLOT(9) CAR_SLOT(10) CAR_SLOT(11) CAR_SLOT(12) CAR_SLOT(13) CAR_SLOT(14)

static void fill_table(void)
{
    listener_table[0] = RT_ENTRY(ridge_car_0);
    listener_table[1] = RT_ENTRY(ridge_car_1);
    listener_table[2] = RT_ENTRY(ridge_car_2);
    listener_table[3] = RT_ENTRY(ridge_car_3);
    listener_table[4] = RT_ENTRY(ridge_car_4);
    listener_table[5] = RT_ENTRY(ridge_car_5);
    listener_table[6] = RT_ENTRY(ridge_car_6);
    listener_table[7] = RT_ENTRY(ridge_car_7);
    listener_table[8] = RT_ENTRY(ridge_car_8);
    listener_table[9] = RT_ENTRY(ridge_car_9);
    listener_table[10] = RT_ENTRY(ridge_car_10);
    listener_table[11] = RT_ENTRY(ridge_car_11);
    listener_table[12] = RT_ENTRY(ridge_car_12);
    listener_table[13] = RT_ENTRY(ridge_car_13);
    listener_table[14] = RT_ENTRY(ridge_car_14);
    listener.table = listener_table;
}

/* ---- what Qt says ---- */

/* The large view held: the picture was shown in it and its QML went on answering. Told once. */
static void large_holds(const char *why)
{
    if (large_held_told || !large_begun || !large_heard) return;
    large_held_told = 1;
    log_line("face: the large view held: %s", why);
    if (told && told->large_held) told->large_held();
}

/* The QML has asked, or said that it has drawn. */
static void word_from_the_picture(const char *word)
{
    u32 now = os_ticks();
    if (!bridge_seen) {
        bridge_seen = 1;
        log_line("face: the QML is heard from: \"%s\"", word);
    }
    if (starts(word, "drawn") && did_owed) answer_did(0);
    if (did_owed && now - did_owed_at >= DRAWN_WAIT_MS) {
        log_line("face: the QML has not said that it has drawn in %u ms", DRAWN_WAIT_MS);
        answer_did(0);
    }
    if (starts(word, "large")) large_view_asked(1);
    if (starts(word, "close")) large_view_asked(0);
    if (told && told->home && (starts(word, "full") || starts(word, "map") || starts(word, "again") || starts(word, "lang"))) {
        home_word(word); /* a switch of the page, the button of a program that rests (from version 0.10), or a language (from 1.0) */
        refresh();
    }
#if RIDGE_CE
    if (starts(word, "press")) phone_face_pressed(); /* a press began in the phone picture: the keeper hands it on (phone.c) */
#endif
    if (starts(word, "tick") || starts(word, "ready")) {
        at_a_tick = 1;
        refresh();
        at_a_tick = 0;
    }
    /* Counted from the moment Qt's event loop is entered, and not before. The picture's first word
     * comes while its file is being loaded, before the view is shown: in test T-0013 the clock
     * stood at nought then, and the face was called whole 4.7 s after the touch, before the car
     * had drawn anything. */
    if (!healthy_told && view && began_at && now - began_at >= (face_healthy_ms ? face_healthy_ms : HEALTHY_MS)) {
        healthy_told = 1;
        log_line("face: up for %u s with the QML answering", (now - began_at) / 1000);
        if (told && told->came_up) told->came_up();
        refresh(); /* the large view may be offered from now on */
    }
    if (shown && tile_now == TILE_PAGES) {
        /* The time is asked for anew: the car's word that the tile has changed may have come since "now" was read, from
         * inside the call above that asks the car for the view, and a time since then would come out below nought. */
        u32 up = os_ticks() - large_since;
        large_heard++;
        if (up >= LARGE_HELD_MS) large_holds("it has been up for a while with the QML answering");
        if (told && told->hole && large_held_told && !hole_made && up >= (face_hole_ms ? face_hole_ms : HOLE_AFTER_MS)) hole_set(1);
        /* And once more: the part may have been left undrawn a line above. */
        if (hole_made && os_ticks() - hole_since >= HOLE_HELD_MS) hole_holds("it has been there for a while with the QML answering");
    }
}

/* Handed every message of Qt's: its kind (0 a note, 1 a warning, 2 an error, 3 the end of the
 * program), where in Qt's source it came from, and the text. The QML's own words to this program
 * are notes with "RIDGE:" and a word, behind whatever short marking the Qt at hand puts in front
 * of its messages; everything else goes to the log, up to a number of lines. */
void ridge_qt_message(i32 kind, const void *where, const void *text)
{
    static volatile i32 busy, acting;
    static char line[700];
    const char *said_word;
    char word[24];
    i32 i;
    (void)where;
    if (__sync_lock_test_and_set(&busy, 1)) return; /* a message from another thread at the same moment is let go */
    plain_text((const QtText *)text, line, (i32)sizeof line);
    word[0] = 0;
    said_word = word_in(line);
    if (said_word) {
        /* The word ends at the first sign that is not a small letter: the car's Qt also puts a
         * blank behind some of its messages. */
        for (i = 0; said_word[i] >= 'a' && said_word[i] <= 'z' && i < (i32)sizeof word - 1; i++) word[i] = said_word[i];
        word[i] = 0;
        if (!i) word[0] = '?', word[1] = 0;
    } else if (messages < MESSAGES_KEPT || kind >= 3) {
        messages++;
        log_line("qt %d: %s", kind, line);
        /* A warning or worse: where this program stood when Qt said it (from version 1.0; hand_to_the_picture says why). */
        if (kind >= 1)
            log_line("face: when Qt said that: handing the picture a line: %d; inside a word of the car's: %d; acting on a word of the page's: %d; "
                     "at a tick: %d; an answer owed: %d; the tile in state %d", handing, in_a_car_word, acting, at_a_tick, did_owed, tile_now);
        if (messages == MESSAGES_KEPT) log_line("face: no more of Qt's messages are written down");
    }
    __sync_lock_release(&busy);
    /* Acting on a word of the QML's calls into Qt, and Qt may have something to say while it is
     * called: that goes to the log like anything else. A second word in the middle of the first
     * is let go. */
    if (word[0] && !__sync_lock_test_and_set(&acting, 1)) {
        word_from_the_picture(word);
        __sync_lock_release(&acting);
    }
}

/* ---- bringing it up ---- */

/* The words the car handed over become the application's arguments, after the program's own path,
 * the way Qt's own start-up code makes them: split at spaces, "" for an empty one. 1 when there
 * are five. */
static int take_words(const wch *handed)
{
    i32 used, i;
    app_words = 0;
    used = utf8_from_wide(word_text, PATH_CAP * 3, path_self) + 1;
    app_word[app_words++] = word_text;
    while (*handed) {
        int quoted = 0;
        while (*handed == ' ') handed++;
        if (!*handed) break;
        if (app_words == 6) return 0;
        if (*handed == '"') {
            quoted = 1;
            handed++;
        }
        app_word[app_words++] = word_text + used;
        for (i = 0; *handed && (quoted ? *handed != '"' : *handed != ' '); handed++) {
            if (i >= 95 || *handed < ' ' || *handed > '~') return 0;
            word_text[used + i++] = (char)*handed;
        }
        word_text[used + i] = 0;
        used += i + 1;
        if (quoted && *handed == '"') handed++;
    }
    app_word[app_words] = NULL;
    return app_words == 6;
}

/* The address of the QML file, as the car's own apps write the address of a file: file:/// and
 * the path with forward strokes. Only what a plain path of the unit holds is let through. */
static int address_of_the_picture(char *out, i32 cap)
{
    static wch path[PATH_CAP];
    char plain[PATH_CAP * 3];
    i32 i, n;
    path_join(path, PATH_CAP, path_program, L"main.qml");
    if (!path_exists(path)) return 0;
    utf8_from_wide(plain, (i32)sizeof plain, path);
    n = fmt(out, cap, "file://");
    for (i = 0; plain[i] && n < cap - 2; i++) {
        char c = plain[i];
        if (c == '\\') c = '/';
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == '.' || c == '_' || c == '-' || c == ':'))
            return 0;
        out[n++] = c;
    }
    out[n] = 0;
    return 1;
}

/* Find every function. 1 when all are there; the log names the first that is not. */
static int find_everything(void)
{
    void *library[L_COUNT];
    i32 i;
    for (i = 0; i < L_COUNT; i++) {
        log_line("face: loading %w", library_name[i]);
        library[i] = rt_library(library_name[i]);
        if (!library[i]) {
            log_line("face: %w is not there, or the system would not load it: nothing is tried", library_name[i]);
            return 0;
        }
    }
    for (i = 0; i < F_COUNT; i++) {
        found[i] = rt_symbol(library[wanted[i].library], wanted[i].name);
        if (!found[i]) {
            log_line("face: %w has no %s: nothing is tried", library_name[wanted[i].library], wanted[i].name);
            return 0;
        }
    }
    for (i = 0; i < AREA_KINDS; i++) area_found[i] = rt_symbol(library[L_CAR], area_wanted[i]); /* each may be missing */
    for (i = 0; i < PAGES_COUNT; i++) pages_found[i] = rt_symbol(library[L_CAR], pages_wanted[i]);
    for (i = 0; i < H_COUNT; i++) hook_found[i] = rt_symbol(library[hook_wanted[i].library], hook_wanted[i].name);
    return 1;
}

/* Show the face and stay with it until the car ends the app. handed: the words the car handed the
 * program. about: what the face may do and whom it tells (jobs.h).
 * 0 when nothing was tried or the picture could not be had; 1 when the event loop ran to its end. */
int face_run(const wch *handed, const FaceTold *about)
{
    static char address[PATH_CAP * 3 + 16];
    static char first[900];
    QtBox text, url, colour;
    Status none;
    i32 status, code;

    told = about;
    if (!take_words(handed ? handed : L"")) {
        log_line("face: the car did not hand this program the five words a started app is handed: nothing is tried");
        return 0;
    }
    if (!address_of_the_picture(address, (i32)sizeof address)) {
        log_line("face: there is no main.qml beside the program: nothing is tried");
        return 0;
    }
    if (!find_everything()) return 0;
    log_line("face: the five libraries are loaded and have the %d functions", F_COUNT);
    if (told && told->home)
        log_line(pages_found[PAGES_ASK] && pages_found[PAGES_LEFT]
                     ? "face: at home: the large view is asked for by the program itself when a phone that was told the large size comes, and by the "
                       "page's button"
                     : "face: at home, and the car's library lacks a call for the large view: the phone's picture stays in the car's own window");
    else if (told && told->large)
        log_line(pages_found[PAGES_ASK] && pages_found[PAGES_LEFT]
                     ? "face: the stick asks for the large view: it is offered once the picture has come up whole"
                     : "face: the stick asks for the large view, and the car's library lacks a call for it: it is not offered");

    log_line("face: asking Qt to hand its messages to this program");
    ((Hand1)found[F_MESSAGES])(RT_ENTRY(ridge_qt_message));

    log_line("face: creating the application object with the words (\"%s\" \"%s\" \"%s\" \"%s\" \"%s\"); the car's Qt tells the car that the app has started",
             app_word[1], app_word[2], app_word[3], app_word[4], app_word[5]);
    memset(app_room, 0, sizeof app_room);
    app = ((Make3)found[F_APP])(app_room, &app_words, app_word, QT_BUILT_FOR);
    log_line("face: the application object is there");

    log_line("face: asking for the object that talks to the car's interface");
    car = ((Plain0)found[F_CAR])();
    log_line("face: it is %s", car ? "there" : "not there");
    if (car) {
        fill_table();
        log_line("face: handing it the object the car tells an app about its tile through");
        code = ((Answer1)found[F_CAR_ADD])(car, (uptr)&listener) & 0xFF;
        log_line("face: answered %d", code);
        log_line("face: asking the car for its areas for the three views of an app");
        write_down_the_areas();
        refresh(); /* the two lines for the tile, before there is a picture */
    }

    log_line("face: creating the view");
    memset(view_room, 0, sizeof view_room);
    view = ((Make1)found[F_VIEW])(view_room, 0);
    memset(&colour, 0, sizeof colour);
    ((Make1)found[F_COLOR])(&colour, QT_BLACK);
    ((Do1)found[F_VIEW_COLOR])(view, &colour);
    context = ((Get0)found[F_CONTEXT])(view);
    log_line("face: the view is there; its context is %s", context ? "there" : "not there");
    if (!context) return 0;

    memset(&none, 0, sizeof none);
    line_for_the_picture(first, (i32)sizeof first, &none, 0, 0);
    hand_to_the_picture(first); /* the name must exist before the QML is read */
    pushed[0] = 0;

    log_line("face: handing the view %s", address);
    memset(&text, 0, sizeof text);
    memset(&url, 0, sizeof url);
    ((Make1)found[F_TEXT])(&text, (uptr)address);
    ((Make2)found[F_URL])(&url, &text, 0);
    ((Do1)found[F_SOURCE])(view, &url);
    ((Do0)found[F_URL_END])(&url);
    ((Do0)found[F_TEXT_END])(&text);
    status = ((Count0)found[F_VIEW_STATUS])(view);
    log_line("face: the view says its state is %d (%s)", status, status == VIEW_READY ? "ready" : "NOT ready: Qt's messages above say why");

    log_line("face: showing the view");
    ((Do0)found[F_SHOW])(view);
    began_at = os_ticks();
    if (!began_at) began_at = 1; /* nought means: not begun */
    log_line("face: shown; running Qt's event loop until the car ends the app");
    code = ((Run0)found[F_RUN])();
    log_line("face: the event loop ended with %d after %u s", code, (os_ticks() - began_at) / 1000);
    if (told && told->left) told->left(); /* before the view and the application object are taken down: what follows is the car's libraries again */
#if RIDGE_CE
    if (following) {
        touch_follow_stop();
        following = 0;
    }
    second_face_stop(); /* the second picture's part first: its decoder instance is let go before the first, which tells the library the end */
    if (reading) {
        pictures_stop(); /* the decoder let go before the program ends */
        reading = 0;
    }
#endif

    if (car) ((Answer1)found[F_CAR_REMOVE])(car, (uptr)&listener);
    ((Do0)found[F_VIEW_END])(view);
    view = context = NULL;
    log_line("face: the view is gone; ending the application object, which tells the car that the app ends");
    ((Do0)found[F_APP_END])(app);
    app = car = NULL;
    log_line("face: ended");
    return 1;
}
