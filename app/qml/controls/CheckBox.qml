// SPDX-License-Identifier: GPL-3.0-or-later
// A box to tick, small enough for the end of a row in a list. Space ticks it. `some` draws the
// line of a group in which only some are ticked.
import QtQuick
import Daylayer

Rectangle {
    id: box

    property bool checked: false
    property bool some: false
    property string label // Accessible name.
    signal toggled(bool value)

    function flip(): void {
        if (enabled)
            toggled(!checked);
    }

    width: 18
    height: 18
    radius: 6
    opacity: enabled ? 1 : 0.45
    color: checked && !some ? Tokens.accentFill : (boxMouse.containsMouse ? Tokens.elevated : "transparent")
    border.color: activeFocus ? Tokens.focus : (checked && !some ? Tokens.accentFill : Tokens.muted)
    border.width: activeFocus ? Tokens.focusWidth : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.CheckBox
    Accessible.name: label
    Accessible.checkable: true
    Accessible.checked: checked
    Accessible.onToggleAction: flip()
    Accessible.onPressAction: flip()
    Keys.onSpacePressed: flip()

    Icon {
        visible: box.checked || box.some
        anchors.centerIn: parent
        width: 13
        height: 13
        name: box.some ? "minus" : "check"
        color: box.some ? Tokens.text : Tokens.onAccent
    }
    MouseArea {
        id: boxMouse

        anchors.fill: parent
        anchors.margins: -6
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: box.flip()
    }
}
