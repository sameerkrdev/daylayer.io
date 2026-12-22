// SPDX-License-Identifier: GPL-3.0-or-later
// A horizontal slider with its value shown at the end. Drag or click the track, turn the wheel,
// or use the arrow keys. moved() reports a new value; the owner stores it in `value`.
import QtQuick
import Daylayer

Item {
    id: slider

    property real value
    property real from: 0
    property real to: 100
    property real stepSize: 1
    property string label // Accessible name.
    property string suffix
    signal moved(real value)

    function set(raw) {
        const stepped = Math.round((Math.max(from, Math.min(to, raw)) - from) / stepSize) * stepSize + from;
        const next = Math.round(stepped * 100) / 100;
        if (next !== value)
            moved(next);
    }

    implicitWidth: 220
    implicitHeight: 28
    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    Accessible.name: label
    Accessible.description: valueText.text
    Keys.onLeftPressed: set(value - stepSize)
    Keys.onRightPressed: set(value + stepSize)

    Item {
        id: track

        anchors.left: parent.left
        anchors.right: valueText.left
        anchors.rightMargin: Tokens.padSmall
        anchors.verticalCenter: parent.verticalCenter
        height: 20

        readonly property real ratio: slider.to > slider.from ? (slider.value - slider.from) / (slider.to - slider.from) : 0

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: 4
            radius: 2
            color: Tokens.border
        }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: track.ratio * parent.width
            height: 4
            radius: 2
            color: Tokens.focus
        }
        Rectangle {
            x: track.ratio * (parent.width - width)
            anchors.verticalCenter: parent.verticalCenter
            width: 16
            height: 16
            radius: 8
            color: Tokens.surface
            border.color: slider.activeFocus ? Tokens.focus : Tokens.muted
            border.width: slider.activeFocus ? Tokens.focusWidth : 1
        }
        MouseArea {
            function setAt(x) {
                slider.set(slider.from + Math.max(0, Math.min(1, x / width)) * (slider.to - slider.from));
            }

            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onPressed: mouse => {
                slider.forceActiveFocus();
                setAt(mouse.x);
            }
            onPositionChanged: mouse => setAt(mouse.x)
            // Only once it was clicked: a page that is scrolled must not change what comes under
            // the pointer.
            onWheel: wheel => {
                wheel.accepted = slider.activeFocus && wheel.phase !== Qt.ScrollMomentum;
                if (wheel.accepted)
                    slider.set(slider.value + (wheel.angleDelta.y > 0 ? 1 : -1) * slider.stepSize);
            }
        }
    }
    Text {
        id: valueText

        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: 44
        horizontalAlignment: Text.AlignRight
        text: Math.round(slider.value) + slider.suffix
        color: Tokens.text
        font.pointSize: Tokens.textHint
    }
}
