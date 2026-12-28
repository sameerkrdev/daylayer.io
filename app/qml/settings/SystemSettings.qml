// SPDX-License-Identifier: GPL-3.0-or-later
// The System commands feature's settings: dark mode on a schedule, keys that rest in fullscreen
// apps, and the yearly counts.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    property string message: ""

    // For the command table below the page.
    function optionsFor(commands: var): var {
        return {
            "system.empty-trash": trashOptions
        };
    }

    Component {
        id: trashOptions

        SettingRow {
            title: qsTr("Ask first")
            description: qsTr("What was in the trash cannot come back.")

            Toggle {
                checked: Preferences.trashAsks
                label: qsTr("Ask before the trash is emptied")
                onToggled: value => {
                    Preferences.trashAsks = value;
                    DesktopExtras.changed();
                }
            }
        }
    }

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Dark mode and games")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            DarkTimes {
                width: parent.width
            }
            SettingRow {
                title: qsTr("Game mode")
                description: qsTr("While an app fills the screen, such as a game or a film, Daylayer's own keys go to it. Needs the GNOME extension.")

                Toggle {
                    checked: Preferences.gameMode
                    label: qsTr("Game mode")
                    onToggled: value => {
                        Preferences.gameMode = value;
                        DesktopExtras.changed();
                    }
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("My year with Daylayer")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Count for “My year with Daylayer”")
                description: qsTr("Counts how often you open Daylayer, start apps, run commands and focus. Only the counts, in one file on this computer that only you can read.")

                Toggle {
                    checked: Preferences.yearCounts
                    label: qsTr("Count for “My year with Daylayer”")
                    onToggled: value => Preferences.yearCounts = value
                }
            }
            SettingRow {
                title: qsTr("Forget the counts")
                description: page.message || qsTr("Deletes the file. Turning the switch off only stops counting.")

                TextButton {
                    text: qsTr("Clear")
                    onClicked: page.message = DesktopExtras.clearYear()
                }
            }
        }
    }
}
