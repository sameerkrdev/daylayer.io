// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property PaletteModel paletteModel
    property string statusText: ""

    function runCurrent() {
        root.statusText = root.paletteModel.run(list.currentIndex);
    }

    title: qsTr("Daylayer")
    width: Tokens.paletteWidth
    height: content.implicitHeight
    flags: Qt.FramelessWindowHint
    color: Tokens.surface
    visible: false

    onVisibleChanged: {
        if (visible) {
            if (Preferences.paletteClearQuery)
                input.clear();
            else
                input.selectAll();
            root.statusText = "";
            input.forceActiveFocus();
        }
    }
    onActiveChanged: {
        if (!active && visible) {
            root.hide();
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: Tokens.border
        border.width: 1
    }

    Column {
        id: content

        width: parent.width
        padding: Tokens.padMedium
        spacing: Tokens.padSmall

        Rectangle {
            width: content.width - 2 * content.padding
            height: input.implicitHeight + 2 * Tokens.padMedium
            radius: Tokens.radiusControl
            color: Tokens.canvas
            border.color: input.activeFocus ? Tokens.focus : Tokens.border
            border.width: input.activeFocus ? Tokens.focusWidth : 1

            TextInput {
                id: input

                anchors.fill: parent
                anchors.margins: Tokens.padMedium
                color: Tokens.text
                selectionColor: Tokens.focus
                font.pointSize: Tokens.textTitle * 0.75
                verticalAlignment: TextInput.AlignVCenter
                Accessible.role: Accessible.EditableText
                Accessible.name: qsTr("Search commands")
                Accessible.description: qsTr("Up and Down choose a result, Enter runs it, Escape closes.")

                onTextChanged: {
                    root.paletteModel.setQuery(text);
                    list.currentIndex = 0;
                    root.statusText = "";
                }
                Keys.onUpPressed: list.decrementCurrentIndex()
                Keys.onDownPressed: list.incrementCurrentIndex()
                Keys.onReturnPressed: root.runCurrent()
                Keys.onEnterPressed: root.runCurrent()
                Keys.onEscapePressed: root.hide()

                Text {
                    anchors.fill: parent
                    verticalAlignment: Text.AlignVCenter
                    visible: input.text.length === 0
                    text: qsTr("Search commands")
                    color: Tokens.muted
                    font: input.font
                    Accessible.ignored: true
                }
            }
        }

        ListView {
            id: list

            width: content.width - 2 * content.padding
            height: Math.max(1, Math.min(count, Tokens.paletteVisibleRows)) * Tokens.paletteRowHeight
            clip: true
            model: root.paletteModel
            keyNavigationWraps: true
            highlightMoveDuration: 0
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Results")

            delegate: Rectangle {
                id: row

                required property int index
                required property string title
                required property string module

                readonly property bool current: ListView.isCurrentItem

                width: ListView.view.width
                height: Tokens.paletteRowHeight
                radius: Tokens.radiusControl
                color: current ? Tokens.elevated : "transparent"
                border.color: Tokens.focus
                border.width: current ? Tokens.focusWidth : 0
                Accessible.role: Accessible.ListItem
                Accessible.name: row.title
                Accessible.selected: row.current

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.title
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                }
                Text {
                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.module
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        list.currentIndex = row.index;
                        root.runCurrent();
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: list.count === 0
                text: qsTr("No matching commands")
                color: Tokens.muted
                font.pointSize: Tokens.textBody
            }
        }

        Text {
            width: content.width - 2 * content.padding
            visible: root.statusText.length > 0
            text: root.statusText
            wrapMode: Text.Wrap
            color: Tokens.muted
            font.pointSize: Tokens.textBody
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
    }
}
