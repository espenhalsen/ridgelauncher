// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Halsen Utvikling
//
// The page of a program that runs with no stick in the car (from version 0.10): what the driver
// sees of Ridge. Drawn by the car's own Qt inside main.qml, which hands it the same line of data.
// The design is design/prototype-0.10 (docs/design/README.md, "Version 0.10" and "Version 1.0").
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
//     close (the large view), press (a press in the phone's picture), and from version 1.0 "lang"
//     with the two letters of a language (the driver chose it).
//   - From version 1.0 no text is written in this file. Every text comes from the language files
//     (app/lang; Texts.js is made from them when the program is built) and is asked for by its
//     key: tr("title.connect"). The driver chooses the language with a button at the foot of the
//     rail on the first page: the flag of the language that holds and its code. A touch opens a
//     list upward, one cell for each language the program carries, with its flag and its own
//     name; a touch on a cell makes that language hold, a touch beside the list closes it. A flag
//     is a picture of a thing in the world, as the phone's picture is: it has its own colours and
//     comes from the one picture the build draws them into (flags.png, side by side in the order
//     of the list), in a thin frame, and never without the language's name or code beside it.
import QtQuick 2.0
import "Tokens.js" as T
import "Texts.js" as L

Item {
    id: home

    // What the program says, handed on by main.qml as "line". Until that is there, a line that has every name this file
    // asks for: nothing is shown for it. (The car's Qt reads this file's bindings before main.qml's own line is there, and
    // in version 0.10, where the line was handed straight into "d", this file's handler asked a line that was not there
    // for a name, once at every start: test T-0023. So "d" is never without a line.)
    property var line
    property var d: line ? line : blank()
    function blank() {
        return { version: "", shown: 0, state: 0, x: 0, y: 0, w: 0, h: 0, large: 0, says: 0, sdown: 0, sfull: 1, smap: 1,
                 sended: 0, sturn: 0, slang: "en", keep: 0, ksession: 0, kphase: 0, fout: 0, fshow: 0 };
    }
    property var th: T.night
    property string page: "main"
    onPageChanged: listOpen = false

    // Said once, into the log, for a later version that might follow the car's own language: what the car's Qt says its
    // language is. (The unit's own system says English in a car whose screens are Norwegian; whether the car's Qt is told
    // more is not known. A line that is no word for the program goes to the program's log as it is: app/src/face.c.)
    Component.onCompleted: {
        var said = "not asked";
        try {
            said = Qt.locale().name;
        } catch (problem) {
            said = "not to be asked";
        }
        console.log("the page's Qt says its language is " + said);
    }

    // The language (from version 1.0). The program says which one holds ("slang": the two letters of a language file). One
    // that the driver has just chosen here holds on the page at once, until the program says the same; and for two beats
    // where the program never heard the word, after which the page shows what the program says, as with a switch.
    property string setLang: ""
    property int langHeldAt: -1
    property bool listOpen: false
    function lang() {
        var id = setLang !== "" ? setLang : d.slang;
        return L.texts[id] !== undefined ? id : L.languages[0].id;
    }
    function language() {
        var id = lang(), i;
        for (i = 0; i < L.languages.length; i++)
            if (L.languages[i].id === id) return L.languages[i];
        return L.languages[0];
    }
    // A text by its key, in the language that holds; in the first language where that one has none.
    function tr(key) {
        var text = L.texts[lang()][key];
        return text !== undefined ? text : L.texts[L.languages[0].id][key];
    }
    function choose(id) {
        listOpen = false;
        if (id === lang()) return;
        setLang = id;
        langHeldAt = beat;
        console.log("RIDGE:lang" + id);
    }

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
        if (langHeldAt >= 0 && beat - langHeldAt >= 2) {
            setLang = "";
            langHeldAt = -1;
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
        if (setLang !== "" && setLang === d.slang) {
            setLang = "";
            langHeldAt = -1;
        }
        // A phone that comes takes the driver back to the first page, as the design has it.
        if (d.state === 5 && page !== "main") page = "main";
        // And the list of languages is open only in the large tile.
        if (d.state !== 3 && listOpen) listOpen = false;
    }

    // Which sentence the first page says: the program's own number (app/src/face.c).
    function label() {
        if (d.says === 2) return tr("state.waiting");
        if (d.says === 3 || d.says === 5) return tr("state.off");
        if (d.says === 4) return tr("state.stopped");
        if (d.says === 6) return tr("state.connected");
        if (d.says === 7) return tr("state.waiting");
        return tr("state.not_connected");
    }
    function labelColour() {
        if (d.says === 2 || d.says === 7) return th.warn;
        if (d.says === 4) return th.alert;
        if (d.says === 6) return th.ok;
        return th.inkSoft;
    }
    function labelFilled() { return d.says === 2 || d.says === 4 || d.says === 6 || d.says === 7; }
    function title() {
        if (d.says === 2) return tr("title.cable");
        if (d.says === 3) return tr("title.off");
        if (d.says === 4) return tr("title.paused");
        if (d.says === 5) return d.sdown === 1 ? tr("title.next_drive") : tr("title.unknown_car");
        if (d.says === 6) return full() === 1 ? tr("title.ready") : tr("title.phone_connected");
        if (d.says === 7) return tr("title.stick");
        return tr("title.connect");
    }
    function sentence() {
        if (d.says === 2) return full() === 1 ? tr("text.cable_full") : tr("text.cable_map");
        if (d.says === 3) return tr("text.off");
        if (d.says === 4) return tr("text.paused");
        if (d.says === 5) return d.sdown === 1 ? tr("text.next_drive") : tr("text.unknown_car");
        if (d.says === 6) return full() === 1 ? tr("text.ready") : tr("text.map_only_connected");
        if (d.says === 7) return tr("text.stick");
        if (full() === 1 && map() === 1) return d.says === 1 ? tr("text.connect_both_first") : tr("text.connect_both");
        if (full() === 1) return tr("text.connect_full");
        return d.says === 1 ? tr("text.connect_map_first") : tr("text.connect_map");
    }
    // The second button of the first page, or none: what the driver can do about the sentence.
    function doing() {
        if (d.says === 4) return tr("button.start_again");
        if (d.says === 6 && full() === 1 && d.large === 1) return tr("button.open_carplay");
        return "";
    }

    // In the large view, until the phone's picture lies over it.
    function waitTitle() {
        if ((d.fout & 3) !== 0) return tr("wait.title.no_picture");
        if (d.kphase === 4) return tr("wait.title.borrowed");
        if (d.ksession >= 4) return tr("wait.title.picture");
        if (d.ksession >= 2) return tr("wait.title.connecting");
        return tr("title.connect");
    }
    function waitSentence() {
        if ((d.fout & 3) !== 0) return tr("wait.text.no_picture");
        if (d.kphase === 4) return tr("wait.text.borrowed");
        if (d.ksession >= 2) return tr("wait.text.connecting");
        return tr("wait.text.connect");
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
                            text: home.tr("button.settings")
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
                            // (The keys of the texts, and not the texts: a list that is made anew at every line the
                            // program hands over would make its rows anew twice a second.)
                            model: [
                                { name: "settings.full.name", about: "settings.full.about", word: "full" },
                                { name: "settings.map.name", about: "settings.map.about", word: "map" }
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
                                        text: home.tr(modelData.name)
                                        color: home.th.ink
                                        elide: Text.ElideRight
                                        font.pixelSize: T.type.body.size
                                        font.bold: true
                                        lineHeight: T.type.body.line
                                        lineHeightMode: Text.FixedHeight
                                    }

                                    Text {
                                        width: parent.width
                                        text: row.endedByRidge ? home.tr("settings.ended_by_ridge") : home.tr(modelData.about)
                                        color: row.endedByRidge ? home.th.warn : home.th.inkSoft
                                        wrapMode: Text.WordWrap
                                        maximumLineCount: 2
                                        font.pixelSize: T.type.small.size
                                        lineHeight: T.type.small.line
                                        lineHeightMode: Text.FixedHeight
                                    }
                                }

                                // The switch: two square segments, off and on; the one that holds is filled.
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
                                            text: home.tr("settings.off")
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
                                            text: home.tr("settings.on")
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
                        text: home.tr("settings.applies")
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
                            text: home.tr("button.about")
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
                            text: home.tr("button.done")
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
                                { term: "about.name", value: "Ridgelauncher" },
                                { term: "about.developer", value: "Halsen Utvikling" },
                                { term: "about.version", value: "" },
                                { term: "about.licence", value: "GPL-3.0" }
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
                                    text: home.tr(modelData.term)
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
                        text: home.tr("about.disclaimer")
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
                            text: home.tr("button.back")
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

            // ---- the language (from version 1.0) ----
            // The button: at the foot of the rail, on a line with the buttons of the first page, and shown with that page.
            Rectangle {
                id: toLanguage
                x: T.space.s6
                y: tile.height - height - T.space.s6
                width: T.layout.carTileRailW - 2 * T.space.s6
                height: T.layout.touchMin
                visible: opacity > 0.01
                enabled: home.page === "main"
                opacity: home.page === "main" ? 1 : 0
                color: toLanguageTouch.pressed || home.listOpen ? home.th.surfaceRaised : home.th.ground
                border.width: T.border.strong
                border.color: home.th.lineStrong
                Behavior on opacity { NumberAnimation { duration: T.duration.screen; easing.type: Easing.OutQuad } }
                Behavior on color { ColorAnimation { duration: T.duration.press } }

                Row {
                    anchors.centerIn: parent
                    spacing: T.space.s2

                    // The flag of the language that holds, in its frame: one step of the frame's colour shows all round it.
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: T.layout.flagW + 2 * T.border.width
                        height: T.layout.flagH + 2 * T.border.width
                        color: home.th.lineStrong

                        Item {
                            x: T.border.width
                            y: T.border.width
                            width: T.layout.flagW
                            height: T.layout.flagH
                            clip: true

                            Image {
                                x: -home.language().flag * T.layout.flagW
                                source: "flags.png"
                                smooth: false
                            }
                        }
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: home.language().code
                        color: home.th.ink
                        font.pixelSize: T.type.label.size
                        font.bold: true
                        font.capitalization: Font.AllUppercase
                        font.letterSpacing: T.type.label.track
                    }
                }

                MouseArea {
                    id: toLanguageTouch
                    anchors.fill: parent
                    onClicked: home.listOpen = !home.listOpen
                }
            }

            // The list: it opens upward from the button and lies over the page, under the band the car writes in. As many
            // rows as there is room for between the band and the button, and as many columns as the languages need.
            Item {
                id: chooser
                anchors.fill: parent
                visible: opacity > 0.01
                enabled: home.listOpen && home.page === "main"
                opacity: home.listOpen && home.page === "main" ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: T.duration.screen; easing.type: Easing.OutQuad } }

                // A touch beside the list closes it, and is nothing else's.
                MouseArea {
                    anchors.fill: parent
                    onClicked: home.listOpen = false
                }

                // (Each of its own measures is asked for by the list's name: a name alone would be looked for among the
                // names of the file's items first, and the rows of the switches have one of their own.)
                Rectangle {
                    id: langList
                    x: toLanguage.x
                    y: toLanguage.y - T.space.s2 - height
                    width: langList.across * T.layout.langCellW + 2 * T.border.strong
                    height: langList.down * T.layout.touchMin + 2 * T.border.strong
                    color: home.th.surface
                    border.width: T.border.strong
                    border.color: home.th.lineStrong

                    property int room: toLanguage.y - 2 * T.space.s2 - T.layout.carTileBandH - 2 * T.border.strong
                    property int most: Math.max(1, Math.floor(langList.room / T.layout.touchMin))
                    // (Each divides by one at the least: the car's Qt gives the bindings of a file their first value in
                    // the opposite order of their making, so "down" is first asked for while "across" is still nought.)
                    property int across: Math.ceil(L.languages.length / Math.max(1, langList.most))
                    property int down: Math.ceil(L.languages.length / Math.max(1, langList.across))

                    Repeater {
                        model: L.languages

                        // A cell is placed by the list's own name and not through "parent", as the rows of the switches are.
                        // The languages run down the first column and then down the next.
                        Rectangle {
                            id: cell
                            x: T.border.strong + Math.floor(index / Math.max(1, langList.down)) * T.layout.langCellW
                            y: T.border.strong + (index % Math.max(1, langList.down)) * T.layout.touchMin
                            width: T.layout.langCellW
                            height: T.layout.touchMin
                            color: cell.holds ? home.th.inverse : (cellTouch.pressed ? home.th.surfaceRaised : home.th.surface)
                            Behavior on color { ColorAnimation { duration: T.duration.press } }

                            property bool holds: modelData.id === home.lang()

                            Rectangle {
                                visible: index % langList.down > 0
                                width: cell.width
                                height: T.border.width
                                color: home.th.line
                            }

                            Rectangle {
                                visible: index >= langList.down
                                width: T.border.width
                                height: cell.height
                                color: home.th.line
                            }

                            Rectangle {
                                id: flag
                                x: T.space.s4
                                anchors.verticalCenter: parent.verticalCenter
                                width: T.layout.flagW + 2 * T.border.width
                                height: T.layout.flagH + 2 * T.border.width
                                color: home.th.lineStrong

                                Item {
                                    x: T.border.width
                                    y: T.border.width
                                    width: T.layout.flagW
                                    height: T.layout.flagH
                                    clip: true

                                    Image {
                                        x: -modelData.flag * T.layout.flagW
                                        source: "flags.png"
                                        smooth: false
                                    }
                                }
                            }

                            Text {
                                x: flag.x + flag.width + T.space.s4
                                width: cell.width - x - T.space.s3
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.name
                                color: cell.holds ? home.th.onInverse : home.th.ink
                                elide: Text.ElideRight
                                font.pixelSize: T.type.body.size
                                font.bold: true
                            }

                            MouseArea {
                                id: cellTouch
                                anchors.fill: parent
                                onClicked: home.choose(modelData.id)
                            }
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
                    text: home.tr("button.close")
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
