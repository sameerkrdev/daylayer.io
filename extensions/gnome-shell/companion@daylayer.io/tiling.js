// SPDX-License-Identifier: GPL-3.0-or-later
// What Daylayer's tiling needs inside GNOME Shell (ADR 0028): places shown while a window is
// dragged, the layout picker, "What goes here?", neighbours that resize together, a border around
// the window in use, the keyboard mode and the panel of a workspace that opens; and, with
// ADR 0037, the places in GNOME's window menu, the button in the top bar and Super with an arrow.
// Daylayer sends the layouts and settings with SetTiling(); nothing happens before that, and all of
// it ends when Daylayer leaves the bus.
import Atk from 'gi://Atk';
import Clutter from 'gi://Clutter';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import Meta from 'gi://Meta';
import Pango from 'gi://Pango';
import Shell from 'gi://Shell';
import St from 'gi://St';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';

import {
    AT_SIDE, HALVES, QUARTERS, SAME, around, bottom, cardGrid, choosePlace, cornerRadius, inside,
    keepsStrip, near, placeBeside, right, sideNear, stripRect, zoneRect,
} from './geometry.js';
import {Cells} from './grid.js';
import {LayoutsButton} from './layoutsbutton.js';
import {WindowMenuPlaces} from './windowmenu.js';

const TICK_MS = 16;
const EDGE = 16; // How near an edge the pointer must be.
const CORNER = 20;
const STRIP_NEAR = 54; // How near a side its strip comes, if Daylayer does not say.
const SCROLL_NEAR = 40; // How near its end a strip that is too long moves on.
const SCROLL_STEP = 9; // A tick.
const SHARED = 20; // Around the line between two places, where both are meant.
const LOOSE = 10; // Pixels until a press on a title bar is a drag.
const NUMBERS_MS = 400; // Ctrl held this long shows the numbers.
const FADE_IN = 120;
const FADE_OUT = 90;
const BAR_MS = 180;
const TRY_MS = 2000;
const NAME_MS = 1500;
const SETTLE_MS = 200; // For an app to take the last size of a resize.
const PICTURE = {width: 120, height: 68, gap: 12, padding: 16, inRow: 4};
const RADIUS = 12;

const SIDES = {W: 0x1000, E: 0x2000, S: 0x4000, N: 0x8000}; // Bits of Meta.GrabOp.
const OPPOSITE = {W: 'E', E: 'W', N: 'S', S: 'N'};
const KEYBOARD = 0x100; // A move or resize that was started from the window menu.

// GNOME's own keys that move through places if the user wants that; mutter's names for them.
const ARROWS = {
    'toggle-tiled-left': 'left', 'toggle-tiled-right': 'right', 'maximize': 'up',
    'unmaximize': 'down',
};

const DEFAULTS = {
    edges: false, ctrl: false, bar: false, sides: false, fill: false, neighbours: false,
    border: false, events: false, menu: false, button: false, arrows: false, automatic: false,
    near: STRIP_NEAR, holdKey: 'ctrl', gap: 0, gapAtEdges: true, edgeGap: -1, leftAlone: [], layouts: [],
    screens: {}, perDesktop: false, desks: {}, borderWidth: 2, borderRadius: -1, borderColor: '',
    colors: {}, texts: {}, keys: [],
};
const COLORS = {
    accent: '#C2510A', onAccent: '#FFFFFF', surface: '#1A1A1A', canvas: '#121212',
    selected: '#303030', text: '#FFFFFF', muted: '#A5A5A5', border: '#383838',
};

export const plain = ({x, y, width, height}) => ({x, y, width, height});
const edgeOf = {W: r => r.x, E: right, N: r => r.y, S: bottom};
const frameOf = window => plain(window.get_frame_rect());

function rgba(color, opacity) {
    const part = at => parseInt(color.slice(at, at + 2), 16);
    return `rgba(${part(1)}, ${part(3)}, ${part(5)}, ${opacity})`;
}

const px = size => size * St.ThemeContext.get_for_stage(global.stage).scale_factor;

function text(words, {size = 11, color, bold = false} = {}) {
    const label = new St.Label({
        text: words,
        style: `font-size: ${size}pt; color: ${color};${bold ? ' font-weight: bold;' : ''}`,
        y_align: Clutter.ActorAlign.CENTER,
    });
    label.clutter_text.ellipsize = Pango.EllipsizeMode.END;
    return label;
}

export class Tiler {
    // `tell(signal, variant)` reaches Daylayer alone; `windows()` gives the windows last used
    // first, without Daylayer's own.
    constructor({tell, windows}) {
        this._tell = tell;
        this._windows = windows;
        this._config = DEFAULTS;
        this._colors = COLORS;
        this._tiled = new WeakMap(); // {before, placed} by window.
        this._later = new Set();
        this._tick = 0;
        this._drag = null;
        this._resize = null;
        this._zones = null;
        this._strip = null; // At a side of the screen while a window is dragged there.
        this._preview = null;
        this._modal = null;
        this._button = null; // In GNOME's top bar.
        this._menu = new WindowMenuPlaces(this);
        this._arrows = false;
        this._border = null;
        this._panel = null;
        this._name = null;
        this._mutter = new Gio.Settings({schema_id: 'org.gnome.mutter'});
        this._giveEdgesBack(); // GNOME Shell may have crashed while they were ours.
    }

    destroy() {
        this.set({});
        this._show('progress', null);
        this._tiled = null;
        this._mutter = null;
    }

    // Settings from Daylayer; an empty object turns everything off. Others leave what is on the
    // screen, as they also follow from what was just chosen there.
    set(config) {
        if (!config.layouts)
            this._stop();
        this._config = {...DEFAULTS, ...config};
        this._colors = {...COLORS};
        // They go into style sheets.
        for (const [name, color] of Object.entries(this._config.colors)) {
            if (name in COLORS && /^#[0-9a-f]{6}$/i.test(color))
                this._colors[name] = color;
        }
        const {edges, ctrl, bar, neighbours, border, events} = this._config;
        global.display.disconnectObject(this);
        global.workspace_manager.disconnectObject(this);
        Main.layoutManager.disconnectObject(this);
        this._mutter.disconnectObject(this);
        if (edges || ctrl || bar || neighbours || events) {
            global.display.connectObject(
                'grab-op-begin', (_display, window, op) => this._grabbed(window, op),
                'grab-op-end', (_display, window) => this._released(window), this);
        }
        if (edges) {
            this._takeEdges();
            // Another extension that goes away may turn it on again.
            this._mutter.connectObject('changed::edge-tiling', () => this._takeEdges(), this);
        } else {
            this._giveEdgesBack();
        }
        if (events)
            this._watch();
        else
            this._unwatch();
        if (border) {
            global.display.connectObject('notify::focus-window', () => this._follow(),
                'in-fullscreen-changed', () => this._drawBorder(), this);
        }
        this._border?.destroy(); // Its colour may be another one.
        this._border = null;
        this._follow();
        // Each by itself: one that a later GNOME breaks leaves the others alone.
        this._part('window menu', () => this._menu.set(this._config.menu));
        this._part('top bar button', () => this._setButton(this._config.button));
        this._part('arrow keys', () => this._setArrows(this._config.arrows));
    }

    _part(name, run) {
        try {
            run();
        } catch (error) {
            console.warn(`Daylayer companion: ${name}: ${error.message}`);
        }
    }

    _setButton(on) {
        if (!on) {
            this._button?.destroy();
            this._button = null;
        } else {
            this._button ??= new LayoutsButton(this);
            this._button.update();
        }
    }

    // Super with an arrow key, which GNOME has for halves and maximizing.
    _setArrows(on) {
        if (on === this._arrows)
            return;
        this._arrows = on;
        for (const [name, side] of Object.entries(ARROWS)) {
            if (on) {
                Main.wm.setCustomKeybindingHandler(name, Shell.ActionMode.NORMAL,
                    () => this._arrow(side));
            } else {
                Meta.keybindings_set_custom_handler(name, null); // GNOME's own again.
            }
        }
    }

    _arrow(side) {
        const window = global.display.focus_window;
        const layout = window && this.layoutsFor(window.get_monitor())[0];
        if (!layout || !this._usable(window))
            return;
        if (window.is_maximized()) {
            if (side === 'down')
                window.unmaximize();
            if (side === 'up' || side === 'down')
                return;
        }
        const monitor = window.get_monitor();
        const places = layout.zones.map(zone => this._rectOf(zone, monitor));
        const sideways = side === 'left' || side === 'right';
        const first = sideways ? choosePlace(side, places, []) : -1;
        const index = this._isPlaced(window)
            ? placeBeside(places, frameOf(window), side) : first;
        if (index >= 0)
            this._place(window, layout.zones[index], monitor);
        else if (side === 'up')
            window.maximize();
        else if (side === 'down')
            this.restore(window);
    }

    // For the window menu, the button and gestures.

    get texts() {
        return this._config.texts;
    }

    get automatic() {
        return this._config.automatic;
    }

    get colors() {
        return this._colors;
    }

    usable(window) {
        return this._usable(window);
    }

    // What Tiling::run() of Daylayer has under this id.
    ask(id) {
        this._tell('ModeKey', new GLib.Variant('(s)', [id]));
    }

    // Puts `window` into the 'best', 'left' or 'right' place of its screen's layout, and says
    // whether it could.
    toPlace(window, which) {
        const monitor = window.get_monitor();
        const layout = this.layoutsFor(monitor)[0];
        if (!layout || !this._usable(window))
            return false;
        const others = this._here().filter(w => w !== window && w.get_monitor() === monitor);
        const index = choosePlace(which, layout.zones.map(zone => this._rectOf(zone, monitor)),
            others.map(frameOf));
        if (index >= 0)
            this._place(window, layout.zones[index], monitor);
        return index >= 0;
    }

    // Into place `index` of `layout`, and then "What goes here?" as after a drop.
    toLayout(window, layout, index) {
        if (!this._usable(window))
            return;
        const monitor = window.get_monitor();
        this._place(window, layout.zones[index], monitor);
        this.useLayout(layout, monitor);
        if (this._config.fill)
            this._offerRest(layout.zones, [index], monitor, [window], false);
    }

    // For a gesture that goes on: shows where `window` would go, 'left', 'right', 'full' or '',
    // and puts it there.
    showSnap(window, target) {
        const zones = {left: HALVES[0], right: HALVES[1], full: [0, 0, 1, 1]};
        this._setPreview(zones[target] ? this._rectOf(zones[target], window.get_monitor()) : null,
            window);
    }

    snap(window, target) {
        this._setPreview(null);
        if (!this._usable(window))
            return;
        if (target === 'full')
            window.maximize();
        else if (target)
            this._place(window, HALVES[target === 'left' ? 0 : 1], window.get_monitor());
        else if (window.is_maximized())
            window.unmaximize();
        else
            this.restore(window);
    }

    // `what` and its JSON from Daylayer; false when there is nothing to show it for.
    show(what, json) {
        return this._show(what, json ? JSON.parse(json) : null);
    }

    _show(what, details) {
        switch (what) {
        case 'picker':
            return this._pick();
        case 'keys':
            return this._takeKeys();
        case 'grid':
            return this._draw(details ?? {});
        case 'layout':
            return this._try(details);
        case 'progress':
            return this._progress(details);
        default:
            return false;
        }
    }

    // Where `window` was before Daylayer first moved it, or since the user last did.
    remember(window, placed) {
        const frame = frameOf(window);
        const known = this._tiled.get(window);
        const before = known && near(known.placed, frame) ? known.before : frame;
        this._tiled.set(window, {before, placed: plain(placed)});
        this._event('placed', window);
    }

    restore(window) {
        const known = this._tiled.get(window);
        if (!known)
            return false;
        this._tiled.delete(window);
        this._move(window, known.before);
        return true;
    }

    // To desktop `index`, from 0. There may be fewer: GNOME then gets more, one after the other.
    toDesktop(window, index) {
        const manager = global.workspace_manager;
        while (manager.get_n_workspaces() <= index && manager.get_n_workspaces() < 36) {
            if (!manager.append_new_workspace(false, global.get_current_time()))
                return false;
        }
        const desktop = manager.get_workspace_by_index(index);
        if (!desktop)
            return false;
        window.change_workspace(desktop);
        window.unminimize();
        return true;
    }

    // GNOME's own edge tiling. It is off only while ours is on. What it was is in a small file, for
    // when GNOME Shell crashes in between: "default", or "set" when the user had turned it on.
    get _marker() {
        return GLib.build_filenamev([GLib.get_user_state_dir(), 'daylayer', 'edge-tiling']);
    }

    _takeEdges() {
        if (!this._mutter.get_boolean('edge-tiling'))
            return;
        GLib.mkdir_with_parents(GLib.path_get_dirname(this._marker), 0o700);
        // Throws when it cannot be written; GNOME's then stays on.
        GLib.file_set_contents(this._marker,
            this._mutter.get_user_value('edge-tiling') ? 'set' : 'default');
        this._mutter.set_boolean('edge-tiling', false);
        Gio.Settings.sync();
    }

    _giveEdgesBack() {
        if (!GLib.file_test(this._marker, GLib.FileTest.EXISTS))
            return;
        const [, contents] = GLib.file_get_contents(this._marker);
        if (new TextDecoder().decode(contents) === 'set')
            this._mutter.set_boolean('edge-tiling', true);
        else
            this._mutter.reset('edge-tiling');
        Gio.Settings.sync();
        GLib.unlink(this._marker);
    }

    // Ends whatever is on the screen, but the panel of a workspace that opens.
    _stop() {
        this._endDrag();
        this._resize = null;
        this._stopTick();
        this._closeModal();
        this._name?.destroy();
        this._name = null;
        this._preview?.destroy();
        this._preview = null;
        for (const source of this._later)
            GLib.source_remove(source);
        this._later.clear();
    }

    _after(milliseconds, run) {
        const source = GLib.timeout_add(GLib.PRIORITY_DEFAULT, milliseconds, () => {
            this._later.delete(source);
            run();
            return GLib.SOURCE_REMOVE;
        });
        this._later.add(source);
    }

    _startTick(run) {
        this._stopTick();
        this._tick = GLib.timeout_add(GLib.PRIORITY_DEFAULT, TICK_MS, () => {
            run();
            return GLib.SOURCE_CONTINUE;
        });
    }

    _stopTick() {
        if (this._tick)
            GLib.source_remove(this._tick);
        this._tick = 0;
    }

    // Events for Daylayer: a window's id and its app's .desktop file name, never its title.

    _event(what, window) {
        if (!this._config.events)
            return;
        const app = Shell.WindowTracker.get_default().get_window_app(window);
        this._tell('WindowEvent',
            new GLib.Variant('(sus)', [what, window.get_id(), app?.get_id() ?? '']));
    }

    _watch() {
        global.display.connectObject('window-created', (_display, window) => {
            if (window.get_window_type() !== Meta.WindowType.NORMAL)
                return;
            this._watchClosing(window);
            const opened = () => {
                if (this._usable(window))
                    this._event('opened', window);
            };
            // It has its size once its first picture is there.
            const actor = window.get_compositor_private();
            if (actor)
                actor.connectObject('first-frame', opened, this);
            else
                this._after(100, opened);
        }, this);
        Main.layoutManager.connectObject('monitors-changed', () => this._tell('ScreensChanged',
            null), this);
        this._windows().forEach(window => this._watchClosing(window));
    }

    _watchClosing(window) {
        window.disconnectObject(this._closing ??= {});
        window.connectObject('unmanaging', () => this._event('closed', window), this._closing);
    }

    _unwatch() {
        this._windows().forEach(window => window.disconnectObject(this._closing ??= {}));
    }

    // Whether ours may move it.
    _usable(window) {
        return Boolean(window) && window.get_window_type() === Meta.WindowType.NORMAL &&
            window.allows_move() && window.allows_resize() && !window.is_skip_taskbar() &&
            !this._config.leftAlone.includes(
                Shell.WindowTracker.get_default().get_window_app(window)?.get_id());
    }

    // Windows on the desktop shown now that ours may move; those minimised as well if asked for.
    _here(minimized = false) {
        const desktop = global.workspace_manager.get_active_workspace();
        return this._windows().filter(window => window.located_on_workspace(desktop) &&
            (minimized || !window.minimized) && this._usable(window));
    }

    _isPlaced(window) {
        const known = this._tiled.get(window);
        return known && !window.is_maximized() && near(known.placed, frameOf(window));
    }

    _areaOf(monitor) {
        return plain(Main.layoutManager.getWorkAreaForMonitor(monitor));
    }

    _rectOf(zone, monitor) {
        return zoneRect(zone, this._areaOf(monitor), this._config.gap, this._edgeGap());
    }

    // A Daylayer from before 2026-12-28 only says whether the gap is at the edges too.
    _edgeGap() {
        const {gap, gapAtEdges, edgeGap} = this._config;
        return edgeGap >= 0 ? edgeGap : gapAtEdges ? gap : 0;
    }

    _monitorAt(x, y) {
        const found = Main.layoutManager.monitors.findIndex(m => inside(m, x, y));
        return found < 0 ? Main.layoutManager.primaryIndex : found;
    }

    _connectorOf(monitor) {
        const place = Main.layoutManager.monitors[monitor];
        return screens().find(s => s.x === place?.x && s.y === place?.y)?.connector ?? '';
    }

    // The layouts with the one of this screen first, or of this screen and desktop.
    layoutsFor(monitor) {
        const connector = this._connectorOf(monitor);
        const desktop = global.workspace_manager.get_active_workspace_index();
        const chosen = (this._config.perDesktop && this._config.desks[connector]?.[desktop]) ||
            this._config.screens[connector];
        const first = this._config.layouts.find(layout => layout.id === chosen);
        return first
            ? [first, ...this._config.layouts.filter(layout => layout !== first)]
            : this._config.layouts;
    }

    useLayout(layout, monitor) {
        const {perDesktop, desks, screens: known} = this._config;
        if (!layout.id || this.layoutsFor(monitor)[0]?.id === layout.id)
            return;
        const connector = this._connectorOf(monitor);
        if (!perDesktop) {
            known[connector] = layout.id;
            this._tell('LayoutPicked', new GLib.Variant('(ss)', [connector, layout.id]));
            return;
        }
        const desktop = global.workspace_manager.get_active_workspace_index();
        (desks[connector] ??= {})[desktop] = layout.id;
        this._tell('LayoutPickedOn',
            new GLib.Variant('(sis)', [connector, desktop, layout.id]));
    }

    _move(window, rect) {
        if (window.is_fullscreen())
            window.unmake_fullscreen();
        if (window.is_maximized())
            window.unmaximize();
        window.move_resize_frame(true, rect.x, rect.y, rect.width, rect.height);
    }

    _place(window, zone, monitor) {
        const rect = this._rectOf(zone, monitor);
        window.unminimize();
        this.remember(window, rect);
        this._move(window, rect);
    }

    // Dragging a window.

    _grabbed(window, op) {
        const sides = Object.keys(SIDES).filter(side => op & SIDES[side]);
        if (!this._usable(window) || op & KEYBOARD)
            return;
        if (sides.length > 0)
            this._startResize(window, sides);
        else if (op & Meta.GrabOp.MOVING)
            this._startDrag(window);
    }

    _released(window) {
        const drag = this._endDrag();
        const resize = this._resize;
        if (drag && drag.window === window)
            this._drop(drag);
        else if (resize)
            this._endResize();
        if (drag || resize)
            this._event('moved', window);
    }

    _startDrag(window) {
        this._endDrag();
        const [x, y] = global.get_pointer();
        this._drag = {
            window, x, y, start: frameOf(window), loose: false,
            ctrlSince: 0, zones: [], monitor: -1, target: null,
            before: this._isPlaced(window) ? this._tiled.get(window).before : null,
        };
        this._startTick(() => this._dragged());
    }

    _dragged() {
        const drag = this._drag;
        const [x, y, state] = global.get_pointer();
        if (!drag.loose) {
            if (Math.hypot(x - drag.x, y - drag.y) < LOOSE)
                return;
            drag.loose = true;
            this._shrink(drag, x, y);
        }
        const monitor = this._monitorAt(x, y);
        if (monitor !== drag.monitor) {
            drag.monitor = monitor;
            drag.zones = [];
            this._hideZones();
            this._hideStrip();
        }
        const {CONTROL_MASK, MOD1_MASK, SUPER_MASK, BUTTON3_MASK} = Clutter.ModifierType;
        const {ctrl, holdKey} = this._config;
        const held = {alt: MOD1_MASK, super: SUPER_MASK}[holdKey] ?? CONTROL_MASK;
        if (ctrl && state & (held | BUTTON3_MASK)) {
            this._hideStrip();
            this._setPreview(null);
            // With Alt, or Ctrl when Alt shows them: all that the pointer comes over.
            this._overZones(drag, x, y,
                Boolean(state & (held === MOD1_MASK ? CONTROL_MASK : MOD1_MASK)));
            return;
        }
        drag.ctrlSince = 0;
        drag.zones = [];
        this._hideZones();
        drag.target = this._overStrip(drag, x, y) ?? this._overEdges(drag, x, y);
        this._setPreview(drag.target && drag.target.zone
            ? this._rectOf(drag.target.zone, monitor)
            : drag.target && this._areaOf(monitor));
    }

    // A window dragged out of its place gets the size it had before, under the pointer.
    _shrink(drag, x, y) {
        const {before} = drag;
        if (!before)
            return;
        this._tiled.delete(drag.window);
        const frame = frameOf(drag.window);
        const part = Math.min(1, Math.max(0, (x - frame.x) / frame.width));
        drag.window.move_resize_frame(true, Math.round(x - part * before.width),
            Math.round(Math.max(frame.y, y - before.height)), before.width, before.height);
    }

    // With the key or the right button held: the places of this screen's layout.
    _overZones(drag, x, y, more) {
        const layout = this.layoutsFor(drag.monitor)[0];
        if (!layout) {
            drag.target = null;
            return;
        }
        const now = GLib.get_monotonic_time() / 1000;
        drag.ctrlSince ||= now;
        const area = this._areaOf(drag.monitor);
        const hit = layout.zones.map((_zone, index) => index).filter(
            index => inside(zoneRect(layout.zones[index], area, 0, false), x, y, SHARED));
        drag.zones = more ? [...new Set([...drag.zones, ...hit])] : hit;
        drag.target = drag.zones.length > 0 ? {
            zone: around(drag.zones.map(index => layout.zones[index])),
            zones: layout.zones, used: drag.zones, layout,
        } : null;
        this._showZones(layout, drag.monitor, drag.zones, now - drag.ctrlSince > NUMBERS_MS);
    }

    _overEdges(drag, x, y) {
        if (!this._config.edges)
            return null;
        const place = Main.layoutManager.monitors[drag.monitor];
        const left = x - place.x;
        const top = y - place.y;
        const toRight = right(place) - 1 - x;
        const toBottom = bottom(place) - 1 - y;
        const corner = (across, down) => ({zones: QUARTERS, used: [across + 2 * down]});
        const side = index => ({zones: HALVES, used: [index]});
        let found = null;
        if (left < CORNER && top < CORNER)
            found = corner(0, 0);
        else if (toRight < CORNER && top < CORNER)
            found = corner(1, 0);
        else if (left < CORNER && toBottom < CORNER)
            found = corner(0, 1);
        else if (toRight < CORNER && toBottom < CORNER)
            found = corner(1, 1);
        else if (left < EDGE)
            found = side(0);
        else if (toRight < EDGE)
            found = side(1);
        else if (top < EDGE)
            return {maximize: true};
        return found && {...found, zone: found.zones[found.used[0]]};
    }

    _drop(drag) {
        const {window, target, monitor} = drag;
        // Escape ends a drag while the button is still held.
        const cancelled = Boolean(global.get_pointer()[2] & Clutter.ModifierType.BUTTON1_MASK);
        if (!drag.loose || (cancelled ? !drag.before : !target))
            return;
        this._after(0, () => { // GNOME is done with the drag then.
            if (!window.get_compositor_private())
                return; // It closed.
            if (cancelled) { // Back into the place it was in.
                this._tiled.set(window, {before: drag.before, placed: drag.start});
                this._move(window, drag.start);
                return;
            }
            if (target.maximize) {
                window.maximize();
                return;
            }
            this._place(window, target.zone, monitor);
            if (target.layout)
                this.useLayout(target.layout, monitor);
            if (this._config.fill)
                this._offerRest(target.zones, target.used, monitor, [window], false);
        });
    }

    _endDrag() {
        const drag = this._drag;
        this._drag = null;
        if (drag)
            this._stopTick();
        this._hideZones();
        this._hideStrip();
        this._setPreview(null);
        return drag;
    }

    // Pictures of places.

    // The layer lies under the window that is dragged, as GNOME's own preview does.
    _under(actor, window) {
        global.window_group.add_child(actor);
        const above = window?.get_compositor_private();
        if (above?.get_parent() === global.window_group)
            global.window_group.set_child_below_sibling(actor, above);
    }

    _fadeIn(actor, time = FADE_IN) {
        actor.opacity = 0;
        actor.ease({opacity: 255, duration: time, mode: Clutter.AnimationMode.EASE_OUT_QUAD});
    }

    _fadeOut(actor) {
        actor.ease({
            opacity: 0, duration: FADE_OUT, mode: Clutter.AnimationMode.EASE_OUT_QUAD,
            onStopped: () => actor.destroy(),
        });
    }

    _zoneStyle(chosen, radius = RADIUS) {
        const {accent, canvas} = this._colors;
        return chosen
            ? `background-color: ${rgba(accent, 0.4)}; border: 2px solid ${accent};` +
                `border-radius: ${radius}px;`
            : `background-color: ${rgba(canvas, 0.5)}; border: 1px solid rgba(255,255,255,0.4);` +
                `border-radius: ${radius}px;`;
    }

    _showZones(layout, monitor, chosen, numbers) {
        const key = `${layout.id} ${monitor}`;
        if (this._zones?.key !== key) {
            this._hideZones();
            const layer = new St.Widget({reactive: false});
            const boxes = layout.zones.map((zone, index) => {
                const rect = this._rectOf(zone, monitor);
                const number = text(`${index + 1}`, {size: 21, color: '#FFFFFF', bold: true});
                number.opacity = 0;
                const box = new St.Bin({...rect, child: number});
                layer.add_child(box);
                return {box, number, chosen: null};
            });
            this._under(layer, this._drag?.window);
            this._fadeIn(layer);
            this._zones = {key, layer, boxes};
        }
        this._zones.boxes.forEach((entry, index) => {
            const on = chosen.includes(index);
            if (entry.chosen !== on)
                entry.box.style = this._zoneStyle(on);
            entry.chosen = on;
            entry.number.opacity = numbers ? 255 : 0;
        });
    }

    _hideZones() {
        if (this._zones)
            this._fadeOut(this._zones.layer);
        this._zones = null;
    }

    _setPreview(rect, window = this._drag?.window) {
        if (!rect) {
            if (this._preview)
                this._fadeOut(this._preview);
            this._preview = null;
            return;
        }
        if (!this._preview) {
            this._preview = new St.Widget({...rect, reactive: false, style: this._zoneStyle(true)});
            this._preview._at = rect;
            this._under(this._preview, window);
            this._fadeIn(this._preview);
        } else if (!near(this._preview._at, rect, 0)) {
            this._preview._at = rect;
            this._preview.ease({
                ...rect, opacity: 255, duration: FADE_IN, mode: Clutter.AnimationMode.EASE_OUT_QUAD,
            });
        }
    }

    // A small picture of a layout, and where its places are in it. `number` stands above it.
    picture(layout, {chosen = -1, numbers = false, framed = false, size = 1} = {}) {
        const width = Math.round(px(PICTURE.width) * size);
        const height = Math.round(px(PICTURE.height) * size);
        const {accent, onAccent, selected, canvas, border, text: ink} = this._colors;
        const actor = new St.Widget({
            width, height,
            style: `background-color: ${canvas}; border-radius: 10px;` +
                `border: ${framed ? 2 : 1}px solid ${framed ? accent : border};`,
        });
        const margin = px(5);
        const area = {x: margin, y: margin, width: width - 2 * margin, height: height - 2 * margin};
        const cells = layout.zones.map(zone => zoneRect(zone, area, px(3), false));
        const boxes = cells.map((cell, index) => {
            const on = index === chosen;
            const box = new St.Bin({
                ...cell,
                style: `background-color: ${on ? accent : selected}; border-radius: 4px;`,
            });
            if (numbers) {
                box.child = text(`${index + 1}`,
                    {size: 8, color: on ? onAccent : ink, bold: on});
            }
            actor.add_child(box);
            return box;
        });
        return {actor, cells, boxes};
    }

    // The strips that grow out of the sides while a window is dragged there: the layouts at the
    // top, and what fits at the left, the right and the bottom (WRK-101).

    _overStrip(drag, x, y) {
        const {bar, sides, near: by} = this._config;
        const screen = Main.layoutManager.monitors[drag.monitor];
        const side = sideNear(screen, this._areaOf(drag.monitor), x, y,
            px(Math.max(EDGE, Math.min(300, Number(by) || STRIP_NEAR))));
        if (this._strip && !(side === 'top' && this._strip.side === 'top') &&
            !keepsStrip(this._strip.side, this._strip.rect, screen, x, y, px(PICTURE.padding)))
            this._hideStrip();
        if (!this._strip && side && (side === 'top' ? bar : sides))
            this._openStrip(side, drag.monitor, x, y);
        if (!this._strip)
            return null;
        this._scrollStrip(x, y);
        return this._inStrip(x, y);
    }

    _openStrip(side, monitor, x, y) {
        const options = side === 'top'
            ? this.layoutsFor(monitor).map(layout => ({
                layout, zones: layout.zones, offers: layout.zones.map((_zone, index) => index),
            }))
            : AT_SIDE[side];
        if (options.length === 0)
            return;
        const lies = side === 'top' || side === 'bottom';
        const padding = px(PICTURE.padding);
        const gap = px(PICTURE.gap);
        const size = {width: px(PICTURE.width), height: px(PICTURE.height)};
        const step = (lies ? size.width : size.height) + gap;
        const length = options.length * step - gap + 2 * padding;
        const depth = (lies ? size.height : size.width) + 2 * padding;
        // The pointer comes to lie on one of them, not between two.
        const by = options.length % 2 ? 0 : step / 2;
        const rect = stripRect(side, this._areaOf(monitor), length, depth,
            x + (lies ? by : 0), y + (lies ? 0 : by));
        const {surface, border} = this._colors;
        const corners = {
            top: '0 0 18px 18px', bottom: '18px 18px 0 0', left: '0 18px 18px 0',
            right: '18px 0 0 18px',
        };
        const actor = new St.Widget({
            ...rect, reactive: false, clip_to_allocation: true,
            style: `background-color: ${surface}; border: 1px solid ${border};` +
                `border-radius: ${corners[side]};`,
        });
        const content = new St.Widget({reactive: false});
        actor.add_child(content);
        const cells = [];
        options.forEach(({layout = null, zones, offers}, index) => {
            const picture = this.picture({zones});
            const at = {
                x: padding + (lies ? index * step : 0), y: padding + (lies ? 0 : index * step),
            };
            picture.actor.set_position(at.x, at.y);
            content.add_child(picture.actor);
            picture.boxes.forEach((box, zone) => {
                if (!offers.includes(zone)) {
                    box.opacity = 90; // It belongs to another side.
                    return;
                }
                const cell = picture.cells[zone];
                cells.push({
                    box, rect: {...cell, x: at.x + cell.x, y: at.y + cell.y},
                    target: {zone: zones[zone], zones, used: [zone], layout},
                });
            });
        });
        Main.uiGroup.add_child(actor);
        const from = {top: [0, -depth], bottom: [0, depth], left: [-depth, 0], right: [depth, 0]};
        [actor.translation_x, actor.translation_y] = from[side];
        actor.ease({
            translation_x: 0, translation_y: 0, duration: BAR_MS,
            mode: Clutter.AnimationMode.EASE_OUT_QUAD,
        });
        this._strip = {
            side, rect, actor, content, cells, lies, offset: 0, lit: null,
            most: Math.max(0, length - (lies ? rect.width : rect.height)),
        };
    }

    // A strip with more than fits moves on while the pointer is near its end.
    _scrollStrip(x, y) {
        const {rect, content, lies, most} = this._strip;
        if (most === 0 || !inside(rect, x, y))
            return;
        const at = lies ? x - rect.x : y - rect.y;
        const length = lies ? rect.width : rect.height;
        let by = 0;
        if (at < px(SCROLL_NEAR))
            by = -px(SCROLL_STEP);
        else if (at > length - px(SCROLL_NEAR))
            by = px(SCROLL_STEP);
        this._strip.offset = Math.max(0, Math.min(most, this._strip.offset + by));
        content.set_position(lies ? -this._strip.offset : 0, lies ? 0 : -this._strip.offset);
    }

    // The place in the strip under the pointer, which is lit.
    _inStrip(x, y) {
        const {rect, cells, lies, offset, lit} = this._strip;
        const [left, top] = [x - rect.x + (lies ? offset : 0), y - rect.y + (lies ? 0 : offset)];
        const found = cells.find(cell => inside(cell.rect, left, top, px(2))) ?? null;
        if (found !== lit) {
            const style = color => `background-color: ${color}; border-radius: 4px;`;
            if (lit)
                lit.box.style = style(this._colors.selected);
            if (found)
                found.box.style = style(this._colors.accent);
            this._strip.lit = found;
        }
        return found?.target ?? null;
    }

    _hideStrip() {
        if (this._strip)
            this._fadeOut(this._strip.actor);
        this._strip = null;
    }

    // Things that take the keyboard until they are done.

    // A layer over the screens that has the keyboard. `onKey` gets the key and whether Shift and
    // Ctrl are held; a click beside what is on the layer closes it.
    _openModal(onKey) {
        this._closeModal();
        const layer = new St.Widget({
            reactive: true, can_focus: true, width: global.stage.width, height: global.stage.height,
        });
        Main.uiGroup.add_child(layer);
        const grab = Main.pushModal(layer, {actionMode: Shell.ActionMode.POPUP});
        if (grab.is_revoked()) {
            Main.popModal(grab);
            layer.destroy();
            return null;
        }
        layer.connect('key-press-event', (_actor, event) => {
            const symbol = event.get_key_symbol();
            const state = event.get_state();
            if (symbol === Clutter.KEY_Escape) {
                this._closeModal();
            } else {
                onKey(symbol, Boolean(state & Clutter.ModifierType.SHIFT_MASK),
                    Boolean(state & Clutter.ModifierType.CONTROL_MASK));
            }
            return Clutter.EVENT_STOP;
        });
        layer.connect('button-press-event', () => {
            this._closeModal();
            return Clutter.EVENT_STOP;
        });
        layer.grab_key_focus();
        this._modal = {layer, grab};
        return layer;
    }

    _closeModal() {
        const modal = this._modal;
        this._modal = null;
        if (!modal)
            return;
        Main.popModal(modal.grab);
        modal.layer.destroy();
    }

    _panelStyle(padding = 16) {
        const {surface, border} = this._colors;
        return `background-color: ${surface}; border: 1px solid ${border}; border-radius: 18px;` +
            `padding: ${padding}px;`;
    }

    _center(actor, monitor) {
        const area = this._areaOf(monitor);
        const [, , width, height] = actor.get_preferred_size();
        actor.set_position(Math.round(area.x + (area.width - width) / 2),
            Math.round(area.y + (area.height - height) / 2));
    }

    // The layout picker (WRK-070): a digit or the arrows choose a layout, a second digit or the
    // arrows its place.
    _pick() {
        const window = this._windows().find(w => !w.minimized && w.showing_on_its_workspace());
        if (!this._usable(window) || this._config.layouts.length === 0)
            return false;
        const monitor = window.get_monitor();
        const layouts = this.layoutsFor(monitor);
        const inRow = PICTURE.inRow;
        let layout = 0;
        let zone = -1; // None yet: the keys choose the layout.
        let panel = null;
        const place = (chosen, index) => {
            this._closeModal();
            if (!window.get_compositor_private())
                return; // It closed meanwhile.
            this._place(window, chosen.zones[index], monitor);
            this.useLayout(chosen, monitor);
            this._offerRest(chosen.zones, [index], monitor, [window], true);
        };
        const draw = () => {
            panel?.destroy();
            panel = new St.BoxLayout({
                orientation: Clutter.Orientation.VERTICAL, reactive: true,
                style: `${this._panelStyle()} spacing: ${PICTURE.gap}px;`,
            });
            panel.connect('button-press-event', () => Clutter.EVENT_STOP);
            for (let start = 0; start < layouts.length; start += inRow) {
                const row = new St.BoxLayout({style: `spacing: ${PICTURE.gap}px;`});
                layouts.slice(start, start + inRow).forEach((one, offset) => {
                    const index = start + offset;
                    const on = index === layout;
                    const picture = this.picture(one,
                        {chosen: on ? zone : -1, numbers: on && zone >= 0, framed: on});
                    picture.boxes.forEach((box, cell) => {
                        box.reactive = true;
                        box.connect('button-release-event', () => {
                            place(one, cell);
                            return Clutter.EVENT_STOP;
                        });
                    });
                    const column = new St.BoxLayout({
                        orientation: Clutter.Orientation.VERTICAL, style: 'spacing: 4px;',
                        accessible_name: `${index + 1}: ${one.name}`,
                    });
                    column.add_child(picture.actor);
                    const caption = text(`${index + 1}  ${one.name}`,
                        {size: 9, color: on ? this._colors.text : this._colors.muted});
                    caption.width = px(PICTURE.width);
                    column.add_child(caption);
                    row.add_child(column);
                });
                panel.add_child(row);
            }
            this._modal.layer.add_child(panel);
            this._center(panel, monitor);
        };
        const layer = this._openModal(symbol => {
            const digit = symbol >= Clutter.KEY_KP_1 && symbol <= Clutter.KEY_KP_9
                ? symbol - Clutter.KEY_KP_0 : symbol - Clutter.KEY_0;
            const choosing = zone < 0;
            const count = choosing ? layouts.length : layouts[layout].zones.length;
            const step = {
                [Clutter.KEY_Left]: -1, [Clutter.KEY_Right]: 1,
                [Clutter.KEY_Up]: choosing ? -inRow : -1, [Clutter.KEY_Down]: choosing ? inRow : 1,
            }[symbol];
            if (digit >= 1 && digit <= Math.min(9, count)) {
                if (!choosing) {
                    place(layouts[layout], digit - 1);
                    return;
                }
                layout = digit - 1;
                zone = 0;
            } else if (symbol === Clutter.KEY_Return || symbol === Clutter.KEY_KP_Enter) {
                if (!choosing) {
                    place(layouts[layout], zone);
                    return;
                }
                zone = 0;
            } else if (symbol === Clutter.KEY_BackSpace) {
                zone = -1;
            } else if (step) {
                const now = choosing ? layout : zone;
                const next = now + step >= 0 && now + step < count ? now + step : now;
                if (choosing)
                    layout = next;
                else
                    zone = next;
            } else {
                return;
            }
            draw();
        });
        if (!layer)
            return false;
        draw();
        return true;
    }

    // "What goes here?" (WRK-071): the other windows, for each place that is still free.
    _offerRest(zones, used, monitor, placed, always) {
        const others = this._here(true).filter(window => !placed.includes(window));
        const taken = zones.map((zone, index) => used.includes(index) ||
            others.some(window => !window.minimized && !window.is_maximized() &&
                near(frameOf(window), this._rectOf(zone, monitor))));
        const free = taken.indexOf(false);
        const choices = others.filter(window => window.minimized || !zones.some(
            zone => near(frameOf(window), this._rectOf(zone, monitor))));
        if (free < 0)
            return;
        if (choices.length === 0) {
            if (always && placed.length === 1)
                this._say(this._config.texts.none ?? '', monitor);
            return;
        }
        const next = window => {
            this._closeModal();
            if (!window.get_compositor_private())
                return; // It closed meanwhile.
            this._place(window, zones[free], monitor);
            this._offerRest(zones, [...used, free], monitor, [...placed, window], always);
        };
        this._chooseWindow(choices, this._rectOf(zones[free], monitor), next);
    }

    // Live pictures of the windows, in the place itself (WRK-103).
    _chooseWindow(choices, rect, done) {
        const {text: ink, selected, accent, surface} = this._colors;
        const gap = px(12);
        const padding = px(16);
        const width = Math.max(1, rect.width - 2 * padding - px(8)); // Less the scroll bar.
        const {inRow, card} = cardGrid(choices.length, width,
            {least: px(180), most: px(320), gap});
        const height = Math.round(card * 0.6);
        const step = height + px(30) + gap;
        const cards = [];
        let chosen = 0;
        let scroll = null;
        const mark = index => {
            chosen = (index + cards.length) % cards.length;
            cards.forEach((one, at) => {
                one.style = 'padding: 4px; border-radius: 12px; border: 2px solid ' +
                    `${at === chosen ? accent : 'transparent'};` +
                    `background-color: ${at === chosen ? selected : 'transparent'};`;
            });
            const at = Math.floor(chosen / inRow) * step;
            const adjustment = scroll.vadjustment;
            if (at < adjustment.value)
                adjustment.value = at;
            else if (at + step > adjustment.value + adjustment.page_size)
                adjustment.value = at + step - adjustment.page_size;
        };
        const layer = this._openModal((symbol, shift) => {
            const by = {
                [Clutter.KEY_Right]: 1, [Clutter.KEY_Left]: -1, [Clutter.KEY_Down]: inRow,
                [Clutter.KEY_Up]: -inRow, [Clutter.KEY_Tab]: shift ? -1 : 1,
                [Clutter.KEY_ISO_Left_Tab]: -1,
            }[symbol];
            if (symbol === Clutter.KEY_Return || symbol === Clutter.KEY_KP_Enter)
                done(choices[chosen]);
            else if (by && (Math.abs(by) === 1 || (chosen + by >= 0 && chosen + by < cards.length)))
                mark(chosen + by);
        });
        if (!layer)
            return;
        const panel = new St.BoxLayout({
            ...rect, orientation: Clutter.Orientation.VERTICAL, reactive: true,
            style: `background-color: ${rgba(surface, 0.94)}; border: 2px solid ${accent};` +
                `border-radius: ${RADIUS}px; padding: 14px; spacing: 10px;`,
        });
        panel.connect('button-press-event', () => Clutter.EVENT_STOP);
        panel.add_child(text(this._config.texts.fill ?? '', {size: 11, color: ink, bold: true}));
        const list = new St.BoxLayout({
            orientation: Clutter.Orientation.VERTICAL, style: `spacing: ${gap}px;`,
        });
        let row = null;
        choices.forEach((window, index) => {
            if (index % inRow === 0) {
                row = new St.BoxLayout({style: `spacing: ${gap}px;`});
                list.add_child(row);
            }
            const one = this._windowCard(window, card, height);
            one.connect('button-release-event', () => {
                done(window);
                return Clutter.EVENT_STOP;
            });
            one.connect('motion-event', () => {
                if (chosen !== index)
                    mark(index);
                return Clutter.EVENT_PROPAGATE;
            });
            row.add_child(one);
            cards.push(one);
        });
        scroll = new St.ScrollView({
            child: list, y_expand: true, x_expand: true,
            hscrollbar_policy: St.PolicyType.NEVER, vscrollbar_policy: St.PolicyType.AUTOMATIC,
        });
        panel.add_child(scroll);
        layer.add_child(panel);
        mark(0);
        this._fadeIn(layer);
    }

    // A window's own picture, which goes on moving, with its icon and title under it.
    _windowCard(window, width, height) {
        const title = window.get_title() ?? '';
        const app = Shell.WindowTracker.get_default().get_window_app(window);
        const one = new St.BoxLayout({
            orientation: Clutter.Orientation.VERTICAL, reactive: true, accessible_name: title,
            width, height: height + px(30),
        });
        const actor = window.get_compositor_private();
        const [actorWidth, actorHeight] = actor.get_size();
        const scale = Math.min(1, (width - px(12)) / Math.max(1, actorWidth),
            (height - px(8)) / Math.max(1, actorHeight));
        one.add_child(new St.Bin({
            height: height - px(8), x_expand: true,
            child: new Clutter.Clone({
                source: actor, width: actorWidth * scale, height: actorHeight * scale,
                x_align: Clutter.ActorAlign.CENTER, y_align: Clutter.ActorAlign.CENTER,
            }),
        }));
        const words = new St.BoxLayout({style: 'spacing: 8px; padding: 2px 4px;'});
        const icon = app?.create_icon_texture(18);
        if (icon)
            words.add_child(icon);
        const name = text(title || app?.get_name() || '', {size: 9, color: this._colors.text});
        name.x_expand = true;
        words.add_child(name);
        one.add_child(words);
        return one;
    }

    // The free grid (WRK-090): a press on one cell and a drag to another put the window there, or
    // the arrows, Shift and the arrows, and Enter. {columns, rows, title, hint} from Daylayer.
    _draw({columns = 12, rows = 8, title = '', hint = ''}) {
        const window = this._windows().find(w => !w.minimized && w.showing_on_its_workspace());
        if (!this._usable(window))
            return false;
        const cells = new Cells(Math.max(1, Math.min(24, Math.trunc(columns) || 12)),
            Math.max(1, Math.min(16, Math.trunc(rows) || 8)));
        const monitor = window.get_monitor();
        const area = this._areaOf(monitor);
        const frame = frameOf(window);
        cells.around([(frame.x - area.x) / area.width, (frame.y - area.y) / area.height,
            frame.width / area.width, frame.height / area.height]);

        const arrows = new Map([[Clutter.KEY_Left, [-1, 0]], [Clutter.KEY_Right, [1, 0]],
            [Clutter.KEY_Up, [0, -1]], [Clutter.KEY_Down, [0, 1]]]);
        const place = () => {
            const zone = cells.zone();
            this._closeModal();
            this._place(window, zone, monitor);
        };
        let mark = () => {};
        const layer = this._openModal((symbol, shift) => {
            if (symbol === Clutter.KEY_Return || symbol === Clutter.KEY_KP_Enter) {
                place();
            } else if (arrows.has(symbol)) {
                cells.move(...arrows.get(symbol), shift);
                mark();
            }
        });
        if (!layer)
            return false;
        // The window may close while the grid is open.
        const closing = window.connect('unmanaging', () => this._closeModal());
        layer.connect('destroy', () => window.disconnect(closing));

        const {accent, selected, text: ink, muted} = this._colors;
        const side = px(34);
        const gap = px(4);
        const preview = new St.Widget({...this._rectOf(cells.zone(), monitor),
            reactive: false, style: this._zoneStyle(true)});
        layer.add_child(preview);
        const panel = new St.BoxLayout({
            orientation: Clutter.Orientation.VERTICAL, reactive: true,
            accessible_role: Atk.Role.DIALOG, accessible_name: `${title}. ${hint}`,
            style: `${this._panelStyle()} spacing: 10px;`,
        });
        panel.connect('button-press-event', () => Clutter.EVENT_STOP); // Beside the cells.
        const size = text('', {size: 10, color: muted});
        const head = new St.BoxLayout({style: 'spacing: 16px;'});
        head.add_child(text(title, {color: ink, bold: true}));
        head.add_child(size);
        panel.add_child(head);
        const board = new St.Widget({
            reactive: true, width: cells.columns * (side + gap) - gap,
            height: cells.rows * (side + gap) - gap,
        });
        const boxes = [];
        for (let row = 0; row < cells.rows; row++) {
            for (let column = 0; column < cells.columns; column++) {
                const box = new St.Widget({
                    x: column * (side + gap), y: row * (side + gap), width: side, height: side,
                });
                board.add_child(box);
                boxes.push({box, column, row, on: null});
            }
        }
        panel.add_child(board);
        panel.add_child(text(hint, {size: 9, color: muted}));
        layer.add_child(panel);
        this._center(panel, monitor);

        mark = () => {
            for (const entry of boxes) {
                const on = cells.has(entry.column, entry.row);
                if (entry.on !== on) {
                    entry.box.style =
                        `background-color: ${on ? accent : selected}; border-radius: 5px;`;
                }
                entry.on = on;
            }
            const [left, top, last, low] = cells.box();
            size.text = `${last - left + 1} × ${low - top + 1}`;
            const rect = this._rectOf(cells.zone(), monitor);
            preview.set_position(rect.x, rect.y);
            preview.set_size(rect.width, rect.height);
        };
        const cellAt = event => {
            const [x, y] = event.get_coords();
            const [left, top] = board.get_transformed_position();
            return [Math.floor((x - left) / (side + gap)), Math.floor((y - top) / (side + gap))];
        };
        let drawing = false;
        board.connect('button-press-event', (_actor, event) => {
            drawing = true;
            cells.start(cellAt(event));
            mark();
            return Clutter.EVENT_STOP;
        });
        // On the layer, as the pointer may leave the cells while the button is down.
        layer.connect('motion-event', (_actor, event) => {
            if (drawing) {
                cells.stretch(cellAt(event));
                mark();
            }
            return Clutter.EVENT_STOP;
        });
        layer.connect('button-release-event', () => {
            if (drawing)
                place();
            return Clutter.EVENT_STOP;
        });
        mark();
        this._fadeIn(layer);
        return true;
    }

    // The keyboard mode (WRK-076): `keys` from Daylayer, [{key, shown, text, id}], until Escape.
    _takeKeys() {
        const {keys, texts} = this._config;
        if (keys.length === 0)
            return false;
        const known = keys.map(({key, id}) => {
            const parts = key.split('+');
            return {
                id, symbol: Clutter[`KEY_${parts.pop()}`],
                shift: parts.includes('Shift'), ctrl: parts.includes('Ctrl'),
            };
        });
        const layer = this._openModal((symbol, shift, ctrl) => {
            const small = symbol >= Clutter.KEY_A && symbol <= Clutter.KEY_Z ? symbol + 32 : symbol;
            // Shift may only be there to type the sign, as for "+".
            const named = small !== symbol || (symbol >= Clutter.KEY_a && symbol <= Clutter.KEY_z) ||
                (symbol >= Clutter.KEY_Left && symbol <= Clutter.KEY_Down);
            const found = known.find(one => one.symbol === small && one.ctrl === ctrl &&
                (one.shift === shift || !named));
            if (found?.id)
                this._tell('ModeKey', new GLib.Variant('(s)', [found.id]));
        });
        if (!layer)
            return false;
        const {text: ink, muted} = this._colors;
        const panel = new St.BoxLayout({
            orientation: Clutter.Orientation.VERTICAL, reactive: true,
            style: `${this._panelStyle()} spacing: 6px;`,
        });
        panel.add_child(text(texts.keys ?? '', {color: ink, bold: true}));
        const shown = new Set();
        for (const {shown: name, text: words} of keys) {
            if (!words || shown.has(name))
                continue;
            shown.add(name);
            const row = new St.BoxLayout({style: 'spacing: 16px;'});
            const label = text(name, {size: 10, color: ink, bold: true});
            label.width = px(120);
            row.add_child(label);
            row.add_child(text(words, {size: 10, color: muted}));
            panel.add_child(row);
        }
        layer.add_child(panel);
        const area = this._areaOf(this._monitorAt(...global.get_pointer()));
        const [, , width, height] = panel.get_preferred_size();
        // In a corner, to leave the windows in sight.
        panel.set_position(right(area) - width - px(16), bottom(area) - height - px(16));
        this._fadeIn(layer);
        return true;
    }

    // "Try it" in the layout editor: {connector, name, zones}.
    _try(details) {
        if (!details)
            return false;
        const monitor = Main.layoutManager.monitors.findIndex(
            (_monitor, index) => this._connectorOf(index) === details.connector);
        this._showZones({id: ' ', zones: details.zones}, Math.max(0, monitor), [], true);
        this._zones.key = ''; // The next one may have the same places on another screen.
        global.window_group.set_child_above_sibling(this._zones.layer, null);
        this._say(details.name, Math.max(0, monitor));
        this._after(TRY_MS, () => this._hideZones());
        return true;
    }

    // A few words at the top of a screen, for a moment.
    _say(words, monitor) {
        this._name?.destroy();
        this._name = null;
        if (!words)
            return;
        const area = this._areaOf(monitor);
        const label = text(words, {size: 18, color: this._colors.text});
        label.style += `background-color: ${this._colors.surface}; border-radius: 10px;` +
            'padding: 12px;';
        Main.uiGroup.add_child(label);
        const [, , width] = label.get_preferred_size();
        label.set_position(Math.round(area.x + (area.width - width) / 2), area.y + px(24));
        this._fadeIn(label);
        this._name = label;
        this._after(NAME_MS, () => {
            if (this._name === label) {
                this._name = null;
                this._fadeOut(label);
            }
        });
    }

    // How a workspace is getting on (WRK-016): {title, close, connector, rows: [{icon, name, text,
    // state}]}, where state is wait, busy, good or bad. Nothing takes the panel away.
    _progress(details) {
        this._panel?.destroy();
        this._panel = null;
        if (!details)
            return true;
        const {text: ink, muted} = this._colors;
        const panel = new St.BoxLayout({
            orientation: Clutter.Orientation.VERTICAL, reactive: true, width: px(360),
            style: this._panelStyle(12),
        });
        const head = new St.BoxLayout({style: 'spacing: 8px; padding-bottom: 6px;'});
        const title = text(details.title, {color: ink, bold: true});
        title.x_expand = true;
        head.add_child(title);
        const close = new St.Button({
            reactive: true, can_focus: true, accessible_name: details.close,
            child: new St.Icon({icon_name: 'window-close-symbolic', icon_size: 16}),
            style: `color: ${muted};`,
        });
        close.connect('clicked', () => this._progress(null));
        head.add_child(close);
        panel.add_child(head);
        const symbols = {
            wait: 'content-loading-symbolic', busy: 'view-refresh-symbolic',
            good: 'object-select-symbolic', bad: 'dialog-warning-symbolic',
        };
        for (const row of details.rows) {
            const line = new St.BoxLayout({height: px(38), style: 'spacing: 10px;'});
            line.add_child(new St.Icon({
                gicon: Gio.icon_new_for_string(row.icon || 'application-x-executable'),
                icon_size: 20,
            }));
            const name = text(row.name, {color: ink});
            name.x_expand = true;
            line.add_child(name);
            line.add_child(text(row.text, {size: 9, color: muted}));
            line.add_child(new St.Icon({
                icon_name: symbols[row.state] ?? symbols.wait, icon_size: 16,
                style: `color: ${row.state === 'bad' ? ink : muted};`,
            }));
            panel.add_child(line);
        }
        Main.layoutManager.addTopChrome(panel);
        const monitors = Main.layoutManager.monitors;
        const found = monitors.findIndex(
            (_monitor, index) => this._connectorOf(index) === details.connector);
        const area = this._areaOf(found < 0 ? Main.layoutManager.primaryIndex : found);
        const [, , , height] = panel.get_preferred_size();
        panel.set_position(right(area) - px(360 + 16), bottom(area) - height - px(16));
        this._panel = panel;
        return true;
    }

    // Neighbours that resize together (WRK-072).

    // The windows on both sides of the line that is `side` of `window`, each with the side it has
    // there: those that touch it, those that touch them, and so on.
    _onLine(window, side) {
        const monitor = window.get_monitor();
        const rest = this._here().filter(w => w !== window && w.get_monitor() === monitor &&
            this._isPlaced(w)).map(w => ({window: w, start: frameOf(w)}));
        const line = [{window, side, start: frameOf(window)}];
        const across = side === 'E' || side === 'W';
        const overlap = (a, b) => across
            ? Math.min(bottom(a), bottom(b)) - Math.max(a.y, b.y)
            : Math.min(right(a), right(b)) - Math.max(a.x, b.x);
        for (const member of line) { // It grows while it is read.
            const other = OPPOSITE[member.side];
            for (const candidate of rest) {
                if (candidate.side || overlap(member.start, candidate.start) <= SAME ||
                    Math.abs(edgeOf[member.side](member.start) - edgeOf[other](candidate.start)) >
                        this._config.gap + SAME)
                    continue;
                candidate.side = other;
                line.push(candidate);
            }
        }
        return line;
    }

    _startResize(window, sides) {
        if (!this._config.neighbours || !this._isPlaced(window))
            return;
        const lines = sides.map(side => this._onLine(window, side)).filter(line => line.length > 1);
        if (lines.length === 0)
            return;
        this._resize = {window, lines};
        this._startTick(() => this._resized(false));
    }

    // Moves the line by `by` for one member of it.
    _shifted({side, start}, by) {
        const rect = {...start};
        if (side === 'E')
            rect.width += by;
        else if (side === 'S')
            rect.height += by;
        else if (side === 'W')
            [rect.x, rect.width] = [rect.x + by, rect.width - by];
        else
            [rect.y, rect.height] = [rect.y + by, rect.height - by];
        return rect;
    }

    _resized(last) {
        const {window, lines} = this._resize;
        const now = frameOf(window);
        const rects = new Map([[window, now]]);
        for (const line of lines) {
            const {side, start} = line[0];
            let by = edgeOf[side](now) - edgeOf[side](start);
            // No further than each app allows.
            for (const member of line) {
                const across = member.side === 'E' || member.side === 'W';
                const [, width, height] = member.window.get_min_size();
                const least = Math.max(px(80), across ? width : height);
                const room = (across ? member.start.width : member.start.height) - least;
                if (member.side === 'E' || member.side === 'S')
                    by = Math.max(by, -room);
                else
                    by = Math.min(by, room);
            }
            for (const member of last ? line : line.slice(1)) {
                // A corner moves two lines, and a window may be on both.
                const start0 = rects.get(member.window) ?? member.start;
                const moved = this._shifted(member, by);
                const across = member.side === 'E' || member.side === 'W';
                rects.set(member.window, across
                    ? {...start0, x: moved.x, width: moved.width}
                    : {...start0, y: moved.y, height: moved.height});
            }
        }
        for (const [member, rect] of rects) {
            if (member === window && !last)
                continue;
            if (!near(frameOf(member), rect, 0))
                member.move_resize_frame(true, rect.x, rect.y, rect.width, rect.height);
            const known = this._tiled.get(member);
            if (known)
                known.placed = rect;
        }
    }

    _endResize() {
        this._stopTick();
        const resize = this._resize;
        this._after(SETTLE_MS, () => {
            if (this._resize !== resize || !resize.window.get_compositor_private())
                return;
            this._resized(true);
            this._resize = null;
        });
    }

    // A border around the window in use (WRK-012).

    _follow() {
        this._framed?.disconnectObject(this);
        this._framed = this._config.border ? global.display.focus_window : null;
        this._framed?.connectObject(
            'position-changed', () => this._drawBorder(),
            'size-changed', () => this._drawBorder(),
            'workspace-changed', () => this._drawBorder(),
            'unmanaging', () => {
                this._framed = null;
                this._drawBorder();
            }, this);
        this._drawBorder();
    }

    _drawBorder() {
        const window = this._framed;
        const show = window && window.get_window_type() === Meta.WindowType.NORMAL &&
            !window.is_maximized() && !window.is_fullscreen();
        if (!show) {
            this._border?.destroy();
            this._border = null;
            return;
        }
        const {borderWidth, borderRadius, borderColor} = this._config;
        const width = Math.max(1, Math.min(12, Math.trunc(borderWidth) || 2));
        const color = /^#[0-9a-f]{6}$/i.test(borderColor) ? borderColor : this._colors.accent;
        const frame = frameOf(window);
        const radius = Math.min(40, cornerRadius(borderRadius, frame, window.get_buffer_rect()));
        if (!this._border) {
            this._border = new St.Widget({reactive: false});
            global.window_group.add_child(this._border);
        }
        this._border.style = `border: ${width}px solid ${color};` +
            `border-radius: ${radius > 0 ? radius + width : 0}px;`;
        const by = px(width);
        this._border.set_position(frame.x - by, frame.y - by);
        this._border.set_size(frame.width + 2 * by, frame.height + 2 * by);
        const actor = window.get_compositor_private();
        if (actor?.get_parent() === global.window_group)
            global.window_group.set_child_above_sibling(this._border, actor);
    }
}

// Each screen's place with what tells one monitor from another.
export function screens() {
    const list = global.backend.get_monitor_manager().get_logical_monitors();
    return list.map(logical => {
        const monitor = logical.get_monitors()[0];
        const place = Main.layoutManager.monitors[logical.get_number()];
        return {
            x: place?.x ?? 0, y: place?.y ?? 0,
            connector: monitor?.get_connector() ?? '',
            maker: monitor?.get_vendor() ?? '',
            model: monitor?.get_product() ?? '',
            serial: monitor?.get_serial() ?? '',
        };
    });
}
