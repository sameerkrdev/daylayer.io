// SPDX-License-Identifier: GPL-3.0-or-later
// The recent past of one number, or of two on the same scale, as lines with a filled ground. Parts
// in which nothing was recorded (-1) stay empty.
import QtQuick
import Daylayer

Card {
    id: graph

    property string title
    property string value // What it is now, in words.
    property string detail
    property var lines: [] // Lists of numbers, the oldest first.
    property real most: 1 // The top of the graph; 0 for the highest number in it.
    property real plotHeight: 72
    readonly property real highest: most > 0 ? most : Math.max(1, ...lines.map(line => Math.max(0, ...line)))

    readonly property real natural: inside.height + 2 * Tokens.padLarge

    height: natural
    Accessible.name: title + ": " + value

    Column {
        id: inside

        width: parent.width
        spacing: Tokens.padSmall

        Item {
            width: parent.width
            height: heading.height

            Text {
                id: heading

                text: graph.title
                textFormat: Text.PlainText
                color: Tokens.text
                font.pointSize: Tokens.textBody
                font.weight: Font.Medium
            }
            Text {
                anchors.right: parent.right
                text: graph.value
                textFormat: Text.PlainText
                color: Tokens.text
                font.pointSize: Tokens.textBody
                font.features: ({
                        "tnum": 1
                    })
            }
        }
        Canvas {
            id: plot

            readonly property var shown: graph.lines
            readonly property color first: Tokens.focus
            readonly property color second: Tokens.muted
            readonly property color ground: Tokens.border

            width: parent.width
            height: graph.plotHeight
            onShownChanged: requestPaint()
            onFirstChanged: requestPaint()
            onGroundChanged: requestPaint()
            onWidthChanged: requestPaint()
            onPaint: {
                const context = getContext("2d");
                context.reset();
                context.fillStyle = plot.ground;
                context.fillRect(0, height - 1, width, 1);
                graph.lines.forEach((line, i) => drawLine(context, line, i === 0 ? plot.first : plot.second, i === 0));
            }

            function drawLine(context: var, line: var, ink: color, filled: bool): void {
                const step = width / Math.max(1, line.length - 1);
                const at = number => height - 2 - (height - 4) * Math.min(1, number / graph.highest);
                let from = -1; // The first point of the piece without a gap.
                const finish = to => {
                    if (from >= 0 && filled) {
                        context.lineTo(to * step, height - 1);
                        context.lineTo(from * step, height - 1);
                        context.closePath();
                        context.globalAlpha = 0.14;
                        context.fillStyle = ink;
                        context.fill();
                        context.globalAlpha = 1;
                    }
                    from = -1;
                };
                // The ground first, then the line over it.
                for (const fills of filled ? [true, false] : [false]) {
                    for (let i = 0; i <= line.length; ++i) {
                        const gap = i === line.length || line[i] < 0;
                        if (!gap && from < 0) {
                            context.beginPath();
                            context.moveTo(i * step, at(line[i]));
                            from = i;
                        } else if (!gap) {
                            context.lineTo(i * step, at(line[i]));
                        } else if (from >= 0 && fills) {
                            finish(i - 1);
                        } else if (from >= 0) {
                            context.strokeStyle = ink;
                            context.lineWidth = 1.5;
                            context.stroke();
                            from = -1;
                        }
                    }
                }
            }
        }
        Text {
            visible: text !== ""
            width: parent.width
            text: graph.detail
            textFormat: Text.PlainText
            color: Tokens.muted
            wrapMode: Text.Wrap
            font.pointSize: Tokens.textHint
        }
    }
}
