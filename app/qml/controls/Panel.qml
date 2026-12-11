// SPDX-License-Identifier: GPL-3.0-or-later
// A floating surface for toolbars. Clicks on it never reach what lies below. With `movable`, a
// grip on its left (or top, `gripOnTop`) drags it: inside its window, or the whole window when `movesWindow` (a
// toolbar that is its own window, moved by the desktop so it works on Wayland too).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: panel

    default property alias content: inner.data
    property bool movable: false
    property bool movesWindow: false
    property bool gripOnTop: false
    readonly property int gripSize: movable ? 16 : 0
    readonly property bool dragging: dragArea.drag.active
    property bool moved: false // Dragged since it was last placed; whoever places it resets this.

    // A dragged panel that grows, as when its toolbar opens, stays inside its window.
    function keepInside() {
        if (!moved || movesWindow)
            return;
        x = Math.max(0, Math.min(parent.width - width, x));
        y = Math.max(0, Math.min(parent.height - height, y));
    }

    onWidthChanged: settle.restart()
    onHeightChanged: settle.restart()

    width: (gripOnTop ? 0 : gripSize) + inner.childrenRect.width + 2 * Tokens.padSmall
    height: (gripOnTop ? gripSize : 0) + inner.childrenRect.height + 2 * Tokens.padSmall
    radius: Tokens.radiusTransient - 2
    color: Tokens.surface
    border.color: Tokens.border

    // The size passes through odd values while a toolbar rearranges itself.
    Timer {
        id: settle

        interval: 50
        onTriggered: panel.keepInside()
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.ArrowCursor
    }
    Item {
        id: grip

        visible: panel.movable
        width: panel.gripOnTop ? panel.width : panel.gripSize
        height: panel.gripOnTop ? panel.gripSize : panel.height
        Accessible.role: Accessible.Grip
        Accessible.name: qsTr("Move the toolbar")

        Column {
            anchors.centerIn: parent
            spacing: 3

            Repeater {
                model: panel.gripOnTop ? 1 : 3

                Rectangle {
                    width: panel.gripOnTop ? 24 : 8
                    height: panel.gripOnTop ? 3 : 2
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
                    panel.moved = true;
                }
            }
        }
    }
    Item {
        id: inner

        x: (panel.gripOnTop ? 0 : panel.gripSize) + Tokens.padSmall
        y: (panel.gripOnTop ? panel.gripSize : 0) + Tokens.padSmall
        width: childrenRect.width
        height: childrenRect.height
    }
}
