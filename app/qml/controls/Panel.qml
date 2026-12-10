// SPDX-License-Identifier: GPL-3.0-or-later
// A floating surface for toolbars. Clicks on it never reach what lies below. With `movable`, a
// grip on its left drags it: inside its window, or the whole window when `movesWindow` (a
// toolbar that is its own window, moved by the desktop so it works on Wayland too).
import QtQuick
import Daylayer

Rectangle {
    id: panel

    default property alias content: inner.data
    property bool movable: false
    property bool movesWindow: false
    readonly property bool dragging: dragArea.drag.active

    width: grip.width + inner.childrenRect.width + 2 * Tokens.padSmall
    height: inner.childrenRect.height + 2 * Tokens.padSmall
    radius: Tokens.radiusCard
    color: Tokens.surface
    border.color: Tokens.border

    MouseArea {
        anchors.fill: parent
    }
    Item {
        id: grip

        visible: panel.movable
        width: visible ? 18 : 0
        height: parent.height
        Accessible.role: Accessible.Grip
        Accessible.name: qsTr("Move the toolbar")

        Column {
            anchors.centerIn: parent
            spacing: 3

            Repeater {
                model: 3

                Rectangle {
                    width: 8
                    height: 2
                    radius: 1
                    color: Tokens.muted
                }
            }
        }
        MouseArea {
            id: dragArea

            anchors.fill: parent
            cursorShape: Qt.SizeAllCursor
            drag.target: panel.movesWindow ? undefined : panel
            drag.minimumX: 0
            drag.minimumY: 0
            drag.maximumX: panel.parent ? panel.parent.width - panel.width : 0
            drag.maximumY: panel.parent ? panel.parent.height - panel.height : 0
            onPressed: {
                if (panel.movesWindow) {
                    panel.Window.window.startSystemMove();
                } else {
                    // Dragging sets x and y from C++, which keeps any position binding alive;
                    // assigning them here ends the binding so the panel stays where it is put.
                    panel.x = panel.x;
                    panel.y = panel.y;
                }
            }
        }
    }
    Item {
        id: inner

        x: grip.width + Tokens.padSmall
        y: Tokens.padSmall
        width: childrenRect.width
        height: childrenRect.height
    }
}
