// SPDX-License-Identifier: GPL-3.0-or-later
// "Use in…": hands a file or a text to another of Daylayer's tools, which opens with it. Hidden when
// no tool takes it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

TextButton {
    id: button

    property string path // Or the text, with the kind "text".
    property string kind // As MediaBackend.kindOf() gives it.
    property string without // The tool this window is.
    property bool compact: false // Only the arrow, in a list.
    property bool open: false
    property var places: UseIn.places(kind, without)

    // A window with something unsaved redefines it: saves that and gives its path.
    function pathToUse(): string {
        return path;
    }
    // And one with places of its own redefines this.
    function send(id: string): void {
        UseIn.send(id, pathToUse());
    }
    function take(index: int): void {
        open = false;
        send(places[index].id);
    }

    visible: places.length > 0
    quiet: compact
    icon: "arrow"
    text: compact ? "" : qsTr("Use in…")
    label: qsTr("Use in another tool")
    onClicked: open = !open
    onOpenChanged: {
        if (!open) {
            forceActiveFocus();
            return;
        }
        const at = button.mapToItem(veil.parent, 0, 0);
        const below = at.y + button.height + Tokens.space;
        panel.x = Math.max(Tokens.padSmall, Math.min(at.x + button.width - panel.width, veil.width - panel.width - Tokens.padSmall));
        panel.y = below + panel.height > veil.height ? Math.max(0, at.y - Tokens.space - panel.height) : below;
        arrive.restart();
        list.currentIndex = 0;
        list.forceActiveFocus();
    }

    MouseArea {
        id: veil

        parent: button.Window.contentItem ?? button
        anchors.fill: parent
        visible: button.open
        z: 1000
        onPressed: button.open = false
        onWheel: button.open = false

        Rectangle {
            id: panel

            width: Math.min(veil.width, 300)
            height: list.y + list.contentHeight + Tokens.padSmall
            radius: Tokens.radiusTransient
            color: Tokens.surface
            border.color: Tokens.border
            transformOrigin: Item.TopRight

            Shadow {}
            Arrive {
                id: arrive

                target: panel
            }

            Text {
                id: hint

                x: Tokens.padLarge
                y: Tokens.padMedium
                text: qsTr("It opens there at once, nothing to save first")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            ListView {
                id: list

                x: Tokens.padSmall
                y: hint.y + hint.height + Tokens.padSmall
                width: parent.width - 2 * x
                height: contentHeight
                interactive: false
                keyNavigationEnabled: true // Off by itself without `interactive`.
                model: button.places
                highlightMoveDuration: 0
                Accessible.role: Accessible.List
                Accessible.name: button.label
                Keys.onShortcutOverride: event => event.accepted = event.key === Qt.Key_Escape
                Keys.onEscapePressed: button.open = false
                Keys.onReturnPressed: button.take(currentIndex)
                Keys.onEnterPressed: button.take(currentIndex)
                Keys.onSpacePressed: button.take(currentIndex)

                delegate: Rectangle {
                    id: place

                    required property var modelData
                    required property int index

                    width: ListView.view.width
                    height: 48
                    radius: Tokens.radiusControl
                    color: ListView.isCurrentItem ? Tokens.selected : "transparent"
                    Accessible.role: Accessible.ListItem
                    Accessible.name: modelData.name
                    Accessible.description: modelData.detail

                    IconTile {
                        id: tile

                        x: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        size: 28
                        icon: place.modelData.icon
                        tint: place.modelData.tint
                    }
                    Column {
                        x: tile.x + tile.width + Tokens.padMedium
                        width: parent.width - x - Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter

                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: place.modelData.name
                            color: Tokens.text
                            font.pointSize: Tokens.textBody
                            font.weight: Font.Medium
                        }
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: place.modelData.detail
                            color: Tokens.muted
                            font.pointSize: Tokens.textHint
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onEntered: list.currentIndex = place.index
                        onClicked: button.take(place.index)
                    }
                }
            }
        }
    }
}
