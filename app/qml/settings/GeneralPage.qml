// SPDX-License-Identifier: GPL-3.0-or-later
// General: appearance, the command palette, run at login and about.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property var accentNames: ({
            orange: qsTr("Orange"),
            blue: qsTr("Blue"),
            green: qsTr("Green"),
            teal: qsTr("Teal"),
            purple: qsTr("Purple"),
            pink: qsTr("Pink")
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
                            readonly property bool checked: Preferences.accentColor === modelData

                            width: 30
                            height: 30
                            radius: 15
                            color: "transparent"
                            border.color: activeFocus ? Tokens.text : (checked ? Tokens.focus : "transparent")
                            border.width: Tokens.focusWidth
                            activeFocusOnTab: true
                            Accessible.role: Accessible.RadioButton
                            Accessible.name: page.accentNames[modelData]
                            Accessible.checked: checked
                            Accessible.onPressAction: Preferences.accentColor = modelData
                            Keys.onSpacePressed: Preferences.accentColor = modelData

                            Rectangle {
                                anchors.centerIn: parent
                                width: 22
                                height: 22
                                radius: 11
                                color: Tokens.accents[accentSwatch.modelData][Tokens.dark ? 1 : 0]
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: Preferences.accentColor = accentSwatch.modelData
                            }
                        }
                    }
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Command palette")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "search"
                title: qsTr("Results shown before scrolling")
                description: qsTr("How tall the palette is.")

                Stepper {
                    bordered: true
                    value: Preferences.paletteRows
                    from: 4
                    to: 12
                    label: qsTr("Results shown before scrolling")
                    onMoved: value => Preferences.paletteRows = value
                }
            }
            Divider {}
            SettingRow {
                icon: "minus"
                title: qsTr("Compact palette")
                description: qsTr("Shows only the search bar until you type or press Down.")

                Toggle {
                    checked: Preferences.paletteCompact
                    label: qsTr("Compact palette")
                    onToggled: value => Preferences.paletteCompact = value
                }
            }
            Divider {}
            SettingRow {
                icon: "close"
                title: qsTr("Clear the search when the palette opens")
                description: qsTr("When off, the last search stays and is selected.")

                Toggle {
                    checked: Preferences.paletteClearQuery
                    label: qsTr("Clear the search when the palette opens")
                    onToggled: value => Preferences.paletteClearQuery = value
                }
            }
            Divider {}
            SettingRow {
                icon: "info"
                title: qsTr("Tips")
                description: qsTr("A tip at the foot of the palette while the search is empty. Each one shows once.")

                Toggle {
                    checked: Preferences.paletteTips
                    label: qsTr("Tips")
                    onToggled: value => Preferences.paletteTips = value
                }
            }
        }
    }
    ShortcutCard {
        backend: page.backend
        shortcut: "toggle-palette"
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
