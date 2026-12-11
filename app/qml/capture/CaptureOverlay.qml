// SPDX-License-Identifier: GPL-3.0-or-later
// Full-screen capture overlay for one screen: the frozen desktop, a selection with handles, a
// mode bar at the top and, for screenshots, markup (MarkupCanvas) with its toolbar under the
// selection. The overlay owns the pointer: it hands presses to the canvas unless they move,
// resize or redraw the area.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property CaptureController controller
    required property int screenIndex
    required property string imageSource
    required property string pixelatedSource
    property string mode: "screenshot"

    property rect selection: Qt.rect(0, 0, 0, 0)
    // "rect" or "free". A freeform outline is kept relative to the selection box, as
    // [u0, v0, u1, v1, ...] in 0..1, so moving or resizing the box carries it along.
    property string areaShape: "rect"
    property var outline: []
    property var freePath: [] // Screen points of the outline being drawn.
    readonly property bool isFree: areaShape === "free" && outline.length >= 6 && hasSelection
    property bool pickingBackground: false // The next chosen image is the frame's background.
    readonly property bool hasSelection: selection.width >= 4 && selection.height >= 4

    // Pointer gesture state: "markup" (the canvas has it), "select", "move", "resize" or "".
    property string gesture: ""
    property point pressPoint: Qt.point(0, 0)
    property rect pressSelection: Qt.rect(0, 0, 0, 0)
    property var edges: ({})

    readonly property int handleSize: 10
    readonly property int grabMargin: 10
    readonly property color dimColor: "#80000000"
    readonly property color selectionColor: Tokens.bright

    function outlinePoints() {
        const s = root.selection;
        return root.outline.map((v, i) => i % 2 === 0 ? s.x + v * s.width : s.y + v * s.height);
    }

    function startArea(shape) {
        markup.reset();
        root.areaShape = shape;
        root.selection = Qt.rect(0, 0, 0, 0);
        root.outline = [];
    }

    function fullScreenArea() {
        markup.reset();
        root.areaShape = "rect";
        root.outline = [];
        root.selection = Qt.rect(0, 0, root.width, root.height);
    }

    // The grip above the selection's top-left corner that moves the area.
    function gripRect() {
        const s = root.selection;
        return Qt.rect(s.x, s.y >= 34 ? s.y - 30 : s.y + 4, 26, 26);
    }
    function contains(r, p) {
        return p.x >= r.x && p.x <= r.x + r.width && p.y >= r.y && p.y <= r.y + r.height;
    }

    function edgesAt(p) {
        const r = root.selection;
        const m = root.grabMargin;
        if (p.x < r.x - m || p.x > r.x + r.width + m || p.y < r.y - m || p.y > r.y + r.height + m)
            return {};
        const e = {
            left: Math.abs(p.x - r.x) <= m,
            right: Math.abs(p.x - r.x - r.width) <= m,
            top: Math.abs(p.y - r.y) <= m,
            bottom: Math.abs(p.y - r.y - r.height) <= m
        };
        return (e.left || e.right || e.top || e.bottom) ? e : {};
    }

    function clampedRect(x1, y1, x2, y2) {
        const left = Math.max(0, Math.min(x1, x2));
        const top = Math.max(0, Math.min(y1, y2));
        const right = Math.min(root.width, Math.max(x1, x2));
        const bottom = Math.min(root.height, Math.max(y1, y2));
        return Qt.rect(left, top, right - left, bottom - top);
    }

    // The cursor for dragging these edges, or -1 for none.
    function edgeCursor(e) {
        if ((e.left && e.top) || (e.right && e.bottom))
            return Qt.SizeFDiagCursor;
        if ((e.right && e.top) || (e.left && e.bottom))
            return Qt.SizeBDiagCursor;
        if (e.left || e.right)
            return Qt.SizeHorCursor;
        return e.top || e.bottom ? Qt.SizeVerCursor : -1;
    }

    function cursorAt(p) {
        if (root.gesture === "select")
            return Qt.CrossCursor;
        if (root.gesture === "move")
            return Qt.ClosedHandCursor;
        if (root.gesture === "resize")
            return root.edgeCursor(root.edges);
        const marked = markup.cursorAt(p);
        if (marked >= 0)
            return marked;
        if (root.gesture === "markup")
            return markup.toolCursor;
        if (!root.hasSelection)
            return Qt.CrossCursor;
        if (root.contains(root.gripRect(), p))
            return Qt.SizeAllCursor;
        const edge = root.edgeCursor(root.edgesAt(p));
        if (edge >= 0 || !root.contains(root.selection, p))
            return edge >= 0 ? edge : Qt.CrossCursor;
        return markup.active && markup.tool !== "" ? markup.toolCursor : Qt.OpenHandCursor;
    }

    function confirm() {
        if (!root.hasSelection || flash.visible)
            return;
        markup.commitText();
        if (root.mode === "record" || root.controller.finishScreenshot(root.screenIndex, root.selection, markup.marks, root.isFree ? root.outlinePoints() : [], Preferences.screenshotFrame ? FrameStyle.style : ({}))) {
            if (root.controller.flashes())
                flash.visible = true;
            else
                root.finish();
        }
    }

    function finish() {
        if (root.mode === "record")
            root.controller.startRecording(root.screenIndex, root.selection);
        else
            root.controller.cancel();
    }

    title: qsTr("Daylayer capture")
    flags: Qt.FramelessWindowHint
    color: "black"
    onSelectionChanged: dimCanvas.requestPaint()
    onOutlineChanged: dimCanvas.requestPaint()

    Connections {
        function onImageChosen(screen: int, url: url) {
            if (screen !== root.screenIndex)
                return;
            if (root.pickingBackground) {
                Preferences.studioImage = url.toString().replace(/^file:\/\//, "");
                Preferences.studioBackground = "image";
            } else {
                markup.addImage(url);
            }
            root.pickingBackground = false;
        }

        target: root.controller
    }

    // Where the pointer first is over the overlay is where it was at the capture, or close to it.
    HoverHandler {
        onPointChanged: {
            if (hovered && root.controller.placePointer(root.screenIndex, point.position.x, point.position.y)) {
                // New names, so that both pictures are fetched again.
                root.imageSource += "+";
                root.pixelatedSource += "+";
            }
        }
    }

    Image {
        anchors.fill: parent
        source: root.imageSource
        cache: false
        smooth: true
        Accessible.ignored: true
    }

    // Dim everything outside the selection.
    Canvas {
        id: dimCanvas

        anchors.fill: parent
        visible: root.isFree
        onPaint: {
            const ctx = getContext("2d");
            ctx.reset();
            if (!root.isFree)
                return;
            const p = root.outlinePoints();
            ctx.beginPath();
            ctx.rect(0, 0, width, height);
            ctx.moveTo(p[0], p[1]);
            for (let i = 2; i + 1 < p.length; i += 2)
                ctx.lineTo(p[i], p[i + 1]);
            ctx.closePath();
            ctx.fillRule = Qt.OddEvenFill;
            ctx.fillStyle = root.dimColor;
            ctx.fill();
            ctx.beginPath();
            ctx.moveTo(p[0], p[1]);
            for (let i = 2; i + 1 < p.length; i += 2)
                ctx.lineTo(p[i], p[i + 1]);
            ctx.closePath();
            ctx.strokeStyle = root.selectionColor;
            ctx.lineWidth = 1.5;
            ctx.stroke();
        }
    }
    Rectangle {
        visible: !root.isFree
        x: 0
        y: 0
        width: parent.width
        height: root.hasSelection ? root.selection.y : parent.height
        color: root.dimColor
    }
    Rectangle {
        visible: root.hasSelection && !root.isFree
        x: 0
        y: root.selection.y + root.selection.height
        width: parent.width
        height: parent.height - y
        color: root.dimColor
    }
    Rectangle {
        visible: root.hasSelection && !root.isFree
        x: 0
        y: root.selection.y
        width: root.selection.x
        height: root.selection.height
        color: root.dimColor
    }
    Rectangle {
        visible: root.hasSelection && !root.isFree
        x: root.selection.x + root.selection.width
        y: root.selection.y
        width: parent.width - x
        height: root.selection.height
        color: root.dimColor
    }

    // Selection outline and handles.
    Rectangle {
        visible: root.hasSelection
        x: root.selection.x - 2
        y: root.selection.y - 2
        width: root.selection.width + 4
        height: root.selection.height + 4
        color: "transparent"
        border.color: root.selectionColor
        border.width: 2
        opacity: root.isFree ? 0.5 : 1
    }
    Rectangle {
        readonly property rect grip: root.gripRect()

        visible: root.hasSelection && root.gesture !== "select"
        x: grip.x
        y: grip.y
        width: grip.width
        height: grip.height
        radius: Tokens.radiusControl
        color: Tokens.surface
        border.color: Tokens.border
        Accessible.role: Accessible.Grip
        Accessible.name: qsTr("Move the area")

        Icon {
            anchors.centerIn: parent
            name: "move"
        }
    }
    Repeater {
        model: root.hasSelection ? 8 : 0

        Rectangle {
            required property int index
            readonly property var spot: [[0, 0], [0.5, 0], [1, 0], [0, 0.5], [1, 0.5], [0, 1], [0.5, 1], [1, 1]][index]

            x: root.selection.x + spot[0] * root.selection.width - width / 2
            y: root.selection.y + spot[1] * root.selection.height - height / 2
            width: root.handleSize
            height: root.handleSize
            radius: width / 2
            color: root.selectionColor
            border.color: "#80000000"
        }
    }

    Text {
        anchors.centerIn: parent
        visible: !root.hasSelection && root.gesture === ""
        text: qsTr("Drag to select an area. Esc cancels.")
        color: "#FFFFFF"
        style: Text.Outline
        styleColor: "#80000000"
        font.pointSize: Tokens.textTitle
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: root.cursorAt(markup.pointer)

        onPressed: mouse => {
            const p = Qt.point(mouse.x, mouse.y);
            root.pressPoint = p;
            root.pressSelection = root.selection;
            root.gesture = "";
            if (!markup.editingText)
                markup.restoreFocus();
            if (markup.claims(p)) {
                markup.press(p);
                root.gesture = "markup";
                return;
            }
            if (root.hasSelection && root.contains(root.gripRect(), p)) {
                markup.commitText();
                root.gesture = "move";
                return;
            }
            root.edges = root.hasSelection ? root.edgesAt(p) : {};
            if (root.edges.left || root.edges.right || root.edges.top || root.edges.bottom) {
                markup.commitText();
                root.gesture = "resize";
                return;
            }
            if (!root.hasSelection || !root.contains(root.selection, p)) {
                markup.reset();
                root.outline = [];
                root.freePath = [p.x, p.y];
                root.gesture = "select";
                return;
            }
            root.gesture = markup.press(p) ? "markup" : "move";
        }
        onPositionChanged: mouse => {
            const p = Qt.point(mouse.x, mouse.y);
            markup.pointer = p;
            if (!pressed)
                return;
            const s = root.pressSelection;
            const dx = p.x - root.pressPoint.x;
            const dy = p.y - root.pressPoint.y;
            if (root.gesture === "markup") {
                markup.move(p, mouse.modifiers & Qt.ShiftModifier);
            } else if (root.gesture === "select" && root.areaShape === "free") {
                const path = root.freePath.concat([Math.max(0, Math.min(root.width, p.x)), Math.max(0, Math.min(root.height, p.y))]);
                const xs = path.filter((v, i) => i % 2 === 0), ys = path.filter((v, i) => i % 2 === 1);
                const box = Qt.rect(Math.min(...xs), Math.min(...ys), Math.max(...xs) - Math.min(...xs), Math.max(...ys) - Math.min(...ys));
                root.freePath = path;
                root.selection = box;
                root.outline = path.map((v, i) => i % 2 === 0 ? (v - box.x) / Math.max(1, box.width) : (v - box.y) / Math.max(1, box.height));
            } else if (root.gesture === "select") {
                root.selection = root.clampedRect(root.pressPoint.x, root.pressPoint.y, p.x, p.y);
            } else if (root.gesture === "move") {
                root.selection = Qt.rect(Math.max(0, Math.min(root.width - s.width, s.x + dx)), Math.max(0, Math.min(root.height - s.height, s.y + dy)), s.width, s.height);
            } else if (root.gesture === "resize") {
                const e = root.edges;
                const x1 = e.left ? s.x + dx : s.x;
                const y1 = e.top ? s.y + dy : s.y;
                const x2 = e.right ? s.x + s.width + dx : s.x + s.width;
                const y2 = e.bottom ? s.y + s.height + dy : s.y + s.height;
                root.selection = root.clampedRect(x1, y1, x2, y2);
            }
        }
        onReleased: {
            if (root.gesture === "markup")
                markup.release();
            root.gesture = "";
        }
        onDoubleClicked: mouse => {
            if (!markup.doubleClick(Qt.point(mouse.x, mouse.y)) && (markup.tool === "" || !markup.active))
                root.confirm();
        }
    }

    MarkupCanvas {
        id: markup

        anchors.fill: parent
        bounds: root.selection
        active: root.mode === "screenshot" && root.hasSelection
        tool: Preferences.screenshotTool
        pixelatedSource: root.pixelatedSource
        canPickColor: true
        onColorWanted: (x, y) => markup.applyPickedColor(root.controller.colorAt(root.screenIndex, x, y))
        onKeyPressed: event => {
            if (event.key === Qt.Key_Escape)
                root.controller.cancel();
            else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                root.confirm();
            else
                return;
            event.accepted = true;
        }
    }

    // Mode bar, top centre.
    Panel {
        id: modeBar

        objectName: "captureToolbar"
        anchors.horizontalCenter: parent.horizontalCenter
        y: Tokens.padLarge

        Row {
            spacing: Tokens.space

            IconButton {
                icon: "camera"
                text: qsTr("Screenshot")
                label: text
                checked: root.mode === "screenshot"
                onActivated: root.mode = "screenshot"
            }
            IconButton {
                icon: "record"
                iconColor: "#E5484D"
                filledIcon: true
                text: qsTr("Record")
                label: text
                checked: root.mode === "record"
                onActivated: {
                    // Recording needs a rectangle, and screenshot markup is not recorded.
                    if (root.areaShape === "free")
                        root.startArea("rect");
                    markup.reset();
                    root.mode = "record";
                }
            }
            Divider {
                vertical: true
            }
            IconButton {
                icon: "box"
                label: qsTr("Rectangle area: drag a new one")
                checked: root.areaShape === "rect"
                onActivated: root.startArea("rect")
            }
            IconButton {
                visible: root.mode === "screenshot"
                icon: "freeform"
                label: qsTr("Freeform area: draw a new one")
                checked: root.areaShape === "free"
                onActivated: root.startArea("free")
            }
            IconButton {
                icon: "fullscreen"
                label: qsTr("Full screen")
                onActivated: root.fullScreenArea()
            }
            IconButton {
                visible: root.mode === "record"
                primary: true
                text: qsTr("Start")
                label: text
                enabled: root.hasSelection
                onActivated: root.confirm()
            }
            Divider {
                vertical: true
            }
            IconButton {
                icon: "close"
                label: qsTr("Close (Esc)")
                onActivated: root.controller.cancel()
            }
        }
    }

    Panel {
        visible: root.mode === "record" && !Preferences.recordingToolbar
        anchors.horizontalCenter: parent.horizontalCenter
        y: modeBar.y + modeBar.height + Tokens.padSmall

        Text {
            text: qsTr("The toolbar hides if it would be in the video. The recording shortcut pauses and shows it.")
            color: Tokens.text
            font.pointSize: Tokens.textHint
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
    }

    // Markup toolbar under the selection (above it when there is no room below).
    Panel {
        objectName: "captureToolbar" // C++ finds toolbars by it, for Preferences.screenshotToolbar.

        readonly property real below: root.selection.y + root.selection.height + Tokens.padMedium
        readonly property real above: root.selection.y - height - Tokens.padMedium

        visible: markup.active && !["select", "resize", "move"].includes(root.gesture)
        x: Math.max(Tokens.padSmall, Math.min(root.width - width - Tokens.padSmall, root.selection.x + (root.selection.width - width) / 2))
        y: below + height <= root.height - Tokens.padSmall ? below : (above >= Tokens.padSmall ? above : root.selection.y + root.selection.height - height - Tokens.padMedium)

        MarkupToolbar {
            canvas: markup
            canAddImage: true
            onImageRequested: {
                root.pickingBackground = false;
                root.controller.chooseImage(root.screenIndex);
            }

            IconButton {
                primary: true
                icon: "check"
                text: qsTr("Capture")
                label: qsTr("Capture (Enter)")
                onActivated: root.confirm()
            }
            IconButton {
                icon: "frame"
                text: qsTr("Frame")
                label: qsTr("Put the capture on a background, with padding, corners and shadow")
                checked: Preferences.screenshotFrame
                onActivated: Preferences.screenshotFrame = !Preferences.screenshotFrame
            }
            IconButton {
                icon: "sliders"
                text: qsTr("Edit")
                label: qsTr("Open in the image editor to adjust the frame with a preview and export")
                onActivated: {
                    markup.commitText();
                    root.controller.openInEditor(root.screenIndex, root.selection, markup.marks, root.isFree ? root.outlinePoints() : []);
                }
            }
        }
    }

    // Frame settings, at the right edge while the Frame button is on. Captures use them; the
    // image editor (Edit) shows them with a preview.
    Panel {
        objectName: "captureToolbar"
        visible: markup.active && Preferences.screenshotFrame && !["select", "resize", "move"].includes(root.gesture)
        x: root.width - width - Tokens.padLarge
        y: Math.max(Tokens.padLarge, (root.height - height) / 2)
        movable: true

        FrameSettings {
            width: 280
            onPictureWanted: {
                root.pickingBackground = true;
                root.controller.chooseImage(root.screenIndex);
            }
        }
    }

    // The flash of a capture. It also stops clicks until the overlay closes.
    MouseArea {
        id: flash

        anchors.fill: parent
        visible: false

        Rectangle {
            x: root.selection.x
            y: root.selection.y
            width: root.selection.width
            height: root.selection.height
            color: "white"

            NumberAnimation on opacity {
                running: flash.visible
                from: 0.9
                to: 0
                duration: 300
                easing.type: Easing.OutQuad
                onFinished: root.finish()
            }
        }
    }
}
