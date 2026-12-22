// SPDX-License-Identifier: GPL-3.0-or-later
// General: appearance, the command palette, windows and run at login.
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
                description: qsTr("Used for buttons, selection and focus. A theme can bring its own instead.")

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
            Divider {}
            SettingRow {
                icon: "text"
                title: qsTr("Size")
                description: qsTr("Of text and the palette. The desktop's own text size counts too.")

                Segmented {
                    options: [
                        {
                            value: "1",
                            label: qsTr("Normal")
                        },
                        {
                            value: "1.15",
                            label: qsTr("Large")
                        },
                        {
                            value: "1.3",
                            label: qsTr("Larger")
                        }
                    ]
                    current: String(Preferences.interfaceSize)
                    onChosen: value => Preferences.interfaceSize = Number(value)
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
            Divider {
                visible: Preferences.paletteCompact
            }
            SettingRow {
                visible: Preferences.paletteCompact
                icon: "star"
                title: qsTr("Favourites in the compact bar")
                description: qsTr("Shows them as icons at the right. Alt+1 to 9 run them.")

                Toggle {
                    checked: Preferences.paletteCompactFavorites
                    label: qsTr("Favourites in the compact bar")
                    onToggled: value => Preferences.paletteCompactFavorites = value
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
            Divider {}
            SettingRow {
                icon: "search"
                title: qsTr("Matching")
                description: qsTr("How close to a name your letters have to be. Loose finds more, with more that you did not mean.")

                Segmented {
                    options: [
                        {
                            value: "exact",
                            label: qsTr("Exact")
                        },
                        {
                            value: "normal",
                            label: qsTr("Normal")
                        },
                        {
                            value: "loose",
                            label: qsTr("Loose")
                        }
                    ]
                    current: Preferences.paletteMatching
                    onChosen: value => Preferences.paletteMatching = value
                }
            }
            Divider {}
            SettingRow {
                icon: "keyboard"
                title: qsTr("Keys that go through the list")
                description: qsTr("Next to the arrows. With J and K, the actions open with Ctrl+Shift+K.")

                Segmented {
                    options: [
                        {
                            value: "emacs",
                            label: qsTr("Ctrl+N, P")
                        },
                        {
                            value: "vim",
                            label: qsTr("Ctrl+J, K")
                        },
                        {
                            value: "none",
                            label: qsTr("None")
                        }
                    ]
                    current: Preferences.paletteListKeys
                    onChosen: value => Preferences.paletteListKeys = value
                }
            }
            Divider {}
            SettingRow {
                icon: "keyboard"
                title: qsTr("Keys that go a page up or down")
                description: qsTr("Next to Page Up and Page Down.")

                Segmented {
                    options: [
                        {
                            value: "arrows",
                            label: qsTr("Alt+↑, ↓")
                        },
                        {
                            value: "brackets",
                            label: qsTr("Ctrl+[, ]")
                        }
                    ]
                    current: Preferences.palettePageKeys
                    onChosen: value => Preferences.palettePageKeys = value
                }
            }
            Divider {}
            SettingRow {
                icon: "back"
                title: qsTr("Escape in the palette")
                description: qsTr("Step by step clears the search, then goes back, then closes.")

                Segmented {
                    options: [
                        {
                            value: "steps",
                            label: qsTr("Step by step")
                        },
                        {
                            value: "close",
                            label: qsTr("Closes at once")
                        }
                    ]
                    current: Preferences.paletteEscape
                    onChosen: value => Preferences.paletteEscape = value
                }
            }
        }
    }
    ShortcutCard {
        backend: page.backend
        shortcut: "toggle-palette"
    }

    SectionHeader {
        text: qsTr("Windows and warnings")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "back"
                title: qsTr("Escape closes this window")
                description: qsTr("The settings window. Ctrl+W always does.")

                Toggle {
                    checked: Preferences.settingsEscapeCloses
                    label: qsTr("Escape closes this window")
                    onToggled: value => Preferences.settingsEscapeCloses = value
                }
            }
            Divider {}
            SettingRow {
                icon: "trash"
                title: qsTr("Ask before deleting")
                description: qsTr("Before the palette deletes or moves something to the trash. Quitting programs and emptying the trash always ask.")

                Toggle {
                    checked: Preferences.confirmDeleting
                    label: qsTr("Ask before deleting")
                    onToggled: value => Preferences.confirmDeleting = value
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
}
