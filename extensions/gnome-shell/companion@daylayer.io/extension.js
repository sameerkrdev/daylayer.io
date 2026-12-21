// SPDX-License-Identifier: GPL-3.0-or-later
// Daylayer's optional GNOME companion (ADR 0004, ADR 0009, ADR 0014 and ADR 0015). It answers
// Daylayer, and nothing else, over the session bus. It keeps no history, writes no files and
// makes no network calls.
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import Meta from 'gi://Meta';
import Shell from 'gi://Shell';
import St from 'gi://St';

import {Extension, InjectionManager} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import {ScreenshotService} from 'resource:///org/gnome/shell/ui/screenshot.js';

const DAYLAYER = 'io.daylayer.Daylayer';
const NAME = 'io.daylayer.Companion';
const PATH = '/io/daylayer/Companion';
const MAX_CLIP = 100000;
const MAX_IMAGE = 20 * 1024 * 1024; // Bytes of PNG.
const SKIP_FLASH_MS = 2000;
const OWNER_WAIT_MS = 200;
const PLACE_MS = 2000; // How soon Daylayer's window must open to be placed.
const TYPE_WAIT_MS = 1500; // How long the app may take to get the keyboard back.
const PASSWORD_HINT = 'x-kde-passwordManagerHint';

const INTERFACE = `
<node>
  <interface name="${NAME}">
    <method name="ListWindows">
      <arg type="s" name="json" direction="out"/>
    </method>
    <method name="Do">
      <arg type="u" name="window" direction="in"/>
      <arg type="s" name="what" direction="in"/>
      <arg type="b" name="done" direction="out"/>
    </method>
    <method name="WatchClipboard">
      <arg type="b" name="on" direction="in"/>
    </method>
    <method name="SkipFlash"/>
    <method name="GrabKeys">
      <arg type="s" name="json" direction="in"/>
      <arg type="s" name="taken" direction="out"/>
    </method>
    <method name="PlaceAtCursor">
      <arg type="b" name="canType" direction="out"/>
    </method>
    <method name="Type">
      <arg type="s" name="text" direction="in"/>
      <arg type="b" name="typed" direction="out"/>
    </method>
    <signal name="ClipboardText">
      <arg type="s" name="text"/>
    </signal>
    <signal name="ClipboardImage">
      <arg type="ay" name="png"/>
    </signal>
    <signal name="KeyPressed">
      <arg type="s" name="id"/>
      <arg type="s" name="token"/>
    </signal>
  </interface>
</node>`;

// Parts of the screen: x, y, width and height, from 0 to 1.
const PLACES = {
    'left': [0, 0, 1 / 2, 1],
    'right': [1 / 2, 0, 1 / 2, 1],
    'top': [0, 0, 1, 1 / 2],
    'bottom': [0, 1 / 2, 1, 1 / 2],
    'top-left': [0, 0, 1 / 2, 1 / 2],
    'top-right': [1 / 2, 0, 1 / 2, 1 / 2],
    'bottom-left': [0, 1 / 2, 1 / 2, 1 / 2],
    'bottom-right': [1 / 2, 1 / 2, 1 / 2, 1 / 2],
    'left-third': [0, 0, 1 / 3, 1],
    'center-third': [1 / 3, 0, 1 / 3, 1],
    'right-third': [2 / 3, 0, 1 / 3, 1],
    'left-two-thirds': [0, 0, 2 / 3, 1],
    'right-two-thirds': [1 / 3, 0, 2 / 3, 1],
    'center': [1 / 6, 1 / 10, 2 / 3, 4 / 5],
};

function place(window, [x, y, width, height]) {
    const area = window.get_work_area_current_monitor();
    if (window.is_fullscreen())
        window.unmake_fullscreen();
    if (window.is_maximized())
        window.unmaximize();
    window.move_resize_frame(true,
        Math.round(area.x + x * area.width), Math.round(area.y + y * area.height),
        Math.round(width * area.width), Math.round(height * area.height));
}

function moveBy(window, step) {
    const workspace = global.workspace_manager.get_workspace_by_index(
        window.get_workspace().index() + step);
    if (workspace) {
        window.change_workspace(workspace);
        Main.activateWindow(window);
    }
}

const ACTIONS = {
    'activate': window => Main.activateWindow(window),
    'close': window => window.delete(global.get_current_time()),
    'minimize': window => window.minimize(),
    'maximize': window => window.is_maximized() ? window.unmaximize() : window.maximize(),
    'fullscreen': window =>
        window.is_fullscreen() ? window.unmake_fullscreen() : window.make_fullscreen(),
    'above': window => window.is_above() ? window.unmake_above() : window.make_above(),
    'everywhere': window =>
        window.is_on_all_workspaces() ? window.unstick() : window.stick(),
    'next-workspace': window => moveBy(window, 1),
    'previous-workspace': window => moveBy(window, -1),
    'next-screen': window => window.move_to_monitor(
        (window.get_monitor() + 1) % global.display.get_n_monitors()),
};

// Last used first, without Daylayer's own.
function windows() {
    return global.display.get_tab_list(Meta.TabList.NORMAL_ALL, null).filter(
        window => window.get_wm_class() !== DAYLAYER);
}

// Moves `window` under a text cursor or pointer at `spot` ({x, y, height}), or above it when
// there is no room below, inside the work area of its screen.
function placeNear(window, spot) {
    const layout = Main.layoutManager;
    const index = layout.monitors.findIndex(m => spot.x >= m.x && spot.x < m.x + m.width &&
        spot.y >= m.y && spot.y < m.y + m.height);
    const area = layout.getWorkAreaForMonitor(index < 0 ? layout.primaryIndex : index);
    const frame = window.get_frame_rect();
    const below = spot.y + spot.height;
    const x = Math.max(area.x, Math.min(spot.x, area.x + area.width - frame.width));
    const y = below + frame.height <= area.y + area.height
        ? below : Math.max(area.y, spot.y - frame.height);
    window.move_frame(true, x, y);
}

export default class DaylayerCompanion extends Extension {
    enable() {
        this._skipFlashUntil = 0;
        // Where the text cursor was last reported, and in which window; never the text.
        this._caret = null;
        Main.inputMethod.connectObject('cursor-location-changed', (_method, rect) => {
            this._caret = {
                window: global.display.focus_window,
                x: rect.get_x(), y: rect.get_y(), height: rect.get_height(),
            };
        }, this);
        this._target = null; // The window that had the keyboard when a shortcut was pressed.
        this._placing = 0;
        this._placingEnd = 0;
        this._typing = 0;
        this._keys = new Map(); // Daylayer's shortcut ids by GNOME's action numbers.
        this._accelerator = global.display.connect('accelerator-activated',
            (_display, action) => this._keyPressed(action));
        this._injections = new InjectionManager();
        this._injections.overrideMethod(ScreenshotService.prototype, '_flashAsync',
            original => {
                const companion = this;
                return function (...args) {
                    if (GLib.get_monotonic_time() > companion._skipFlashUntil)
                        return original.apply(this, args);
                    companion._skipFlashUntil = 0;
                    return Promise.resolve();
                };
            });
        this._object = Gio.DBusExportedObject.wrapJSObject(INTERFACE, this);
        this._object.export(Gio.DBus.session, PATH);
        this._name = Gio.bus_own_name_on_connection(Gio.DBus.session, NAME,
            Gio.BusNameOwnerFlags.NONE, null, null);
        this._watch = Gio.bus_watch_name(Gio.BusType.SESSION, DAYLAYER,
            Gio.BusNameWatcherFlags.NONE,
            (_connection, _name, owner) => {
                this._daylayer = owner;
            },
            () => {
                this._daylayer = null;
                this._watchClipboard(false);
                this._ungrabKeys();
            });
    }

    disable() {
        Main.inputMethod.disconnectObject(this);
        this._stopPlacing();
        if (this._typing)
            GLib.source_remove(this._typing);
        this._typing = 0;
        this._caret = null;
        this._target = null;
        this._injections.clear();
        this._injections = null;
        this._watchClipboard(false);
        this._ungrabKeys();
        global.display.disconnect(this._accelerator);
        Gio.bus_unwatch_name(this._watch);
        Gio.bus_unown_name(this._name);
        this._object.unexport();
        this._object = null;
        this._daylayer = null;
    }

    // Whether Daylayer made the call; refuses everyone else on the bus.
    _fromDaylayer(invocation) {
        const sender = invocation.get_sender();
        if (sender !== this._daylayer) {
            // Daylayer often calls before the name watcher has told who it is: at login, and
            // when GNOME turns its extensions on again after the screen was unlocked.
            try {
                [this._daylayer] = Gio.DBus.session.call_sync('org.freedesktop.DBus',
                    '/org/freedesktop/DBus', 'org.freedesktop.DBus', 'GetNameOwner',
                    new GLib.Variant('(s)', [DAYLAYER]), new GLib.VariantType('(s)'),
                    Gio.DBusCallFlags.NONE, OWNER_WAIT_MS, null).deepUnpack();
            } catch {
                this._daylayer = null; // Daylayer is not running.
            }
        }
        if (this._daylayer && sender === this._daylayer)
            return true;
        invocation.return_dbus_error('org.freedesktop.DBus.Error.AccessDenied',
            'Only Daylayer may call this');
        return false;
    }

    // Runs `answer` for Daylayer.
    _reply(invocation, signature, answer) {
        if (!this._fromDaylayer(invocation))
            return;
        try {
            const value = answer();
            invocation.return_value(signature ? new GLib.Variant(signature, [value]) : null);
        } catch (error) {
            invocation.return_dbus_error('io.daylayer.Companion.Error', error.message);
        }
    }

    ListWindowsAsync(_parameters, invocation) {
        const tracker = Shell.WindowTracker.get_default();
        this._reply(invocation, '(s)', () => JSON.stringify(windows().map(window => {
            const app = tracker.get_window_app(window);
            return {
                id: window.get_id(),
                title: window.get_title() ?? '',
                app: app?.get_name() ?? '',
                icon: app?.get_icon()?.to_string() ?? '',
                workspace: window.get_workspace()?.index() ?? 0,
                minimized: window.minimized,
            };
        })));
    }

    // `id` 0 is the window used last.
    DoAsync([id, what], invocation) {
        this._reply(invocation, '(b)', () => {
            const window = id === 0 ? windows()[0] : windows().find(w => w.get_id() === id);
            if (!window)
                return false;
            if (Object.hasOwn(PLACES, what))
                place(window, PLACES[what]);
            else if (Object.hasOwn(ACTIONS, what))
                ACTIONS[what](window);
            else
                return false;
            return true;
        });
    }

    WatchClipboardAsync([on], invocation) {
        this._reply(invocation, null, () => this._watchClipboard(on));
    }

    // Daylayer freezes the screen first and flashes when the picture is taken, so GNOME's flash
    // and sound would come too early. Only the next screenshot, and only if it comes soon.
    SkipFlashAsync(_parameters, invocation) {
        this._reply(invocation, null, () => {
            this._skipFlashUntil = GLib.get_monotonic_time() + SKIP_FLASH_MS * 1000;
        });
    }

    // Takes Daylayer's shortcuts, [{id, accelerator}] such as "<Control><Alt>s", in place of the
    // ones so far, as GNOME's own org.gnome.Shell.GrabAccelerator does. Answers the ids whose keys
    // something else already has.
    GrabKeysAsync([json], invocation) {
        this._reply(invocation, '(s)', () => {
            this._ungrabKeys();
            const taken = [];
            for (const {id, accelerator} of JSON.parse(json)) {
                if (typeof id !== 'string' || typeof accelerator !== 'string')
                    continue;
                const action = global.display.grab_accelerator(accelerator,
                    Meta.KeyBindingFlags.NONE);
                if (action === Meta.KeyBindingAction.NONE) {
                    taken.push(id);
                    continue;
                }
                Main.wm.allowKeybinding(Meta.external_binding_name_for_action(action),
                    Shell.ActionMode.NORMAL | Shell.ActionMode.OVERVIEW);
                this._keys.set(action, id);
            }
            return JSON.stringify(taken);
        });
    }

    // Places the next Daylayer window that opens soon under the text cursor of the window that
    // had the keyboard when the shortcut was pressed, or at the pointer. Answers whether that
    // window has a text box to type into (ADR 0015).
    PlaceAtCursorAsync(_parameters, invocation) {
        this._reply(invocation, '(b)', () => {
            const target = this._target;
            if (!target)
                return false;
            this._stopPlacing();
            const place = () => {
                const window = global.display.focus_window;
                if (window?.get_wm_class() !== DAYLAYER)
                    return;
                this._stopPlacing();
                placeNear(window, target);
            };
            this._placing = global.display.connect('notify::focus-window', place);
            this._placingEnd = GLib.timeout_add(GLib.PRIORITY_DEFAULT, PLACE_MS, () => {
                this._placingEnd = 0;
                this._stopPlacing();
                return GLib.SOURCE_REMOVE;
            });
            place(); // Daylayer's window may have the keyboard already.
            return target.canType;
        });
    }

    _stopPlacing() {
        if (this._placing)
            global.display.disconnect(this._placing);
        if (this._placingEnd)
            GLib.source_remove(this._placingEnd);
        this._placing = 0;
        this._placingEnd = 0;
    }

    // Types `text`, an emoji or clip the user picked, into the text box of the window that had
    // the keyboard when the shortcut was pressed, through GNOME's input method, as its on-screen
    // keyboard does: once that window has the keyboard back, and only then (ADR 0015).
    TypeAsync([text], invocation) {
        if (!this._fromDaylayer(invocation))
            return;
        const target = this._target;
        this._target = null; // Once per shortcut.
        if (!target?.canType || !text || text.length > MAX_CLIP || this._typing) {
            invocation.return_value(new GLib.Variant('(b)', [false]));
            return;
        }
        const deadline = GLib.get_monotonic_time() + TYPE_WAIT_MS * 1000;
        this._typing = GLib.timeout_add(GLib.PRIORITY_DEFAULT, 50, () => {
            const back = global.display.focus_window === target.window &&
                Main.inputMethod.currentFocus !== null;
            if (!back && GLib.get_monotonic_time() < deadline)
                return GLib.SOURCE_CONTINUE;
            if (back)
                Main.inputMethod.commit(text);
            this._typing = 0;
            invocation.return_value(new GLib.Variant('(b)', [back]));
            return GLib.SOURCE_REMOVE;
        });
    }

    _ungrabKeys() {
        for (const action of this._keys.keys()) {
            Main.wm.allowKeybinding(Meta.external_binding_name_for_action(action),
                Shell.ActionMode.NONE);
            global.display.ungrab_accelerator(action);
        }
        this._keys.clear();
    }

    _keyPressed(action) {
        const id = this._keys.get(action);
        if (id === undefined || !this._daylayer)
            return;
        // Where the text cursor is, if the window with the keyboard reported it, else the pointer.
        const window = global.display.focus_window;
        const caret = this._caret?.window === window && Main.inputMethod.currentFocus
            ? this._caret : null;
        const [pointerX, pointerY] = global.get_pointer();
        this._target = caret
            ? {window, canType: true, x: caret.x, y: caret.y, height: caret.height}
            : {window, canType: false, x: pointerX, y: pointerY, height: 0};
        // Lets Daylayer's window take the focus, as a press through the portal does.
        const token = global.create_app_launch_context(0, -1).get_startup_notify_id(null, []);
        Gio.DBus.session.emit_signal(this._daylayer, PATH, NAME, 'KeyPressed',
            new GLib.Variant('(ss)', [id, token]));
    }

    _watchClipboard(on) {
        const selection = global.display.get_selection();
        if (this._clipboard) {
            selection.disconnect(this._clipboard);
            this._clipboard = 0;
        }
        if (!on)
            return;
        this._clipboard = selection.connect('owner-changed', (_selection, type, source) => {
            if (type !== Meta.SelectionType.SELECTION_CLIPBOARD || !source)
                return;
            // Password managers mark what they copy.
            const types = source.get_mimetypes();
            if (types.includes(PASSWORD_HINT))
                return;
            // A picture, when there is no text with it.
            if (types.includes('image/png') && !types.some(t => t.startsWith('text/plain'))) {
                St.Clipboard.get_default().get_content(St.ClipboardType.CLIPBOARD, 'image/png', (_clipboard, bytes) => {
                    const size = bytes ? bytes.get_size() : 0;
                    if (size > 0 && size <= MAX_IMAGE && this._daylayer && this._clipboard) {
                        Gio.DBus.session.emit_signal(this._daylayer, PATH, NAME, 'ClipboardImage',
                            GLib.Variant.new_tuple([GLib.Variant.new_from_bytes(new GLib.VariantType('ay'), bytes, true)]));
                    }
                });
                return;
            }
            St.Clipboard.get_default().get_text(St.ClipboardType.CLIPBOARD, (_clipboard, text) => {
                // To Daylayer alone: other programs on the bus do not see it.
                if (text && text.length <= MAX_CLIP && this._daylayer && this._clipboard) {
                    Gio.DBus.session.emit_signal(this._daylayer, PATH, NAME, 'ClipboardText',
                        new GLib.Variant('(s)', [text]));
                }
            });
        });
    }
}
