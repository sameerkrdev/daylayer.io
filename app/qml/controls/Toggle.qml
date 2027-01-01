// SPDX-License-Identifier: GPL-3.0-or-later
// An on/off switch, as macOS draws it: an accent track when on, a grey one when off, and a wide
// white knob. Its state is told to screen readers, not written next to it. Space toggles it when
// focused.
import QtQuick
import Daylayer

Rectangle {
    id: toggle

    property bool checked: false
    property string label // Accessible name.
    signal toggled(bool value)

    function flip() {
        if (toggle.enabled)
            toggle.toggled(!toggle.checked);
    }

    implicitWidth: 36
    implicitHeight: 18
    width: implicitWidth
    height: implicitHeight
    radius: height / 2
    color: checked ? Tokens.accentFill : (Tokens.dark ? "#4A4A4A" : "#CFCFD2")
    opacity: enabled ? 1 : 0.45
    border.color: activeFocus ? Tokens.focus : "transparent"
    border.width: activeFocus ? Tokens.focusWidth : 0
    activeFocusOnTab: true
    Accessible.role: Accessible.CheckBox
    Accessible.name: label
    Accessible.checkable: true
    Accessible.checked: checked
    Accessible.onToggleAction: flip()
    Accessible.onPressAction: flip()
    Keys.onSpacePressed: flip()
    Keys.onReturnPressed: flip()
    Keys.onEnterPressed: flip()

    Behavior on color {
        Fade {}
    }

    // A soft edge under the knob, then the knob.
    Rectangle {
        x: knob.x
        y: knob.y + 1
        width: knob.width
        height: knob.height
        radius: knob.radius
        color: Tokens.shadow
    }
    Rectangle {
        id: knob

        x: toggle.checked ? toggle.width - width - 2 : 2
        anchors.verticalCenter: parent.verticalCenter
        width: toggle.height + (mouse.pressed ? 6 : 2) // It gives under the finger.
        height: toggle.height - 4
        radius: height / 2
        color: Tokens.onAccent

        Behavior on x {
            Glide {}
        }
        Behavior on width {
            Glide {}
        }
    }
    MouseArea {
        id: mouse

        anchors.fill: parent
        anchors.margins: -Tokens.padSmall // Easier to hit than it is big.
        cursorShape: Qt.PointingHandCursor
        onClicked: toggle.flip()
    }
}
