// SPDX-License-Identifier: GPL-3.0-or-later
// Widgets on the desktop (NOT-120 to NOT-141, ADR 0039): above the wallpaper and the desktop's
// icons, below every window. Daylayer says which there are and what they show; this places them,
// lets the user move, resize, add and remove them, and says what was done. Nothing is written here.
import Atk from 'gi://Atk';
import Clutter from 'gi://Clutter';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import Meta from 'gi://Meta';
import Shell from 'gi://Shell';
import St from 'gi://St';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as PopupMenu from 'resource:///org/gnome/shell/ui/popupMenu.js';
import {WorkspaceBackground} from 'resource:///org/gnome/shell/ui/workspaceAnimation.js';

import {
    SIZES, STEP, fitted, freePlace, placeFor, resized, seatAfter, setupKey, snapped,
} from './places.js';
import {forgetNote, notesLeft, notesUnanswered} from './noteView.js';
import {untilNext} from './times.js';
import {PAPER, box, button, px, rgba, text} from './widgetParts.js';
import {viewFor} from './widgetViews.js';

const COLORS = {
    accent: '#3584e4', onAccent: '#ffffff', surface: '#2a2a2e', canvas: '#1d1d20',
    text: '#f2f2f3', muted: '#a5a5ab', border: '#3c3c42', error: '#e5484d',
};
const MOVE = 160; // Milliseconds; none when the system asks for less motion.
const NOTE_SIZE = [240, 240];
const PREVIEW = 0.8;
const EDITING = 'edit';
const PEEKING = 'peek';

// What a note is resized by: across, down (as in places.js) and the pointer there. Corners last, to
// lie over the edges.
const EDGES = [
    [0, -1, 'N'], [0, 1, 'S'], [-1, 0, 'W'], [1, 0, 'E'],
    [-1, -1, 'NW'], [1, -1, 'NE'], [-1, 1, 'SW'], [1, 1, 'SE'],
];

// One widget: its paper, the grip to drag it by, the edges of a note, and what is in it.
class Frame {
    constructor(owner, id) {
        this.id = id;
        this._owner = owner;
        this.actor = new St.Widget({
            reactive: true, track_hover: true, layout_manager: new Clutter.BinLayout(),
            accessible_role: Atk.Role.PANEL,
        });
        this._inside = new St.Bin({x_expand: true, y_expand: true});
        this.actor.add_child(this._inside);
        this._grip = new St.Widget({
            reactive: true, x_expand: true, y_expand: true, height: px(16), opacity: 0,
            x_align: Clutter.ActorAlign.FILL, y_align: Clutter.ActorAlign.START,
            layout_manager: new Clutter.BinLayout(), cursor_type: Clutter.CursorType.GRAB,
        });
        this._bar = new St.Widget({
            width: px(36), height: px(4), x_expand: true, y_expand: true,
            x_align: Clutter.ActorAlign.CENTER, y_align: Clutter.ActorAlign.CENTER,
        });
        this._grip.add_child(this._bar);
        this.actor.add_child(this._grip);
        this._hold(this._grip, this._drag(this._grip));
        const {START, FILL, END} = Clutter.ActorAlign;
        this._edges = EDGES.map(([across, down, way]) => {
            const thick = px(across && down ? 18 : 6);
            const edge = new St.Widget({
                reactive: true, width: across ? thick : -1, height: down ? thick : -1,
                x_expand: true, y_expand: true,
                x_align: [START, FILL, END][across + 1], y_align: [START, FILL, END][down + 1],
                cursor_type: Clutter.CursorType[`${way}_RESIZE`],
            });
            this.actor.add_child(edge);
            this._hold(edge, this._drag(edge, [across, down]));
            return edge;
        });
        this.actor.connect('notify::hover', () => {
            this._showGrip();
            this.view?.hover?.();
        });
        // Before what is inside gets it: a text box keeps the click, and GNOME's background would
        // open its own menu.
        this.actor.connect('captured-event', (_actor, event) => {
            const type = event.type();
            if ((type !== Clutter.EventType.BUTTON_PRESS && type !== Clutter.EventType.BUTTON_RELEASE) ||
                event.get_button() !== Clutter.BUTTON_SECONDARY)
                return Clutter.EVENT_PROPAGATE;
            if (type === Clutter.EventType.BUTTON_RELEASE)
                this._owner.openMenu(this);
            return Clutter.EVENT_STOP;
        });
    }

    get isNote() {
        return this.spec.kind === 'note';
    }

    // What a view is made of. The note changes the settings here itself while it is written, and
    // must not be made anew when Daylayer then sends the same.
    _made(spec) {
        return JSON.stringify([spec.kind, spec.size, Object.entries(spec.settings).sort()]);
    }

    set(spec, place) {
        const {look} = this._owner;
        const same = this.view && this._look === look && this._made(this.spec) === this._made(spec);
        this.spec = spec;
        this._look = look;
        // Not while it is being dragged.
        if (!this._from)
            this.place = place;
        const paper = PAPER[spec.settings.color] ?? PAPER.lemon;
        const {colors} = this._owner;
        this._bar.style = `background-color: ${rgba(this.isNote ? '#2b2a27' : colors.text, 0.4)};` +
            'border-radius: 2px;';
        for (const edge of this._edges)
            edge.visible = this.isNote && !this._owner.locked;
        this._grip.visible = !this._owner.locked;
        this.actor.style = this.isNote
            ? `background-color: ${paper}; border-radius: 12px; border: 1px solid rgba(0,0,0,0.12);`
            : `background-color: ${colors.surface}; border-radius: 18px;` +
                `border: 1px solid ${colors.border};`;
        // Not on the paper, or the grip would not be at its edge.
        this._inside.style = `padding: ${this.isNote ? '16px 4px 10px 14px' : '14px'};`;
        if (!same)
            this._makeView();
    }

    _makeView() {
        this.view?.flush?.();
        this.view = null;
        this._inside.get_child()?.destroy();
        const host = {
            id: this.id, spec: this.spec, colors: this._owner.colors, twelve: this._owner.twelve,
            preview: false,
            act: (action, value = '') => {
                if (action === 'settings') {
                    this._owner.end();
                    this._owner.tell({event: 'settings', id: this.id}, true);
                    return;
                }
                this._owner.tell({event: 'act', id: this.id, action, value: `${value}`},
                    ['open', 'new', 'link', 'page'].includes(action) && this.spec.kind !== 'shortcuts');
            },
            tell: event => this._owner.tell(event),
            name: words => {
                this.actor.accessible_name = words;
                this.words = words;
            },
            beats: () => this._owner.beats(),
            leave: () => this._owner.leave(),
            hovered: () => this.actor.hover,
            another: () => this._owner.addNote(),
        };
        const view = viewFor(host);
        this._inside.set_child(view.actor);
        this.view = view;
        if (this.content)
            view.update(this.content);
    }

    update(content) {
        this.content = content;
        this.view?.update(content);
    }

    // To where it belongs; `move` lets it glide there.
    lay(move) {
        const at = this._owner.toStage(this.place);
        if (!at || (move && this._from))
            return;
        this.actor.set_size(at.width, at.height);
        if (move && this.actor.visible)
            this.actor.ease({x: at.x, y: at.y, duration: MOVE, mode: Clutter.AnimationMode.EASE_OUT_QUAD});
        else
            this.actor.set_position(at.x, at.y);
    }

    _showGrip() {
        this._grip.ease({
            opacity: this.actor.hover || this._owner.mode === EDITING ? 255 : 0, duration: 120,
            mode: Clutter.AnimationMode.EASE_OUT_QUAD,
        });
    }

    // Drags the whole widget, or one `edge` of it, by `actor`.
    _drag(actor, edge = null) {
        const pan = new Clutter.PanGesture({
            min_n_points: 1, max_n_points: 1, required_button: Clutter.BUTTON_PRIMARY,
        });
        pan.connect('recognize', () => {
            this._from = this._owner.toStage(this.place);
            this._was = this.place;
            this.actor.get_parent()?.set_child_above_sibling(this.actor, null);
        });
        pan.connect('pan-update', () => {
            if (!this._from)
                return;
            const by = pan.get_accumulated_delta_abs();
            if (edge) {
                const one = px(1);
                this.place = resized(this._was, by.get_x() / one, by.get_y() / one,
                    this._owner.screen(this._was.screen), ...edge);
                this.lay(false);
            } else {
                this.actor.set_position(this._from.x + by.get_x(), this._from.y + by.get_y());
            }
        });
        pan.connect('end', () => {
            if (!this._from)
                return;
            this._from = null;
            if (!edge)
                this.place = this._owner.fromStage(this.actor.x, this.actor.y, this.place);
            this.lay(true);
            this._owner.placed(this);
        });
        pan.connect('cancel', () => {
            this._from = null;
            this.place = this._was ?? this.place;
            this.lay(true);
        });
        actor.add_action(pan);
        return pan;
    }

    // Keeps the pointer for a narrow `actor` while the button is down. It soon leaves the actor, and a
    // window below, such as the one of the desktop icons, would end the drag before it began.
    _hold(actor, pan) {
        let grab = null;
        const release = () => {
            grab?.dismiss();
            grab = null;
            return Clutter.EVENT_PROPAGATE;
        };
        actor.connect('button-press-event', (_actor, event) => {
            release();
            if (event.get_button() === Clutter.BUTTON_PRIMARY)
                grab = global.stage.grab(actor);
            return Clutter.EVENT_PROPAGATE;
        });
        // A click ends with the first, a drag with the second: the gesture takes its last event away.
        actor.connect('button-release-event', release);
        pan.connect('notify::state', () => {
            if (pan.state === Clutter.GestureState.WAITING)
                release();
        });
        // Hidden or removed meanwhile.
        actor.connect('notify::mapped', release);
    }

    // While editing, all of it is one button: drag it, press it for its menu, or use the keys.
    setEditing(on) {
        this._cover?.destroy();
        this._cover = null;
        this._remove?.destroy();
        this._remove = null;
        this._showGrip();
        if (!on)
            return;
        this.view?.stop?.();
        const {colors} = this._owner;
        const look = focused => 'border-radius: 16px; background-color: rgba(0,0,0,0.01);' +
            `border: 2px solid ${focused ? colors.accent : 'transparent'};`;
        this._cover = new St.Button({
            can_focus: true, x_expand: true, y_expand: true, style: look(false),
            x_align: Clutter.ActorAlign.FILL, y_align: Clutter.ActorAlign.FILL,
            cursor_type: Clutter.CursorType.GRAB,
            accessible_name: `${this.words ?? 'Widget'}. Arrow keys move it, Shift and arrow keys ` +
                `change its size, Delete removes it, ${this.isNote
                    ? 'Enter writes in it, the Menu key opens its menu.' : 'Enter opens its menu.'}`,
        });
        // A note says "Click to write", so that is what a click does here too.
        this._cover.connect('clicked', () => {
            if (this.isNote)
                this._owner.write(this.id);
            else
                this._owner.openMenu(this);
        });
        this._cover.connect('key-focus-in', () => {
            this._cover.style = look(true);
        });
        this._cover.connect('key-focus-out', () => {
            this._cover.style = look(false);
        });
        this._cover.connect('key-press-event', (_actor, event) => this._key(event));
        this._drag(this._cover);
        this.actor.add_child(this._cover);
        for (const edge of this._edges)
            this.actor.set_child_above_sibling(edge, null);
        this._remove = button({
            icon: 'window-close-symbolic', name: 'Remove from the desktop', colors, size: 11,
            filled: true, onClick: () => this._owner.remove(this),
        });
        this._remove.set({
            x_expand: true, y_expand: true, can_focus: false,
            x_align: Clutter.ActorAlign.END, y_align: Clutter.ActorAlign.START,
        });
        this.actor.add_child(this._remove);
    }

    focusCover() {
        this._cover?.grab_key_focus();
    }

    _key(event) {
        const symbol = event.get_key_symbol();
        const shift = (event.get_state() & Clutter.ModifierType.SHIFT_MASK) !== 0;
        if (symbol === Clutter.KEY_Delete || symbol === Clutter.KEY_KP_Delete) {
            this._owner.remove(this);
            return Clutter.EVENT_STOP;
        }
        if (symbol === Clutter.KEY_Menu || (shift && symbol === Clutter.KEY_F10)) {
            this._owner.openMenu(this);
            return Clutter.EVENT_STOP;
        }
        const [dx, dy] = {
            [Clutter.KEY_Left]: [-STEP, 0], [Clutter.KEY_Right]: [STEP, 0],
            [Clutter.KEY_Up]: [0, -STEP], [Clutter.KEY_Down]: [0, STEP],
        }[symbol] ?? [0, 0];
        if (dx === 0 && dy === 0)
            return Clutter.EVENT_PROPAGATE;
        if (!shift) {
            const {x, y} = this.place;
            this.place = snapped({...this.place, x: x + dx, y: y + dy}, this._owner.screen(this.place.screen));
        } else if (this.isNote) {
            this.place = resized(this.place, dx, dy, this._owner.screen(this.place.screen));
        } else {
            const names = this._owner.sizesOf(this.spec.kind);
            const next = names[names.indexOf(this.spec.size) + (dx + dy > 0 ? 1 : -1)];
            if (next)
                this._owner.resize(this, next);
            return Clutter.EVENT_STOP;
        }
        this.lay(true);
        this._owner.placed(this);
        return Clutter.EVENT_STOP;
    }

    destroy() {
        this.view?.flush?.();
        this.view = null;
        this.actor.destroy();
    }
}

export class DesktopWidgets {
    // `tell` gives Daylayer an event as JSON; `screens` lists the monitors with their makers;
    // `injections` is an InjectionManager of the extension.
    constructor({tell, screens, injections}) {
        this._tell = tell;
        this._screens = screens;
        this._injections = injections;
        this.colors = COLORS;
        this.locked = false;
        this.mode = '';
        this._frames = new Map();
        this._kinds = new Map();
        this._desktop = new Gio.Settings({schema_id: 'org.gnome.desktop.interface'});
    }

    // Changes when every widget must be drawn anew.
    get look() {
        return JSON.stringify([this.colors, this.twelve]);
    }

    get twelve() {
        return this._desktop.get_string('clock-format') === '12h';
    }

    // `opens`: Daylayer answers with a window of its own, and the token lets that take the keyboard.
    // Only then, as GNOME shows that something starts until the token is used.
    tell(event, opens = false) {
        const token = opens
            ? global.create_app_launch_context(0, -1).get_startup_notify_id(null, []) : undefined;
        this._tell(JSON.stringify({...event, token}));
    }

    // All settings and widgets; {} takes everything away.
    set(config) {
        if (!config.on) {
            this.clear();
            return;
        }
        this._config = config;
        const given = Object.entries(config.colors ?? {})
            .filter(([name, color]) => name in COLORS && /^#[0-9a-f]{6}$/i.test(color));
        this.colors = {...COLORS, ...Object.fromEntries(given)};
        this.locked = config.locked === true;
        this._kinds = new Map(config.kinds.map(kind => [kind.kind, kind]));
        if (!this._layer)
            this._start();
        this._layer.visible = config.hidden !== true || this.mode !== '';
        this._readScreens();
        const wanted = new Set(config.widgets.map(({id}) => id));
        for (const [id, frame] of this._frames) {
            if (!wanted.has(id)) {
                frame.destroy();
                this._frames.delete(id);
                forgetNote(id);
            }
        }
        const before = new Set(this._frames.keys());
        for (const spec of config.widgets)
            this._setOne(spec);
        const added = config.widgets.find(({id, kind}) => kind === 'note' && !before.has(id));
        if (added && this._writesNext) {
            this._writesNext = false;
            this._frames.get(added.id)?.view?.edit();
        }
        // What could not be sent when Daylayer or this extension was away.
        for (const [id] of notesLeft())
            this._frames.get(id)?.view?.flush?.();
        this._look();
    }

    _setOne(spec) {
        // One widget that fails leaves the others alone.
        try {
            let frame = this._frames.get(spec.id);
            const isNew = !frame;
            if (isNew) {
                frame = new Frame(this, spec.id);
                this._frames.set(spec.id, frame);
                this._layer.add_child(frame.actor);
            }
            const size = this._sizeOf(spec);
            const kept = placeFor(spec, this._places);
            const taken = [...this._frames.values()].filter(other => other !== frame && other.place)
                .map(other => other.place);
            let place = kept ?? freePlace(size, this._places[0], taken);
            if (spec.kind !== 'note')
                place = fitted({...place, width: size[0], height: size[1]}, this.screen(place.screen));
            frame.set(spec, place);
            frame.lay(!isNew);
            if (!kept)
                this.placed(frame);
            if (this.mode === EDITING && isNew)
                frame.setEditing(true);
        } catch (e) {
            console.error(`Daylayer Companion: a ${spec.kind} widget failed: ${e.message}`);
        }
    }

    _sizeOf(spec) {
        return spec.kind === 'note' ? NOTE_SIZE : SIZES[spec.size] ?? SIZES.small;
    }

    sizesOf(kind) {
        return this._kinds.get(kind)?.sizes ?? ['small'];
    }

    // New contents, by widget.
    data(contents) {
        for (const [id, content] of Object.entries(contents)) {
            try {
                this._frames.get(id)?.update(content);
            } catch (e) {
                console.error(`Daylayer Companion: a widget could not show: ${e.message}`);
            }
        }
        this.beats();
    }

    _start() {
        this._layer = new St.Widget({reactive: false, accessible_name: 'Desktop widgets'});
        this._layer.set_no_layout(true);
        this._group = global.window_group;
        this._group.add_child(this._layer);
        this._resize();
        this._seat();
        const {display, window_manager: manager, workspace_manager: desktops} = global;
        display.connectObject('restacked', () => this._seat(),
            'workareas-changed', () => this._relayout(),
            'in-fullscreen-changed', () => this._lookSoon(), this);
        manager.connectObject('size-changed', () => this._lookSoon(), 'map', () => this._lookSoon(),
            'destroy', () => this._lookSoon(), 'minimize', () => this._lookSoon(),
            'unminimize', () => this._lookSoon(), this);
        desktops.connectObject('active-workspace-changed', () => this._look(), this);
        Main.overview.connectObject('showing', () => this._lookSoon(),
            'hidden', () => this._lookSoon(), this);
        Main.layoutManager.connectObject('monitors-changed', () => this._relayout(), this);
        this._desktop.connectObject('changed::clock-format',
            () => this._config && this.set(this._config), this);
        this._showWhileSwitching();
    }

    // GNOME draws the desktops anew while it moves between them; the widgets go along.
    _showWhileSwitching() {
        const owner = this;
        this._injections.overrideMethod(WorkspaceBackground.prototype, '_createWindows',
            original => function () {
                original.call(this);
                try {
                    if (owner._layer?.visible && owner.mode === '') {
                        this.add_child(new Clutter.Clone({
                            source: owner._layer, x: -this._monitor.x, y: -this._monitor.y,
                        }));
                    }
                } catch (e) {
                    console.error(`Daylayer Companion: no widgets in the animation: ${e.message}`);
                }
            });
    }

    _resize() {
        this._layer.set_size(global.screen_width, global.screen_height);
    }

    // Above the wallpaper and the icons of a desktop icons extension, whose window is of the kind
    // "desktop", and below the rest. Mutter only knows its own windows and may put them lower.
    _seat() {
        this._sit();
        this._lookSoon();
    }

    _sit() {
        if (!this._layer || this._layer.get_parent() !== this._group)
            return;
        const children = this._group.get_children();
        const kinds = children.map(child => {
            if (child === Main.layoutManager._backgroundGroup)
                return 'background';
            const window = child.meta_window;
            if (!window)
                return 'other';
            return window.get_window_type() === Meta.WindowType.DESKTOP ? 'desktop' : 'window';
        });
        const below = children[seatAfter(kinds)] ?? null;
        if (below === null)
            this._group.set_child_below_sibling(this._layer, null);
        else if (this._layer.get_previous_sibling() !== below)
            this._group.set_child_above_sibling(this._layer, below);
    }

    // The monitors as places.js knows them, the primary one first.
    _readScreens() {
        const known = this._screens();
        const {monitors, primaryIndex} = Main.layoutManager;
        const seen = new Set();
        const all = monitors.map(monitor => {
            const about = known.find(one => one.x === monitor.x && one.y === monitor.y) ?? {};
            const area = Main.layoutManager.getWorkAreaForMonitor(monitor.index);
            // A monitor keeps its places on another plug; two of the same kind need the plug's name.
            let key = [about.maker, about.model, about.serial].filter(Boolean).join(' ') ||
                `Monitor ${monitor.index + 1}`;
            if (seen.has(key))
                key += ` ${about.connector}`;
            seen.add(key);
            return {
                key, index: monitor.index, x: area.x, y: area.y,
                width: Math.floor(area.width / px(1)), height: Math.floor(area.height / px(1)),
            };
        });
        all.sort((a, b) => (b.index === primaryIndex) - (a.index === primaryIndex));
        this._places = all;
    }

    _relayout() {
        if (!this._config || Main.layoutManager.monitors.length === 0)
            return;
        this._resize();
        this._cover?.set_size(global.screen_width, global.screen_height);
        this.set(this._config);
    }

    screen(key) {
        return this._places.find(screen => screen.key === key) ?? this._places[0];
    }

    toStage(place) {
        if (!place || this._places.length === 0)
            return null;
        const screen = this.screen(place.screen);
        const one = px(1);
        return {
            x: screen.x + place.x * one, y: screen.y + place.y * one,
            width: place.width * one, height: place.height * one,
        };
    }

    // The place on the grid for something dropped at a point of the stage.
    fromStage(x, y, {width, height}) {
        const one = px(1);
        const middle = [x + width * one / 2, y + height * one / 2];
        const away = ({x: left, y: top, width: wide, height: high}) =>
            Math.max(left - middle[0], 0, middle[0] - left - wide * one) +
            Math.max(top - middle[1], 0, middle[1] - top - high * one);
        const screen = this._places.reduce((best, one_) => away(one_) < away(best) ? one_ : best);
        return snapped({x: (x - screen.x) / one, y: (y - screen.y) / one, width, height}, screen);
    }

    // Keeps where a widget is now, for these monitors.
    placed(frame) {
        const setup = setupKey(this._places);
        const {place} = frame;
        // Until Daylayer sends the list again.
        frame.spec.last = place;
        frame.spec.places = {...frame.spec.places, [setup]: place};
        this._keep(frame);
        this.tell({event: 'place', id: frame.id, setup, place});
        this._look();
    }

    // The list that Daylayer sent, with what was changed here since.
    _keep(frame) {
        this._config.widgets = this._config.widgets.map(
            spec => spec.id === frame.id ? frame.spec : spec);
    }

    resize(frame, size) {
        const [width, height] = SIZES[size];
        frame.set({...frame.spec, size},
            fitted({...frame.place, width, height}, this.screen(frame.place.screen)));
        frame.lay(true);
        if (this.mode === EDITING)
            frame.setEditing(true);
        this.tell({event: 'size', id: frame.id, size});
        this.placed(frame);
        frame.focusCover();
    }

    remove(frame, trash = false) {
        frame.view?.stop?.();
        frame.view?.flush?.();
        this._frames.delete(frame.id);
        this._config.widgets = this._config.widgets.filter(({id}) => id !== frame.id);
        frame.destroy();
        this.tell({event: 'remove', id: frame.id, trash});
        if (this.mode === EDITING)
            [...this._frames.values()].at(-1)?.focusCover();
        this._look();
    }

    leave() {
        if (this.mode === '')
            global.stage.set_key_focus(null);
        else
            this._cover.grab_key_focus();
    }

    // Which widgets are on this desktop, and which a window covers; those ask for nothing.
    _look() {
        if (!this._layer)
            return;
        const desktops = global.workspace_manager;
        const active = desktops.get_active_workspace_index();
        const windows = global.get_window_actors().map(actor => actor.meta_window).filter(window =>
            window && !window.minimized && window.get_window_type() !== Meta.WindowType.DESKTOP &&
            window.located_on_workspace(desktops.get_active_workspace()))
            .map(window => window.get_frame_rect());
        for (const frame of this._frames.values()) {
            // A desktop that is gone by now shows them on the last one.
            const on = Math.min(frame.spec.desktop ?? 0, desktops.n_workspaces);
            frame.actor.visible = on === 0 || on === active + 1 || this.mode === EDITING;
            const at = this.toStage(frame.place);
            frame.covered = !frame.actor.visible || !this._layer.visible ||
                (this.mode === '' && (Main.overview.visible || windows.some(window => at &&
                    window.x <= at.x && window.y <= at.y &&
                    window.x + window.width >= at.x + at.width &&
                    window.y + window.height >= at.y + at.height)));
        }
        this.beats();
        this._ask();
    }

    // Windows come and go in groups, and move until an animation ends.
    _lookSoon() {
        if (this._lookId)
            return;
        this._lookId = GLib.timeout_add(GLib.PRIORITY_DEFAULT_IDLE, 400, () => {
            this._lookId = 0;
            this._sit(); // A new window may have become a "desktop" one only by now.
            this._look();
            return GLib.SOURCE_REMOVE;
        });
    }

    // Wakes once a minute, or once a second while a widget in sight shows seconds. Never without
    // a widget that shows the time.
    beats() {
        const shown = [...this._frames.values()].filter(frame => frame.view?.beat);
        const second = shown.some(frame => frame.view.beat === 'second' && !frame.covered);
        const wanted = shown.length === 0 ? '' : second ? 'second' : 'minute';
        if (wanted === this._beat && this._beatId)
            return;
        this._stop('_beatId');
        this._beat = wanted;
        if (wanted === '')
            return;
        const next = () => {
            this._beatId = GLib.timeout_add(GLib.PRIORITY_DEFAULT, untilNext(Date.now(), second), () => {
                this._beatId = 0;
                this._tick();
                if (!this._beatId && this._layer)
                    next();
                return GLib.SOURCE_REMOVE;
            });
        };
        next();
    }

    _tick() {
        for (const frame of this._frames.values()) {
            if (!frame.view?.beat)
                continue;
            try {
                frame.view.tick();
            } catch (e) {
                console.error(`Daylayer Companion: a widget stopped: ${e.message}`);
                frame.view = null;
            }
        }
    }

    // Asks Daylayer for what changes by itself, only for the widgets in sight, each as often as
    // its kind needs. Without one, no timer runs, and Daylayer reads nothing.
    _ask() {
        const every = frame => this._kinds.get(frame.spec.kind)?.every ?? 0;
        const shown = [...this._frames.values()].filter(frame => every(frame) > 0 && !frame.covered);
        const ids = shown.map(frame => frame.id).join(' ');
        if (ids === this._asked)
            return;
        this._asked = ids;
        this._stop('_askId');
        if (shown.length === 0) {
            this.tell({event: 'wanted', ids: []});
            return;
        }
        this.tell({event: 'wanted', ids: shown.map(frame => frame.id)});
        const period = Math.min(...shown.map(every));
        let passed = 0;
        this._askId = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, period, () => {
            passed += period;
            const due = shown.filter(frame => passed % every(frame) < period);
            if (due.length > 0)
                this.tell({event: 'wanted', ids: due.map(frame => frame.id)});
            return GLib.SOURCE_CONTINUE;
        });
    }

    _stop(name) {
        if (this[name])
            GLib.source_remove(this[name]);
        this[name] = 0;
    }

    openMenu(frame) {
        if (!this._menus)
            this._menus = new PopupMenu.PopupMenuManager(this._layer);
        this._menu?.destroy();
        const menu = new PopupMenu.PopupMenu(frame.actor, 0.5, St.Side.TOP);
        this._menu = menu;
        Main.uiGroup.add_child(menu.actor);
        menu.actor.hide();
        this._menus.addMenu(menu);
        this._fillMenu(menu, frame);
        menu.open();
    }

    _fillMenu(menu, frame) {
        const {spec} = frame;
        // Closed first: what follows may end the menu's own grab or widget.
        const act = (into, name, run) => into.addAction(name, () => {
            menu.close();
            run();
        });
        const pick = (into, name, chosen, run) => {
            const item = act(into, name, run);
            item.setOrnament(chosen ? PopupMenu.Ornament.CHECK : PopupMenu.Ornament.NONE);
        };
        const sizes = this.sizesOf(spec.kind);
        if (spec.kind !== 'note' && sizes.length > 1) {
            const names = {small: 'Small', medium: 'Medium', large: 'Large'};
            for (const size of sizes)
                pick(menu, names[size], size === spec.size, () => this.resize(frame, size));
            menu.addMenuItem(new PopupMenu.PopupSeparatorMenuItem());
        }
        const change = (key, value) => {
            frame.set({...frame.spec, settings: {...frame.spec.settings, [key]: value}}, frame.place);
            this._keep(frame);
            this.tell({event: 'set', id: frame.id, key, value: `${value}`});
            if (this.mode === EDITING)
                frame.setEditing(true);
            this.beats();
        };
        for (const field of this._kinds.get(spec.kind)?.fields ?? []) {
            const now = spec.settings[field.key] ?? field.value;
            if (field.type === 'switch') {
                const item = new PopupMenu.PopupSwitchMenuItem(field.name, now === true);
                item.connect('toggled', (_item, on) => change(field.key, on));
                menu.addMenuItem(item);
            } else if (field.type === 'choice') {
                const sub = new PopupMenu.PopupSubMenuMenuItem(field.name);
                for (const {value, label} of field.options)
                    pick(sub.menu, label, value === now, () => change(field.key, value));
                menu.addMenuItem(sub);
            }
        }
        const here = global.workspace_manager.get_active_workspace_index() + 1;
        const only = (spec.desktop ?? 0) > 0;
        act(menu, only ? 'Show on every desktop' : 'Show only on this desktop', () => {
            frame.spec.desktop = only ? 0 : here;
            this.tell({event: 'desktop', id: frame.id, desktop: frame.spec.desktop});
            this._look();
        });
        act(menu, 'More settings', () => {
            this.end();
            this.tell({event: 'settings', id: frame.id}, true);
        });
        menu.addMenuItem(new PopupMenu.PopupSeparatorMenuItem());
        if (this.mode !== EDITING)
            act(menu, 'Edit widgets', () => this.show(EDITING));
        act(menu, this.locked ? 'Unlock widgets' : 'Lock widgets',
            () => this.tell({event: 'lock', on: !this.locked}));
        act(menu, 'Hide all widgets', () => {
            this.end();
            this.tell({event: 'hide', on: true});
        });
        if (spec.kind === 'note') {
            act(menu, 'Open in Notes',
                () => this.tell({event: 'act', id: frame.id, action: 'open', value: ''}, true));
            act(menu, 'Remove from the desktop, keep the note', () => this.remove(frame));
            act(menu, 'Move the note to the trash', () => this.remove(frame, true));
        } else {
            act(menu, 'Remove', () => this.remove(frame));
        }
    }

    // Brings the widgets above all windows, to edit them or for a moment. Again ends it. "note" is
    // for a moment too, with the newest note ready to write in.
    show(what) {
        if (what === 'note') {
            return this.write(this._config?.widgets.findLast(({kind}) => kind === 'note')?.id);
        }
        if (!this._layer || ![EDITING, PEEKING].includes(what))
            return false;
        const was = this.mode;
        this.end();
        if (was === what)
            return true;
        // Escape, a click beside the widgets or a lost grab ends it.
        const cover = new St.Widget({
            reactive: true, can_focus: true, accessible_name: 'Desktop widgets',
            style: `background-color: rgba(0,0,0,${what === EDITING ? 0.45 : 0.3});`,
        });
        cover.set_no_layout(true);
        cover.set_size(global.screen_width, global.screen_height);
        // Over the dock and the top bar, which would hide a part of it.
        Main.uiGroup.insert_child_above(cover, global.top_window_group);
        const grab = Main.pushModal(cover, {actionMode: Shell.ActionMode.NORMAL});
        if (grab.is_revoked()) {
            Main.popModal(grab);
            cover.destroy();
            return false;
        }
        this._cover = cover;
        this._grab = grab;
        this.mode = what;
        Main.overview.hide();
        this._group.remove_child(this._layer);
        cover.add_child(this._layer);
        this._layer.show();
        const outside = new Clutter.ClickGesture();
        outside.connect('recognize', () => this.end());
        const back = new St.Widget({reactive: true});
        back.set_size(global.screen_width, global.screen_height);
        back.add_action(outside);
        cover.insert_child_below(back, null);
        cover.connect('key-press-event', (_actor, event) => this._modalKey(event));
        cover.opacity = 0;
        cover.ease({opacity: 255, duration: MOVE, mode: Clutter.AnimationMode.EASE_OUT_QUAD});
        if (what === EDITING) {
            for (const frame of this._frames.values())
                frame.setEditing(true);
            this._addGallery();
        }
        this._look();
        cover.grab_key_focus();
        return true;
    }

    // Writes in a note, above all windows.
    write(id) {
        if (this.mode !== PEEKING && !this.show(PEEKING))
            return false;
        this._frames.get(id)?.view?.edit?.();
        return true;
    }

    _modalKey(event) {
        const symbol = event.get_key_symbol();
        if (symbol === Clutter.KEY_Escape) {
            this.end();
            return Clutter.EVENT_STOP;
        }
        const back = symbol === Clutter.KEY_ISO_Left_Tab;
        if (symbol === Clutter.KEY_Tab || back) {
            this._cover.navigate_focus(global.stage.get_key_focus(),
                back ? St.DirectionType.TAB_BACKWARD : St.DirectionType.TAB_FORWARD, true);
            return Clutter.EVENT_STOP;
        }
        return Clutter.EVENT_PROPAGATE;
    }

    end() {
        if (this.mode === '')
            return;
        this.mode = '';
        this._menu?.close(); // Not destroyed: this may be the answer to one of its items.
        for (const frame of this._frames.values()) {
            frame.setEditing(false);
            frame.view?.stop?.();
        }
        Main.popModal(this._grab);
        this._grab = null;
        this._cover.remove_child(this._layer);
        this._group.add_child(this._layer);
        this._cover.destroy();
        this._cover = null;
        this._layer.visible = this._config?.hidden !== true;
        this._seat();
        this._look();
    }

    // The widgets to add, along the bottom of the primary monitor.
    _addGallery() {
        const {colors} = this;
        const monitor = Main.layoutManager.primaryMonitor;
        const panel = box(true, 10, {
            reactive: true,
            style: `background-color: ${colors.canvas}; border: 1px solid ${colors.border};` +
                'border-radius: 18px; padding: 14px; spacing: 10px;',
        });
        const head = box(false, 8, {x_expand: true});
        const title = text('Drag a widget onto the desktop, or click it.', {size: 14, color: colors.text, bold: true});
        title.set({x_expand: true, y_align: Clutter.ActorAlign.CENTER});
        head.add_child(title);
        head.add_child(button({label: 'Settings', colors, size: 13, onClick: () => {
            this.end();
            this.tell({event: 'settings', id: ''}, true);
        }}));
        head.add_child(button({label: 'Done', colors, size: 13, filled: true, onClick: () => this.end()}));
        panel.add_child(head);
        const row = box(false, 12);
        for (const kind of this._kinds.values()) {
            try {
                row.add_child(this._tile(kind));
            } catch (e) {
                console.error(`Daylayer Companion: no preview of ${kind.kind}: ${e.message}`);
            }
        }
        const scroll = new St.ScrollView({
            child: row, x_expand: true, enable_mouse_scrolling: true, overlay_scrollbars: true,
            hscrollbar_policy: St.PolicyType.AUTOMATIC, vscrollbar_policy: St.PolicyType.NEVER,
        });
        // A mouse has only a wheel that goes up and down.
        scroll.connect('scroll-event', (_actor, event) => {
            const by = {[Clutter.ScrollDirection.UP]: -1, [Clutter.ScrollDirection.DOWN]: 1}[
                event.get_scroll_direction()];
            if (!by)
                return Clutter.EVENT_PROPAGATE;
            scroll.hadjustment.value += by * px(120);
            return Clutter.EVENT_STOP;
        });
        panel.add_child(scroll);
        const width = Math.min(monitor.width - px(48), px(1200));
        panel.set_width(width);
        this._cover.add_child(panel);
        const [, height] = panel.get_preferred_height(width);
        panel.set_position(monitor.x + Math.floor((monitor.width - width) / 2),
            monitor.y + monitor.height - height - px(24));
    }

    _tile(kind) {
        const {colors} = this;
        // A calculator is only large.
        const size = kind.sizes.length && !kind.sizes.includes('small') ? kind.sizes[0] : 'small';
        const [width, height] = SIZES[size];
        const scale = PREVIEW * SIZES.small[0] / Math.max(width, height);
        const spec = {
            kind: kind.kind, size,
            settings: Object.fromEntries((kind.fields ?? []).map(({key, value}) => [key, value])),
        };
        Object.assign(spec.settings, kind.example?.settings);
        const view = viewFor({
            id: '', spec, colors, twelve: this.twelve, preview: true,
            act() {}, tell() {}, name() {}, beats() {}, leave() {},
        });
        view.update(kind.example ?? {});
        const isNote = kind.kind === 'note';
        const picture = new St.Bin({
            child: view.actor, width: px(width), height: px(height), reactive: false,
            style: `background-color: ${isNote ? PAPER.lemon : colors.surface}; border-radius: 18px;` +
                `padding: 14px; border: 1px solid ${colors.border};`,
        });
        picture.set_scale(scale, scale);
        picture.set_position(px((160 * PREVIEW - width * scale) / 2), px((160 * PREVIEW - height * scale) / 2));
        Shell.util_set_hidden_from_pick(picture, true); // Its buttons are only a picture here.
        const small = new St.Widget({width: px(160 * PREVIEW), height: px(160 * PREVIEW)});
        small.set_no_layout(true);
        small.add_child(picture);
        this._unfocusable(view.actor);
        const inside = box(true, 6);
        inside.add_child(small);
        inside.add_child(text(kind.name, {size: 12, color: colors.text, align: 'center'}));
        const look = focused => 'padding: 6px; border-radius: 12px;' +
            `border: 2px solid ${focused ? colors.accent : 'transparent'};`;
        const tile = new St.Button({
            can_focus: true, child: inside, style: look(false),
            accessible_name: `Add ${kind.name}. ${kind.description}`,
        });
        tile.connect('key-focus-in', () => {
            tile.style = look(true);
        });
        tile.connect('key-focus-out', () => {
            tile.style = look(false);
        });
        tile.connect('clicked', () => this._add(kind, null));
        this._dragOut(tile, picture, kind);
        return tile;
    }

    _unfocusable(actor) {
        actor.can_focus = false;
        actor.get_children().forEach(child => this._unfocusable(child));
    }

    // Drags a copy of the picture out of the gallery.
    _dragOut(tile, picture, kind) {
        let ghost = null;
        const pan = new Clutter.PanGesture({
            min_n_points: 1, max_n_points: 1, required_button: Clutter.BUTTON_PRIMARY,
        });
        const drop = () => {
            ghost?.destroy();
            ghost = null;
        };
        pan.connect('recognize', () => {
            ghost = new Clutter.Clone({source: picture, opacity: 220});
            this._cover.add_child(ghost);
        });
        pan.connect('pan-update', () => {
            const at = pan.get_centroid_abs();
            ghost?.set_position(at.x - ghost.width / 2, at.y - ghost.height / 2);
        });
        pan.connect('end', () => {
            const [x, y] = ghost ? [ghost.x, ghost.y] : [0, 0];
            const dropped = ghost !== null;
            drop();
            if (dropped) {
                const [width, height] = this._sizeOf({kind: kind.kind, size: kind.sizes[0]});
                this._add(kind, this.fromStage(x, y, {width, height}));
            }
        });
        pan.connect('cancel', drop);
        tile.connect('destroy', drop);
        tile.add_action(pan);
    }

    // Daylayer makes the widget and sends the list again.
    _add(kind, place) {
        this.tell({event: 'add', kind: kind.kind, setup: setupKey(this._places), place});
    }

    // Another sticky note, to write in at once.
    addNote() {
        this._writesNext = true;
        this._add({kind: 'note'}, null);
    }

    // Everything as it was before: when it is turned off, Daylayer ends, or the screen locks.
    clear() {
        this.end();
        this._stop('_beatId');
        this._stop('_askId');
        this._stop('_lookId');
        this._asked = undefined;
        this._beat = '';
        for (const frame of this._frames.values())
            frame.destroy();
        this._frames.clear();
        notesUnanswered();
        this._menu?.destroy();
        this._menu = null;
        this._menus = null;
        if (this._layer) {
            this._injections.restoreMethod(WorkspaceBackground.prototype, '_createWindows');
            for (const from of [global.display, global.window_manager, global.workspace_manager,
                Main.overview, Main.layoutManager, this._desktop])
                from.disconnectObject(this);
            this._layer.destroy();
            this._layer = null;
        }
        this._config = null;
    }
}
