// SPDX-License-Identifier: GPL-3.0-or-later
// A picture on the video (one of Preferences.layers()), lying on `video` where it will be in the
// recording. It is dragged to move it; once chosen, its corners resize it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Image {
    id: picture

    property rect video // The recorded area, in the parent's coordinates.
    property var entry: ({}) // {file, x, y, width, height, free}; see Preferences.layers().
    property bool chosen: false
    signal edited(var entry)
    signal picked
    signal removed

    function changed(area) {
        edited(Object.assign({}, entry, {
            x: (area.x - video.x) / video.width,
            y: (area.y - video.y) / video.height,
            width: area.width / video.width,
            height: area.height / video.width
        }));
    }

    x: video.x + entry.x * video.width
    y: video.y + entry.y * video.height
    width: entry.width * video.width
    height: entry.height * video.width
    source: entry.file ?? ""
    sourceSize.width: 1024
    sourceSize.height: 1024
    asynchronous: true
    smooth: true
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("Picture on the video")

    Rectangle {
        anchors.fill: parent
        visible: picture.chosen || move.containsMouse
        color: "transparent"
        border.color: Tokens.focus
        border.width: 1
    }
    MouseArea {
        id: move

        property point grabbed

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        onPressed: mouse => {
            grabbed = Qt.point(mouse.x, mouse.y);
            picture.picked();
        }
        onPositionChanged: mouse => {
            if (!pressed)
                return;
            const p = mapToItem(picture.parent, mouse.x, mouse.y);
            picture.changed(Qt.rect(p.x - grabbed.x, p.y - grabbed.y, picture.width, picture.height));
        }
    }
    ResizeHandles {
        anchors.fill: parent
        visible: picture.chosen
        space: picture.parent
        keepShape: !picture.entry.free
        minimum: 8
        onResized: area => picture.changed(area)
    }
    IconButton {
        visible: picture.chosen
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: Tokens.padSmall // Clear of the corner handles.
        icon: "trash"
        label: qsTr("Take it off the video (Delete)")
        bordered: true
        onActivated: picture.removed()
    }
}
