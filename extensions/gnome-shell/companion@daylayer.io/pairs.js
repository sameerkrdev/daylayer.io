// SPDX-License-Identifier: GPL-3.0-or-later
// Shortcuts of two steps (ADR 0014). GNOME takes the first one as it takes any shortcut. Then, for
// a moment and in sight, a sheet with the possible second steps has the keyboard. A key pressed
// meanwhile is compared and forgotten; only the id of the command goes to Daylayer.
import Clutter from 'gi://Clutter';
import GLib from 'gi://GLib';
import Shell from 'gi://Shell';
import St from 'gi://St';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';

import {PairWait, readStep} from './pairlogic.js';

const IN_COLUMN = 10;
const MOST = 40; // More would not fit; the keys work all the same.
const LEAST_WAIT = 500;
const MOST_WAIT = 5000;
const FADE_MS = 120;
const {CONTROL_MASK, MOD1_MASK, SHIFT_MASK, SUPER_MASK, MOD4_MASK, HYPER_MASK} =
    Clutter.ModifierType;

const px = size => size * St.ThemeContext.get_for_stage(global.stage).scale_factor;

function heldIn(state) {
    const held = new Set();
    if (state & CONTROL_MASK)
        held.add('control');
    if (state & MOD1_MASK)
        held.add('alt');
    if (state & SHIFT_MASK)
        held.add('shift');
    // Caps Lock as Hyper sets the bit of Super too.
    if (state & HYPER_MASK)
        held.add('hyper');
    else if (state & (SUPER_MASK | MOD4_MASK))
        held.add('super');
    return held;
}

function isModifier(symbol) {
    return (symbol >= Clutter.KEY_Shift_L && symbol <= Clutter.KEY_Hyper_R) ||
        symbol === Clutter.KEY_ISO_Level3_Shift || symbol === Clutter.KEY_Num_Lock;
}

// Capitals, the keys of the number pad and Tab with Shift count as the plain ones.
function plainKey(symbol) {
    if (symbol >= Clutter.KEY_A && symbol <= Clutter.KEY_Z)
        return symbol + 32;
    if (symbol >= Clutter.KEY_KP_0 && symbol <= Clutter.KEY_KP_9)
        return symbol - Clutter.KEY_KP_0 + Clutter.KEY_0;
    return symbol === Clutter.KEY_ISO_Left_Tab ? Clutter.KEY_Tab : symbol;
}

// A name as in an accelerator: "t", "Left", "XF86AudioPlay".
function symbolOf(name) {
    return Clutter[`KEY_${name.replace(/^XF86/, '')}`] ??
        ([...name].length === 1 ? Clutter.unicode_to_keysym(name.codePointAt(0)) : 0);
}

export class Pairs {
    // `chosen(id)` runs the command; `colors()` are the theme's.
    constructor({chosen, colors}) {
        this._chosen = chosen;
        this._colors = colors;
        this._open = null; // {layer, grab, wait}
    }

    // After the first step, "<Super>w", with its `choices` out of byFirst(), for `wait` ms.
    start(first, choices, wait) {
        this.stop();
        const {NORMAL, OVERVIEW, POPUP} = Shell.ActionMode;
        // Never over the lock screen, a menu, a dialog or a window that is being dragged.
        if (Main.sessionMode.isLocked || !(Main.actionMode & (NORMAL | OVERVIEW)) ||
            global.display.is_grabbed())
            return;
        const layer = new St.Widget({
            reactive: true, can_focus: true, width: global.stage.width, height: global.stage.height,
        });
        Main.uiGroup.add_child(layer);
        const grab = Main.pushModal(layer, {actionMode: POPUP});
        if (grab.is_revoked()) {
            Main.popModal(grab);
            layer.destroy();
            return;
        }
        this._open = {layer, grab, wait: null};
        // From here the keyboard is taken, so whatever goes wrong must give it back.
        try {
            this._listen(layer);
            const sheet = this._sheet(choices);
            layer.add_child(sheet);
            this._place(sheet);
            layer.grab_key_focus();
            this._open.wait = new PairWait({
                choices, firstHeld: readStep(first).held,
                wait: Math.max(LEAST_WAIT, Math.min(MOST_WAIT, Number(wait) || 0)),
                after: (milliseconds, run) => {
                    const timer = GLib.timeout_add(GLib.PRIORITY_DEFAULT, milliseconds, () => {
                        run();
                        return GLib.SOURCE_REMOVE;
                    });
                    return () => GLib.source_remove(timer);
                },
                done: id => this._close(id),
            });
        } catch (error) {
            console.warn(`Daylayer companion: two-step shortcuts: ${error.message}`);
            this._close(null);
        }
    }

    // Ends the waiting, if any.
    stop() {
        if (this._open?.wait)
            this._open.wait.end(null);
        else
            this._close(null);
    }

    _close(id) {
        const open = this._open;
        this._open = null;
        if (!open)
            return;
        Main.popModal(open.grab);
        open.layer.destroy();
        if (id)
            this._chosen(id);
    }

    _listen(layer) {
        layer.connect('key-press-event', (_actor, event) => {
            const symbol = event.get_key_symbol();
            // The first step's key may still be down.
            if (isModifier(symbol) || event.get_flags() & Clutter.EventFlags.FLAG_REPEATED)
                return Clutter.EVENT_STOP;
            if (symbol === Clutter.KEY_Escape)
                this.stop();
            else
                this._open?.wait?.key(heldIn(event.get_state()),
                    name => plainKey(symbolOf(name)) === plainKey(symbol));
            return Clutter.EVENT_STOP;
        });
        for (const signal of ['button-press-event', 'touch-event']) {
            layer.connect(signal, () => {
                this.stop();
                return Clutter.EVENT_STOP;
            });
        }
    }

    _sheet(choices) {
        const {surface, border, text, muted} = this._colors();
        const sheet = new St.BoxLayout({
            style: `background-color: ${surface}; border: 1px solid ${border};` +
                'border-radius: 18px; padding: 16px; spacing: 28px;',
        });
        const shown = choices.slice(0, MOST);
        for (let from = 0; from < shown.length; from += IN_COLUMN) {
            const column = new St.BoxLayout({
                orientation: Clutter.Orientation.VERTICAL, style: 'spacing: 6px;',
            });
            for (const {shown: keys, title} of shown.slice(from, from + IN_COLUMN)) {
                const row = new St.BoxLayout({style: 'spacing: 12px;'});
                row.add_child(new St.Label({
                    text: keys, style: `color: ${text}; font-size: 10pt; font-weight: bold;` +
                        'min-width: 80px;',
                }));
                row.add_child(new St.Label({
                    text: title, style: `color: ${muted}; font-size: 10pt;`,
                }));
                column.add_child(row);
            }
            sheet.add_child(column);
        }
        if (St.Settings.get().enable_animations) {
            sheet.opacity = 0;
            sheet.ease({opacity: 255, duration: FADE_MS});
        }
        return sheet;
    }

    // At the bottom in the middle. Its size is right only once it has the style of its parents.
    _place(sheet) {
        const area = Main.layoutManager.getWorkAreaForMonitor(
            Main.layoutManager.currentMonitor.index);
        const [, , width, height] = sheet.get_preferred_size();
        sheet.set_position(Math.round(area.x + (area.width - width) / 2),
            Math.round(area.y + area.height - height - px(32)));
    }
}
