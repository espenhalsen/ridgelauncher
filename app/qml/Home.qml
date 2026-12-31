// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Halsen Utvikling
//
// The page of a program that runs with no stick in the car (from version 0.10): what the driver
// sees of Ridge. Drawn by the car's own Qt inside main.qml, which hands it the same line of data.
// The design is design/prototype-0.10 (docs/design/README.md, "Version 0.10").
//
// The rules of this file, beside those of main.qml (only QtQuick 2.0; var and function; every
// colour, size and distance from the design system):
//   - In the car's large tile (its state 3): three pages, one at a time, in the area right of the
//     rail and below the car's own band. The first says where things stand in one word, one title
//     and one sentence, and which those are is the program's to say ("says"); the second has the
//     two switches; the third says what the program is.
//   - In the large view (state 5) the phone's picture lies over all of this. Until it does, one
//     sentence says what is waited for, and a button leaves the view.
//   - Everything that changes fades (the design system's rule on motion from this version): a
//     page gives way to another in T.duration.screen, a switch turns in T.duration.press. Nothing
//     slides, grows or turns, and nothing moves without a touch or a change in the car.
//   - What the program is told goes through Qt's log as one word after "RIDGE:", as in main.qml:
//     fullon, fulloff, mapon, mapoff (a switch; small letters only, since the program cuts a word
//     at the first sign that is none), again (a program that rests is to start again), large and
//     close (the large view), press (a press in the phone's picture).
import QtQuick 2.0
import "Tokens.js" as T

Item {
    id: home

    // What the program says, handed on by main.qml. Until that is there (the car's Qt may read this file's bindings before it has
    // set the property), a line that has every name this file asks for: nothing is shown for it.
    property var d: ({ version: "", shown: 0, state: 0, x: 0, y: 0, w: 0, h: 0, large: 0, says: 0, sdown: 0, sfull: 1, smap: 1,
                       sended: 0, sturn: 0, keep: 0, ksession: 0, kphase: 0, fout: 0, fshow: 0 })
    property var th: T.night
    property string page: "main"

    // The switches as the driver last set them here, until the program has heard the turn: a
    // segment turns at the touch and not half a second later. The program counts the turns it has
    // heard (sturn), and what it says from then on is what holds: a setting that could not be
    // written must not leave the page showing what does not hold.
    property int setFull: -1
    property int setMap: -1
    property int turnsHeard: 0
    // And a turn whose word the program never heard at all: the page lets its own value go two
    // beats after the touch (a beat is a tick of the picture's own, twice a second: main.qml),
    // and shows what the program says.
    property int beat: 0
    property int heldAt: -1
    onBeatChanged: {
        if (heldAt >= 0 && beat - heldAt >= 2) {
            setFull = -1;
            setMap = -1;
            heldAt = -1;
        }
    }
    function full() { return setFull >= 0 ? setFull : d.sfull; }
    function map() { return setMap >= 0 ? setMap : d.smap; }
    onDChanged: {
        if (d.sturn !== turnsHeard) {
            turnsHeard = d.sturn;
            setFull = -1;
            setMap = -1;
        }
        if (setFull === d.sfull) setFull = -1;
        if (setMap === d.smap) setMap = -1;
        // A phone that comes takes the driver back to the first page, as the design has it.
        if (d.state === 5 && page !== "main") page = "main";
    }

    // Which sentence the first page says: the program's own number (app/src/face.c).
    function label() {
        if (d.says === 2) return "Venter";
        if (d.says === 3 || d.says === 5) return "Av";
        if (d.says === 4) return "Stoppet";
        if (d.says === 6) return "Tilkoblet";
        if (d.says === 7) return "Venter";
        return "Ikke tilkoblet";
    }
    function labelColour() {
        if (d.says === 2 || d.says === 7) return th.warn;
        if (d.says === 4) return th.alert;
        if (d.says === 6) return th.ok;
        return th.inkSoft;
    }
    function labelFilled() { return d.says === 2 || d.says === 4 || d.says === 6 || d.says === 7; }
    function title() {
        if (d.says === 2) return "Ta kabelen ut og inn";
        if (d.says === 3) return "Ridge er slått av";
        if (d.says === 4) return "Ridge er satt på pause";
        if (d.says === 5) return d.sdown === 1 ? "Ridge venter til neste tur" : "Ridge kjenner ikke bilen";
        if (d.says === 6) return full() === 1 ? "CarPlay er klar" : "Telefonen er tilkoblet";
        if (d.says === 7) return "Minnepinnen står i";
        return "Koble til telefonen";
    }
    function sentence() {
        if (d.says === 2)
            return full() === 1 ? "Telefonen ble koblet til før Ridge var klar. Sett den inn igjen, så åpnes CarPlay i full høyde."
                                : "Sett telefonen inn igjen, så kommer kartet bak rattet.";
        if (d.says === 3) return "Slå på fullskjerm eller kart bak rattet i innstillingene.";
        if (d.says === 4) return "De to siste turene ble ikke avsluttet riktig. Bilen er som fra fabrikken til du starter Ridge igjen.";
        if (d.says === 5)
            return d.sdown === 1 ? "Noe i bilen var ikke slik Ridge kjenner det. Ridge gjør ikke mer på denne turen."
                                 : "Programvaren i bilen er en annen enn den Ridge er laget for. Ingenting er endret.";
        if (d.says === 6) return full() === 1 ? "Trykk for å åpne CarPlay i full høyde." : "Kartet står bak rattet. Fullskjerm er slått av.";
        if (d.says === 7) return "Ridge starter igjen når minnepinnen er tatt ut.";
        if (full() === 1 && map() === 1)
            return d.says === 1 ? "CarPlay åpnes i full høyde. Kartet bak rattet kommer fra andre gang du kobler til."
                                : "CarPlay åpnes i full høyde, og kartet kommer bak rattet.";
        if (full() === 1) return "CarPlay åpnes i full høyde. Kart bak rattet er slått av.";
        return d.says === 1 ? "Kartet bak rattet kommer fra andre gang du kobler til. Fullskjerm er slått av."
                            : "Kartet kommer bak rattet. Fullskjerm er slått av.";
    }
    // The second button of the first page, or none: what the driver can do about the sentence.
    function doing() {
        if (d.says === 4) return "Start igjen";
        if (d.says === 6 && full() === 1 && d.large === 1) return "Åpne CarPlay";
        return "";
    }

    // In the large view, until the phone's picture lies over it.
    function waitTitle() {
        if ((d.fout & 3) !== 0) return "Telefonbildet kan ikke vises";
        if (d.kphase === 4) return "Bilen har lånt skjermen";
        if (d.ksession >= 4) return "Venter på bildet fra telefonen";
        if (d.ksession >= 2) return "Kobler til telefonen";
        return "Koble til telefonen";
    }
    function waitSentence() {
        if ((d.fout & 3) !== 0) return "Noe i bilen stoppet tegningen sist. Lukk og bruk CarPlay i bilens eget vindu.";
        if (d.kphase === 4) return "CarPlay kommer tilbake når bilen er ferdig.";
        if (d.ksession >= 2) return "CarPlay åpnes her om et øyeblikk.";
        return "CarPlay åpnes her når telefonen er koblet til.";
    }

    // The phone draws for the program in the large view: a press that begins then is the phone's.
    function pressable() { return d.state === 5 && d.keep >= 6 && d.kphase === 3 && d.fshow === 1; }

    Item {
        id: stage
        visible: home.d.shown === 1 && home.d.w > 0 && home.d.h > 0
        x: home.d.x
        y: home.d.y
        width: home.d.w
        height: home.d.h
        clip: true

        Rectangle {
            anchors.fill: parent
            color: home.th.ground
        }

        // ---- the car's large tile ----
        Item {
            id: tile
            anchors.fill: parent
            visible: opacity > 0.01
            enabled: home.d.state === 3
            opacity: home.d.state === 3 ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: T.duration.screen; easing.type: Easing.OutQuad } }

            // The mark, where the car's own apps have theirs: at the head of the rail.
            Image {
                x: (T.layout.carTileRailW - width) / 2
                y: T.space.s6
                width: T.layout.carTileMark
                height: T.layout.carTileMark
                source: "appicon.png"
                smooth: true
            }

            Item {
                id: pages
                x: T.layout.carTileRailW + T.space.s6
                y: T.layout.carTileBandH + T.space.s6
                width: tile.width - x - T.space.s6
                height: tile.height - y - T.space.s6

                // ---- the first page: where things stand ----
                Item {
                    id: first
                    anchors.fill: parent
                    visible: opacity > 0.01
                    enabled: home.page === "main"
                    opacity: home.page === "main" ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: T.duration.screen; easing.type: Easing.OutQuad } }

                    Column {
                        width: first.width
                        spacing: T.space.s4

                        Row {
                            height: T.type.label.line
                            spacing: T.space.s3

                            Rectangle {
                                width: T.space.s4
                                height: T.space.s4
                                anchors.verticalCenter: parent.verticalCenter
                                color: home.labelFilled() ? home.labelColour() : "transparent"
                                border.width: T.border.strong
                                border.color: home.labelFilled() ? home.labelColour() : home.th.lineStrong
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: home.label()
                                color: home.labelColour()
                                font.pixelSize: T.type.label.size
                                font.bold: true
                                font.capitalization: Font.AllUppercase
                                font.letterSpacing: T.type.label.track
                            }
                        }

                        Text {
                            width: first.width
                            text: home.title()
                            color: home.th.ink
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            font.pixelSize: T.type.title.size
                            font.bold: true
                            font.letterSpacing: T.type.title.track
                            lineHeight: T.type.title.line
                            lineHeightMode: Text.FixedHeight
                        }

                        Text {
                            width: first.width
                            text: home.sentence()
                            color: home.th.inkSoft
                            wrapMode: Text.WordWrap
                            maximumLineCount: 4
                            font.pixelSize: T.type.body.size
                            lineHeight: T.type.body.line
                            lineHeightMode: Text.FixedHeight
                        }
                    }

                    // The buttons, at the foot: the settings always, and beside them what the driver
                    // can do about the sentence when there is such a thing.
                    Rectangle {
                        id: toSettings
                        x: 0
                        y: first.height - height
                        width: home.doing() === "" ? first.width : (first.width - T.space.s2) / 2
                        height: T.layout.touchMin
                        color: toSettingsTouch.pressed ? home.th.surfaceRaised : home.th.ground
                        border.width: T.border.strong
                        border.color: home.th.lineStrong
                        Behavior on color { ColorAnimation { duration: T.duration.press } }

                        Text {
                            anchors.centerIn: parent
                            text: "Innstillinger"
                            color: home.th.ink
                            font.pixelSize: T.type.body.size
                            font.bold: true
                        }

                        MouseArea {
                            id: toSettingsTouch
                            anchors.fill: parent
                            onClicked: home.page = "settings"
                        }
                    }

                    Rectangle {
                        visible: home.doing() !== ""
                        x: toSettings.width + T.space.s2
                        y: toSettings.y
                        width: first.width - x
                        height: T.layout.touchMin
                        color: doingTouch.pressed ? home.th.inkSoft : home.th.inverse
                        border.width: T.border.strong
                        border.color: home.th.inverse
                        Behavior on color { ColorAnimation { duration: T.duration.press } }

                        Text {
                            anchors.centerIn: parent
                            text: home.doing()
                            color: home.th.onInverse
                            font.pixelSize: T.type.body.size
                            font.bold: true
                        }

                        MouseArea {
                            id: doingTouch
                            anchors.fill: parent
                            onClicked: console.log(home.d.says === 4 ? "RIDGE:again" : "RIDGE:large")
                        }
                    }
                }

                // ---- the second page: the two switches ----
                Item {
                    id: second
                    anchors.fill: parent
                    visible: opacity > 0.01
                    enabled: home.page === "settings"
                    opacity: home.page === "settings" ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: T.duration.screen; easing.type: Easing.OutQuad } }

                    Rectangle {
                        id: switches
                        width: second.width
                        height: 2 * rowHeight
                        color: home.th.ground
                        border.width: T.border.width
                        border.color: home.th.lineStrong

                        property int rowHeight: T.layout.touchMin + 2 * T.space.s4

                        Repeater {
                            id: rows
                            model: [
                                { name: "Fullskjerm", about: "CarPlay i hele høyden.", word: "full" },
                                { name: "Kart bak rattet", about: "Telefonens kart i førerdisplayet.", word: "map" }
                            ]

                            // A row is given its width by name and not through "parent", as in main.qml.
                            Item {
                                id: row
                                x: 0
                                y: index * switches.rowHeight
                                width: switches.width
                                height: switches.rowHeight

                                property int on: modelData.word === "full" ? home.full() : home.map()
                                property bool endedByRidge: modelData.word === "map" && home.d.sended === 1 && home.map() === 0

                                Rectangle {
                                    visible: index > 0
                                    x: 1
                                    width: row.width - 2
                                    height: T.border.width
                                    color: home.th.line
                                }

                                Column {
                                    x: T.space.s6
                                    width: row.width - x - segments.width - 2 * T.space.s4
                                    anchors.verticalCenter: parent.verticalCenter

                                    Text {
                                        width: parent.width
                                        text: modelData.name
                                        color: home.th.ink
                                        elide: Text.ElideRight
                                        font.pixelSize: T.type.body.size
                                        font.bold: true
                                        lineHeight: T.type.body.line
                                        lineHeightMode: Text.FixedHeight
                                    }

                                    Text {
                                        width: parent.width
                                        text: row.endedByRidge ? "Slått av av Ridge. Slå på for å prøve igjen." : modelData.about
                                        color: row.endedByRidge ? home.th.warn : home.th.inkSoft
                                        wrapMode: Text.WordWrap
                                        maximumLineCount: 2
                                        font.pixelSize: T.type.small.size
                                        lineHeight: T.type.small.line
                                        lineHeightMode: Text.FixedHeight
                                    }
                                }

                                // The switch: two square segments, "Av" and "På"; the one that holds is filled.
                                Rectangle {
                                    id: segments
                                    x: row.width - width - T.space.s4
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 2 * segmentW + 3 * T.border.strong
                                    height: T.layout.touchMin
                                    color: home.th.lineStrong

                                    property int segmentW: T.layout.touchMin + T.space.s3

                                    Rectangle {
                                        x: T.border.strong
                                        y: T.border.strong
                                        width: segments.segmentW
                                        height: segments.height - 2 * T.border.strong
                                        color: row.on === 0 ? home.th.inverse : home.th.surface
                                        Behavior on color { ColorAnimation { duration: T.duration.press } }

                                        Text {
                                            anchors.centerIn: parent
                                            text: "Av"
                                            color: row.on === 0 ? home.th.onInverse : home.th.inkSoft
                                            font.pixelSize: T.type.label.size
                                            font.bold: true
                                            font.capitalization: Font.AllUppercase
                                            font.letterSpacing: T.type.label.track
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: {
                                                if (modelData.word === "full") home.setFull = 0; else home.setMap = 0;
                                                home.heldAt = home.beat;
                                                console.log("RIDGE:" + modelData.word + "off");
                                            }
                                        }
                                    }

                                    Rectangle {
                                        x: 2 * T.border.strong + segments.segmentW
                                        y: T.border.strong
                                        width: segments.segmentW
                                        height: segments.height - 2 * T.border.strong
                                        color: row.on === 1 ? home.th.inverse : home.th.surface
                                        Behavior on color { ColorAnimation { duration: T.duration.press } }

                                        Text {
                                            anchors.centerIn: parent
                                            text: "På"
                                            color: row.on === 1 ? home.th.onInverse : home.th.inkSoft
                                            font.pixelSize: T.type.label.size
                                            font.bold: true
                                            font.capitalization: Font.AllUppercase
                                            font.letterSpacing: T.type.label.track
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: {
                                                if (modelData.word === "full") home.setFull = 1; else home.setMap = 1;
                                                home.heldAt = home.beat;
                                                console.log("RIDGE:" + modelData.word + "on");
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Text {
                        y: switches.height + T.space.s4
                        width: second.width
                        text: "Gjelder fra neste gang telefonen kobles til."
                        color: home.th.inkMuted
                        wrapMode: Text.WordWrap
                        font.pixelSize: T.type.small.size
                        lineHeight: T.type.small.line
                        lineHeightMode: Text.FixedHeight
                    }

                    Rectangle {
                        id: toAbout
                        x: 0
                        y: second.height - height
                        width: (second.width - T.space.s2) / 2
                        height: T.layout.touchMin
                        color: toAboutTouch.pressed ? home.th.surfaceRaised : home.th.ground
                        border.width: T.border.strong
                        border.color: home.th.lineStrong
                        Behavior on color { ColorAnimation { duration: T.duration.press } }

                        Text {
                            anchors.centerIn: parent
                            text: "Om Ridge"
                            color: home.th.ink
                            font.pixelSize: T.type.body.size
                            font.bold: true
                        }

                        MouseArea {
                            id: toAboutTouch
                            anchors.fill: parent
                            onClicked: home.page = "about"
                        }
                    }

                    Rectangle {
                        x: toAbout.width + T.space.s2
                        y: toAbout.y
                        width: second.width - x
                        height: T.layout.touchMin
                        color: doneTouch.pressed ? home.th.inkSoft : home.th.inverse
                        border.width: T.border.strong
                        border.color: home.th.inverse
                        Behavior on color { ColorAnimation { duration: T.duration.press } }

                        Text {
                            anchors.centerIn: parent
                            text: "Ferdig"
                            color: home.th.onInverse
                            font.pixelSize: T.type.body.size
                            font.bold: true
                        }

                        MouseArea {
                            id: doneTouch
                            anchors.fill: parent
                            onClicked: home.page = "main"
                        }
                    }
                }

                // ---- the third page: what the program is ----
                Item {
                    id: third
                    anchors.fill: parent
                    visible: opacity > 0.01
                    enabled: home.page === "about"
                    opacity: home.page === "about" ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: T.duration.screen; easing.type: Easing.OutQuad } }

                    Rectangle {
                        id: facts
                        width: third.width
                        height: 4 * factHeight
                        color: home.th.ground
                        border.width: T.border.width
                        border.color: home.th.lineStrong

                        property int factHeight: T.type.body.line + 2 * T.space.s3

                        Repeater {
                            model: [
                                { term: "Navn", value: "Ridgelauncher" },
                                { term: "Utvikler", value: "Halsen Utvikling" },
                                { term: "Versjon", value: "" },
                                { term: "Lisens", value: "GPL-3.0" }
                            ]

                            Item {
                                id: fact
                                x: 0
                                y: index * facts.factHeight
                                width: facts.width
                                height: facts.factHeight

                                Rectangle {
                                    visible: index > 0
                                    x: 1
                                    width: fact.width - 2
                                    height: T.border.width
                                    color: home.th.line
                                }

                                Text {
                                    x: T.space.s6
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.term
                                    color: home.th.inkMuted
                                    font.pixelSize: T.type.label.size
                                    font.bold: true
                                    font.capitalization: Font.AllUppercase
                                    font.letterSpacing: T.type.label.track
                                }

                                Text {
                                    anchors.right: parent.right
                                    anchors.rightMargin: T.space.s6
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.value === "" ? home.d.version : modelData.value
                                    color: home.th.ink
                                    font.pixelSize: T.type.body.size
                                    font.bold: true
                                }
                            }
                        }
                    }

                    Text {
                        y: facts.height + T.space.s4
                        width: third.width
                        text: "Ridge er ikke laget av bilprodusenten eller telefonprodusenten, og er ikke tilknyttet dem."
                        color: home.th.inkSoft
                        wrapMode: Text.WordWrap
                        font.pixelSize: T.type.small.size
                        lineHeight: T.type.small.line
                        lineHeightMode: Text.FixedHeight
                    }

                    Rectangle {
                        x: 0
                        y: third.height - height
                        width: third.width
                        height: T.layout.touchMin
                        color: backTouch.pressed ? home.th.surfaceRaised : home.th.ground
                        border.width: T.border.strong
                        border.color: home.th.lineStrong
                        Behavior on color { ColorAnimation { duration: T.duration.press } }

                        Text {
                            anchors.centerIn: parent
                            text: "Tilbake"
                            color: home.th.ink
                            font.pixelSize: T.type.body.size
                            font.bold: true
                        }

                        MouseArea {
                            id: backTouch
                            anchors.fill: parent
                            onClicked: home.page = "settings"
                        }
                    }
                }
            }
        }

        // ---- the large view: what is waited for, until the phone's picture lies over it ----
        Item {
            id: large
            anchors.fill: parent
            visible: opacity > 0.01
            enabled: home.d.state === 5
            opacity: home.d.state === 5 ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: T.duration.screen; easing.type: Easing.OutQuad } }

            Column {
                x: T.space.s8
                width: large.width - 2 * T.space.s8
                anchors.verticalCenter: parent.verticalCenter
                spacing: T.space.s4

                Text {
                    width: parent.width
                    text: home.waitTitle()
                    color: home.th.ink
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    font.pixelSize: T.type.heading.size
                    font.bold: true
                    font.letterSpacing: T.type.heading.track
                    lineHeight: T.type.heading.line
                    lineHeightMode: Text.FixedHeight
                }

                Text {
                    width: parent.width
                    text: home.waitSentence()
                    color: home.th.inkSoft
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    font.pixelSize: T.type.body.size
                    lineHeight: T.type.body.line
                    lineHeightMode: Text.FixedHeight
                }
            }

            Rectangle {
                x: T.space.s6
                y: large.height - height - T.space.s6
                width: large.width - 2 * T.space.s6
                height: T.layout.touchMin
                color: closeTouch.pressed ? home.th.surfaceRaised : home.th.ground
                border.width: T.border.strong
                border.color: home.th.lineStrong
                Behavior on color { ColorAnimation { duration: T.duration.press } }

                Text {
                    anchors.centerIn: parent
                    text: "Lukk"
                    color: home.th.ink
                    font.pixelSize: T.type.body.size
                    font.bold: true
                }

                MouseArea {
                    id: closeTouch
                    anchors.fill: parent
                    onClicked: console.log("RIDGE:close")
                }
            }
        }

        // The phone's picture lies over all of this when the phone draws for the program. A press
        // that begins then is the phone's: the program is told that one began.
        MouseArea {
            visible: home.pressable()
            anchors.fill: parent
            onPressed: console.log("RIDGE:press")
        }
    }
}
