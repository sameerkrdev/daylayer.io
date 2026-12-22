// SPDX-License-Identifier: GPL-3.0-or-later
// The Notes feature's settings: where the notes are.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "folder"
                title: qsTr("Notes folder")
                description: qsTr("Every .md file in it is a note. Another folder shows its own notes; the ones you have stay where they are.")
            }
            FolderRow {
                backend: page.backend
                key: "notesFolder"
                path: Preferences.notesFolder
                fallback: qsTr("Documents/Daylayer Notes (default)")
            }
        }
    }
}
