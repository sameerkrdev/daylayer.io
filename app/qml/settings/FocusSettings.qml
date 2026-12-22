// SPDX-License-Identifier: GPL-3.0-or-later
// Focus time's settings: the apps a focus session blocks.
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
                icon: "timer"
                title: qsTr("Apps blocked during focus time")
                description: qsTr("One per line: an app's name, such as Slack, or its .desktop file. Focus time quits them, with the GNOME extension, and the palette does not start them until it is over.")
            }
            TextArea {
                width: parent.width
                implicitHeight: 120
                label: qsTr("Apps blocked during focus time")
                text: Preferences.focusBlockedApps
                onEdited: text => Preferences.focusBlockedApps = text
            }
        }
    }
}
