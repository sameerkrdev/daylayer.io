// SPDX-License-Identifier: GPL-3.0-or-later
// A box showing one key, or a combination. Click it and press a letter or digit (or the keys
// together) to change it, Backspace for none. For a combination it shows the keys held so far as
// caps (CMD-138).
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
    property var held: [] // The names of the modifiers held now.
    signal captured(string key)

    function hold(key, down) {
        const name = ({
                [Qt.Key_Hyper_L]: "Hyper",
                [Qt.Key_Hyper_R]: "Hyper",
                [Qt.Key_Control]: "Ctrl",
                [Qt.Key_Alt]: "Alt",
                [Qt.Key_Shift]: "Shift",
                [Qt.Key_Meta]: "Super",
                [Qt.Key_Super_L]: "Super",
                [Qt.Key_Super_R]: "Super"
            })[key];
        if (name)
            held = down ? held.filter(other => other !== name).concat([name]) : held.filter(other => other !== name);
    }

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
    onActiveFocusChanged: {
        hyperHeld = false;
        held = [];
    }
    Keys.onReleased: event => {
        field.hold(event.key, false);
        if (event.key === Qt.Key_Hyper_L || event.key === Qt.Key_Hyper_R)
            hyperHeld = false;
    }
    Keys.onPressed: event => {
        field.hold(event.key, true);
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
        visible: !caps.visible
        text: field.activeFocus ? qsTr("Press a key") : (field.key || qsTr("None"))
        color: field.activeFocus || field.key === "" ? Tokens.muted : Tokens.text
        font.pointSize: Tokens.textHint
    }
    KeyCombo {
        id: caps

        anchors.centerIn: parent
        visible: field.combination && (field.activeFocus ? field.held.length > 0 : field.key !== "")
        trigger: field.activeFocus ? field.held.join("+") : field.key
        capHeight: 20
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: field.forceActiveFocus()
    }
}
