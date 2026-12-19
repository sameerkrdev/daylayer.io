// SPDX-License-Identifier: GPL-3.0-or-later
// The shortcut section of a module page: the keys for `shortcut`. With the companion extension
// they are changed here (ADR 0014); without it, in the desktop's shortcut settings.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: shortcutCard

    required property SettingsBackend backend
    property string shortcut
    property string keys: backend.builtInKeys(shortcut) // While the companion holds them.
    readonly property bool taken: backend.takenShortcuts.includes(shortcut)

    width: parent ? parent.width : 0
    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Shortcut")
    }
    Card {
        width: parent.width

        SettingRow {
            icon: "keyboard"
            title: qsTr("Activation shortcut")
            description: {
                if (shortcutCard.taken)
                    return qsTr("Something else already uses these keys. Click the box and press others.");
                if (shortcutCard.backend.ownsShortcuts)
                    return qsTr("Click the box and press new keys. Backspace for none.");
                return shortcutCard.backend.canEditShortcuts ? qsTr("Shortcuts belong to the desktop. Change them in GNOME Settings, Apps, Daylayer. With the Daylayer extension on, you change them here.") : qsTr("Shortcuts belong to the desktop. Change them in its keyboard settings.");
            }

            Row {
                spacing: Tokens.padMedium

                KeyCombo {
                    visible: !shortcutCard.backend.ownsShortcuts
                    anchors.verticalCenter: parent.verticalCenter
                    trigger: shortcutCard.backend.shortcuts[shortcutCard.shortcut] || ""
                }
                KeyField {
                    visible: shortcutCard.backend.ownsShortcuts
                    anchors.verticalCenter: parent.verticalCenter
                    width: 150
                    combination: true
                    label: shortcutCard.taken ? qsTr("Activation shortcut, used by something else") : qsTr("Activation shortcut")
                    key: shortcutCard.keys
                    border.color: shortcutCard.taken && !activeFocus ? Tokens.error : (activeFocus ? Tokens.focus : Tokens.border)
                    onKeysPressed: (key, modifiers) => {
                        const keys = shortcutCard.backend.palette.keysText(key, modifiers);
                        if (keys === "")
                            return;
                        shortcutCard.keys = keys;
                        shortcutCard.backend.setBuiltInKeys(shortcutCard.shortcut, keys);
                    }
                    onCaptured: {
                        shortcutCard.keys = "";
                        shortcutCard.backend.setBuiltInKeys(shortcutCard.shortcut, "");
                    }
                }
                TextButton {
                    visible: shortcutCard.backend.canEditShortcuts && !shortcutCard.backend.ownsShortcuts
                    icon: "pen"
                    label: qsTr("Change in GNOME Settings")
                    onClicked: shortcutCard.backend.openShortcutSettings()
                }
            }
        }
    }
}
