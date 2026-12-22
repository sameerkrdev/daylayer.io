// SPDX-License-Identifier: GPL-3.0-or-later
// One setting: icon, title and description on the left, its control (the child) on the right.
import QtQuick
import Daylayer

Item {
    id: row

    default property alias control: trailing.data
    property string icon
    property string title
    property string description
    property var marks: [] // Words to mark, as what a search found.

    width: parent ? parent.width : 0
    height: Math.max(texts.implicitHeight, trailing.childrenRect.height, 24)

    Icon {
        y: 2
        name: row.icon
        color: Tokens.text
    }
    Column {
        id: texts

        x: 34
        width: row.width - x - trailing.childrenRect.width - Tokens.padLarge
        spacing: 2

        MarkedText {
            width: parent.width
            plain: row.title
            marks: row.marks
            color: Tokens.text
            wrapMode: Text.WordWrap
            font.pointSize: Tokens.textBody
            font.weight: Font.Medium
        }
        MarkedText {
            visible: row.description !== ""
            width: parent.width
            plain: row.description
            marks: row.marks
            color: Tokens.muted
            wrapMode: Text.WordWrap
            font.pointSize: Tokens.textHint
        }
    }
    Item {
        id: trailing

        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: childrenRect.width
        height: childrenRect.height
    }
}
