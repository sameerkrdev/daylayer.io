// SPDX-License-Identifier: GPL-3.0-or-later
// Whether the mouse itself moved: Qt also tells a MouseArea so when a row slides under a mouse
// that lies still, and then no row may be chosen.
.pragma library

let last = null;

function moved(area, mouse) {
    const at = area.mapToGlobal(mouse.x, mouse.y);
    const other = last !== null && (Math.abs(at.x - last.x) >= 1 || Math.abs(at.y - last.y) >= 1);
    last = at;
    return other;
}

// For a window that just opened, perhaps under the mouse.
function forget() {
    last = null;
}
