// SPDX-License-Identifier: GPL-3.0-or-later
// Markup drawn over a picture or over the live screen: the marks in three layers, the selected
// mark's frame, handles and style bar, and text editing. The screenshot overlay and the recording
// toolbar both use it, each with a MarkupToolbar for choosing tools.
//
// Coordinates are the canvas's own; it is meant to fill its window. Marks use the format
// documented in markup_painter.cpp. Pointer input comes either from the canvas's own mouse
// area (`handlesPointer`) or from the owner, which calls claims(), press(), move(), release()
// and doubleClick() so that it can mix markup with gestures of its own.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: canvas

    // Marks are drawn, and new ones made, only inside this rectangle.
    property rect bounds: Qt.rect(0, 0, width, height)
    // False: marks stay visible but cannot be made, selected or edited.
    property bool active: true
    property bool handlesPointer: false
    // New shapes, steps and emoji stay selected for adjusting. Off while recording, where the
    // selection frame would be in the video.
    property bool selectNewMarks: true
    // Tools chosen in MarkupTools make drawings that disappear after Preferences.drawingFadeSeconds.
    // For a live screen; goes with selectNewMarks off, as such marks cannot be selected.
    property bool canFade: false
    // The picture behind the canvas, pixelated, for blur marks. Empty: no blur tool.
    property string pixelatedSource
    // Shows the colour picker. A click then emits colorWanted(); the owner answers with
    // applyPickedColor() and the colour under the canvas at that point.
    property bool canPickColor: false

    property string tool: "pen"
    property string emoji: emojis[0]
    property var marks: []
    property var history: [] // Earlier versions of `marks`, for undo.
    property var future: [] // Undone versions, for redo.
    // Disappearing marks, each with `expires`, the time it is gone (ms). They are kept out of
    // `marks` so that undo never brings one back.
    property var fading: []
    property real now: 0 // The time, kept current while there are disappearing marks.
    readonly property int fadeOutTime: 600 // The last ms of a disappearing mark, as it fades.
    readonly property var shownMarks: marks.concat(fading)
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
            ink: {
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
                size: 16,
                stepStyle: "number"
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

    // Pointer gesture state: "transform", "draw", "erase", or "" when idle.
    property string gesture: ""
    property string handle: ""
    property point pressPoint: Qt.point(0, 0)
    property var pressMark: null
    property bool remembered: false

    readonly property var colors: ["#E5484D", "#F76B15", "#FFC53D", "#30A46C", "#12A594", "#0090FF", "#8E4EC6", "#D6409F", "#111111", "#FFFFFF"]
    readonly property var colorNames: [qsTr("Red"), qsTr("Orange"), qsTr("Yellow"), qsTr("Green"), qsTr("Teal"), qsTr("Blue"), qsTr("Purple"), qsTr("Pink"), qsTr("Black"), qsTr("White")]
    readonly property var emojis: ["😀", "😂", "😍", "🤔", "😮", "👍", "👎", "👉", "🎉", "🔥", "❤️", "⭐", "✅", "❌", "⚠️", "❓", "💡", "🚀"]
    readonly property var tools: MarkupTools.all.filter(t => (t.tool !== "blur" || pixelatedSource !== "") && (t.tool !== "ink" || canFade))
    // Size of handles, frames and the style bar compared with marks. A canvas shown scaled down
    // (the image editor's preview) sets 1 / its scale so they keep their size on screen.
    property real uiScale: 1
    readonly property real handleSize: 10 * uiScale
    readonly property int calloutPad: 10
    readonly property real rotateReach: 28 * uiScale

    // A key the canvas did not use (Enter, or Esc with nothing to deselect). The owner may
    // handle it and set event.accepted.
    signal keyPressed(var event)
    signal colorWanted(real x, real y)

    // History. Call remember() before changing `marks` so the change can be undone.
    function remember() {
        canvas.history = canvas.history.concat([canvas.marks]);
        canvas.future = [];
    }

    function addMark(mark) {
        if (mark.fades) {
            canvas.fading = canvas.fading.concat([Object.assign({}, mark, {
                    expires: Date.now() + Preferences.drawingFadeSeconds * 1000
                })]);
            return;
        }
        canvas.remember();
        canvas.marks = canvas.marks.concat([mark]);
    }

    function replaceMark(index, mark) {
        const next = canvas.marks.slice();
        next[index] = mark;
        canvas.marks = next;
    }

    function removeMark(index) {
        canvas.remember();
        canvas.marks = canvas.marks.slice(0, index).concat(canvas.marks.slice(index + 1));
        if (canvas.selected === index)
            canvas.selected = -1;
        else if (canvas.selected > index)
            canvas.selected -= 1;
    }

    function undo() {
        canvas.commitText();
        if (canvas.fading.length > 0) {
            canvas.fading = canvas.fading.slice(0, -1);
            return;
        }
        if (canvas.history.length === 0)
            return;
        canvas.future = canvas.future.concat([canvas.marks]);
        canvas.marks = canvas.history[canvas.history.length - 1];
        canvas.history = canvas.history.slice(0, -1);
        canvas.selected = -1;
    }

    function redo() {
        canvas.commitText();
        if (canvas.future.length === 0)
            return;
        canvas.history = canvas.history.concat([canvas.marks]);
        canvas.marks = canvas.future[canvas.future.length - 1];
        canvas.future = canvas.future.slice(0, -1);
        canvas.selected = -1;
    }

    function clearMarks() {
        canvas.commitText();
        canvas.fading = [];
        if (canvas.marks.length === 0)
            return;
        canvas.remember();
        canvas.marks = [];
        canvas.selected = -1;
    }

    function duplicateSelected() {
        if (!canvas.selectedMark)
            return;
        canvas.addMark(Object.assign({}, canvas.selectedMark, {
            points: canvas.selectedMark.points.map(v => v + 16)
        }));
        canvas.selected = canvas.marks.length - 1;
    }

    // How visible a mark still is, 1 to 0.
    function life(mark) {
        return mark.expires === undefined ? 1 : Math.max(0, Math.min(1, (mark.expires - canvas.now) / canvas.fadeOutTime));
    }

    // Styles.
    function newMark(kind, p) {
        return Object.assign({
            kind: kind === "ink" ? "pen" : kind,
            fades: canvas.canFade && MarkupTools.fades(kind),
            angle: 0,
            opacity: 1,
            text: "",
            points: [p.x, p.y]
        }, canvas.toolStyles[kind]);
    }

    // Black or white, whichever reads better on the colour (same rule as the saved image).
    function textOn(colorName) {
        return Qt.color(colorName).hslLightness > 0.6 ? "#000000" : "#FFFFFF";
    }

    function editStyle(key, value) {
        const mark = canvas.selectedMark;
        if (!mark)
            return;
        canvas.remember();
        let next = Object.assign({}, mark, {
            [key]: value
        });
        if ((mark.kind === "text" || mark.kind === "emoji") && (key === "size" || key === "bold"))
            next = canvas.fitText(next);
        canvas.replaceMark(canvas.selected, next);
    }

    function editToolStyle(key, value) {
        canvas.toolStyles = Object.assign({}, canvas.toolStyles, {
            [canvas.tool]: Object.assign({}, canvas.toolStyles[canvas.tool], {
                [key]: value
            })
        });
    }

    function pickColorAt(p) {
        canvas.colorWanted(p.x, p.y);
        canvas.pickFor = "";
    }

    // `color` is "#rrggbb"; it styles the selected mark or the current tool, whichever asked.
    function applyPickedColor(color) {
        const picked = color.toUpperCase();
        if (picked.length > 0 && canvas.pickFor !== "") {
            if (canvas.pickFor === "mark")
                canvas.editStyle("color", picked);
            else
                canvas.editToolStyle("color", picked);
        }
        canvas.pickFor = "";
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
        return mark.angle ? canvas.rotated(p, canvas.centreOf(canvas.boundsOf(mark)), -mark.angle) : p;
    }

    // The screen-aligned box around the turned mark.
    function screenBounds(mark) {
        const b = canvas.boundsOf(mark);
        if (!mark.angle)
            return b;
        const c = canvas.centreOf(b);
        const corners = [Qt.point(b.x, b.y), Qt.point(b.x + b.width, b.y), Qt.point(b.x, b.y + b.height), Qt.point(b.x + b.width, b.y + b.height)].map(q => canvas.rotated(q, c, mark.angle));
        const xs = corners.map(q => q.x), ys = corners.map(q => q.y);
        return Qt.rect(Math.min(...xs), Math.min(...ys), Math.max(...xs) - Math.min(...xs), Math.max(...ys) - Math.min(...ys));
    }

    function isLine(mark) {
        return mark.kind === "line" || mark.kind === "arrow";
    }

    function canTurn(mark) {
        return !canvas.isLine(mark) && mark.kind !== "step" && mark.kind !== "blur";
    }

    function handlesOf(mark) {
        if (canvas.isLine(mark))
            return ["p0", "p1"];
        const corners = ["nw", "ne", "sw", "se"];
        const names = ["text", "emoji", "step"].includes(mark.kind) ? corners : corners.concat(["n", "e", "s", "w"]);
        return canvas.canTurn(mark) ? names.concat(["rotate"]) : names;
    }

    // Where a handle sits, in the mark's own frame (line ends are on screen).
    function handlePoint(mark, name) {
        const p = mark.points;
        if (name === "p0")
            return Qt.point(p[0], p[1]);
        if (name === "p1")
            return Qt.point(p[p.length - 2], p[p.length - 1]);
        const b = canvas.boundsOf(mark);
        if (name === "rotate")
            return Qt.point(b.x + b.width / 2, b.y - canvas.rotateReach);
        const x = name.includes("w") ? b.x : (name.includes("e") ? b.x + b.width : b.x + b.width / 2);
        const y = name.includes("n") ? b.y : (name.includes("s") ? b.y + b.height : b.y + b.height / 2);
        return Qt.point(x, y);
    }

    function handleAt(p) {
        const mark = canvas.selectedMark;
        if (!mark)
            return "";
        const local = canvas.isLine(mark) ? p : canvas.toLocal(mark, p);
        for (const name of canvas.handlesOf(mark)) {
            const h = canvas.handlePoint(mark, name);
            if (Math.abs(h.x - local.x) <= 9 * canvas.uiScale && Math.abs(h.y - local.y) <= 9 * canvas.uiScale)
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
        for (let i = canvas.marks.length - 1; i >= 0; --i) {
            const mark = canvas.marks[i];
            if (kinds && !kinds.includes(mark.kind))
                continue;
            const local = canvas.toLocal(mark, p);
            const reach = 8 * canvas.uiScale + (mark.width || 0) / 2;
            if (mark.kind === "pen" || mark.kind === "marker" || canvas.isLine(mark)) {
                const q = mark.points;
                if (q.length === 2 && canvas.segmentDistance(local, q[0], q[1], q[0], q[1]) <= reach)
                    return i;
                for (let j = 0; j + 3 < q.length; j += 2) {
                    if (canvas.segmentDistance(local, q[j], q[j + 1], q[j + 2], q[j + 3]) <= reach)
                        return i;
                }
                continue;
            }
            if (mark.kind === "step" && canvas.contains(canvas.stepLabelRect(mark), local))
                return i;
            const b = canvas.boundsOf(mark);
            if (local.x >= b.x - reach && local.x <= b.x + b.width + reach && local.y >= b.y - reach && local.y <= b.y + b.height + reach)
                return i;
        }
        return -1;
    }

    // The mark moved and scaled into box `to`, given in its own frame. A turned mark is shifted so
    // that its unchanged side stays where it is on screen. `factor` scales its text size.
    function withBox(mark, to, factor) {
        const from = canvas.boundsOf(mark);
        const c = canvas.centreOf(from), c2 = canvas.centreOf(to);
        const d = Qt.point(c2.x - c.x, c2.y - c.y);
        const r = canvas.rotated(d, Qt.point(0, 0), mark.angle || 0);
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

    // A step's badge: its number, a letter (A to Z, then AA) or nothing for a dot.
    function stepBadge(mark) {
        if (mark.stepStyle === "dot")
            return "";
        if (mark.stepStyle !== "letter")
            return String(mark.number);
        let n = mark.number, letters = "";
        while (n > 0) {
            n -= 1;
            letters = String.fromCharCode(65 + n % 26) + letters;
            n = Math.floor(n / 26);
        }
        return letters;
    }

    // The pill beside a step that holds its label, or an empty rect when the label is empty.
    // `label` replaces the mark's text when given (while it is edited). The saved image uses the
    // same geometry: a gap of 0.3 radius, a pill as tall as the badge, half a radius of padding.
    function stepLabelRect(mark, label) {
        const text = label === undefined ? (mark.text || "") : label;
        if (text.length === 0)
            return Qt.rect(0, 0, 0, 0);
        const r = mark.size;
        return Qt.rect(mark.points[0] + 1.3 * r, mark.points[1] - r, metrics.advanceWidth(text) * r / 100 + r, 2 * r);
    }

    function measure(mark) {
        const m = mark.bold ? boldMetrics : metrics;
        const text = mark.text.length > 0 ? mark.text : " ";
        return Qt.size(m.advanceWidth(text) * mark.size / 100, m.height * mark.size / 100);
    }

    // A text or emoji mark with its box fitted to its text, top-left corner kept.
    function fitText(mark) {
        const b = canvas.boundsOf(mark);
        const boxed = Object.assign({}, mark, {
            points: [b.x, b.y, b.x + b.width, b.y + b.height]
        });
        const size = canvas.measure(mark);
        return canvas.withBox(boxed, Qt.rect(b.x, b.y, size.width, size.height), 1);
    }

    // The pressed mark changed by dragging `handle` from pressPoint to p.
    function transformed(p, snap) {
        const m = canvas.pressMark;
        const dx = p.x - canvas.pressPoint.x, dy = p.y - canvas.pressPoint.y;
        const h = canvas.handle;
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
        const b = canvas.boundsOf(m);
        const c = canvas.centreOf(b);
        if (h === "rotate") {
            let angle = (m.angle || 0) + (Math.atan2(p.y - c.y, p.x - c.x) - Math.atan2(canvas.pressPoint.y - c.y, canvas.pressPoint.x - c.x)) * 180 / Math.PI;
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
        const d = canvas.rotated(Qt.point(dx, dy), Qt.point(0, 0), -(m.angle || 0));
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
            return canvas.withBox(m, Qt.rect(x, y, w, hgt), factor);
        }
        const left = Math.min(x1, x2), top = Math.min(y1, y2);
        return canvas.withBox(m, Qt.rect(left, top, Math.max(2, Math.abs(x2 - x1)), Math.max(2, Math.abs(y2 - y1))), 1);
    }

    // Text.
    function startText(p, index) {
        canvas.commitText();
        canvas.editingMark = index;
        if (index >= 0) {
            const mark = canvas.marks[index];
            const b = canvas.boundsOf(mark);
            const pad = mark.kind === "callout" ? canvas.calloutPad : 0;
            if (mark.kind === "step")
                canvas.textPoint = Qt.point(mark.points[0] + 1.8 * mark.size, mark.points[1] - metrics.height * mark.size / 200);
            else
                canvas.textPoint = Qt.point(b.x + pad, b.y + pad);
            textEditor.text = mark.text;
        } else {
            canvas.textPoint = p;
            textEditor.text = "";
        }
        canvas.editingText = true;
        textEditor.forceActiveFocus();
    }

    function commitText() {
        if (!canvas.editingText)
            return;
        canvas.editingText = false;
        const text = textEditor.text;
        const index = canvas.editingMark;
        canvas.editingMark = -1;
        if (index >= 0 && index < canvas.marks.length) {
            const mark = canvas.marks[index];
            if (mark.fades) {
                // Kept among the marks while its label was typed (see clickTool); it fades now.
                canvas.marks = canvas.marks.filter((m, i) => i !== index);
                canvas.addMark(Object.assign({}, mark, {
                    text: text
                }));
            } else if (mark.kind === "text" && text.length === 0) {
                canvas.removeMark(index);
            } else if (text !== mark.text) {
                canvas.remember();
                const next = Object.assign({}, mark, {
                    text: text
                });
                canvas.replaceMark(index, mark.kind === "text" ? canvas.fitText(next) : next);
            }
        } else if (text.length > 0) {
            const mark = canvas.newMark("text", canvas.textPoint);
            mark.text = text;
            canvas.addMark(canvas.fitText(mark));
            if (canvas.selectNewMarks)
                canvas.selected = canvas.marks.length - 1;
        }
        keys.forceActiveFocus();
    }

    function addImage(url) {
        const s = canvas.bounds;
        const w = Math.min(s.width * 0.5, 480);
        const h = Math.min(s.height * 0.5, 360);
        const mark = canvas.newMark("image", Qt.point(s.x + (s.width - w) / 2, s.y + (s.height - h) / 2));
        mark.source = String(url);
        mark.points = mark.points.concat([mark.points[0] + w, mark.points[1] + h]);
        canvas.addMark(mark);
        canvas.tool = "";
        canvas.selected = canvas.marks.length - 1;
    }

    function chooseTool(name) {
        canvas.commitText();
        canvas.pickFor = "";
        canvas.tool = name;
        canvas.selected = -1;
    }

    // A tool used with a single click. Returns false for drag tools.
    function clickTool(p) {
        canvas.commitText();
        if (canvas.tool === "text") {
            canvas.startText(p, -1);
        } else if (canvas.tool === "step") {
            const mark = canvas.newMark("step", p);
            mark.number = canvas.shownMarks.reduce((n, m) => m.kind === "step" ? Math.max(n, m.number) : n, 0) + 1;
            // A step that disappears waits for its label before its time starts.
            if (mark.fades)
                canvas.marks = canvas.marks.concat([mark]);
            else
                canvas.addMark(mark);
            if (canvas.selectNewMarks)
                canvas.selected = canvas.marks.length - 1;
            // The label can be typed at once; leaving it empty keeps the plain step.
            canvas.startText(p, canvas.marks.length - 1);
        } else if (canvas.tool === "emoji") {
            const mark = canvas.newMark("emoji", p);
            mark.text = canvas.emoji;
            const size = canvas.measure(mark);
            mark.points = [p.x - size.width / 2, p.y - size.height / 2, p.x + size.width / 2, p.y + size.height / 2];
            canvas.addMark(mark);
            if (canvas.selectNewMarks)
                canvas.selected = canvas.marks.length - 1;
        } else {
            return false;
        }
        return true;
    }

    // Removes every mark and the undo history, as when the area under the marks changes.
    function reset() {
        canvas.editingText = false;
        canvas.editingMark = -1;
        canvas.drawing = null;
        canvas.gesture = "";
        canvas.selected = -1;
        canvas.pickFor = "";
        canvas.marks = [];
        canvas.fading = [];
        canvas.history = [];
        canvas.future = [];
    }

    function restoreFocus() {
        (canvas.editingText ? textEditor : keys).forceActiveFocus();
    }

    function contains(r, p) {
        return p.x >= r.x && p.x <= r.x + r.width && p.y >= r.y && p.y <= r.y + r.height;
    }

    // Pointer input. True when a press at p belongs to the markup whatever the owner would do
    // with it: the colour picker, a handle of the selected mark, or the selected mark itself.
    function claims(p) {
        if (!canvas.active)
            return false;
        if (canvas.pickFor !== "" || canvas.handleAt(p) !== "")
            return true;
        return canvas.selected >= 0 && canvas.tool !== "eraser" && canvas.contains(canvas.bounds, p) && canvas.markAt(p, null) === canvas.selected;
    }

    // Handles a press. False when it did nothing: outside `bounds`, or no tool and no mark at p.
    function press(p) {
        canvas.pressPoint = p;
        canvas.remembered = false;
        canvas.gesture = "";
        if (!canvas.editingText)
            keys.forceActiveFocus();
        if (!canvas.active)
            return false;
        if (canvas.pickFor !== "") {
            canvas.pickColorAt(p);
            return true;
        }
        // The selected mark's handles and body come first, whatever the tool.
        let h = canvas.handleAt(p);
        if (h === "" && canvas.claims(p))
            h = "move";
        if (h !== "") {
            canvas.commitText();
            canvas.pressMark = canvas.selectedMark;
            canvas.handle = h;
            canvas.gesture = "transform";
            return true;
        }
        if (!canvas.contains(canvas.bounds, p))
            return false;
        if (canvas.tool === "") {
            canvas.commitText();
            canvas.selected = canvas.markAt(p, null);
            if (canvas.selected < 0)
                return false;
            canvas.pressMark = canvas.selectedMark;
            canvas.handle = "move";
            canvas.gesture = "transform";
            return true;
        }
        canvas.selected = -1;
        if (canvas.tool === "eraser") {
            const i = canvas.markAt(p, null);
            if (i >= 0)
                canvas.removeMark(i);
            canvas.gesture = "erase";
        } else if (!canvas.clickTool(p)) {
            canvas.commitText();
            canvas.drawing = canvas.newMark(canvas.tool, p);
            canvas.gesture = "draw";
        }
        return true;
    }

    // `snap` turns in 15° steps (Shift held).
    function move(p, snap) {
        if (canvas.gesture === "transform") {
            if (!canvas.remembered) {
                canvas.remember();
                canvas.remembered = true;
            }
            canvas.replaceMark(canvas.selected, canvas.transformed(p, snap));
        } else if (canvas.gesture === "draw") {
            const d = canvas.drawing;
            const points = d.kind === "pen" || d.kind === "marker" ? d.points.concat([p.x, p.y]) : [d.points[0], d.points[1], p.x, p.y];
            canvas.drawing = Object.assign({}, d, {
                points: points
            });
        } else if (canvas.gesture === "erase") {
            const i = canvas.markAt(p, null);
            if (i >= 0)
                canvas.removeMark(i);
        }
    }

    function release() {
        if (canvas.gesture === "draw") {
            const d = canvas.drawing;
            canvas.drawing = null;
            const p = d.points;
            // A click without a drag makes no mark.
            if (Math.abs(p[p.length - 2] - p[0]) + Math.abs(p[p.length - 1] - p[1]) > 2) {
                canvas.addMark(d);
                // Shapes stay selected so they can be adjusted at once; strokes do not.
                if (canvas.selectNewMarks && d.kind !== "pen" && d.kind !== "marker")
                    canvas.selected = canvas.marks.length - 1;
                if (d.kind === "callout")
                    canvas.startText(Qt.point(0, 0), canvas.marks.length - 1);
            }
        } else if (canvas.gesture === "transform" && canvas.remembered && canvas.selectedMark && canvas.selectedMark.kind === "text") {
            canvas.replaceMark(canvas.selected, canvas.fitText(canvas.selectedMark));
        }
        canvas.gesture = "";
    }

    // Starts editing the text or callout at p. False when there is none.
    function doubleClick(p) {
        const i = canvas.active ? canvas.markAt(p, ["text", "callout", "step"]) : -1;
        if (i < 0)
            return false;
        canvas.selected = i;
        canvas.startText(Qt.point(0, 0), i);
        return true;
    }

    // The pointer shape the markup wants at p, or -1 when it has no opinion.
    function cursorAt(p) {
        if (!canvas.active)
            return -1;
        if (canvas.pickFor !== "")
            return Qt.CrossCursor;
        if (canvas.handleAt(p) !== "")
            return Qt.PointingHandCursor;
        const under = canvas.contains(canvas.bounds, p) ? canvas.markAt(p, null) : -1;
        if (under >= 0 && (under === canvas.selected || canvas.tool === ""))
            return Qt.SizeAllCursor;
        return -1;
    }

    // Esc, Delete, undo and redo. Returns true when the key was used.
    function handleKey(event) {
        if (!canvas.active)
            return false;
        if (event.key === Qt.Key_Escape && canvas.pickFor !== "")
            canvas.pickFor = "";
        else if (event.key === Qt.Key_Escape && canvas.selected >= 0)
            canvas.selected = -1;
        else if ((event.key === Qt.Key_Delete || event.key === Qt.Key_Backspace) && canvas.selected >= 0)
            canvas.removeMark(canvas.selected);
        else if (event.matches(StandardKey.Undo))
            canvas.undo();
        else if (event.matches(StandardKey.Redo))
            canvas.redo();
        else
            return false;
        return true;
    }

    onShownMarksChanged: shapes.requestPaint()
    onDrawingChanged: shapes.requestPaint()
    onActiveChanged: if (!active)
        commitText()
    onBoundsChanged: shapes.requestPaint()

    Timer {
        interval: 40
        repeat: true
        running: canvas.fading.length > 0
        onTriggered: {
            canvas.now = Date.now();
            const left = canvas.fading.filter(m => m.expires > canvas.now);
            if (left.length < canvas.fading.length)
                canvas.fading = left;
            else if (left.some(m => m.expires - canvas.now < canvas.fadeOutTime))
                shapes.requestPaint();
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: canvas.handlesPointer && canvas.active
        hoverEnabled: true
        cursorShape: Qt.CrossCursor

        onPressed: mouse => canvas.press(Qt.point(mouse.x, mouse.y))
        onPositionChanged: mouse => {
            const p = Qt.point(mouse.x, mouse.y);
            if (pressed) {
                canvas.move(p, mouse.modifiers & Qt.ShiftModifier);
            } else {
                const shape = canvas.cursorAt(p);
                cursorShape = shape >= 0 ? shape : Qt.CrossCursor;
            }
        }
        onReleased: canvas.release()
        onDoubleClicked: mouse => canvas.doubleClick(Qt.point(mouse.x, mouse.y))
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

    // Layer 1: blur and image marks.
    Item {
        x: canvas.bounds.x
        y: canvas.bounds.y
        width: canvas.bounds.width
        height: canvas.bounds.height
        clip: true

        Repeater {
            model: canvas.drawing && canvas.drawing.kind === "blur" ? canvas.marks.concat([canvas.drawing]) : canvas.marks

            Item {
                id: layered

                required property var modelData
                readonly property rect area: canvas.boundsOf(modelData)

                visible: modelData.kind === "blur" || modelData.kind === "image"
                x: area.x - canvas.bounds.x
                y: area.y - canvas.bounds.y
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
                    width: canvas.width
                    height: canvas.height
                    source: visible ? canvas.pixelatedSource : ""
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
        id: shapes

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
                const pill = canvas.stepLabelRect(mark);
                if (pill.width > 0)
                    ctx.roundedRect(pill.x, pill.y, pill.width, pill.height, mark.size, mark.size);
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
            ctx.rect(canvas.bounds.x, canvas.bounds.y, canvas.bounds.width, canvas.bounds.height);
            ctx.clip();
            const all = canvas.drawing ? canvas.shownMarks.concat([canvas.drawing]) : canvas.shownMarks;
            for (const mark of all) {
                if (mark.points.length < 2 || ["blur", "image", "text", "emoji"].includes(mark.kind))
                    continue;
                ctx.save();
                ctx.globalAlpha = (mark.opacity === undefined ? 1 : mark.opacity) * canvas.life(mark);
                if (mark.angle) {
                    const c = canvas.centreOf(canvas.boundsOf(mark));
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
        x: canvas.bounds.x
        y: canvas.bounds.y
        width: canvas.bounds.width
        height: canvas.bounds.height
        clip: true

        Repeater {
            model: canvas.shownMarks

            Item {
                id: textMark

                required property var modelData
                required property int index
                readonly property string kind: modelData.kind
                readonly property rect area: canvas.boundsOf(modelData)

                visible: ["text", "emoji", "callout", "step"].includes(kind) && !(canvas.editingText && canvas.editingMark === index && kind !== "step")
                x: area.x - canvas.bounds.x
                y: area.y - canvas.bounds.y
                width: area.width
                height: area.height
                rotation: modelData.angle || 0
                opacity: (modelData.opacity === undefined ? 1 : modelData.opacity) * canvas.life(modelData)

                Text {
                    anchors.fill: parent
                    anchors.margins: textMark.kind === "callout" ? canvas.calloutPad : 0
                    text: textMark.kind === "step" ? canvas.stepBadge(textMark.modelData) : (textMark.modelData.text || "")
                    color: textMark.kind === "callout" || textMark.kind === "step" ? canvas.textOn(textMark.modelData.color) : (textMark.modelData.color || "#000000")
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
                // A step's label, in the pill the shapes layer draws beside the badge.
                Text {
                    readonly property real radius: textMark.modelData.size || 16

                    visible: textMark.kind === "step" && (textMark.modelData.text || "") !== "" && !(canvas.editingText && canvas.editingMark === textMark.index)
                    x: 2.8 * radius
                    height: 2 * radius
                    text: textMark.modelData.text || ""
                    color: canvas.textOn(textMark.modelData.color || "#000000")
                    font.family: "sans-serif"
                    font.pixelSize: radius
                    verticalAlignment: Text.AlignVCenter
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }
            }
        }
    }

    // Frame and handles of the selected mark, in the mark's own turned frame.
    Item {
        id: markFrame

        readonly property var mark: canvas.selectedMark
        readonly property rect area: mark ? canvas.boundsOf(mark) : Qt.rect(0, 0, 0, 0)

        visible: mark !== null && !canvas.isLine(mark) && !(canvas.editingText && canvas.editingMark === canvas.selected)
        x: area.x
        y: area.y
        width: area.width
        height: area.height
        rotation: mark ? (mark.angle || 0) : 0

        Rectangle {
            anchors.fill: parent
            anchors.margins: -3 * canvas.uiScale
            color: "transparent"
            border.color: Tokens.focus
            border.width: canvas.uiScale
        }
        Rectangle {
            visible: markFrame.mark !== null && canvas.canTurn(markFrame.mark)
            x: markFrame.width / 2
            y: -canvas.rotateReach
            width: 1
            height: canvas.rotateReach - 3
            color: Tokens.focus
        }
        Repeater {
            model: markFrame.mark ? canvas.handlesOf(markFrame.mark) : []

            Rectangle {
                required property string modelData
                readonly property point spot: canvas.handlePoint(markFrame.mark, modelData)

                x: spot.x - markFrame.area.x - width / 2
                y: spot.y - markFrame.area.y - height / 2
                width: canvas.handleSize
                height: canvas.handleSize
                radius: modelData === "rotate" ? width / 2 : 2
                color: "#FFFFFF"
                border.color: Tokens.focus
                border.width: 2 * canvas.uiScale
            }
        }
    }
    Repeater {
        model: canvas.selectedMark && canvas.isLine(canvas.selectedMark) ? ["p0", "p1"] : []

        Rectangle {
            required property string modelData
            readonly property point spot: canvas.handlePoint(canvas.selectedMark, modelData)

            x: spot.x - width / 2
            y: spot.y - height / 2
            width: canvas.handleSize + 2
            height: canvas.handleSize + 2
            radius: width / 2
            color: "#FFFFFF"
            border.color: Tokens.focus
            border.width: 2 * canvas.uiScale
        }
    }

    // The pill behind a step label while it is edited, growing with the text.
    Rectangle {
        readonly property rect pill: textEditor.inStep ? canvas.stepLabelRect(textEditor.mark, textEditor.text + " ") : Qt.rect(0, 0, 0, 0)

        visible: canvas.editingText && textEditor.inStep
        x: pill.x
        y: pill.y
        width: pill.width
        height: pill.height
        radius: height / 2
        color: textEditor.inStep ? textEditor.mark.color : "transparent"
    }

    TextInput {
        id: textEditor

        readonly property var mark: canvas.editingMark >= 0 && canvas.editingMark < canvas.marks.length ? canvas.marks[canvas.editingMark] : null
        readonly property bool inCallout: mark !== null && mark.kind === "callout"
        readonly property bool inStep: mark !== null && mark.kind === "step"
        readonly property point pivot: mark ? canvas.centreOf(canvas.boundsOf(mark)) : Qt.point(x, y)

        visible: canvas.editingText
        x: canvas.textPoint.x
        y: canvas.textPoint.y
        width: inCallout ? Math.max(40, canvas.boundsOf(mark).width - 2 * canvas.calloutPad) : Math.max(40, contentWidth + 4)
        color: inCallout || inStep ? canvas.textOn(mark.color) : (mark ? mark.color : canvas.toolStyles.text.color)
        font.family: "sans-serif"
        font.pixelSize: mark ? mark.size : canvas.toolStyles.text.size
        font.bold: mark ? !!mark.bold && !inStep : canvas.toolStyles.text.bold
        wrapMode: inCallout ? TextInput.WordWrap : TextInput.NoWrap
        cursorVisible: true
        Accessible.role: Accessible.EditableText
        Accessible.name: qsTr("Text to add")
        transform: Rotation {
            origin.x: textEditor.pivot.x - textEditor.x
            origin.y: textEditor.pivot.y - textEditor.y
            angle: textEditor.mark ? (textEditor.mark.angle || 0) : 0
        }
        onAccepted: canvas.commitText()
        // Esc leaves the text as it was; undo with nothing typed takes the mark back.
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Escape) {
                text = mark ? mark.text : "";
                canvas.commitText();
            } else if (event.matches(StandardKey.Undo) && !canUndo) {
                canvas.undo();
            } else {
                return;
            }
            event.accepted = true;
        }
    }

    // Style bar of the selected mark, above it (below when there is no room).
    Rectangle {
        readonly property rect target: canvas.selectedMark ? canvas.screenBounds(canvas.selectedMark) : Qt.rect(0, 0, 0, 0)
        readonly property real above: target.y - height - canvas.rotateReach - Tokens.padMedium
        readonly property bool placedAbove: above + height * (1 - canvas.uiScale) >= Tokens.padSmall

        visible: canvas.active && canvas.selectedMark !== null && canvas.gesture !== "transform" && !canvas.editingText
        width: markStyle.implicitWidth + 2 * Tokens.padSmall
        height: markStyle.implicitHeight + 2 * Tokens.padSmall
        x: Math.max(Tokens.padSmall, Math.min(canvas.width - width - Tokens.padSmall, target.x + (target.width - width) / 2))
        y: placedAbove ? above : Math.min(canvas.height - height - Tokens.padSmall, target.y + target.height + Tokens.padMedium)
        scale: canvas.uiScale
        transformOrigin: placedAbove ? Item.Bottom : Item.Top
        radius: Tokens.radiusCard
        color: Tokens.surface
        border.color: Tokens.border

        MouseArea {
            anchors.fill: parent
        }

        StyleBar {
            id: markStyle

            anchors.centerIn: parent
            values: canvas.selectedMark
            colors: canvas.colors
            colorNames: canvas.colorNames
            canPick: canvas.canPickColor
            actions: true
            picking: canvas.pickFor === "mark"
            onEdited: (key, value) => {
                canvas.editStyle(key, value);
                canvas.restoreFocus();
            }
            onPickRequested: canvas.pickFor = canvas.pickFor === "mark" ? "" : "mark"
            onDuplicateRequested: canvas.duplicateSelected()
            onEditTextRequested: canvas.startText(Qt.point(0, 0), canvas.selected)
            onDeleteRequested: canvas.removeMark(canvas.selected)
        }
    }

    Item {
        id: keys

        focus: true
        Keys.onPressed: event => {
            if (canvas.handleKey(event))
                event.accepted = true;
            else
                canvas.keyPressed(event);
        }
    }
}
