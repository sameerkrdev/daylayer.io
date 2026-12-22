// SPDX-License-Identifier: GPL-3.0-or-later
// Colours and mode (SYS-112 to SYS-114): light and dark, accent, Night Light and Daylayer itself.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property LookBackend backend
    readonly property string night: "org.gnome.settings-daemon.plugins.color/"
    readonly property var names: ({
            blue: qsTr("Blue"),
            teal: qsTr("Teal"),
            green: qsTr("Green"),
            yellow: qsTr("Yellow"),
            orange: qsTr("Orange"),
            red: qsTr("Red"),
            pink: qsTr("Pink"),
            purple: qsTr("Purple"),
            slate: qsTr("Slate")
        })
    property string suggested

    // GNOME keeps times as hours, 20.5 for 20:30.
    function timeOf(hours: real): string {
        const minutes = Math.round(hours * 60) % 1440;
        return String(Math.floor(minutes / 60)).padStart(2, "0") + ":" + String(minutes % 60).padStart(2, "0");
    }
    function hoursOf(time: string): real {
        const parts = time.split(":");
        return Number(parts[0]) + Number(parts[1]) / 60;
    }

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            LookPicks {
                backend: page.backend
                key: "org.gnome.desktop.interface/color-scheme"
                icon: "theme"
                title: qsTr("Mode")
                options: [
                    {
                        value: "default",
                        label: qsTr("Light")
                    },
                    {
                        value: "prefer-dark",
                        label: qsTr("Dark")
                    }
                ]
            }
            DarkTimes {
                width: parent.width
            }
            Divider {}
            LookRow {
                id: accents

                backend: page.backend
                key: "org.gnome.desktop.interface/accent-color"
                icon: "accent"
                title: qsTr("Accent colour")

                Row {
                    spacing: 6

                    Repeater {
                        model: Object.keys(page.names)

                        Rectangle {
                            id: dot

                            required property string modelData
                            readonly property bool chosen: accents.value === modelData

                            width: 26
                            height: 26
                            radius: 13
                            color: page.backend.accentHex(modelData)
                            border.color: activeFocus ? Tokens.focus : Tokens.text
                            border.width: activeFocus || chosen ? 2 : 0
                            activeFocusOnTab: true
                            Accessible.role: Accessible.RadioButton
                            Accessible.name: page.names[modelData]
                            Accessible.checked: chosen
                            Accessible.onPressAction: accents.set(modelData)
                            Keys.onSpacePressed: accents.set(modelData)

                            Icon {
                                visible: dot.chosen
                                anchors.centerIn: parent
                                width: 14
                                height: 14
                                name: "check"
                                color: "#FFFFFF"
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: accents.set(dot.modelData)
                            }
                        }
                    }
                }
            }
            SettingRow {
                icon: "image"
                title: qsTr("Accent from the wallpaper")
                description: page.suggested === "" ? qsTr("Looks at the picture on this computer and suggests one.") : qsTr("The nearest accent is %1.").arg(page.names[page.suggested])

                Row {
                    spacing: Tokens.padSmall

                    TextButton {
                        text: qsTr("Suggest")
                        label: qsTr("Suggest an accent from the wallpaper")
                        onClicked: page.suggested = page.backend.suggestedAccent()
                    }
                    TextButton {
                        visible: page.suggested !== ""
                        primary: true
                        text: qsTr("Use it")
                        onClicked: accents.set(page.suggested)
                    }
                }
            }
            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: "org.gnome.desktop.a11y.interface/high-contrast",
                        icon: "theme",
                        title: qsTr("High contrast"),
                        description: qsTr("GNOME's own, with stronger edges and colours.")
                    }
                ]
            }
            SettingRow {
                icon: "swap"
                title: qsTr("Daylayer goes along")
                description: qsTr("Daylayer's windows take the nearest accent and the desktop's mode when you change them here.")

                Toggle {
                    checked: Preferences.lookFollow
                    label: qsTr("Daylayer goes along")
                    onToggled: value => Preferences.lookFollow = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Night Light")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: page.night + "night-light-enabled",
                        icon: "weather",
                        title: qsTr("Night Light"),
                        description: qsTr("GNOME makes the screen warmer in the evening.")
                    }
                ]
            }
            LookSlider {
                backend: page.backend
                key: page.night + "night-light-temperature"
                icon: "accent"
                title: qsTr("Colour temperature")
                description: qsTr("In kelvin. Lower is warmer.")
                from: 1700
                to: 6000
                stepSize: 100
            }
            LookPicks {
                id: when

                readonly property var automatic: page.backend.values[key]

                backend: page.backend
                key: page.night + "night-light-schedule-automatic"
                icon: "timer"
                title: qsTr("When")
                description: qsTr("From sunset to sunrise, GNOME asks its own location service.")
                kind: "flag"
                options: [
                    {
                        value: "false",
                        label: qsTr("Set times")
                    },
                    {
                        value: "true",
                        label: qsTr("Sunset to sunrise")
                    }
                ]
            }
            LookRow {
                id: from

                backend: page.backend
                key: page.night + "night-light-schedule-from"
                visible: value !== undefined && when.automatic === false
                icon: "timer"
                title: qsTr("From and until")

                Row {
                    spacing: Tokens.padSmall

                    TimeField {
                        label: qsTr("Night Light from")
                        time: page.timeOf(from.value ?? 0)
                        onChanged: time => from.set(page.hoursOf(time))
                    }
                    TimeField {
                        label: qsTr("Night Light until")
                        time: page.timeOf(page.backend.values[page.night + "night-light-schedule-to"] ?? 0)
                        onChanged: time => page.backend.change(page.night + "night-light-schedule-to", page.hoursOf(time))
                    }
                }
            }
        }
    }
}
