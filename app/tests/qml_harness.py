# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Halsen Utvikling
"""Run the program's QML in a Qt on this PC, hand it lines of data, and say what it showed.

    python qml_harness.py MAIN.QML OUT_FOLDER STEPS.JSON

STEPS.JSON is a list of {"name": ..., "data": ...}: each "data" is handed to the QML as the
program hands it (the context property ridgeData), the picture is saved as OUT_FOLDER/NAME.png,
and what the QML wrote to Qt's log since the last step is noted. A step may also have "touch": the
text of something shown, which is then touched in its middle, as a finger on the screen would
(the result's "touched" says where, or is null when no such text is shown). The result is printed
as JSON:

    {"status": 1, "errors": [], "qt": "5.15.2",
     "steps": {NAME: {"texts": [the texts of every visible text item, top to bottom],
                      "said": [what the QML wrote to Qt's log], "picture": PATH,
                      "boxes": [[x, y, width, height, "text" or "picture", its text or file name], ...]}}}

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
from PyQt5.QtGui import QColor, QFont, QGuiApplication, QMouseEvent  # noqa: E402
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
                source = item.property("source").toString().rsplit("/", 1)[-1]
                found.append([round(place.x()), round(place.y()), round(item.width()), round(item.height()), "picture", source])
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


def main(argv: list) -> int:
    qml, out, steps_file = argv
    steps = json.loads(open(steps_file, encoding="utf-8").read())
    said: list = []
    qInstallMessageHandler(lambda kind, where, text: said.append([int(kind), text]))
    app = QGuiApplication([])
    app.setFont(QFont("Segoe UI"))      # the design system's sans on a PC; on the unit it is the car's own
    view = QQuickView()
    view.setColor(QColor(0, 0, 0))
    context = view.rootContext()
    context.setContextProperty("ridgeData", "{}")
    view.setSource(QUrl.fromLocalFile(qml))
    result = {"status": int(view.status()), "errors": [error.toString() for error in view.errors()], "qt": QT_VERSION_STR,
              "steps": {}}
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
            if "touch" in step:
                where = middle_of(view.rootObject(), step["touch"])
                if where is not None:
                    touched = [round(where.x()), round(where.y())]
                    touch(app, view, where)
                    until = time.monotonic() + 0.1
                    while time.monotonic() < until:
                        app.processEvents()
                        time.sleep(0.005)
            picture = os.path.join(out, step["name"] + ".png")
            view.grabWindow().save(picture)
            result["steps"][step["name"]] = {"texts": visible_texts(view.rootObject()), "said": said[before:], "picture": picture,
                                             "touched": touched, "boxes": visible_boxes(view.rootObject()),
                                             "filled": visible_fills(view.rootObject())}
    result["said_at_start"] = said[:8]
    sys.stdout.write(json.dumps(result) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
