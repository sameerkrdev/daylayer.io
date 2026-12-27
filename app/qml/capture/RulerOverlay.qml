// SPDX-License-Identifier: GPL-3.0-or-later
// The screen ruler (CAP-030) on one screen, over the frozen desktop. Moving the pointer measures
// the free space around it, up to where the colour changes. Dragging measures an area; Shift makes
// it a line. A click or Enter copies the size.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property CaptureController controller
    required property int screenIndex
    required property string imageSource
    property int tolerance: 12 // How different a colour may be and still count as the same.
    property point pointer: Qt.point(-1, -1)
    property point pressed: Qt.point(0, 0)
    property bool dragging: false
    property bool copied: false
    // What is measured, {x, y, width, height} here and {pixelWidth, pixelHeight} on the screen.
    property var measured: null
    readonly property color lineColor: Tokens.accentFill

    function measure(): void {
        copied = false;
        if (pointer.x < 0)
            measured = null;
        else if (dragging)
            measured = controller.sizeOf(screenIndex, Qt.rect(Math.min(pressed.x, pointer.x), Math.min(pressed.y, pointer.y), Math.abs(pointer.x - pressed.x), Math.abs(pointer.y - pressed.y)));
        else
            measured = controller.spaceAt(screenIndex, pointer.x, pointer.y, tolerance);
    }
    function copy(): void {
        if (!measured)
            return;
        controller.copyText(sizeText.text);
        copied = true;
    }

    title: "Daylayer ruler" // The GNOME companion finds it by this.
    flags: Qt.FramelessWindowHint
    color: "black"
    onToleranceChanged: measure()

    Image {
        anchors.fill: parent
        source: root.imageSource
        cache: false
        Accessible.ignored: true
    }

    // Around a line, so that it shows on every colour.
    component Edge: Rectangle {
        z: -1
        anchors.fill: parent
        anchors.margins: -1
        color: "#B0FFFFFF"
    }

    // The free space: a line each way from side to side through the pointer.
    Rectangle {
        visible: root.measured !== null && !root.dragging
        x: root.measured?.x ?? 0
        y: root.pointer.y
        width: root.measured?.width ?? 0
        height: 2
        color: root.lineColor

        Edge {}
    }
    Rectangle {
        visible: root.measured !== null && !root.dragging
        x: root.pointer.x
        y: root.measured?.y ?? 0
        width: 2
        height: root.measured?.height ?? 0
        color: root.lineColor

        Edge {}
    }
    Repeater {
        model: root.measured !== null && !root.dragging ? 4 : 0

        // The ends of the two lines.
        Rectangle {
            required property int index
            readonly property bool flat: index < 2

            x: flat ? (index === 0 ? root.measured.x : root.measured.x + root.measured.width - 2) : root.pointer.x - 6
            y: flat ? root.pointer.y - 6 : (index === 2 ? root.measured.y : root.measured.y + root.measured.height - 2)
            width: flat ? 2 : 13
            height: flat ? 13 : 2
            color: root.lineColor

            Edge {}
        }
    }
    // The dragged area.
    Rectangle {
        visible: root.measured !== null && root.dragging
        x: root.measured?.x ?? 0
        y: root.measured?.y ?? 0
        width: Math.max(1, root.measured?.width ?? 0)
        height: Math.max(1, root.measured?.height ?? 0)
        color: "#30FFFFFF"
        border.width: 2
        border.color: root.lineColor
    }

    Rectangle {
        id: sign

        visible: root.measured !== null
        x: root.pointer.x + 16 + width > root.width ? root.pointer.x - 16 - width : root.pointer.x + 16
        y: root.pointer.y + 16 + height > root.height ? root.pointer.y - 16 - height : root.pointer.y + 16
        width: sizeText.implicitWidth + 2 * Tokens.padMedium
        height: sizeText.implicitHeight + 2 * Tokens.space
        radius: Tokens.radiusControl
        color: Tokens.surface
        border.color: Tokens.border

        Text {
            id: sizeText

            anchors.centerIn: parent
            text: root.measured ? qsTr("%1 × %2").arg(root.measured.pixelWidth).arg(root.measured.pixelHeight) : ""
            color: Tokens.text
            font.pointSize: Tokens.textBody
            font.weight: Font.DemiBold
        }
    }
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: Tokens.padLarge
        width: hint.implicitWidth + 2 * Tokens.padLarge
        height: hint.implicitHeight + 2 * Tokens.padSmall
        radius: Tokens.radiusCard
        color: Tokens.surface
        border.color: Tokens.border

        Text {
            id: hint

            anchors.centerIn: parent
            text: root.copied ? qsTr("Copied") : qsTr("Move to measure the space, drag for an area, click to copy. Scroll for how exact (%1). Esc closes.").arg(root.tolerance)
            color: Tokens.text
            font.pointSize: Tokens.textHint
        }
    }

    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        focus: true
        cursorShape: Qt.CrossCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        Accessible.role: Accessible.Canvas
        Accessible.name: qsTr("Screen ruler")
        Keys.onEscapePressed: root.controller.cancel()
        Keys.onReturnPressed: root.copy()
        onPressed: event => {
            if (event.button === Qt.RightButton) {
                root.controller.cancel();
                return;
            }
            root.pressed = Qt.point(event.x, event.y);
        }
        onPositionChanged: event => {
            let at = Qt.point(event.x, event.y);
            if (pressed && (root.dragging || Math.abs(at.x - root.pressed.x) + Math.abs(at.y - root.pressed.y) > 3)) {
                root.dragging = true;
                if (event.modifiers & Qt.ShiftModifier)
                    at = Math.abs(at.x - root.pressed.x) > Math.abs(at.y - root.pressed.y) ? Qt.point(at.x, root.pressed.y) : Qt.point(root.pressed.x, at.y);
            } else if (!pressed) {
                root.dragging = false;
            }
            root.pointer = at;
            root.measure();
        }
        onReleased: event => {
            if (event.button === Qt.LeftButton)
                root.copy();
        }
        onExited: if (!pressed) {
            root.pointer = Qt.point(-1, -1);
            root.measure();
        }
        onWheel: wheel => root.tolerance = Math.max(0, Math.min(100, root.tolerance + (wheel.angleDelta.y > 0 ? 2 : -2)))
    }
}
