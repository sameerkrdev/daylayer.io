// SPDX-License-Identifier: GPL-3.0-or-later
// The monitor's settings: its numbers in GNOME's top bar and its warnings.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property MonitorBackend monitor: backend.monitor

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        SettingRow {
            icon: "monitor"
            title: qsTr("The monitor")
            description: qsTr("What the computer does now and did in the last hour, and every program that runs.")

            TextButton {
                primary: true
                text: qsTr("Open")
                label: qsTr("Open the monitor")
                onClicked: page.monitor.show()
            }
        }
    }
    OtherExtension {
        width: parent.width
        widgets: page.backend.desktopWidgets
        numbers: true
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "power"
                title: qsTr("Numbers in the top bar")
                description: page.monitor.barProblem !== "" ? page.monitor.barProblem : qsTr("Needs Daylayer's GNOME extension. They are read every three seconds, and a click on them opens the monitor.")
            }
            Repeater {
                model: [
                    {
                        key: "monitorBarProcessor",
                        name: qsTr("Processor")
                    },
                    {
                        key: "monitorBarMemory",
                        name: qsTr("Memory")
                    },
                    {
                        key: "monitorBarTemperature",
                        name: qsTr("Temperature")
                    },
                    {
                        key: "monitorBarNetwork",
                        name: qsTr("Network")
                    }
                ]

                SettingRow {
                    id: number

                    required property var modelData

                    icon: ""
                    title: modelData.name

                    Toggle {
                        label: qsTr("%1 in the top bar").arg(number.modelData.name)
                        checked: Preferences[number.modelData.key]
                        onToggled: value => Preferences[number.modelData.key] = value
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
                icon: "bell"
                title: qsTr("Tell me when it is too much")
                description: qsTr("A notification when a number stays above its limit for a minute. 0 is off. While one is on, Daylayer looks every ten seconds.")
            }
            Repeater {
                model: [
                    {
                        key: "monitorLimitProcessor",
                        name: qsTr("Processor"),
                        suffix: " %",
                        to: 100
                    },
                    {
                        key: "monitorLimitMemory",
                        name: qsTr("Memory"),
                        suffix: " %",
                        to: 100
                    },
                    {
                        key: "monitorLimitTemperature",
                        name: qsTr("Temperature of the processor"),
                        suffix: " °C",
                        to: 110
                    }
                ]

                SettingRow {
                    id: limit

                    required property var modelData

                    icon: ""
                    title: modelData.name

                    Stepper {
                        label: qsTr("Limit for %1").arg(limit.modelData.name)
                        value: Preferences[limit.modelData.key]
                        from: 0
                        to: limit.modelData.to
                        stepSize: 5
                        suffix: limit.modelData.suffix
                        boxWidth: 64
                        bordered: true
                        onMoved: value => Preferences[limit.modelData.key] = value
                    }
                }
            }
        }
    }
}
