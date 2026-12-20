// SPDX-License-Identifier: GPL-3.0-or-later
// Daylayer's optional GNOME companion (ADR 0004, ADR 0009 and ADR 0014). It answers Daylayer,
// and nothing else, over the session bus. It keeps no history, writes no files and makes no
// network calls.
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

export default class DaylayerCompanion extends Extension {
    enable() {
        this._skipFlashUntil = 0;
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

    // Runs `answer` for Daylayer; refuses everyone else on the bus.
    _reply(invocation, signature, answer) {
        if (!this._daylayer || invocation.get_sender() !== this._daylayer) {
            invocation.return_dbus_error('org.freedesktop.DBus.Error.AccessDenied',
                'Only Daylayer may call this');
            return;
        }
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
