// SPDX-License-Identifier: GPL-3.0-or-later
// Recording toolbar: elapsed time, pause and resume, drawing on the screen, and stop. C++ ends it
// shortly after Stop.
//
// It is a transparent window over the recorded screen's work area, with the toolbar inside it. Its
// input region covers only the toolbar, so clicks elsewhere reach the apps below; while drawing it
// covers the whole window. It runs in its own process, as an X11 client on GNOME, which keeps it
// above other windows (ADR 0008).
//
// The toolbar starts where Preferences.recordingBarPosition says, in a row or (recordingBarVertical)
// a narrow block, moved off the recorded area when there is room, and its grip drags it. Anything
// inside the recorded area is in the video, drawings included, and GNOME cannot leave a window out
// of it. So with Preferences.recordingToolbar off, the toolbar hides while it would be recorded:
// over the recorded area, unless paused. C++ then makes the recording shortcut pause.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property RecordingBackend backend
    property int seconds: 0
    property bool drawing: false
    // A problem with the recording takes the place of the controls, in a row.
    readonly property bool problem: backend.problem !== ""
    readonly property bool vertical: Preferences.recordingBarVertical && !problem
    // Where this window is on its screen. Wayland does not tell, so there the window is taken to
    // sit at the bottom right, below and right of panels.
    // shortcut: that is right for GNOME's top bar and a left dock; with a bottom or right dock the
    // toolbar may overlap the recorded area. Only used where X11 is not available.
    readonly property point origin: backend.placed ? Qt.point(x - Screen.virtualX, y - Screen.virtualY) : Qt.point(Screen.width - width, Screen.height - height)
    // The recorded area in this window's coordinates.
    readonly property rect area: Qt.rect(backend.recordArea.x - origin.x, backend.recordArea.y - origin.y, backend.recordArea.width, backend.recordArea.height)
    readonly property bool covering: bar.x < area.x + area.width && bar.x + bar.width > area.x && bar.y < area.y + area.height && bar.y + bar.height > area.y
    property bool resuming: false // Hiding the toolbar, before the recording goes on.
    readonly property bool intruding: !Preferences.recordingToolbar && covering && backend.recording && (!backend.paused || resuming) && !problem
    readonly property bool hidden: intruding && !bar.dragging
    // Empty: the whole window. Hidden: a spot outside it, so that all clicks pass through.
    readonly property rect inputArea: drawing ? Qt.rect(0, 0, 0, 0) : (hidden ? Qt.rect(-1, -1, 1, 1) : Qt.rect(bar.x, bar.y, bar.width, bar.height))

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

    function placeBar() {
        bar.moved = false;
        bar.x = Qt.binding(() => root.homePosition().x);
        bar.y = Qt.binding(() => root.homePosition().y);
    }

    function setPaused(paused) {
        if (paused || Preferences.recordingToolbar || !covering)
            backend.setPaused(paused);
        else
            resuming = true;
    }

    title: qsTr("Daylayer recording")
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    onInputAreaChanged: backend.setInputArea(inputArea)
    onVisibleChanged: backend.setInputArea(inputArea)
    onHiddenChanged: backend.setHidden(hidden)
    // Settings changed in Daylayer's settings window, which is in another process.
    onActiveChanged: if (active)
        Preferences.reload()
    onDrawingChanged: if (drawing)
        markup.restoreFocus()
    onProblemChanged: {
        if (problem) {
            drawing = false;
            markup.reset();
        }
    }

    Timer {
        interval: 1000
        repeat: true
        running: root.backend.recording && !root.backend.paused
        onTriggered: root.seconds += 1
    }

    // Time for the desktop to take the toolbar off the screen.
    Timer {
        interval: 200
        running: root.resuming
        onTriggered: root.backend.setPaused(false)
    }
    Connections {
        function onChanged() {
            if (!root.backend.paused)
                root.resuming = false;
        }

        target: root.backend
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

        opacity: root.hidden ? 0 : 1 // Not `visible`, which would change its size.
        enabled: !root.hidden
        // Dropped where it would hide: back to its place instead.
        onDraggingChanged: if (!dragging && root.intruding)
            root.placeBar()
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
                    height: Tokens.toolHeight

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
                            color: root.backend.recording && !root.backend.paused ? Tokens.error : Tokens.muted
                        }
                        Text {
                            readonly property string time: root.clock(root.seconds) + (root.backend.paused ? " " + qsTr("Paused") : "")

                            text: !root.problem ? (root.vertical ? root.shortClock(root.seconds) : time) : root.backend.problem
                            color: root.backend.paused ? Tokens.muted : Tokens.text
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
                        icon: root.backend.paused ? "play" : "pause"
                        label: root.backend.paused ? qsTr("Resume") : qsTr("Pause")
                        onActivated: root.setPaused(!root.backend.paused)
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
                        onActivated: root.backend.stopRecording()
                    }
                    IconButton {
                        visible: root.problem
                        icon: "close"
                        label: qsTr("Close")
                        onActivated: root.close()
                    }
                }
            }
        }
    }
}
