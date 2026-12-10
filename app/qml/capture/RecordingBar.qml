// SPDX-License-Identifier: GPL-3.0-or-later
// Recording toolbar: elapsed time, pause and resume, drawing on the screen, and stop.
//
// GNOME ignores where a window asks to be, so this is a transparent window maximized over the
// recorded screen's work area, with the toolbar inside it. (Not full screen: GNOME 50 paints black
// behind full-screen windows.) Its input region covers only the toolbar, so clicks elsewhere reach
// the apps below; while drawing it covers the whole window. The toolbar starts where
// Preferences.recordingBarPosition says, moved off the recorded area when there is room, and its
// grip drags it. Anything inside the recorded area is in the video, the toolbar and drawings
// included. A click on another app raises that app above this window.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property CaptureController controller
    property int seconds: 0
    property bool drawing: false
    // The recorded area in this window's coordinates. Wayland does not tell a window where it is,
    // so the window is taken to sit at the bottom right of the screen, below and right of panels.
    // shortcut: right for GNOME's top bar and a left dock; a bottom or right dock shifts the
    // estimate, and the toolbar may then overlap the area. Ask the companion extension (ADR 0004)
    // for the work area when it exists.
    readonly property rect area: Qt.rect(controller.recordArea.x - (Screen.width - width), controller.recordArea.y - (Screen.height - height), controller.recordArea.width, controller.recordArea.height)
    readonly property rect inputArea: drawing ? Qt.rect(0, 0, 0, 0) : Qt.rect(bar.x, bar.y, bar.width, bar.height)

    function clock(total) {
        const pad = n => String(n).padStart(2, "0");
        return pad(Math.floor(total / 3600)) + ":" + pad(Math.floor(total / 60) % 60) + ":" + pad(total % 60);
    }

    // The toolbar's place for the preference. When that covers the recorded area, the toolbar
    // goes just above or below the area instead, if it fits there.
    function homePosition() {
        const margin = Tokens.padLarge;
        const where = Preferences.recordingBarPosition;
        const w = bar.width, h = bar.height;
        const x = where.endsWith("Left") ? margin : (where.endsWith("Right") ? root.width - w - margin : (root.width - w) / 2);
        const top = where.startsWith("top");
        const y = top ? margin : root.height - h - margin;
        const a = root.area;
        if (x >= a.x + a.width || x + w <= a.x || y >= a.y + a.height || y + h <= a.y)
            return Qt.point(x, y);
        const above = a.y - h - Tokens.padSmall, below = a.y + a.height + Tokens.padSmall;
        const fit = (top ? [above, below] : [below, above]).find(c => c >= 0 && c + h <= root.height);
        return Qt.point(x, fit === undefined ? y : fit);
    }

    // Back to the preferred place; dragging the toolbar breaks these bindings until then.
    function placeHome() {
        bar.x = Qt.binding(() => root.homePosition().x);
        bar.y = Qt.binding(() => root.homePosition().y);
    }

    title: qsTr("Daylayer recording")
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    onInputAreaChanged: controller.setInputArea(inputArea)
    onVisibleChanged: controller.setInputArea(inputArea)

    Connections {
        function onRecordingChanged() {
            if (!root.controller.recording)
                return;
            root.seconds = 0;
            root.drawing = false;
            markup.reset();
            root.placeHome();
        }

        target: root.controller
    }

    Timer {
        interval: 1000
        repeat: true
        running: root.controller.recording && !root.controller.paused
        onTriggered: root.seconds += 1
    }

    MarkupCanvas {
        id: markup

        anchors.fill: parent
        active: root.drawing
        handlesPointer: true
        selectNewMarks: false
        onKeyPressed: event => {
            if (event.key === Qt.Key_Escape && root.drawing) {
                root.drawing = false;
                event.accepted = true;
            }
        }
    }

    Panel {
        id: bar

        movable: true
        x: root.homePosition().x
        y: root.homePosition().y

        Column {
            spacing: Tokens.space

            Row {
                spacing: Tokens.space

                Rectangle {
                    visible: root.controller.recording
                    anchors.verticalCenter: parent.verticalCenter
                    width: 10
                    height: 10
                    radius: 5
                    color: root.controller.paused ? Tokens.muted : Tokens.error
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    rightPadding: Tokens.padSmall
                    text: root.controller.recording ? root.clock(root.seconds) + (root.controller.paused ? " " + qsTr("Paused") : "") : root.controller.status
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.features: {
                        "tnum": 1
                    }
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }
                IconButton {
                    visible: root.controller.recording
                    icon: root.controller.paused ? "play" : "pause"
                    label: root.controller.paused ? qsTr("Resume") : qsTr("Pause")
                    tipBelow: bar.y < 40
                    onActivated: root.controller.setPaused(!root.controller.paused)
                }
                IconButton {
                    visible: root.controller.recording
                    icon: "pen"
                    label: root.drawing ? qsTr("Stop drawing (Esc)") : qsTr("Draw on the screen")
                    checked: root.drawing
                    tipBelow: bar.y < 40
                    onActivated: root.drawing = !root.drawing
                }
                IconButton {
                    visible: root.controller.recording
                    icon: "stop"
                    iconColor: Tokens.error
                    filledIcon: true
                    text: qsTr("Stop")
                    label: qsTr("Stop and save")
                    onActivated: root.controller.stopRecording()
                }
                IconButton {
                    visible: !root.controller.recording
                    icon: "close"
                    label: qsTr("Close")
                    tipBelow: bar.y < 40
                    onActivated: root.visible = false
                }
            }
            MarkupToolbar {
                visible: root.drawing
                canvas: markup
            }
        }
    }
}
