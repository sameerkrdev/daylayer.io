// SPDX-License-Identifier: GPL-3.0-or-later
// A button that shows one of many options and opens a list with a search field to choose another,
// where a Segmented would be too long. `options` is a list of {value, label} and maybe an `icon`,
// the address of a picture. The list lies over
// the rest of the window, so nothing has to make room for it.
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

    // Below the button, or above it where there is no room below; always inside the window.
    function place(): void {
        const window = veil.parent;
        const at = picker.mapToItem(window, 0, 0);
        const below = at.y + picker.height + Tokens.space;
        const y = below + panel.height > window.height ? at.y - Tokens.space - panel.height : below;
        panel.x = Math.max(0, Math.min(at.x, window.width - panel.width - Tokens.padSmall));
        panel.y = Math.max(0, Math.min(y, window.height - panel.height));
    }

    readonly property string chosenLabel: options.find(option => option.value === current)?.label ?? ""

    text: chosenLabel + "  ▾"
    label: title + ": " + chosenLabel
    onClicked: open = !open
    onOpenChanged: {
        if (open) {
            place();
            search.text = "";
            list.currentIndex = Math.max(0, options.findIndex(option => option.value === current));
            list.positionViewAtIndex(list.currentIndex, ListView.Center);
            search.startEditing();
        } else {
            forceActiveFocus();
        }
    }

    MouseArea {
        id: veil

        parent: picker.Window.contentItem ?? picker
        anchors.fill: parent
        visible: picker.open
        z: 1000
        // A click or scrolling anywhere else closes the list.
        onPressed: picker.open = false
        onWheel: picker.open = false

        Rectangle {
            id: panel

            width: 220
            height: Math.min(260, veil.height)
            radius: Tokens.radiusCard
            color: Tokens.surface
            border.color: Tokens.border
            Keys.onShortcutOverride: event => event.accepted = event.key === Qt.Key_Escape
            Keys.onEscapePressed: picker.open = false
            Keys.onUpPressed: list.decrementCurrentIndex()
            Keys.onDownPressed: list.incrementCurrentIndex()

            MouseArea {
                anchors.fill: parent // Clicks and scrolling do not reach what is below.
                onWheel: wheel => wheel.accepted = true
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

                Text {
                    visible: list.count === 0
                    x: Tokens.padSmall
                    y: Tokens.padSmall
                    text: qsTr("Nothing found")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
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

                    Icon {
                        visible: option.modelData.value === picker.current
                        anchors.right: parent.right
                        anchors.rightMargin: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        width: 14
                        height: 14
                        name: "check"
                        color: Tokens.focus
                    }
                    PaletteIcon {
                        visible: source !== ""
                        x: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        width: 18
                        height: 18
                        source: option.modelData.icon ?? ""
                    }
                    Text {
                        x: option.modelData.icon ? 34 : Tokens.padSmall
                        width: parent.width - x - Tokens.padSmall - 20
                        elide: Text.ElideRight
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
}
