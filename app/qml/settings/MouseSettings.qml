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
        visible: page.backend.companionRuns && page.backend.desktopParts.missing !== ""
        text: page.backend.desktopParts.missing
    }
    SectionHeader {
        text: qsTr("Finding the pointer")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Shake the mouse to find it")
                description: qsTr("Move it there and back quickly. The screen goes dark but for a light on the pointer.")

                Toggle {
                    checked: Preferences.mouseShake
                    label: qsTr("Shake the mouse to find it")
                    onToggled: value => Preferences.mouseShake = value
                }
            }
            SettingRow {
                visible: Preferences.mouseShake
                title: qsTr("How hard to shake")

                PickList {
                    title: qsTr("How hard to shake")
                    options: [
                        {
                            value: "easy",
                            label: qsTr("A little")
                        },
                        {
                            value: "normal",
                            label: qsTr("Normal")
                        },
                        {
                            value: "hard",
                            label: qsTr("A lot")
                        }
                    ]
                    current: Preferences.mouseShakeEase
                    onChosen: value => Preferences.mouseShakeEase = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Around the pointer")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Ring around the pointer")
                description: qsTr("It goes along and shows each click, for presentations and recordings.")

                Toggle {
                    checked: Preferences.mouseRing
                    label: qsTr("Ring around the pointer")
                    onToggled: value => Preferences.mouseRing = value
                }
            }
            SettingRow {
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
    SectionHeader {
        text: qsTr("Look")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Size")
                description: qsTr("Of the light, the ring and the lines.")

                PickList {
                    title: qsTr("Size")
                    options: [
                        {
                            value: "75",
                            label: qsTr("Small")
                        },
                        {
                            value: "100",
                            label: qsTr("Medium")
                        },
                        {
                            value: "150",
                            label: qsTr("Large")
                        }
                    ]
                    current: String(Preferences.mouseSize)
                    onChosen: value => Preferences.mouseSize = Number(value)
                }
            }
            SettingRow {
                title: qsTr("Colour")
                description: qsTr("Of the ring and the lines.")

                PickList {
                    title: qsTr("Colour")
                    options: [
                        {
                            value: "",
                            label: qsTr("Accent")
                        },
                        {
                            value: "#ffd60a",
                            label: qsTr("Yellow")
                        },
                        {
                            value: "#ff453a",
                            label: qsTr("Red")
                        },
                        {
                            value: "#30d158",
                            label: qsTr("Green")
                        }
                    ]
                    current: Preferences.mouseColor
                    onChosen: value => Preferences.mouseColor = value
                }
            }
        }
    }
}
