// SPDX-License-Identifier: GPL-3.0-or-later
// Blur (SYS-122): where, how strong, and not on battery.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property LookBackend backend

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Text {
            width: parent.width
            text: qsTr("Blur looks calm but costs power: the graphics card draws those parts again whenever something behind them moves. The dock, menus and notifications cost the most.")
            color: Tokens.text
            wrapMode: Text.WordWrap
            font.pointSize: Tokens.textBody
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: "daylayer.bar/blur",
                        icon: "minus",
                        title: qsTr("Top bar")
                    },
                    {
                        key: "daylayer.dock/blur",
                        icon: "grid",
                        title: qsTr("Dock")
                    },
                    {
                        key: "daylayer.blur/overview",
                        icon: "layers",
                        title: qsTr("Overview"),
                        description: qsTr("The wallpaper behind the workspaces and the app grid.")
                    },
                    {
                        key: "daylayer.blur/folders",
                        icon: "folder",
                        title: qsTr("App folders")
                    },
                    {
                        key: "daylayer.blur/menus",
                        icon: "sliders",
                        title: qsTr("Quick settings and calendar")
                    },
                    {
                        key: "daylayer.blur/notifications",
                        icon: "bell",
                        title: qsTr("Notifications")
                    }
                ]
            }
            Divider {}
            LookSlider {
                backend: page.backend
                key: "daylayer.blur/strength"
                icon: "blur"
                title: qsTr("Strength")
                from: 5
                to: 100
                stepSize: 5
            }
            LookSlider {
                backend: page.backend
                key: "daylayer.blur/tint"
                icon: "fill"
                title: qsTr("Tint")
                description: qsTr("How much of the theme's own colour stays over the blur. More makes text easier to read.")
                stepSize: 5
                suffix: " %"
            }
            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: "daylayer.blur/batteryOff",
                        icon: "power",
                        title: qsTr("Off on battery"),
                        description: qsTr("Comes back when the computer is plugged in.")
                    }
                ]
            }
        }
    }
}
