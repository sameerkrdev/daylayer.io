// SPDX-License-Identifier: GPL-3.0-or-later
// What lies over the picture in the image editor while an area or a place on it is chosen:
//   tool "crop"   an area that can be moved and resized, until crop() is called
//   tool "cover"  each area that is drawn is filled from its surroundings
//   tool "clear"  each click makes a colour see-through
// edited() has the change and its options as edited() in app/picture_edit.h takes them.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: root

    property string tool: ""
    required property real fit // Pixels here for one of the picture.
    property real ratio: 0 // Of the area to crop, width to height; 0 for any.
    property real tolerance: 0.12
    property bool everywhere: false
    property rect area // In pixels of the picture.
    signal edited(string change, var options)

    readonly property real wide: width / fit
    readonly property real high: height / fit

    function crop(): void {
        edited("crop", rounded(area));
    }
    function rounded(rect: rect): var {
        return {
            x: Math.round(rect.x),
            y: Math.round(rect.y),
            width: Math.round(rect.width),
            height: Math.round(rect.height)
        };
    }
    // The largest area of that shape, around the middle of the one there is.
    function shapeArea(): void {
        if (ratio <= 0) {
            area = Qt.rect(0, 0, wide, high);
            return;
        }
        const width = Math.min(wide, high * ratio);
        area = Qt.rect((wide - width) / 2, (high - width / ratio) / 2, width, width / ratio);
    }

    visible: tool !== ""
    onToolChanged: {
        area = Qt.rect(0, 0, 0, 0);
        if (tool === "crop")
            shapeArea();
    }
    onRatioChanged: if (tool === "crop")
        shapeArea()

    MouseArea {
        property point from

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: root.tool === "crop" ? Qt.ArrowCursor : Qt.CrossCursor
        onPressed: mouse => {
            from = Qt.point(mouse.x / root.fit, mouse.y / root.fit);
            if (root.tool === "cover")
                root.area = Qt.rect(from.x, from.y, 0, 0);
        }
        onPositionChanged: mouse => {
            if (!pressed || root.tool !== "cover")
                return;
            const x = Math.max(0, Math.min(root.wide, mouse.x / root.fit));
            const y = Math.max(0, Math.min(root.high, mouse.y / root.fit));
            root.area = Qt.rect(Math.min(x, from.x), Math.min(y, from.y), Math.abs(x - from.x), Math.abs(y - from.y));
        }
        onReleased: {
            if (root.tool === "clear") {
                root.edited("clear", {
                    x: Math.floor(from.x),
                    y: Math.floor(from.y),
                    tolerance: root.tolerance,
                    everywhere: root.everywhere
                });
            } else if (root.tool === "cover") {
                const area = root.rounded(root.area);
                root.area = Qt.rect(0, 0, 0, 0);
                if (area.width > 1 && area.height > 1)
                    root.edited("cover", area);
            }
        }
    }
    // Darker around what is kept.
    Repeater {
        model: root.tool === "crop" ? [Qt.rect(0, 0, root.width, frame.y), Qt.rect(0, frame.y + frame.height, root.width, root.height - frame.y - frame.height), Qt.rect(0, frame.y, frame.x, frame.height), Qt.rect(frame.x + frame.width, frame.y, root.width - frame.x - frame.width, frame.height)] : []

        Rectangle {
            required property rect modelData

            x: modelData.x
            y: modelData.y
            width: modelData.width
            height: modelData.height
            color: "#99000000"
        }
    }
    Rectangle {
        id: frame

        visible: root.area.width > 0
        x: root.area.x * root.fit
        y: root.area.y * root.fit
        width: root.area.width * root.fit
        height: root.area.height * root.fit
        color: "transparent"
        border.color: Tokens.focus
        border.width: 2

        Repeater {
            // Thirds, to place things by.
            model: root.tool === "crop" ? 4 : 0

            Rectangle {
                required property int index
                readonly property bool upright: index < 2
                readonly property real at: (index % 2 + 1) / 3

                x: upright ? at * frame.width : 0
                y: upright ? 0 : at * frame.height
                width: upright ? 1 : frame.width
                height: upright ? frame.height : 1
                color: "#80FFFFFF"
            }
        }
        MouseArea {
            property point from
            property rect start

            enabled: root.tool === "crop"
            anchors.fill: parent
            cursorShape: Qt.SizeAllCursor
            onPressed: mouse => {
                from = mapToItem(root, mouse.x, mouse.y);
                start = root.area;
            }
            onPositionChanged: mouse => {
                const to = mapToItem(root, mouse.x, mouse.y);
                root.area = Qt.rect(Math.max(0, Math.min(root.wide - start.width, start.x + (to.x - from.x) / root.fit)), Math.max(0, Math.min(root.high - start.height, start.y + (to.y - from.y) / root.fit)), start.width, start.height);
            }
        }
        ResizeHandles {
            anchors.fill: parent
            visible: root.tool === "crop"
            space: root
            keepShape: root.ratio > 0
            minimum: 16
            onResized: wanted => {
                const left = Math.max(0, wanted.x), top = Math.max(0, wanted.y);
                const right = Math.min(root.width, wanted.x + wanted.width), bottom = Math.min(root.height, wanted.y + wanted.height);
                // With a fixed shape a corner outside would change it.
                if (keepShape && (left !== wanted.x || top !== wanted.y || right < wanted.x + wanted.width - 0.5 || bottom < wanted.y + wanted.height - 0.5))
                    return;
                root.area = Qt.rect(left / root.fit, top / root.fit, (right - left) / root.fit, (bottom - top) / root.fit);
            }
        }
    }
}
