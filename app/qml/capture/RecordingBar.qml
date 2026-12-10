// SPDX-License-Identifier: GPL-3.0-or-later
// Recording toolbar: elapsed time, pause and resume, drawing on the screen, and stop. C++ hides it
// shortly after Stop.
//
// GNOME ignores where a window asks to be, so this is a transparent window maximized over the
// recorded screen's work area, with the toolbar inside it. (Not full screen: GNOME 50 paints black
// behind full-screen windows.) Its input region covers only the toolbar, so clicks elsewhere reach
// the apps below; while drawing it covers the whole window. The toolbar starts where
// Preferences.recordingBarPosition says, in a row or (recordingBarVertical) a narrow block, moved off the recorded area when there is room, and its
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
    // A status is a problem with the recording. It takes the place of the controls, in a row.
    readonly property bool problem: controller.status !== ""
    readonly property bool vertical: Preferences.recordingBarVertical && !problem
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

    // Without the hours until there are some, for the narrow toolbar.
    function shortClock(total) {
        return total < 3600 ? clock(total).slice(3) : clock(total);
    }

    // The toolbar's place for the preference. When that covers the recorded area, the toolbar
    // goes just outside the area instead, if it fits there.
    function homePosition() {
        const margin = Tokens.padLarge;
        const where = Preferences.recordingBarPosition;
        const w = bar.width, h = bar.height;
        const x = /left$/i.test(where) ? margin : (/right$/i.test(where) ? root.width - w - margin : Math.round((root.width - w) / 2));
        const y = where.startsWith("top") ? margin : (where.startsWith("bottom") ? root.height - h - margin : Math.round((root.height - h) / 2));
        const a = root.area;
        if (x >= a.x + a.width || x + w <= a.x || y >= a.y + a.height || y + h <= a.y)
            return Qt.point(x, y);
        const above = Qt.point(x, a.y - h - Tokens.padSmall), below = Qt.point(x, a.y + a.height + Tokens.padSmall);
        const left = Qt.point(a.x - w - Tokens.padSmall, y), right = Qt.point(a.x + a.width + Tokens.padSmall, y);
        const rows = where.startsWith("bottom") ? [below, above] : [above, below];
        const sides = /right$/i.test(where) ? [right, left] : [left, right];
        const free = (root.vertical ? sides.concat(rows) : rows.concat(sides)).find(p => p.x >= 0 && p.y >= 0 && p.x + w <= root.width && p.y + h <= root.height);
        return free === undefined ? Qt.point(x, y) : free;
    }

    // Back to the preferred place; dragging the toolbar breaks these bindings until then.
    function placeHome() {
        bar.moved = false;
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
        function onStatusChanged() {
            if (!root.problem)
                return;
            root.drawing = false;
            markup.reset();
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
        canFade: true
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
        gripOnTop: root.vertical
        x: root.homePosition().x
        y: root.homePosition().y

        MarkupToolbar {
            open: root.drawing
            vertical: root.vertical
            mirrored: /right$/i.test(Preferences.recordingBarPosition)
            canvas: markup

            Flow {
                flow: root.vertical ? Flow.TopToBottom : Flow.LeftToRight
                spacing: Tokens.space

                Item {
                    width: root.vertical ? buttons.width : status.width + Tokens.padMedium
                    height: 28

                    Row {
                        id: status

                        x: root.vertical ? (parent.width - width) / 2 : Tokens.space
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 6

                        Rectangle {
                            visible: !root.problem
                            anchors.verticalCenter: parent.verticalCenter
                            width: 10
                            height: 10
                            radius: 5
                            color: root.controller.recording && !root.controller.paused ? Tokens.error : Tokens.muted
                        }
                        Text {
                            readonly property string time: root.clock(root.seconds) + (root.controller.paused ? " " + qsTr("Paused") : "")

                            text: !root.problem ? (root.vertical ? root.shortClock(root.seconds) : time) : root.controller.status
                            color: root.controller.paused ? Tokens.muted : Tokens.text
                            font.pointSize: root.vertical ? Tokens.textHint : Tokens.textBody
                            font.features: {
                                "tnum": 1
                            }
                            Accessible.role: Accessible.StaticText
                            Accessible.name: root.problem ? text : time
                        }
                    }
                }
                Strip {
                    id: buttons

                    vertical: root.vertical

                    IconButton {
                        visible: !root.problem
                        icon: root.controller.paused ? "play" : "pause"
                        label: root.controller.paused ? qsTr("Resume") : qsTr("Pause")
                        onActivated: root.controller.setPaused(!root.controller.paused)
                    }
                    IconButton {
                        visible: !root.problem
                        icon: "pen"
                        label: root.drawing ? qsTr("Stop drawing (Esc)") : qsTr("Draw on the screen")
                        checked: root.drawing
                        onActivated: root.drawing = !root.drawing
                    }
                    IconButton {
                        visible: !root.problem
                        icon: root.vertical ? "horizontal" : "vertical"
                        label: root.vertical ? qsTr("Horizontal toolbar") : qsTr("Vertical toolbar")
                        onActivated: Preferences.recordingBarVertical = !Preferences.recordingBarVertical
                    }
                    IconButton {
                        visible: !root.problem
                        icon: "stop"
                        iconColor: Tokens.error
                        filledIcon: true
                        text: root.vertical ? "" : qsTr("Stop")
                        label: qsTr("Stop and save")
                        onActivated: root.controller.stopRecording()
                    }
                    IconButton {
                        visible: root.problem
                        icon: "close"
                        label: qsTr("Close")
                        onActivated: root.visible = false
                    }
                }
            }
        }
    }
}
