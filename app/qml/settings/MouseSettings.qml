// SPDX-License-Identifier: GPL-3.0-or-later
// The mouse tools (INP-130): what stays on. The rest are commands.
import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend

    spacing: Tokens.padMedium
    Component.onCompleted: backend.desktopParts.look()

    Notice {
        visible: page.backend.desktopParts.missing !== ""
        text: page.backend.desktopParts.missing
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "search"
                title: qsTr("Shake the mouse to find it")
                description: qsTr("Move it there and back quickly. The screen goes dark but for a light on the pointer.")

                Toggle {
                    checked: Preferences.mouseShake
                    label: qsTr("Shake the mouse to find it")
                    onToggled: value => Preferences.mouseShake = value
                }
            }
            SettingRow {
                icon: "marker"
                title: qsTr("Ring around the pointer")
                description: qsTr("It goes along and shows each click, for presentations and recordings.")

                Toggle {
                    checked: Preferences.mouseRing
                    label: qsTr("Ring around the pointer")
                    onToggled: value => Preferences.mouseRing = value
                }
            }
            SettingRow {
                icon: "plus"
                title: qsTr("Lines through the pointer")
                description: qsTr("Across the whole screen, to line things up or to see the pointer better.")

                Toggle {
                    checked: Preferences.mouseLines
                    label: qsTr("Lines through the pointer")
                    onToggled: value => Preferences.mouseLines = value
                }
            }
        }
    }
}
