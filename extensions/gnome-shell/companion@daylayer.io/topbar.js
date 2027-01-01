// SPDX-License-Identifier: GPL-3.0-or-later
// The places of the top bar's items, GNOME's, Daylayer's and those of other extensions (ADR 0049).
// It only moves them within and between the bar's three boxes; each goes back where it was when
// this ends. What they show and do stays their own.
import Clutter from 'gi://Clutter';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';

import {BOXES, arranged, numbered} from './barlogic.js';

const SOON_MS = 150; // New items come in groups, and some get their name a moment later.
const CALM_MS = 10000;
const MOST = 20; // So often in CALM_MS; more means that another extension moves them back.

const boxes = () => ({
    left: Main.panel._leftBox, center: Main.panel._centerBox, right: Main.panel._rightBox,
});

// A name that is the same after the next login. An app's icon has a new D-Bus name each time.
function keyOf(role, indicator) {
    if (!role.startsWith('appindicator-'))
        return role;
    const icon = indicator._indicator;
    if (!icon?.id) // An old icon ends with its process' number, or this one is not ready yet.
        return role.replace(/:\d+$/, '');
    // All apps made with Electron or Chromium have the same.
    return /^chrome_status_icon/.test(icon.id)
        ? `tray:${icon._appInfo?.get_id?.() || icon.title || icon.id}` : `tray:${icon.id}`;
}

// What is in the boxes now: {left: [{key, role, indicator, container}], center, right}.
function current() {
    const found = {left: [], center: [], right: []};
    const parents = Object.entries(boxes());
    for (const [role, indicator] of Object.entries(Main.panel.statusArea)) {
        const container = indicator?.container;
        const box = parents.find(([, actor]) => actor === container?.get_parent())?.[0];
        if (box)
            found[box].push({role, indicator, container});
    }
    for (const box of BOXES) {
        const children = boxes()[box].get_children();
        found[box].sort((a, b) => children.indexOf(a.container) - children.indexOf(b.container));
    }
    const all = BOXES.flatMap(box => found[box]);
    numbered(all.map(({role, indicator}) => keyOf(role, indicator)))
        .forEach((key, at) => (all[at].key = key));
    return found;
}

// For Daylayer's settings: what can be seen in the bar now, [{key, name, box}].
export function barItems() {
    const now = current();
    return BOXES.flatMap(box => now[box]
        .filter(({indicator, container}) => indicator.visible && container.visible)
        .map(({key, role, indicator}) => ({
            key, box,
            name: indicator._indicator?.title || indicator.accessible_name ||
                Main.extensionManager.lookup(role)?.metadata.name || '',
        })));
}

// Puts `containers` into the box in this order, in front of what else is there.
function fill(box, containers) {
    containers.forEach((container, at) => {
        if (box.get_child_at_index(at) === container)
            return;
        container.get_parent()?.remove_child(container);
        box.insert_child_at_index(container, at);
    });
}

// Keeps the items in `order` until `undo` runs (see look.js).
export function arrange(undo, order) {
    const {panel, messageTray, sessionMode} = Main;
    const later = undo.timer();
    const homes = new Map(); // By role: {box, index}, where each was before.
    let busy = false;
    let times = [];

    const place = () => {
        const now = current();
        for (const box of BOXES) {
            const children = boxes()[box].get_children();
            for (const {role, container} of now[box]) {
                if (!homes.has(role))
                    homes.set(role, {box, index: children.indexOf(container)});
            }
        }
        const byKey = new Map(BOXES.flatMap(box => now[box]).map(one => [one.key, one.container]));
        const keys = box => now[box].map(({key}) => key);
        const wanted = arranged(Object.fromEntries(BOXES.map(box => [box, keys(box)])), order);
        if (BOXES.every(box => keys(box).join('\n') === wanted[box].join('\n')))
            return;
        times = times.filter(time => Date.now() - time < CALM_MS);
        if (times.length >= MOST) {
            console.warn('Daylayer: another extension moves the items of the top bar');
            return;
        }
        times.push(Date.now());
        busy = true;
        try {
            for (const box of BOXES)
                fill(boxes()[box], wanted[box].map(key => byKey.get(key)));
        } finally {
            busy = false;
        }
        // Notifications come from where the clock is, as GNOME has it.
        const clock = panel.statusArea.dateMenu?.container.get_parent();
        messageTray.bannerAlignment = clock === panel._leftBox ? Clutter.ActorAlign.START
            : clock === panel._rightBox ? Clutter.ActorAlign.END : Clutter.ActorAlign.CENTER;
    };
    const soon = () => later(SOON_MS, place);

    const alignment = messageTray.bannerAlignment;
    undo.add(() => {
        busy = true;
        for (const box of BOXES) {
            fill(boxes()[box], [...homes].filter(([role, home]) =>
                home.box === box && panel.statusArea[role]?.container.get_parent())
                .sort(([, a], [, b]) => a.index - b.index)
                .map(([role]) => panel.statusArea[role].container));
        }
        messageTray.bannerAlignment = alignment;
    });
    for (const box of Object.values(boxes())) {
        undo.on(box, 'child-added', (_box, container) => {
            if (busy)
                return;
            const indicator = container.child;
            if (indicator) {
                undo.on(indicator, 'notify::visible', soon);
                undo.on(indicator, 'notify::accessible-name', soon);
            }
            soon();
        });
    }
    // GNOME puts its own items back when the session changes.
    undo.on(sessionMode, 'updated', soon);
    place();
}
