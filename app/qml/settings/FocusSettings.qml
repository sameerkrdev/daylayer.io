// SPDX-License-Identifier: GPL-3.0-or-later
// Focus time's settings: which apps rest during a session, breaks, snoozing and the timer bar.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    readonly property bool allow: Preferences.focusMode === "allow"

    readonly property var categories: [["@social", qsTr("Social")], ["@email", qsTr("Email")], ["@games", qsTr("Games")], ["@media", qsTr("Music and video")], ["@news", qsTr("News")], ["@browsers", qsTr("Browsers")]].map(([value, label]) => ({
                value: value,
                label: label
            }))

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Focus time")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "timer"
                title: qsTr("Apps during focus time")
                description: qsTr("Focus time quits the apps that may not run, with the GNOME extension, and the palette does not start them until it is over. They are asked to close, so unsaved work is safe.")

                Segmented {
                    options: [
                        {
                            value: "block",
                            label: qsTr("Block some")
                        },
                        {
                            value: "allow",
                            label: qsTr("Allow only some")
                        }
                    ]
                    current: Preferences.focusMode
                    onChosen: value => Preferences.focusMode = value
                }
            }
            SettingRow {
                icon: page.allow ? "check" : "close"
                title: page.allow ? qsTr("Apps allowed") : qsTr("Apps blocked")
                description: qsTr("Apps, or whole kinds of apps such as Social and Games.")
            }
            AppField {
                visible: !page.allow
                width: parent.width
                label: qsTr("Apps blocked during focus time")
                groups: page.categories
                text: Preferences.focusBlockedApps
                onEdited: text => Preferences.focusBlockedApps = text
            }
            AppField {
                visible: page.allow
                width: parent.width
                label: qsTr("Apps allowed during focus time")
                groups: page.categories
                text: Preferences.focusAllowedApps
                onEdited: text => Preferences.focusAllowedApps = text
            }
            Text {
                visible: page.allow
                width: parent.width
                text: qsTr("Daylayer, Files and the desktop's settings are always allowed.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
            Divider {}
            SettingRow {
                icon: "layers"
                title: qsTr("Your own categories")
                description: qsTr("One per line: a name, a colon and its apps. Work: Firefox, Files. Use it above as @Work.")
            }
            TextArea {
                width: parent.width
                implicitHeight: 80
                label: qsTr("Your own categories")
                text: Preferences.focusOwnCategories
                onEdited: text => Preferences.focusOwnCategories = text
            }
            Divider {}
            SettingRow {
                icon: "link"
                title: qsTr("Websites")
                description: qsTr("Under Browser, with Daylayer's browser extension.")
            }
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "minus"
                title: qsTr("Floating timer bar")
                description: qsTr("A small bar with your goal, the time left, pause and finish. Drag it where you like. When off, a notification tells about a blocked app.")

                Toggle {
                    checked: Preferences.focusBar
                    label: qsTr("Floating timer bar")
                    onToggled: value => Preferences.focusBar = value
                }
            }
            Divider {}
            SettingRow {
                icon: "pause"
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
            Divider {}
            SettingRow {
                icon: "bell"
                title: qsTr("Snooze a blocked app for")
                description: qsTr("How long it may run when you snooze it. 0 turns snoozing off.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.focusSnoozeMinutes
                    from: 0
                    to: 30
                    suffix: " min"
                    label: qsTr("Snooze a blocked app for")
                    onMoved: value => Preferences.focusSnoozeMinutes = value
                }
            }
            Divider {}
            SettingRow {
                icon: "play"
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
}
