// SPDX-License-Identifier: GPL-3.0-or-later
// The sums of look.js: which of its parts the settings ask for, colours, and icons that grow under
// the pointer. It knows nothing of the shell, so that Node can check it.

import {cleanOrder} from './barlogic.js';

const REACH = 2.5; // Icons to each side of the pointer that grow too.
const MOST_GROWTH = 1; // At 100 %: twice the size.

const kept = (value, least, most, otherwise) =>
    typeof value === 'number' && Number.isFinite(value)
        ? Math.max(least, Math.min(most, value)) : otherwise;

// The parts to run, each with what it needs and nothing else, so that a part whose settings did not
// change can stay as it is. `config` is what Daylayer sends, `{}` for nothing at all.
export function partsOf(config, onBattery) {
    const {bar = {}, dock = {}, blur = {}, windows = {}, shell = {}} = config ?? {};
    const blurs = !(onBattery && blur.batteryOff !== false);
    const strength = kept(blur.strength, 5, 100, 40);
    const tint = kept(blur.tint, 0, 100, 30) / 100;
    const surface = {strength, tint};
    const parts = {};
    if (typeof shell.file === 'string' && shell.file !== '')
        parts.theme = {file: shell.file};
    const speed = kept(windows.speed, 25, 200, 100);
    if (speed !== 100)
        parts.speed = {factor: speed / 100};

    const barBlur = blurs && bar.blur === true;
    const opacity = kept(bar.opacity, 0, 100, 100) / 100;
    const height = Math.round(kept(bar.height, 0, 64, 0));
    const floating = bar.floating === true;
    // One that hides comes over windows and the overview, so it must not be see-through there.
    if (barBlur || opacity < 1 || height > 0 || floating || bar.autohide === true)
        parts.bar = {alpha: barBlur ? tint : opacity, height, floating};
    const clock = ['left', 'right'].includes(bar.clock) ? bar.clock : 'center';
    if (clock !== 'center' || bar.hideActivities === true)
        parts.items = {clock, hideActivities: bar.hideActivities === true};
    const order = cleanOrder(bar.order);
    if (order) {
        parts.order = {order};
        if (parts.items) // The order has the clock's place, too.
            parts.items.clock = 'center';
    }
    if (bar.autohide === true)
        parts.autohide = {};
    // The bar blurs what is behind it: the wallpaper, or windows when it comes over them.
    if (barBlur)
        parts.barBlur = {strength, windows: bar.autohide === true};

    const radius = Math.round(kept(dock.radius, -1, 40, -1));
    const margin = Math.round(kept(dock.margin, 0, 40, 0));
    const magnify = kept(dock.magnify, 0, 100, 0) / 100;
    const dockBlur = blurs && dock.blur === true ? surface : null;
    if (radius >= 0 || margin > 0 || magnify > 0 || dockBlur)
        parts.dock = {radius, margin, magnify, blur: dockBlur};

    if (blurs) {
        for (const name of ['overview', 'folders', 'menus', 'notifications']) {
            if (blur[name] === true)
                parts[name] = surface;
        }
    }
    return parts;
}

// `color` is {red, green, blue}, 0 to 255.
export function rgba({red, green, blue}, alpha) {
    return `rgba(${red}, ${green}, ${blue}, ${alpha.toFixed(2)})`;
}

// How each icon grows with the pointer at `at`: {scale, shift} for each of `icons`, which are
// {start, size} along the dock, and how far the dock itself grows at both ends. What is under the
// pointer stays under it.
export function grown(icons, at, strength) {
    const extras = icons.map(({start, size}) => {
        const away = Math.abs(start + size / 2 - at) / size;
        return away >= REACH ? 0
            : size * strength * MOST_GROWTH * (1 + Math.cos(Math.PI * away / REACH)) / 2;
    });
    // The room that grows before the pointer.
    const before = icons.reduce((sum, {start, size}, i) =>
        sum + extras[i] * Math.max(0, Math.min(1, (at - start) / size)), 0);
    let sum = 0;
    const result = icons.map(({size}, i) => {
        const shift = sum + extras[i] / 2 - before;
        sum += extras[i];
        return {scale: 1 + extras[i] / size, shift};
    });
    return {icons: result, before, after: sum - before};
}

// The part of `rect` inside `limits`, both {x, y, width, height}; null when there is none.
export function inside(rect, limits) {
    const x = Math.max(rect.x, limits.x);
    const y = Math.max(rect.y, limits.y);
    const width = Math.min(rect.x + rect.width, limits.x + limits.width) - x;
    const height = Math.min(rect.y + rect.height, limits.y + limits.height) - y;
    return width >= 1 && height >= 1 ? {x, y, width, height} : null;
}

// Whether `path` is the style sheet of a theme in one of the `folders`, and nothing cleverer.
export function isThemeFile(path, folders) {
    return folders.some(folder => {
        if (!path.startsWith(`${folder}/`))
            return false;
        const [name, ...rest] = path.slice(folder.length + 1).split('/');
        return name !== '' && !name.startsWith('.') &&
            rest.join('/') === 'gnome-shell/gnome-shell.css';
    });
}

// An actor's own style with ours after it, and without it again. Others may write the style too,
// from what they read, so ours is taken out wherever it is.
export function withStyle(style, ours) {
    return ours === '' ? style : `${style}${style === '' || style.endsWith(';') ? '' : ';'}${ours}`;
}
export function withoutStyle(style, ours) {
    return ours === '' ? style : style.replaceAll(ours, '');
}
