// SPDX-License-Identifier: GPL-3.0-or-later
// A box showing one key. Click it and press a letter or digit to change it, Backspace for none.
import QtQuick
import Daylayer

Rectangle {
    id: field

    property string key
    property string label // Accessible name.
    signal captured(string key)

    width: 92
    height: 28
    radius: Tokens.radiusControl
    color: Tokens.canvas
    border.color: activeFocus ? Tokens.focus : Tokens.border
    border.width: activeFocus ? Tokens.focusWidth : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.description: shownKey.text
    Accessible.onPressAction: forceActiveFocus()
    Keys.onPressed: event => {
        const pressed = event.modifiers === Qt.NoModifier && event.key < 128 ? String.fromCharCode(event.key) : "";
        if (/^[A-Z0-9]$/.test(pressed))
            captured(pressed);
        else if (event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete)
            captured("");
        else if (event.key !== Qt.Key_Escape)
            return;
        event.accepted = true;
        focus = false;
    }

    Text {
        id: shownKey

        anchors.centerIn: parent
        text: field.activeFocus ? qsTr("Press a key") : (field.key || qsTr("None"))
        color: field.activeFocus || field.key === "" ? Tokens.muted : Tokens.text
        font.pointSize: Tokens.textHint
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: field.forceActiveFocus()
    }
}
