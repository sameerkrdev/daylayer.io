// SPDX-License-Identifier: GPL-3.0-or-later
// A box showing one key, or a combination. Click it and press a letter or digit (or the keys
// together) to change it, Backspace for none.
import QtQuick
import Daylayer

Rectangle {
    id: field

    property string key
    property string label // Accessible name.
    // For a combination such as Ctrl+Alt+E: keysPressed() tells which keys, and the owner sets `key`.
    property bool combination: false
    // Qt has no modifier for Hyper (Caps Lock, if the user made it that): Qt.GroupSwitchModifier
    // stands for it here and in PaletteModel::keysText().
    signal keysPressed(int key, int modifiers)
    property bool hyperHeld: false
    signal captured(string key)

    width: 92
    height: 30
    radius: Tokens.radiusControl
    color: Tokens.canvas
    border.color: activeFocus ? Tokens.focus : Tokens.border
    border.width: activeFocus ? Tokens.focusWidth : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.description: shownKey.text
    Accessible.onPressAction: forceActiveFocus()
    // Before the window's own shortcuts.
    Keys.onShortcutOverride: event => event.accepted = combination
    onActiveFocusChanged: hyperHeld = false
    Keys.onReleased: event => {
        if (event.key === Qt.Key_Hyper_L || event.key === Qt.Key_Hyper_R)
            hyperHeld = false;
    }
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Hyper_L || event.key === Qt.Key_Hyper_R)
            hyperHeld = true;
        if (combination && event.key !== Qt.Key_Escape && event.key !== Qt.Key_Tab && event.key !== Qt.Key_Backspace && event.key !== Qt.Key_Delete) {
            event.accepted = true;
            const before = key;
            keysPressed(event.key, event.modifiers | (hyperHeld ? Qt.GroupSwitchModifier : 0));
            if (key !== before)
                focus = false;
            return;
        }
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
