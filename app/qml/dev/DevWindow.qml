// SPDX-License-Identifier: GPL-3.0-or-later
// The tools for developers (see dev_tools.h): the pages on the left, the chosen one on the right.
// Each page is made when it is first opened and stays, so that nothing typed is lost.
// Ctrl+1 to Ctrl+5 change the page.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property DevTools backend
    readonly property var pages: [
        {
            page: "data",
            icon: "layers",
            tint: "#0A84FF",
            label: qsTr("Databases")
        },
        {
            page: "requests",
            icon: "link",
            tint: "#FF9F0A",
            label: qsTr("Web requests")
        },
        {
            page: "containers",
            icon: "box",
            tint: "#32ADE6",
            label: qsTr("Docker")
        },
        {
            page: "cluster",
            icon: "grid",
            tint: "#5E5CE6",
            label: qsTr("Kubernetes")
        },
        {
            page: "text",
            icon: "text",
            tint: "#30B158",
            label: qsTr("Text")
        }
    ]
    readonly property var current: pages.find(entry => entry.page === backend.page) ?? pages[0]

    title: qsTr("Developer tools")
    width: 1180
    height: 740
    minimumWidth: 860
    minimumHeight: 520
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

        width: 170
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

    component Page: Loader {
        id: loaderPage

        required property string page

        property bool wanted: false
        readonly property bool here: root.backend.page === page

        x: side.width + Tokens.padLarge
        y: Tokens.padLarge
        width: root.width - x - Tokens.padLarge
        height: root.height - 2 * Tokens.padLarge
        active: wanted
        visible: here
        onHereChanged: {
            wanted = wanted || here;
            if (here)
                turn.restart();
        }
        Component.onCompleted: wanted = here

        Arrive {
            id: turn

            target: loaderPage
            from: 1
            rise: 10
        }
    }

    Page {
        page: "data"

        sourceComponent: DataPage {
            tools: root.backend
        }
    }
    Page {
        page: "requests"

        sourceComponent: RequestPage {
            tools: root.backend
        }
    }
    Page {
        page: "containers"

        sourceComponent: ContainersPage {
            backend: root.backend.containers
            shown: root.backend.page === "containers" && root.visible && root.visibility !== Window.Minimized
        }
    }
    Page {
        page: "cluster"

        sourceComponent: ContainersPage {
            backend: root.backend.cluster
            shown: root.backend.page === "cluster" && root.visible && root.visibility !== Window.Minimized
        }
    }
    Page {
        page: "text"

        sourceComponent: TextPage {
            tools: root.backend
        }
    }
}
