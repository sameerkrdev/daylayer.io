// SPDX-License-Identifier: GPL-3.0-or-later
// The Calendar feature's settings: which calendars it reads, and when meetings are shown.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property var off: Preferences.calendarsOff.split("\n").filter(id => id !== "")

    spacing: Tokens.padMedium

    Connections {
        function onCalendarEnabledChanged() {
            readAgain.restart();
        }
        function onCalendarsOffChanged() {
            readAgain.restart();
        }
        function onCalendarFilesChanged() {
            readAgain.restart();
        }
        function onCalendarRemindChanged() {
            readAgain.restart();
        }
        function onCalendarWholeDaysChanged() {
            readAgain.restart();
        }
        function onCalendarInBarChanged() {
            readAgain.restart();
        }
        function onCalendarInBarTitleChanged() {
            readAgain.restart();
        }

        target: Preferences
    }
    // After Preferences has saved the change, which takes it half a second.
    Timer {
        id: readAgain

        interval: 800
        onTriggered: page.backend.calendar.refresh()
    }

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "calendar"
                title: qsTr("Calendars")
                description: !Preferences.calendarEnabled ? qsTr("Turn the feature on to see GNOME's calendars here.") : (page.backend.calendar.calendars.length > 0 ? qsTr("The calendars you show in GNOME, from this computer and your online accounts.") : qsTr("GNOME has no calendars yet. Add an account in GNOME Settings, Online Accounts."))
            }
            Repeater {
                model: page.backend.calendar.calendars

                Item {
                    id: row

                    required property var modelData

                    width: parent.width
                    height: 24

                    Rectangle {
                        x: 34
                        anchors.verticalCenter: parent.verticalCenter
                        width: 12
                        height: 12
                        radius: 6
                        color: row.modelData.color || Tokens.muted
                    }
                    Text {
                        x: 34 + 12 + Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        width: calendarOn.x - x - Tokens.padSmall
                        text: row.modelData.name
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                    }
                    Toggle {
                        id: calendarOn

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        checked: !page.off.includes(row.modelData.id)
                        label: row.modelData.name
                        onToggled: value => {
                            const others = page.off.filter(id => id !== row.modelData.id);
                            Preferences.calendarsOff = (value ? others : others.concat(row.modelData.id)).join("\n");
                        }
                    }
                }
            }
            SettingRow {
                icon: "folder"
                title: qsTr("Calendar files")
                description: qsTr("Files that end in .ics, one per line. Daylayer reads them and never changes them.")

                TextButton {
                    icon: "plus"
                    text: qsTr("Add a file…")
                    onClicked: page.backend.addFile("calendarFiles", Preferences.calendarFiles)
                }
            }
            TextArea {
                width: parent.width
                implicitHeight: 70
                monospace: true
                label: qsTr("Calendar files")
                text: Preferences.calendarFiles
                onEdited: text => Preferences.calendarFiles = text
            }
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "timer"
                title: qsTr("Minutes on top of the palette")
                description: qsTr("How long before it starts a meeting shows at the top of the empty palette. It stays there until ten minutes after the start. 0 for never.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.calendarBefore
                    from: 0
                    to: 120
                    stepSize: 5
                    label: qsTr("Minutes on top of the palette")
                    onMoved: value => Preferences.calendarBefore = value
                }
            }
            SettingRow {
                icon: "bell"
                title: qsTr("Remind me, minutes before")
                description: qsTr("A notification with a Join button before each meeting. 0 for none. GNOME may already remind you of its own.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.calendarRemind
                    from: 0
                    to: 60
                    label: qsTr("Remind me, minutes before")
                    onMoved: value => Preferences.calendarRemind = value
                }
            }
            SettingRow {
                icon: "horizontal"
                title: qsTr("Next meeting in GNOME's top bar")
                description: page.backend.calendar.barProblem !== "" ? page.backend.calendar.barProblem : qsTr("From eight hours before it starts. A click opens My schedule. Everyone who sees your screen can read it. Needs Daylayer's GNOME extension.")

                Toggle {
                    checked: Preferences.calendarInBar
                    label: qsTr("Next meeting in GNOME's top bar")
                    onToggled: value => Preferences.calendarInBar = value
                }
            }
            SettingRow {
                visible: Preferences.calendarInBar
                icon: "text"
                title: qsTr("Show its title there")
                description: qsTr("Off: only when it starts.")

                Toggle {
                    checked: Preferences.calendarInBarTitle
                    label: qsTr("Show its title there")
                    onToggled: value => Preferences.calendarInBarTitle = value
                }
            }
            SettingRow {
                icon: "webcam"
                title: qsTr("Only meetings with a call")
                description: qsTr("On top of the palette, on the card and in reminders. My schedule lists them all.")

                Toggle {
                    checked: Preferences.calendarOnlyCalls
                    label: qsTr("Only meetings with a call")
                    onToggled: value => Preferences.calendarOnlyCalls = value
                }
            }
            SettingRow {
                icon: "calendar"
                title: qsTr("Whole-day events")
                description: qsTr("List holidays, birthdays and the like in My schedule.")

                Toggle {
                    checked: Preferences.calendarWholeDays
                    label: qsTr("Whole-day events")
                    onToggled: value => Preferences.calendarWholeDays = value
                }
            }
        }
    }
}
