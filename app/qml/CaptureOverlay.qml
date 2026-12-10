// SPDX-License-Identifier: GPL-3.0-or-later
// Full-screen capture overlay for one screen: the frozen desktop, a selection with handles,
// a mode bar at the top and, for screenshots, a markup bar under the selection. Every mark can
// be selected, then moved, resized, turned and restyled from a style bar next to it.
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
    property int hoverCursor: Qt.CrossCursor
    readonly property bool hasSelection: selection.width >= 4 && selection.height >= 4

    // Markup state. Marks use the format documented in capture_controller.cpp.
    property string tool: "pen"
    property string emoji: emojis[0]
    property var marks: []
    property var history: [] // Earlier versions of `marks`, for undo.
    property var future: [] // Undone versions, for redo.
    property int selected: -1
    readonly property var selectedMark: selected >= 0 && selected < marks.length ? marks[selected] : null
    property var drawing: null
    property bool editingText: false
    property int editingMark: -1 // The mark whose text is being edited, or -1 for a new text mark.
    property point textPoint: Qt.point(0, 0)
    property string pickFor: "" // "mark" or "tool" while the colour picker waits for a click.

    // The style each tool gives a new mark; the tool's style bar changes it.
    property var toolStyles: ({
            pen: {
                color: "#E5484D",
                opacity: 1,
                width: 4,
                dash: "solid"
            },
            marker: {
                color: "#FFC53D",
                opacity: 0.4,
                width: 20
            },
            line: {
                color: "#E5484D",
                opacity: 1,
                width: 4,
                dash: "solid"
            },
            arrow: {
                color: "#E5484D",
                opacity: 1,
                width: 4,
                dash: "solid"
            },
            box: {
                color: "#E5484D",
                opacity: 1,
                width: 4,
                dash: "solid",
                fill: false
            },
            ellipse: {
                color: "#E5484D",
                opacity: 1,
                width: 4,
                dash: "solid",
                fill: false
            },
            text: {
                color: "#E5484D",
                opacity: 1,
                size: 24,
                bold: false
            },
            callout: {
                color: "#0090FF",
                opacity: 1,
                size: 18,
                bold: false
            },
            step: {
                color: "#E5484D",
                opacity: 1,
                size: 16
            },
            emoji: {
                opacity: 1,
                size: 48
            },
            blur: {
                style: "pixelate"
            },
            image: {
                opacity: 1
            }
        })

    // Pointer gesture state.
    property string gesture: ""
    property string handle: ""
    property point pressPoint: Qt.point(0, 0)
    property rect pressSelection: Qt.rect(0, 0, 0, 0)
    property var edges: ({})
    property var pressMark: null
    property bool remembered: false

    readonly property var colors: ["#E5484D", "#F76B15", "#FFC53D", "#30A46C", "#12A594", "#0090FF", "#8E4EC6", "#D6409F", "#111111", "#FFFFFF"]
    readonly property var colorNames: [qsTr("Red"), qsTr("Orange"), qsTr("Yellow"), qsTr("Green"), qsTr("Teal"), qsTr("Blue"), qsTr("Purple"), qsTr("Pink"), qsTr("Black"), qsTr("White")]
    readonly property var emojis: ["😀", "😂", "😍", "🤔", "😮", "👍", "👎", "👉", "🎉", "🔥", "❤️", "⭐", "✅", "❌", "⚠️", "❓", "💡", "🚀"]
    readonly property var tools: [
        {
            tool: "",
            icon: "select",
            label: qsTr("Select and move")
        },
        {
            tool: "pen",
            icon: "pen",
            label: qsTr("Pen")
        },
        {
            tool: "marker",
            icon: "marker",
            label: qsTr("Highlighter")
        },
        {
            tool: "line",
            icon: "line",
            label: qsTr("Line")
        },
        {
            tool: "arrow",
            icon: "arrow",
            label: qsTr("Arrow")
        },
        {
            tool: "box",
            icon: "box",
            label: qsTr("Rectangle")
        },
        {
            tool: "ellipse",
            icon: "ellipse",
            label: qsTr("Ellipse")
        },
        {
            tool: "text",
            icon: "text",
            label: qsTr("Text")
        },
        {
            tool: "callout",
            icon: "callout",
            label: qsTr("Callout")
        },
        {
            tool: "step",
            icon: "step",
            label: qsTr("Numbered step")
        },
        {
            tool: "emoji",
            icon: "emoji",
            label: qsTr("Emoji")
        },
        {
            tool: "blur",
            icon: "blur",
            label: qsTr("Blur or redact")
        },
        {
            tool: "eraser",
            icon: "eraser",
            label: qsTr("Eraser")
        }
    ]
    readonly property int handleSize: 10
    readonly property int grabMargin: 10
    readonly property int calloutPad: 10
    readonly property int rotateReach: 28
    readonly property color dimColor: "#80000000"
    readonly property color selectionColor: "#FFFFFF"

    // History. Call remember() before changing `marks` so the change can be undone.
    function remember() {
        root.history = root.history.concat([root.marks]);
        root.future = [];
    }

    function addMark(mark) {
        root.remember();
        root.marks = root.marks.concat([mark]);
    }

    function replaceMark(index, mark) {
        const next = root.marks.slice();
        next[index] = mark;
        root.marks = next;
    }

    function removeMark(index) {
        root.remember();
        root.marks = root.marks.slice(0, index).concat(root.marks.slice(index + 1));
        if (root.selected === index)
            root.selected = -1;
        else if (root.selected > index)
            root.selected -= 1;
    }

    function undo() {
        root.commitText();
        if (root.history.length === 0)
            return;
        root.future = root.future.concat([root.marks]);
        root.marks = root.history[root.history.length - 1];
        root.history = root.history.slice(0, -1);
        root.selected = -1;
    }

    function redo() {
        root.commitText();
        if (root.future.length === 0)
            return;
        root.history = root.history.concat([root.marks]);
        root.marks = root.future[root.future.length - 1];
        root.future = root.future.slice(0, -1);
        root.selected = -1;
    }

    function clearMarks() {
        root.commitText();
        if (root.marks.length === 0)
            return;
        root.remember();
        root.marks = [];
        root.selected = -1;
    }

    function duplicateSelected() {
        if (!root.selectedMark)
            return;
        root.addMark(Object.assign({}, root.selectedMark, {
            points: root.selectedMark.points.map(v => v + 16)
        }));
        root.selected = root.marks.length - 1;
    }

    // Styles.
    function newMark(kind, p) {
        return Object.assign({
            kind: kind,
            angle: 0,
            opacity: 1,
            text: "",
            points: [p.x, p.y]
        }, root.toolStyles[kind]);
    }

    // Black or white, whichever reads better on the colour (same rule as the saved image).
    function textOn(colorName) {
        return Qt.color(colorName).hslLightness > 0.6 ? "#000000" : "#FFFFFF";
    }

    function editStyle(key, value) {
        const mark = root.selectedMark;
        if (!mark)
            return;
        root.remember();
        let next = Object.assign({}, mark, {
            [key]: value
        });
        if ((mark.kind === "text" || mark.kind === "emoji") && (key === "size" || key === "bold"))
            next = root.fitText(next);
        root.replaceMark(root.selected, next);
    }

    function editToolStyle(key, value) {
        root.toolStyles = Object.assign({}, root.toolStyles, {
            [root.tool]: Object.assign({}, root.toolStyles[root.tool], {
                [key]: value
            })
        });
    }

    function pickColor(p) {
        const picked = root.controller.colorAt(root.screenIndex, p.x, p.y).toUpperCase();
        if (picked.length > 0) {
            if (root.pickFor === "mark")
                root.editStyle("color", picked);
            else
                root.editToolStyle("color", picked);
        }
        root.pickFor = "";
    }

    // Geometry. Marks turn about the centre of their bounds, clockwise, like Item.rotation.
    function boundsOf(mark) {
        const p = mark.points;
        if (mark.kind === "step")
            return Qt.rect(p[0] - mark.size, p[1] - mark.size, 2 * mark.size, 2 * mark.size);
        let left = p[0], top = p[1], right = p[0], bottom = p[1];
        for (let i = 2; i + 1 < p.length; i += 2) {
            left = Math.min(left, p[i]);
            right = Math.max(right, p[i]);
            top = Math.min(top, p[i + 1]);
            bottom = Math.max(bottom, p[i + 1]);
        }
        return Qt.rect(left, top, right - left, bottom - top);
    }

    function centreOf(rect) {
        return Qt.point(rect.x + rect.width / 2, rect.y + rect.height / 2);
    }

    function rotated(p, centre, degrees) {
        const a = degrees * Math.PI / 180;
        const dx = p.x - centre.x, dy = p.y - centre.y;
        return Qt.point(centre.x + dx * Math.cos(a) - dy * Math.sin(a), centre.y + dx * Math.sin(a) + dy * Math.cos(a));
    }

    // p in the mark's own, unturned frame.
    function toLocal(mark, p) {
        return mark.angle ? root.rotated(p, root.centreOf(root.boundsOf(mark)), -mark.angle) : p;
    }

    // The screen-aligned box around the turned mark.
    function screenBounds(mark) {
        const b = root.boundsOf(mark);
        if (!mark.angle)
            return b;
        const c = root.centreOf(b);
        const corners = [Qt.point(b.x, b.y), Qt.point(b.x + b.width, b.y), Qt.point(b.x, b.y + b.height), Qt.point(b.x + b.width, b.y + b.height)].map(q => root.rotated(q, c, mark.angle));
        const xs = corners.map(q => q.x), ys = corners.map(q => q.y);
        return Qt.rect(Math.min(...xs), Math.min(...ys), Math.max(...xs) - Math.min(...xs), Math.max(...ys) - Math.min(...ys));
    }

    function isLine(mark) {
        return mark.kind === "line" || mark.kind === "arrow";
    }

    function canTurn(mark) {
        return !root.isLine(mark) && mark.kind !== "step" && mark.kind !== "blur";
    }

    function handlesOf(mark) {
        if (root.isLine(mark))
            return ["p0", "p1"];
        const corners = ["nw", "ne", "sw", "se"];
        const names = ["text", "emoji", "step"].includes(mark.kind) ? corners : corners.concat(["n", "e", "s", "w"]);
        return root.canTurn(mark) ? names.concat(["rotate"]) : names;
    }

    // Where a handle sits, in the mark's own frame (line ends are on screen).
    function handlePoint(mark, name) {
        const p = mark.points;
        if (name === "p0")
            return Qt.point(p[0], p[1]);
        if (name === "p1")
            return Qt.point(p[p.length - 2], p[p.length - 1]);
        const b = root.boundsOf(mark);
        if (name === "rotate")
            return Qt.point(b.x + b.width / 2, b.y - root.rotateReach);
        const x = name.includes("w") ? b.x : (name.includes("e") ? b.x + b.width : b.x + b.width / 2);
        const y = name.includes("n") ? b.y : (name.includes("s") ? b.y + b.height : b.y + b.height / 2);
        return Qt.point(x, y);
    }

    function handleAt(p) {
        const mark = root.selectedMark;
        if (!mark)
            return "";
        const local = root.isLine(mark) ? p : root.toLocal(mark, p);
        for (const name of root.handlesOf(mark)) {
            const h = root.handlePoint(mark, name);
            if (Math.abs(h.x - local.x) <= 9 && Math.abs(h.y - local.y) <= 9)
                return name;
        }
        return "";
    }

    function segmentDistance(p, ax, ay, bx, by) {
        const dx = bx - ax, dy = by - ay;
        const length = dx * dx + dy * dy;
        const t = length === 0 ? 0 : Math.max(0, Math.min(1, ((p.x - ax) * dx + (p.y - ay) * dy) / length));
        return Math.hypot(p.x - ax - t * dx, p.y - ay - t * dy);
    }

    // Index of the newest mark under p, or -1. `kinds` limits the search when given.
    function markAt(p, kinds) {
        for (let i = root.marks.length - 1; i >= 0; --i) {
            const mark = root.marks[i];
            if (kinds && !kinds.includes(mark.kind))
                continue;
            const local = root.toLocal(mark, p);
            const reach = 8 + (mark.width || 0) / 2;
            if (mark.kind === "pen" || mark.kind === "marker" || root.isLine(mark)) {
                const q = mark.points;
                if (q.length === 2 && root.segmentDistance(local, q[0], q[1], q[0], q[1]) <= reach)
                    return i;
                for (let j = 0; j + 3 < q.length; j += 2) {
                    if (root.segmentDistance(local, q[j], q[j + 1], q[j + 2], q[j + 3]) <= reach)
                        return i;
                }
                continue;
            }
            const b = root.boundsOf(mark);
            if (local.x >= b.x - reach && local.x <= b.x + b.width + reach && local.y >= b.y - reach && local.y <= b.y + b.height + reach)
                return i;
        }
        return -1;
    }

    // The mark moved and scaled into box `to`, given in its own frame. A turned mark is shifted so
    // that its unchanged side stays where it is on screen. `factor` scales its text size.
    function withBox(mark, to, factor) {
        const from = root.boundsOf(mark);
        const c = root.centreOf(from), c2 = root.centreOf(to);
        const d = Qt.point(c2.x - c.x, c2.y - c.y);
        const r = root.rotated(d, Qt.point(0, 0), mark.angle || 0);
        const tx = r.x - d.x, ty = r.y - d.y;
        let points;
        if (mark.kind === "pen" || mark.kind === "marker") {
            const sx = from.width > 0 ? to.width / from.width : 1;
            const sy = from.height > 0 ? to.height / from.height : 1;
            points = mark.points.map((v, i) => i % 2 === 0 ? to.x + (v - from.x) * sx + tx : to.y + (v - from.y) * sy + ty);
        } else {
            points = [to.x + tx, to.y + ty, to.x + to.width + tx, to.y + to.height + ty];
        }
        const next = Object.assign({}, mark, {
            points: points
        });
        if (factor !== 1)
            next.size = Math.max(4, mark.size * factor);
        return next;
    }

    function measure(mark) {
        const m = mark.bold ? boldMetrics : metrics;
        const text = mark.text.length > 0 ? mark.text : " ";
        return Qt.size(m.advanceWidth(text) * mark.size / 100, m.height * mark.size / 100);
    }

    // A text or emoji mark with its box fitted to its text, top-left corner kept.
    function fitText(mark) {
        const b = root.boundsOf(mark);
        const boxed = Object.assign({}, mark, {
            points: [b.x, b.y, b.x + b.width, b.y + b.height]
        });
        const size = root.measure(mark);
        return root.withBox(boxed, Qt.rect(b.x, b.y, size.width, size.height), 1);
    }

    // The pressed mark changed by dragging `handle` from pressPoint to p.
    function transformed(p, snap) {
        const m = root.pressMark;
        const dx = p.x - root.pressPoint.x, dy = p.y - root.pressPoint.y;
        const h = root.handle;
        if (h === "move") {
            return Object.assign({}, m, {
                points: m.points.map((v, i) => v + (i % 2 === 0 ? dx : dy))
            });
        }
        if (h === "p0" || h === "p1") {
            const points = m.points.slice();
            const i = h === "p0" ? 0 : points.length - 2;
            points[i] += dx;
            points[i + 1] += dy;
            return Object.assign({}, m, {
                points: points
            });
        }
        const b = root.boundsOf(m);
        const c = root.centreOf(b);
        if (h === "rotate") {
            let angle = (m.angle || 0) + (Math.atan2(p.y - c.y, p.x - c.x) - Math.atan2(root.pressPoint.y - c.y, root.pressPoint.x - c.x)) * 180 / Math.PI;
            if (snap)
                angle = Math.round(angle / 15) * 15;
            angle = ((angle % 360) + 540) % 360 - 180;
            return Object.assign({}, m, {
                angle: angle
            });
        }
        if (m.kind === "step") {
            return Object.assign({}, m, {
                size: Math.max(6, Math.hypot(p.x - c.x, p.y - c.y) / Math.SQRT2)
            });
        }
        const d = root.rotated(Qt.point(dx, dy), Qt.point(0, 0), -(m.angle || 0));
        let x1 = b.x, y1 = b.y, x2 = b.x + b.width, y2 = b.y + b.height;
        if (h.includes("w"))
            x1 += d.x;
        if (h.includes("e"))
            x2 += d.x;
        if (h.includes("n"))
            y1 += d.y;
        if (h.includes("s"))
            y2 += d.y;
        if (m.kind === "text" || m.kind === "emoji") {
            // Text scales evenly, from the opposite corner.
            const factor = Math.max(0.2, ((x2 - x1) / b.width + (y2 - y1) / b.height) / 2);
            const w = b.width * factor, hgt = b.height * factor;
            const x = h.includes("w") ? b.x + b.width - w : b.x;
            const y = h.includes("n") ? b.y + b.height - hgt : b.y;
            return root.withBox(m, Qt.rect(x, y, w, hgt), factor);
        }
        const left = Math.min(x1, x2), top = Math.min(y1, y2);
        return root.withBox(m, Qt.rect(left, top, Math.max(2, Math.abs(x2 - x1)), Math.max(2, Math.abs(y2 - y1))), 1);
    }

    // Text.
    function startText(p, index) {
        root.commitText();
        root.editingMark = index;
        if (index >= 0) {
            const mark = root.marks[index];
            const b = root.boundsOf(mark);
            const pad = mark.kind === "callout" ? root.calloutPad : 0;
            root.textPoint = Qt.point(b.x + pad, b.y + pad);
            textEditor.text = mark.text;
        } else {
            root.textPoint = p;
            textEditor.text = "";
        }
        root.editingText = true;
        textEditor.forceActiveFocus();
    }

    function commitText() {
        if (!root.editingText)
            return;
        root.editingText = false;
        const text = textEditor.text;
        const index = root.editingMark;
        root.editingMark = -1;
        if (index >= 0 && index < root.marks.length) {
            const mark = root.marks[index];
            if (mark.kind === "text" && text.length === 0) {
                root.removeMark(index);
            } else if (text !== mark.text) {
                root.remember();
                const next = Object.assign({}, mark, {
                    text: text
                });
                root.replaceMark(index, mark.kind === "text" ? root.fitText(next) : next);
            }
        } else if (text.length > 0) {
            const mark = root.newMark("text", root.textPoint);
            mark.text = text;
            root.addMark(root.fitText(mark));
            root.selected = root.marks.length - 1;
        }
        keys.forceActiveFocus();
    }

    function addImage(url) {
        const s = root.selection;
        const w = Math.min(s.width * 0.5, 480);
        const h = Math.min(s.height * 0.5, 360);
        const mark = root.newMark("image", Qt.point(s.x + (s.width - w) / 2, s.y + (s.height - h) / 2));
        mark.source = String(url);
        mark.points = mark.points.concat([mark.points[0] + w, mark.points[1] + h]);
        root.addMark(mark);
        root.tool = "";
        root.selected = root.marks.length - 1;
    }

    function chooseTool(name) {
        root.commitText();
        root.pickFor = "";
        root.tool = name;
        root.selected = -1;
    }

    // A tool used with a single click inside the selection. Returns false for drag tools.
    function clickTool(p) {
        if (root.tool === "text") {
            root.startText(p, -1);
        } else if (root.tool === "step") {
            const mark = root.newMark("step", p);
            mark.number = root.marks.reduce((n, m) => m.kind === "step" ? Math.max(n, m.number) : n, 0) + 1;
            root.addMark(mark);
            root.selected = root.marks.length - 1;
        } else if (root.tool === "emoji") {
            const mark = root.newMark("emoji", p);
            mark.text = root.emoji;
            const size = root.measure(mark);
            mark.points = [p.x - size.width / 2, p.y - size.height / 2, p.x + size.width / 2, p.y + size.height / 2];
            root.addMark(mark);
            root.selected = root.marks.length - 1;
        } else {
            return false;
        }
        return true;
    }

    function outlinePoints() {
        const s = root.selection;
        return root.outline.map((v, i) => i % 2 === 0 ? s.x + v * s.width : s.y + v * s.height);
    }

    // A new area starts with no markup: marks belong to the area they were drawn on.
    function resetMarks() {
        root.editingText = false;
        root.editingMark = -1;
        root.drawing = null;
        root.selected = -1;
        root.pickFor = "";
        root.marks = [];
        root.history = [];
        root.future = [];
    }

    function startArea(shape) {
        root.resetMarks();
        root.areaShape = shape;
        root.selection = Qt.rect(0, 0, 0, 0);
        root.outline = [];
    }

    function fullScreenArea() {
        root.resetMarks();
        root.areaShape = "rect";
        root.outline = [];
        root.selection = Qt.rect(0, 0, root.width, root.height);
    }

    // The grip above the selection's top-left corner that moves the area.
    function gripRect() {
        const s = root.selection;
        return Qt.rect(s.x, s.y >= 34 ? s.y - 30 : s.y + 4, 26, 26);
    }

    function cursorAt(p) {
        if (root.pickFor !== "")
            return Qt.CrossCursor;
        const h = root.handleAt(p);
        if (h !== "")
            return h === "move" ? Qt.SizeAllCursor : Qt.PointingHandCursor;
        if (!root.hasSelection)
            return Qt.CrossCursor;
        if (root.contains(root.gripRect(), p))
            return Qt.SizeAllCursor;
        const e = root.edgesAt(p);
        if ((e.left && e.top) || (e.right && e.bottom))
            return Qt.SizeFDiagCursor;
        if ((e.right && e.top) || (e.left && e.bottom))
            return Qt.SizeBDiagCursor;
        if (e.left || e.right)
            return Qt.SizeHorCursor;
        if (e.top || e.bottom)
            return Qt.SizeVerCursor;
        const inside = root.contains(root.selection, p);
        if (inside && root.selected >= 0 && root.markAt(p, null) === root.selected)
            return Qt.SizeAllCursor;
        if (inside && root.tool === "")
            return root.markAt(p, null) >= 0 ? Qt.SizeAllCursor : Qt.OpenHandCursor;
        return Qt.CrossCursor;
    }

    function confirm() {
        if (!root.hasSelection)
            return;
        root.commitText();
        if (root.mode === "record")
            root.controller.startRecording(root.screenIndex, root.selection);
        else
            root.controller.finishScreenshot(root.screenIndex, root.selection, root.marks, root.isFree ? root.outlinePoints() : []);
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

    title: qsTr("Daylayer capture")
    flags: Qt.FramelessWindowHint
    color: "black"
    onMarksChanged: canvas.requestPaint()
    onDrawingChanged: canvas.requestPaint()
    onSelectionChanged: {
        canvas.requestPaint();
        dimCanvas.requestPaint();
    }
    onOutlineChanged: dimCanvas.requestPaint()

    Connections {
        function onImageChosen(screen: int, url: url) {
            if (screen === root.screenIndex)
                root.addImage(url);
        }

        target: root.controller
    }

    // Text sizes are measured at 100 px and scaled, as text width grows with size.
    FontMetrics {
        id: metrics

        font.family: "sans-serif"
        font.pixelSize: 100
    }
    FontMetrics {
        id: boldMetrics

        font.family: "sans-serif"
        font.pixelSize: 100
        font.bold: true
    }

    Image {
        anchors.fill: parent
        source: root.imageSource
        cache: false
        smooth: true
        Accessible.ignored: true
    }

    // Layer 1: blur and image marks.
    Item {
        x: root.selection.x
        y: root.selection.y
        width: root.selection.width
        height: root.selection.height
        clip: true

        Repeater {
            model: root.drawing && root.drawing.kind === "blur" ? root.marks.concat([root.drawing]) : root.marks

            Item {
                id: layered

                required property var modelData
                readonly property rect area: root.boundsOf(modelData)

                visible: modelData.kind === "blur" || modelData.kind === "image"
                x: area.x - root.selection.x
                y: area.y - root.selection.y
                width: area.width
                height: area.height
                rotation: modelData.angle || 0
                opacity: modelData.opacity === undefined ? 1 : modelData.opacity
                clip: true

                Rectangle {
                    visible: layered.modelData.kind === "blur" && layered.modelData.style === "redact"
                    anchors.fill: parent
                    color: "black"
                }
                Image {
                    visible: layered.modelData.kind === "blur" && layered.modelData.style !== "redact"
                    x: -layered.area.x
                    y: -layered.area.y
                    width: root.width
                    height: root.height
                    source: visible ? root.pixelatedSource : ""
                    smooth: false
                }
                Image {
                    visible: layered.modelData.kind === "image"
                    anchors.fill: parent
                    source: visible ? layered.modelData.source : ""
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }
            }
        }
    }

    // Layer 2: strokes and shapes.
    Canvas {
        id: canvas

        function drawShape(ctx, mark) {
            const p = mark.points;
            const x0 = p[0], y0 = p[1], x1 = p[p.length - 2], y1 = p[p.length - 1];
            const left = Math.min(x0, x1), top = Math.min(y0, y1);
            const w = Math.abs(x1 - x0), h = Math.abs(y1 - y0);
            ctx.strokeStyle = mark.color;
            ctx.fillStyle = mark.color;
            ctx.lineWidth = mark.width || 1;
            ctx.lineCap = mark.kind === "marker" ? "butt" : "round";
            ctx.lineJoin = "round";
            // Dash lengths are in line widths, as in the saved image.
            ctx.setLineDash(mark.dash === "dash" ? [3, 2.5] : (mark.dash === "dot" ? [0.01, 2] : []));
            ctx.beginPath();
            if (mark.kind === "step") {
                ctx.ellipse(x0 - mark.size, y0 - mark.size, 2 * mark.size, 2 * mark.size);
                ctx.fill();
                return;
            }
            if (mark.kind === "callout") {
                const tailLeft = left + Math.min(w * 0.2, 40);
                ctx.roundedRect(left, top, w, h, 10, 10);
                ctx.moveTo(tailLeft, top + h - 1);
                ctx.lineTo(tailLeft + 18, top + h - 1);
                ctx.lineTo(tailLeft - 9, top + h + 18);
                ctx.closePath();
                ctx.fill();
                return;
            }
            if (mark.kind === "box") {
                ctx.rect(left, top, w, h);
            } else if (mark.kind === "ellipse") {
                ctx.ellipse(left, top, w, h);
            } else if (mark.kind === "line" || mark.kind === "arrow") {
                ctx.moveTo(x0, y0);
                ctx.lineTo(x1, y1);
            } else {
                ctx.moveTo(x0, y0);
                for (let i = 2; i + 1 < p.length; i += 2)
                    ctx.lineTo(p[i], p[i + 1]);
            }
            if (mark.fill)
                ctx.fill();
            ctx.stroke();
            if (mark.kind === "arrow") {
                ctx.setLineDash([]);
                const angle = Math.atan2(y1 - y0, x1 - x0);
                const head = Math.max(14, mark.width * 4);
                ctx.beginPath();
                for (const side of [-0.5, 0.5]) {
                    ctx.moveTo(x1, y1);
                    ctx.lineTo(x1 - Math.cos(angle + side) * head, y1 - Math.sin(angle + side) * head);
                }
                ctx.stroke();
            }
        }

        anchors.fill: parent
        onPaint: {
            const ctx = getContext("2d");
            ctx.reset();
            ctx.beginPath();
            ctx.rect(root.selection.x, root.selection.y, root.selection.width, root.selection.height);
            ctx.clip();
            const all = root.drawing ? root.marks.concat([root.drawing]) : root.marks;
            for (const mark of all) {
                if (mark.points.length < 2 || ["blur", "image", "text", "emoji"].includes(mark.kind))
                    continue;
                ctx.save();
                ctx.globalAlpha = mark.opacity === undefined ? 1 : mark.opacity;
                if (mark.angle) {
                    const c = root.centreOf(root.boundsOf(mark));
                    ctx.translate(c.x, c.y);
                    ctx.rotate(mark.angle * Math.PI / 180);
                    ctx.translate(-c.x, -c.y);
                }
                drawShape(ctx, mark);
                ctx.restore();
            }
        }
    }

    // Layer 3: text, emoji, callout text and step numbers.
    Item {
        x: root.selection.x
        y: root.selection.y
        width: root.selection.width
        height: root.selection.height
        clip: true

        Repeater {
            model: root.marks

            Item {
                id: textMark

                required property var modelData
                required property int index
                readonly property string kind: modelData.kind
                readonly property rect area: root.boundsOf(modelData)

                visible: ["text", "emoji", "callout", "step"].includes(kind) && !(root.editingText && root.editingMark === index)
                x: area.x - root.selection.x
                y: area.y - root.selection.y
                width: area.width
                height: area.height
                rotation: modelData.angle || 0
                opacity: modelData.opacity === undefined ? 1 : modelData.opacity

                Text {
                    anchors.fill: parent
                    anchors.margins: textMark.kind === "callout" ? root.calloutPad : 0
                    text: textMark.kind === "step" ? String(textMark.modelData.number) : (textMark.modelData.text || "")
                    color: textMark.kind === "callout" || textMark.kind === "step" ? root.textOn(textMark.modelData.color) : (textMark.modelData.color || "#000000")
                    font.family: "sans-serif"
                    font.pixelSize: textMark.modelData.size || 16
                    font.bold: textMark.kind === "step" || !!textMark.modelData.bold
                    wrapMode: textMark.kind === "callout" ? Text.WordWrap : Text.NoWrap
                    horizontalAlignment: textMark.kind === "step" ? Text.AlignHCenter : Text.AlignLeft
                    verticalAlignment: textMark.kind === "step" ? Text.AlignVCenter : Text.AlignTop
                    clip: textMark.kind === "callout"
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }
            }
        }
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
        x: root.selection.x - 1
        y: root.selection.y - 1
        width: root.selection.width + 2
        height: root.selection.height + 2
        color: "transparent"
        border.color: root.selectionColor
        border.width: 1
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
            color: root.selectionColor
            border.color: "#40000000"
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

    // Frame and handles of the selected mark, in the mark's own turned frame.
    Item {
        id: markFrame

        readonly property var mark: root.selectedMark
        readonly property rect area: mark ? root.boundsOf(mark) : Qt.rect(0, 0, 0, 0)

        visible: mark !== null && !root.isLine(mark) && !(root.editingText && root.editingMark === root.selected)
        x: area.x
        y: area.y
        width: area.width
        height: area.height
        rotation: mark ? (mark.angle || 0) : 0

        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            color: "transparent"
            border.color: Tokens.focus
            border.width: 1
        }
        Rectangle {
            visible: markFrame.mark !== null && root.canTurn(markFrame.mark)
            x: markFrame.width / 2
            y: -root.rotateReach
            width: 1
            height: root.rotateReach - 3
            color: Tokens.focus
        }
        Repeater {
            model: markFrame.mark ? root.handlesOf(markFrame.mark) : []

            Rectangle {
                required property string modelData
                readonly property point spot: root.handlePoint(markFrame.mark, modelData)

                x: spot.x - markFrame.area.x - width / 2
                y: spot.y - markFrame.area.y - height / 2
                width: root.handleSize
                height: root.handleSize
                radius: modelData === "rotate" ? width / 2 : 2
                color: "#FFFFFF"
                border.color: Tokens.focus
                border.width: 2
            }
        }
    }
    Repeater {
        model: root.selectedMark && root.isLine(root.selectedMark) ? ["p0", "p1"] : []

        Rectangle {
            required property string modelData
            readonly property point spot: root.handlePoint(root.selectedMark, modelData)

            x: spot.x - width / 2
            y: spot.y - height / 2
            width: root.handleSize + 2
            height: root.handleSize + 2
            radius: width / 2
            color: "#FFFFFF"
            border.color: Tokens.focus
            border.width: 2
        }
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: root.hoverCursor

        onPressed: mouse => {
            const p = Qt.point(mouse.x, mouse.y);
            root.pressPoint = p;
            root.pressSelection = root.selection;
            root.remembered = false;
            root.gesture = "";
            if (!root.editingText)
                keys.forceActiveFocus();
            if (root.pickFor !== "") {
                root.pickColor(p);
                return;
            }
            const inside = root.hasSelection && root.contains(root.selection, p);
            // The selected mark's handles and body come first, whatever the tool.
            let h = root.handleAt(p);
            if (h === "" && inside && root.tool !== "eraser" && root.selected >= 0 && root.markAt(p, null) === root.selected)
                h = "move";
            if (h !== "") {
                root.commitText();
                root.pressMark = root.selectedMark;
                root.handle = h;
                root.gesture = "transform";
                return;
            }
            if (root.hasSelection && root.contains(root.gripRect(), p)) {
                root.commitText();
                root.gesture = "move";
                return;
            }
            root.edges = root.hasSelection ? root.edgesAt(p) : {};
            if (root.edges.left || root.edges.right || root.edges.top || root.edges.bottom) {
                root.commitText();
                root.gesture = "resize";
                return;
            }
            if (!inside) {
                root.resetMarks();
                root.outline = [];
                root.freePath = [p.x, p.y];
                root.gesture = "select";
                return;
            }
            if (root.tool === "") {
                root.commitText();
                root.selected = root.markAt(p, null);
                if (root.selected >= 0) {
                    root.pressMark = root.selectedMark;
                    root.handle = "move";
                    root.gesture = "transform";
                } else {
                    root.gesture = "move";
                }
                return;
            }
            root.selected = -1;
            if (root.tool === "eraser") {
                const i = root.markAt(p, null);
                if (i >= 0)
                    root.removeMark(i);
                root.gesture = "erase";
            } else if (!root.clickTool(p)) {
                root.commitText();
                root.drawing = root.newMark(root.tool, p);
                root.gesture = "draw";
            }
        }
        onPositionChanged: mouse => {
            const p = Qt.point(mouse.x, mouse.y);
            if (!pressed) {
                root.hoverCursor = root.cursorAt(p);
                return;
            }
            const s = root.pressSelection;
            const dx = p.x - root.pressPoint.x;
            const dy = p.y - root.pressPoint.y;
            if (root.gesture === "transform") {
                if (!root.remembered) {
                    root.remember();
                    root.remembered = true;
                }
                root.replaceMark(root.selected, root.transformed(p, mouse.modifiers & Qt.ShiftModifier));
            } else if (root.gesture === "draw") {
                const d = root.drawing;
                const points = d.kind === "pen" || d.kind === "marker" ? d.points.concat([p.x, p.y]) : [d.points[0], d.points[1], p.x, p.y];
                root.drawing = Object.assign({}, d, {
                    points: points
                });
            } else if (root.gesture === "erase") {
                const i = root.markAt(p, null);
                if (i >= 0)
                    root.removeMark(i);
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
        onReleased: mouse => {
            if (root.gesture === "draw") {
                const d = root.drawing;
                root.drawing = null;
                const p = d.points;
                // A click without a drag makes no mark.
                if (Math.abs(p[p.length - 2] - p[0]) + Math.abs(p[p.length - 1] - p[1]) > 2) {
                    root.addMark(d);
                    // Shapes stay selected so they can be adjusted at once; strokes do not.
                    if (d.kind !== "pen" && d.kind !== "marker")
                        root.selected = root.marks.length - 1;
                    if (d.kind === "callout")
                        root.startText(Qt.point(0, 0), root.marks.length - 1);
                }
            } else if (root.gesture === "transform" && root.remembered && root.selectedMark && root.selectedMark.kind === "text") {
                root.replaceMark(root.selected, root.fitText(root.selectedMark));
            }
            root.gesture = "";
            root.hoverCursor = root.cursorAt(Qt.point(mouse.x, mouse.y));
        }
        onDoubleClicked: mouse => {
            const i = root.markAt(Qt.point(mouse.x, mouse.y), ["text", "callout"]);
            if (i >= 0) {
                root.selected = i;
                root.startText(Qt.point(0, 0), i);
            } else if (root.tool === "") {
                root.confirm();
            }
        }
    }

    TextInput {
        id: textEditor

        readonly property var mark: root.editingMark >= 0 && root.editingMark < root.marks.length ? root.marks[root.editingMark] : null
        readonly property bool inCallout: mark !== null && mark.kind === "callout"
        readonly property point pivot: mark ? root.centreOf(root.boundsOf(mark)) : Qt.point(x, y)

        visible: root.editingText
        x: root.textPoint.x
        y: root.textPoint.y
        width: inCallout ? Math.max(40, root.boundsOf(mark).width - 2 * root.calloutPad) : Math.max(40, contentWidth + 4)
        color: inCallout ? root.textOn(mark.color) : (mark ? mark.color : root.toolStyles.text.color)
        font.family: "sans-serif"
        font.pixelSize: mark ? mark.size : root.toolStyles.text.size
        font.bold: mark ? !!mark.bold : root.toolStyles.text.bold
        wrapMode: inCallout ? TextInput.WordWrap : TextInput.NoWrap
        cursorVisible: true
        Accessible.role: Accessible.EditableText
        Accessible.name: qsTr("Text to add")
        transform: Rotation {
            origin.x: textEditor.pivot.x - textEditor.x
            origin.y: textEditor.pivot.y - textEditor.y
            angle: textEditor.mark ? (textEditor.mark.angle || 0) : 0
        }
        onAccepted: root.commitText()
        Keys.onEscapePressed: {
            root.editingText = false;
            root.editingMark = -1;
            keys.forceActiveFocus();
        }
    }

    // A 24-unit line icon. Paths use M x y, L x y, Q cx cy x y, O cx cy r (circle) and Z.
    component Icon: Canvas {
        id: icon

        property string name
        property color color: Tokens.text
        property bool filled: false
        readonly property var paths: ({
                select: "M6 3 L6 19 L10 15 L13 21 L15.5 20 L12.5 14 L18 14 Z",
                pen: "M4 20 L5 15 L16 4 L20 8 L9 19 Z M14 6 L18 10",
                marker: "M9 13 L16 4 L20 8 L11 15 Z M9 13 L7 17 L9 19 L11 15 M4 21 L20 21",
                line: "M5 19 L19 5",
                arrow: "M5 19 L19 5 M10 5 L19 5 L19 14",
                box: "M4 6 L20 6 L20 18 L4 18 Z",
                ellipse: "O 12 12 8",
                text: "M5 7 L5 4 L19 4 L19 7 M12 4 L12 20 M9 20 L15 20",
                callout: "M4 5 L20 5 L20 15 L11 15 L6 20 L7 15 L4 15 Z",
                step: "O 12 12 9 M10 9 L12.5 7.5 L12.5 16.5",
                emoji: "O 12 12 9 M8 14 Q12 18 16 14 M9 9.5 L9 10 M15 9.5 L15 10",
                blur: "M4 4 L10 4 L10 10 L4 10 Z M14 4 L20 4 L20 10 L14 10 Z M4 14 L10 14 L10 20 L4 20 Z M14 14 L20 14 L20 20 L14 20 Z",
                redact: "M4 8 L20 8 L20 16 L4 16 Z",
                eraser: "M4 15 L13 6 L19 12 L12 19 L8 19 Z M8.5 10.5 L14.5 16.5 M12 19 L20 19",
                image: "M4 5 L20 5 L20 19 L4 19 Z M4 16 L9 11 L13 15 L15 13 L20 18 O 15.5 9 1.5",
                undo: "M9 14 L4 9 L9 4 M4 9 L14 9 Q20 9 20 14 Q20 19 14 19 L10 19",
                redo: "M15 14 L20 9 L15 4 M20 9 L10 9 Q4 9 4 14 Q4 19 10 19 L14 19",
                trash: "M4 7 L20 7 M10 11 L10 17 M14 11 L14 17 M6 7 L7 20 L17 20 L18 7 M9 7 L9 4 L15 4 L15 7",
                duplicate: "M9 9 L20 9 L20 20 L9 20 Z M15 9 L15 4 L4 4 L4 15 L9 15",
                picker: "M15 4 L20 9 M14 6 L18 10 M16 8 L7 17 L4 20 M7 17 L5 19",
                fill: "M4 6 L20 6 L20 18 L4 18 Z",
                bold: "M7 4 L13 4 Q17 4 17 8 Q17 12 13 12 L7 12 Z M7 12 L14 12 Q18 12 18 16 Q18 20 14 20 L7 20 Z",
                solid: "M3 12 L21 12",
                dashed: "M3 12 L7 12 M10 12 L14 12 M17 12 L21 12",
                dotted: "M4 12 L4 12 M8 12 L8 12 M12 12 L12 12 M16 12 L16 12 M20 12 L20 12",
                close: "M6 6 L18 18 M18 6 L6 18",
                camera: "M4 8 L8 8 L10 5 L14 5 L16 8 L20 8 L20 19 L4 19 Z O 12 13 3.5",
                record: "O 12 12 7",
                check: "M5 12 L10 17 L19 7",
                minus: "M6 12 L18 12",
                plus: "M6 12 L18 12 M12 6 L12 18",
                move: "M12 3 L12 21 M3 12 L21 12 M9 6 L12 3 L15 6 M9 18 L12 21 L15 18 M6 9 L3 12 L6 15 M18 9 L21 12 L18 15",
                freeform: "M7 5 Q3 9 6 13 Q8 16 6 19 Q11 21 15 18 Q21 14 18 8 Q15 3 7 5 Z",
                fullscreen: "M4 9 L4 4 L9 4 M15 4 L20 4 L20 9 M20 15 L20 20 L15 20 M9 20 L4 20 L4 15"
            })

        width: 18
        height: 18
        onNameChanged: requestPaint()
        onColorChanged: requestPaint()
        onFilledChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d");
            ctx.reset();
            ctx.scale(width / 24, height / 24);
            ctx.strokeStyle = icon.color;
            ctx.fillStyle = icon.color;
            ctx.lineWidth = name === "dotted" ? 3 : 1.8;
            ctx.lineCap = "round";
            ctx.lineJoin = "round";
            ctx.beginPath();
            const t = (paths[name] || "").match(/[A-Z]|-?[0-9.]+/g) || [];
            for (let i = 0; i < t.length; ) {
                const c = t[i++];
                if (c === "M") {
                    ctx.moveTo(+t[i], +t[i + 1]);
                    i += 2;
                } else if (c === "L") {
                    ctx.lineTo(+t[i], +t[i + 1]);
                    i += 2;
                } else if (c === "Q") {
                    ctx.quadraticCurveTo(+t[i], +t[i + 1], +t[i + 2], +t[i + 3]);
                    i += 4;
                } else if (c === "O") {
                    ctx.moveTo(Number(t[i]) + Number(t[i + 2]), Number(t[i + 1]));
                    ctx.arc(+t[i], +t[i + 1], +t[i + 2], 0, 2 * Math.PI);
                    i += 3;
                } else if (c === "Z") {
                    ctx.closePath();
                }
            }
            if (filled)
                ctx.fill();
            ctx.stroke();
        }
    }

    // An icon button with a tooltip. `text` shows a short label next to the icon.
    component BarButton: Rectangle {
        id: button

        property string icon
        property string label
        property string text
        property string swatch
        property bool checked: false
        property bool primary: false
        property bool enabledState: true
        property bool filledIcon: false
        property color iconColor: primary ? Tokens.surface : Tokens.text
        property bool tipBelow: false
        signal activated

        width: Math.max(28, content.implicitWidth + 2 * Tokens.padSmall)
        height: 28
        radius: Tokens.radiusControl
        opacity: enabledState ? 1 : 0.4
        color: primary ? Tokens.focus : (checked ? Tokens.elevated : (mouse.containsMouse ? Tokens.canvas : "transparent"))
        border.color: checked ? Tokens.focus : "transparent"
        border.width: checked ? 1 : 0
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.checkable: !primary
        Accessible.checked: checked
        Accessible.onPressAction: if (enabledState)
            activated()

        Row {
            id: content

            anchors.centerIn: parent
            spacing: 4

            Rectangle {
                visible: button.swatch !== ""
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                radius: 8
                color: button.swatch === "" ? "transparent" : button.swatch
                border.color: Tokens.border
            }
            Icon {
                visible: button.icon !== ""
                anchors.verticalCenter: parent.verticalCenter
                name: button.icon
                color: button.iconColor
                filled: button.filledIcon
            }
            Text {
                visible: button.text !== ""
                anchors.verticalCenter: parent.verticalCenter
                text: button.text
                color: button.primary ? Tokens.surface : Tokens.text
                font.pointSize: Tokens.textHint
            }
        }
        MouseArea {
            id: mouse

            anchors.fill: parent
            hoverEnabled: true
            onClicked: if (button.enabledState)
                button.activated()
        }
        Rectangle {
            visible: mouse.containsMouse && button.label !== "" && button.label !== button.text
            z: 10
            anchors.horizontalCenter: parent.horizontalCenter
            y: button.tipBelow ? parent.height + 6 : -height - 6
            width: tip.implicitWidth + 2 * Tokens.padSmall
            height: tip.implicitHeight + Tokens.padSmall
            radius: Tokens.radiusControl
            color: Tokens.text
            Accessible.ignored: true

            Text {
                id: tip

                anchors.centerIn: parent
                text: button.label
                color: Tokens.surface
                font.pointSize: Tokens.textHint
            }
        }
    }

    // − value + with the mouse wheel as well.
    component Stepper: Row {
        id: stepper

        property string label
        property real value
        property real from
        property real to
        property real stepSize: 1
        property real shown: value
        property string suffix
        signal moved(real value)

        function nudge(steps) {
            const next = Math.round(Math.max(from, Math.min(to, value + steps * stepSize)) * 100) / 100;
            if (next !== value)
                moved(next);
        }

        spacing: 0

        Text {
            anchors.verticalCenter: parent.verticalCenter
            rightPadding: 2
            text: stepper.label
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        BarButton {
            icon: "minus"
            label: qsTr("Less %1").arg(stepper.label)
            enabledState: stepper.value > stepper.from
            onActivated: stepper.nudge(-1)
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            width: 34
            horizontalAlignment: Text.AlignHCenter
            text: Math.round(stepper.shown) + stepper.suffix
            color: Tokens.text
            font.pointSize: Tokens.textHint
            Accessible.role: Accessible.StaticText
            Accessible.name: stepper.label + " " + text

            MouseArea {
                anchors.fill: parent
                onWheel: wheel => stepper.nudge(wheel.angleDelta.y > 0 ? 1 : -1)
            }
        }
        BarButton {
            icon: "plus"
            label: qsTr("More %1").arg(stepper.label)
            enabledState: stepper.value < stepper.to
            onActivated: stepper.nudge(1)
        }
    }

    component Divider: Rectangle {
        width: 1
        height: 20
        y: 4
        color: Tokens.border
    }

    // Style controls for one mark or one tool: only the fields `values` has are shown.
    component StyleBar: Column {
        id: bar

        property var values: ({})
        property var colors: []
        property var colorNames: []
        property bool actions: false
        property bool picking: false
        property bool paletteOpen: false
        signal edited(string key, var value)
        signal pickRequested
        signal duplicateRequested
        signal deleteRequested

        function has(key) {
            return bar.values !== null && bar.values !== undefined && bar.values[key] !== undefined;
        }

        spacing: Tokens.space

        Row {
            spacing: Tokens.space

            BarButton {
                visible: bar.has("color")
                swatch: bar.has("color") ? bar.values.color : ""
                label: qsTr("Colour")
                checked: bar.paletteOpen
                onActivated: bar.paletteOpen = !bar.paletteOpen
            }
            Stepper {
                visible: bar.has("width")
                label: qsTr("Width")
                value: bar.has("width") ? bar.values.width : 0
                from: 1
                to: 60
                onMoved: v => bar.edited("width", v)
            }
            Row {
                visible: bar.has("dash")

                Repeater {
                    model: [
                        {
                            dash: "solid",
                            icon: "solid",
                            label: qsTr("Solid line")
                        },
                        {
                            dash: "dash",
                            icon: "dashed",
                            label: qsTr("Dashed line")
                        },
                        {
                            dash: "dot",
                            icon: "dotted",
                            label: qsTr("Dotted line")
                        }
                    ]

                    BarButton {
                        required property var modelData

                        icon: modelData.icon
                        label: modelData.label
                        checked: bar.has("dash") && bar.values.dash === modelData.dash
                        onActivated: bar.edited("dash", modelData.dash)
                    }
                }
            }
            BarButton {
                visible: bar.has("fill")
                icon: "fill"
                filledIcon: bar.has("fill") && bar.values.fill
                label: qsTr("Fill")
                checked: bar.has("fill") && bar.values.fill
                onActivated: bar.edited("fill", !bar.values.fill)
            }
            Stepper {
                visible: bar.has("size")
                label: qsTr("Size")
                value: bar.has("size") ? bar.values.size : 0
                from: 4
                to: 200
                stepSize: 2
                onMoved: v => bar.edited("size", v)
            }
            BarButton {
                visible: bar.has("bold")
                icon: "bold"
                label: qsTr("Bold")
                checked: bar.has("bold") && bar.values.bold
                onActivated: bar.edited("bold", !bar.values.bold)
            }
            BarButton {
                visible: bar.has("style")
                icon: "blur"
                text: qsTr("Pixelate")
                label: text
                checked: bar.has("style") && bar.values.style === "pixelate"
                onActivated: bar.edited("style", "pixelate")
            }
            BarButton {
                visible: bar.has("style")
                icon: "redact"
                filledIcon: true
                text: qsTr("Redact")
                label: text
                checked: bar.has("style") && bar.values.style === "redact"
                onActivated: bar.edited("style", "redact")
            }
            Stepper {
                visible: bar.has("opacity")
                label: qsTr("Opacity")
                value: bar.has("opacity") ? bar.values.opacity : 1
                shown: value * 100
                suffix: "%"
                from: 0.1
                to: 1
                stepSize: 0.1
                onMoved: v => bar.edited("opacity", v)
            }
            Divider {
                visible: bar.actions
            }
            BarButton {
                visible: bar.actions
                icon: "duplicate"
                label: qsTr("Duplicate")
                onActivated: bar.duplicateRequested()
            }
            BarButton {
                visible: bar.actions
                icon: "trash"
                label: qsTr("Delete (Del)")
                onActivated: bar.deleteRequested()
            }
        }
        Row {
            visible: bar.paletteOpen && bar.has("color")
            spacing: Tokens.space

            Repeater {
                model: bar.colors.length

                Rectangle {
                    id: swatch

                    required property int index
                    readonly property bool checked: bar.has("color") && bar.values.color.toUpperCase() === bar.colors[index]

                    y: 3
                    width: 22
                    height: 22
                    radius: 11
                    color: bar.colors[index]
                    border.color: checked ? Tokens.focus : Tokens.border
                    border.width: checked ? 3 : 1
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: bar.colorNames[index]
                    Accessible.checked: checked
                    Accessible.onPressAction: bar.edited("color", bar.colors[index])

                    MouseArea {
                        anchors.fill: parent
                        onClicked: bar.edited("color", bar.colors[swatch.index])
                    }
                }
            }
            Rectangle {
                y: 2
                width: 80
                height: 24
                radius: Tokens.radiusControl
                color: Tokens.canvas
                border.color: hexInput.activeFocus ? Tokens.focus : Tokens.border

                TextInput {
                    id: hexInput

                    anchors.fill: parent
                    anchors.leftMargin: 6
                    verticalAlignment: TextInput.AlignVCenter
                    text: bar.has("color") ? bar.values.color.toUpperCase() : ""
                    color: Tokens.text
                    font.pointSize: Tokens.textHint
                    validator: RegularExpressionValidator {
                        regularExpression: /#[0-9A-Fa-f]{6}/
                    }
                    Accessible.role: Accessible.EditableText
                    Accessible.name: qsTr("Colour as hex, for example #E5484D")
                    onAccepted: bar.edited("color", text.toUpperCase())
                }
            }
            BarButton {
                icon: "picker"
                label: qsTr("Pick a colour from the screenshot")
                checked: bar.picking
                onActivated: bar.pickRequested()
            }
        }
    }

    // Mode bar, top centre.
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: Tokens.padLarge
        width: modeRow.implicitWidth + 2 * Tokens.padSmall
        height: modeRow.implicitHeight + 2 * Tokens.padSmall
        radius: Tokens.radiusCard
        color: Tokens.surface
        border.color: Tokens.border

        MouseArea {
            anchors.fill: parent
        }

        Row {
            id: modeRow

            anchors.centerIn: parent
            spacing: Tokens.space

            BarButton {
                icon: "camera"
                text: qsTr("Screenshot")
                label: text
                checked: root.mode === "screenshot"
                tipBelow: true
                onActivated: root.mode = "screenshot"
            }
            BarButton {
                icon: "record"
                iconColor: "#E5484D"
                filledIcon: true
                text: qsTr("Record")
                label: text
                checked: root.mode === "record"
                tipBelow: true
                onActivated: {
                    // Recording needs a rectangle.
                    if (root.areaShape === "free")
                        root.startArea("rect");
                    root.mode = "record";
                }
            }
            Divider {}
            BarButton {
                icon: "box"
                label: qsTr("Rectangle area: drag a new one")
                checked: root.areaShape === "rect"
                tipBelow: true
                onActivated: root.startArea("rect")
            }
            BarButton {
                visible: root.mode === "screenshot"
                icon: "freeform"
                label: qsTr("Freeform area: draw a new one")
                checked: root.areaShape === "free"
                tipBelow: true
                onActivated: root.startArea("free")
            }
            BarButton {
                icon: "fullscreen"
                label: qsTr("Full screen")
                tipBelow: true
                onActivated: root.fullScreenArea()
            }
            BarButton {
                visible: root.mode === "record"
                primary: true
                text: qsTr("Start")
                label: text
                enabledState: root.hasSelection
                tipBelow: true
                onActivated: root.confirm()
            }
            Divider {}
            BarButton {
                icon: "close"
                label: qsTr("Close (Esc)")
                tipBelow: true
                onActivated: root.controller.cancel()
            }
        }
    }

    // Markup bar under the selection (above it when there is no room below).
    Rectangle {
        readonly property real below: root.selection.y + root.selection.height + Tokens.padMedium
        readonly property real above: root.selection.y - height - Tokens.padMedium

        visible: root.mode === "screenshot" && root.hasSelection && !["select", "resize", "move"].includes(root.gesture)
        width: markupColumn.implicitWidth + 2 * Tokens.padSmall
        height: markupColumn.implicitHeight + 2 * Tokens.padSmall
        x: Math.max(Tokens.padSmall, Math.min(root.width - width - Tokens.padSmall, root.selection.x + (root.selection.width - width) / 2))
        y: below + height <= root.height - Tokens.padSmall ? below : (above >= Tokens.padSmall ? above : root.selection.y + root.selection.height - height - Tokens.padMedium)
        radius: Tokens.radiusCard
        color: Tokens.surface
        border.color: Tokens.border

        // Keeps clicks on the bar from reaching the overlay's selection handling.
        MouseArea {
            anchors.fill: parent
        }

        Column {
            id: markupColumn

            anchors.centerIn: parent
            spacing: Tokens.space

            Row {
                spacing: Tokens.space

                BarButton {
                    primary: true
                    icon: "check"
                    text: qsTr("Capture")
                    label: qsTr("Capture (Enter)")
                    onActivated: root.confirm()
                }
                Divider {}
                Repeater {
                    model: root.tools

                    BarButton {
                        required property var modelData

                        icon: modelData.icon
                        label: modelData.label
                        checked: root.tool === modelData.tool && root.pickFor === ""
                        onActivated: root.chooseTool(modelData.tool)
                    }
                }
                BarButton {
                    icon: "image"
                    label: qsTr("Add an image")
                    onActivated: root.controller.chooseImage(root.screenIndex)
                }
                Divider {}
                BarButton {
                    icon: "undo"
                    label: qsTr("Undo (Ctrl+Z)")
                    enabledState: root.history.length > 0
                    onActivated: root.undo()
                }
                BarButton {
                    icon: "redo"
                    label: qsTr("Redo (Ctrl+Shift+Z)")
                    enabledState: root.future.length > 0
                    onActivated: root.redo()
                }
                BarButton {
                    icon: "trash"
                    label: qsTr("Clear all")
                    enabledState: root.marks.length > 0
                    onActivated: root.clearMarks()
                }
            }

            // Style of the next mark the current tool makes.
            StyleBar {
                visible: root.tool !== "" && root.tool !== "eraser"
                values: root.toolStyles[root.tool] || null
                colors: root.colors
                colorNames: root.colorNames
                picking: root.pickFor === "tool"
                onEdited: (key, value) => {
                    root.editToolStyle(key, value);
                    keys.forceActiveFocus();
                }
                onPickRequested: root.pickFor = root.pickFor === "tool" ? "" : "tool"
            }

            Row {
                visible: root.tool === "emoji"
                spacing: 2

                Repeater {
                    model: root.emojis

                    BarButton {
                        required property string modelData

                        text: modelData
                        label: modelData
                        checked: root.emoji === modelData
                        onActivated: root.emoji = modelData
                    }
                }
            }
        }
    }

    // Style bar of the selected mark, above it (below when there is no room).
    Rectangle {
        readonly property rect target: root.selectedMark ? root.screenBounds(root.selectedMark) : Qt.rect(0, 0, 0, 0)
        readonly property real above: target.y - height - root.rotateReach - Tokens.padMedium

        visible: root.selectedMark !== null && root.mode === "screenshot" && root.gesture !== "transform" && !root.editingText
        width: markStyle.implicitWidth + 2 * Tokens.padSmall
        height: markStyle.implicitHeight + 2 * Tokens.padSmall
        x: Math.max(Tokens.padSmall, Math.min(root.width - width - Tokens.padSmall, target.x + (target.width - width) / 2))
        y: above >= Tokens.padSmall ? above : Math.min(root.height - height - Tokens.padSmall, target.y + target.height + Tokens.padMedium)
        radius: Tokens.radiusCard
        color: Tokens.surface
        border.color: Tokens.border

        MouseArea {
            anchors.fill: parent
        }

        StyleBar {
            id: markStyle

            anchors.centerIn: parent
            values: root.selectedMark
            colors: root.colors
            colorNames: root.colorNames
            actions: true
            picking: root.pickFor === "mark"
            onEdited: (key, value) => {
                root.editStyle(key, value);
                keys.forceActiveFocus();
            }
            onPickRequested: root.pickFor = root.pickFor === "mark" ? "" : "mark"
            onDuplicateRequested: root.duplicateSelected()
            onDeleteRequested: root.removeMark(root.selected)
        }
    }

    Item {
        id: keys

        focus: true
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Escape) {
                if (root.pickFor !== "")
                    root.pickFor = "";
                else if (root.selected >= 0)
                    root.selected = -1;
                else
                    root.controller.cancel();
            } else if ((event.key === Qt.Key_Delete || event.key === Qt.Key_Backspace) && root.selected >= 0) {
                root.removeMark(root.selected);
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                root.confirm();
            } else if (event.matches(StandardKey.Undo)) {
                root.undo();
            } else if (event.matches(StandardKey.Redo)) {
                root.redo();
            } else {
                return;
            }
            event.accepted = true;
        }
    }
}
