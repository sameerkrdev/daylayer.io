// SPDX-License-Identifier: GPL-3.0-or-later
// The Notes feature's settings: where the notes are and how the window works.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Window")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Keep the window over the others")
                description: qsTr("Also while you work in another window. On GNOME it needs Daylayer's extension.")

                Toggle {
                    checked: Preferences.notesOnTop
                    label: qsTr("Keep the window over the others")
                    onToggled: value => Preferences.notesOnTop = value
                }
            }
            SettingRow {
                title: qsTr("Escape leaves the text")
                description: qsTr("The first Escape takes the cursor out of the text, the next one closes the window.")

                Toggle {
                    checked: Preferences.notesEscapeLeaves
                    label: qsTr("Escape leaves the text")
                    onToggled: value => Preferences.notesEscapeLeaves = value
                }
            }
            SettingRow {
                title: qsTr("Zoom")
                description: qsTr("The size of the text, in %. Ctrl and + or - change it in the window.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.notesZoom
                    from: 60
                    to: 300
                    label: qsTr("Zoom")
                    onMoved: value => Preferences.notesZoom = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Writing")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Show the Markdown signs")
                description: qsTr("Such as ** and #. Off shows them only in the line with the cursor.")

                Toggle {
                    checked: Preferences.notesSigns
                    label: qsTr("Show the Markdown signs")
                    onToggled: value => Preferences.notesSigns = value
                }
            }
            SettingRow {
                title: qsTr("Ticked tasks go down")
                description: qsTr("A ticked task moves below the open ones of its list.")

                Toggle {
                    checked: Preferences.notesSinkDone
                    label: qsTr("Ticked tasks go down")
                    onToggled: value => Preferences.notesSinkDone = value
                }
            }
            SettingRow {
                title: qsTr("Wrap long lines in text and code")
                description: qsTr("Off lets them go on to the right. Pages always wrap.")

                Toggle {
                    checked: Preferences.notesWrap
                    label: qsTr("Wrap long lines in text and code")
                    onToggled: value => Preferences.notesWrap = value
                }
            }
            SettingRow {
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
    SectionHeader {
        text: qsTr("Where notes are kept")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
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
}
