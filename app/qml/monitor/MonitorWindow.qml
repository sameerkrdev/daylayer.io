// SPDX-License-Identifier: GPL-3.0-or-later
// The resource monitor (see monitor.h): its pages on the left, the chosen one on the right. The
// backend reads only while this window is open and in sight. Ctrl+1 to Ctrl+8 change the page.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property MonitorBackend backend
    property int minutes: 1
    readonly property var pages: [
        {
            page: "overview",
            icon: "grid",
            tint: "#8E8E93",
            label: qsTr("Overview")
        },
        {
            page: "processor",
            icon: "power",
            tint: "#0A84FF",
            label: qsTr("Processor")
        },
        {
            page: "memory",
            icon: "layers",
            tint: "#30B158",
            label: qsTr("Memory")
        },
        {
            page: "graphics",
            icon: "monitor",
            tint: "#AF52DE",
            label: qsTr("Graphics")
        },
        {
            page: "disks",
            icon: "folder",
            tint: "#A2845E",
            label: qsTr("Disks")
        },
        {
            page: "network",
            icon: "link",
            tint: "#32ADE6",
            label: qsTr("Network")
        },
        {
            page: "battery",
            icon: "timer",
            tint: "#FF9F0A",
            label: qsTr("Battery and sensors")
        },
        {
            page: "processes",
            icon: "bullets",
            tint: "#FF453A",
            label: qsTr("Processes")
        }
    ]
    readonly property var current: pages.find(entry => entry.page === backend.page) ?? pages[0]
    readonly property bool listing: backend.page === "processes"

    title: qsTr("Monitor")
    width: 900
    height: 640
    minimumWidth: 640
    minimumHeight: 420
    color: Tokens.canvas
    visible: false

    Shortcut {
        sequences: ["Ctrl+W", "Ctrl+Q"]
        onActivated: root.close()
    }
    Repeater {
        model: root.pages

        Item {
            id: key

            required property var modelData
            required property int index

            Shortcut {
                sequence: "Ctrl+" + (key.index + 1)
                onActivated: root.backend.page = key.modelData.page
            }
        }
    }

    Rectangle {
        id: side

        width: 200
        height: parent.height
        color: Tokens.side

        Column {
            x: Tokens.padSmall
            y: Tokens.padMedium
            width: parent.width - 2 * x
            spacing: 2
            Accessible.role: Accessible.PageTabList
            Accessible.name: qsTr("Pages")

            Repeater {
                model: root.pages

                NavItem {
                    required property var modelData

                    icon: modelData.icon
                    tint: modelData.tint
                    label: modelData.label
                    current: root.backend.page === modelData.page
                    onSelected: root.backend.page = modelData.page
                }
            }
        }
    }
    Item {
        id: body

        Arrive {
            id: turn

            target: body
            from: 1
            rise: 10
        }
        Connections {
            target: root.backend

            function onPageChanged() {
                turn.restart();
            }
        }

        x: side.width + Tokens.padLarge
        width: root.width - x - Tokens.padLarge
        height: root.height

        Text {
            id: heading

            y: Tokens.padLarge
            text: root.current.label
            color: Tokens.text
            font.pointSize: Tokens.textTitle
            font.weight: Font.DemiBold
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
        Segmented {
            visible: !root.listing && root.backend.page !== "battery"
            anchors.right: parent.right
            anchors.verticalCenter: heading.verticalCenter
            options: [
                {
                    value: "1",
                    label: qsTr("1 minute")
                },
                {
                    value: "5",
                    label: qsTr("5 minutes")
                },
                {
                    value: "60",
                    label: qsTr("1 hour")
                }
            ]
            current: String(root.minutes)
            onChosen: value => root.minutes = Number(value)
        }
        Flickable {
            visible: !root.listing
            y: heading.y + heading.height + Tokens.padMedium
            width: parent.width
            height: parent.height - y
            contentHeight: shown.implicitHeight + Tokens.padLarge
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            MonitorPages {
                id: shown

                width: parent.width
                backend: root.backend
                minutes: root.minutes
            }
        }
        Loader {
            active: root.listing
            y: heading.y + heading.height + Tokens.padMedium
            width: parent.width
            height: parent.height - y - Tokens.padLarge

            sourceComponent: MonitorProcesses {
                processes: root.backend.processes
            }
        }
    }
}
