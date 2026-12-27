// SPDX-License-Identifier: GPL-3.0-or-later
// The Customise feature's settings: the way to its window, other extensions that do the same, and
// putting everything back.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property LookBackend look: backend.look

    spacing: Tokens.padMedium
    Component.onCompleted: look.look()

    Text {
        visible: text !== ""
        width: parent.width
        text: page.look.message
        textFormat: Text.PlainText
        color: Tokens.muted
        wrapMode: Text.Wrap
        font.pointSize: Tokens.textBody
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "theme"
                title: qsTr("Customise the desktop")
                description: Preferences.lookEnabled ? qsTr("Looks, colours, wallpaper, dock, top bar, blur, themes, fonts and windows.") : qsTr("Turn this feature on first.")

                TextButton {
                    primary: true
                    text: qsTr("Open")
                    label: qsTr("Open the customisation window")
                    enabled: Preferences.lookEnabled
                    onClicked: page.look.openWindow()
                }
            }
            SettingRow {
                visible: page.backend.companionRuns && page.look.missing !== ""
                icon: "info"
                title: qsTr("GNOME extension")
                description: page.look.missing
            }
            Divider {}
            SettingRow {
                icon: "undo"
                title: qsTr("Put everything back")
                description: qsTr("Every setting as it was before Daylayer first changed it. Turning the feature off takes back only what Daylayer's GNOME extension does.")

                TextButton {
                    text: qsTr("Put back")
                    label: qsTr("Put everything back")
                    enabled: page.look.canPutBack
                    onClicked: page.look.putBack()
                }
            }
        }
    }
    SectionHeader {
        visible: page.look.others.length > 0
        text: qsTr("Other extensions that change the look")
    }
    Card {
        visible: page.look.others.length > 0
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Text {
                width: parent.width
                text: qsTr("These are on and change some of the same things. Both at once can look wrong. You can turn them on again in GNOME's Extensions app.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
            Repeater {
                model: page.look.others

                SettingRow {
                    id: other

                    required property var modelData

                    icon: "layers"
                    title: modelData.name

                    TextButton {
                        text: qsTr("Turn off")
                        label: qsTr("Turn %1 off").arg(other.modelData.name)
                        onClicked: page.look.turnOff(other.modelData.uuid)
                    }
                }
            }
        }
    }
}
