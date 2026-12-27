// SPDX-License-Identifier: GPL-3.0-or-later
// Mouse tools (INP-130 to INP-134, ADR 0042): a light on the pointer, a ring that shows clicks,
// lines through it, and a jump to the next screen. It asks GNOME Shell where the pointer is, only
// while one of them is on. Nothing is stored or sent, and no button is pressed.
import Clutter from 'gi://Clutter';
import GLib from 'gi://GLib';
import St from 'gi://St';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';

import {Shake} from './mouselogic.js';

const LIGHT = 110; // Radius in pixels, times the scale.
const RING = 26;
const GAP = 14; // Between the pointer and its lines.
const LIGHT_MS = 1800; // After the last movement.
const FADE_MS = 200;
const EFFORT = {easy: 0.6, normal: 1, hard: 1.8};
const CLICK_MS = 30; // Apps get the clicks and the shell does not, so the buttons are looked at.
const BUTTONS = Clutter.ModifierType.BUTTON1_MASK | Clutter.ModifierType.BUTTON2_MASK |
    Clutter.ModifierType.BUTTON3_MASK;

export class Mouse {
    constructor() {
        this._config = {};
        this._shake = new Shake();
        this._scale = St.ThemeContext.get_for_stage(global.stage).scale_factor;
    }

    // {shake, ring, lines, color: "#rrggbb", size, ease}; `{}` for none of it.
    set(config) {
        this._config = config;
        this._scale = St.ThemeContext.get_for_stage(global.stage).scale_factor * (config.size || 1);
        this._remove('_ring');
        this._remove('_lines');
        if (config.ring)
            this._ring = this._add(this._circle(RING * this._scale, config.color, 0.4));
        if (config.lines) {
            this._lines = this._add(new Clutter.Actor());
            for (let i = 0; i < 4; i++) {
                this._lines.add_child(new St.Widget(
                    {style: `background-color: ${config.color};`, opacity: 200}));
            }
        }
        this._watch();
        this._move();
    }

    destroy() {
        this._endLight(true);
        this.set({});
    }

    // Whether there is such a thing to do.
    run(what) {
        if (what === 'find')
            this._light ? this._endLight() : this._find();
        else if (what === 'next-screen')
            return this._jump();
        else
            return false;
        return true;
    }

    _add(actor) {
        actor.reactive = false;
        Main.uiGroup.add_child(actor);
        return actor;
    }

    _remove(name) {
        this[name]?.destroy();
        this[name] = null;
    }

    _circle(radius, color, opacity) {
        const parts = [1, 3, 5].map(at => parseInt(color.slice(at, at + 2), 16));
        return new St.Widget({
            width: 2 * radius, height: 2 * radius,
            style: `border-radius: ${radius}px; ` +
                `background-color: rgba(${parts.join(', ')}, ${opacity});`,
        });
    }

    // Listens only while something needs the pointer.
    _watch() {
        const wanted = Boolean(this._ring || this._lines || this._light || this._config.shake);
        const tracker = global.backend.get_cursor_tracker();
        if (wanted && !this._tracking)
            this._tracking = tracker.connect('position-invalidated', () => this._move());
        else if (!wanted && this._tracking)
            tracker.disconnect(this._tracking);
        if (!wanted)
            this._tracking = 0;
        if (this._ring && !this._clicks) {
            this._held = 0;
            this._clicks = GLib.timeout_add(GLib.PRIORITY_DEFAULT, CLICK_MS, () => {
                this._lookAtButtons();
                return GLib.SOURCE_CONTINUE;
            });
        } else if (!this._ring && this._clicks) {
            GLib.source_remove(this._clicks);
            this._clicks = 0;
        }
    }

    _move() {
        const [x, y] = global.get_pointer();
        if (this._ring)
            this._ring.set_position(x - this._ring.width / 2, y - this._ring.height / 2);
        if (this._lines)
            this._placeLines(x, y);
        if (this._light) {
            this._placeLight(x, y);
            this._lightLater();
        } else if (this._config.shake && !(global.get_pointer()[2] & BUTTONS) &&
            this._shake.add(GLib.get_monotonic_time() / 1000, x, y, EFFORT[this._config.ease])) {
            this._find();
        }
    }

    _placeLines(x, y) {
        const [width, height] = [global.stage.width, global.stage.height];
        const [thick, gap] = [2 * this._scale, GAP * this._scale];
        const [left, right, top, bottom] = this._lines.get_children();
        const put = (line, ...box) => {
            line.set_position(box[0], box[1]);
            line.set_size(Math.max(0, box[2]), Math.max(0, box[3]));
        };
        put(left, 0, y - thick / 2, x - gap, thick);
        put(right, x + gap, y - thick / 2, width - x - gap, thick);
        put(top, x - thick / 2, 0, thick, y - gap);
        put(bottom, x - thick / 2, y + gap, thick, height - y - gap);
    }

    _lookAtButtons() {
        const [x, y, state] = global.get_pointer();
        const held = state & BUTTONS;
        if (held && !this._held) {
            const ripple = this._add(this._circle(RING * this._scale, this._config.color, 0.8));
            ripple.set_position(x - ripple.width / 2, y - ripple.height / 2);
            ripple.set_pivot_point(0.5, 0.5);
            ripple.ease({
                scale_x: 1.8, scale_y: 1.8, opacity: 0, duration: 350,
                mode: Clutter.AnimationMode.EASE_OUT_QUAD, onStopped: () => ripple.destroy(),
            });
        }
        this._held = held;
    }

    // Dims the screens but for a round place at the pointer.
    _find() {
        const dim = 'background-color: rgba(0, 0, 0, 0.6);';
        this._light = this._add(new Clutter.Actor({opacity: 0}));
        for (let i = 0; i < 4; i++)
            this._light.add_child(new St.Widget({style: dim}));
        const size = 2 * LIGHT * this._scale;
        const hole = new St.DrawingArea({width: size, height: size});
        hole.connect('repaint', () => {
            const context = hole.get_context();
            context.setSourceRGBA(0, 0, 0, 0.6);
            context.rectangle(0, 0, size, size);
            context.arcNegative(size / 2, size / 2, size / 2, 2 * Math.PI, 0);
            context.fill();
            context.$dispose();
        });
        this._light.add_child(hole);
        this._light.ease({opacity: 255, duration: FADE_MS});
        this._placeLight(...global.get_pointer());
        this._lightLater();
        this._watch();
    }

    _placeLight(x, y) {
        const [width, height] = [global.stage.width, global.stage.height];
        const [above, below, left, right, hole] = this._light.get_children();
        const half = Math.round(hole.width / 2);
        const [x1, y1, x2, y2] = [x - half, y - half, x + half, y + half].map(Math.round);
        const put = (part, ...box) => {
            part.set_position(box[0], box[1]);
            part.set_size(Math.max(0, box[2]), Math.max(0, box[3]));
        };
        put(above, 0, 0, width, y1);
        put(below, 0, y2, width, height - y2);
        put(left, 0, y1, x1, 2 * half);
        put(right, x2, y1, width - x2, 2 * half);
        hole.set_position(x1, y1);
    }

    _lightLater() {
        if (this._lightEnd)
            GLib.source_remove(this._lightEnd);
        this._lightEnd = GLib.timeout_add(GLib.PRIORITY_DEFAULT, LIGHT_MS, () => {
            this._lightEnd = 0;
            this._endLight();
            return GLib.SOURCE_REMOVE;
        });
    }

    _endLight(atOnce = false) {
        if (this._lightEnd)
            GLib.source_remove(this._lightEnd);
        this._lightEnd = 0;
        const light = this._light;
        this._light = null;
        this._watch();
        if (atOnce)
            light?.destroy();
        else
            light?.ease({opacity: 0, duration: FADE_MS, onStopped: () => light.destroy()});
    }

    // To the middle of the next screen, and shows it there.
    _jump() {
        const screens = Main.layoutManager.monitors;
        const [x, y] = global.get_pointer();
        const now = screens.findIndex(screen => x >= screen.x && x < screen.x + screen.width &&
            y >= screen.y && y < screen.y + screen.height);
        const next = screens[(now + 1) % screens.length];
        if (screens.length < 2)
            return false;
        Clutter.get_default_backend().get_default_seat().warp_pointer(
            Math.round(next.x + next.width / 2), Math.round(next.y + next.height / 2));
        if (!this._light)
            this._find();
        return true;
    }
}
