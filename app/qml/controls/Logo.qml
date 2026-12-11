// SPDX-License-Identifier: GPL-3.0-or-later
// Daylayer's logo: a D made of the layers of a sunrise. On its tile as in the app icon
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
        const layer = (left, middle, radius, color) => {
            ctx.fillStyle = color;
            ctx.beginPath();
            ctx.moveTo(left, 32 - radius);
            ctx.lineTo(middle, 32 - radius);
            ctx.arc(middle, 32, radius, -Math.PI / 2, Math.PI / 2);
            ctx.lineTo(left, 32 + radius);
            ctx.closePath();
            ctx.fill();
        };
        ctx.reset();
        ctx.scale(width / 64, height / 64);
        if (mono) {
            layer(12, 22, 27, logo.color);
            ctx.globalCompositeOperation = "destination-out";
            layer(11, 22, 19.5, "black");
            ctx.globalCompositeOperation = "source-over";
            layer(12, 22, 11.5, logo.color);
            return;
        }
        ctx.fillStyle = "#2A2F5B";
        ctx.beginPath();
        ctx.roundedRect(2, 2, 60, 60, 14, 14);
        ctx.fill();
        layer(15.5, 26, 23, "#F0664F");
        layer(15.5, 26, 15.3, "#FFA552");
        layer(15.5, 26, 7.7, "#FFE6AA");
    }
    Accessible.ignored: true
}
