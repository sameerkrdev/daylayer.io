// SPDX-License-Identifier: GPL-3.0-or-later
// Advanced: backups and how Daylayer reaches the network.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    signal opened(string page)

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Back up and restore")
                description: qsTr("Settings, shortcuts, aliases, snippets, links and themes in one file, locked with a passphrase if you like, also by itself every day or week.")

                TextButton {
                    text: qsTr("Open")
                    label: qsTr("Open backup and restore")
                    onClicked: page.opened("backup")
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Connection")
    }
    Card {
        width: parent.width

        Column {
            id: network

            readonly property bool typed: !["system", "none"].includes(Preferences.networkProxy)

            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Proxy")
                description: qsTr("For what Daylayer itself asks on the network, after a change at once. System follows the http_proxy and no_proxy variables. Programs it starts, such as Claude Code, use their own.")

                PickList {
                    title: qsTr("Proxy")
                    options: [
                        {
                            value: "system",
                            label: qsTr("System")
                        },
                        {
                            value: "none",
                            label: qsTr("None")
                        },
                        {
                            value: "typed",
                            label: qsTr("This one")
                        }
                    ]
                    current: network.typed ? "typed" : Preferences.networkProxy
                    onChosen: value => Preferences.networkProxy = value === "typed" ? "http://" : value
                }
            }
            SettingRow {
                visible: network.typed
                title: qsTr("Its address")
                description: qsTr("http://host:port or socks5://host:port, without a name and password. Until it is complete, Daylayer connects directly.")

                TextArea {
                    implicitWidth: 240
                    singleLine: true
                    label: "http://127.0.0.1:8080"
                    text: Preferences.networkProxy
                    onEdited: text => Preferences.networkProxy = text.trim() === "" ? "http://" : text.trim()
                }
            }
        }
    }
}
