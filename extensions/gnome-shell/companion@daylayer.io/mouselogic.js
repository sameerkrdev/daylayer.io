// SPDX-License-Identifier: GPL-3.0-or-later
// When a moving pointer counts as shaken (INP-130). Knows nothing of the shell.
const SHAKE_MS = 600;
const LEAST = 900; // Pixels of way in that time,
const TURNS = 3.5; // and so many times as long as the box it stayed in.

export class Shake {
    constructor() {
        this._points = [];
    }

    // The pointer is at x, y now; whether that ended a shake. `effort` is 1 for the usual one.
    add(at, x, y, effort = 1) {
        const points = this._points;
        while (points.length > 0 && points[0].at < at - SHAKE_MS)
            points.shift();
        points.push({at, x, y});
        let way = 0;
        for (let i = 1; i < points.length; i++)
            way += Math.hypot(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y);
        const xs = points.map(point => point.x), ys = points.map(point => point.y);
        const box = Math.hypot(Math.max(...xs) - Math.min(...xs), Math.max(...ys) - Math.min(...ys));
        if (way < LEAST * effort || way < box * TURNS)
            return false;
        this._points = [];
        return true;
    }
}
