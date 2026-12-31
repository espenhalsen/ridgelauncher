// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Halsen Utvikling
//
// Where the work stands, drawn by the car's own Qt. The program hands this file to a view
// (app/src/face.c) and from then on one line of text, "ridgeData", whenever something changes:
// where the car lets the app draw, and what the work says about itself.
//
// The rules of this file:
//   - Only QtQuick 2.0 and nothing newer: the car's Qt is version 5.1.
//   - JavaScript as that Qt knows it: var and function, no let, no const, no arrows.
//   - The whole centre screen belongs to the root item, as with the car's own apps, and only the
//     area the car names is drawn in. Outside it nothing is drawn at all.
//   - Every colour, size and distance comes from the design system (Tokens.js is made from its
//     tokens when the program is built). Nothing moves by itself: the two timers below fetch what
//     to show, they animate nothing.
//   - What the program is told goes through Qt's log as one word after "RIDGE:".
//   - One thing can be touched, and only when the program offers it: a button that asks for the
//     large view (the car's page group view), and in that view a button that leaves it. (The page
//     of a program without a stick, Home.qml, has more: its own head says what.)
//   - In the large view a part of the ground can be left undrawn when the program says so
//     ("hole"): the free ground between the text and the button. Nothing is drawn there at all,
//     so that what the car has under an app's picture is seen; a line marks its edge.
//   - From version 0.8 the phone's own picture can stand in the large view. The program draws it
//     itself, over this picture, at the moment Qt has drawn the frame (app/src/picture.c): nothing
//     of it is drawn here. While the phone draws for the program, a press that begins in the large
//     view is told to the program with one word, and no more: where it was the car's phone
//     program knows by itself. Where the keeper of the phone picture stands is said in one
//     sentence, in the place of the note, while the large view is up.
//   - In the car's large tile (its state 3) the car itself draws the tile's two lines of text in
//     a band at the top, right of a rail at the left where its own apps have their mark (seen in
//     test T-0011, where the car's lines lay across this picture's title). The band is left to
//     the car: no title is drawn there, the mark stands in the rail, and the rest begins below.
import QtQuick 2.0
import "Tokens.js" as T

Item {
    id: root
    width: T.layout.screenW
    height: T.layout.screenH

    property var th: T.night
    property var d: read(ridgeData)
    property int beat: 0 // goes up at every tick below: the page of a program without a stick counts by it (Home.qml)
    property string seen: ""

    // The line from the program, as an object that always has every name.
    function read(text) {
        var all = { version: "", shown: 0, state: 0, x: 0, y: 0, w: 0, h: 0, large: 0, hole: 0, have: 0, phase: 0, files: 0,
                    failed: 0, kb: 0, seconds: 0, wait: 0, held: 0, age: 0, stick: 0, current: "",
                    keep: 0, kbuild: 0, ksession: 0, kword: 0, kowner: 0, kphase: 0, ksize: 0, ktw: 0, kth: 0, kdown: 0, kcalls: 0,
                    kfailed: 0, kpics: 0, kkeys: 0, klost: 0, kw: 0, kh: 0, khidden: 0, kring: 0, fdec: 0, fdrawn: 0, fout: 0, fshow: 0,
                    home: 0, says: 0, sfull: 1, smap: 1, sended: 0, sdown: 0, sturn: 0, hwork: 0 };
        var got, key;
        try {
            got = JSON.parse(text);
            for (key in got)
                all[key] = got[key];
        } catch (problem) {
        }
        return all;
    }

    // The phases of the work, by the program's own numbers (app/src/jobs.h).
    function running() { return d.have === 1 && d.phase >= 1 && d.phase <= 5; }
    function stale() { return running() && d.age >= 30; }

    function clock(seconds) {
        var s = seconds % 60;
        return Math.floor(seconds / 60) + ":" + (s < 10 ? "0" : "") + s;
    }

    function title() {
        if (stale()) return "Arbeidet svarer ikke";
        if (d.have !== 1 || d.phase === 0) return "Klar";
        if (d.phase === 1) return "Leser fra bilen";
        if (d.phase === 2) return "Koble til telefonen";
        if (d.phase === 3) return "Leser under telefonøkten";
        if (d.phase === 4) return "Ta ut telefonkabelen";
        if (d.phase === 5) return "Flytter til minnepinnen";
        if (d.phase === 6) return "Ferdig";
        if (d.phase === 8) return "Stoppet";
        return "Feil";
    }

    function stateWord() {
        if (stale()) return "Feil";
        if (d.have !== 1 || d.phase === 0 || d.phase === 2 || d.phase === 4) return "Venter";
        if (d.phase === 1 || d.phase === 3 || d.phase === 5) return "Kjører";
        if (d.phase === 6) return "Ferdig";
        if (d.phase === 8) return "Stoppet";
        return "Feil";
    }

    function stateColour() {
        var word = stateWord();
        if (word === "Kjører") return th.signalInk;
        if (word === "Ferdig") return th.ok;
        if (word === "Stoppet") return th.warn;
        if (word === "Feil") return th.alert;
        return th.inkMuted;
    }

    // The keeper of the phone picture (app/src/phone.c), when one is at work: its stage, where it stands, and what has come
    // of pictures. "keep" is the highest stage the stick allows; nought when there is no keeper.
    function keeperWords() {
        var stands = ["Hviler", "Telefonen kobles til", "Venter på skjermen", "Telefonen tegner for Ridge", "Bilen har lånt skjermen"];
        if (d.keep < 1) return "";
        if (d.kbuild < 0) return "Telefonbilde: bilens telefonprogram er en annen utgave enn den Ridge kjenner. Ingenting endres.";
        if (d.kdown === 1) return "Telefonbilde: noe i bilen var annerledes enn ventet. Ingenting mer endres.";
        // From stage 2 the keeper guards the car's own player against large pictures, and without that guard it tells no size and
        // asks for no screen: kring is 0 when the video ring was not found, 1 when it is read and not guarded, 2 when it is guarded.
        if (d.keep >= 2 && d.kbuild === 1 && d.kring === 0)
            return "Telefonbilde, trinn " + d.keep + ". Fant ikke videoringen i bilens telefonprogram. Ingenting endres.";
        if (d.keep >= 2 && d.kbuild === 1 && d.kring === 1)
            return "Telefonbilde, trinn " + d.keep + ". Vakten for bilens avspiller kom ikke på plass. Ingenting endres.";
        // A phone that was told the car's own size keeps it until it is plugged in anew: the keeper does not ask it for its screen.
        if (d.keep >= 2 && d.ksession >= 2 && d.kth > 0 && d.kth <= 480)
            return "Telefonbilde, trinn " + d.keep + ". Telefonen var koblet til før Ridge var klar. Ta ut kabelen og sett den inn igjen.";
        // What was left out stands first: the note has three lines, and what does not fit is cut off at its end.
        return "Telefonbilde, trinn " + d.keep + "." + leftOut() + " " + stands[d.kphase] + ". " + d.kpics + " bilder"
               + (d.kw > 0 ? " (" + d.kw + " × " + d.kh + ")" : "") + ", " + d.fdec + " dekodet, " + d.fdrawn + " tegnet.";
    }

    // A part that ended the program the last time it was called is left out by this start of it, and the sentence says which:
    // 1 the car's decoder, 2 the drawing of the picture, 4 the car's library for touches.
    function leftOut() {
        var parts = [];
        if (d.fout & 1) parts.push("dekoderen");
        if (d.fout & 2) parts.push("tegningen");
        if (d.fout & 4) parts.push("trykkene");
        if (parts.length === 0) return "";
        return " Utelatt fordi det stoppet Ridge sist: " + parts.join(", ") + ".";
    }

    // The phone draws for the program, and the stick allows presses to be handed on.
    function pressable() { return d.state === 5 && d.keep >= 6 && d.kphase === 3 && d.fshow === 1; }

    function note() {
        if (d.state === 5 && keeperWords() !== "") return keeperWords();
        if (stale()) return "Sist hørt for " + d.age + " s siden.";
        if (d.have !== 1 || d.phase === 0)
            return d.stick === 1 ? "Ingenting å gjøre med denne minnepinnen." : "Sett inn minnepinnen.";
        if (d.phase === 1 || d.phase === 5) return "La minnepinnen stå i.";
        if (d.phase === 2) return "Svar ja når bilen spør om telefonen. Venter i " + clock(d.wait) + " til.";
        if (d.phase === 3) return "La telefonen være koblet til.";
        if (d.phase === 4) return d.held + " filer venter på minnepinnen.";
        if (d.phase === 6) return d.held > 0 ? "Noe holdes igjen i bilen til neste gang." : "Du kan ta ut minnepinnen.";
        if (d.phase === 8) return "Det som ble skrevet, ligger på minnepinnen.";
        return "Se loggen på minnepinnen.";
    }

    // The word on the button, or none when there is nothing to touch: in the large tile (the
    // car's state 3) the large view can be asked for when the program offers it, and in the
    // large view (state 5) it can always be left.
    function button() {
        if (d.state === 5) return "Lukk";
        if (d.state === 3 && d.large === 1) return "Vis stort";
        return "";
    }

    // The part of the large view that is left undrawn when the program says so: the free ground
    // between the text and the button, a space in from each. Only in the large view (state 5),
    // and only where that ground is high enough to be worth looking through.
    function holeX() { return T.space.s6; }
    function holeY() { return column.y + column.height + T.space.s6; }
    function holeW() { return stage.width - 2 * T.space.s6; }
    function holeH() { return action.y - T.space.s6 - holeY(); }
    function holed() { return d.hole === 1 && d.state === 5 && holeH() >= T.layout.touchMin; }

    // The car's large tile: a rail at the left, and at the top a band that is the car's. The
    // button stands in the rail there, as the buttons of the car's own apps do.
    function banded() { return d.state === 3; }
    function left() { return banded() ? T.layout.carTileRailW + T.space.s6 : T.space.s6; }
    function top() { return banded() ? T.layout.carTileBandH + T.space.s3 : T.space.s6; }

    // A button at the foot of an area lower than the car's own largest view: the file being worked
    // on is left out and the note gets two lines, so that every readout still has its row.
    function cramped() { return button() !== "" && !banded() && d.h < T.layout.carViewH; }
    function tight() { return cramped() || banded(); }

    function readouts() {
        var written = d.kb < 10240 ? d.kb + " kB" : Math.floor(d.kb / 1024) + " MB";
        var all = [
            { term: "Filer", value: "" + d.files },
            { term: "Skrevet", value: written },
            { term: "Feil", value: "" + d.failed },
            { term: "Tid", value: clock(d.seconds + (running() && !stale() ? d.age : 0)) }
        ];
        // As many rows as the area has room for, and never fewer than two. What else the area
        // holds: the title and the state with the spaces around them, the file being worked on,
        // the note, and the button with the space above and below it.
        var title = banded() ? 0 : T.type.title.line + T.space.s3;
        var fixed = top() + title + T.type.label.line + T.space.s6 + T.space.s6;
        var current = cramped() ? 0 : T.type.label.line + T.space.s1 + T.type.small.line + T.space.s4;
        var words = (tight() ? 2 : 3) * T.type.body.line;
        var touched = button() !== "" && !banded() ? T.layout.touchMin + 2 * T.space.s6 : 0;
        var room = Math.floor((d.h - fixed - current - words - touched) / T.space.s16);
        return all.slice(0, Math.max(2, Math.min(all.length, room)));
    }

    // Tell the program once the picture for a new place or a new showing has been drawn.
    onDChanged: {
        var now = d.shown + ":" + d.state + ":" + d.x + ":" + d.y + ":" + d.w + ":" + d.h;
        if (now !== seen) {
            seen = now;
            if (d.shown === 1)
                drawn.restart();
        }
    }

    Timer {
        id: drawn
        interval: 60
        onTriggered: console.log("RIDGE:drawn")
    }

    Timer {
        interval: 500
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            root.beat = root.beat + 1;
            console.log("RIDGE:tick");
        }
    }

    Component.onCompleted: console.log("RIDGE:ready")

    // From version 0.10: with no stick in the car the program shows its own page (Home.qml), and
    // nothing of the picture below, which is the one for work that a stick asked for.
    Home {
        anchors.fill: parent
        visible: root.d.home === 1
        d: root.d
        th: root.th
        beat: root.beat
    }

    Item {
        id: stage
        visible: root.d.home !== 1 && root.d.shown === 1 && root.d.w > 0 && root.d.h > 0
        x: root.d.x
        y: root.d.y
        width: root.d.w
        height: root.d.h
        clip: true

        // The ground: the whole area, or, around a part that is left undrawn, four pieces of it
        // and a line at the part's edge.
        Rectangle {
            visible: !root.holed()
            anchors.fill: parent
            color: root.th.ground
        }
        Rectangle {
            visible: root.holed()
            width: stage.width
            height: root.holeY()
            color: root.th.ground
        }
        Rectangle {
            visible: root.holed()
            y: root.holeY() + root.holeH()
            width: stage.width
            height: stage.height - y
            color: root.th.ground
        }
        Rectangle {
            visible: root.holed()
            y: root.holeY()
            width: root.holeX()
            height: root.holeH()
            color: root.th.ground
        }
        Rectangle {
            visible: root.holed()
            x: root.holeX() + root.holeW()
            y: root.holeY()
            width: stage.width - x
            height: root.holeH()
            color: root.th.ground
        }
        Rectangle {
            id: hole
            visible: root.holed()
            x: root.holeX()
            y: root.holeY()
            width: root.holeW()
            height: root.holeH()
            color: root.holed() ? "transparent" : root.th.ground
            border.width: T.border.width
            border.color: root.th.lineStrong
        }

        // The mark, where the car's own apps have theirs: at the head of the rail.
        Image {
            visible: root.banded()
            x: (T.layout.carTileRailW - width) / 2
            y: T.space.s6
            width: T.layout.carTileMark
            height: T.layout.carTileMark
            source: "appicon.png"
            smooth: true
        }

        Column {
            id: column
            x: root.left()
            y: root.top()
            width: stage.width - root.left() - T.space.s6

            Text {
                visible: !root.banded()
                width: parent.width
                height: T.type.title.line
                text: root.title()
                color: root.th.ink
                elide: Text.ElideRight
                font.pixelSize: T.type.title.size
                font.bold: true
                font.letterSpacing: T.type.title.track
            }

            Item { visible: !root.banded(); width: 1; height: T.space.s3 }

            // A state is a word with a square mark: filled when it is known, hollow while waiting.
            Row {
                height: T.type.label.line
                spacing: T.space.s3

                Rectangle {
                    width: 14
                    height: 14
                    anchors.verticalCenter: parent.verticalCenter
                    color: root.stateWord() === "Venter" ? "transparent" : root.stateColour()
                    border.width: root.stateWord() === "Venter" ? T.border.strong : 0
                    border.color: root.stateColour()
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.stateWord()
                    color: root.stateColour()
                    font.pixelSize: T.type.label.size
                    font.bold: true
                    font.capitalization: Font.AllUppercase
                    font.letterSpacing: T.type.label.track
                }
            }

            Item { width: 1; height: T.space.s6 }

            // The readouts: a term on the left and its figure on the right, one row each.
            Rectangle {
                id: panel
                width: column.width
                height: rows.count * T.space.s16
                color: root.th.surface
                border.width: T.border.width
                border.color: root.th.lineStrong

                Repeater {
                    id: rows
                    model: root.readouts()

                    // A row is given its width by name and not through "parent": the car's Qt
                    // reads a row's bindings before the row has a parent, and said so twice at
                    // every start (test T-0011).
                    Item {
                        x: 0
                        y: index * T.space.s16
                        width: panel.width
                        height: T.space.s16

                        Rectangle {
                            visible: index > 0
                            x: 1
                            width: parent.width - 2
                            height: T.border.width
                            color: root.th.line
                        }

                        Text {
                            x: T.space.s6
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.term
                            color: root.th.inkMuted
                            font.pixelSize: T.type.label.size
                            font.bold: true
                            font.capitalization: Font.AllUppercase
                            font.letterSpacing: T.type.label.track
                        }

                        Text {
                            anchors.right: parent.right
                            anchors.rightMargin: T.space.s6
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.value
                            color: root.th.ink
                            font.pixelSize: T.type.readout.size
                            font.bold: true
                        }
                    }
                }
            }

            Item { width: 1; height: T.space.s6 }

            Text {
                visible: root.running() && root.d.current !== "" && !root.cramped()
                height: visible ? T.type.label.line + T.space.s1 : 0
                text: "Arbeider med"
                color: root.th.inkMuted
                font.pixelSize: T.type.label.size
                font.bold: true
                font.capitalization: Font.AllUppercase
                font.letterSpacing: T.type.label.track
            }

            Text {
                visible: root.running() && root.d.current !== "" && !root.cramped()
                width: parent.width
                height: visible ? T.type.small.line + T.space.s4 : 0
                text: root.d.current
                color: root.th.inkSoft
                elide: Text.ElideLeft
                font.pixelSize: T.type.small.size
            }

            Text {
                width: parent.width
                text: root.note()
                color: root.th.ink
                wrapMode: Text.WordWrap
                maximumLineCount: root.tight() ? 2 : 3
                font.pixelSize: T.type.body.size
                lineHeight: T.type.body.line
                lineHeightMode: Text.FixedHeight
            }
        }

        // The button: square and as high as a touch needs, at the foot of the area. In the car's
        // large tile it stands in the rail; elsewhere it is as wide as the column. It is an
        // outline, not a fill: showing more is not what this picture is for.
        Rectangle {
            id: action
            visible: root.button() !== ""
            x: root.banded() ? T.space.s3 : T.space.s6
            y: stage.height - height - T.space.s6
            width: root.banded() ? T.layout.carTileRailW - 2 * T.space.s3 : stage.width - 2 * T.space.s6
            height: T.layout.touchMin
            color: touch.pressed ? root.th.surfaceRaised : root.th.ground
            border.width: T.border.width
            border.color: root.th.lineStrong

            Text {
                anchors.centerIn: parent
                text: root.button()
                color: root.th.ink
                font.pixelSize: T.type.body.size
                font.bold: true
            }

            MouseArea {
                id: touch
                anchors.fill: parent
                onClicked: console.log(root.d.state === 5 ? "RIDGE:close" : "RIDGE:large")
            }
        }

        // The phone's picture lies over all of this when the phone draws for the program. A press that begins then is the
        // phone's: the program is told that one began.
        MouseArea {
            visible: root.pressable()
            anchors.fill: parent
            onPressed: console.log("RIDGE:press")
        }
    }
}
