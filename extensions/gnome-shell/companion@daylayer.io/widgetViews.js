// SPDX-License-Identifier: GPL-3.0-or-later
// What is in the desktop widgets (NOT-120 to NOT-141): the sticky note, clock, month, calculator
// and timer, which work by themselves, and one card for all the others, which shows what Daylayer
// sends. widgets.js puts them on the desktop.
import Atk from 'gi://Atk';
import Clutter from 'gi://Clutter';
import GLib from 'gi://GLib';
import Pango from 'gi://Pango';
import Shell from 'gi://Shell';
import St from 'gi://St';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';

import {NoteSync, attributes, continued, linesOf, listed, marked, ticked} from './stickyText.js';
import {clockText, daysUntil, hands, monthDays, shownTime} from './times.js';

const SAVE_AFTER = 400; // Milliseconds after the last key.
const ASK_AGAIN = 5; // Seconds without an answer.
const MOST_UNDO = 100;

// Colours of our own; notes are the same in the light and the dark look, as paper is.
export const PAPER = {
    lemon: '#fbeeb0', peach: '#fbd8c0', rose: '#f9d3dc',
    lilac: '#e2d8f7', sky: '#cfe4f8', mint: '#d0eed9',
};
const INK = '#2b2a27';
const FAINT_INK = '#6b675d';

export const px = size => size * St.ThemeContext.get_for_stage(global.stage).scale_factor;

export function rgba(color, opacity) {
    const part = at => parseInt(color.slice(at, at + 2), 16);
    return `rgba(${part(1)}, ${part(3)}, ${part(5)}, ${opacity})`;
}

// Sizes in style sheets are scaled by the shell itself.
export function text(words, {size = 13, color, bold = false, align = '', wrap = false} = {}) {
    const label = new St.Label({
        text: words ?? '',
        style: `font-size: ${size}px; color: ${color};${bold ? ' font-weight: bold;' : ''}` +
            `${align ? ` text-align: ${align};` : ''}`,
    });
    if (wrap) {
        label.clutter_text.line_wrap = true;
        label.clutter_text.line_wrap_mode = Pango.WrapMode.WORD_CHAR;
        label.clutter_text.ellipsize = Pango.EllipsizeMode.NONE;
    }
    return label;
}

export function box(vertical, spacing = 0, more = {}) {
    return new St.BoxLayout({
        orientation: vertical ? Clutter.Orientation.VERTICAL : Clutter.Orientation.HORIZONTAL,
        style: `spacing: ${spacing}px;`, ...more,
    });
}

// A button with a word or an icon, for the mouse, the keyboard and the screen reader.
export function button({label, icon, name, colors, size = 15, filled = false, checked, onClick}) {
    const front = filled ? colors.onAccent : colors.text;
    const back = filled ? colors.accent : rgba(colors.text, 0.08);
    const look = lit => `border-radius: 8px; padding: 4px 8px; color: ${front};` +
        `font-size: ${size}px; background-color: ${lit && !filled ? rgba(colors.text, 0.18) : back};` +
        `border: 2px solid ${lit === 'focus' ? colors.accent : 'transparent'};`;
    const it = new St.Button({
        can_focus: true, reactive: true, track_hover: true, accessible_name: name ?? label,
        style: look(checked), toggle_mode: false,
        child: icon
            ? new St.Icon({icon_name: icon, icon_size: size + 1, style: `color: ${front};`})
            : new St.Label({text: label, x_align: Clutter.ActorAlign.CENTER}),
    });
    const update = () => {
        let lit = Boolean(checked) || it.hover;
        if (it.has_key_focus())
            lit = 'focus';
        it.style = look(lit);
    };
    it.connect('notify::hover', update);
    it.connect('key-focus-in', update);
    it.connect('key-focus-out', update);
    it.connect('clicked', () => onClick());
    return it;
}

// Draws with cairo; `draw` gets the context and the size.
function drawing(draw, more = {}) {
    const area = new St.DrawingArea({x_expand: true, y_expand: true, ...more});
    area.connect('repaint', () => {
        const cr = area.get_context();
        try {
            const [width, height] = area.get_surface_size();
            draw(cr, width, height);
        } finally {
            cr.$dispose();
        }
    });
    return area;
}

function setColor(cr, color, opacity = 1) {
    const part = at => parseInt(color.slice(at, at + 2), 16) / 255;
    cr.setSourceRGBA(part(1), part(3), part(5), opacity);
}

const zoneOf = name => GLib.TimeZone.new_identifier(name) ?? GLib.TimeZone.new_local();
const nowIn = zone => GLib.DateTime.new_now(zone ? zoneOf(zone) : GLib.TimeZone.new_local());
// "14:05" or "2:05 PM", as the desktop shows it. `settings` are GNOME's.
const timeFormat = (twelve, seconds) => {
    if (twelve)
        return seconds ? '%-I:%M:%S %p' : '%-I:%M %p';
    return seconds ? '%H:%M:%S' : '%H:%M';
};

// A view has `actor`; update(content) gets what Daylayer sent and tick() is called when the second
// or minute changes, as `beat` says ('second', 'minute' or null).
class ClockView {
    constructor(host) {
        this._host = host;
        const {colors, spec} = host;
        this._analogue = spec.settings.style === 'analogue';
        this.beat = spec.settings.seconds === true ? 'second' : 'minute';
        this.actor = box(true, 2, {x_expand: true, y_expand: true});
        if (this._analogue) {
            this._face = drawing((cr, width, height) => this._draw(cr, width, height));
            this.actor.add_child(this._face);
        } else {
            const big = spec.size === 'small' ? 34 : 64;
            this._time = text('', {size: big, color: colors.text, bold: true, align: 'center'});
            this._time.set({y_expand: true, y_align: Clutter.ActorAlign.END});
            this._day = text('', {size: 14, color: colors.muted, align: 'center'});
            this._day.set({y_expand: true, y_align: Clutter.ActorAlign.START});
            this.actor.add_child(this._time);
            this.actor.add_child(this._day);
        }
        this.tick();
    }

    update() {}

    tick() {
        const now = nowIn('');
        this._host.name(now.format('%A, %-e %B, %H:%M'));
        if (this._analogue) {
            this._face.queue_repaint();
            return;
        }
        // The small one has no room for seconds and "PM" at that size.
        const long = this._host.twelve && this.beat === 'second' && this._host.spec.size === 'small';
        this._time.text = now.format(long ? '%-I:%M:%S' : timeFormat(this._host.twelve, this.beat === 'second'));
        this._day.text = now.format(this._host.spec.size === 'small' ? '%a, %-e %b' : '%A, %-e %B');
    }

    _draw(cr, width, height) {
        const {colors} = this._host;
        const now = nowIn('');
        const radius = Math.min(width, height) / 2 - 2;
        const at = hands(now.get_hour(), now.get_minute(), now.get_second());
        const line = (degrees, from, to, thick, color, opacity = 1) => {
            const angle = (degrees - 90) * Math.PI / 180;
            setColor(cr, color, opacity);
            cr.setLineWidth(radius * thick);
            cr.moveTo(Math.cos(angle) * radius * from, Math.sin(angle) * radius * from);
            cr.lineTo(Math.cos(angle) * radius * to, Math.sin(angle) * radius * to);
            cr.stroke();
        };
        cr.translate(width / 2, height / 2);
        cr.setLineCap(1); // Round.
        for (let hour = 0; hour < 12; hour++)
            line(hour * 30, 0.88, hour % 3 === 0 ? 0.78 : 0.84, 0.03, colors.text, hour % 3 === 0 ? 1 : 0.5);
        line(at.hour, 0, 0.5, 0.075, colors.text);
        line(at.minute, 0, 0.74, 0.055, colors.text);
        if (this.beat === 'second')
            line(at.second, -0.12, 0.8, 0.02, colors.accent);
        setColor(cr, colors.accent);
        cr.arc(0, 0, radius * 0.06, 0, 2 * Math.PI);
        cr.fill();
    }
}

// Cities, one per line. Daylayer finds their time zones.
class WorldView {
    constructor(host) {
        this._host = host;
        this.beat = 'minute';
        this.actor = box(true, 6, {x_expand: true, y_expand: true});
        this._rows = [];
    }

    update({zones = [], message = ''}) {
        const {colors} = this._host;
        this.actor.destroy_all_children();
        this._rows = zones.slice(0, 8).map(({name, zone}) => {
            const row = box(false, 8, {x_expand: true});
            const city = text(name, {size: 14, color: colors.text});
            city.set({x_expand: true, y_align: Clutter.ActorAlign.CENTER});
            const day = text('', {size: 12, color: colors.muted});
            day.y_align = Clutter.ActorAlign.CENTER;
            const time = text('', {size: 20, color: colors.text, bold: true});
            row.add_child(city);
            row.add_child(day);
            row.add_child(time);
            this.actor.add_child(row);
            return {name, zone, day, time};
        });
        if (this._rows.length === 0 && message)
            this.actor.add_child(text(message, {color: colors.muted, wrap: true}));
        this.tick();
    }

    tick() {
        const today = nowIn('').format('%F');
        const said = this._rows.map(({name, zone, day, time}) => {
            const now = nowIn(zone);
            const date = now.format('%F');
            let other = '';
            if (date !== today)
                other = date > today ? 'Tomorrow' : 'Yesterday';
            day.text = other;
            time.text = now.format(timeFormat(this._host.twelve, false));
            return `${name} ${time.text}`;
        });
        this._host.name(`World clock. ${said.join(', ')}`);
    }
}

class MonthView {
    constructor(host) {
        this._host = host;
        this.beat = 'minute';
        this._move = 0; // Months from this one.
        this._today = '';
        this.actor = box(true, 4, {x_expand: true, y_expand: true});
        this._days = box(true, 0, {x_expand: true});
        this._events = box(true, 4, {x_expand: true, y_expand: true});
        const {spec} = host;
        if (spec.size === 'medium') {
            const side = box(false, 14, {x_expand: true, y_expand: true});
            side.add_child(this._days);
            side.add_child(this._events);
            this.actor.add_child(side);
        } else {
            this.actor.add_child(this._days);
            if (spec.size === 'large')
                this.actor.add_child(this._events);
        }
        this.tick();
    }

    update({rows = [], message = ''}) {
        const {colors, spec} = this._host;
        this._events.destroy_all_children();
        if (spec.size === 'small')
            return;
        for (const {text: title, detail} of rows.slice(0, spec.size === 'large' ? 3 : 4)) {
            const row = box(true, 0, {x_expand: true});
            row.style = `border-left: 3px solid ${colors.accent}; padding-left: 7px;`;
            row.add_child(text(title, {size: 13, color: colors.text}));
            row.add_child(text(detail, {size: 11, color: colors.muted}));
            this._events.add_child(row);
        }
        if (rows.length === 0 && message)
            this._events.add_child(text(message, {size: 12, color: colors.muted, wrap: true}));
    }

    tick() {
        const today = nowIn('').format('%F');
        if (today !== this._today) {
            this._today = today;
            this._show();
        }
    }

    _go(by) {
        this._move = by === 0 ? 0 : this._move + by;
        this._show();
    }

    _show() {
        const {colors, spec} = this._host;
        const now = new Date();
        const first = Shell.util_get_week_start();
        const month = new Date(now.getFullYear(), now.getMonth() + this._move, 1);
        const size = spec.size === 'large' ? 13 : 10;
        const [width, height] = spec.size === 'large' ? [40, 22] : [19, 15];
        this._days.destroy_all_children();
        const title = GLib.DateTime.new_local(month.getFullYear(), month.getMonth() + 1, 1, 0, 0, 0)
            .format('%B %Y');
        this._host.name(`Calendar, ${title}. Today is ${nowIn('').format('%A, %-e %B')}`);
        const head = box(false, 2, {x_expand: true});
        const name = text(title, {size: size + 2, color: colors.accent, bold: true});
        name.set({x_expand: true, y_align: Clutter.ActorAlign.CENTER});
        head.add_child(name);
        if (spec.size !== 'small') {
            const step = (label, words, by) => head.add_child(
                button({label, name: words, colors, size: 11, onClick: () => this._go(by)}));
            step('‹', 'The month before', -1);
            step('•', 'This month', 0);
            step('›', 'The next month', 1);
        }
        this._days.add_child(head);
        const line = cells => {
            const row = box(false, 0, {x_expand: true});
            for (const [words, style] of cells) {
                row.add_child(new St.Label({
                    text: words, x_expand: true,
                    style: `width: ${width}px; height: ${height}px; text-align: center;` +
                        `font-size: ${size}px; ${style}`,
                }));
            }
            this._days.add_child(row);
        };
        // 4 January 1970 was a Sunday.
        line(Array.from({length: 7}, (_unused, index) => [
            GLib.DateTime.new_utc(1970, 1, 4 + (first + index) % 7, 0, 0, 0).format('%a').slice(0, 2),
            `color: ${colors.muted};`,
        ]));
        const days = monthDays(month.getFullYear(), month.getMonth(), first);
        for (let week = 0; week < 6; week++) {
            line(days.slice(week * 7, week * 7 + 7).map(({day, month: of, year, other}) => {
                const isToday = day === now.getDate() && of === now.getMonth() &&
                    year === now.getFullYear();
                if (isToday) {
                    return [`${day}`, `color: ${colors.onAccent}; font-weight: bold;` +
                        `background-color: ${colors.accent}; border-radius: ${height}px;`];
                }
                return [`${day}`, `color: ${other ? rgba(colors.muted, 0.5) : colors.text};`];
            }));
        }
    }
}

const KEYS = ['C', '(', ')', '÷', '7', '8', '9', '×', '4', '5', '6', '−', '1', '2', '3', '+',
    '0', '.', '⌫', '='];
const KEY_NAMES = {
    C: 'Clear', '÷': 'Divide', '×': 'Multiply', '−': 'Minus', '⌫': 'Delete the last one',
    '=': 'Equals', '+': 'Plus', '.': 'Point',
};
const PLAIN = {'÷': '/', '×': '*', '−': '-'};

// Daylayer's own calculator works it out, so that both give the same answers.
class CalculatorView {
    constructor(host) {
        this._host = host;
        this.beat = null;
        this._typed = '';
        this._done = false;
        const {colors} = host;
        this.actor = box(true, 6, {x_expand: true, y_expand: true, reactive: true, can_focus: true});
        this._line = text('0', {size: 26, color: colors.text, align: 'right'});
        this._line.accessible_role = Atk.Role.STATUSBAR;
        this.actor.add_child(this._line);
        const grid = new St.Widget({
            layout_manager: new Clutter.GridLayout({
                column_homogeneous: true, row_homogeneous: true,
                column_spacing: px(6), row_spacing: px(6),
            }),
            x_expand: true, y_expand: true,
        });
        for (const [index, key] of KEYS.entries()) {
            const it = button({
                label: key, name: KEY_NAMES[key], colors, size: 17, filled: key === '=',
                onClick: () => this.press(key),
            });
            it.set({x_expand: true, y_expand: true});
            grid.layout_manager.attach(it, index % 4, Math.floor(index / 4), 1, 1);
        }
        this.actor.add_child(grid);
        this.actor.connect('button-press-event', () => {
            this.actor.grab_key_focus();
            return Clutter.EVENT_PROPAGATE;
        });
        this.actor.connect('key-press-event', (_actor, event) => this._key(event));
    }

    _key(event) {
        const symbol = event.get_key_symbol();
        if ((event.get_state() & (Clutter.ModifierType.CONTROL_MASK | Clutter.ModifierType.MOD1_MASK |
            Clutter.ModifierType.SUPER_MASK)) !== 0)
            return Clutter.EVENT_PROPAGATE;
        if (symbol === Clutter.KEY_BackSpace)
            return this.press('⌫');
        if (symbol === Clutter.KEY_Delete)
            return this.press('C');
        // Enter on a key that has the focus presses that key.
        if ((symbol === Clutter.KEY_Return || symbol === Clutter.KEY_KP_Enter) &&
            this.actor.has_key_focus())
            return this.press('=');
        const letter = String.fromCodePoint(event.get_key_unicode() || 0);
        if (letter === '=')
            return this.press('=');
        return /^[0-9.,+\-*/()%^]$/.test(letter) ? this.press(letter) : Clutter.EVENT_PROPAGATE;
    }

    press(key) {
        if (key === '=') {
            if (this._typed)
                this._host.act('calculate', this._typed);
            return Clutter.EVENT_STOP;
        }
        const letter = PLAIN[key] ?? key;
        if (key === 'C') {
            this._typed = '';
        } else if (key === '⌫') {
            this._typed = this._done ? '' : this._typed.slice(0, -1);
        } else {
            // A number after a result starts again; a sign goes on with it.
            const start = this._done && /[0-9.,(]/.test(letter);
            this._typed = ((start ? '' : this._typed) + letter).slice(0, 200);
        }
        this._done = false;
        this._show(this._typed || '0');
        return Clutter.EVENT_STOP;
    }

    _show(words) {
        this._line.text = words.replaceAll('*', '×').replaceAll('/', '÷');
        this._line.accessible_name = this._line.text;
    }

    update({expression, result, plain}) {
        if (expression === undefined || expression !== this._typed)
            return; // Typed on meanwhile.
        this._show(result || 'Not a calculation');
        if (plain) {
            this._typed = plain;
            this._done = true;
        }
    }

    tick() {}
}

// A timer or stopwatch. Its time is Daylayer's, so that it goes on while the screen is locked.
class TimerView {
    constructor(host) {
        this._host = host;
        this._state = {mode: host.spec.settings.mode ?? 'timer', length: 300000};
        const {colors, spec} = host;
        this.actor = box(true, 6, {x_expand: true, y_expand: true});
        this._time = text('', {
            size: spec.size === 'small' ? 32 : 48, color: colors.text, bold: true, align: 'center',
        });
        this._time.set({y_expand: true, y_align: Clutter.ActorAlign.CENTER});
        this._buttons = box(false, 6, {x_align: Clutter.ActorAlign.CENTER});
        this.actor.add_child(this._time);
        this.actor.add_child(this._buttons);
        this.update(this._state);
    }

    get beat() {
        return this._state.started > 0 ? 'second' : null;
    }

    update(state) {
        if (state.mode)
            this._state = state;
        const {colors} = this._host;
        const {mode, started = 0, passed = 0} = this._state;
        const shape = `${mode} ${started > 0} ${passed > 0}`;
        if (shape !== this._shape) {
            this._shape = shape;
            const had = this._buttons.get_children().findIndex(child => child.has_key_focus());
            this._buttons.destroy_all_children();
            const add = (label, name, action, filled = false) => this._buttons.add_child(
                button({label, name, colors, size: 13, filled, onClick: () => this._host.act(action)}));
            const fresh = started === 0 && passed === 0;
            if (mode !== 'stopwatch' && fresh)
                add('−', 'One minute less', 'less');
            if (started > 0)
                add('Pause', 'Pause', 'pause', true);
            else
                add(fresh ? 'Start' : 'Go on', fresh ? 'Start' : 'Go on', 'start', true);
            if (mode !== 'stopwatch' && fresh)
                add('+', 'One minute more', 'more');
            if (!fresh)
                add('Reset', 'Reset', 'reset');
            this._buttons.get_child_at_index(Math.min(had, this._buttons.get_n_children() - 1))
                ?.grab_key_focus();
        }
        this.tick();
        this._host.beats();
    }

    tick() {
        const up = this._state.mode !== 'stopwatch';
        this._time.text = clockText(shownTime(this._state, Date.now()), up);
        this._host.name(`${up ? 'Timer' : 'Stopwatch'}, ${this._time.text}`);
    }
}

class CountdownView {
    constructor(host) {
        this._host = host;
        this.beat = 'minute';
        const {colors, spec} = host;
        this.actor = box(true, 0, {x_expand: true, y_expand: true});
        this._title = text(spec.settings.title || 'Countdown', {size: 13, color: colors.accent, bold: true});
        this._days = text('', {size: 44, color: colors.text, bold: true});
        this._days.set({y_expand: true, y_align: Clutter.ActorAlign.END});
        this._words = text('', {size: 13, color: colors.muted, wrap: true});
        for (const label of [this._title, this._days, this._words])
            this.actor.add_child(label);
        if (daysUntil(spec.settings.date, new Date()) === null) {
            const choose = button({
                label: 'Choose', name: 'Choose in the settings of this widget', colors, size: 14,
                filled: true, onClick: () => host.act('settings'),
            });
            choose.x_align = Clutter.ActorAlign.CENTER;
            this.actor.add_child(choose);
        }
        this.tick();
    }

    update() {}

    tick() {
        const {date, title} = this._host.spec.settings;
        const days = daysUntil(date, new Date());
        this._days.text = days === null ? '' : `${Math.abs(days)}`;
        let words = 'Choose a date.';
        if (days === 0)
            words = 'It is today';
        else if (days !== null)
            words = `${Math.abs(days) === 1 ? 'day' : 'days'}${days < 0 ? ' ago' : ''}`;
        this._words.text = words;
        this._host.name(`${title || 'Countdown'}: ${this._days.text} ${words}`);
    }
}

// Everything that is a title, big words, rings, graphs, rows and buttons. While only the words
// change they are changed in place, so that the focus stays and little is drawn again.
class CardView {
    constructor(host) {
        this._host = host;
        this.beat = null;
        this._shape = '';
        this._updates = [];
        this.actor = box(true, 6, {x_expand: true, y_expand: true});
    }

    tick() {}

    update(content) {
        const rows = content.rows ?? [];
        const shape = JSON.stringify([
            rows.map(({icon, app, checked, action, part, level, detail}) =>
                [icon, app, checked === undefined, action, (part ?? level) === undefined, Boolean(detail)]),
            (content.buttons ?? []).map(({icon, label, action}) => [icon, label, action]),
            (content.rings ?? []).length, (content.graphs ?? []).length, content.picture ?? '',
            ['title', 'big', 'small', 'message'].map(key => Boolean(content[key])),
        ]);
        if (shape !== this._shape) {
            this._shape = shape;
            this._updates = [];
            this._build(content);
        }
        for (const update of this._updates)
            update(content);
        this._host.name([content.name, content.title, content.big, content.small, content.message,
            ...(content.rings ?? []).map(({label, text: words}) => `${label} ${words}`),
            ...(content.graphs ?? []).map(({label, text: words}) => `${label} ${words}`)]
            .filter(Boolean).join('. '));
    }

    _words(key, more) {
        const label = text('', more);
        this._updates.push(content => {
            label.text = content[key] ?? '';
        });
        this.actor.add_child(label);
        return label;
    }

    _build(content) {
        const {colors, spec} = this._host;
        this.actor.destroy_all_children();
        if (content.picture) {
            // Daylayer made this file, at this size; its name changes with the picture.
            const uri = GLib.filename_to_uri(content.picture, null).replace(/["\\]/g, encodeURIComponent);
            this.actor.add_child(new St.Widget({
                x_expand: true, y_expand: true,
                style: `background-image: url("${uri}"); background-size: cover; border-radius: 14px;`,
            }));
            return;
        }
        if (content.title)
            this._words('title', {size: 13, color: colors.accent, bold: true});
        if (content.big)
            this._words('big', {size: spec.size === 'small' ? 26 : 34, color: colors.text, bold: true});
        if (content.small)
            this._words('small', {size: 13, color: colors.muted, wrap: true});
        if (content.message)
            this._words('message', {size: 14, color: colors.text, wrap: true}).y_expand = true;
        this._rings(content.rings ?? []);
        for (const index of (content.graphs ?? []).keys())
            this._graph(index);
        this._rows(content.rows ?? []);
        this._buttons(content.buttons ?? []);
    }

    _rings(rings) {
        if (rings.length === 0)
            return;
        const {colors, spec} = this._host;
        const columns = spec.size === 'medium' ? 4 : 2;
        const grid = new St.Widget({
            layout_manager: new Clutter.GridLayout({
                column_homogeneous: true, row_homogeneous: true,
                column_spacing: px(8), row_spacing: px(6),
            }),
            x_expand: true, y_expand: true,
        });
        for (const index of rings.keys()) {
            let part = 0;
            const cell = box(true, 0, {x_expand: true, y_expand: true});
            const ring = drawing((cr, width, height) => {
                const radius = Math.min(width, height) / 2 - px(4);
                if (radius <= 0)
                    return;
                cr.translate(width / 2, height / 2);
                cr.setLineWidth(px(5));
                cr.setLineCap(1);
                setColor(cr, colors.text, 0.12);
                cr.arc(0, 0, radius, 0, 2 * Math.PI);
                cr.stroke();
                setColor(cr, part > 0.9 ? colors.error : colors.accent);
                cr.arc(0, 0, radius, -Math.PI / 2, -Math.PI / 2 + 2 * Math.PI * Math.min(1, part));
                cr.stroke();
            });
            const size = spec.size === 'large' ? 20 : 12;
            const value = text('', {size, color: colors.text, bold: true});
            value.set({x_align: Clutter.ActorAlign.CENTER, y_align: Clutter.ActorAlign.CENTER,
                x_expand: true, y_expand: true});
            const over = new St.Widget({
                layout_manager: new Clutter.BinLayout(), x_expand: true, y_expand: true,
            });
            over.add_child(ring);
            over.add_child(value);
            const label = text('', {size: spec.size === 'large' ? 13 : 10, color: colors.muted, align: 'center'});
            cell.add_child(over);
            cell.add_child(label);
            grid.layout_manager.attach(cell, index % columns, Math.floor(index / columns), 1, 1);
            this._updates.push(({rings: now}) => {
                part = now[index].part;
                value.text = now[index].text;
                label.text = now[index].label;
                ring.queue_repaint();
            });
        }
        this.actor.add_child(grid);
    }

    _graph(index) {
        const {colors} = this._host;
        let points = [];
        const head = box(false, 6, {x_expand: true});
        const label = text('', {size: 12, color: colors.muted});
        label.x_expand = true;
        const value = text('', {size: 12, color: colors.text, bold: true});
        head.add_child(label);
        head.add_child(value);
        const area = drawing((cr, width, height) => {
            if (points.length < 2)
                return;
            const x = at => width - (points.length - 1 - at) * width / 59;
            const y = part => height - 1 - Math.min(1, part) * (height - 2);
            cr.moveTo(x(0), height);
            points.forEach((part, at) => cr.lineTo(x(at), y(part)));
            cr.lineTo(width, height);
            cr.closePath();
            setColor(cr, colors.accent, 0.25);
            cr.fill();
            points.forEach((part, at) =>
                at === 0 ? cr.moveTo(x(at), y(part)) : cr.lineTo(x(at), y(part)));
            setColor(cr, colors.accent);
            cr.setLineWidth(px(1.5));
            cr.stroke();
        });
        this.actor.add_child(head);
        this.actor.add_child(area);
        this._updates.push(({graphs}) => {
            points = graphs[index].points.slice(-60);
            label.text = graphs[index].label;
            value.text = graphs[index].text;
            area.queue_repaint();
        });
    }

    _rows(rows) {
        if (rows.length === 0)
            return;
        const {colors} = this._host;
        const list = box(true, 2, {x_expand: true});
        for (const [index, first] of rows.entries()) {
            const line = box(false, 8, {x_expand: true});
            const icon = this._icon(first);
            if (icon)
                line.add_child(icon);
            const words = text('', {size: 13, color: colors.text});
            words.set({x_expand: true, y_align: Clutter.ActorAlign.CENTER});
            line.add_child(words);
            const detail = text('', {size: 12, color: colors.muted});
            detail.y_align = Clutter.ActorAlign.CENTER;
            line.add_child(detail);
            const whole = box(true, 2, {x_expand: true});
            whole.add_child(line);
            let part = 0;
            // `part` is how full a disk is, `level` how much a battery has left.
            const isLevel = first.level !== undefined;
            const bar = first.part === undefined && !isLevel ? null : drawing((cr, width, height) => {
                setColor(cr, colors.text, 0.12);
                cr.rectangle(0, 0, width, height);
                cr.fill();
                setColor(cr, (isLevel ? part < 0.15 : part > 0.9) ? colors.error : colors.accent);
                cr.rectangle(0, 0, width * Math.min(1, part), height);
                cr.fill();
            }, {y_expand: false, height: px(4)});
            if (bar)
                whole.add_child(bar);
            let row = whole;
            if (first.action) {
                row = new St.Button({
                    can_focus: true, track_hover: true, x_expand: true, child: whole,
                    style: 'border-radius: 8px; padding: 3px 4px;',
                });
                const lit = () => {
                    const shown = row.hover || row.has_key_focus();
                    row.style = 'border-radius: 8px; padding: 3px 4px;' +
                        `background-color: ${shown ? rgba(colors.text, 0.1) : 'transparent'};`;
                };
                for (const signal of ['notify::hover', 'key-focus-in', 'key-focus-out'])
                    row.connect(signal, lit);
                row.connect('clicked', () => this._host.act(first.action, this._now[index].value));
                if (first.checked !== undefined)
                    row.accessible_role = Atk.Role.CHECK_BOX;
            }
            list.add_child(row);
            this._updates.push(content => {
                this._now = content.rows;
                const {text: title, detail: more = '', checked, level = 0, part: now = level} =
                    content.rows[index];
                words.text = title;
                detail.text = more;
                part = now;
                bar?.queue_repaint();
                if (checked !== undefined) {
                    icon.icon_name = checked ? 'checkbox-checked-symbolic' : 'checkbox-symbolic';
                    words.style = `font-size: 13px; color: ${checked ? colors.muted : colors.text};` +
                        `${checked ? ' text-decoration: line-through;' : ''}`;
                    row.accessible_name = `${title}, ${checked ? 'done' : 'not done'}`;
                } else {
                    row.accessible_name = `${title} ${more}`;
                }
            });
        }
        const scroll = new St.ScrollView({
            child: list, x_expand: true, y_expand: true,
            hscrollbar_policy: St.PolicyType.NEVER, vscrollbar_policy: St.PolicyType.AUTOMATIC,
            overlay_scrollbars: true,
        });
        this.actor.add_child(scroll);
    }

    _icon({icon, app, checked}) {
        const {colors} = this._host;
        const style = `color: ${colors.muted};`;
        if (checked !== undefined)
            return new St.Icon({icon_name: 'checkbox-symbolic', icon_size: 16, style: `color: ${colors.accent};`});
        if (app) {
            const found = Shell.AppSystem.get_default().lookup_app(app);
            if (found)
                return found.create_icon_texture(24);
        }
        return icon ? new St.Icon({icon_name: icon, icon_size: 16, style}) : null;
    }

    _buttons(buttons) {
        if (buttons.length === 0)
            return;
        const {colors} = this._host;
        const row = box(false, 6, {x_align: Clutter.ActorAlign.CENTER});
        for (const {label, icon, name, action, main} of buttons) {
            row.add_child(button({
                label, icon, name, colors, size: 14, filled: main === true,
                onClick: () => this._host.act(action),
            }));
        }
        this.actor.add_child(row);
    }
}

const TEXT_SIZES = {small: 12, normal: 15, large: 20};

// The texts of the notes that are shown, by widget. They outlive the widgets: the extension is
// turned off while the screen is locked, and a text that Daylayer has not saved yet must not go.
const notes = new Map();

export function notesLeft() {
    return [...notes].filter(([, sync]) => sync.dirty);
}

// Nobody is there to answer any more.
export function notesUnanswered() {
    for (const sync of notes.values())
        sync.again();
}

export function forgetNote(id) {
    notes.delete(id);
}

class NoteView {
    constructor(host) {
        this._host = host;
        this.beat = null;
        const {spec} = host;
        this._ink = {
            ...host.colors, text: INK, muted: FAINT_INK, accent: '#4a4538', onAccent: '#ffffff',
        };
        this._size = TEXT_SIZES[spec.settings.textSize] ?? TEXT_SIZES.normal;
        this._undo = [];
        this._redo = [];
        this._sync = notes.get(host.id) ?? new NoteSync();
        if (!host.preview)
            notes.set(host.id, this._sync);
        this.actor = new St.Widget({
            x_expand: true, y_expand: true, layout_manager: new Clutter.BinLayout(),
        });
        this._column = box(true, 0, {x_expand: true, y_expand: true});
        this.actor.add_child(this._column);
        this._scroll = new St.ScrollView({
            x_expand: true, y_expand: true, overlay_scrollbars: true,
            hscrollbar_policy: St.PolicyType.NEVER, vscrollbar_policy: St.PolicyType.AUTOMATIC,
        });
        this._column.add_child(this._scroll);
        this._warning = text('', {size: 11, color: '#8a1c1c', wrap: true});
        this._warning.hide();
        this._column.add_child(this._warning);
        if (!host.preview)
            this._addOpen();
        this.actor.connect('destroy', () => {
            this._entry = null;
            this._stop('_saveId');
            this._stop('_askId');
        });
        this._read();
        this._save();
    }

    tick() {}

    _stop(name) {
        if (this[name])
            GLib.source_remove(this[name]);
        this[name] = 0;
    }

    update({text: words, warning = '', failed = false}) {
        this._warning.text = warning;
        this._warning.visible = warning !== '';
        if (failed) {
            this._sync.again(); // The timer of _save() tries it again.
            return;
        }
        if (typeof words !== 'string')
            return;
        this._stop('_askId');
        if (this._sync.received(words)) {
            if (this._entry)
                this._put({text: words, start: -1, end: -1});
            else
                this._read();
        }
        this._save();
    }

    _save() {
        if (this._host.preview)
            return;
        const next = this._sync.next();
        if (next)
            this._host.tell({event: 'note', id: this._host.id, ...next});
        if (this._sync.dirty && !this._askId) {
            this._askId = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, ASK_AGAIN, () => {
                this._askId = 0;
                this._sync.again();
                this._save();
                return GLib.SOURCE_REMOVE;
            });
        }
    }

    // Sends what was typed at once.
    flush() {
        this._stop('_saveId');
        this._save();
    }

    _changed(words) {
        if (words === this._sync.text)
            return;
        this._sync.edit(words);
        this._stop('_saveId');
        this._saveId = GLib.timeout_add(GLib.PRIORITY_DEFAULT, SAVE_AFTER, () => {
            this._saveId = 0;
            this._save();
            return GLib.SOURCE_REMOVE;
        });
    }

    // The note for reading: its marks are shown, tasks can be ticked, and a click writes.
    _read() {
        const list = box(true, 2, {x_expand: true, y_align: Clutter.ActorAlign.START});
        const words = this._sync.text;
        for (const line of linesOf(words))
            list.add_child(this._line(line));
        if (words.trim() === '') {
            list.destroy_all_children();
            list.add_child(text('Click to write', {size: this._size, color: FAINT_INK}));
        }
        // A button centres its child; in a box the text stays at the top.
        const page = box(true, 0, {x_expand: true, y_expand: true});
        list.y_expand = true;
        page.add_child(list);
        const body = new St.Button({
            x_expand: true, y_expand: true, can_focus: true, child: page,
            x_align: Clutter.ActorAlign.FILL, y_align: Clutter.ActorAlign.FILL,
            accessible_name: `Sticky note. ${words}`.slice(0, 2000),
        });
        body.connect('clicked', () => this.edit());
        this._show(body);
        this._host.name(`Sticky note. ${words.split('\n')[0]}`);
    }

    _show(actor) {
        this._scroll.get_child()?.destroy();
        const inner = box(true, 0, {x_expand: true, y_expand: true});
        inner.add_child(actor);
        this._scroll.set_child(inner);
        return inner;
    }

    _line({kind, markup, plain, level, done, indent, line}) {
        const size = kind === 'heading' ? this._size + Math.max(2, 8 - level * 2) : this._size;
        const words = text(plain, {size, color: done ? FAINT_INK : INK, bold: kind === 'heading', wrap: true});
        words.x_expand = true;
        // Only the tags of stickyText.js; what the user wrote is escaped there.
        words.clutter_text.set_markup(done ? `<s>${markup}</s>` : markup);
        if (kind !== 'task' && kind !== 'item')
            return words;
        const row = box(false, 6, {x_expand: true});
        row.style = `spacing: 6px; padding-left: ${indent * 14}px;`;
        if (kind === 'task') {
            const tick = new St.Button({
                can_focus: true, y_align: Clutter.ActorAlign.START,
                accessible_role: Atk.Role.CHECK_BOX,
                accessible_name: `${plain}, ${done ? 'done' : 'not done'}`,
                child: new St.Icon({
                    icon_name: done ? 'checkbox-checked-symbolic' : 'checkbox-symbolic',
                    icon_size: this._size + 1, style: `color: ${INK};`,
                }),
            });
            tick.connect('clicked', () => {
                this._changed(ticked(this._sync.text, line));
                this._read();
            });
            row.add_child(tick);
        } else {
            row.add_child(text('•', {size, color: INK}));
        }
        row.add_child(words);
        return row;
    }

    edit() {
        if (this._entry || this._host.preview)
            return;
        const entry = new St.Entry({
            can_focus: true, x_expand: true, // No higher than its text, which it would centre.
            accessible_name: 'Sticky note',
            style: `font-size: ${this._size}px; color: ${INK}; caret-color: ${INK};` +
                'background-color: transparent; border: none; padding: 0; box-shadow: none;' +
                'selection-background-color: rgba(43,42,39,0.25); selected-color: #2b2a27;',
        });
        const area = entry.clutter_text;
        area.set({
            single_line_mode: false, activatable: false, line_wrap: true,
            line_wrap_mode: Pango.WrapMode.WORD_CHAR, max_length: 100000,
            y_align: Clutter.ActorAlign.START,
        });
        area.set_text(this._sync.text);
        const paper = this._show(entry);
        paper.reactive = true;
        const below = new Clutter.ClickGesture();
        below.connect('recognize', () => {
            area.grab_key_focus();
            area.set_selection(-1, -1);
        });
        paper.add_action(below);
        this._entry = entry;
        this._before = {text: area.text, start: -1, end: -1};
        this._look();
        // The shell sets the look anew with its style, after this signal's own handlers.
        entry.connect_after('style-changed', () => this._look());
        area.connect('text-changed', () => this._typed());
        area.connect('cursor-changed', () => this._follow());
        area.connect('key-press-event', (_actor, event) => this._key(event));
        // GNOME gives the keyboard back to the window in front whenever windows change, as when the
        // desktop icons are drawn anew. The note keeps it until the user goes elsewhere.
        const front = global.display.focus_window;
        let left = false;
        area.connect('key-focus-out', () => {
            // Not while this same signal is still being told to others.
            GLib.idle_add(GLib.PRIORITY_DEFAULT_IDLE, () => {
                if (this._entry !== entry || area.has_key_focus() || this._bar?.hover)
                    return GLib.SOURCE_REMOVE;
                if (left || Main.modalCount > 0 || global.display.focus_window !== front)
                    this.stop();
                else
                    area.grab_key_focus();
                return GLib.SOURCE_REMOVE;
            });
        });
        // The empty desktop takes no keyboard focus, so a click on it ends nothing by itself.
        global.stage.connectObject('captured-event', (_stage, event) => {
            if (event.type() !== Clutter.EventType.BUTTON_PRESS &&
                event.type() !== Clutter.EventType.TOUCH_BEGIN)
                return Clutter.EVENT_PROPAGATE;
            const at = global.stage.get_event_actor(event);
            left = !this.actor.contains(at);
            if (Main.layoutManager._backgroundGroup.contains(at)) {
                this.stop();
                this._host.leave();
            }
            return Clutter.EVENT_PROPAGATE;
        }, entry);
        this._addBar();
        area.grab_key_focus();
        area.set_selection(-1, -1);
    }

    stop() {
        if (!this._entry)
            return;
        global.stage.disconnectObject(this._entry);
        this._entry = null;
        this._bar.destroy();
        this._bar = null;
        this._read();
        this.flush();
        if (!this._host.preview)
            this._host.tell({event: 'noteDone', id: this._host.id});
    }

    // At the top right while the pointer is on the note: the whole notes window with this note.
    _addOpen() {
        const open = new St.Button({
            x_align: Clutter.ActorAlign.END, y_align: Clutter.ActorAlign.START,
            x_expand: true, y_expand: true, can_focus: true, track_hover: true, opacity: 0,
            accessible_name: 'Open in Notes',
            child: new St.Icon({icon_name: 'view-fullscreen-symbolic', icon_size: 14}),
            style: `width: 28px; height: 28px; border-radius: 7px; color: ${INK};` +
                'background-color: rgba(255,255,255,0.75);',
        });
        open.connect('clicked', () => this._host.act('open'));
        const look = () => {
            open.opacity = this._host.hovered() || open.has_key_focus() ? 255 : 0;
        };
        open.connect('key-focus-in', look);
        open.connect('key-focus-out', look);
        this.hover = look;
        this.actor.add_child(open);
    }

    _addBar() {
        const colors = this._ink;
        this._bar = box(false, 1, {x_align: Clutter.ActorAlign.START, reactive: true, track_hover: true});
        const add = (label, name, run, style = '') => {
            const it = new St.Button({
                label, accessible_name: name, track_hover: true, can_focus: false,
                style: `width: 30px; height: 28px; border-radius: 6px; color: ${colors.text};` +
                    `font-size: 15px; ${style}`,
            });
            it.connect('clicked', () => {
                run();
                this._entry?.clutter_text.grab_key_focus();
            });
            this._bar.add_child(it);
        };
        const mark = what => () => this._change(marked, what);
        add('B', 'Bold', mark('bold'), 'font-weight: bold;');
        add('I', 'Italic', mark('italic'), 'font-style: italic;');
        add('U', 'Underline', mark('underline'), 'text-decoration: underline;');
        add('S', 'Strike through', mark('strike'), 'text-decoration: line-through;');
        add('☑', 'Tick box', () => this._change(listed, 'task'));
        add('•', 'List', () => this._change(listed, 'list'));
        add('A', 'Size of the text', () => {
            const sizes = Object.keys(TEXT_SIZES);
            const now = sizes.indexOf(this._host.spec.settings.textSize ?? 'normal');
            const next = sizes[(now + 1) % sizes.length];
            this._size = TEXT_SIZES[next];
            this._entry.style = this._entry.style.replace(/font-size: \d+px/, `font-size: ${this._size}px`);
            this._host.spec.settings.textSize = next;
            this._host.tell({event: 'set', id: this._host.id, key: 'textSize', value: next});
        });
        this._column.add_child(this._bar);
    }

    // Where the cursor and the other end of the selection are; -1 is the end of the text.
    _selection() {
        const area = this._entry.clutter_text;
        const length = [...area.text].length;
        const at = position => position < 0 ? length : position;
        return [at(area.selection_bound), at(area.cursor_position)];
    }

    _change(how, what) {
        const [start, end] = this._selection();
        this._put(how(this._entry.clutter_text.text, start, end, what));
    }

    _put({text: words, start, end}) {
        const area = this._entry.clutter_text;
        if (words !== area.text)
            area.set_text(words);
        area.set_selection(start, end);
    }

    _typed() {
        if (!this._entry)
            return;
        const words = this._entry.clutter_text.text;
        if (!this._undoing && words !== this._before.text) {
            this._undo.push(this._before);
            this._undo.splice(0, this._undo.length - MOST_UNDO);
            this._redo = [];
        }
        const [start, end] = this._selection();
        this._before = {text: words, start, end};
        this._look();
        this._changed(words);
    }

    _look() {
        if (!this._entry)
            return;
        const area = this._entry.clutter_text;
        area.set_attributes(Pango.AttrList.from_string(attributes(area.text)));
    }

    _step(from, to) {
        const then = from.pop();
        if (!then)
            return;
        to.push(this._before);
        this._undoing = true;
        this._put(then);
        this._undoing = false;
    }

    // Keeps the cursor in sight.
    _follow() {
        if (!this._entry)
            return;
        const area = this._entry.clutter_text;
        const [start, end] = this._selection();
        this._before = {text: this._before.text, start, end};
        const [, , y, height] = area.position_to_coords(area.cursor_position);
        const adjustment = this._scroll.vadjustment;
        if (y < adjustment.value)
            adjustment.value = y;
        else if (y + height > adjustment.value + adjustment.page_size)
            adjustment.value = y + height - adjustment.page_size;
    }

    _key(event) {
        const symbol = event.get_key_symbol();
        const state = event.get_state();
        const shift = (state & Clutter.ModifierType.SHIFT_MASK) !== 0;
        if (symbol === Clutter.KEY_Escape) {
            this.stop();
            this._host.leave();
            return Clutter.EVENT_STOP;
        }
        if ((state & Clutter.ModifierType.CONTROL_MASK) !== 0) {
            const marks = {
                [Clutter.KEY_b]: 'bold', [Clutter.KEY_i]: 'italic', [Clutter.KEY_u]: 'underline',
            };
            // With Caps Lock the letters are the big ones.
            const small = symbol >= Clutter.KEY_A && symbol <= Clutter.KEY_Z ? symbol + 32 : symbol;
            if (marks[small] && !shift) {
                this._change(marked, marks[small]);
                return Clutter.EVENT_STOP;
            }
            if (small === Clutter.KEY_z || small === Clutter.KEY_y) {
                if (shift || small === Clutter.KEY_y)
                    this._step(this._redo, this._undo);
                else
                    this._step(this._undo, this._redo);
                return Clutter.EVENT_STOP;
            }
            return Clutter.EVENT_PROPAGATE;
        }
        if ((symbol === Clutter.KEY_Return || symbol === Clutter.KEY_KP_Enter) && !shift) {
            const [start, end] = this._selection();
            const next = start === end ? continued(this._entry.clutter_text.text, end) : null;
            if (next) {
                this._put(next);
                return Clutter.EVENT_STOP;
            }
        }
        return Clutter.EVENT_PROPAGATE;
    }
}

const VIEWS = {
    note: NoteView, clock: ClockView, world: WorldView, calendar: MonthView,
    calculator: CalculatorView, timer: TimerView, countdown: CountdownView,
};

// `host` is {id, spec, colors, twelve, preview, act(action, value), tell(event), name(words),
// beats(), leave(), hovered()}. A view with hover() is told when the pointer comes and goes.
export function viewFor(host) {
    return new (VIEWS[host.spec.kind] ?? CardView)(host);
}
