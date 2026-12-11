// SPDX-License-Identifier: GPL-3.0-or-later
// Recording toolbar: the countdown, elapsed time, pause and resume, drawing on the screen, and stop.
// C++ ends it shortly after Stop.
//
// It is a transparent window over the recorded screen's work area, with the toolbar and the live
// webcam inside it. Its input region covers only those, so clicks elsewhere reach the apps below; while drawing it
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
    readonly property bool intruding: !Preferences.recordingToolbar && covering && (backend.recording || (backend.starting && backend.countdown === 0)) && (!backend.paused || resuming) && !problem
    readonly property bool hidden: intruding && !bar.dragging
    // What to show in place of the time, before there is any.
    readonly property string waiting: {
        if (!backend.starting)
            return "";
        return backend.countdown > 0 ? qsTr("Starting in %1").arg(backend.countdown) : qsTr("Starting");
    }
    // None: the whole window. Hidden: a spot outside it, so that all clicks pass through.
    readonly property list<rect> inputAreas: {
        if (drawing)
            return [];
        const areas = [hidden ? Qt.rect(-1, -1, 1, 1) : Qt.rect(bar.x, bar.y, bar.width, bar.height)];
        if (webcam.visible) {
            const m = webcam.inVideo ? 12 : 0; // Room for its corner handles.
            areas.push(Qt.rect(webcam.x - m, webcam.y - m, webcam.width + 2 * m, webcam.height + 2 * m));
        }
        return areas;
    }
    // Another workspace than the recorded one shows: the video keeps the last picture of the
    // recorded one until it is back. Everything else goes on.
    readonly property bool straying: backend.away && (backend.recording || (backend.starting && backend.countdown === 0))
    property bool strayed: false
    property bool sizing: false // The webcam's size shows in the toolbar.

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

    component MuteButton: IconButton {
        property string what // As the recorder calls it.
        property bool muted: false

        enabled: root.backend.recording
        iconColor: muted ? Tokens.error : Tokens.text
        onActivated: {
            muted = !muted;
            root.backend.tellRecorder("mute " + what + (muted ? " on" : " off"));
        }
    }

    title: qsTr("Daylayer recording")
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    onInputAreasChanged: backend.setInputAreas(inputAreas)
    onVisibleChanged: backend.setInputAreas(inputAreas)
    onStrayingChanged: if (straying) {
        strayed = true;
        backend.tellRecorder("hide on");
    }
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
    // Time for the desktop to slide the recorded workspace back, after the recorder's 0.2 s lag.
    Timer {
        interval: 500
        running: root.strayed && !root.backend.away
        onTriggered: {
            root.strayed = false;
            root.backend.tellRecorder("hide off");
        }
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

    // The webcam. Over a recorded area it lies exactly under the recorder's own picture of it, so
    // that it is not in the video twice; a little smaller, as the two may round differently. It
    // waits for the recorder, which chooses the webcam's size.
    WebcamBubble {
        id: webcam

        readonly property var options: root.backend.options
        readonly property bool inVideo: root.area.width > 0

        // All screens: they are one picture, and the recorder's webcam may be on another screen.
        visible: root.backend.recording && options.webcam === true && options.source !== "desktop" && Preferences.recordingWebcamView && !root.problem
        video: inVideo ? root.area : Qt.rect(0, 0, root.width, root.height)
        device: options.webcamDevice ?? ""
        partWidth: inVideo ? options.webcamWidth ?? 0.25 : 0.2
        partHeight: inVideo ? options.webcamHeight ?? 0.140625 : 0.1125
        shape: inVideo ? options.webcamShape ?? "rounded" : "rounded"
        movable: !root.drawing
        // Its handles get into the video: only while the pointer is over it.
        resizable: inVideo && !root.drawing && (hovered || root.sizing)
        keepShape: Preferences.webcamRatioLocked
        x: place.x + 2
        y: place.y + 2
        width: Math.max(0, place.width - 4)
        height: Math.max(0, place.height - 4)
        onMoved: (x, y) => resized(x, y, partWidth, partHeight)
        onResized: (x, y, w, h) => {
            placeX = x;
            placeY = y;
            partWidth = w;
            partHeight = h;
            if (inVideo)
                root.backend.tellRecorder("webcam " + [Math.round(x * 1000), Math.round(y * 1000), Math.max(1, Math.round(w * 10000)), Math.max(1, Math.round(h * 10000))].join(","));
        }
        onDropped: if (inVideo) {
            Preferences.webcamX = placeX;
            Preferences.webcamY = placeY;
            Preferences.webcamWidth = partWidth;
            Preferences.webcamHeight = partHeight;
        }
        Component.onCompleted: if (inVideo) {
            placeX = options.webcamX;
            placeY = options.webcamY;
        }
    }

    // The countdown, over what will be recorded.
    Rectangle {
        visible: root.backend.countdown > 0
        x: (root.area.width > 0 ? root.area.x + root.area.width / 2 : parent.width / 2) - width / 2
        y: (root.area.height > 0 ? root.area.y + root.area.height / 2 : parent.height / 2) - height / 2
        width: 160
        height: 160
        radius: width / 2
        color: Tokens.surface
        border.color: Tokens.border

        Text {
            anchors.centerIn: parent
            text: root.backend.countdown
            color: Tokens.focus
            font.pixelSize: 96
            font.weight: Font.Bold
            Accessible.ignored: true // The toolbar says it.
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
                            readonly property string time: root.waiting || root.clock(root.seconds) + (root.backend.paused ? " " + qsTr("Paused") : (root.straying ? " " + qsTr("Screen hidden") : ""))

                            text: !root.problem ? (root.vertical ? (root.backend.countdown > 0 ? root.backend.countdown : root.shortClock(root.seconds)) : time) : root.backend.problem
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
                        enabled: !root.backend.starting
                        icon: root.backend.paused ? "play" : "pause"
                        label: root.backend.paused ? qsTr("Resume") : qsTr("Pause")
                        onActivated: root.setPaused(!root.backend.paused)
                    }
                    MuteButton {
                        what: "microphone"
                        visible: !root.problem && root.backend.options.microphone === true
                        icon: muted ? "microphoneOff" : "microphone"
                        label: muted ? qsTr("Turn the microphone on") : qsTr("Mute the microphone")
                    }
                    MuteButton {
                        what: "system-audio"
                        visible: !root.problem && root.backend.options.systemAudio === true
                        icon: muted ? "soundOff" : "sound"
                        label: muted ? qsTr("Turn the computer's sound on") : qsTr("Mute the computer's sound")
                    }
                    IconButton {
                        visible: !root.problem && root.backend.options.webcam === true && root.backend.options.source !== "desktop"
                        icon: "webcam"
                        label: Preferences.recordingWebcamView ? qsTr("Hide the webcam here, not in the video") : qsTr("Show the webcam here")
                        checked: Preferences.recordingWebcamView
                        onActivated: Preferences.recordingWebcamView = !Preferences.recordingWebcamView
                    }
                    IconButton {
                        visible: !root.problem && webcam.visible && webcam.inVideo
                        icon: "fullscreen"
                        label: qsTr("Webcam size")
                        checked: root.sizing
                        onActivated: root.sizing = !root.sizing
                    }
                    IconButton {
                        // Drawings get into the video only when it is of the screen.
                        visible: !root.problem && root.area.width > 0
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
                    SizeEditor {
                        visible: root.sizing && webcam.visible && webcam.inVideo
                        width: root.vertical ? 200 : implicitWidth
                        videoSize: root.backend.videoSize.width > 0 ? root.backend.videoSize : Qt.size(root.area.width * Screen.devicePixelRatio, root.area.height * Screen.devicePixelRatio)
                        partWidth: webcam.partWidth
                        partHeight: webcam.partHeight
                        locked: Preferences.webcamRatioLocked || webcam.shape === "circle"
                        canUnlock: webcam.shape !== "circle"
                        onSized: (w, h) => {
                            webcam.resized(webcam.placeX, webcam.placeY, w, h);
                            webcam.dropped();
                        }
                        onLockToggled: Preferences.webcamRatioLocked = !Preferences.webcamRatioLocked
                    }
                }
            }
        }
    }
}
