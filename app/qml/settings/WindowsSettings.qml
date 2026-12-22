// SPDX-License-Identifier: GPL-3.0-or-later
// The Windows feature's settings: how the window commands tile.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "grid"
                title: qsTr("Gap between windows")
                description: qsTr("Pixels around tiled windows and between them. 0 for none.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.windowsGap
                    from: 0
                    to: 64
                    stepSize: 2
                    suffix: " px"
                    label: qsTr("Gap between windows")
                    onMoved: value => Preferences.windowsGap = value
                }
            }
            SettingRow {
                icon: "grid"
                title: qsTr("Halves change size when run again")
                description: qsTr("Left half run again makes the window two thirds wide, then one third, then a half again.")

                Toggle {
                    checked: Preferences.windowsCycleHalves
                    label: qsTr("Halves change size when run again")
                    onToggled: value => Preferences.windowsCycleHalves = value
                }
            }
        }
    }
}
