// SPDX-License-Identifier: GPL-3.0-or-later
// Daylayer's optional GNOME companion (ADR 0004, ADR 0009, ADR 0014, ADR 0015, ADR 0023,
// ADR 0024, ADR 0028, ADR 0037, ADR 0038, ADR 0039, ADR 0040, ADR 0042, ADR 0045 and ADR 0049). It answers
// Daylayer, and nothing else, over the session bus. It keeps no history and makes no network calls,
// and writes no file but the marker in tiling.js.
import Clutter from 'gi://Clutter';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import IBus from 'gi://IBus';
import Meta from 'gi://Meta';
import Shell from 'gi://Shell';
import St from 'gi://St';

import {Extension, InjectionManager} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import {ScreenshotService} from 'resource:///org/gnome/shell/ui/screenshot.js';

import {Actions} from './actions.js';
import {Meeting} from './meeting.js';
import {byFirst, pastesWithShift} from './pairlogic.js';
import {Pairs} from './pairs.js';
import {Tiler, plain, screens} from './tiling.js';

// These use GNOME Shell's insides. When a later GNOME moves a file they need, only that part is gone.
async function part(file, name) {
    try {
        return (await import(file))[name];
    } catch (error) {
        console.warn(`Daylayer companion: ${name}: ${error.message}`);
        return null;
    }
}
const Desktops = await part('./desktops.js', 'Desktops');
const Gestures = await part('./gestures.js', 'Gestures');
const Look = await part('./look.js', 'Look');
const Mouse = await part('./mouse.js', 'Mouse');
const barItems = await part('./topbar.js', 'barItems');

const DAYLAYER = 'io.daylayer.Daylayer';
// Notes, the video editor and others have an app of their own, such as io.daylayer.Daylayer.Notes.
const isOurs = window => `${window?.get_wm_class()}.`.startsWith(`${DAYLAYER}.`);
const NAME = 'io.daylayer.Companion';
const PATH = '/io/daylayer/Companion';
const MAX_CLIP = 100000;
const MAX_IMAGE = 20 * 1024 * 1024; // Bytes of PNG.
const SKIP_FLASH_MS = 2000;
// Where Daylayer's keys work. Those for captures also work over GNOME's menus, and the first two over
// its dialogs, but never on the lock screen.
const USUAL_MODES = Shell.ActionMode.NORMAL | Shell.ActionMode.OVERVIEW;
const UNLOCKED_MODES = Shell.ActionMode.ALL & ~(Shell.ActionMode.LOGIN_SCREEN |
    Shell.ActionMode.LOCK_SCREEN | Shell.ActionMode.UNLOCK_SCREEN);
const KEY_MODES = {
    'capture-screenshot': UNLOCKED_MODES,
    'capture-record': UNLOCKED_MODES,
    'read-text': USUAL_MODES | Shell.ActionMode.POPUP,
};
const OWNER_WAIT_MS = 200;
const PLACE_MS = 2000; // How soon Daylayer's window must open to be placed.
const TYPE_WAIT_MS = 1500; // How long the app may take to get the keyboard back.
const MAX_RICH = 500000; // Bytes of HTML or RTF.
const NEAR = 40; // Characters before and after the text cursor looked at for a snippet's keyword.
const MOST_TYPED = 4; // Characters that one report of the text may add when it is typing.
const MOST_SINCE = 12; // Characters typed after a keyword while Daylayer fills in its snippet.
const CALM_MS = 40; // Without a key press before a keyword is replaced.
const PASSWORD_HINT = 'x-kde-passwordManagerHint';

// What ends a dictation while it listens (ADR 0045); Daylayer cannot ask for other keys.
const LISTEN_KEYS = {
    enter: [['Return', 'dictate-finish'], ['KP_Enter', 'dictate-finish'],
        ['Escape', 'dictate-cancel']],
    control: [['<Control>Return', 'dictate-finish'], ['<Control>KP_Enter', 'dictate-finish'],
        ['<Control>Escape', 'dictate-cancel']],
};
const LISTEN_S = 1260; // Longer than the longest dictation.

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
    <method name="Frame">
      <arg type="u" name="window" direction="in"/>
      <arg type="s" name="json" direction="out"/>
    </method>
    <method name="Screens">
      <arg type="s" name="json" direction="out"/>
    </method>
    <method name="MoveResize">
      <arg type="u" name="window" direction="in"/>
      <arg type="i" name="x" direction="in"/>
      <arg type="i" name="y" direction="in"/>
      <arg type="i" name="width" direction="in"/>
      <arg type="i" name="height" direction="in"/>
      <arg type="b" name="done" direction="out"/>
    </method>
    <method name="ToDesktop">
      <arg type="u" name="window" direction="in"/>
      <arg type="i" name="index" direction="in"/>
      <arg type="b" name="done" direction="out"/>
    </method>
    <method name="SetLook">
      <arg type="s" name="json" direction="in"/>
    </method>
    <method name="SetTiling">
      <arg type="s" name="json" direction="in"/>
    </method>
    <method name="SetDesktops">
      <arg type="s" name="json" direction="in"/>
    </method>
    <method name="SetGestures">
      <arg type="s" name="json" direction="in"/>
    </method>
    <method name="SetMouse">
      <arg type="s" name="json" direction="in"/>
    </method>
    <method name="Mouse">
      <arg type="s" name="what" direction="in"/>
      <arg type="b" name="done" direction="out"/>
    </method>
    <method name="TurnOff">
      <arg type="s" name="uuid" direction="in"/>
      <arg type="b" name="done" direction="out"/>
    </method>
    <method name="SetMeeting">
      <arg type="s" name="words" direction="in"/>
    </method>
    <method name="SetNumbers">
      <arg type="s" name="words" direction="in"/>
      <arg type="b" name="seen" direction="out"/>
    </method>
    <method name="SetReadings">
      <arg type="s" name="words" direction="in"/>
      <arg type="s" name="json" direction="in"/>
      <arg type="b" name="seen" direction="out"/>
    </method>
    <method name="BarItems">
      <arg type="s" name="json" direction="out"/>
    </method>
    <method name="SetWidgets">
      <arg type="s" name="json" direction="in"/>
    </method>
    <method name="WidgetData">
      <arg type="s" name="json" direction="in"/>
    </method>
    <method name="ShowWidgets">
      <arg type="s" name="what" direction="in"/>
      <arg type="b" name="shown" direction="out"/>
    </method>
    <signal name="WidgetEvent">
      <arg type="s" name="json"/>
    </signal>
    <method name="Show">
      <arg type="s" name="what" direction="in"/>
      <arg type="s" name="json" direction="in"/>
      <arg type="b" name="shown" direction="out"/>
    </method>
    <method name="App">
      <arg type="s" name="id" direction="in"/>
      <arg type="s" name="what" direction="in"/>
      <arg type="b" name="done" direction="out"/>
    </method>
    <method name="BlockApps">
      <arg type="s" name="json" direction="in"/>
    </method>
    <method name="WatchFront">
      <arg type="b" name="on" direction="in"/>
    </method>
    <method name="WatchClipboard">
      <arg type="b" name="on" direction="in"/>
    </method>
    <method name="SkipFlash"/>
    <method name="GrabPairs">
      <arg type="s" name="json" direction="in"/>
      <arg type="s" name="taken" direction="out"/>
    </method>
    <method name="GrabKeys">
      <arg type="s" name="json" direction="in"/>
      <arg type="s" name="taken" direction="out"/>
    </method>
    <method name="Listening">
      <arg type="s" name="keys" direction="in"/>
    </method>
    <method name="PlaceAtCursor">
      <arg type="b" name="canType" direction="out"/>
    </method>
    <method name="CanPaste">
      <arg type="b" name="can" direction="out"/>
    </method>
    <method name="PasteThis">
      <arg type="s" name="type" direction="in"/>
      <arg type="ay" name="data" direction="in"/>
      <arg type="b" name="done" direction="out"/>
    </method>
    <method name="Paste">
      <arg type="b" name="done" direction="out"/>
    </method>
    <method name="Type">
      <arg type="s" name="text" direction="in"/>
      <arg type="b" name="typed" direction="out"/>
    </method>
    <method name="Dictated">
      <arg type="s" name="text" direction="in"/>
      <arg type="b" name="shown" direction="out"/>
    </method>
    <method name="CanType">
      <arg type="b" name="canType" direction="out"/>
    </method>
    <method name="WatchSnippets">
      <arg type="s" name="json" direction="in"/>
    </method>
    <method name="Replace">
      <arg type="s" name="text" direction="in"/>
      <arg type="b" name="typed" direction="out"/>
    </method>
    <signal name="SnippetTyped">
      <arg type="s" name="keyword"/>
    </signal>
    <signal name="ClipboardRich">
      <arg type="s" name="html"/>
      <arg type="s" name="rtf"/>
    </signal>
    <signal name="ClipboardText">
      <arg type="s" name="text"/>
    </signal>
    <signal name="ClipboardImage">
      <arg type="ay" name="png"/>
    </signal>
    <signal name="ClipboardFiles">
      <arg type="s" name="uris"/>
    </signal>
    <signal name="ClipboardFrom">
      <arg type="s" name="app"/>
      <arg type="s" name="id"/>
    </signal>
    <signal name="AppBlocked">
      <arg type="s" name="id"/>
    </signal>
    <signal name="Front">
      <arg type="s" name="id"/>
      <arg type="b" name="fullscreen"/>
    </signal>
    <signal name="WindowEvent">
      <arg type="s" name="what"/>
      <arg type="u" name="window"/>
      <arg type="s" name="app"/>
    </signal>
    <signal name="ScreensChanged"/>
    <signal name="LayoutPicked">
      <arg type="s" name="connector"/>
      <arg type="s" name="layout"/>
    </signal>
    <signal name="LayoutPickedOn">
      <arg type="s" name="connector"/>
      <arg type="i" name="desktop"/>
      <arg type="s" name="layout"/>
    </signal>
    <signal name="ModeKey">
      <arg type="s" name="id"/>
    </signal>
    <signal name="KeyPressed">
      <arg type="s" name="id"/>
      <arg type="s" name="token"/>
    </signal>
  </interface>
</node>`;

const RESTART_WAIT_MS = 10000; // How long an app may take to quit before it is started again.

// Daylayer works out where a window goes (core/window/tiling.cpp); this only puts it there.
function moveResize(window, x, y, width, height) {
    if (window.is_fullscreen())
        window.unmake_fullscreen();
    if (window.is_maximized())
        window.unmaximize();
    window.move_resize_frame(true, x, y, width, height);
}

function moveBy(window, step) {
    const workspace = global.workspace_manager.get_workspace_by_index(
        window.get_workspace().index() + step);
    if (workspace) {
        window.change_workspace(workspace);
        Main.activateWindow(window);
    }
}

// Whether the window has another one of its app in front of it, such as "Save changes?".
function hasDialog(window) {
    let found = false;
    window.foreach_transient(() => {
        found = true;
        return false; // No need to look on.
    });
    return found;
}

const ACTIONS = {
    'activate': window => Main.activateWindow(window),
    'close': window => window.delete(global.get_current_time()),
    'minimize': window => window.minimize(),
    // To the workspace shown now, above the others, without the keyboard.
    'here': window => {
        window.change_workspace(global.workspace_manager.get_active_workspace());
        window.unminimize();
        window.raise();
    },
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
    'previous-screen': window => {
        const count = global.display.get_n_monitors();
        window.move_to_monitor((window.get_monitor() + count - 1) % count);
    },
    // Every window on this screen and workspace.
    'minimize-screen': window => onWorkspace().filter(
        w => w.get_monitor() === window.get_monitor()).forEach(w => w.minimize()),
    'minimize-others': window => onWorkspace().filter(w => w !== window).forEach(
        w => w.minimize()),
    'quit-others': window => {
        const front = Shell.WindowTracker.get_default().get_window_app(window);
        runningApps().filter(app => app !== front).forEach(app => app.request_quit());
    },
};

// Those that corners and gestures have as well, by their names in actions.js.
const SHARED_ACTIONS = {
    'overview': 'overview-toggle', 'apps': 'apps', 'show-desktop': 'show-desktop',
    'notifications': 'notifications', 'quick-settings': 'quick-settings',
    'last-window': 'last-window', 'workspace-next': 'desktop-next',
    'workspace-previous': 'desktop-previous',
};

// Actions that need no window.
const GLOBAL_ACTIONS = {
    'quit-all': () => runningApps().forEach(app => app.request_quit()),
    // As the Clear button of GNOME's notification list does.
    'dismiss-notifications': () => Main.messageTray.getSources().forEach(
        source => source.destroyNonResidentNotifications()),
    // Daylayer's own notes window, which windows() leaves out. The title is the one that
    // app/qml/notes/NotesWindow.qml sets.
    'notes-above': () => global.display.get_tab_list(Meta.TabList.NORMAL_ALL, null).filter(
        w => isOurs(w) && w.get_title() === 'Daylayer Notes').forEach(
        w => w.make_above()),
    // The same for the AI chat window, whose title ends as app/qml/ai/ChatWindow.qml sets it.
    'chat-above': () => chatWindows().forEach(w => w.make_above()),
    'chat-below': () => chatWindows().forEach(w => w.unmake_above()),
    // The frozen screen of a capture, over windows that are kept above; below for a file dialog.
    'capture-above': () => captureWindows().forEach(w => w.make_above()),
    'capture-below': () => captureWindows().forEach(w => w.unmake_above()),
};

// The titles are the ones that CaptureOverlay.qml and RulerOverlay.qml in app/qml/capture/ set.
function captureWindows() {
    return global.display.get_tab_list(Meta.TabList.NORMAL_ALL, null).filter(
        w => isOurs(w) &&
            ['Daylayer capture', 'Daylayer ruler'].includes(w.get_title()));
}

function chatWindows() {
    return global.display.get_tab_list(Meta.TabList.NORMAL_ALL, null).filter(
        w => isOurs(w) && w.get_title()?.endsWith('AI chat'));
}

// Normal windows on the workspace shown now.
function onWorkspace() {
    const workspace = global.workspace_manager.get_active_workspace();
    return windows().filter(w => w.located_on_workspace(workspace));
}

// Running apps with windows, without Daylayer.
function runningApps() {
    return Shell.AppSystem.get_default().get_running().filter(
        app => !app.get_id().startsWith(`${DAYLAYER}.`));
}

const APP_ACTIONS = {
    'quit': app => app.request_quit(),
    // As GNOME's "not responding" dialog does.
    'force-quit': app => app.get_windows().forEach(w => w.kill()),
    'hide': app => app.get_windows().forEach(w => w.minimize()),
};

// `id` 0 is the window used last.
function findWindow(id) {
    return id === 0 ? windows()[0] : windows().find(w => w.get_id() === id);
}

// Last used first, without Daylayer's own.
function windows() {
    return global.display.get_tab_list(Meta.TabList.NORMAL_ALL, null).filter(
        window => !isOurs(window));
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

// Whether the text box takes plain text and hides nothing: not a password, PIN or number, and
// nothing its app calls sensitive.
function isPlainTextBox(method) {
    const purposes = [IBus.InputPurpose.FREE_FORM, IBus.InputPurpose.ALPHA, IBus.InputPurpose.URL,
        IBus.InputPurpose.EMAIL, IBus.InputPurpose.NAME];
    return purposes.includes(method._purpose) &&
        (method._hints & (IBus.InputHints.PRIVATE | IBus.InputHints.HIDDEN_TEXT)) === 0;
}

// The characters just before and after the text cursor, or null: no text box that reports its
// text, a hidden one, or a selection.
function nearCursor(method) {
    const [text, cursor, anchor] = method.getSurroundingText();
    if (text === null || cursor !== anchor || !method.currentFocus || !isPlainTextBox(method) ||
        method.hasPreedit())
        return null;
    const characters = [...text];
    return {
        before: characters.slice(Math.max(0, cursor - NEAR), cursor).join(''),
        after: characters.slice(cursor, cursor + NEAR).join(''),
    };
}

// What was typed between two looks at the same text box: '' when the cursor moved or something
// else changed.
function typedBetween(last, now) {
    if (last.after !== now.after)
        return '';
    for (let count = 1; count <= MOST_TYPED; count++) {
        const head = now.before.slice(0, -count);
        // Of a longer text only its end is known.
        if (last.before === head || ([...now.before].length === NEAR && last.before.endsWith(head)))
            return now.before.slice(-count);
    }
    return '';
}

// Whether unfinished dictated text may show in the text box: a terminal's too, but nothing hidden.
function showsDictated(method) {
    return isPlainTextBox(method) || (method._purpose === IBus.InputPurpose.TERMINAL &&
        (method._hints & IBus.InputHints.HIDDEN_TEXT) === 0);
}

export default class DaylayerCompanion extends Extension {
    enable() {
        this._skipFlashUntil = 0;
        this._closeMenu = false; // GNOME's menu that is open, once it is in the picture.
        this._dictating = false; // Unfinished dictated text shows in the text box.
        this._keyboard = null; // Made for the first Paste().
        // Where the text cursor was last reported, and in which window; never the text.
        this._caret = null;
        Main.inputMethod.connectObject('cursor-location-changed', (_method, rect) => {
            this._caret = {
                window: global.display.focus_window,
                x: rect.get_x(), y: rect.get_y(), height: rect.get_height(),
            };
        }, this);
        this._snippets = null; // {keywords, apps, afterSpace, insideWords} while they expand.
        this._snippetSignal = 0;
        this._snippetCheck = 0;
        this._near = null; // {window, before, after}: at most NEAR characters each, never kept.
        this._typed = null; // The keyword typed last: {window, text, end}.
        this._target = null; // The window that had the keyboard when a shortcut was pressed.
        this._placing = 0;
        this._placingEnd = 0;
        this._typing = 0;
        this._restarts = new Set(); // Apps to start again once they have quit.
        this._blocked = new Set(); // Apps to quit while a focus session lasts.
        this._blocking = 0;
        this._front = []; // Signals that tell which app is in front, while Daylayer wants to know.
        this._keys = new Map(); // Daylayer's shortcut ids by GNOME's action numbers.
        this._firsts = new Map(); // The same for first steps: {accelerator, choices}.
        this._listenKeys = new Map(); // What finishes and cancels a dictation, while one listens.
        this._listenEnd = 0;
        this._pairs = new Pairs({
            chosen: id => this._tellPressed(id), colors: () => this._tiler.colors,
        });
        this._accelerator = global.display.connect('accelerator-activated',
            (_display, action) => this._keyPressed(action));
        this._injections = new InjectionManager();
        this._injections.overrideMethod(ScreenshotService.prototype, '_flashAsync',
            original => {
                const companion = this;
                return function (shooter, ...args) {
                    const closeMenu = companion._closeMenu;
                    companion._closeMenu = false;
                    if (GLib.get_monotonic_time() > companion._skipFlashUntil)
                        return original.call(this, shooter, ...args);
                    companion._skipFlashUntil = 0;
                    if (!closeMenu)
                        return Promise.resolve();
                    return new Promise(resolve => {
                        shooter.connect('screenshot_taken', () => {
                            Main.panel.menuManager.activeMenu?.close();
                            resolve();
                        });
                    });
                };
            });
        this._tiler = new Tiler({
            tell: (signal, value) => this._tell(signal, value),
            windows,
        });
        this._makeDesktopParts();
        this._meeting = new Meeting(() => this._tellPressed('meeting'));
        this._numbers = new Meeting(() => this._tellPressed('monitor'), 'daylayer-numbers');
        this._widgets = null; // Made when Daylayer first asks for them.
        this._widgetsAsked = 0;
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
                this._showDictated('');
                this._watchClipboard(false);
                this._watchSnippets(null);
                this._ungrabKeys();
                this._listen('');
                this._block([]);
                this._watchFront(false);
                this._tiler.set({});
                this._tiler.show('progress', '');
                this._desktops?.set({});
                this._gestures?.set({});
                this._mouse?.destroy();
                this._meeting.set('');
                this._look?.set({});
                this._numbers.set('');
                this._clearWidgets();
            });
    }

    disable() {
        this._showDictated('');
        Main.inputMethod.disconnectObject(this);
        this._gestures?.destroy();
        this._gestures = null;
        this._mouse?.destroy();
        this._mouse = null;
        this._desktops?.destroy();
        this._desktops = null;
        this._tiler.destroy();
        this._tiler = null;
        this._meeting.set('');
        this._meeting = null;
        this._look?.destroy();
        this._look = null;
        this._numbers.set('');
        this._numbers = null;
        this._clearWidgets();
        this._widgets = null;
        this._widgetsAsked = 0;
        this._watchSnippets(null);
        this._stopPlacing();
        if (this._typing)
            GLib.source_remove(this._typing);
        this._typing = 0;
        for (const restart of this._restarts)
            restart.stop();
        this._restarts.clear();
        this._block([]);
        this._watchFront(false);
        this._caret = null;
        this._target = null;
        this._keyboard = null;
        this._injections.clear();
        this._injections = null;
        this._watchClipboard(false);
        this._ungrabKeys();
        this._listen('');
        global.display.disconnect(this._accelerator);
        Gio.bus_unwatch_name(this._watch);
        Gio.bus_unown_name(this._name);
        this._object.unexport();
        this._object = null;
        this._daylayer = null;
    }

    // Desktops by mouse and gestures. They use more of GNOME Shell's insides than the rest, so a
    // later GNOME that breaks one of them leaves the others alone; Daylayer is told by an error.
    _makeDesktopParts() {
        const make = (name, run) => {
            try {
                return run();
            } catch (error) {
                console.warn(`Daylayer companion: ${name}: ${error.message}`);
                return null;
            }
        };
        const actions = new Actions({windows: onWorkspace, pressed: id => this._pressed(id)});
        this._actions = actions;
        this._look = make('look', () => new Look());
        this._desktops = make('desktops', () => new Desktops(actions));
        this._gestures = make('gestures',
            () => new Gestures({tiler: this._tiler, actions}));
        this._mouse = make('mouse', () => new Mouse());
    }

    // A fault in the widgets turns off the widgets and nothing else.
    _clearWidgets() {
        this._widgetsAsked++; // Whatever is still being loaded is not wanted any more.
        try {
            this._widgets?.clear();
        } catch (e) {
            console.error(`Daylayer Companion: the widgets did not end well: ${e.message}`);
        }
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
                appId: app?.get_id() ?? '',
                pid: window.get_pid(),
                icon: app?.get_icon()?.to_string() ?? '',
                workspace: window.get_workspace()?.index() ?? 0,
                here: window.located_on_workspace(
                    global.workspace_manager.get_active_workspace()),
                screen: window.get_monitor(),
                frame: plain(window.get_frame_rect()),
                minimized: window.minimized,
                maximized: window.is_maximized(),
                fullscreen: window.is_fullscreen(),
                above: window.is_above(),
                everywhere: window.is_on_all_workspaces(),
                dialog: hasDialog(window),
                belongs: window.get_transient_for() !== null,
            };
        })));
    }

    // `id` 0 is the window used last.
    DoAsync([id, what], invocation) {
        this._reply(invocation, '(b)', () => {
            if (Object.hasOwn(SHARED_ACTIONS, what))
                return this._actions.run(SHARED_ACTIONS[what]);
            if (Object.hasOwn(GLOBAL_ACTIONS, what)) {
                GLOBAL_ACTIONS[what]();
                return true;
            }
            const token = /^started:(.+)$/.exec(what)?.[1];
            if (token) {
                Shell.WindowTracker.get_default().get_startup_sequences()
                    .find(sequence => sequence.get_id() === token)?.complete();
                return true;
            }
            const window = findWindow(id);
            const [, how, number] = /^(desktop|(?:follow-)?to-desktop)-([1-9])$/.exec(what) ?? [];
            if (how)
                return this._toNumber(window, how, Number(number) - 1);
            const place = /^place-(best|left|right)$/.exec(what)?.[1];
            if (window && place)
                return this._tiler.toPlace(window, place);
            if (window && what === 'restore')
                return this._tiler.restore(window);
            if (!window || !Object.hasOwn(ACTIONS, what))
                return false;
            ACTIONS[what](window);
            return true;
        });
    }

    // 'desktop' goes to desktop `index`, from 0; 'to-desktop' takes the window there, and
    // 'follow-to-desktop' does both.
    _toNumber(window, how, index) {
        if (how !== 'desktop' && (!window || !this._tiler.toDesktop(window, index)))
            return false;
        const desktop = global.workspace_manager.get_workspace_by_index(index);
        if (how === 'follow-to-desktop')
            desktop.activate_with_focus(window, global.get_current_time());
        else if (how === 'desktop')
            desktop?.activate(global.get_current_time());
        return true;
    }

    // Where the window is, and the free area of its screen, for Daylayer to work out a place.
    FrameAsync([id], invocation) {
        this._reply(invocation, '(s)', () => {
            const window = findWindow(id);
            if (!window)
                return '{}';
            return JSON.stringify({
                id: window.get_id(),
                frame: plain(window.get_frame_rect()),
                area: plain(window.get_work_area_current_monitor()),
            });
        });
    }

    // Each screen's place, the free area on it and which monitor it is, in the order of
    // ListWindows' `screen`.
    ScreensAsync(_parameters, invocation) {
        this._reply(invocation, '(s)', () => {
            const known = screens();
            return JSON.stringify(Main.layoutManager.monitors.map((monitor, index) => ({
                ...known.find(one => one.x === monitor.x && one.y === monitor.y),
                place: plain(monitor),
                area: plain(Main.layoutManager.getWorkAreaForMonitor(index)),
                scale: global.display.get_monitor_scale(index),
                primary: index === Main.layoutManager.primaryIndex,
                desktop: global.workspace_manager.get_active_workspace_index(),
            })));
        });
    }

    // Moves the window to desktop `index`, from 0, and shows it there.
    ToDesktopAsync([id, index], invocation) {
        this._reply(invocation, '(b)', () => {
            const window = findWindow(id);
            return Boolean(window) && index >= 0 && this._tiler.toDesktop(window, index);
        });
    }

    // The desktop's look, all of it in look.js: the settings, `{}` for none.
    SetLookAsync([json], invocation) {
        this._reply(invocation, null, () => this._look.set(JSON.parse(json)));
    }

    // Tiling, all of it in tiling.js: the settings and layouts, `{}` for none.
    SetTilingAsync([json], invocation) {
        this._reply(invocation, null, () => this._tiler.set(JSON.parse(json)));
    }

    // Desktops by mouse, all of it in desktops.js; `{}` for GNOME's own.
    SetDesktopsAsync([json], invocation) {
        this._reply(invocation, null, () => {
            if (!this._desktops)
                throw new Error('This part does not work with this version of GNOME');
            this._desktops.set(JSON.parse(json));
        });
    }

    // Touchpad gestures, all of it in gestures.js; `{}` for GNOME's own.
    SetGesturesAsync([json], invocation) {
        this._reply(invocation, null, () => {
            if (!this._gestures)
                throw new Error('This part does not work with this version of GNOME');
            this._gestures.set(JSON.parse(json));
        });
    }

    // Mouse tools, all of it in mouse.js; `{}` for none.
    SetMouseAsync([json], invocation) {
        this._reply(invocation, null, () => {
            if (!this._mouse)
                throw new Error('This part does not work with this version of GNOME');
            this._mouse.set(JSON.parse(json));
        });
    }

    // "find" or "next-screen", once.
    MouseAsync([what], invocation) {
        this._reply(invocation, '(b)', () => this._mouse?.run(what) ?? false);
    }

    // Turns off another extension that does the same job, when the user pressed the button for it
    // in Daylayer's settings; GNOME's Extensions app turns it on again. Never this one.
    TurnOffAsync([uuid], invocation) {
        this._reply(invocation, '(b)', () =>
            uuid !== this.uuid && Main.extensionManager.disableExtension(uuid));
    }

    // The words in the top bar about the next meeting; empty for none.
    SetMeetingAsync([words], invocation) {
        this._reply(invocation, null, () => this._meeting.set(words));
    }

    // Numbers of the resource monitor in the top bar; empty takes them away. Whether they are in
    // sight, so that Daylayer reads less often behind a film.
    SetNumbersAsync([words], invocation) {
        this._reply(invocation, '(b)', () => this._showNumbers(words));
    }

    // The same with icons: [{icon, text}], see meeting.js.
    SetReadingsAsync([words, json], invocation) {
        this._reply(invocation, '(b)', () => this._showNumbers(words, JSON.parse(json)));
    }

    _showNumbers(words, readings) {
        this._numbers.set(words, readings);
        return words !== '' && !Main.layoutManager.primaryMonitor?.inFullscreen;
    }

    // What is in the top bar now and where: [{key, name, box}].
    BarItemsAsync(_nothing, invocation) {
        this._reply(invocation, '(s)', () => {
            if (!barItems)
                throw new Error('This part does not work with this version of GNOME');
            return JSON.stringify(barItems());
        });
    }

    // The widgets on the desktop, all of them; widgets.js says what is in the JSON. Loaded only
    // now, so that a GNOME where it does not load keeps the rest of the companion.
    async SetWidgetsAsync([json], invocation) {
        if (!this._fromDaylayer(invocation))
            return;
        const asked = ++this._widgetsAsked;
        try {
            const config = JSON.parse(json);
            if (config.on && !this._widgets) {
                const {DesktopWidgets} = await import('./widgets.js');
                if (asked !== this._widgetsAsked) {
                    invocation.return_value(null);
                    return;
                }
                this._widgets = new DesktopWidgets({
                    tell: event => this._tell('WidgetEvent', new GLib.Variant('(s)', [event])),
                    screens, injections: this._injections,
                });
            }
            this._widgets?.set(config);
            invocation.return_value(null);
        } catch (error) {
            console.error(`Daylayer Companion: the desktop widgets are off: ${error.message}`);
            this._clearWidgets();
            invocation.return_dbus_error('io.daylayer.Companion.Error', error.message);
        }
    }

    WidgetDataAsync([json], invocation) {
        this._reply(invocation, null, () => this._widgets?.data(JSON.parse(json)));
    }

    // Brings the widgets above the windows, to "edit" them or to "peek" at them.
    ShowWidgetsAsync([what], invocation) {
        this._reply(invocation, '(b)', () => this._widgets?.show(what) ?? false);
    }

    // Shows the layout picker, the keyboard mode, the free grid, a layout to try, or a workspace's progress.
    ShowAsync([what, json], invocation) {
        this._reply(invocation, '(b)', () => this._tiler.show(what, json));
    }

    MoveResizeAsync([id, x, y, width, height], invocation) {
        this._reply(invocation, '(b)', () => {
            const window = findWindow(id);
            if (!window || width < 1 || height < 1)
                return false;
            this._tiler.remember(window, {x, y, width, height});
            moveResize(window, x, y, width, height);
            return true;
        });
    }

    // `id` is an app's .desktop file name.
    AppAsync([id, what], invocation) {
        this._reply(invocation, '(b)', () => {
            const app = Shell.AppSystem.get_default().lookup_app(id);
            if (!app)
                return false;
            if (what === 'restart')
                return this._restart(app);
            if (!Object.hasOwn(APP_ACTIONS, what) || app.state === Shell.AppState.STOPPED)
                return false;
            APP_ACTIONS[what](app);
            return true;
        });
    }

    // Quits the apps with these .desktop file names now and whenever they start, until the list
    // is empty again; Daylayer's focus sessions use it.
    BlockAppsAsync([json], invocation) {
        this._reply(invocation, null, () => {
            const ids = JSON.parse(json);
            this._block(Array.isArray(ids) ? ids.filter(id => typeof id === 'string') : []);
        });
    }

    _block(ids) {
        const system = Shell.AppSystem.get_default();
        if (this._blocking)
            system.disconnect(this._blocking);
        this._blocking = 0;
        this._blocked = new Set(ids);
        if (this._blocked.size === 0)
            return;
        const quit = app => {
            if (!this._blocked.has(app.get_id()) || app.state !== Shell.AppState.RUNNING)
                return false;
            app.request_quit();
            return true;
        };
        this._blocking = system.connect('app-state-changed', (_system, app) => {
            if (quit(app)) // Not for those that were open: the user did not just ask for them.
                this._tell('AppBlocked', new GLib.Variant('(s)', [app.get_id()]));
        });
        system.get_running().forEach(quit);
    }

    // Quits the app and starts it again when it has quit, if that happens soon.
    _restart(app) {
        if (app.state === Shell.AppState.STOPPED) {
            app.activate();
            return true;
        }
        const restart = {
            signal: app.connect('notify::state', () => {
                if (app.state !== Shell.AppState.STOPPED)
                    return;
                restart.stop();
                app.activate();
            }),
            timeout: GLib.timeout_add(GLib.PRIORITY_DEFAULT, RESTART_WAIT_MS, () => {
                restart.timeout = 0;
                restart.stop();
                return GLib.SOURCE_REMOVE;
            }),
            stop: () => {
                app.disconnect(restart.signal);
                if (restart.timeout)
                    GLib.source_remove(restart.timeout);
                this._restarts.delete(restart);
            },
        };
        this._restarts.add(restart);
        app.request_quit();
        return true;
    }

    // To Daylayer alone.
    _tell(signal, value) {
        if (this._daylayer)
            Gio.DBus.session.emit_signal(this._daylayer, PATH, NAME, signal, value);
    }

    // Tells which app has the keyboard and whether its window fills the screen, whenever that
    // changes: for Auto Quit and for resting Daylayer's keys (SYS-058, SYS-062). Never the title.
    WatchFrontAsync([on], invocation) {
        this._reply(invocation, null, () => this._watchFront(on));
    }

    _watchFront(on) {
        this._front.forEach(signal => global.display.disconnect(signal));
        this._front = [];
        if (!on)
            return;
        const tell = () => {
            const window = global.display.focus_window;
            if (isOurs(window))
                return; // The palette over an app: that app is still the one in use.
            const app = window && Shell.WindowTracker.get_default().get_window_app(window);
            this._tell('Front', new GLib.Variant('(sb)',
                [app?.get_id() ?? '', window?.is_fullscreen() ?? false]));
        };
        this._front = ['notify::focus-window', 'in-fullscreen-changed'].map(
            signal => global.display.connect(signal, tell));
        tell();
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
                const action = this._grabKey(accelerator, KEY_MODES[id]);
                if (action === null)
                    taken.push(id);
                else
                    this._keys.set(action, id);
            }
            return JSON.stringify(taken);
        });
    }

    // Those of two steps, after GrabKeys: {wait (ms), pairs: [{id, first, second, shown, title}]}.
    // Only the first steps are taken. Answers the ids whose first step something else has.
    GrabPairsAsync([json], invocation) {
        this._reply(invocation, '(s)', () => {
            const {wait, pairs} = JSON.parse(json);
            const taken = [];
            for (const [accelerator, choices] of byFirst(pairs)) {
                const action = this._grabKey(accelerator);
                if (action === null)
                    taken.push(...choices.map(({id}) => id));
                else
                    this._firsts.set(action, {accelerator, choices, wait});
            }
            return JSON.stringify(taken);
        });
    }

    // While a dictation listens, Enter finishes and Escape cancels it in any app: 'enter', or
    // 'control' for Ctrl with them; '' gives them back (ADR 0045).
    ListeningAsync([keys], invocation) {
        this._reply(invocation, null, () => this._listen(keys));
    }

    _listen(keys) {
        if (this._listenEnd)
            GLib.source_remove(this._listenEnd);
        this._listenEnd = 0;
        for (const action of this._listenKeys.keys())
            this._freeKey(action);
        this._listenKeys.clear();
        if (!Object.hasOwn(LISTEN_KEYS, keys))
            return;
        for (const [accelerator, id] of LISTEN_KEYS[keys]) {
            const action = this._grabKey(accelerator);
            if (action !== null)
                this._listenKeys.set(action, id);
        }
        // Should Daylayer hang, the keys come back by themselves.
        this._listenEnd = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, LISTEN_S, () => {
            this._listenEnd = 0;
            this._listen('');
            return GLib.SOURCE_REMOVE;
        });
    }

    // GNOME's number for the shortcut, or null when something else has the keys.
    _grabKey(accelerator, modes = USUAL_MODES) {
        const action = global.display.grab_accelerator(accelerator, Meta.KeyBindingFlags.NONE);
        if (action === Meta.KeyBindingAction.NONE)
            return null;
        Main.wm.allowKeybinding(Meta.external_binding_name_for_action(action),
            modes);
        return action;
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
                if (!isOurs(window))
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
            this._showDictated('');
            invocation.return_value(new GLib.Variant('(b)', [false]));
            return;
        }
        const deadline = GLib.get_monotonic_time() + TYPE_WAIT_MS * 1000;
        this._typing = GLib.timeout_add(GLib.PRIORITY_DEFAULT, 50, () => {
            const back = global.display.focus_window === target.window &&
                Main.inputMethod.currentFocus !== null;
            if (!back && GLib.get_monotonic_time() < deadline)
                return GLib.SOURCE_CONTINUE;
            this._showDictated(''); // The finished text takes its place.
            if (back)
                Main.inputMethod.commit(text);
            this._typing = 0;
            invocation.return_value(new GLib.Variant('(b)', [back]));
            return GLib.SOURCE_REMOVE;
        });
    }

    // Shows `text`, what a dictation has understood so far, in the text box that Type() will type
    // into, marked by the app as unfinished; '' takes it away. Nothing of it is typed. Answers
    // whether it shows there: not in a password box, nor in another window (ADR 0047).
    DictatedAsync([text], invocation) {
        this._reply(invocation, '(b)', () => this._showDictated(text));
    }

    _showDictated(text) {
        const method = Main.inputMethod;
        const here = method.currentFocus !== null && this._target?.canType === true &&
            global.display.focus_window === this._target.window && showsDictated(method);
        if (text !== '' && here) {
            const end = [...text].length;
            method.set_preedit_text(text, end, end, Clutter.PreeditResetMode.CLEAR);
            this._dictating = true;
            return true;
        }
        // A text box that lost the keyboard has dropped it by itself.
        if (this._dictating && method.currentFocus !== null)
            method.set_preedit_text(null, 0, 0, Clutter.PreeditResetMode.CLEAR);
        this._dictating = false;
        return false;
    }

    // Whether Paste() has a window to paste into: the one that had the keyboard when the shortcut
    // was pressed (ADR 0041).
    CanPasteAsync(_parameters, invocation) {
        this._reply(invocation, '(b)', () => this._pasteTarget() !== null);
    }

    _pasteTarget() {
        const window = this._target?.window;
        return window && !isOurs(window) && findWindow(window.get_id()) === window
            ? window : null;
    }

    // Presses Ctrl+V once, for what the user has just picked and Daylayer has copied, in the window
    // that had the keyboard when the shortcut was pressed: once it has the keyboard back, and only
    // then. For the apps that Type() cannot reach, and for pictures and files (ADR 0041).
    PasteAsync(_parameters, invocation) {
        if (!this._fromDaylayer(invocation))
            return;
        const window = this._pasteTarget();
        this._target = null; // Once per shortcut.
        this._pasteInto(window, done => invocation.return_value(new GLib.Variant('(b)', [done])));
    }

    // Copies a clip that the user picked in the menu of Daylayer's icon in the top bar, which has
    // no window that could copy, and pastes it into the window they are in (ADR 0041).
    PasteThisAsync([type, data], invocation) {
        if (!this._fromDaylayer(invocation))
            return;
        const window = global.display.focus_window;
        St.Clipboard.get_default().set_content(St.ClipboardType.CLIPBOARD, type, new GLib.Bytes(data));
        this._pasteInto(isOurs(window) ? null : window,
            done => invocation.return_value(new GLib.Variant('(b)', [done])));
    }

    _pasteInto(window, answer) {
        if (!window || this._typing) {
            answer(false);
            return;
        }
        const {CONTROL_MASK, SHIFT_MASK, MOD1_MASK, SUPER_MASK, MOD4_MASK} = Clutter.ModifierType;
        const held = CONTROL_MASK | SHIFT_MASK | MOD1_MASK | SUPER_MASK | MOD4_MASK;
        const deadline = GLib.get_monotonic_time() + TYPE_WAIT_MS * 1000;
        let ready = false;
        this._typing = GLib.timeout_add(GLib.PRIORITY_DEFAULT, 50, () => {
            // A key the user still holds would make another shortcut of it.
            const back = global.display.focus_window === window && Main.modalCount === 0 &&
                !(global.get_pointer()[2] & held);
            const wait = !back || !ready; // One round more, so that the app knows of its focus.
            ready = back;
            if (wait && GLib.get_monotonic_time() < deadline)
                return GLib.SOURCE_CONTINUE;
            this._typing = 0;
            if (back)
                this._pressPaste(pastesWithShift(window.get_wm_class()));
            answer(back);
            return GLib.SOURCE_REMOVE;
        });
    }

    // shortcut: a layout without the letter V, such as Hindi, pastes nothing; what was picked is
    // copied all the same. Press the key by its place there if someone asks.
    _pressPaste(shift) {
        this._keyboard ??= Clutter.get_default_backend().get_default_seat()
            .create_virtual_device(Clutter.InputDeviceType.KEYBOARD_DEVICE);
        const keys = [Clutter.KEY_Control_L, ...shift ? [Clutter.KEY_Shift_L] : [], Clutter.KEY_v];
        const press = (key, state) =>
            this._keyboard.notify_keyval(GLib.get_monotonic_time(), key, state);
        keys.forEach(key => press(key, Clutter.KeyState.PRESSED));
        keys.reverse().forEach(key => press(key, Clutter.KeyState.RELEASED));
    }

    // Whether Type() can type into the window used last: it had a text box when Daylayer's
    // shortcut was pressed (ADR 0024). Unlike PlaceAtCursor(), it moves nothing.
    CanTypeAsync(_parameters, invocation) {
        this._reply(invocation, '(b)', () =>
            Boolean(this._target?.canType) && findWindow(0) === this._target.window);
    }

    // Reports when one of these snippet keywords was typed (ADR 0023): {keywords, apps (names or
    // ids that are left alone), afterSpace, dropEnd (what followed is left out), insideWords}. No
    // keywords end it.
    WatchSnippetsAsync([json], invocation) {
        this._reply(invocation, null, () => this._watchSnippets(JSON.parse(json)));
    }

    _watchSnippets(wanted) {
        const method = Main.inputMethod;
        if (this._snippetSignal)
            method.disconnect(this._snippetSignal);
        if (this._snippetCheck)
            GLib.source_remove(this._snippetCheck);
        this._snippetSignal = 0;
        this._snippetCheck = 0;
        this._near = null;
        this._typed = null;
        this._snippets = null;
        const keywords = (wanted?.keywords ?? []).filter(word => typeof word === 'string' && word);
        if (keywords.length === 0)
            return;
        this._snippets = {
            keywords: keywords.sort((a, b) => b.length - a.length), // The longest that fits.
            apps: new Set((wanted.apps ?? []).map(app => String(app).trim().toLowerCase())),
            afterSpace: Boolean(wanted.afterSpace),
            dropEnd: Boolean(wanted.dropEnd),
            insideWords: Boolean(wanted.insideWords),
        };
        // The app tells the input method the text around its cursor. Keys are neither read nor
        // held back. Looked at a moment later: the kind of text box may come after its text.
        this._snippetSignal = method.connect('surrounding-text-set', () => {
            if (this._snippetCheck)
                return;
            this._snippetCheck = GLib.idle_add(GLib.PRIORITY_HIGH, () => {
                this._snippetCheck = 0;
                this._lookForSnippet();
                return GLib.SOURCE_REMOVE;
            });
        });
    }

    _lookForSnippet() {
        const window = global.display.focus_window;
        const near = window && !this._leavesAlone(window) ? nearCursor(Main.inputMethod) : null;
        const last = this._near;
        this._near = near && {window, ...near};
        if (!near || last?.window !== window || !this._daylayer)
            return;
        const typed = typedBetween(last, near);
        if (typed === '')
            return;
        // Fast typing: more than one character may have come at once.
        let found = null;
        for (let since = typed.length - 1; since >= 0 && !found; since--)
            found = this._keywordAt(near.before.slice(0, near.before.length - since));
        if (!found)
            return;
        const [keyword, end] = found;
        this._typed = {window, text: keyword, end};
        // For the picker, should the snippet have something to ask.
        const caret = this._caret?.window === window ? this._caret : null;
        if (caret)
            this._target = {window, canType: true, x: caret.x, y: caret.y, height: caret.height};
        Gio.DBus.session.emit_signal(this._daylayer, PATH, NAME, 'SnippetTyped',
            new GLib.Variant('(s)', [keyword]));
    }

    // The keyword that `before` ends with, and what must follow it; null when there is none.
    _keywordAt(before) {
        const {keywords, afterSpace, insideWords} = this._snippets;
        const end = afterSpace ? before.match(/[\s.,;:!?)]$/)?.[0] : '';
        if (end === undefined)
            return null;
        const text = before.slice(0, before.length - end.length);
        const keyword = keywords.find(word => text.endsWith(word) && (insideWords ||
            !/^[\p{L}\p{N}]/u.test(word) ||
            !/[\p{L}\p{N}_]$/u.test(text.slice(0, -word.length))));
        return keyword ? [keyword, end] : null;
    }

    _leavesAlone(window) {
        const app = Shell.WindowTracker.get_default().get_window_app(window);
        const id = app?.get_id()?.toLowerCase() ?? '';
        const {apps} = this._snippets;
        return apps.has(id) || apps.has(id.replace(/\.desktop$/, '')) ||
            apps.has(app?.get_name()?.toLowerCase() ?? '');
    }

    // Puts `text` in place of the keyword that SnippetTyped() reported last, if it is still right
    // before the cursor of the same window, give or take what was typed since. Once per keyword.
    ReplaceAsync([text], invocation) {
        if (!this._fromDaylayer(invocation))
            return;
        const typed = this._typed;
        this._typed = null;
        const answer = done => invocation.return_value(new GLib.Variant('(b)', [done]));
        if (!typed || !text || text.length > MAX_CLIP || this._typing) {
            answer(false);
            return;
        }
        const method = Main.inputMethod;
        const replace = () => {
            const near = global.display.focus_window === typed.window ? nearCursor(method) : null;
            const wanted = typed.text + typed.end;
            const at = near ? near.before.lastIndexOf(wanted) : -1;
            const since = at < 0 ? '' : near.before.slice(at + wanted.length);
            if (at < 0 || since.length > MOST_SINCE)
                return false;
            const count = [...wanted + since].length;
            this._near = null; // What comes now is not typing.
            method.delete_surrounding(-count, count);
            method.commit(text + (this._snippets?.dropEnd ? '' : typed.end) + since);
            return true;
        };
        // Between two keys: one still on its way to the app would make this delete the wrong
        // characters. When Daylayer's picker has the keyboard, also until the window has it back.
        const here = global.display.focus_window === typed.window;
        const idle = global.backend.get_core_idle_monitor();
        const deadline = GLib.get_monotonic_time() + TYPE_WAIT_MS * 1000;
        this._typing = GLib.timeout_add(GLib.PRIORITY_DEFAULT, 10, () => {
            const calm = idle.get_idletime() >= CALM_MS;
            const done = calm && replace();
            if (!done && !(calm && here) && GLib.get_monotonic_time() < deadline)
                return GLib.SOURCE_CONTINUE;
            this._typing = 0;
            answer(done);
            return GLib.SOURCE_REMOVE;
        });
    }

    _ungrabKeys() {
        this._pairs.stop();
        for (const action of [...this._keys.keys(), ...this._firsts.keys()])
            this._freeKey(action);
        this._keys.clear();
        this._firsts.clear();
    }

    _freeKey(action) {
        Main.wm.allowKeybinding(Meta.external_binding_name_for_action(action),
            Shell.ActionMode.NONE);
        global.display.ungrab_accelerator(action);
    }

    _keyPressed(action) {
        if (!this._daylayer)
            return;
        const listening = this._listenKeys.get(action);
        if (listening) {
            this._listen(''); // Once; and the text goes where the dictation began, so no _aim().
            this._tellPressed(listening);
            return;
        }
        const id = this._overGnome(this._keys.get(action));
        const pair = this._firsts.get(action);
        if (id !== undefined) {
            this._pressed(id);
        } else if (pair) {
            this._aim(); // While the window still has the keyboard.
            this._pairs.start(pair.accelerator, pair.choices, pair.wait);
        }
    }

    // What a capture's shortcut means while a menu or a dialog of GNOME is open, which would keep
    // the mouse and the keys from Daylayer's frozen screen. The menu closes once it is in the
    // picture; over a dialog the whole screen is kept at once (CAP-001).
    _overGnome(id) {
        if (!Object.hasOwn(KEY_MODES, id ?? '') || Main.modalCount === 0 || Main.overview.visible)
            return id;
        if (Main.panel.menuManager.activeMenu) {
            if (id === 'capture-record')
                Main.panel.menuManager.activeMenu.close();
            else
                this._closeMenu = true;
            return id;
        }
        return id === 'capture-screenshot' ? 'capture-whole' : id;
    }

    // A shortcut, a gesture or a corner.
    _pressed(id) {
        this._aim();
        this._tellPressed(id);
    }

    // Remembers what the next command is for.
    _aim() {
        // Where the text cursor is, if the window with the keyboard reported it, else the pointer.
        const window = global.display.focus_window;
        const caret = this._caret?.window === window && Main.inputMethod.currentFocus
            ? this._caret : null;
        const [pointerX, pointerY] = global.get_pointer();
        this._target = caret
            ? {window, canType: true, x: caret.x, y: caret.y, height: caret.height}
            : {window, canType: false, x: pointerX, y: pointerY, height: 0};
    }

    _tellPressed(id) {
        if (!this._daylayer)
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
            // The app that had the keyboard when it was copied: its name and id only, for the
            // history's source line and the apps the user leaves out.
            const front = global.display.focus_window;
            const app = front && Shell.WindowTracker.get_default().get_window_app(front);
            const from = [app?.get_name() ?? '', app?.get_id() ?? ''];
            // Each copy goes to Daylayer alone, right after where it came from: other programs on
            // the bus do not see it.
            const send = (signal, value) => {
                if (!this._daylayer || !this._clipboard)
                    return;
                Gio.DBus.session.emit_signal(this._daylayer, PATH, NAME, 'ClipboardFrom',
                    new GLib.Variant('(ss)', from));
                Gio.DBus.session.emit_signal(this._daylayer, PATH, NAME, signal, value);
            };
            // Files, as a file manager copies them.
            if (types.includes('text/uri-list')) {
                St.Clipboard.get_default().get_content(St.ClipboardType.CLIPBOARD, 'text/uri-list', (_clipboard, bytes) => {
                    const uris = bytes && bytes.get_size() <= MAX_CLIP
                        ? new TextDecoder().decode(bytes.toArray()) : '';
                    const lines = uris.split(/\r?\n/).filter(line => line && !line.startsWith('#'));
                    if (lines.length > 0 && lines.every(line => line.startsWith('file://')))
                        send('ClipboardFiles', new GLib.Variant('(s)', [lines.join('\n')]));
                    else
                        this._sendText(send, types);
                });
                return;
            }
            // A picture, when there is no text with it.
            if (types.includes('image/png') && !types.some(t => t.startsWith('text/plain'))) {
                St.Clipboard.get_default().get_content(St.ClipboardType.CLIPBOARD, 'image/png', (_clipboard, bytes) => {
                    const size = bytes ? bytes.get_size() : 0;
                    if (size > 0 && size <= MAX_IMAGE) {
                        send('ClipboardImage',
                            GLib.Variant.new_tuple([GLib.Variant.new_from_bytes(new GLib.VariantType('ay'), bytes, true)]));
                    }
                });
                return;
            }
            this._sendText(send, types);
        });
    }

    // A text, right after its HTML and RTF when it has them.
    _sendText(send, types) {
        const read = (type, next) => {
            if (!types.includes(type)) {
                next('');
                return;
            }
            St.Clipboard.get_default().get_content(St.ClipboardType.CLIPBOARD, type, (_clipboard, bytes) => {
                const size = bytes ? bytes.get_size() : 0;
                next(size > 0 && size <= MAX_RICH ? new TextDecoder().decode(bytes.toArray()) : '');
            });
        };
        read('text/html', html => read('text/rtf', rtf => {
            if (html || rtf)
                send('ClipboardRich', new GLib.Variant('(ss)', [html, rtf]));
            this._sendPlainText(send);
        }));
    }

    _sendPlainText(send) {
        St.Clipboard.get_default().get_text(St.ClipboardType.CLIPBOARD, (_clipboard, text) => {
            if (text && text.length <= MAX_CLIP)
                send('ClipboardText', new GLib.Variant('(s)', [text]));
        });
    }
}
