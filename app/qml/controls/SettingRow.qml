// SPDX-License-Identifier: GPL-3.0-or-later
// One setting: title and description on the left, its control (the child) on the right. A long
// description shows two lines, and the rest after "Show more". In a Column of a Card, a hairline
// parts it from what is above.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: row

    default property alias control: trailing.data
    property string title
    property string description
    property var marks: [] // Words to mark, as what a search found.
    property bool more: false

    width: parent ? parent.width : 0
    height: Math.max(texts.implicitHeight, trailing.childrenRect.height, 24) + 2 * Tokens.space

    Rectangle {
        visible: !row.Positioner.isFirstItem && row.parent instanceof Column
        y: -Math.round((row.parent?.spacing ?? 0) / 2) // qmllint disable missing-property
        width: parent.width
        height: 1
        color: Tokens.border
        opacity: 0.45
    }
    Column {
        id: texts

        anchors.verticalCenter: parent.verticalCenter
        width: row.width - trailing.childrenRect.width - Tokens.padLarge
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
            id: about

            visible: row.description !== ""
            maximumLineCount: row.more || row.marks.length > 0 ? 1000 : 2
            elide: Text.ElideRight
            width: parent.width
            plain: row.description
            marks: row.marks
            color: Tokens.muted
            wrapMode: Text.WordWrap
            font.pointSize: Tokens.textHint
        }
        Text {
            visible: about.visible && (about.truncated || row.more)
            text: row.more ? qsTr("Show less") : qsTr("Show more")
            color: Tokens.text
            font.pointSize: Tokens.textHint
            font.weight: Font.Medium
            font.underline: activeFocus
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: text + ": " + row.title
            Accessible.onPressAction: row.more = !row.more
            Keys.onSpacePressed: row.more = !row.more
            Keys.onReturnPressed: row.more = !row.more

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: row.more = !row.more
            }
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
