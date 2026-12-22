// SPDX-License-Identifier: GPL-3.0-or-later
// A button that shows one of many options and opens a list with a search field to choose another,
// where a Segmented would be too long. `options` is a list of {value, label}. The list opens
// inside the window, below the button.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

TextButton {
    id: picker

    property var options: []
    property string current
    property string title // Accessible name.
    property bool open: false
    readonly property var found: {
        const typed = search.text.trim().toLowerCase();
        return options.filter(option => option.label.toLowerCase().includes(typed));
    }
    signal chosen(string value)

    function take(): void {
        const option = found[list.currentIndex];
        open = false;
        if (option)
            chosen(option.value);
    }

    readonly property string chosenLabel: options.find(option => option.value === current)?.label ?? ""

    text: chosenLabel + "  ▾"
    label: title + ": " + chosenLabel
    onClicked: open = !open
    onOpenChanged: {
        if (open) {
            search.text = "";
            list.currentIndex = Math.max(0, options.findIndex(option => option.value === current));
            list.positionViewAtIndex(list.currentIndex, ListView.Center);
            search.startEditing();
        } else {
            forceActiveFocus();
        }
    }

    Rectangle {
        visible: picker.open
        y: picker.height + Tokens.space
        width: 220
        height: 260
        radius: Tokens.radiusCard
        color: Tokens.surface
        border.color: Tokens.border
        Keys.onEscapePressed: picker.open = false
        Keys.onUpPressed: list.decrementCurrentIndex()
        Keys.onDownPressed: list.incrementCurrentIndex()

        MouseArea {
            anchors.fill: parent // Clicks do not reach what is below.
        }
        TextArea {
            id: search

            x: Tokens.padSmall
            y: Tokens.padSmall
            width: parent.width - 2 * x
            singleLine: true
            label: qsTr("Search")
            onEdited: list.currentIndex = 0
            onAccepted: picker.take()
        }
        ListView {
            id: list

            anchors.top: search.bottom
            anchors.bottom: parent.bottom
            anchors.margins: Tokens.padSmall
            x: Tokens.padSmall
            width: parent.width - 2 * x
            clip: true
            model: picker.found
            highlightMoveDuration: 0
            boundsBehavior: Flickable.StopAtBounds
            Accessible.role: Accessible.List
            Accessible.name: picker.title

            delegate: Rectangle {
                id: option

                required property var modelData
                required property int index

                width: ListView.view.width
                height: 30
                radius: Tokens.radiusControl
                color: ListView.isCurrentItem ? Tokens.selected : "transparent"
                Accessible.role: Accessible.ListItem
                Accessible.name: modelData.label
                Accessible.selected: ListView.isCurrentItem

                Text {
                    x: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    text: option.modelData.label
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    textFormat: Text.PlainText
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onPositionChanged: list.currentIndex = option.index
                    onClicked: picker.take()
                }
            }
        }
    }
}
