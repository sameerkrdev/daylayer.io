// SPDX-License-Identifier: GPL-3.0-or-later
// The System commands feature's settings: dark mode on a schedule, keys that rest in fullscreen
// apps, and the yearly counts.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    property string message: ""

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            DarkTimes {
                width: parent.width
            }
            Divider {}
            SettingRow {
                icon: "monitor"
                title: qsTr("Rest the keys in fullscreen apps")
                description: qsTr("While an app fills the screen, such as a game or a film, Daylayer's own keys go to it. Needs the GNOME extension.")

                Toggle {
                    checked: Preferences.gameMode
                    label: qsTr("Rest the keys in fullscreen apps")
                    onToggled: value => {
                        Preferences.gameMode = value;
                        DesktopExtras.changed();
                    }
                }
            }
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "star"
                title: qsTr("Count for “My year with Daylayer”")
                description: qsTr("Counts how often you open Daylayer, start apps, run commands and focus. Only the counts, in one file on this computer that only you can read.")

                Toggle {
                    checked: Preferences.yearCounts
                    label: qsTr("Count for “My year with Daylayer”")
                    onToggled: value => Preferences.yearCounts = value
                }
            }
            SettingRow {
                icon: "trash"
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
