// SPDX-License-Identifier: GPL-3.0-or-later
// The System commands feature's settings: dark mode on a schedule, keys that rest in fullscreen
// apps, and the yearly counts.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    property string message: ""

    // A time of day, such as 20:00. It is kept only while it is one.
    component TimeField: TextArea {
        id: field

        property string time
        readonly property bool valid: /^([01]?\d|2[0-3]):[0-5]\d$/.test(text)
        signal changed(string time)

        implicitWidth: 72
        singleLine: true
        text: time
        border.color: valid ? Tokens.border : Tokens.error
        onEdited: text => {
            if (valid)
                changed(text);
        }
    }

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "theme"
                title: qsTr("Dark mode by the clock")
                description: qsTr("Changes the desktop's style at these times, while Daylayer runs. What you choose yourself in between stays until the next change.")

                Toggle {
                    checked: Preferences.darkSchedule
                    label: qsTr("Dark mode by the clock")
                    onToggled: value => {
                        Preferences.darkSchedule = value;
                        DesktopExtras.changed();
                    }
                }
            }
            SettingRow {
                visible: Preferences.darkSchedule
                icon: "timer"
                title: qsTr("Dark from and until")
                description: qsTr("In 24 hours, such as 20:00 and 07:00.")

                Row {
                    spacing: Tokens.padSmall

                    TimeField {
                        label: qsTr("Dark from")
                        time: Preferences.darkFrom
                        onChanged: time => {
                            Preferences.darkFrom = time;
                            DesktopExtras.changed();
                        }
                    }
                    TimeField {
                        label: qsTr("Dark until")
                        time: Preferences.darkUntil
                        onChanged: time => {
                            Preferences.darkUntil = time;
                            DesktopExtras.changed();
                        }
                    }
                }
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
