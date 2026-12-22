// SPDX-License-Identifier: GPL-3.0-or-later
// Touchpad gestures the user gave something else to do (ADR 0038). It sees the events GNOME Shell
// gets on its stage anyway, before GNOME's own trackers, and keeps only those of the gestures that
// were changed. It opens no device and presses no key.
import Clutter from 'gi://Clutter';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import Meta from 'gi://Meta';
import Shell from 'gi://Shell';

import {
    AppSwitcherPopup, WindowSwitcherPopup,
} from 'resource:///org/gnome/shell/ui/altTab.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import {getMixerControl} from 'resource:///org/gnome/shell/ui/status/volume.js';

import {GestureReader, reach, readActions, settle, snapTarget} from './gesturelogic.js';

const ONCE = 60; // Pixels until something that happens once does,
const FLICK = 0.3; // or pixels a millisecond when the fingers leave.
const DESKTOP = 350; // For one desktop, or one step of the overview; about GNOME's own.
const LEVEL = 400; // From silent to loud.
const WINDOW = 70; // For the next window.
const QUICK_MS = 300; // A swipe that is over sooner goes to the window before, like one Alt+Tab.
const END_MS = 200;

// Ways in which going on means more, or the next one.
const ONWARDS = {
    desktop: ['left', 'up', 'pinch-in'], overview: ['up', 'left', 'pinch-in'],
    volume: ['up', 'right', 'pinch-out'], brightness: ['up', 'right', 'pinch-out'],
};

const clamp = (value, least, most) => Math.max(least, Math.min(most, value));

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
        // GNOME lets one swipe pass several desktops only in the overview.
        const [least, most] = reach(points, progress);
        this._points = this._target.long
            ? points : points.filter(point => point >= least && point <= most);
        [this._start, this._cancel] = [progress, cancelProgress];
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

// GNOME's own Alt+Tab, moved by the fingers; what it ends on comes to the front. It is not opened
// with its show(), which takes the keyboard, and the touchpad with it, and closes by itself.
class Chooser {
    constructor() {
        const keys = new Gio.Settings({schema_id: 'org.gnome.desktop.wm.keybindings'});
        const popup = keys.get_strv('switch-applications').includes('<Alt>Tab')
            ? new AppSwitcherPopup() : new WindowSwitcherPopup();
        this._popup = popup;
        popup.connect('destroy', () => {
            this._popup = null;
        });
        this.ready = popup._items.length > 0;
        if (!this.ready) {
            popup.destroy();
            return;
        }
        popup.reactive = false;
        popup.add_child(popup._switcherList);
        popup._switcherList.connect('item-removed', (_list, at) => popup._itemRemoved(_list, at));
        popup.visible = true;
        popup.get_allocation_box(); // Selecting needs the places.
        popup._initialSelection(false, '');
        this._first = popup._selectedIndex;
        this._begun = GLib.get_monotonic_time();
        this._step = 0;
    }

    update({along}) {
        const step = Math.trunc(along / WINDOW);
        for (; this._popup && this._step < step; ++this._step)
            this._popup._select(this._popup._next());
        for (; this._popup && this._step > step; --this._step)
            this._popup._select(this._popup._previous());
    }

    end({cancelled}) {
        if (cancelled || !this._popup?._items.length) {
            this._popup?.fadeAndDestroy();
            return;
        }
        if (GLib.get_monotonic_time() - this._begun < QUICK_MS * 1000)
            this._popup._select(Math.min(this._first, this._popup._items.length - 1));
        this._popup._finish(global.display.get_current_time_roundtrip());
    }

    drop() {
        this._popup?.destroy();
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

    end({speed, cancelled}) {
        if (!cancelled && speed > FLICK)
            this._run?.();
    }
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
        long: Main.overview.visible,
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
        end: (tracker, time, progress) => {
            // GNOME fails here when the overview never came, as after a swipe there and back, or
            // was already on its way out.
            if (progress === 0 && !Main.overview._shown) {
                Main.overview._overview.controls.gestureEnd(0, time, () => {
                    if (Main.overview.visible)
                        Main.overview._hideDone();
                });
            } else {
                Main.overview._gestureEnd(tracker, time, progress);
            }
        },
    };
}

export class Gestures {
    constructor({tiler, actions}) {
        this._tiler = tiler;
        this._actions = actions;
        this._map = {};
        this._speed = 1;
        this._goes = null; // What follows the fingers now: {follower, sign}.
        this._touchpad = new Gio.Settings({
            schema_id: 'org.gnome.desktop.peripherals.touchpad',
        });
        const has = id => Object.hasOwn(this._map, id) || this._closesNothing(id);
        this._reader = new GestureReader(has, {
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
            const [dx, dy] = type === 'hold'
                ? [0, 0] : event.get_gesture_motion_delta_unaccelerated();
            const taken = this._reader.feed({
                type, phase, dx, dy, fingers: event.get_touchpad_gesture_finger_count(),
                scale: type === 'pinch' ? event.get_gesture_pinch_scale() : 1,
                time: event.get_time(),
            });
            return taken ? Clutter.EVENT_STOP : Clutter.EVENT_PROPAGATE;
        } catch (error) {
            console.warn(`Daylayer companion: this gesture failed: ${error.message}`);
            this._goes?.follower.drop?.();
            this._goes = null;
            this._reader.leave(); // The next one may work.
            return Clutter.EVENT_PROPAGATE;
        }
    }

    // GNOME's swipe that closes the overview fails while there is none, and leaves the overview
    // half begun. So it is taken from GNOME then, and does nothing.
    _closesNothing(id) {
        const way = this._touchpad.get_boolean('natural-scroll') ? 'down' : 'up';
        return id.slice(2) === way && !Main.overview.visible;
    }

    _begin(id) {
        const action = this._map[id];
        if (!action)
            return;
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
            return new Chooser();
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
