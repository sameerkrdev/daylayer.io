// SPDX-License-Identifier: GPL-3.0-or-later
// The order of the top bar's items (topbar.js). It knows nothing of the shell, so that Node can
// check it. An order is {left, center, right}, each a list of keys.

export const BOXES = ['left', 'center', 'right'];
const MOST = 100; // Items in one box.

// `order` with lists of texts only, each key once; null when nothing is in it. It may come as JSON.
export function cleanOrder(order) {
    if (typeof order === 'string') {
        try {
            order = JSON.parse(order || 'null');
        } catch {
            return null;
        }
    }
    const seen = new Set();
    const result = {};
    for (const box of BOXES) {
        const keys = Array.isArray(order?.[box]) ? order[box].slice(0, MOST) : [];
        result[box] = keys.filter(key => {
            const isNew = typeof key === 'string' && key !== '' && !seen.has(key);
            seen.add(key);
            return isNew;
        });
    }
    return BOXES.some(box => result[box].length > 0) ? result : null;
}

// The items that are there `now`, in the wanted order. One that the order does not name stays in
// its box, after the item that it follows now.
export function arranged(now, order) {
    const there = new Set(BOXES.flatMap(box => now[box]));
    const named = new Set(BOXES.flatMap(box => order[box]));
    const result = {};
    for (const box of BOXES)
        result[box] = order[box].filter(key => there.has(key));
    for (const box of BOXES) {
        now[box].forEach((key, at) => {
            if (named.has(key))
                return;
            const before = now[box].slice(0, at).findLast(other => result[box].includes(other));
            result[box].splice(before === undefined ? 0 : result[box].indexOf(before) + 1, 0, key);
        });
    }
    return result;
}

// Keys that come twice get a number, such as two icons of one app.
export function numbered(keys) {
    const count = new Map();
    return keys.map(key => {
        const n = (count.get(key) ?? 0) + 1;
        count.set(key, n);
        return n > 1 ? `${key}#${n}` : key;
    });
}
