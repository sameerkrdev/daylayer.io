// SPDX-License-Identifier: GPL-3.0-or-later
// A 24-unit line icon drawn on a Canvas. Paths use M x y, L x y, Q cx cy x y, O cx cy r (circle)
// and Z; a command letter may touch its first number ("M6 3"). "place:0,0,0.5,1" is a screen with a
// part of it filled (left, top, width, height), for a window command.
import QtQuick
import Daylayer
import "iconPaths.js" as Lines

Canvas {
    id: icon

    property string name
    property color color: Tokens.text
    property bool filled: false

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
        if (name.startsWith("place:")) {
            const [x, y, w, h] = name.slice(6).split(",").map(Number);
            ctx.strokeRect(2.5, 4.5, 19, 15);
            ctx.fillRect(4.5 + 15 * x, 6.5 + 11 * y, 15 * w, 11 * h);
            return;
        }
        ctx.beginPath();
        const t = (Lines.paths[name] || "").match(/[A-Z]|-?[0-9.]+/g) || [];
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
