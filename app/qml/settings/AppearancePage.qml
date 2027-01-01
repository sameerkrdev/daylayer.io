// SPDX-License-Identifier: GPL-3.0-or-later
// Look and feel: light and dark, themes, the accent colour, sizes and the palette's window.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    readonly property var accentNames: ({
            orange: qsTr("Orange"),
            blue: qsTr("Blue"),
            green: qsTr("Green"),
            teal: qsTr("Teal"),
            purple: qsTr("Purple"),
            pink: qsTr("Pink")
        })
    signal opened(string page)

    spacing: Tokens.padMedium

    // The themes for one look, for a PickList; the empty name is Daylayer's own colours.
    function themesFor(dark: bool): var {
        return [
            {
                value: "",
                label: dark ? qsTr("Daylayer dark") : qsTr("Daylayer light"),
                icon: "color:" + Tokens.withDefaults({}, dark).accentFill
            }
        ].concat(ThemeCatalog.all.filter(theme => theme.dark === dark).map(theme => ({
                    value: theme.name,
                    label: theme.name,
                    icon: "color:" + (theme.colors.accentFill ?? theme.colors.canvas)
                })));
    }

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Follow the system's appearance")

                Toggle {
                    checked: Preferences.theme === "system"
                    label: qsTr("Follow the system's appearance")
                    onToggled: value => Preferences.theme = value ? "system" : (Tokens.dark ? "dark" : "light")
                }
            }
            SettingRow {
                visible: Preferences.theme !== "system"
                title: qsTr("Appearance")

                PickList {
                    title: qsTr("Appearance")
                    options: [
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
            SettingRow {
                visible: Preferences.theme !== "light"
                title: qsTr("Dark theme")

                PickList {
                    title: qsTr("Dark theme")
                    options: page.themesFor(true)
                    current: Preferences.themeDark
                    onChosen: value => Preferences.themeDark = value
                }
            }
            SettingRow {
                visible: Preferences.theme !== "dark"
                title: qsTr("Light theme")

                PickList {
                    title: qsTr("Light theme")
                    options: page.themesFor(false)
                    current: Preferences.themeLight
                    onChosen: value => Preferences.themeLight = value
                }
            }
            SettingRow {
                title: qsTr("Theme studio")
                description: qsTr("Edit or create themes, or choose a ready one.")

                TextButton {
                    text: qsTr("Open theme studio")
                    onClicked: page.opened("themes")
                }
            }

            SettingRow {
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
                            Keys.onReturnPressed: Preferences.accentColor = modelData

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

            SettingRow {
                title: qsTr("Interface size")

                Row {
                    spacing: Tokens.space

                    Repeater {
                        model: [[1, qsTr("Default")], [1.15, qsTr("Large")], [1.3, qsTr("Larger")]]

                        IconButton {
                            id: sizeButton

                            required property var modelData

                            width: 40
                            label: modelData[1]
                            checked: Preferences.interfaceSize === modelData[0]
                            onActivated: Preferences.interfaceSize = modelData[0]

                            Text {
                                anchors.centerIn: parent
                                text: qsTr("Aa")
                                color: Tokens.text
                                font.pointSize: 9 * Math.pow(sizeButton.modelData[0], 1.8)
                                font.weight: Font.Medium
                            }
                        }
                    }
                }
            }
            SettingRow {
                title: qsTr("Window mode")
                description: qsTr("Compact shows only the search bar until you type or press Down.")

                Row {
                    spacing: Tokens.padMedium

                    ModePicture {
                        compact: true
                        name: qsTr("Compact")
                        checked: Preferences.paletteCompact
                        onChosen: Preferences.paletteCompact = true
                    }
                    ModePicture {
                        name: qsTr("Expanded")
                        checked: !Preferences.paletteCompact
                        onChosen: Preferences.paletteCompact = false
                    }
                }
            }

            SettingRow {
                visible: Preferences.paletteCompact
                title: qsTr("Show favourites in compact mode")
                description: qsTr("As icons at the right. Alt+1 to 9 run them.")

                Toggle {
                    checked: Preferences.paletteCompactFavorites
                    label: qsTr("Show favourites in compact mode")
                    onToggled: value => Preferences.paletteCompactFavorites = value
                }
            }
        }
    }
}
