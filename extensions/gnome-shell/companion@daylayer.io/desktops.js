// SPDX-License-Identifier: GPL-3.0-or-later
// Desktops by mouse (ADR 0037): one above the other, hot corners, scrolling on the top bar or at
// an edge, a sign with the desktop's name, and GNOME's overview as overviewparts.js changes it.
// Everything is undone by set({}), and none of it is stored, so a crash leaves GNOME as it was.
import Clutter from 'gi://Clutter';
import Meta from 'gi://Meta';
import Shell from 'gi://Shell';
import St from 'gi://St';

import {PressureBarrier} from 'resource:///org/gnome/shell/ui/layout.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';

import {bottomIsFree, cornerIsFree} from './geometry.js';
import {DesktopNames, OverviewParts} from './overviewparts.js';

const CORNERS = ['top-left', 'top-right', 'bottom-left', 'bottom-right'];
const PRESSURE = 100; // Pixels and milliseconds, as GNOME's own corner.
const PRESSURE_MS = 1000;
const CORNER = 32;
const SIGN_MS = 700;
const FADE_MS = 150;

const DEFAULTS = {
    vertical: false, scrollBar: false, scrollEdge: '', sign: false, corners: {}, strip: 'gnome',
    stripSize: 12, stripNames: true, dash: 'gnome', colors: {}, texts: {},
};
const COLORS = {accent: '#C2510A', surface: '#1A1A1A', text: '#FFFFFF'};
const SIDEWAYS = [
    'switch-to-workspace-left', 'switch-to-workspace-right', 'move-to-workspace-left',
    'move-to-workspace-right',
];

const px = size => size * St.ThemeContext.get_for_stage(global.stage).scale_factor;

export class Desktops {
    constructor(actions) {
        this._actions = actions;
        this._names = new DesktopNames();
        this._overview = new OverviewParts(this._names);
        this._config = DEFAULTS;
        this._vertical = false;
        this._barriers = []; // {pressure, barriers}
        this._gnomeCorner = true; // Whether GNOME's own corner is there.
        this._edge = null;
        this._sign = null;
    }

    destroy() {
        this.set({});
        this._names = null;
    }

    // Settings from Daylayer; an empty object gives GNOME's own ways back.
    set(config) {
        this._config = {...DEFAULTS, ...config};
        this._colors = {...COLORS};
        for (const [name, color] of Object.entries(this._config.colors)) {
            if (name in COLORS && /^#[0-9a-f]{6}$/i.test(color))
                this._colors[name] = color; // They go into style sheets.
        }
        // Each by itself: one that a later GNOME breaks leaves the others alone.
        this._part('direction', () => this._setVertical(this._config.vertical));
        this._part('corners', () => this._setCorners());
        this._part('scrolling', () => this._setScrolling());
        this._part('sign', () => this._setSign(this._config.sign));
        this._part('overview', () => {
            const {strip, stripSize, stripNames, dash, texts} = this._config;
            this._overview.set({strip, stripSize, stripNames, dash, texts, colors: this._colors});
        });
        Main.layoutManager.disconnectObject(this);
        if (Object.keys(config).length > 0) {
            Main.layoutManager.connectObject(
                'monitors-changed', () => this._part('screens', () => {
                    this._setCorners();
                    this._setScrolling();
                }),
                'hot-corners-changed', () => this._part('corners', () => this._quietGnome()), this);
        }
    }

    _part(name, run) {
        try {
            run();
        } catch (error) {
            console.warn(`Daylayer companion: desktops, ${name}: ${error.message}`);
        }
    }

    // One above the other. GNOME can do this itself, but has no switch for it any more. Its two
    // swipes change places, and Super+Page Up and Page Down go on working.
    _setVertical(on) {
        if (on === this._vertical)
            return;
        this._vertical = on;
        const {VERTICAL, HORIZONTAL} = Clutter.Orientation;
        global.workspace_manager.override_workspace_layout(Meta.DisplayCorner.TOPLEFT, on,
            on ? -1 : 1, on ? 1 : -1);
        Main.wm._workspaceAnimation._swipeTracker.orientation = on ? VERTICAL : HORIZONTAL;
        Main.overview._swipeTracker.orientation = on ? HORIZONTAL : VERTICAL;
        const {NORMAL, OVERVIEW} = Shell.ActionMode;
        const show = Main.wm._showWorkspaceSwitcher.bind(Main.wm);
        const turned = (display, window, event, binding) => show(display, window, event, {
            get_name: () => binding.get_name().replace(/left$/, 'up').replace(/right$/, 'down'),
        });
        for (const name of SIDEWAYS)
            Main.wm.setCustomKeybindingHandler(name, NORMAL | OVERVIEW, on ? turned : show);
    }

    // The corners, and the bottom edge between them.

    _setCorners() {
        for (const {pressure, barriers} of this._barriers) {
            pressure.destroy();
            barriers.forEach(barrier => barrier.destroy());
        }
        this._barriers = [];
        const {corners} = this._config;
        const screens = Main.layoutManager.monitors;
        screens.forEach((screen, index) => {
            for (const corner of CORNERS) {
                if (this._does(corners[corner]) && cornerIsFree(screens, index, corner))
                    this._push(screen, this._cornerLines(screen, corner), corners[corner]);
            }
            if (this._does(corners.bottom) && bottomIsFree(screens, index)) {
                const y = screen.y + screen.height;
                const by = 2 * px(CORNER);
                this._push(screen, [{
                    x1: screen.x + by, x2: screen.x + screen.width - by, y1: y, y2: y,
                    directions: Meta.BarrierDirection.NEGATIVE_Y,
                }], corners.bottom);
            }
        });
        this._quietGnome();
    }

    _does(action) {
        return Boolean(action) && action !== 'gnome' && action !== 'nothing';
    }

    _cornerLines(screen, corner) {
        const {POSITIVE_X, NEGATIVE_X, POSITIVE_Y, NEGATIVE_Y} = Meta.BarrierDirection;
        const [down, across] = corner.split('-');
        const size = px(CORNER);
        const x = across === 'left' ? screen.x : screen.x + screen.width;
        const y = down === 'top' ? screen.y : screen.y + screen.height;
        return [
            {
                x1: x, x2: x, y1: down === 'top' ? y : y - size, y2: down === 'top' ? y + size : y,
                directions: across === 'left' ? POSITIVE_X : NEGATIVE_X,
            },
            {
                x1: across === 'left' ? x : x - size, x2: across === 'left' ? x + size : x,
                y1: y, y2: y, directions: down === 'top' ? POSITIVE_Y : NEGATIVE_Y,
            },
        ];
    }

    _push(screen, lines, action) {
        const pressure = new PressureBarrier(PRESSURE, PRESSURE_MS,
            Shell.ActionMode.NORMAL | Shell.ActionMode.OVERVIEW);
        const barriers = lines.map(line => new Meta.Barrier({backend: global.backend, ...line}));
        barriers.forEach(barrier => pressure.addBarrier(barrier));
        pressure.connect('trigger', () => {
            const dragging = global.get_pointer()[2] & Clutter.ModifierType.BUTTON1_MASK;
            if (!dragging && (!screen.inFullscreen || Main.overview.visible))
                this._part('corner', () => this._actions.run(action));
        });
        this._barriers.push({pressure, barriers});
    }

    // GNOME's own corner, at the top left, is quiet while the user has something else there.
    _quietGnome() {
        const chosen = this._config.corners['top-left'];
        const own = !chosen || chosen === 'gnome';
        if (!own) {
            Main.layoutManager.hotCorners.forEach(corner => corner?.setBarrierSize(0));
        } else if (!this._gnomeCorner) {
            this._gnomeCorner = true; // First: this comes back here.
            Main.layoutManager._updateHotCorners();
        }
        this._gnomeCorner = own;
    }

    // Scrolling on the top bar, and on the outermost line of pixels at a side.
    _setScrolling() {
        Main.panel.disconnectObject(this);
        this._edge?.destroy();
        this._edge = null;
        const scrolled = (_actor, event) => Main.wm.handleWorkspaceScroll(event);
        if (this._config.scrollBar)
            Main.panel.connectObject('scroll-event', scrolled, this);
        const {scrollEdge} = this._config;
        const screen = Main.layoutManager.primaryMonitor;
        if (!screen || !['left', 'right'].includes(scrollEdge))
            return;
        // shortcut: this line of pixels takes no clicks to the window under it; use a barrier's
        // events if GNOME ever sends scrolling with them.
        this._edge = new Clutter.Actor({
            reactive: true, width: 1, height: screen.height, y: screen.y,
            x: scrollEdge === 'left' ? screen.x : screen.x + screen.width - 1,
        });
        this._edge.connect('scroll-event', scrolled);
        Main.layoutManager.addChrome(this._edge, {trackFullscreen: true});
    }

    // The name of the desktop, for a moment, when another one is shown.
    _setSign(on) {
        global.workspace_manager.disconnectObject(this);
        this._sign?.destroy();
        this._sign = null;
        if (on) {
            global.workspace_manager.connectObject('active-workspace-changed',
                () => this._showSign(), this);
        }
    }

    _showSign() {
        this._sign?.destroy();
        this._sign = null;
        if (Main.overview.visible)
            return;
        const index = global.workspace_manager.get_active_workspace_index();
        const {surface, text} = this._colors;
        const sign = new St.Label({
            text: this._names.of(index, this._config.texts.desktop ?? ''),
            reactive: false, opacity: 0,
            style: `background-color: ${surface}; color: ${text}; border-radius: 16px;` +
                'padding: 12px 22px; font-size: 13pt; font-weight: bold;',
        });
        Main.uiGroup.add_child(sign);
        const screen = Main.layoutManager.currentMonitor;
        const [, , width, height] = sign.get_preferred_size();
        sign.set_position(Math.round(screen.x + (screen.width - width) / 2),
            Math.round(screen.y + screen.height * 0.88 - height));
        this._sign = sign;
        sign.connect('destroy', () => {
            if (this._sign === sign)
                this._sign = null;
        });
        const mode = Clutter.AnimationMode.EASE_OUT_QUAD;
        sign.ease({
            opacity: 255, duration: FADE_MS, mode,
            onComplete: () => sign.ease({
                opacity: 0, delay: SIGN_MS, duration: FADE_MS, mode,
                onComplete: () => sign.destroy(),
            }),
        });
    }
}
