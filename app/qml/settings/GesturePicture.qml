// SPDX-License-Identifier: GPL-3.0-or-later
// A small hand on a touchpad that shows one gesture: its fingers, and where they go.
import QtQuick
import Daylayer

Canvas {
    id: picture

    property int fingers: 3
    // "left", "right", "up", "down", "pinch-in", "pinch-out", "tap" or "hold".
    property string kind: "left"
    property color ink: Tokens.muted
    property color mark: Tokens.accentFill

    function arrow(ctx: var, x: real, y: real, dx: real, dy: real): void {
        const length = 13;
        const head = 4;
        ctx.beginPath();
        ctx.moveTo(x, y);
        ctx.lineTo(x + dx * length, y + dy * length);
        ctx.moveTo(x + dx * (length - head) - dy * head, y + dy * (length - head) + dx * head);
        ctx.lineTo(x + dx * length, y + dy * length);
        ctx.lineTo(x + dx * (length - head) + dy * head, y + dy * (length - head) - dx * head);
        ctx.stroke();
    }

    implicitWidth: 84
    implicitHeight: 60
    Accessible.ignored: true // The row says it in words.
    onFingersChanged: requestPaint()
    onKindChanged: requestPaint()
    onInkChanged: requestPaint()
    onMarkChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();
        ctx.lineCap = "round";
        ctx.lineJoin = "round";
        // The touchpad.
        ctx.lineWidth = 1.5;
        ctx.strokeStyle = ink;
        ctx.beginPath();
        ctx.roundedRect(1, 1, width - 2, height - 2, 8, 8);
        ctx.stroke();
        ctx.clip();
        // The fingers, from the hand below it; the middle ones are longer.
        const spread = kind.startsWith("pinch") ? 13 : 10;
        const middle = width / 2;
        const tips = [];
        for (let i = 0; i < fingers; i++) {
            const from = i - (fingers - 1) / 2;
            tips.push({
                x: middle + from * spread,
                y: 25 + Math.abs(from) * 3
            });
        }
        ctx.globalAlpha = 0.45;
        ctx.lineWidth = 7;
        for (const tip of tips) {
            ctx.beginPath();
            ctx.moveTo(tip.x, tip.y);
            ctx.lineTo(middle + (tip.x - middle) * 0.8, height - 8);
            ctx.stroke();
        }
        ctx.fillStyle = ink;
        ctx.fillRect(middle - fingers * 5, height - 12, fingers * 10, 12);
        ctx.globalAlpha = 1;
        ctx.strokeStyle = mark;
        ctx.fillStyle = mark;
        ctx.lineWidth = 2;
        const resting = kind === "tap" || kind === "hold";
        for (const tip of tips) {
            ctx.beginPath();
            ctx.arc(tip.x, tip.y, resting ? 3.5 : 2.5, 0, 2 * Math.PI);
            ctx.fill();
            if (kind === "hold") { // A ring stands for the time they rest.
                ctx.beginPath();
                ctx.arc(tip.x, tip.y - 14, 2, 0, 2 * Math.PI);
                ctx.stroke();
            }
        }
        if (resting)
            return;
        const last = tips[tips.length - 1];
        if (kind === "left")
            arrow(ctx, tips[0].x - 8, 24, -1, 0);
        else if (kind === "right")
            arrow(ctx, last.x + 8, 24, 1, 0);
        else if (kind === "up")
            arrow(ctx, middle, 18, 0, -1);
        else if (kind === "down")
            arrow(ctx, last.x + 12, 18, 0, 1);
        else if (kind === "pinch-in") {
            arrow(ctx, 6, 24, 1, 0);
            arrow(ctx, width - 6, 24, -1, 0);
        } else {
            arrow(ctx, tips[0].x - 7, 24, -1, 0);
            arrow(ctx, last.x + 7, 24, 1, 0);
        }
    }
}
