// SPDX-License-Identifier: GPL-3.0-or-later
// A 24-unit line icon drawn on a Canvas. Paths use M x y, L x y, Q cx cy x y, O cx cy r (circle)
// and Z; a command letter may touch its first number ("M6 3").
import QtQuick
import Daylayer

Canvas {
    id: icon

    property string name
    property color color: Tokens.text
    property bool filled: false
    readonly property var paths: ({
            star: "M12 3 L14.7 9 L21 9.7 L16.2 14 L17.6 20.5 L12 17.2 L6.4 20.5 L7.8 14 L3 9.7 L9.3 9 Z",
            bell: "M6 17 L6 11 Q6 5 12 5 Q18 5 18 11 L18 17 Z M4 17 L20 17 M10 20 L14 20",
            download: "M12 4 L12 15 M7 10 L12 15 L17 10 M5 20 L19 20",
            mirror: "M12 3 L12 21 M9 7 L3 17 L9 17 Z M15 7 L21 17 L15 17 Z",
            flip: "M3 12 L21 12 M7 9 L17 3 L17 9 Z M7 15 L17 21 L17 15 Z",
            flag: "M6 21 L6 4 L18 4 L15 8.5 L18 13 L6 13",
            sound: "M4 10 L8 10 L13 5 L13 19 L8 14 L4 14 Z M16 9 Q18 12 16 15 M18.5 6.5 Q22 12 18.5 17.5",
            calculator: "M6 3 L18 3 L18 21 L6 21 Z M9 7 L15 7 M9 12 L9.2 12 M12 12 L12.2 12 M15 12 L15.2 12 M9 16 L9.2 16 M12 16 L12.2 16 M15 16 L15.2 16",
            link: "M10 14 L14 10 M11 7 L13 5 Q16 3 19 6 Q21 9 19 11 L17 13 M13 17 L11 19 Q8 21 5 18 Q3 15 5 13 L7 11",
            back: "M15 5 L8 12 L15 19",
            chevron: "M9 5 L16 12 L9 19",
            select: "M6 3 L6 19 L10 15 L13 21 L15.5 20 L12.5 14 L18 14 Z",
            pen: "M4 20 L5 15 L16 4 L20 8 L9 19 Z M14 6 L18 10",
            ink: "M11 14 L12 10 L18 3 L22 7 L15 13 Z M2 20 L2.2 20 M6 20 L6.2 20 M10 19 L14 18",
            timer: "O 12 13 8 M12 9 L12 13 L15 15 M9 2 L15 2",
            vertical: "M8 3 L16 3 L16 21 L8 21 Z M11 8 L13 8 M11 12 L13 12",
            horizontal: "M3 8 L21 8 L21 16 L3 16 Z M8 11 L8 13 M12 11 L12 13",
            swap: "M4 8 L20 8 M16 4 L20 8 L16 12 M20 17 L4 17 M8 13 L4 17 L8 21",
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
            sidebar: "M3 4 L21 4 L21 20 L3 20 Z M9 4 L9 20",
            frame: "M3 4 L21 4 L21 20 L3 20 Z M7 8 L17 8 L17 16 L7 16 Z",
            image: "M4 5 L20 5 L20 19 L4 19 Z M4 16 L9 11 L13 15 L15 13 L20 18 O 15.5 9 1.5",
            undo: "M9 14 L4 9 L9 4 M4 9 L14 9 Q20 9 20 14 Q20 19 14 19 L10 19",
            pause: "M8 5 L8 19 M16 5 L16 19",
            toStart: "M6 5 L6 19 M18 5 L9 12 L18 19 Z",
            scissors: "O 6 6.5 2.5 O 6 17.5 2.5 M8 8 L20 18 M8 16 L20 6",
            play: "M7 4 L19 12 L7 20 Z",
            stop: "M6 6 L18 6 L18 18 L6 18 Z",
            redo: "M15 14 L20 9 L15 4 M20 9 L10 9 Q4 9 4 14 Q4 19 10 19 L14 19",
            trash: "M4 7 L20 7 M10 11 L10 17 M14 11 L14 17 M6 7 L7 20 L17 20 L18 7 M9 7 L9 4 L15 4 L15 7",
            layers: "M12 4 L21 9 L12 14 L3 9 Z M3 14 L12 19 L21 14",
            toFront: "M5 4 L19 4 M12 20 L12 8 M7 13 L12 8 L17 13",
            forward: "M12 20 L12 5 M6 11 L12 5 L18 11",
            backward: "M12 4 L12 19 M6 13 L12 19 L18 13",
            toBack: "M5 20 L19 20 M12 4 L12 16 M7 11 L12 16 L17 11",
            duplicate: "M9 9 L20 9 L20 20 L9 20 Z M15 9 L15 4 L4 4 L4 15 L9 15",
            picker: "M15 4 L20 9 M14 6 L18 10 M16 8 L7 17 L4 20 M7 17 L5 19",
            fill: "M4 6 L20 6 L20 18 L4 18 Z",
            bold: "M7 4 L13 4 Q17 4 17 8 Q17 12 13 12 L7 12 Z M7 12 L14 12 Q18 12 18 16 Q18 20 14 20 L7 20 Z",
            italic: "M10 4 L18 4 M14 4 L10 20 M6 20 L14 20",
            strike: "M17 7 Q16 4 12 4 Q7 4 7 8 Q7 10 9 11 M4 12 L20 12 M15 13.5 Q17 14.5 17 16 Q17 20 12 20 Q8 20 7 17",
            code: "M8 7 L3 12 L8 17 M16 7 L21 12 L16 17",
            heading: "M6 4 L6 20 M18 4 L18 20 M6 12 L18 12",
            quote: "M5 5 L5 19 M10 8 L20 8 M10 12 L20 12 M10 16 L16 16",
            bullets: "M9 6 L20 6 M9 12 L20 12 M9 18 L20 18 O 4.5 6 0.8 O 4.5 12 0.8 O 4.5 18 0.8",
            numbers: "M10 6 L20 6 M10 12 L20 12 M10 18 L20 18 M3.5 5 L5 4 L5 9 M3.5 15 Q6.5 14 6 16.5 L3.5 20 L6.5 20",
            tasks: "M4 5 L11 5 L11 12 L4 12 Z M6 8.5 L7.2 10 L9.3 7 M14 8.5 L20 8.5 M4 17 L20 17",
            note: "M6 3 L15 3 L19 7 L19 21 L6 21 Z M9 11 L16 11 M9 15 L16 15",
            solid: "M3 12 L21 12",
            dashed: "M3 12 L7 12 M10 12 L14 12 M17 12 L21 12",
            dotted: "M4 12 L4.2 12 M8 12 L8.2 12 M12 12 L12.2 12 M16 12 L16.2 12 M20 12 L20.2 12",
            close: "M6 6 L18 18 M18 6 L6 18",
            camera: "M4 8 L8 8 L10 5 L14 5 L16 8 L20 8 L20 19 L4 19 Z O 12 13 3.5",
            record: "O 12 12 7",
            monitor: "M3 4 L21 4 L21 16 L3 16 Z M12 16 L12 20 M8 20 L16 20",
            webcam: "O 12 10 7 O 12 10 2.5 M12 17 L12 20 M8 20 L16 20",
            microphone: "M12 3 Q15 3 15 6 L15 11 Q15 14 12 14 Q9 14 9 11 L9 6 Q9 3 12 3 Z M5 11 Q5 18 12 18 Q19 18 19 11 M12 18 L12 21 M9 21 L15 21",
            microphoneOff: "M12 3 Q15 3 15 6 L15 11 Q15 14 12 14 Q9 14 9 11 L9 6 Q9 3 12 3 Z M5 11 Q5 18 12 18 Q19 18 19 11 M12 18 L12 21 M9 21 L15 21 M3 3 L21 21",
            soundOff: "M4 10 L8 10 L13 5 L13 19 L8 14 L4 14 Z M16 9 L21 15 M21 9 L16 15",
            check: "M5 12 L10 17 L19 7",
            minus: "M6 12 L18 12",
            plus: "M6 12 L18 12 M12 6 L12 18",
            search: "O 11 11 6 M15.5 15.5 L20 20",
            grid: "M4 4 L10 4 L10 10 L4 10 Z M14 4 L20 4 L20 10 L14 10 Z M4 14 L10 14 L10 20 L4 20 Z M14 14 L20 14 L20 20 L14 20 Z",
            sliders: "M4 6 L20 6 M4 12 L20 12 M4 18 L20 18 O 9 6 2 O 15 12 2 O 7 18 2",
            keyboard: "M3 6 L21 6 L21 18 L3 18 Z M7 10 L7 10 M11 10 L11 10 M15 10 L15 10 M8 14 L16 14",
            folder: "M3 6 L9 6 L11 8 L21 8 L21 19 L3 19 Z",
            info: "O 12 12 9 M12 11 L12 16 M12 8 L12 8",
            theme: "O 12 12 8 M12 4 L12 20",
            accent: "M12 3 Q18 10 18 14 Q18 20 12 20 Q6 20 6 14 Q6 10 12 3 Z",
            power: "M12 3 L12 11 M7 6 Q3 10 5 15 Q8 20 12 20 Q16 20 19 15 Q21 10 17 6",
            calendar: "M4 6 L20 6 L20 20 L4 20 Z M4 10.5 L20 10.5 M8 3 L8 7.5 M16 3 L16 7.5",
            weather: "M7 19 Q3 19 3 15.2 Q3 11.5 7 11.5 Q7.5 6 12.5 6 Q17 6 17.6 11 Q21 11.2 21 15 Q21 19 17 19 Z",
            clipboard: "M8 5 L6 5 L6 21 L18 21 L18 5 L16 5 M9 3 L15 3 L15 7 L9 7 Z",
            film: "M3 5 L21 5 L21 19 L3 19 Z M7 5 L7 19 M17 5 L17 19 M3 9 L7 9 M3 15 L7 15 M17 9 L21 9 M17 15 L21 15",
            quality: "M4 18 L8 18 L8 14 L4 14 Z M10 18 L14 18 L14 10 L10 10 Z M16 18 L20 18 L20 6 L16 6 Z",
            scroll: "M5 10 L5 3 L19 3 L19 10 M12 8 L12 21 M7.5 16.5 L12 21 L16.5 16.5",
            mouse: "M12 3 Q18 3 18 9 L18 15 Q18 21 12 21 Q6 21 6 15 L6 9 Q6 3 12 3 Z M12 7 L12 11",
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
