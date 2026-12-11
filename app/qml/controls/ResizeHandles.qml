// SPDX-License-Identifier: GPL-3.0-or-later
// Corner handles that resize the item they fill. Dragging one reports the new rectangle, in the
// coordinates of `space`, with the opposite corner kept where it is. With `keepShape` the width
// and height keep their proportion; Shift turns that off for one drag, or on when it is off.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: handles

    required property Item space // The coordinates of resized().
    property bool keepShape: true
    property real minimum: 24
    signal resized(rect area)
    signal finished

    Repeater {
        model: [Qt.point(0, 0), Qt.point(1, 0), Qt.point(0, 1), Qt.point(1, 1)]

        delegate: Rectangle {
            id: handle

            required property point modelData

            x: modelData.x * handles.width - width / 2
            y: modelData.y * handles.height - height / 2
            width: 12
            height: 12
            radius: 2
            color: Tokens.surface
            border.color: Tokens.focus
            border.width: 2

            MouseArea {
                property rect start
                property point from

                anchors.fill: parent
                anchors.margins: -4
                cursorShape: (handle.modelData.x === handle.modelData.y) ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
                onPressed: mouse => {
                    const target = handles.parent;
                    const corner = target.mapToItem(handles.space, 0, 0);
                    start = Qt.rect(corner.x, corner.y, target.width, target.height);
                    from = mapToItem(handles.space, mouse.x, mouse.y);
                }
                onPositionChanged: mouse => {
                    const p = mapToItem(handles.space, mouse.x, mouse.y);
                    const right = handle.modelData.x === 1, down = handle.modelData.y === 1;
                    let w = Math.max(handles.minimum, start.width + (right ? 1 : -1) * (p.x - from.x));
                    let h = Math.max(handles.minimum, start.height + (down ? 1 : -1) * (p.y - from.y));
                    if (handles.keepShape !== ((mouse.modifiers & Qt.ShiftModifier) !== 0)) {
                        const scale = Math.max(w / start.width, h / start.height);
                        w = start.width * scale;
                        h = start.height * scale;
                    }
                    handles.resized(Qt.rect(right ? start.x : start.x + start.width - w, down ? start.y : start.y + start.height - h, w, h));
                }
                onReleased: handles.finished()
            }
        }
    }
}
