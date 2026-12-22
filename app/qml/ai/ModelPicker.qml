// SPDX-License-Identifier: GPL-3.0-or-later
// A list of the models that can answer, with a search field. Each says where the text goes.
// `extra` rows, [{ref, label, where}], come first, such as "Automatic".
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: picker

    required property AiBackend backend
    property string current
    property var extra: []
    readonly property var found: {
        const words = search.text.toLowerCase().split(/\s+/);
        return extra.concat(backend.models).filter(entry => words.every(word => entry.label.toLowerCase().includes(word)));
    }
    signal chosen(string ref)
    signal closed

    function open() {
        search.clear();
        list.currentIndex = Math.max(0, found.findIndex(entry => entry.ref === current));
        list.positionViewAtIndex(list.currentIndex, ListView.Center);
        search.forceActiveFocus();
    }

    onVisibleChanged: if (visible)
        open()

    implicitWidth: 380
    implicitHeight: 300
    radius: Tokens.radiusCard
    color: Tokens.surface
    border.color: Tokens.border

    TextInput {
        id: search

        x: Tokens.padMedium
        width: parent.width - 2 * x
        height: 40
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        color: Tokens.text
        selectionColor: Tokens.focus
        selectedTextColor: Tokens.surface
        font.pointSize: Tokens.textBody
        Accessible.role: Accessible.EditableText
        Accessible.name: qsTr("Search models")
        onTextEdited: list.currentIndex = 0
        Keys.onUpPressed: list.decrementCurrentIndex()
        Keys.onDownPressed: list.incrementCurrentIndex()
        Keys.onEscapePressed: picker.closed()
        onAccepted: if (picker.found[list.currentIndex])
            picker.chosen(picker.found[list.currentIndex].ref)

        Text {
            visible: search.text === ""
            anchors.verticalCenter: parent.verticalCenter
            text: search.Accessible.name
            color: Tokens.muted
            font: search.font
            Accessible.ignored: true
        }
    }
    Divider {
        y: 40
        width: parent.width
    }
    ListView {
        id: list

        x: Tokens.space
        y: 41 + Tokens.space
        width: parent.width - 2 * x
        height: parent.height - y - Tokens.space
        clip: true
        model: picker.found
        highlightMoveDuration: 0
        boundsBehavior: Flickable.StopAtBounds
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Models")

        delegate: Rectangle {
            id: row

            required property var modelData
            required property int index

            width: ListView.view.width
            height: 42
            radius: Tokens.radiusControl
            color: ListView.isCurrentItem ? Tokens.selected : "transparent"
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.label
            Accessible.description: modelData.where
            Accessible.selected: modelData.ref === picker.current

            Column {
                x: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - 2 * x - 22

                Text {
                    width: parent.width
                    text: row.modelData.label
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                }
                Text {
                    width: parent.width
                    text: row.modelData.where
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }
            Icon {
                visible: row.modelData.ref === picker.current
                anchors.right: parent.right
                anchors.rightMargin: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                name: "check"
                color: Tokens.focus
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onPositionChanged: list.currentIndex = row.index
                onClicked: picker.chosen(row.modelData.ref)
            }
        }
    }
}
