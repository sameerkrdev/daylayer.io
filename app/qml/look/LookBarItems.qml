// SPDX-License-Identifier: GPL-3.0-or-later
// The places of the top bar's items (SYS-128), in three columns for its left, middle and right.
// An item is dragged to another place, or moved with the arrow keys; the others make room.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: board

    required property LookBackend backend
    readonly property var boxes: ["left", "center", "right"]
    readonly property var titles: [qsTr("Left"), qsTr("Middle"), qsTr("Right")]
    // Names for GNOME's items and Daylayer's; the others bring theirs.
    readonly property var names: ({
            activities: qsTr("Activities"),
            dateMenu: qsTr("Clock"),
            quickSettings: qsTr("System menu"),
            keyboard: qsTr("Keyboard layout"),
            a11y: qsTr("Accessibility"),
            "daylayer-meeting": qsTr("Next meeting"),
            "daylayer-numbers": qsTr("Resource monitor"),
            "daylayer-layouts": qsTr("Window layouts")
        })
    readonly property int headHeight: 30
    readonly property int step: 38
    readonly property real columnWidth: (width - 2 * Tokens.padSmall) / 3
    // The keys in each box, as on the screen: {left: [], center: [], right: []}.
    property var places: ({
            left: [],
            center: [],
            right: []
        })
    // All keys in a fixed order: an item that moves stays the same one and keeps the keyboard.
    property var keys: []
    property string held // The key of the item that is dragged.

    function load(): void {
        const now = {
            left: [],
            center: [],
            right: []
        };
        for (const item of backend.barItems)
            now[item.box]?.push(item.key);
        places = now;
        const all = backend.barItems.map(item => item.key).sort();
        if (JSON.stringify(all) !== JSON.stringify(keys))
            keys = all;
    }
    // {box, index} of an item.
    function placeOf(key: string): var {
        for (const box of boxes) {
            const index = places[box].indexOf(key);
            if (index >= 0)
                return {
                    box: box,
                    index: index
                };
        }
        return {
            box: "right",
            index: 0
        };
    }
    function put(key: string, box: string, index: int): void {
        const next = {};
        for (const one of boxes)
            next[one] = places[one].filter(other => other !== key);
        next[box].splice(Math.max(0, Math.min(index, next[box].length)), 0, key);
        if (JSON.stringify(next) !== JSON.stringify(places))
            places = next;
    }
    function move(key: string, columns: int, rows: int): void {
        const at = placeOf(key);
        const box = boxes[Math.max(0, Math.min(2, boxes.indexOf(at.box) + columns))];
        put(key, box, at.index + rows);
        backend.arrangeBar(places);
    }

    height: headHeight + Math.max(1, ...boxes.map(box => places[box].length)) * step + Tokens.padSmall
    Component.onCompleted: {
        load();
        backend.readBar();
    }

    Connections {
        target: board.backend

        function onBarItemsChanged() {
            if (board.held === "")
                board.load();
        }
    }
    Repeater {
        model: board.boxes

        Rectangle {
            id: column

            required property string modelData
            required property int index

            x: index * (board.columnWidth + Tokens.padSmall)
            width: board.columnWidth
            height: board.height
            radius: Tokens.radiusCard
            color: Tokens.canvas

            Text {
                x: Tokens.padMedium
                height: board.headHeight
                verticalAlignment: Text.AlignVCenter
                text: board.titles[column.index]
                color: Tokens.muted
                font.pointSize: Tokens.textHint
                font.weight: Font.Medium
            }
            Text {
                visible: board.places[column.modelData].length === 0
                x: Tokens.padMedium
                y: board.headHeight
                height: board.step
                verticalAlignment: Text.AlignVCenter
                text: qsTr("Drop an item here")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
        }
    }
    Repeater {
        model: board.keys

        Rectangle {
            id: item

            required property string modelData
            readonly property string key: modelData
            readonly property string name: board.names[key] ?? (board.backend.barItems.find(one => one.key === key)?.name || key)
            readonly property var place: board.placeOf(key)
            readonly property int column: board.boxes.indexOf(place.box)
            readonly property bool isHeld: board.held === key
            property real heldX
            property real heldY

            x: isHeld ? heldX : column * (board.columnWidth + Tokens.padSmall) + Tokens.space
            y: isHeld ? heldY : board.headHeight + place.index * board.step
            z: isHeld ? 2 : 1
            width: board.columnWidth - 2 * Tokens.space
            height: board.step - Tokens.space
            radius: Tokens.radiusControl
            scale: isHeld ? 1.03 : 1
            color: isHeld || mouse.containsMouse ? Tokens.elevated : Tokens.surface
            border.color: activeFocus ? Tokens.focus : Tokens.border
            border.width: activeFocus ? Tokens.focusWidth : 1
            activeFocusOnTab: true
            Accessible.role: Accessible.ListItem
            Accessible.name: qsTr("%1, %2, place %3 of %4").arg(name).arg(board.titles[column]).arg(place.index + 1).arg(board.places[place.box].length)
            Accessible.description: qsTr("The arrow keys move it.")
            Keys.onUpPressed: board.move(key, 0, -1)
            Keys.onDownPressed: board.move(key, 0, 1)
            Keys.onLeftPressed: board.move(key, -1, 0)
            Keys.onRightPressed: board.move(key, 1, 0)

            Behavior on x {
                enabled: !item.isHeld

                Glide {}
            }
            Behavior on y {
                enabled: !item.isHeld

                Glide {}
            }
            Behavior on scale {
                Glide {}
            }

            Icon {
                id: grip

                x: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                width: 14
                height: 14
                name: "move"
                color: Tokens.muted
            }
            Text {
                x: grip.x + grip.width + Tokens.padSmall
                width: parent.width - x - Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                text: item.name
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
            MouseArea {
                id: mouse

                property point from

                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true // The page must not scroll meanwhile.
                cursorShape: item.isHeld ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                onPressed: event => {
                    from = Qt.point(event.x, event.y);
                    item.heldX = item.x;
                    item.heldY = item.y;
                    item.forceActiveFocus();
                    board.held = item.key;
                }
                onPositionChanged: event => {
                    if (!item.isHeld)
                        return;
                    const at = mapToItem(board, event.x, event.y);
                    item.heldX = at.x - from.x;
                    item.heldY = at.y - from.y;
                    const column = Math.max(0, Math.min(2, Math.floor((item.heldX + item.width / 2) / (board.columnWidth + Tokens.padSmall))));
                    board.put(item.key, board.boxes[column], Math.round((item.heldY - board.headHeight) / board.step));
                }
                onReleased: {
                    board.held = "";
                    board.backend.arrangeBar(board.places);
                }
                onCanceled: {
                    board.held = "";
                    board.load();
                }
            }
        }
    }
}
