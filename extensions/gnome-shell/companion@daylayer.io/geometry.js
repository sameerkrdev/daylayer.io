// SPDX-License-Identifier: GPL-3.0-or-later
// Where things go: places of a layout, the strips at the sides of a screen, and which place is
// free. A zone is [x, y, width, height] as parts of a screen. It knows nothing of the shell, so
// that Node can check it (tests/companion).

export const SAME = 24; // Terminals round their size to whole letters.

export const right = r => r.x + r.width;
export const bottom = r => r.y + r.height;
export const inside = (r, x, y, by = 0) =>
    x >= r.x - by && x < right(r) + by && y >= r.y - by && y < bottom(r) + by;
export const near = (a, b, by = SAME) => Math.abs(a.x - b.x) <= by && Math.abs(a.y - b.y) <= by &&
    Math.abs(right(a) - right(b)) <= by && Math.abs(bottom(a) - bottom(b)) <= by;
const clamp = (value, least, most) => Math.max(least, Math.min(most, value));

const THIRD = 1 / 3;
const HALVES = [[0, 0, 0.5, 1], [0.5, 0, 0.5, 1]];
const THIRDS = [[0, 0, THIRD, 1], [THIRD, 0, THIRD, 1], [2 * THIRD, 0, THIRD, 1]];
const QUARTERS = [[0, 0, 0.5, 0.5], [0.5, 0, 0.5, 0.5], [0, 0.5, 0.5, 0.5], [0.5, 0.5, 0.5, 0.5]];
const turned = zones => zones.map(([x, y, width, height]) => [y, x, height, width]);

export {HALVES, QUARTERS};

// What the strip at a side offers: the zones of a small picture, and which of them can be chosen
// there. The top has the user's own layouts instead.
export const AT_SIDE = {
    left: [
        {zones: HALVES, offers: [0]},
        {zones: THIRDS, offers: [0]},
        {zones: [[0, 0, 2 * THIRD, 1], [2 * THIRD, 0, THIRD, 1]], offers: [0]},
        {zones: QUARTERS, offers: [0, 2]},
    ],
    right: [
        {zones: HALVES, offers: [1]},
        {zones: THIRDS, offers: [2]},
        {zones: [[0, 0, THIRD, 1], [THIRD, 0, 2 * THIRD, 1]], offers: [1]},
        {zones: QUARTERS, offers: [1, 3]},
    ],
    bottom: [
        {zones: turned(HALVES), offers: [1]},
        {zones: turned(THIRDS), offers: [2]},
        {zones: [[0, 0, 1, THIRD], [0, THIRD, 1, 2 * THIRD]], offers: [1]},
        {zones: QUARTERS, offers: [2, 3]},
    ],
};

// The place of a zone in `area`; as core::zoneFrame() does it.
export function zoneRect([x, y, width, height], area, gap, atEdges) {
    const outer = atEdges ? gap : 0;
    const inner = Math.floor(gap / 2);
    const start = at => at < 1e-6 ? outer : inner;
    const end = at => at > 1 - 1e-6 ? outer : gap - inner;
    const left = area.x + Math.round(x * area.width) + start(x);
    const top = area.y + Math.round(y * area.height) + start(y);
    return {
        x: left, y: top,
        width: Math.max(1, area.x + Math.round((x + width) * area.width) - end(x + width) - left),
        height: Math.max(1,
            area.y + Math.round((y + height) * area.height) - end(y + height) - top),
    };
}

// The smallest zone that holds all of `zones`.
export function around(zones) {
    const x = Math.min(...zones.map(z => z[0]));
    const y = Math.min(...zones.map(z => z[1]));
    return [x, y, Math.max(...zones.map(z => z[0] + z[2])) - x,
        Math.max(...zones.map(z => z[1] + z[3])) - y];
}

// The side of the screen that the pointer is within `by` of, counted from the free `area`; '' for
// none. In a corner the nearest one.
export function sideNear(screen, area, x, y, by) {
    if (!inside(screen, x, y))
        return '';
    const apart = {
        top: y - area.y, left: x - area.x, right: right(area) - 1 - x, bottom: bottom(area) - 1 - y,
    };
    const [side, distance] = Object.entries(apart).reduce((a, b) => b[1] < a[1] ? b : a);
    return distance < by ? side : '';
}

// Where a strip `length` long and `depth` deep stands: at its side of `area`, with its middle at
// the pointer, or at the middle of the screen for the top.
export function stripRect(side, area, length, depth, x, y) {
    const lies = side === 'top' || side === 'bottom';
    const width = Math.min(area.width, lies ? length : depth);
    const height = Math.min(area.height, lies ? depth : length);
    const at = {
        x: clamp(Math.round(x - width / 2), area.x, right(area) - width),
        y: clamp(Math.round(y - height / 2), area.y, bottom(area) - height),
    };
    if (side === 'top')
        return {x: Math.round(area.x + (area.width - width) / 2), y: area.y, width, height};
    if (side === 'bottom')
        return {x: at.x, y: bottom(area) - height, width, height};
    return {x: side === 'left' ? area.x : right(area) - width, y: at.y, width, height};
}

// Whether the pointer still belongs to the strip: on it, `by` around it, or between it and the
// screen's edge.
export function keepsStrip(side, strip, screen, x, y, by) {
    const reach = {x: strip.x - by, y: strip.y - by, width: strip.width + 2 * by,
        height: strip.height + 2 * by};
    if (side === 'left')
        [reach.x, reach.width] = [screen.x, right(reach) - screen.x];
    else if (side === 'right')
        reach.width = right(screen) - reach.x;
    else if (side === 'top')
        [reach.y, reach.height] = [screen.y, bottom(reach) - screen.y];
    else
        reach.height = bottom(screen) - reach.y;
    return inside(reach, x, y) && inside(screen, x, y);
}

const overlap = (a, b) =>
    Math.max(0, Math.min(right(a), right(b)) - Math.max(a.x, b.x)) *
    Math.max(0, Math.min(bottom(a), bottom(b)) - Math.max(a.y, b.y));

// Which of `places` a window should have, or -1: the 'left' or 'right' most one, or the 'best':
// the largest with nothing in it, else the one with the least in it.
export function choosePlace(which, places, windows) {
    if (places.length === 0)
        return -1;
    const size = r => r.width * r.height;
    const taken = places.map(place => windows.reduce((sum, w) => sum + overlap(place, w), 0) /
        size(place));
    const free = share => share < 0.1; // Gaps and shadows.
    const better = {
        left: (a, b) => places[a].x - places[b].x || places[a].y - places[b].y,
        right: (a, b) => right(places[b]) - right(places[a]) || places[a].y - places[b].y,
        best: (a, b) => {
            if (free(taken[a]) && free(taken[b]))
                return size(places[b]) - size(places[a]) || a - b;
            return taken[a] - taken[b] || a - b;
        },
    }[which];
    return better ? places.map((_place, index) => index).sort(better)[0] : -1;
}

// The place beside `from` on a side ('left', 'right', 'up', 'down'), or -1; as core::nextTo().
export function placeBeside(places, from, side) {
    const across = side === 'left' || side === 'right';
    const onwards = side === 'right' || side === 'down';
    const middle = r => across ? r.x + r.width / 2 : r.y + r.height / 2;
    const other = r => across ? r.y + r.height / 2 : r.x + r.width / 2;
    const inLine = place => across
        ? Math.min(bottom(place), bottom(from)) > Math.max(place.y, from.y)
        : Math.min(right(place), right(from)) > Math.max(place.x, from.x);
    let best = -1;
    let least = Infinity;
    places.forEach((place, index) => {
        const ahead = (middle(place) - middle(from)) * (onwards ? 1 : -1);
        if (ahead <= 1 || near(place, from) || !inLine(place))
            return;
        const score = ahead + 2 * Math.abs(other(place) - other(from));
        if (score < least)
            [best, least] = [index, score];
    });
    return best;
}

// How `count` cards share a place `width` wide: how many stand in a row, and how wide each is.
export function cardGrid(count, width, {least = 180, most = 320, gap = 12} = {}) {
    const inRow = clamp(Math.floor((width + gap) / (least + gap)), 1, Math.max(1, count));
    const card = Math.floor((width - (inRow - 1) * gap) / inRow);
    return {inRow, card: clamp(card, 1, most)};
}

// The radius of the corners of a window: what the user set, or 0 for a window that draws no
// shadow, as those are square. No app says its radius; libadwaita's is `usual`.
export function cornerRadius(chosen, frame, buffer, usual = 15) {
    if (chosen >= 0)
        return chosen;
    return buffer.width > frame.width && buffer.height > frame.height ? usual : 0;
}

// Takes a strip `size` deep off a side of `box`: {strip, rest}, each {x1, y1, x2, y2}.
export function cutSide(side, box, size, spacing) {
    const strip = {...box};
    const rest = {...box};
    if (side === 'left') {
        strip.x2 = box.x1 + size;
        rest.x1 = strip.x2 + spacing;
    } else if (side === 'right') {
        strip.x1 = box.x2 - size;
        rest.x2 = strip.x1 - spacing;
    } else if (side === 'top') {
        strip.y2 = box.y1 + size;
        rest.y1 = strip.y2 + spacing;
    } else {
        strip.y1 = box.y2 - size;
        rest.y2 = strip.y1 - spacing;
    }
    return {strip, rest};
}

// `list` with the entry at `from` moved to `to`. A shorter list gets empty entries first, as the
// names of desktops may be fewer than the desktops.
export function movedEntry(list, from, to) {
    const result = [...list];
    while (result.length <= Math.max(from, to))
        result.push('');
    result.splice(to, 0, ...result.splice(from, 1));
    while (result.length > 0 && result.at(-1) === '')
        result.pop();
    return result;
}

// Whether no screen lies beyond a corner ('top-left', …) of `screens[index]`, so that the pointer
// can be pushed against it.
export function cornerIsFree(screens, index, corner) {
    const screen = screens[index];
    const [down, across] = corner.split('-');
    const x = across === 'left' ? screen.x : right(screen) - 1;
    const y = down === 'top' ? screen.y : bottom(screen) - 1;
    const outX = across === 'left' ? x - 1 : x + 1;
    const outY = down === 'top' ? y - 1 : y + 1;
    return !screens.some((other, at) => at !== index &&
        (inside(other, outX, y) || inside(other, x, outY)));
}

// Whether no screen lies under `screens[index]`.
export function bottomIsFree(screens, index) {
    const screen = screens[index];
    return !screens.some((other, at) => at !== index && other.y === bottom(screen) &&
        other.x < right(screen) && right(other) > screen.x);
}
