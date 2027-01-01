// SPDX-License-Identifier: GPL-3.0-or-later
// A page of small square tiles under headings with a count, such as the emoji: only the lines on
// the screen are drawn. The palette keeps the keyboard and moves the chosen tile with move().
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer
import "../controls/pointer.js" as Pointer

ListView {
    id: root

    required property PaletteModel paletteModel
    property int columns: 8
    property int currentTile: 0
    property int revision: 0
    // [{heading, count}] and [{first, icons, titles}].
    readonly property var lines: visible && revision >= 0 ? paletteModel.tileLines(columns) : []
    readonly property int line: lines.findIndex(one => one.icons !== undefined && currentTile >= one.first && currentTile < one.first + one.icons.length)
    readonly property int tileCount: revision >= 0 && visible ? paletteModel.rowCount() : 0
    // The chosen one, as a row of the list has it.
    readonly property var chosen: line < 0 ? null : ({
            title: lines[line].titles[currentTile - lines[line].first],
            enterText: paletteModel.actions(currentTile)[0]?.title ?? ""
        })
    signal activated
    signal menuWanted

    // `by` lines up or down, in the same column where there is one.
    function moveLines(by: int): void {
        if (line < 0)
            return;
        const column = currentTile - lines[line].first;
        const step = by < 0 ? -1 : 1;
        let at = line;
        let left = Math.abs(by);
        for (let i = line + step; i >= 0 && i < lines.length && left > 0; i += step) {
            if (lines[i].icons !== undefined) {
                at = i;
                left--;
            }
        }
        currentTile = lines[at].first + Math.min(column, lines[at].icons.length - 1);
    }

    function move(key: int): void {
        if (key === Qt.Key_Up || key === Qt.Key_Down)
            moveLines(key === Qt.Key_Up ? -1 : 1);
        else
            currentTile = Math.max(0, Math.min(tileCount - 1, currentTile + (key === Qt.Key_Left ? -1 : 1)));
    }

    // With the heading over it, for the first line of a section.
    function showChosen(): void {
        if (line < 0)
            return;
        if (lines[line - 1]?.heading !== undefined)
            positionViewAtIndex(line - 1, ListView.Contain);
        positionViewAtIndex(line, ListView.Contain);
    }

    clip: true
    model: lines
    boundsBehavior: Flickable.StopAtBounds

    ScrollThumb {}

    highlightFollowsCurrentItem: false
    Accessible.role: Accessible.List
    Accessible.name: paletteModel.pageTitle
    onLineChanged: showChosen()
    onLinesChanged: Qt.callLater(showChosen)

    Connections {
        function onModelReset() {
            root.revision++;
        }

        target: root.paletteModel
    }

    delegate: Item {
        id: strip

        required property var modelData
        readonly property bool isHeading: modelData.icons === undefined
        readonly property real gap: 8
        readonly property real side: (width - (root.columns - 1) * gap) / root.columns

        width: ListView.view.width
        height: isHeading ? 32 : side + gap

        Row {
            visible: strip.isHeading
            anchors.left: parent.left
            anchors.leftMargin: Tokens.space
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Tokens.space
            spacing: Tokens.padSmall

            Text {
                text: strip.modelData.heading ?? ""
                textFormat: Text.PlainText
                color: Tokens.text
                font.pointSize: Tokens.textHint
                font.weight: Font.Medium
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Text {
                text: strip.modelData.count ?? ""
                color: Tokens.muted
                font.pointSize: Tokens.textHint
                Accessible.ignored: true
            }
        }
        Row {
            spacing: strip.gap

            Repeater {
                model: strip.modelData.icons ?? []

                Rectangle {
                    id: tile

                    required property int index
                    required property string modelData
                    readonly property int row: strip.modelData.first + index
                    readonly property bool chosen: root.currentTile === row

                    width: strip.side
                    height: strip.side
                    radius: Tokens.radiusControl
                    color: chosen ? Tokens.selected : Tokens.elevated
                    border.color: chosen ? Tokens.focus : "transparent"
                    border.width: chosen ? Tokens.focusWidth : 0
                    Accessible.role: Accessible.ListItem
                    Accessible.name: strip.modelData.titles[index]
                    Accessible.selected: chosen
                    Accessible.onPressAction: {
                        root.currentTile = row;
                        root.activated();
                    }

                    PaletteIcon {
                        anchors.centerIn: parent
                        width: parent.width * 0.6
                        height: width
                        source: tile.modelData
                    }
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        cursorShape: Qt.PointingHandCursor
                        onPositionChanged: mouse => {
                            if (Pointer.moved(this, mouse))
                                root.currentTile = tile.row;
                        }
                        onClicked: mouse => {
                            root.currentTile = tile.row;
                            if (mouse.button === Qt.RightButton)
                                root.menuWanted();
                            else
                                root.activated();
                        }
                    }
                }
            }
        }
    }
}
