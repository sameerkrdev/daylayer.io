// SPDX-License-Identifier: GPL-3.0-or-later
// The Notes feature's settings: where the notes are and how the window works.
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
                description: qsTr("Every text file in it is a page: Markdown, plain text, code and JSON, in folders too. Another folder shows its own notes; the ones you have stay where they are.")
            }
            FolderRow {
                backend: page.backend
                key: "notesFolder"
                path: Preferences.notesFolder
                fallback: qsTr("Documents/Daylayer Notes (default)")
            }
        }
    }

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "fullscreen"
                title: qsTr("Small window")
                description: qsTr("Stays over the other windows. Off gives the full one, with all pages at its side. F11 in the window changes it too.")

                Toggle {
                    checked: Preferences.notesCompact
                    label: qsTr("Small window")
                    onToggled: value => Preferences.notesCompact = value
                }
            }
            SettingRow {
                icon: "heading"
                title: qsTr("Show the Markdown signs")
                description: qsTr("Such as ** and #. Off shows them only in the line with the cursor.")

                Toggle {
                    checked: Preferences.notesSigns
                    label: qsTr("Show the Markdown signs")
                    onToggled: value => Preferences.notesSigns = value
                }
            }
            SettingRow {
                icon: "tasks"
                title: qsTr("Ticked tasks go down")
                description: qsTr("A ticked task moves below the open ones of its list.")

                Toggle {
                    checked: Preferences.notesSinkDone
                    label: qsTr("Ticked tasks go down")
                    onToggled: value => Preferences.notesSinkDone = value
                }
            }
            SettingRow {
                icon: "text"
                title: qsTr("Wrap long lines in text and code")
                description: qsTr("Off lets them go on to the right. Pages always wrap.")

                Toggle {
                    checked: Preferences.notesWrap
                    label: qsTr("Wrap long lines in text and code")
                    onToggled: value => Preferences.notesWrap = value
                }
            }
            SettingRow {
                icon: "code"
                title: qsTr("Width of a tab")
                description: qsTr("How many spaces wide a tab is, and how far Tab moves lines of code.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.notesTabWidth
                    from: 1
                    to: 8
                    label: qsTr("Width of a tab")
                    onMoved: value => Preferences.notesTabWidth = value
                }
            }
        }
    }
}
