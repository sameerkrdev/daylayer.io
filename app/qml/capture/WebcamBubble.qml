// SPDX-License-Identifier: GPL-3.0-or-later
// The webcam, live, lying on `video` where it will be in the recording. It can be dragged and,
// when `resizable`, resized by its corners; the wheel makes it larger or smaller.
import QtQuick
import Daylayer

WebcamPreview {
    id: bubble

    property rect video // The recorded area, in the parent's coordinates.
    property real placeX: 1 // See Preferences.webcamX.
    property real placeY: 1
    property real partWidth: 0.25 // See Preferences.webcamWidth.
    property real partHeight: 0.140625
    property string shape: "rounded"
    property bool movable: true
    property bool resizable: false
    property bool keepShape: true
    readonly property rect place: at(placeX, placeY)
    readonly property alias hovered: hover.hovered // The pointer is over it or near its corners.
    readonly property real shapeRadius: ({
            circle: height / 2,
            rounded: height * 0.12
        }[shape] ?? 0)
    signal moved(real x, real y) // Dragged to this placeX and placeY.
    signal resized(real x, real y, real partWidth, real partHeight)
    signal dropped

    // Where it is when it is at (x, y) in the video, with this size.
    function at(x, y, w = partWidth, h = partHeight) {
        const r = RecordingDevices.webcamRect(Qt.size(video.width, video.height), {
            webcamX: x,
            webcamY: y,
            webcamWidth: w,
            webcamHeight: h,
            webcamShape: shape
        });
        return Qt.rect(video.x + r.x, video.y + r.y, r.width, r.height);
    }
    // Its place and size, for `area` in the parent's coordinates.
    function resizeTo(area) {
        const w = area.width / video.width, h = area.height / video.width;
        const first = at(0, 0, w, h), last = at(1, 1, w, h);
        resized(part(area.x, first.x, last.x), part(area.y, first.y, last.y), w, h);
    }
    function grow(steps) {
        const scale = Math.pow(1.1, steps);
        const w = Math.max(0.03, Math.min(1, partWidth * scale));
        resized(placeX, placeY, w, w * partHeight / partWidth);
    }
    // How far `place` is from `from` to `to`, 0 to 1; near a side or the middle: there.
    function part(place, from, to) {
        const p = to > from ? Math.max(0, Math.min(1, (place - from) / (to - from))) : 0;
        const near = [0, 0.5, 1].find(n => Math.abs(p - n) < 0.04);
        return near === undefined ? Math.round(p * 1000) / 1000 : near;
    }

    x: place.x
    y: place.y
    width: place.width
    height: place.height
    radius: shapeRadius
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("Webcam")

    HoverHandler {
        id: hover

        margin: 12
    }

    Text {
        anchors.fill: parent
        anchors.margins: Tokens.padSmall
        visible: bubble.failed
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.WordWrap
        text: qsTr("The webcam did not start.")
        color: "#FFFFFF"
        font.pointSize: Tokens.textHint
    }
    MouseArea {
        property point grabbed

        anchors.fill: parent
        enabled: bubble.movable
        cursorShape: !enabled ? Qt.ArrowCursor : (pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor)
        onPressed: mouse => grabbed = Qt.point(mouse.x, mouse.y)
        onPositionChanged: mouse => {
            const p = mapToItem(bubble.parent, mouse.x, mouse.y);
            const first = bubble.at(0, 0), last = bubble.at(1, 1);
            bubble.moved(bubble.part(p.x - grabbed.x, first.x, last.x), bubble.part(p.y - grabbed.y, first.y, last.y));
        }
        onReleased: bubble.dropped()
        onWheel: wheel => {
            if (bubble.resizable)
                bubble.grow(wheel.angleDelta.y > 0 ? 1 : -1);
        }
    }
    ResizeHandles {
        anchors.fill: parent
        visible: bubble.resizable
        space: bubble.parent
        keepShape: bubble.keepShape || bubble.shape === "circle"
        onResized: area => bubble.resizeTo(area)
        onFinished: bubble.dropped()
    }
}
