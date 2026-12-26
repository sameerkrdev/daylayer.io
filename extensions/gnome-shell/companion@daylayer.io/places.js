// SPDX-License-Identifier: GPL-3.0-or-later
// Where widgets go on the desktop (NOT-121, NOT-122). A place is {screen, x, y, width, height}: the
// key of a monitor, and pixels from the top left of its free area before GNOME scales them. It
// knows nothing of the shell, so that Node can check it.

export const STEP = 16; // The grid.
export const SIZES = {small: [160, 160], medium: [336, 160], large: [336, 336]};
export const SMALLEST = [128, 96]; // Of a note, which has any size.
const LARGEST = 1200;

export const stepped = value => Math.round(value / STEP) * STEP;

// Names the monitors that are connected now, whatever their order: places are kept for each such
// set. `screens` are [{key, width, height}].
export function setupKey(screens) {
    return screens.map(({key, width, height}) => `${key} ${width}x${height}`).sort().join(' + ');
}

// `place` moved, and made smaller if it must be, so that all of it is on its screen.
export function fitted(place, screen) {
    const width = Math.min(place.width, screen.width);
    const height = Math.min(place.height, screen.height);
    return {
        screen: screen.key, width, height,
        x: Math.max(0, Math.min(screen.width - width, place.x)),
        y: Math.max(0, Math.min(screen.height - height, place.y)),
    };
}

export function snapped(place, screen) {
    return fitted({...place, x: stepped(place.x), y: stepped(place.y)}, screen);
}

// The place of a note that is dragged by an edge or a corner: `across` and `down` are -1 for the left
// and the top one, 1 for the right and the bottom one, 0 for neither. The other side stays.
export function resized(place, dx, dy, screen, across = 1, down = 1) {
    const size = (now, by, least, most) =>
        Math.max(least, Math.min(most, LARGEST, stepped(now + by)));
    const right = place.x + place.width;
    const bottom = place.y + place.height;
    const width = across === 0 ? place.width
        : size(place.width, dx * across, SMALLEST[0], across < 0 ? right : screen.width - place.x);
    const height = down === 0 ? place.height
        : size(place.height, dy * down, SMALLEST[1], down < 0 ? bottom : screen.height - place.y);
    return {
        ...place, width, height,
        x: across < 0 ? right - width : place.x,
        y: down < 0 ? bottom - height : place.y,
    };
}

const overlap = (a, b) => a.x < b.x + b.width && b.x < a.x + a.width &&
    a.y < b.y + b.height && b.y < a.y + a.height;

// The first free place on `screen`, from the top right down and then to the left, as icons usually
// are on the left, a step apart from the others. The top right corner when nothing is free.
export function freePlace([width, height], screen, taken) {
    const here = taken.filter(place => place.screen === screen.key).map(place => ({
        x: place.x - STEP, y: place.y - STEP,
        width: place.width + 2 * STEP, height: place.height + 2 * STEP,
    }));
    const last = fitted({x: screen.width - width - STEP, y: STEP, width, height}, screen);
    for (let x = last.x; x >= 0; x -= STEP) {
        for (let y = STEP; y + height <= screen.height; y += STEP) {
            const place = {x, y, width, height};
            if (!here.some(other => overlap(place, other)))
                return {screen: screen.key, ...place};
        }
    }
    return last;
}

// Where a widget is while these monitors are connected: where the user had it with them, or else
// where it was last, on the same monitor or the first one. Null for a new widget.
// `screens` starts with the primary monitor.
export function placeFor(widget, screens) {
    const place = widget.places?.[setupKey(screens)] ?? widget.last;
    if (!place || screens.length === 0)
        return null;
    return fitted(place, screens.find(screen => screen.key === place.screen) ?? screens[0]);
}

// After which of the window group's children the widgets go: the wallpaper and the windows of a
// desktop icons extension. -1 for none. `kinds` are 'background', 'desktop', 'window' (one that
// shows) or anything else, from the lowest up.
export function seatAfter(kinds) {
    let seat = -1;
    for (const [index, kind] of kinds.entries()) {
        if (kind === 'background' || kind === 'desktop')
            seat = index;
        else if (kind === 'window')
            break;
    }
    return seat;
}
