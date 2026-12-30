/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* The attempt to show something on the car's screen, through the car's own interface.
 *
 * The program has no screen of its own on the unit (decision D-051): the one time it started
 * graphics of its own, the unit went down. But the car's interface shows things for the apps
 * it starts, when they ask: a number on the app's tile is one of them. The asking goes through
 * a library of the unit, QtVictoriaIF.dll, which every downloaded app has loaded through the
 * unit's own build of Qt, and which itself needs no Qt (read from the unit's files on
 * 2026-12-27, see the lab journal). This file does by hand what that build of Qt does for an
 * app when it starts:
 *
 *   QVICIFRoot::GetInstance()                    the one root object of the library
 *   root->Initialize(a, b, c, d, e)              the five words the car handed the program
 *   QVICIFBuiltInSystemUI::GetInstance()         the one object that talks to the car's interface
 *   ui->RequestBadgeIconCounter(n)               a number on the tile
 *   root->NotifyStartupComplete()                what a started app tells the car when it is up
 *   root->Finalize()                             and what it says when it ends (show_end)
 *
 * None of this has run on a unit before, and it cannot be tried anywhere but there. So:
 * the attempt is made only when the stick asks for it (RIDGE\show.txt), only by a start that has
 * nothing else to do, with all work done and on the stick (decision D-064); every step is
 * written to the log before it is taken, so that the log says which step was the last; and a
 * fault of the program's own ends the program and nothing else (os.c). The functions are found
 * by name when they are needed: if the library or a name is not there, nothing is called.
 *
 * What it does not do: it sets no callback and starts no event loop, so nothing the car says
 * back is listened to. That is left for when this much is known to work. */
#include "jobs.h"

typedef void *(*Instance)(void);
typedef i32 (*Initialize)(void *self, const char *a, const char *b, const char *c, const char *d, const char *e);
typedef void (*Plain)(void *self);
typedef i32 (*Number)(void *self, u32 number);

static char word[5][80];
static Plain ending;
static void *ending_root;

/* The words the car handed over, as plain text: split at spaces, with "" for an empty one.
 * Returns how many there are; more than five, or one too long to keep, gives 0. */
static i32 take_words(const wch *handed)
{
    i32 n = 0, i;
    while (*handed) {
        int quoted = 0;
        while (*handed == ' ') handed++;
        if (!*handed) break;
        if (n == 5) return 0;
        if (*handed == '"') {
            quoted = 1;
            handed++;
        }
        for (i = 0; *handed && (quoted ? *handed != '"' : *handed != ' '); handed++) {
            if (i >= (i32)sizeof word[0] - 1 || *handed < ' ' || *handed > '~') return 0;
            word[n][i++] = (char)*handed;
        }
        word[n][i] = 0;
        if (quoted && *handed == '"') handed++;
        n++;
    }
    return n;
}

/* 1 when every step was taken. The log says how each was answered. */
int show_run(const wch *handed)
{
    static const char *const names[6] = {
        "?GetInstance@QVICIFRoot@@SAPAV1@XZ",
        "?Initialize@QVICIFRoot@@QAA_NPBD0000@Z",
        "?NotifyStartupComplete@QVICIFRoot@@QAAXXZ",
        "?Finalize@QVICIFRoot@@QAAXXZ",
        "?GetInstance@QVICIFBuiltInSystemUI@@SAPAV1@XZ",
        "?RequestBadgeIconCounter@QVICIFBuiltInSystemUI@@QBA_NG@Z",
    };
    void *found[6], *library, *root, *ui;
    i32 n = take_words(handed ? handed : L""), i, answer;

    log_line("show: the car handed this program %d words", n);
    if (n != 5) {
        log_line("show: that is not the five words a started app is handed: nothing is tried");
        return 0;
    }
    log_line("show: loading QtVictoriaIF.dll, the library the car's own apps talk to the car through");
    library = rt_library(L"QtVictoriaIF.dll");
    if (!library) {
        log_line("show: the library is not there, or the system would not load it: nothing is tried");
        return 0;
    }
    for (i = 0; i < 6; i++) {
        found[i] = rt_symbol(library, names[i]);
        if (!found[i]) {
            log_line("show: the library has no %s: nothing is tried", names[i]);
            return 0;
        }
    }
    log_line("show: the library is loaded and has the six functions; asking for its root");
    root = ((Instance)found[0])();
    log_line("show: the root is %s", root ? "there" : "not there");
    if (!root) return 0;

    log_line("show: handing the root the five words (\"%s\" \"%s\" \"%s\" \"%s\" \"%s\")", word[0], word[1], word[2], word[3], word[4]);
    answer = ((Initialize)found[1])(root, word[0], word[1], word[2], word[3], word[4]) & 0xFF;
    log_line("show: the root answered %d", answer);
    if (!answer) {
        log_line("show: the root did not take the words: nothing more is tried");
        return 0;
    }

    log_line("show: asking for the object that talks to the car's interface");
    ui = ((Instance)found[4])();
    log_line("show: it is %s", ui ? "there" : "not there");
    if (!ui) return 0;

    for (i = 1; i <= 3; i++) {
        log_line("show: asking for the number %d on the tile", i);
        answer = ((Number)found[5])(ui, (u32)i) & 0xFF;
        log_line("show: answered %d", answer);
        os_sleep(1500);
    }

    log_line("show: telling the car that this app has started");
    ((Plain)found[2])(root);
    log_line("show: told");
    os_sleep(3000);

    log_line("show: asking for the number 9 on the tile");
    answer = ((Number)found[5])(ui, 9) & 0xFF;
    log_line("show: answered %d", answer);
    os_sleep(6000);

    ending = (Plain)found[3];
    ending_root = root;
    return 1;
}

/* The last step, taken by itself after the word about the attempt is on the stick: if it never
 * comes back, the stick still says that everything before it went through. */
void show_end(void)
{
    if (!ending || !ending_root) return;
    log_line("show: telling the root that this app ends");
    ending(ending_root);
    log_line("show: told; the attempt is over");
}
