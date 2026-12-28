// SPDX-License-Identifier: GPL-3.0-or-later
// The keys for `shortcut`, as one row of a card. With the companion extension
// they are changed here (ADR 0014); without it, in the desktop's shortcut settings.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

SettingRow {
    id: shortcutRow

    required property SettingsBackend backend
    property string shortcut
    property string keys // While the companion holds them.
    property string refused // Why the keys pressed last were not taken.
    readonly property bool taken: backend.takenShortcuts.includes(shortcut)

    title: qsTr("Hotkey")
    description: {
        if (shortcutRow.refused !== "")
            return shortcutRow.refused;
        if (shortcutRow.taken)
            return qsTr("Something else already uses these keys. Click the box and press others.");
        if (shortcutRow.backend.ownsShortcuts)
            return "";
        return shortcutRow.backend.canEditShortcuts ? qsTr("Shortcuts belong to the desktop. Change them in GNOME Settings, Apps, Daylayer. With the Daylayer extension on, you change them here.") : qsTr("Shortcuts belong to the desktop. Change them in its keyboard settings.");
    }
    Component.onCompleted: {
        keys = backend.builtInKeys(shortcut);
        backend.readGnomeKeys();
    }

    Connections {
        function onShortcutsChanged() { // In a list of commands, or in the palette.
            shortcutRow.keys = shortcutRow.backend.builtInKeys(shortcutRow.shortcut);
        }

        target: shortcutRow.backend.palette
    }

    Row {
        spacing: Tokens.padMedium

        KeyCombo {
            visible: !shortcutRow.backend.ownsShortcuts
            anchors.verticalCenter: parent.verticalCenter
            trigger: shortcutRow.backend.shortcuts[shortcutRow.shortcut] || ""
        }
        KeyField {
            id: field

            visible: shortcutRow.backend.ownsShortcuts
            anchors.verticalCenter: parent.verticalCenter
            width: 190
            combination: true
            pairs: true
            paletteModel: shortcutRow.backend.palette
            label: shortcutRow.title
            key: shortcutRow.keys
            border.color: shortcutRow.taken && !activeFocus ? Tokens.error : (activeFocus ? Tokens.focus : Tokens.border)
            onRecorded: keys => {
                shortcutRow.refused = shortcutRow.backend.keyClash(shortcutRow.shortcut, keys).text ?? "";
                if (shortcutRow.refused !== "")
                    return;
                shortcutRow.backend.setBuiltInKeys(shortcutRow.shortcut, keys);
            }
            onCaptured: {
                shortcutRow.refused = "";
                shortcutRow.backend.setBuiltInKeys(shortcutRow.shortcut, "");
            }
        }
        TextButton {
            visible: shortcutRow.backend.canEditShortcuts && !shortcutRow.backend.ownsShortcuts
            icon: "pen"
            text: qsTr("Change in GNOME Settings")
            onClicked: shortcutRow.backend.openShortcutSettings()
        }
    }
}
