// SPDX-License-Identifier: GPL-3.0-or-later
// One line of the monitor's list of programs.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: row

    required property var entry
    required property int index
    property real nameWidth
    property var widths: [] // Of the number, the processor and the memory.
    property bool current: false
    signal picked

    height: 30
    radius: Tokens.radiusControl
    color: current ? Tokens.selected : (mouse.containsMouse ? Tokens.elevated : "transparent")
    Accessible.role: Accessible.ListItem
    Accessible.name: qsTr("%1, processor %2, memory %3").arg(entry.name).arg(entry.processor).arg(entry.memory)
    Accessible.selected: current

    Image {
        id: picture

        x: Tokens.padSmall + Math.min(12, row.entry.depth) * 14
        anchors.verticalCenter: parent.verticalCenter
        width: 18
        height: 18
        sourceSize: Qt.size(36, 36)
        asynchronous: true
        source: row.entry.icon !== "" ? "image://app-icon/" + encodeURI(row.entry.icon).replace(/#/g, "%23") : ""
    }
    Text {
        x: picture.x + picture.width + Tokens.padSmall
        width: row.nameWidth + Tokens.padSmall - x
        anchors.verticalCenter: parent.verticalCenter
        text: row.entry.name + (row.entry.count > 1 ? "  (" + row.entry.count + ")" : "")
        textFormat: Text.PlainText
        color: row.entry.own ? Tokens.text : Tokens.muted
        elide: Text.ElideRight
        font.pointSize: Tokens.textBody
    }
    Row {
        x: Tokens.padSmall + row.nameWidth
        anchors.verticalCenter: parent.verticalCenter

        Repeater {
            model: [row.entry.pid, row.entry.processor, row.entry.memory]

            Text {
                required property string modelData
                required property int index

                width: row.widths[index]
                text: modelData
                color: index === 0 ? Tokens.muted : Tokens.text
                horizontalAlignment: Text.AlignRight
                font.pointSize: Tokens.textBody
                font.features: ({
                        "tnum": 1
                    })
            }
        }
    }
    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        onClicked: row.picked()
    }
}
