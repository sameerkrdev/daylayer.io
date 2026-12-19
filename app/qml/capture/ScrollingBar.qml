// SPDX-License-Identifier: GPL-3.0-or-later
// The bar of a scrolling screenshot: how tall the picture is, pause while Daylayer scrolls, and
// Stop. A window like RecordingBar's, in the same process.
//
// While Daylayer scrolls, the window takes the pointer everywhere but over the area: scrolling goes
// to what is under the pointer, so it pauses when the pointer leaves the area, as on the way to Stop.
//
// The bar goes below or above the area, or over its bottom when neither has room. Rows there are
// replaced by later pictures, and the last one is taken without the bar (core/capture/scroll_stitcher.h).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property RecordingBackend backend
    readonly property bool problem: backend.problem !== ""
    readonly property bool automatic: backend.options.automatic === true && !problem
    readonly property bool lost: backend.options.lost === true
    property bool held: false // By the Pause button.
    readonly property bool paused: automatic && (held || hover.hovered)
    // As in RecordingBar.
    readonly property point origin: backend.placed ? Qt.point(x - Screen.virtualX, y - Screen.virtualY) : Qt.point(Screen.width - width, Screen.height - height)
    readonly property rect area: Qt.rect(backend.recordArea.x - origin.x, backend.recordArea.y - origin.y, backend.recordArea.width, backend.recordArea.height)
    readonly property list<rect> inputAreas: {
        const areas = [Qt.rect(bar.x, bar.y, bar.width, bar.height)];
        if (automatic) {
            const right = area.x + area.width, bottom = area.y + area.height;
            areas.push(Qt.rect(0, 0, width, area.y), Qt.rect(0, bottom, width, height - bottom), Qt.rect(0, area.y, area.x, area.height), Qt.rect(right, area.y, width - right, area.height));
        }
        return areas.filter(a => a.width > 0 && a.height > 0);
    }
    readonly property string status: {
        if (problem)
            return backend.problem;
        if (backend.starting)
            return qsTr("Starting");
        if (lost)
            return qsTr("Lost the place. Scroll back up a little.");
        const height = qsTr("%1 px").arg(backend.videoSize.height);
        if (!automatic)
            return qsTr("Scroll down slowly") + " · " + height;
        return (paused ? qsTr("Paused") : qsTr("Scrolling")) + " · " + height;
    }

    title: qsTr("Daylayer scrolling screenshot")
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    onInputAreasChanged: backend.setInputAreas(inputAreas)
    onVisibleChanged: backend.setInputAreas(inputAreas)
    onPausedChanged: backend.setPaused(paused)

    HoverHandler {
        id: hover
    }

    // Around the area, not in it.
    Rectangle {
        visible: !root.problem
        x: root.area.x - 4
        y: root.area.y - 4
        width: root.area.width + 8
        height: root.area.height + 8
        color: "transparent"
        border.color: root.lost ? Tokens.error : Tokens.bright
        border.width: 2
    }

    Panel {
        id: bar

        readonly property real below: root.area.y + root.area.height + Tokens.padMedium
        readonly property real above: root.area.y - height - Tokens.padMedium

        x: Math.max(Tokens.padSmall, Math.min(root.width - width - Tokens.padSmall, root.area.x + (root.area.width - width) / 2))
        y: below + height <= root.height ? below : (above >= 0 ? above : Math.min(root.height, root.area.y + root.area.height) - height - Tokens.padMedium)

        Row {
            spacing: Tokens.space

            Text {
                anchors.verticalCenter: parent.verticalCenter
                leftPadding: Tokens.padSmall
                rightPadding: Tokens.padSmall
                text: root.status
                color: root.lost || root.problem ? Tokens.error : Tokens.text
                font.pointSize: Tokens.textBody
                font.features: {
                    "tnum": 1
                }
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
            IconButton {
                visible: root.automatic
                icon: root.held ? "play" : "pause"
                label: root.held ? qsTr("Scroll on, once the pointer is back over the area") : qsTr("Pause")
                onActivated: root.held = !root.held
            }
            IconButton {
                visible: !root.problem
                icon: "stop"
                iconColor: Tokens.error
                filledIcon: true
                text: qsTr("Stop")
                label: qsTr("Stop here and open the picture")
                onActivated: root.backend.stopRecording()
            }
        }
    }
}
