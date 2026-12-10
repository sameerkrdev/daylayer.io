// SPDX-License-Identifier: GPL-3.0-or-later
// General: theme, accent colour, run at login, drawing tool keys and about.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property var accentNames: ({
            blue: qsTr("Blue"),
            green: qsTr("Green"),
            teal: qsTr("Teal"),
            purple: qsTr("Purple"),
            pink: qsTr("Pink"),
            orange: qsTr("Orange")
        })

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Appearance")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "theme"
                title: qsTr("Theme")
                description: qsTr("System follows the desktop's light or dark style.")

                Segmented {
                    options: [
                        {
                            value: "system",
                            label: qsTr("System")
                        },
                        {
                            value: "light",
                            label: qsTr("Light")
                        },
                        {
                            value: "dark",
                            label: qsTr("Dark")
                        }
                    ]
                    current: Preferences.theme
                    onChosen: value => Preferences.theme = value
                }
            }
            Divider {}
            SettingRow {
                icon: "accent"
                title: qsTr("Accent colour")
                description: qsTr("Used for buttons, selection and focus.")

                Row {
                    spacing: Tokens.padSmall

                    Repeater {
                        model: Object.keys(Tokens.accents)

                        Rectangle {
                            id: accentSwatch

                            required property string modelData
                            readonly property bool checked: Preferences.accent === modelData

                            width: 24
                            height: 24
                            radius: 12
                            color: Tokens.accents[modelData][Tokens.dark ? 1 : 0]
                            border.color: checked ? Tokens.text : Tokens.border
                            border.width: checked ? 3 : 1
                            activeFocusOnTab: true
                            Accessible.role: Accessible.RadioButton
                            Accessible.name: page.accentNames[modelData]
                            Accessible.checked: checked
                            Accessible.onPressAction: Preferences.accent = modelData
                            Keys.onSpacePressed: Preferences.accent = modelData

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: Preferences.accent = accentSwatch.modelData
                            }
                        }
                    }
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Startup")
    }
    Card {
        width: parent.width

        SettingRow {
            icon: "power"
            title: qsTr("Run at login")
            description: qsTr("Start Daylayer in the background when you log in, so its shortcuts work right away.")

            Toggle {
                checked: page.backend.runAtLogin
                label: qsTr("Run at login")
                onToggled: value => page.backend.runAtLogin = value
            }
        }
    }

    SectionHeader {
        text: qsTr("Drawing tool keys")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "keyboard"
                title: qsTr("Choose a tool with one key")
                description: qsTr("Works while you draw on a screenshot, in the image editor or on a recording, and never while you type. Click a box and press a letter or number, or Backspace for none. A key another tool has moves to this one.")

                TextButton {
                    enabled: Preferences.toolKeys !== ""
                    text: qsTr("Reset all")
                    onClicked: Preferences.toolKeys = ""
                }
            }
            Grid {
                id: toolKeys

                x: 34
                width: parent.width - x
                columns: 2
                columnSpacing: 2 * Tokens.padLarge
                rowSpacing: Tokens.padSmall

                Repeater {
                    model: MarkupTools.all

                    Item {
                        id: toolKey

                        required property var modelData
                        readonly property string name: modelData.label.split(":")[0]

                        width: (toolKeys.width - toolKeys.columnSpacing) / 2
                        height: 28

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: toolKey.modelData.icon
                            color: Tokens.text
                        }
                        Text {
                            x: 28
                            width: parent.width - x - 100
                            anchors.verticalCenter: parent.verticalCenter
                            text: toolKey.name
                            elide: Text.ElideRight
                            color: Tokens.text
                            font.pointSize: Tokens.textHint
                        }
                        KeyField {
                            anchors.right: parent.right
                            key: MarkupTools.keyOf(toolKey.modelData)
                            label: qsTr("Key for %1").arg(toolKey.name)
                            onCaptured: key => MarkupTools.setKey(toolKey.modelData.tool, key)
                        }
                    }
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("About")
    }
    Card {
        width: parent.width

        SettingRow {
            icon: "info"
            title: qsTr("Daylayer %1").arg(page.backend.version)
            description: qsTr("Free and open-source software under GPL-3.0-or-later. Local-first: no account, no telemetry.")
        }
    }
}
