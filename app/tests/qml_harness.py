# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Run the program's QML in a Qt on this PC, hand it lines of data, and say what it showed.

    python qml_harness.py MAIN.QML OUT_FOLDER STEPS.JSON [TYPE.TTF]

STEPS.JSON is a list of {"name": ..., "data": ...}: each "data" is handed to the QML as the
program hands it (the context property ridgeData), the picture is saved as OUT_FOLDER/NAME.png,
and what the QML wrote to Qt's log since the last step is noted. A step may also have "touch": the
text of something shown, which is then touched in its middle, as a finger on the screen would
(the result's "touched" says where, or is null when no such text is shown); or "at": [x, y], a
place in the window that is touched whatever is there. A step with "picture": false saves no
picture. The result is printed as JSON:

    {"status": 1, "errors": [], "qt": "5.15.2", "type": the family the letters are drawn with,
     "steps": {NAME: {"texts": [the texts of every visible text item, top to bottom],
                      "said": [what the QML wrote to Qt's log], "picture": PATH,
                      "boxes": [[x, y, width, height, "text" or "picture", its text or file name], ...],
                      "filled": [every rectangle shown: x, y, width, height, colour, colour of its border],
                      "fits": [for every text shown, how it sits in its room: see visible_fits],
                      "touched_things": [x, y, width, height] of every rectangle that takes a touch}}}

With TYPE.TTF the letters are drawn with that file's type and not with this PC's: a copy of the
car's own, where this PC has one, shows how wide every text is in the car.

The Qt here is newer than the car's (5.15 against 5.1), so this shows that the file is sound QML
and draws what it should; that it keeps to what the car's Qt knows is checked by reading the file
(tests/test_qml.py). Needs the Python package PyQt5. It runs without a screen.
"""
import json
import os
import site
import sys
import time

sys.path.append(site.getusersitepackages())
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
os.environ.setdefault("QT_QUICK_BACKEND", "software")
# Without a screen Qt reads its letters from files in a folder: this PC's own.
os.environ.setdefault("QT_QPA_FONTDIR", os.path.join(os.environ.get("WINDIR", r"C:\Windows"), "Fonts"))

from PyQt5.QtQml import QQmlProperty
from PyQt5.QtCore import QEvent, QPoint, QPointF, Qt, QUrl, qInstallMessageHandler, QT_VERSION_STR  # noqa: E402
from PyQt5.QtGui import QColor, QFont, QFontDatabase, QGuiApplication, QMouseEvent  # noqa: E402
from PyQt5.QtQuick import QQuickItem, QQuickView  # noqa: E402


def visible_texts(root) -> list:
    """The text of every text item that is shown, top to bottom and left to right.

    The items are found the way they are drawn, parent to child: what a repeater makes is a child
    of the item it is drawn in, not of the repeater.
    """
    found = []

    def walk(item) -> None:
        if not item.isVisible():
            return                      # and nothing below it is shown either
        if item.metaObject().className().startswith("QQuickText") and item.height() > 0:
            place = item.mapToScene(QPointF(0, 0))
            found.append((round(place.y()), round(place.x()), item.property("text")))
        for child in item.childItems():
            walk(child)

    walk(root)
    return [text for _, _, text in sorted(found)]


def visible_boxes(root) -> list:
    """Where everything that is shown lies in the window: [x, y, width, height, kind, text] for every
    text item and every picture, top to bottom. Kind is "text" or "picture"; a picture's text is its file's name."""
    found = []

    def walk(item) -> None:
        if not item.isVisible():
            return
        name = item.metaObject().className()
        if item.height() > 0 and item.width() > 0 and (name.startswith("QQuickText") or name.startswith("QQuickImage")):
            place = item.mapToScene(QPointF(0, 0))
            if name.startswith("QQuickText"):
                # What is drawn of a text is as wide as its letters, not as its item.
                width = min(item.width(), item.property("contentWidth") or item.width())
                left = place.x() + (item.width() - width if item.property("horizontalAlignment") == Qt.AlignRight else 0)
                found.append([round(left), round(place.y()), round(width), round(item.height()), "text", item.property("text")])
            else:
                # What is drawn of a picture is what the items above it let through: one that cuts off what lies outside
                # it ("clip") shows only the part inside it. (The flags are one picture, a row of them, shown one at a time.)
                source = item.property("source").toString().rsplit("/", 1)[-1]
                left, top, right, bottom = place.x(), place.y(), place.x() + item.width(), place.y() + item.height()
                above = item.parentItem()
                while above is not None:
                    if above.property("clip"):
                        corner = above.mapToScene(QPointF(0, 0))
                        left, top = max(left, corner.x()), max(top, corner.y())
                        right, bottom = min(right, corner.x() + above.width()), min(bottom, corner.y() + above.height())
                    above = above.parentItem()
                if right > left and bottom > top:
                    found.append([round(left), round(top), round(right - left), round(bottom - top), "picture", source,
                                  round(left - place.x()), round(top - place.y())])   # and which part of the picture it is
        for child in item.childItems():
            walk(child)

    walk(root)
    return sorted(found, key=lambda box: (box[1], box[0]))


def visible_fills(root) -> list:
    """Every rectangle that is shown, in the order it is drawn: [x, y, width, height, colour, colour of its border].
    A colour is written with how see-through it is first, as Qt writes it: #00000000 draws nothing (and is what the
    border of a rectangle that was given none says)."""
    found = []

    def walk(item) -> None:
        if not item.isVisible():
            return
        if item.metaObject().className().startswith("QQuickRectangle") and item.width() > 0 and item.height() > 0:
            place = item.mapToScene(QPointF(0, 0))
            border = QQmlProperty(item, "border.color").read()
            found.append([round(place.x()), round(place.y()), round(item.width()), round(item.height()),
                          item.property("color").name(QColor.HexArgb), border.name(QColor.HexArgb) if border is not None else "#00000000"])
        for child in item.childItems():
            walk(child)

    walk(root)
    return found


def visible_fits(root) -> list:
    """How every text that is shown sits in its room: {"text", "x", "y", "w", "h": what is drawn of it, "iw": how wide
    its item is (wider than what is drawn where the item was given a width), "lines", "cut": the item says that not all
    of it is shown, "wraps", "room": [x, y, w, h] of the rectangle it stands in when its parent is one (a button, a
    segment of a switch, a cell), or null}."""
    found = []

    def walk(item) -> None:
        if not item.isVisible():
            return
        if item.metaObject().className().startswith("QQuickText") and item.height() > 0:
            place = item.mapToScene(QPointF(0, 0))
            wide = item.property("contentWidth") or 0
            high = item.property("contentHeight") or 0
            left = place.x()
            if item.property("horizontalAlignment") == Qt.AlignHCenter:
                left += (item.width() - wide) / 2
            elif item.property("horizontalAlignment") == Qt.AlignRight:
                left += item.width() - wide
            room, above = None, item.parentItem()
            while above is not None and above.metaObject().className().startswith(("QQuickRow", "QQuickColumn")):
                above = above.parentItem()          # a row or a column is as large as what stands in it: the room is what holds it
            if above is not None and above.metaObject().className().startswith("QQuickRectangle"):
                corner = above.mapToScene(QPointF(0, 0))
                room = [round(corner.x()), round(corner.y()), round(above.width()), round(above.height())]
            found.append({"text": item.property("text"), "x": round(left, 1), "y": round(place.y(), 1), "w": round(wide, 1),
                          "h": round(high, 1), "iw": round(item.width(), 1), "lines": int(item.property("lineCount") or 0),
                          "cut": bool(item.property("truncated")),
                          "wraps": int(item.property("wrapMode") or 0) != 0, "room": room})
        for child in item.childItems():
            walk(child)

    walk(root)
    return found


def touched_things(root) -> list:
    """[x, y, width, height] of every rectangle that is shown and takes a touch: one with an area for touches laid over
    the whole of it."""
    found = []

    def walk(item) -> None:
        if not item.isVisible() or not item.isEnabled():
            return
        if item.metaObject().className().startswith("QQuickRectangle") and item.width() > 0 and item.height() > 0:
            if any(child.metaObject().className().startswith("QQuickMouseArea") and child.isVisible() for child in item.childItems()):
                place = item.mapToScene(QPointF(0, 0))
                found.append([round(place.x()), round(place.y()), round(item.width()), round(item.height())])
        for child in item.childItems():
            walk(child)

    walk(root)
    return found


def middle_of(root, text):
    """The middle of the shown text item with this text, in the window, or None."""
    found = []

    def walk(item) -> None:
        if not item.isVisible():
            return
        if item.metaObject().className().startswith("QQuickText") and item.height() > 0 and item.property("text") == text:
            found.append(item.mapToScene(QPointF(item.width() / 2, item.height() / 2)))
        for child in item.childItems():
            walk(child)

    walk(root)
    return found[0] if found else None


def touch(app, view, where) -> None:
    """A press and a release of the first button at one place in the window."""
    place = QPoint(round(where.x()), round(where.y()))
    for kind, held in ((QEvent.MouseButtonPress, Qt.LeftButton), (QEvent.MouseButtonRelease, Qt.NoButton)):
        app.sendEvent(view, QMouseEvent(kind, QPointF(place), QPointF(place), QPointF(place), Qt.LeftButton, held, Qt.NoModifier))
        app.processEvents()


def picture_of(app, view, path) -> bool:
    """Save what the QML draws as a picture. (Asked of the root item, which draws itself anew for it: without a screen
    this Qt has no window to take a picture of, and gave an empty one.) The ground behind the root item is not in it."""
    taken = view.rootObject().grabToImage()
    until = time.monotonic() + 3.0
    while taken is not None and taken.image().isNull() and time.monotonic() < until:
        app.processEvents()
        time.sleep(0.005)
    return taken is not None and not taken.image().isNull() and taken.image().save(path)


def main(argv: list) -> int:
    qml, out, steps_file = argv[:3]
    steps = json.loads(open(steps_file, encoding="utf-8").read())
    said: list = []
    qInstallMessageHandler(lambda kind, where, text: said.append([int(kind), text]))
    app = QGuiApplication([])
    family = "Segoe UI"                 # the design system's sans on a PC; on the unit it is the car's own
    if len(argv) > 3:
        families = QFontDatabase.applicationFontFamilies(QFontDatabase.addApplicationFont(argv[3]))
        if not families:
            sys.stderr.write("the type file could not be read: " + argv[3] + "\n")
            return 1
        family = families[0]
    app.setFont(QFont(family))
    view = QQuickView()
    view.setColor(QColor(0, 0, 0))
    context = view.rootContext()
    context.setContextProperty("ridgeData", "{}")
    view.setSource(QUrl.fromLocalFile(qml))
    result = {"status": int(view.status()), "errors": [error.toString() for error in view.errors()], "qt": QT_VERSION_STR,
              "type": family, "steps": {}}
    if view.status() == QQuickView.Ready:
        view.show()
        for step in steps:
            before = len(said)
            context.setContextProperty("ridgeData", step["data"])
            until = time.monotonic() + step.get("ms", 250) / 1000.0
            while time.monotonic() < until:
                app.processEvents()
                time.sleep(0.005)
            touched = None
            if "touch" in step or "at" in step:
                where = QPointF(*step["at"]) if "at" in step else middle_of(view.rootObject(), step["touch"])
                if where is not None:
                    touched = [round(where.x()), round(where.y())]
                    touch(app, view, where)
                    until = time.monotonic() + step.get("after_ms", 100) / 1000.0
                    while time.monotonic() < until:
                        app.processEvents()
                        time.sleep(0.005)
            picture = None
            if step.get("picture", True):
                picture = os.path.join(out, step["name"] + ".png")
                if not picture_of(app, view, picture):
                    picture = None
            result["steps"][step["name"]] = {"texts": visible_texts(view.rootObject()), "said": said[before:], "picture": picture,
                                             "touched": touched, "boxes": visible_boxes(view.rootObject()),
                                             "filled": visible_fills(view.rootObject()), "fits": visible_fits(view.rootObject()),
                                             "touched_things": touched_things(view.rootObject())}
    result["said_at_start"] = said[:8]
    sys.stdout.write(json.dumps(result) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
