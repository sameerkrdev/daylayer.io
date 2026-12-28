// SPDX-License-Identifier: GPL-3.0-or-later
// A box showing one key, or a shortcut. Click it and press a letter or digit to change it, Backspace
// for none. For a shortcut (INP-121) press a single key such as F5, keys together, or with `pairs`
// two of those one after the other; a popover shows the keys held so far as caps (CMD-138).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: field

    property string key
    property string label // Accessible name.
    // For a shortcut such as Ctrl+Alt+E: recorded() gives it, and the owner sets `key`.
    property bool combination: false
    property bool pairs: false // Whether it may have a second step, as "Meta+W, T".
    // In a table: only words until the mouse or the keyboard is there, and at the left.
    property bool quiet: false
    readonly property bool lit: !quiet || activeFocus || mouse.containsMouse
    property var paletteModel: null // Writes keys as text; for a shortcut it is needed.
    property bool popover: true
    readonly property alias shownKeys: caps.trigger
    property string first // The first step, while the second is waited for.
    property string message // Why a key was not taken, or what comes next; the popover shows it.
    signal recorded(string keys)
    // Qt has no modifier for Hyper (Caps Lock, if the user made it that): Qt.GroupSwitchModifier
    // stands for it here and in PaletteModel::stepText().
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

    function finish(keys: string): void {
        focus = false;
        recorded(keys);
    }
    // One step of a shortcut was pressed.
    function take(step: string): void {
        if (step === "")
            return; // Only a modifier.
        if (first !== "") {
            finish(first + ", " + step);
        } else if (!paletteModel.standsAlone(step)) {
            message = pairs ? qsTr("%1 alone would be lost for typing everywhere. Press a combination first, such as Super+W, and then %1.").arg(step) : qsTr("%1 alone would be lost for typing everywhere. Press it with Ctrl, Alt or Super.").arg(step);
        } else if (pairs) {
            first = step;
            message = qsTr("Press a second key now, or wait to keep this.");
            later.restart();
        } else {
            finish(step);
        }
    }

    width: 92
    height: 30
    clip: true
    radius: Tokens.radiusControl
    color: lit ? Tokens.canvas : "transparent"
    border.color: activeFocus ? Tokens.focus : (lit ? Tokens.border : "transparent")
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
        first = "";
        message = "";
        later.stop();
        paletteModel?.setRecordingKeys(activeFocus);
    }
    Component.onDestruction: {
        if (activeFocus)
            paletteModel?.setRecordingKeys(false);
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
        // As a second step, Tab, Backspace and Delete are keys like all others.
        const ends = event.key === Qt.Key_Escape || (first === "" && (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab || ((event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete) && event.modifiers === Qt.NoModifier)));
        if (combination && !ends) {
            event.accepted = true;
            if (!event.isAutoRepeat)
                take(paletteModel.stepText(event.key, event.modifiers | (hyperHeld ? Qt.GroupSwitchModifier : 0)));
            return;
        }
        const pressed = event.modifiers === Qt.NoModifier && event.key < 128 ? String.fromCharCode(event.key) : "";
        if (!combination && /^[A-Z0-9]$/.test(pressed))
            captured(pressed);
        else if (event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete)
            captured("");
        else if (event.key !== Qt.Key_Escape)
            return;
        event.accepted = true;
        focus = false;
    }

    Loader {
        active: field.combination && field.popover && field.activeFocus
        sourceComponent: KeyPopover {
            parent: field.Window.contentItem ?? field
            z: 1000
            field: field
            keys: caps.trigger
            message: field.message
            canClear: field.key !== ""
            Component.onCompleted: place()
        }
    }
    Timer {
        id: later

        interval: 1500
        onTriggered: field.finish(field.first)
    }
    Text {
        id: shownKey

        x: field.quiet ? Tokens.padSmall : (parent.width - width) / 2
        anchors.verticalCenter: parent.verticalCenter
        visible: !caps.visible
        text: field.activeFocus ? qsTr("Press a key") : (field.key || (field.quiet ? qsTr("Record hotkey") : qsTr("None")))
        color: field.activeFocus || field.key === "" ? Tokens.muted : Tokens.text
        font.pointSize: Tokens.textHint
    }
    KeyCombo {
        id: caps

        x: field.quiet ? Tokens.padSmall : (parent.width - width) / 2
        anchors.verticalCenter: parent.verticalCenter
        visible: field.combination && (field.activeFocus ? field.held.length > 0 || field.first !== "" : field.key !== "")
        trigger: field.activeFocus ? [field.first, field.held.join("+")].filter(step => step !== "").join(", ") : field.key
        capHeight: 20
    }
    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: field.forceActiveFocus()
    }
}
