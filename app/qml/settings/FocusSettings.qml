// SPDX-License-Identifier: GPL-3.0-or-later
// Focus time's settings: snoozing, what happens afterwards, the timer bar and breaks. What rests
// is chosen in the palette's form, when a session starts.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    readonly property var snoozes: [1, 3, 5, 10].concat([0, 1, 3, 5, 10].includes(Preferences.focusSnoozeMinutes) ? [] : [Preferences.focusSnoozeMinutes]).sort((a, b) => a - b)

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Blocked apps and websites")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Apps, categories and websites")
                description: qsTr("You choose them in the palette: search for “Start focus session”. Your own categories are under “Search focus categories”.")
            }
            SettingRow {
                title: qsTr("Snooze a blocked app for")
                description: qsTr("How long an app or website may run when you snooze it.")

                PickList {
                    title: qsTr("Snooze a blocked app for")
                    options: page.snoozes.map(minutes => ({
                                value: String(minutes),
                                label: minutes === 1 ? qsTr("1 minute") : qsTr("%1 minutes").arg(minutes)
                            })).concat([
                        {
                            value: "0",
                            label: qsTr("No snooze")
                        }
                    ])
                    current: String(Preferences.focusSnoozeMinutes)
                    onChosen: value => Preferences.focusSnoozeMinutes = Number(value)
                }
            }
            SettingRow {
                title: qsTr("Start the apps again afterwards")
                description: qsTr("Those that were open when focus time began and that it quit.")

                Toggle {
                    checked: Preferences.focusRestoreApps
                    label: qsTr("Start the apps again afterwards")
                    onToggled: value => Preferences.focusRestoreApps = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Timer")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Break between rounds")
                description: qsTr("For 4x25, when you do not type a break such as 4x25/10.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.focusBreakMinutes
                    from: 1
                    to: 60
                    suffix: " min"
                    label: qsTr("Break between rounds")
                    onMoved: value => Preferences.focusBreakMinutes = value
                }
            }
            SettingRow {
                title: qsTr("Floating timer bar")
                description: qsTr("A small bar with your goal, the time left, pause and finish. Drag it where you like. When off, a notification tells about a blocked app.")

                Toggle {
                    checked: Preferences.focusBar
                    label: qsTr("Floating timer bar")
                    onToggled: value => Preferences.focusBar = value
                }
            }
        }
    }
}
