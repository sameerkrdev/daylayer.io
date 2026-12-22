// SPDX-License-Identifier: GPL-3.0-or-later
// Finds one setting on any page. `entries` is a list of {page, title, description, place}, where
// `place` says in words where it is. It lies over the window that has it, which sets its size.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

MouseArea {
    id: finder

    property var entries: []
    readonly property var words: field.text.trim().toLowerCase().split(/\s+/).filter(word => word !== "")
    // Every word has to be there; those with all of them in the title come first.
    readonly property var found: {
        if (words.length === 0)
            return [];
        const has = text => words.every(word => text.toLowerCase().includes(word));
        const all = entries.filter(entry => has([entry.title, entry.description, entry.place].join(" ")));
        return [...all.filter(entry => has(entry.title)), ...all.filter(entry => !has(entry.title))].slice(0, 60);
    }
    signal chosen(var entry, var words)

    function start(): void {
        visible = true;
        field.edit();
    }
    function take(): void {
        const entry = found[list.currentIndex];
        if (!entry)
            return;
        visible = false;
        chosen(entry, words);
    }

    visible: false
    onPressed: visible = false
    onWheel: wheel => wheel.accepted = true
    onFoundChanged: list.currentIndex = 0

    Rectangle {
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padLarge
        y: Tokens.padSmall
        width: Math.min(460, parent.width - 2 * Tokens.padLarge)
        height: list.y + (list.visible ? list.height + Tokens.padSmall : 0)
        radius: Tokens.radiusCard
        color: Tokens.surface
        border.color: Tokens.border
        Keys.onEscapePressed: finder.visible = false
        Keys.onUpPressed: list.decrementCurrentIndex()
        Keys.onDownPressed: list.incrementCurrentIndex()

        MouseArea {
            anchors.fill: parent // Clicks here do not close it.
        }
        TextArea {
            id: field

            x: Tokens.padSmall
            y: Tokens.padSmall
            width: parent.width - 2 * x
            singleLine: true
            label: qsTr("Search all settings")
            onAccepted: finder.take()
        }
        Text {
            id: nothing

            visible: finder.words.length > 0 && finder.found.length === 0
            x: Tokens.padMedium
            y: field.y + field.height + Tokens.padSmall
            text: qsTr("Nothing matches")
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        ListView {
            id: list

            visible: count > 0
            x: Tokens.padSmall
            y: field.y + field.height + Tokens.padSmall + (nothing.visible ? nothing.implicitHeight + Tokens.padSmall : 0)
            width: parent.width - 2 * x
            height: Math.min(contentHeight, finder.height - y - 3 * Tokens.padLarge)
            clip: true
            model: finder.found
            highlightMoveDuration: 0
            boundsBehavior: Flickable.StopAtBounds
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Settings that match")

            delegate: Rectangle {
                id: result

                required property var modelData
                required property int index

                width: ListView.view.width
                height: texts.implicitHeight + 2 * Tokens.space
                radius: Tokens.radiusControl
                color: ListView.isCurrentItem ? Tokens.selected : "transparent"
                clip: true
                Accessible.role: Accessible.ListItem
                Accessible.name: modelData.title + ", " + modelData.place
                Accessible.selected: ListView.isCurrentItem

                Column {
                    id: texts

                    x: Tokens.padSmall
                    y: Tokens.space
                    width: parent.width - 2 * x

                    MarkedText {
                        plain: result.modelData.title.replace(/%\d/g, "…")
                        marks: finder.words
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                    }
                    MarkedText {
                        plain: result.modelData.place
                        marks: finder.words
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onPositionChanged: list.currentIndex = result.index
                    onClicked: {
                        list.currentIndex = result.index;
                        finder.take();
                    }
                }
            }
        }
    }
}
