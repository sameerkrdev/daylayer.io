// SPDX-License-Identifier: GPL-3.0-or-later
// The Apps feature's settings: apps that are asked to close when they are not used, and more folders
// to look for apps in.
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
                title: qsTr("Quit unused apps")
                description: qsTr("One app per line, by name or .desktop file, and its own time if it needs one: Slack = 10. They are asked to close, as with their close button, after that time without the keyboard. Never while they play or record sound, or while a window asks something or shows unsaved work in its title. Needs the GNOME extension.")
            }
            TextArea {
                width: parent.width
                implicitHeight: 110
                label: qsTr("Apps that quit when unused")
                text: Preferences.autoQuitApps
                onEdited: text => {
                    Preferences.autoQuitApps = text;
                    DesktopExtras.changed();
                }
            }
            SettingRow {
                icon: "sliders"
                title: qsTr("Time without use")
                description: qsTr("For the apps above that have no time of their own.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.autoQuitMinutes
                    from: 1
                    to: 240
                    suffix: " min"
                    label: qsTr("Time without use")
                    onMoved: value => {
                        Preferences.autoQuitMinutes = value;
                        DesktopExtras.changed();
                    }
                }
            }
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "folder"
                title: qsTr("Also look for apps in")
                description: qsTr("More folders, one per line, such as ~/Applications. Daylayer finds the .desktop files and AppImages in them. The usual places, Flatpak and Snap are there already.")
            }
            TextArea {
                width: parent.width
                implicitHeight: 80
                monospace: true
                label: qsTr("Also look for apps in")
                text: Preferences.appsAlsoIn
                onEdited: text => Preferences.appsAlsoIn = text
            }
        }
    }
}
