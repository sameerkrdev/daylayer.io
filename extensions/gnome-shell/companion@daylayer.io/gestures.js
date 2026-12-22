// SPDX-License-Identifier: GPL-3.0-or-later
// Touchpad gestures the user gave something else to do (ADR 0038). It sees the events GNOME Shell
// gets on its stage anyway, before GNOME's own trackers, and keeps only those of the gestures that
// were changed. It opens no device and presses no key.
import Clutter from 'gi://Clutter';
import Gio from 'gi://Gio';
import Meta from 'gi://Meta';
import Shell from 'gi://Shell';
import St from 'gi://St';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import {getMixerControl} from 'resource:///org/gnome/shell/ui/status/volume.js';

import {GestureReader, readActions, settle, snapTarget} from './gesturelogic.js';

const ONCE = 60; // Pixels until something that happens once does.
const DESKTOP = 350; // For one desktop, or one step of the overview; about GNOME's own.
const LEVEL = 400; // From silent to loud.
const WINDOW = 70; // For the next window.
const END_MS = 200;

// Ways in which going on means more, or the next one.
const ONWARDS = {
    desktop: ['left', 'up', 'pinch-in'], overview: ['up', 'left', 'pinch-in'],
    volume: ['up', 'right', 'pinch-out'], brightness: ['up', 'right', 'pinch-out'],
};

const clamp = (value, least, most) => Math.max(least, Math.min(most, value));
const px = size => size * St.ThemeContext.get_for_stage(global.stage).scale_factor;

// Moves what GNOME moves with its own swipes: the desktops, or the overview. `target` has GNOME's
// three handlers, to which this is the tracker they ask.
class Follow {
    constructor(target) {
        this._target = target;
        this.orientation = Clutter.Orientation.HORIZONTAL; // GNOME sets it.
        this._points = null;
        target.begin(this);
    }

    get ready() {
        return this._points !== null && this._points.length > 0;
    }

    // From GNOME.
    confirmSwipe(_distance, points, progress, cancelProgress) {
        [this._points, this._start, this._cancel] = [points, progress, cancelProgress];
        this._progress = progress;
    }

    update({along}) {
        this._progress = clamp(this._start + along / DESKTOP, this._points[0],
            this._points.at(-1));
        this._target.update(this, this._progress);
    }

    end({speed, cancelled}) {
        this._target.end(this, END_MS,
            settle(this._points, this._progress, speed * 1000 / DESKTOP, cancelled, this._cancel));
    }
}

// The sound or the brightness: `read()` and `write(level)`, from 0 to 1.
class Level {
    constructor({read, write}) {
        this._start = read();
        this._write = write;
        this.ready = this._start !== null;
    }

    update({along}) {
        this._write(clamp(this._start + along / LEVEL, 0, 1));
    }

    end() {}
}

// A row of windows to go through; the one it ends on comes to the front.
class Chooser {
    constructor(windows, colors) {
        this._windows = windows;
        this._colors = colors;
        this.ready = windows.length > 1;
        if (!this.ready)
            return;
        const tracker = Shell.WindowTracker.get_default();
        this._panel = new St.BoxLayout({
            orientation: Clutter.Orientation.VERTICAL, reactive: false,
            style: `background-color: ${colors.surface}; border-radius: 18px; padding: 16px;` +
                'spacing: 10px;',
        });
        const row = new St.BoxLayout({style: 'spacing: 8px;'});
        this._icons = windows.map(window => {
            const icon = tracker.get_window_app(window)?.create_icon_texture(48) ??
                new St.Icon({icon_name: 'application-x-executable', icon_size: 48});
            const box = new St.Bin({child: icon});
            row.add_child(box);
            return box;
        });
        this._panel.add_child(row);
        this._title = new St.Label({
            style: `color: ${colors.text}; font-size: 11pt;`, x_align: Clutter.ActorAlign.CENTER,
        });
        this._panel.add_child(this._title);
        Main.uiGroup.add_child(this._panel);
        this._mark(1);
        const screen = Main.layoutManager.currentMonitor;
        const [, , width, height] = this._panel.get_preferred_size();
        this._panel.set_position(Math.round(screen.x + (screen.width - width) / 2),
            Math.round(screen.y + (screen.height - height) / 2));
    }

    _mark(index) {
        if (index === this._index)
            return;
        this._index = index;
        this._icons.forEach((box, at) => {
            box.style = 'padding: 8px; border-radius: 12px;' +
                `background-color: ${at === index ? this._colors.accent : 'transparent'};`;
        });
        this._title.text = this._windows[index].get_title() ?? '';
        this._title.width = Math.max(px(64) * this._icons.length, px(200));
    }

    update({along}) {
        const {length} = this._windows;
        const step = 1 + Math.trunc(along / WINDOW);
        this._mark(((step % length) + length) % length);
    }

    end({cancelled}) {
        this._panel.destroy();
        const window = this._windows[this._index];
        if (!cancelled && window.get_compositor_private())
            Main.activateWindow(window);
    }
}

// Down, a rest, then to a side: that half. Straight down gives the window back its size, and up
// fills the screen.
class Snap {
    constructor(tiler, window) {
        this._tiler = tiler;
        this._window = window;
        this._where = '';
        this.ready = Boolean(window) && tiler.usable(window);
    }

    update({dx, dy}) {
        const where = snapTarget(dx, dy);
        if (where === this._where)
            return;
        this._where = where;
        this._tiler.showSnap(this._window, where);
    }

    end({cancelled}) {
        if (cancelled || !this._window.get_compositor_private())
            this._tiler.showSnap(this._window, '');
        else
            this._tiler.snap(this._window, this._where);
    }
}

class Once {
    constructor(run) {
        this._run = run;
        this.ready = true;
    }

    update({along}) {
        if (along < ONCE || !this._run)
            return;
        this._run();
        this._run = null;
    }

    end() {}
}

function soundLevel() {
    const control = getMixerControl();
    const sink = control.get_default_sink();
    const most = control.get_vol_max_norm();
    return {
        read: () => sink ? sink.volume / most : null,
        write: level => {
            sink.volume = Math.round(level * most);
            sink.push_volume();
            if (sink.is_muted !== (level === 0))
                sink.change_is_muted(level === 0);
            const name = ['muted', 'low', 'medium', 'high'][Math.ceil(level * 3)];
            Main.osdWindowManager.showAll(
                Gio.Icon.new_for_string(`audio-volume-${name}-symbolic`), null, level, 1);
        },
    };
}

function screenLevel() {
    const scale = Main.brightnessManager?.globalScale;
    return {
        read: () => scale ? scale.value : null,
        write: level => {
            scale.value = level; // GNOME shows it.
        },
    };
}

// GNOME's own movements, in the overview and beside it.
function desktops() {
    const monitor = () => Meta.prefs_get_workspaces_only_on_primary()
        ? Main.layoutManager.primaryIndex : Main.layoutManager.currentMonitor.index;
    const owner = Main.overview.visible
        ? Main.overview._overview.controls._workspacesDisplay : Main.wm._workspaceAnimation;
    return {
        begin: tracker => {
            // While a switch by a key goes on, GNOME holds its own swipes back too.
            if (!owner._switchData || owner._switchData.gestureActivated)
                owner._switchWorkspaceBegin(tracker, monitor());
        },
        update: (tracker, progress) => owner._switchWorkspaceUpdate(tracker, progress),
        end: (tracker, time, progress) => owner._switchWorkspaceEnd(tracker, time, progress),
    };
}

function overview() {
    return {
        begin: tracker => Main.overview._gestureBegin(tracker),
        update: (tracker, progress) => Main.overview._gestureUpdate(tracker, progress),
        end: (tracker, time, progress) => Main.overview._gestureEnd(tracker, time, progress),
    };
}

export class Gestures {
    // `windows()` gives those on this desktop, last used first.
    constructor({tiler, actions, windows}) {
        this._tiler = tiler;
        this._actions = actions;
        this._windows = windows;
        this._map = {};
        this._speed = 1;
        this._goes = null; // What follows the fingers now: {follower, sign}.
        this._touchpad = new Gio.Settings({
            schema_id: 'org.gnome.desktop.peripherals.touchpad',
        });
        this._reader = new GestureReader(id => Object.hasOwn(this._map, id), {
            begin: id => this._begin(id),
            update: move => this._update(move),
            end: how => this._end(how),
            once: id => this._actions.run(this._map[id]),
        });
    }

    destroy() {
        this.set({});
        this._touchpad = null;
    }

    // {actions: {'3-left': 'desktop', …}, speed}; without actions all of them are GNOME's.
    set({actions = {}, speed = 1}) {
        this._reader.stop();
        global.stage.disconnectObject(this);
        this._map = readActions(actions);
        this._speed = clamp(Number(speed) || 1, 0.3, 3);
        if (Object.keys(this._map).length === 0)
            return;
        // While it is captured, so before the trackers of GNOME, which listen for the event.
        global.stage.connectObject('captured-event::touchpad',
            (_stage, event) => this._event(event), this);
    }

    _event(event) {
        const type = {
            [Clutter.EventType.TOUCHPAD_SWIPE]: 'swipe',
            [Clutter.EventType.TOUCHPAD_PINCH]: 'pinch',
            [Clutter.EventType.TOUCHPAD_HOLD]: 'hold',
        }[event.type()];
        const {BEGIN, UPDATE, END} = Clutter.TouchpadGesturePhase;
        const phase = {[BEGIN]: 'begin', [UPDATE]: 'update', [END]: 'end'}[
            event.get_gesture_phase()] ?? 'cancel';
        const {NORMAL, OVERVIEW} = Shell.ActionMode;
        // Not over a dialog or a menu. What has begun is finished.
        if (!type || (!this._goes && !(Main.actionMode & (NORMAL | OVERVIEW))))
            return Clutter.EVENT_PROPAGATE;
        try {
            const [dx, dy] = type === 'swipe'
                ? event.get_gesture_motion_delta_unaccelerated() : [0, 0];
            const taken = this._reader.feed({
                type, phase, dx, dy, fingers: event.get_touchpad_gesture_finger_count(),
                scale: type === 'pinch' ? event.get_gesture_pinch_scale() : 1,
                time: event.get_time(),
            });
            return taken ? Clutter.EVENT_STOP : Clutter.EVENT_PROPAGATE;
        } catch (error) {
            console.warn(`Daylayer companion: gestures are off: ${error.message}`);
            this._goes = null;
            this._map = {}; // GNOME's own work again, until Daylayer sends the settings anew.
            return Clutter.EVENT_PROPAGATE;
        }
    }

    _begin(id) {
        const action = this._map[id];
        const kind = id.slice(2);
        let sign = Object.hasOwn(ONWARDS, action) && !ONWARDS[action].includes(kind) ? -1 : 1;
        // As GNOME: what is on the screen goes with the fingers only with natural scrolling.
        if ((action === 'desktop' || action === 'overview') &&
            !this._touchpad.get_boolean('natural-scroll') && !kind.startsWith('pinch'))
            sign = -sign;
        const follower = this._follower(action, sign);
        this._goes = follower?.ready ? {follower, sign} : null;
    }

    _follower(action, sign) {
        switch (action) {
        case 'desktop':
            return new Follow(desktops());
        case 'overview':
            // Nothing to close while it is not there.
            return sign < 0 && !Main.overview.visible ? null : new Follow(overview());
        case 'volume':
            return new Level(soundLevel());
        case 'brightness':
            return new Level(screenLevel());
        case 'windows':
            return new Chooser(this._windows(), this._tiler.colors);
        case 'snap':
            return new Snap(this._tiler, global.display.focus_window);
        default:
            return new Once(() => this._actions.run(action));
        }
    }

    _update({along, dx, dy}) {
        const by = this._speed;
        this._goes?.follower.update(
            {along: along * by * this._goes.sign, dx: dx * by, dy: dy * by});
    }

    _end({speed, cancelled}) {
        const goes = this._goes;
        this._goes = null;
        goes?.follower.end({speed: speed * this._speed * goes.sign, cancelled});
    }
}
