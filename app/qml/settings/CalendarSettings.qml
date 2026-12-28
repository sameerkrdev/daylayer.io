// SPDX-License-Identifier: GPL-3.0-or-later
// The Calendar feature's settings: which calendars it reads, and when meetings are shown.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property var off: Preferences.calendarsOff.split("\n").filter(id => id !== "")

    // The minutes to choose from, with the user's own where it is another one.
    function minutes(all: var, own: int, text: string): var {
        return (all.includes(own) ? all : all.concat([own]).sort((a, b) => a - b)).filter(count => count > 0).map(count => ({
                    value: String(count),
                    label: count % 60 !== 0 ? text.arg(qsTr("%1 minutes").arg(count)) : text.arg(count === 60 ? qsTr("1 hour") : qsTr("%1 hours").arg(count / 60))
                }));
    }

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
        function onCalendarBarBeforeChanged() {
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

    SectionHeader {
        text: qsTr("Your calendars")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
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
                title: qsTr("Calendar files")
                description: qsTr("Files that end in .ics. Daylayer reads them and never changes them.")
            }
            LineList {
                width: parent.width
                backend: page.backend
                files: true
                label: qsTr("Calendar files")
                text: Preferences.calendarFiles
                onEdited: text => Preferences.calendarFiles = text
            }
        }
    }
    SectionHeader {
        text: qsTr("Next meeting")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Remind me")
                description: qsTr("A notification with a Join button before each meeting. GNOME may already remind you of its own.")

                PickList {
                    title: qsTr("Remind me")
                    options: [
                        {
                            value: "0",
                            label: qsTr("Never")
                        }
                    ].concat(page.minutes([1, 2, 5, 10, 15, 30], Preferences.calendarRemind, qsTr("%1 before")))
                    current: String(Preferences.calendarRemind)
                    onChosen: value => Preferences.calendarRemind = Number(value)
                }
            }
            SettingRow {
                title: qsTr("Show a meeting on top of the palette")
                description: qsTr("While nothing is typed, with a Join button.")

                PickList {
                    title: qsTr("Show a meeting on top of the palette")
                    options: [
                        {
                            value: "0",
                            label: qsTr("Never")
                        }
                    ].concat(page.minutes([2, 5, 10, 15, 30], Preferences.calendarBefore, qsTr("%1 before")))
                    current: String(Preferences.calendarBefore)
                    onChosen: value => Preferences.calendarBefore = Number(value)
                }
            }
            SettingRow {
                visible: Preferences.calendarBefore > 0
                title: qsTr("Keep it there")
                description: qsTr("Once the meeting has started.")

                PickList {
                    title: qsTr("Keep it there")
                    options: page.minutes([2, 5, 10, 15, 30], Preferences.calendarAfter, qsTr("%1 after"))
                    current: String(Preferences.calendarAfter)
                    onChosen: value => Preferences.calendarAfter = Number(value)
                }
            }
            SettingRow {
                title: qsTr("Next meeting in GNOME's top bar")
                description: page.backend.calendar.barProblem !== "" ? page.backend.calendar.barProblem : qsTr("A click opens My schedule. Everyone who sees your screen can read it. Needs Daylayer's GNOME extension.")

                PickList {
                    title: qsTr("Next meeting in GNOME's top bar")
                    options: [
                        {
                            value: "",
                            label: qsTr("Never")
                        },
                        {
                            value: "0",
                            label: qsTr("When it starts")
                        }
                    ].concat(page.minutes([2, 5, 10, 15, 30, 60, 480, 1440], Preferences.calendarBarBefore, qsTr("%1 before")))
                    current: Preferences.calendarInBar ? String(Preferences.calendarBarBefore) : ""
                    onChosen: value => {
                        if (value !== "")
                            Preferences.calendarBarBefore = Number(value);
                        Preferences.calendarInBar = value !== "";
                    }
                }
            }
            SettingRow {
                visible: Preferences.calendarInBar
                title: qsTr("Show its title there")
                description: qsTr("Off: only when it starts.")

                Toggle {
                    checked: Preferences.calendarInBarTitle
                    label: qsTr("Show its title there")
                    onToggled: value => Preferences.calendarInBarTitle = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Which events count")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Only meetings with a call")
                description: qsTr("On top of the palette, on the card and in reminders. My schedule lists them all.")

                Toggle {
                    checked: Preferences.calendarOnlyCalls
                    label: qsTr("Only meetings with a call")
                    onToggled: value => Preferences.calendarOnlyCalls = value
                }
            }
            SettingRow {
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
