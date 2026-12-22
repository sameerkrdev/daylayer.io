// SPDX-License-Identifier: GPL-3.0-or-later
// Tools with a switch each, for Daylayer's own and for one MCP server's. What a server wrote about
// its tools is shown as plain text.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: list

    required property AiToolsBackend tools
    property var rows: []
    readonly property var kinds: ({
            reads: qsTr("Reads, without asking"),
            changes: qsTr("Changes something, asks first"),
            sends: qsTr("Sends something, always asks"),
            runs: qsTr("Runs an outside program, always asks")
        })

    spacing: Tokens.padSmall

    Repeater {
        model: list.rows

        SettingRow {
            id: entry

            required property var modelData

            width: list.width
            icon: ({
                    reads: "search",
                    changes: "pen",
                    sends: "link",
                    runs: "code"
                })[modelData.kind]
            title: modelData.title
            description: (modelData.always ? qsTr("Changes something, always allowed") : list.kinds[modelData.kind]) + ".  " + modelData.description

            Row {
                spacing: Tokens.padSmall

                TextButton {
                    visible: entry.modelData.always
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Ask again")
                    label: qsTr("Ask again before %1").arg(entry.modelData.title)
                    onClicked: list.tools.stopAlways(entry.modelData.name)
                }
                Toggle {
                    anchors.verticalCenter: parent.verticalCenter
                    checked: entry.modelData.on
                    label: entry.modelData.title
                    onToggled: value => list.tools.setToolOn(entry.modelData.name, value)
                }
            }
        }
    }
}
