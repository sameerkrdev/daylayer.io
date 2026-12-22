// SPDX-License-Identifier: GPL-3.0-or-later
// What a hot corner or a gesture can do once (ADR 0037, ADR 0038). `run:<id>` is a command of
// Daylayer, whose id goes back to Daylayer as a shortcut's does. Nothing here presses a key.
import Meta from 'gi://Meta';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import {ControlsState} from 'resource:///org/gnome/shell/ui/overviewControls.js';

// Those of Daylayer's own, by the ids of its shortcuts.
const OURS = {palette: 'toggle-palette', clipboard: 'clipboard', screenshot: 'capture-screenshot'};

export class Actions {
    // `windows()` gives those on this desktop, last used first; `pressed(id)` reaches Daylayer.
    constructor({windows, pressed}) {
        this._windows = windows;
        this._pressed = pressed;
        this._hidden = []; // Windows that "Show desktop" took away.
        this._list = {
            'overview-toggle': () => Main.overview.toggle(),
            'apps': () => this._apps(),
            'show-desktop': () => this._showDesktop(),
            'desktop-next': () => this._step(1),
            'desktop-previous': () => this._step(-1),
            'last-window': () => this._lastWindow(),
            'notifications': () => Main.panel.toggleCalendar(),
            'quick-settings': () => Main.panel.toggleQuickSettings(),
            'maximize': () => this._window(w => w.is_maximized() ? w.unmaximize() : w.maximize()),
            'fullscreen': () => this._window(
                w => w.is_fullscreen() ? w.unmake_fullscreen() : w.make_fullscreen()),
            'minimize': () => this._window(w => w.minimize()),
            'close-window': () => this._window(w => w.delete(global.get_current_time())),
        };
    }

    // Whether there is such an action.
    run(action) {
        if (Object.hasOwn(this._list, action))
            this._list[action]();
        else if (Object.hasOwn(OURS, action))
            this._pressed(OURS[action]);
        else if (action.startsWith('run:'))
            this._pressed(action.slice(4));
        else
            return false;
        return true;
    }

    _window(run) {
        const window = global.display.focus_window;
        if (window?.get_window_type() === Meta.WindowType.NORMAL)
            run(window);
    }

    _apps() {
        if (Main.overview.visible)
            Main.overview.hide();
        else
            Main.overview.show(ControlsState.APP_GRID);
    }

    // A second time brings them back, if nothing was opened since.
    _showDesktop() {
        const open = this._windows().filter(w => !w.minimized && w.can_minimize());
        if (open.length > 0) {
            this._hidden = open;
            open.forEach(w => w.minimize());
            return;
        }
        this._hidden.filter(w => w.get_compositor_private()).reverse().forEach(
            w => w.unminimize()); // The one used last ends on top.
        this._hidden = [];
    }

    _step(by) {
        const manager = global.workspace_manager;
        manager.get_workspace_by_index(manager.get_active_workspace_index() + by)
            ?.activate(global.get_current_time());
    }

    _lastWindow() {
        const before = this._windows().filter(w => w !== global.display.focus_window)[0];
        if (before)
            Main.activateWindow(before);
    }
}
