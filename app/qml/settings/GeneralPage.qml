// SPDX-License-Identifier: GPL-3.0-or-later
// General: starting, the palette's keys, where the user is, and the way to the other pages about
// Daylayer itself.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    signal opened(string page)

    spacing: Tokens.padMedium

    Notice {
        visible: page.backend.shortcutProblem !== ""
        text: qsTr("Daylayer's shortcuts are not set up, so its keys do nothing yet.")

        TextButton {
            primary: true
            text: qsTr("Set them up")
            onClicked: page.backend.retryShortcuts()
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Open at login")
                description: page.backend.runAtLogin ? "" : qsTr("Daylayer's shortcuts work only while it runs.")

                Toggle {
                    checked: page.backend.runAtLogin
                    label: qsTr("Open at login")
                    onToggled: value => page.backend.runAtLogin = value
                }
            }
            SettingRow {
                visible: DesktopExtras.hasTray
                title: qsTr("Show in the top bar")

                Toggle {
                    checked: Preferences.trayIcon
                    label: qsTr("Show in the top bar")
                    onToggled: value => {
                        Preferences.trayIcon = value;
                        DesktopExtras.changed();
                    }
                }
            }
            ShortcutRow {
                backend: page.backend
                shortcut: "toggle-palette"
                title: qsTr("Daylayer hotkey")
            }
        }
    }
    SectionHeader {
        text: qsTr("Region")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Temperature unit")

                PickList {
                    title: qsTr("Temperature unit")
                    options: [
                        {
                            value: "auto",
                            label: qsTr("As my language")
                        },
                        {
                            value: "c",
                            label: "°C"
                        },
                        {
                            value: "f",
                            label: "°F"
                        }
                    ]
                    current: Preferences.temperatureUnit
                    onChosen: value => Preferences.temperatureUnit = value
                }
            }

            SettingRow {
                title: qsTr("Currency")
                description: qsTr("An amount without “in”, such as 20 usd, is turned into this one. A code such as EUR; empty for the one of the computer's language.")

                TextArea {
                    implicitWidth: 90
                    singleLine: true
                    label: Qt.locale().currencySymbol(Locale.CurrencyIsoCode)
                    text: Preferences.ownCurrency
                    onEdited: text => Preferences.ownCurrency = text
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("More settings")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Launcher")
                description: qsTr("What the palette searches and shows, and what it offers for any text.")

                TextButton {
                    text: qsTr("Open")
                    label: qsTr("Open: Launcher")
                    onClicked: page.opened("launcher")
                }
            }
            SettingRow {
                title: qsTr("Keyboard")
                description: qsTr("Escape, Vim and Emacs keys, and Caps Lock as a hyper key.")

                TextButton {
                    text: qsTr("Open")
                    label: qsTr("Open: Keyboard")
                    onClicked: page.opened("keyboard")
                }
            }
            SettingRow {
                title: qsTr("Backup and network")
                description: qsTr("Back up and restore everything, and the proxy.")

                TextButton {
                    text: qsTr("Open")
                    label: qsTr("Open: Backup and network")
                    onClicked: page.opened("advanced")
                }
            }
            SettingRow {
                title: qsTr("About Daylayer")
                description: qsTr("Version, what is new, the guide, and reporting a problem.")

                TextButton {
                    text: qsTr("Open")
                    label: qsTr("Open: About Daylayer")
                    onClicked: page.opened("about")
                }
            }
        }
    }
}
