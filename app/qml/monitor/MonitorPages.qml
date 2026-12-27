// SPDX-License-Identifier: GPL-3.0-or-later
// What the monitor's pages show, but for the processes: graphs, then facts in cards.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: pages

    required property MonitorBackend backend
    property int minutes: 1
    readonly property string page: backend.page
    readonly property var now: backend.now
    readonly property bool overview: page === "overview"

    // The number of the reading is only there so that this is worked out again with each.
    function past(reading: int, name: string): var {
        return reading < 0 ? [] : backend.history(name, minutes, minutes === 1 ? 60 : 120);
    }

    spacing: Tokens.padMedium

    component Facts: Card {
        id: facts

        property string title
        property var rows: [] // [{name, value}]
        property real part: -1 // Draws how full something is.
        property bool warns: false // That it is nearly full.

        width: parent ? parent.width : 0

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            Text {
                visible: text !== ""
                width: parent.width
                text: facts.title
                textFormat: Text.PlainText
                color: Tokens.text
                elide: Text.ElideRight
                font.pointSize: Tokens.textBody
                font.weight: Font.Medium
            }
            Rectangle {
                visible: facts.part >= 0
                width: parent.width
                height: 6
                radius: 3
                color: Tokens.fill

                Rectangle {
                    width: Math.max(parent.height, parent.width * Math.min(1, facts.part))
                    height: parent.height
                    radius: parent.radius
                    color: facts.warns && facts.part > 0.9 ? Tokens.error : Tokens.accentFill
                }
            }
            Repeater {
                model: facts.rows

                Item {
                    id: fact

                    required property var modelData

                    width: facts.width - 2 * Tokens.padLarge
                    height: Math.max(name.height, value.height)
                    Accessible.role: Accessible.StaticText
                    Accessible.name: modelData.name + ": " + modelData.value

                    Text {
                        id: name

                        width: parent.width * 0.5
                        text: fact.modelData.name
                        textFormat: Text.PlainText
                        color: Tokens.muted
                        wrapMode: Text.Wrap
                        font.pointSize: Tokens.textBody
                    }
                    Text {
                        id: value

                        x: parent.width * 0.5
                        width: parent.width * 0.5
                        text: fact.modelData.value
                        textFormat: Text.PlainText
                        color: Tokens.text
                        horizontalAlignment: Text.AlignRight
                        wrapMode: Text.WrapAnywhere
                        font.pointSize: Tokens.textBody
                    }
                }
            }
        }
    }
    component Nothing: Text {
        width: parent ? parent.width : 0
        color: Tokens.muted
        wrapMode: Text.Wrap
        font.pointSize: Tokens.textBody
    }

    // Processor, memory, network and disk side by side where there is room.
    Grid {
        id: graphs

        readonly property real cell: columns === 1 ? pages.width : (pages.width - spacing) / 2

        // Side by side they are all as high as the highest.
        readonly property real tallest: columns === 1 ? 0 : Math.max(0, ...children.filter(card => card.visible && card.natural !== undefined).map(card => card.natural))

        columns: pages.overview && pages.width > 560 ? 2 : 1
        spacing: Tokens.padMedium

        MonitorGraph {
            visible: pages.overview || pages.page === "processor"
            width: graphs.cell
            height: Math.max(natural, graphs.tallest)
            title: qsTr("Processor")
            value: pages.now.processor + (pages.now.temperature !== "" ? "  " + pages.now.temperature : "")
            detail: pages.now.name + (pages.now.clock !== "" ? ", " + pages.now.clock : "")
            lines: visible ? [pages.past(pages.backend.reading, "processor")] : []
        }
        MonitorGraph {
            visible: pages.overview || pages.page === "memory"
            width: graphs.cell
            height: Math.max(natural, graphs.tallest)
            title: qsTr("Memory")
            value: pages.now.memory
            detail: pages.now.memoryText + (pages.now.hasSwap ? qsTr(". Grey: swap, %1").arg(pages.now.swap) : "")
            lines: visible ? [pages.past(pages.backend.reading, "memory"), pages.now.hasSwap ? pages.past(pages.backend.reading, "swap") : []] : []
        }
        MonitorGraph {
            visible: (pages.overview || pages.page === "graphics") && pages.now.graphics !== undefined
            width: graphs.cell
            height: Math.max(natural, graphs.tallest)
            title: qsTr("Graphics")
            value: pages.now.graphics ?? ""
            lines: visible ? [pages.past(pages.backend.reading, "graphics")] : []
        }
        MonitorGraph {
            visible: pages.overview || pages.page === "network"
            width: graphs.cell
            height: Math.max(natural, graphs.tallest)
            title: qsTr("Network")
            value: pages.now.network
            detail: qsTr("Grey: sent. Top of the graph: %1").arg(pages.backend.rateText(highest))
            most: 0
            lines: visible ? [pages.past(pages.backend.reading, "down"), pages.past(pages.backend.reading, "up")] : []
        }
        MonitorGraph {
            visible: pages.overview || pages.page === "disks"
            width: graphs.cell
            height: Math.max(natural, graphs.tallest)
            title: qsTr("Disks")
            value: pages.now.disk
            detail: qsTr("Grey: written. Top of the graph: %1").arg(pages.backend.rateText(highest))
            most: 0
            lines: visible ? [pages.past(pages.backend.reading, "read"), pages.past(pages.backend.reading, "write")] : []
        }
        Card {
            id: busiest

            readonly property real natural: programs.height + 2 * Tokens.padLarge

            visible: pages.overview
            width: graphs.cell
            height: Math.max(natural, graphs.tallest)
            clickable: true
            Accessible.name: qsTr("Busiest apps. Show all processes")
            onClicked: pages.backend.page = "processes"

            Column {
                id: programs

                width: parent.width
                spacing: Tokens.space

                Text {
                    text: qsTr("Busiest apps")
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: Font.Medium
                }
                Repeater {
                    model: busiest.visible && pages.backend.reading >= 0 ? pages.backend.processes.busiest(5) : []

                    Item {
                        id: program

                        required property var modelData

                        width: programs.width
                        height: 20

                        Text {
                            width: parent.width - 60
                            text: program.modelData.name
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: Tokens.muted
                            font.pointSize: Tokens.textBody
                        }
                        Text {
                            anchors.right: parent.right
                            text: Math.round(program.modelData.processor * 100) + " %"
                            color: Tokens.text
                            font.pointSize: Tokens.textBody
                        }
                    }
                }
            }
        }
        MonitorGraph {
            visible: pages.page === "processor" && pages.now.temperature !== ""
            width: graphs.cell
            height: Math.max(natural, graphs.tallest)
            title: qsTr("Temperature")
            value: pages.now.temperature
            detail: qsTr("Top of the graph: 110 °C")
            most: 110
            lines: visible ? [pages.past(pages.backend.reading, "temperature")] : []
        }
    }

    Facts {
        visible: pages.overview || pages.page === "processor"
        rows: [
            {
                name: qsTr("Average load of the last 1, 5 and 15 minutes"),
                value: pages.now.load
            },
            {
                name: qsTr("On for"),
                value: pages.now.uptime
            }
        ]
    }
    Grid {
        id: cores

        visible: pages.page === "processor"
        columns: Math.max(1, Math.floor(pages.width / 130))
        spacing: Tokens.padSmall

        Repeater {
            model: cores.visible ? pages.backend.cores.length : 0

            Rectangle {
                id: core

                required property int index
                readonly property var about: pages.backend.cores[index] ?? ({
                        name: "",
                        part: 0,
                        text: "",
                        clock: ""
                    })

                width: (pages.width - (cores.columns - 1) * cores.spacing) / cores.columns
                height: 52
                radius: Tokens.radiusControl
                color: Tokens.surface
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Core %1: %2, %3").arg(about.name).arg(about.text).arg(about.clock)

                Text {
                    x: Tokens.padSmall
                    y: Tokens.padSmall
                    text: core.about.name + "   " + core.about.text
                    color: Tokens.text
                    font.pointSize: Tokens.textHint
                }
                Text {
                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padSmall
                    y: Tokens.padSmall
                    text: core.about.clock
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                Rectangle {
                    x: Tokens.padSmall
                    y: parent.height - height - Tokens.padSmall
                    width: parent.width - 2 * x
                    height: 6
                    radius: 3
                    color: Tokens.fill

                    Rectangle {
                        width: parent.width * core.about.part
                        height: parent.height
                        radius: parent.radius
                        color: Tokens.accentFill
                    }
                }
            }
        }
    }
    Facts {
        visible: pages.page === "memory"
        rows: visible ? pages.backend.memory : []
    }
    Repeater {
        model: pages.page === "graphics" ? pages.backend.graphics : []

        Facts {
            required property var modelData

            title: modelData.name
            rows: modelData.facts
        }
    }
    Nothing {
        visible: pages.page === "graphics"
        text: pages.backend.graphics.length === 0 ? qsTr("The driver of your graphics card tells nothing without administrator rights, or the card is asleep.") : qsTr("Only what the driver tells everyone. A card that sleeps is not woken to ask it.")
    }
    Repeater {
        model: pages.page === "disks" ? pages.backend.volumes : []

        Facts {
            required property var modelData

            title: modelData.name
            part: modelData.part
            warns: true
            rows: [
                {
                    name: modelData.path,
                    value: modelData.text
                }
            ]
        }
    }
    Repeater {
        model: pages.page === "disks" ? pages.backend.disks : []

        Facts {
            required property var modelData

            title: modelData.name
            rows: [
                {
                    name: qsTr("Reads"),
                    value: modelData.read
                },
                {
                    name: qsTr("Writes"),
                    value: modelData.write
                }
            ]
        }
    }
    Repeater {
        model: pages.page === "network" ? pages.backend.networks : []

        Facts {
            required property var modelData

            title: modelData.kind + " (" + modelData.name + ")"
            rows: [
                {
                    name: qsTr("Receives"),
                    value: modelData.down
                },
                {
                    name: qsTr("Sends"),
                    value: modelData.up
                },
                {
                    name: qsTr("Address"),
                    value: modelData.address !== "" ? modelData.address : qsTr("none")
                }
            ]
        }
    }
    Repeater {
        model: pages.page === "battery" ? pages.backend.batteries : []

        Facts {
            required property var modelData

            title: modelData.name + ": " + modelData.text
            part: modelData.part
            rows: modelData.facts
        }
    }
    Nothing {
        visible: pages.page === "battery" && pages.backend.batteries.length === 0
        text: qsTr("No battery was found.")
    }
    Facts {
        visible: pages.page === "battery" && pages.backend.sensors.length > 0
        title: qsTr("Sensors")
        rows: visible ? pages.backend.sensors : []
    }
}
