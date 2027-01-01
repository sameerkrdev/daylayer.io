// SPDX-License-Identifier: GPL-3.0-or-later
// What Home's search found in all tools, in one list. Each row opens in its tool, or goes to another
// one with "Use in…".
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: list

    required property string query
    required property var found // As Launcher::findEverywhere() gives them.
    readonly property var words: query.split(/\s+/).filter(word => word !== "")

    height: rows.implicitHeight
    radius: Tokens.radiusCard
    color: Tokens.surface
    border.color: Tokens.border

    Column {
        id: rows

        width: parent.width

        Text {
            width: parent.width
            padding: Tokens.padMedium
            text: list.found.length > 0 ? qsTr("Everything with “%1”, in one list").arg(list.query) : qsTr("Nothing with “%1”.").arg(list.query)
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Tokens.text
            font.pointSize: Tokens.textBody
            font.weight: Font.Bold
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
        Repeater {
            model: list.found

            Item {
                id: row

                required property var modelData

                width: rows.width
                height: 50
                Accessible.role: Accessible.ListItem
                Accessible.name: modelData.title
                Accessible.description: modelData.detail

                Rectangle {
                    width: parent.width
                    height: 1
                    color: Tokens.border
                }
                IconTile {
                    id: tile

                    x: Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter
                    size: 30
                    icon: row.modelData.icon
                    tint: row.modelData.tint
                }
                Column {
                    x: tile.x + tile.width + Tokens.padMedium
                    width: buttons.x - x - Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter

                    MarkedText {
                        width: parent.width
                        height: 18 * Tokens.scale
                        clip: true
                        plain: row.modelData.title
                        marks: list.words
                        elide: Text.ElideRight
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                        font.weight: Font.DemiBold
                    }
                    Text {
                        width: parent.width
                        text: row.modelData.detail
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                }
                Row {
                    id: buttons

                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Tokens.padSmall

                    TextButton {
                        property bool done: false

                        text: done ? qsTr("Copied") : row.modelData.label
                        label: qsTr("%1: %2").arg(row.modelData.label).arg(row.modelData.title)
                        onClicked: {
                            done = row.modelData.place === "copy-text";
                            UseIn.send(row.modelData.place, row.modelData.what);
                        }
                    }
                    UseInButton {
                        path: row.modelData.what
                        kind: row.modelData.use
                    }
                }
            }
        }
    }
}
