// SPDX-License-Identifier: GPL-3.0-or-later
// Daylayer's logo: the day, a sun, rising over layers. On its tile as in the app icon
// (data/icons), or with `mono` in one colour.
import QtQuick
import Daylayer

Canvas {
    id: logo

    property bool mono: false
    property color color: Tokens.focus

    onColorChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d");
        // A sheet with round corners, seen from the side, around a height.
        const sheet = y => {
            const [w, h] = [21.5, 9.6];
            const [a, b, c, d] = [w * 0.16, h * 0.84, w * 0.86, h * 0.14];
            ctx.beginPath();
            ctx.moveTo(32 - a, y - b);
            ctx.quadraticCurveTo(32, y - h, 32 + a, y - b);
            ctx.lineTo(32 + c, y - d);
            ctx.quadraticCurveTo(32 + w, y, 32 + c, y + d);
            ctx.lineTo(32 + a, y + b);
            ctx.quadraticCurveTo(32, y + h, 32 - a, y + b);
            ctx.lineTo(32 - c, y + d);
            ctx.quadraticCurveTo(32 - w, y, 32 - c, y - d);
            ctx.closePath();
        };
        const shade = (from, to, stops) => {
            const result = ctx.createLinearGradient(0, from, 0, to);
            stops.forEach((stop, i) => result.addColorStop(i / (stops.length - 1), stop));
            return result;
        };
        ctx.reset();
        ctx.scale(width / 64, height / 64);
        if (mono) {
            // Without the tile there is room to be larger.
            ctx.translate(32, 32);
            ctx.scale(1.4, 1.4);
            ctx.translate(-32, -33.3);
        } else {
            ctx.fillStyle = shade(2, 62, ["#262A52", "#0E1024"]);
            ctx.beginPath();
            ctx.moveTo(32, 2);
            ctx.bezierCurveTo(52.5, 2, 62, 11.5, 62, 32);
            ctx.bezierCurveTo(62, 52.5, 52.5, 62, 32, 62);
            ctx.bezierCurveTo(11.5, 62, 2, 52.5, 2, 32);
            ctx.bezierCurveTo(2, 11.5, 11.5, 2, 32, 2);
            ctx.fill();
        }
        ctx.fillStyle = mono ? logo.color : shade(11, 35, ["#FFD681", "#FF8A4C", "#EE4B6A"]);
        ctx.beginPath();
        ctx.arc(32, 24.5, 13.5, 0, 2 * Math.PI);
        ctx.fill();
        ctx.fillStyle = mono ? logo.color : "#4A5192";
        ctx.globalAlpha = mono ? 0.5 : 1;
        sheet(mono ? 46 : 44);
        ctx.fill();
        ctx.globalAlpha = 1;
        // The upper sheet, with a gap around it.
        sheet(35.5);
        ctx.lineWidth = mono ? 6 : 3;
        ctx.strokeStyle = "#191C3B";
        ctx.globalCompositeOperation = mono ? "destination-out" : "source-over";
        ctx.stroke();
        ctx.globalCompositeOperation = "source-over";
        ctx.fillStyle = mono ? logo.color : "#8A93DE";
        ctx.fill();
    }
    Accessible.ignored: true
}
