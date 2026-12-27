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
    property string keys // While the companion holds them.
    property string refused // Why the keys pressed last were not taken.
    readonly property bool taken: backend.takenShortcuts.includes(shortcut)

    width: parent ? parent.width : 0
    spacing: Tokens.padMedium
    Component.onCompleted: {
        keys = backend.builtInKeys(shortcut);
        backend.readGnomeKeys();
    }

    Connections {
        function onShortcutsChanged() { // In a list of commands, or in the palette.
            shortcutCard.keys = shortcutCard.backend.builtInKeys(shortcutCard.shortcut);
        }

        target: shortcutCard.backend.palette
    }

    SectionHeader {
        text: qsTr("Shortcut")
    }
    Card {
        width: parent.width

        SettingRow {
            icon: "keyboard"
            title: qsTr("Shortcut")
            description: {
                if (field.message !== "")
                    return field.message;
                if (shortcutCard.refused !== "")
                    return shortcutCard.refused;
                if (shortcutCard.taken)
                    return qsTr("Something else already uses these keys. Click the box and press others.");
                if (shortcutCard.backend.ownsShortcuts)
                    return qsTr("Click the box and press new keys: one such as F5, some together, or two one after the other such as Super+W then T. Backspace for none.");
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
                    id: field

                    visible: shortcutCard.backend.ownsShortcuts
                    anchors.verticalCenter: parent.verticalCenter
                    width: 190
                    combination: true
                    pairs: true
                    paletteModel: shortcutCard.backend.palette
                    label: shortcutCard.taken ? qsTr("Shortcut, used by something else") : qsTr("Shortcut")
                    key: shortcutCard.keys
                    border.color: shortcutCard.taken && !activeFocus ? Tokens.error : (activeFocus ? Tokens.focus : Tokens.border)
                    onRecorded: keys => {
                        shortcutCard.refused = shortcutCard.backend.keyClash(shortcutCard.shortcut, keys).text ?? "";
                        if (shortcutCard.refused !== "")
                            return;
                        shortcutCard.backend.setBuiltInKeys(shortcutCard.shortcut, keys);
                    }
                    onCaptured: {
                        shortcutCard.refused = "";
                        shortcutCard.backend.setBuiltInKeys(shortcutCard.shortcut, "");
                    }
                }
                TextButton {
                    visible: shortcutCard.backend.canEditShortcuts && !shortcutCard.backend.ownsShortcuts
                    icon: "pen"
                    text: qsTr("Change in GNOME Settings")
                    onClicked: shortcutCard.backend.openShortcutSettings()
                }
            }
        }
    }
}
