// SPDX-License-Identifier: GPL-3.0-or-later
// The shortcut section of a module page: the desktop's keys for `shortcut`, and a button that
// opens the desktop's shortcut settings where that is possible.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: shortcutCard

    required property SettingsBackend backend
    property string shortcut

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
            description: shortcutCard.backend.canEditShortcuts ? qsTr("Shortcuts belong to the desktop. Change them in GNOME Settings, Apps, Daylayer.") : qsTr("Shortcuts belong to the desktop. Change them in its keyboard settings.")

            Row {
                spacing: Tokens.padMedium

                KeyCombo {
                    anchors.verticalCenter: parent.verticalCenter
                    trigger: shortcutCard.backend.shortcuts[shortcutCard.shortcut] || ""
                }
                TextButton {
                    visible: shortcutCard.backend.canEditShortcuts
                    icon: "pen"
                    label: qsTr("Change in GNOME Settings")
                    onClicked: shortcutCard.backend.openShortcutSettings()
                }
            }
        }
    }
}
