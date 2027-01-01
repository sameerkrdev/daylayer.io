// SPDX-License-Identifier: GPL-3.0-or-later
// What lies on the picture in the image editor, the top one first, and the picture itself below.
// A click chooses one; the chosen one can go up and down, be copied and be taken away.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: list

    required property MarkupCanvas canvas

    function nameOf(mark: var): string {
        const words = (mark.text ?? "").trim().replace(/\s+/g, " ");
        if (mark.kind === "emoji")
            return words;
        if (words !== "")
            return qsTr("“%1”").arg(words);
        return mark.kind === "image" ? qsTr("Picture") : MarkupTools.all.find(tool => tool.tool === mark.kind)?.short ?? "";
    }

    Item {
        width: parent.width
        height: Tokens.toolHeight

        SectionHeader {
            anchors.verticalCenter: parent.verticalCenter
            topPadding: 0
            text: qsTr("Layers")
        }
        IconButton {
            anchors.right: parent.right
            visible: list.canvas.marks.length > 0
            icon: "trash"
            label: qsTr("Clear all")
            onActivated: list.canvas.clearMarks()
        }
    }
    ListView {
        id: rows

        width: parent.width
        height: Math.min(contentHeight, 5 * 38)
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        // A count: with the list itself, changing one mark would rebuild them all.
        model: list.canvas.marks.length + 1
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Layers")

        delegate: Rectangle {
            id: row

            required property int index
            readonly property int at: list.canvas.marks.length - 1 - index // -1 for the picture.
            readonly property var mark: list.canvas.marks[at] ?? null
            readonly property bool chosen: mark !== null && list.canvas.selected === at
            readonly property string name: mark ? list.nameOf(mark) : qsTr("Picture")

            function choose(): void {
                list.canvas.chooseTool("");
                list.canvas.selected = at;
                list.canvas.restoreFocus();
            }

            width: ListView.view.width
            height: 38
            radius: Tokens.radiusControl
            color: chosen ? Tokens.selected : (mouse.containsMouse ? Tokens.elevated : "transparent")
            border.color: activeFocus ? Tokens.focus : "transparent"
            border.width: activeFocus ? Tokens.focusWidth : 0
            activeFocusOnTab: true
            Accessible.role: Accessible.ListItem
            Accessible.name: name
            Accessible.selected: chosen
            Accessible.onPressAction: choose()
            Keys.onSpacePressed: choose()

            MouseArea {
                id: mouse

                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: row.choose()
            }
            Icon {
                id: icon

                x: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                width: 18
                height: 18
                name: MarkupTools.all.find(tool => tool.tool === row.mark?.kind)?.icon ?? "image"
                color: Tokens.muted
            }
            Text {
                x: icon.x + icon.width + Tokens.padSmall
                width: (row.chosen ? order.x : parent.width) - x - Tokens.space
                anchors.verticalCenter: parent.verticalCenter
                text: row.name
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
            Row {
                id: order

                visible: row.chosen
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter

                IconButton {
                    width: 30
                    icon: "forward"
                    label: qsTr("Bring forward (Ctrl+])")
                    enabled: row.at < list.canvas.marks.length - 1
                    onActivated: list.canvas.restack("forward")
                }
                IconButton {
                    width: 30
                    icon: "backward"
                    label: qsTr("Send backward (Ctrl+[)")
                    enabled: row.at > 0
                    onActivated: list.canvas.restack("backward")
                }
                IconButton {
                    width: 30
                    icon: "duplicate"
                    label: qsTr("Duplicate")
                    onActivated: list.canvas.duplicateSelected()
                }
                IconButton {
                    width: 30
                    icon: "trash"
                    label: qsTr("Delete (Del)")
                    onActivated: list.canvas.removeMark(row.at)
                }
            }
        }
    }
}
