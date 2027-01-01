// SPDX-License-Identifier: GPL-3.0-or-later
// The top bar (SYS-119 to SYS-121): its look and place, the clock and the battery.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property LookBackend backend
    readonly property string schema: "org.gnome.desktop.interface/"

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            LookSlider {
                backend: page.backend
                key: "daylayer.bar/opacity"
                title: qsTr("Opacity")
                description: page.backend.values["daylayer.bar/blur"] ? qsTr("With blur, the tint on the Blur page counts instead.") : qsTr("At 100 % it stays as the theme has it.")
                stepSize: 5
                suffix: " %"
            }
            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: "daylayer.bar/blur",
                        icon: "blur",
                        title: qsTr("Blur"),
                        description: qsTr("Shows the wallpaper behind it, blurred.")
                    },
                    {
                        key: "daylayer.bar/floating",
                        icon: "frame",
                        title: qsTr("Floating"),
                        description: qsTr("Round, with room around it.")
                    }
                ]
            }
            LookPicks {
                backend: page.backend
                key: "daylayer.bar/height"
                kind: "number"
                title: qsTr("Height")
                options: [
                    {
                        value: "0",
                        label: qsTr("The theme's")
                    },
                    {
                        value: "26",
                        label: qsTr("Small")
                    },
                    {
                        value: "36",
                        label: qsTr("Large")
                    },
                    {
                        value: "44",
                        label: qsTr("Larger")
                    }
                ]
            }
            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: "daylayer.bar/autohide",
                        icon: "toFront",
                        title: qsTr("Hide by itself"),
                        description: qsTr("It comes when you push the pointer against the top edge, as the dock does, and with its menus.")
                    },
                    {
                        key: "daylayer.bar/hideActivities",
                        icon: "close",
                        title: qsTr("Hide Activities"),
                        description: qsTr("The Super key still opens the overview.")
                    }
                ]
            }
        }
    }
    SectionHeader {
        text: qsTr("Clock")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            LookPicks {
                backend: page.backend
                key: "daylayer.bar/clock"
                title: qsTr("Place")
                options: [
                    {
                        value: "left",
                        label: qsTr("Left")
                    },
                    {
                        value: "center",
                        label: qsTr("Middle")
                    },
                    {
                        value: "right",
                        label: qsTr("Right")
                    }
                ]
            }
            LookPicks {
                backend: page.backend
                key: page.schema + "clock-format"
                title: qsTr("Hours")
                options: [
                    {
                        value: "24h",
                        label: qsTr("24 hours")
                    },
                    {
                        value: "12h",
                        label: qsTr("AM and PM")
                    }
                ]
            }
            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: page.schema + "clock-show-weekday",
                        icon: "calendar",
                        title: qsTr("Weekday")
                    },
                    {
                        key: page.schema + "clock-show-date",
                        icon: "calendar",
                        title: qsTr("Date")
                    },
                    {
                        key: page.schema + "clock-show-seconds",
                        icon: "timer",
                        title: qsTr("Seconds")
                    },
                    {
                        key: page.schema + "show-battery-percentage",
                        icon: "power",
                        title: qsTr("Battery in percent")
                    }
                ]
            }
        }
    }
    SectionHeader {
        text: qsTr("Order of the items")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Everything in the bar")
                description: page.backend.barItems.length === 0 ? qsTr("The list comes once GNOME runs the newest Daylayer extension: log out and in once.") : qsTr("GNOME's items, Daylayer's and those of other extensions. Drag one to another place, or go to it with Tab and move it with the arrow keys.")

                TextButton {
                    visible: (page.backend.values["daylayer.bar/order"] ?? "") !== ""
                    text: qsTr("Put back")
                    label: qsTr("Put the items of the top bar back where they were")
                    onClicked: page.backend.arrangeBar({})
                }
            }
            LookBarItems {
                visible: page.backend.barItems.length > 0
                width: parent.width
                backend: page.backend
            }
        }
    }
}
