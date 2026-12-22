// SPDX-License-Identifier: GPL-3.0-or-later
// GNOME's overview with small desktops at a side of the screen and the dash at the top or gone
// (WRK-111, WRK-113, ADR 0037). GNOME goes on drawing its overview: this only makes the room it
// uses smaller and stands beside it. The small desktops are GNOME's own WorkspaceThumbnail, which
// already shows windows, takes windows dropped on it and lets them be dragged out.
import Clutter from 'gi://Clutter';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import Meta from 'gi://Meta';
import Pango from 'gi://Pango';
import St from 'gi://St';

import {InjectionManager} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Background from 'resource:///org/gnome/shell/ui/background.js';
import * as DND from 'resource:///org/gnome/shell/ui/dnd.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import {ControlsState} from 'resource:///org/gnome/shell/ui/overviewControls.js';
import {ThumbnailsBox, WorkspaceThumbnail}
    from 'resource:///org/gnome/shell/ui/workspaceThumbnail.js';

import {cutSide, movedEntry} from './geometry.js';

const SIDES = ['left', 'right', 'top', 'bottom'];
const PADDING = 10;
const FRAME = 3;
const CAPTION = 24;
const SPACING = 12;
const LEAST = 300; // Pixels that must be left for the windows.
const DASH_PART = 0.16; // Of the screen's height at most, as GNOME has it.
const FADE_MS = 150;

const px = size => size * St.ThemeContext.get_for_stage(global.stage).scale_factor;
// In place of the dash while GNOME lays out the rest.
const NO_DASH = {setMaxSize() {}, get_preferred_height: () => [0, 0], allocate() {}};

// The names of the desktops are GNOME's own setting, which its other parts show as well.
export class DesktopNames {
    constructor() {
        this.settings = new Gio.Settings({schema_id: 'org.gnome.desktop.wm.preferences'});
    }

    of(index, word) {
        return this.settings.get_strv('workspace-names')[index]?.trim() || `${word} ${index + 1}`;
    }

    // Only if the user has given names.
    _change(run) {
        const names = this.settings.get_strv('workspace-names');
        if (names.length > 0)
            this.settings.set_strv('workspace-names', run(names));
    }

    move(from, to) {
        this._change(names => movedEntry(names, from, to));
    }

    remove(index) {
        this._change(names => names.filter((_name, at) => at !== index));
    }
}

const isDynamic = () => Meta.prefs_get_dynamic_workspaces();

class Strip {
    // `width` and `height` of one small desktop; `lies` when they stand side by side.
    constructor({width, height, lies, showNames, colors, texts, names}) {
        Object.assign(this, {width, height, lies, _showNames: showNames, _colors: colors,
            _texts: texts, _names: names});
        this._monitor = Main.layoutManager.primaryIndex;
        this._items = [];
        this._rebuild = 0;
        this._rect = null;
        const {AUTOMATIC, NEVER} = St.PolicyType;
        this._list = new St.BoxLayout({
            orientation: lies ? Clutter.Orientation.HORIZONTAL : Clutter.Orientation.VERTICAL,
            style: `spacing: ${PADDING}px;`,
        });
        this.actor = new St.ScrollView({
            child: this._list, hscrollbar_policy: lies ? AUTOMATIC : NEVER,
            vscrollbar_policy: lies ? NEVER : AUTOMATIC, opacity: 0,
        });
        Main.layoutManager.overviewGroup.add_child(this.actor);
        global.workspace_manager.connectObject(
            'notify::n-workspaces', () => this._later(),
            'workspaces-reordered', () => this._later(),
            'active-workspace-changed', () => this._mark(), this);
        names.settings.connectObject('changed::workspace-names', () => this._later(), this);
        Main.overview.connectObject('windows-restacked', (_overview, order) =>
            this._items.forEach(item => item.thumbnail.syncStacking(order)), this);
        this._fill();
    }

    destroy() {
        if (this._rebuild)
            GLib.source_remove(this._rebuild);
        this._rebuild = 0;
        global.workspace_manager.disconnectObject(this);
        this._names.settings.disconnectObject(this);
        Main.overview.disconnectObject(this);
        this.actor.destroy();
    }

    // Later, as a drop may still be going on.
    _later() {
        this._rebuild ||= GLib.idle_add(GLib.PRIORITY_DEFAULT, () => {
            this._rebuild = 0;
            this._fill();
            return GLib.SOURCE_REMOVE;
        });
    }

    _fill() {
        this._list.destroy_all_children();
        const manager = global.workspace_manager;
        this._items = Array.from({length: manager.n_workspaces},
            (_one, index) => this._item(manager.get_workspace_by_index(index), index));
        this._items.forEach(item => this._list.add_child(item.actor));
        this._mark();
        this.place(this._rect);
    }

    // In the middle of `rect`, and no longer than its desktops need.
    place(rect) {
        this._rect = rect;
        if (!rect)
            return;
        const count = this._items.length;
        const each = this.lies ? this.width + 2 * px(FRAME)
            : this.height + 2 * px(FRAME) + px(CAPTION);
        const wanted = count * each + (count - 1) * px(PADDING);
        const length = Math.min(wanted, this.lies ? rect.width : rect.height);
        if (this.lies) {
            this.actor.set_position(rect.x + Math.round((rect.width - length) / 2), rect.y);
            this.actor.set_size(length, rect.height);
        } else {
            this.actor.set_position(rect.x, rect.y + Math.round((rect.height - length) / 2));
            this.actor.set_size(rect.width, length);
        }
    }

    _mark() {
        const active = global.workspace_manager.get_active_workspace();
        for (const {frame, desktop} of this._items) {
            const color = desktop === active ? this._colors.accent : 'transparent';
            frame.style = `border: ${FRAME}px solid ${color}; border-radius: 10px;`;
        }
    }

    // GNOME's small desktops have none, so an empty one could not be seen. The picture is shared.
    _wallpaper(area, by) {
        const monitor = Main.layoutManager.monitors[this._monitor];
        const scale = [this.width / area.width, this.height / area.height];
        const clip = new Clutter.Actor({
            x: by, y: by, width: this.width, height: this.height, clip_to_allocation: true,
        });
        const inside = new Clutter.Actor({
            x: (monitor.x - area.x) * scale[0], y: (monitor.y - area.y) * scale[1],
            scale_x: scale[0], scale_y: scale[1],
        });
        clip.add_child(inside);
        const manager = new Background.BackgroundManager({
            container: inside, monitorIndex: this._monitor, controlPosition: false,
        });
        clip.connect('destroy', () => manager.destroy());
        return clip;
    }

    _item(desktop, index) {
        const area = Main.layoutManager.getWorkAreaForMonitor(this._monitor);
        const by = px(FRAME);
        const thumbnail = new WorkspaceThumbnail(desktop, this._monitor);
        thumbnail.set_position(by, by);
        thumbnail.set_size(this.width, this.height);
        thumbnail.setScale(this.width / area.width, this.height / area.height);
        const name = this._names.of(index, this._texts.desktop ?? '');
        const frame = new St.Widget({
            reactive: true, track_hover: true, accessible_name: name,
            width: this.width + 2 * by, height: this.height + 2 * by,
        });
        frame.add_child(this._wallpaper(area, by));
        frame.add_child(thumbnail);
        const click = new Clutter.ClickGesture();
        click.connect('recognize', () => thumbnail.activate(Clutter.get_current_event_time()));
        frame.add_action(click);
        frame._delegate = this._takes(desktop, thumbnail);
        // The last one is always empty, and GNOME would make it again.
        const last = index === global.workspace_manager.n_workspaces - 1;
        if (global.workspace_manager.n_workspaces > 1 && !(isDynamic() && last))
            this._addClose(frame, desktop, name);
        const actor = new St.BoxLayout({orientation: Clutter.Orientation.VERTICAL});
        actor.add_child(frame);
        actor.add_child(this._caption(desktop, this._showNames ? name : `${index + 1}`));
        return {actor, frame, desktop, thumbnail};
    }

    // Windows and apps go where GNOME puts them; another desktop changes places.
    _takes(desktop, thumbnail) {
        return {
            handleDragOver: (source, actor, _x, _y, time) => {
                if (!source.desktop)
                    return thumbnail.handleDragOverInternal(source, actor, time);
                return source.desktop === desktop
                    ? DND.DragMotionResult.CONTINUE : DND.DragMotionResult.MOVE_DROP;
            },
            acceptDrop: (source, actor, _x, _y, time) => {
                if (!source.desktop)
                    return thumbnail.acceptDropInternal(source, actor, time);
                const from = source.desktop.index();
                const count = global.workspace_manager.n_workspaces;
                const to = Math.min(desktop.index(), count - (isDynamic() ? 2 : 1));
                if (from === to || to < 0)
                    return false;
                global.workspace_manager.reorder_workspace(source.desktop, to);
                this._names.move(from, to);
                return true;
            },
        };
    }

    // It is there for the pointer and for the Tab key.
    _addClose(frame, desktop, name) {
        const size = px(22);
        const close = new St.Button({
            child: new St.Icon({icon_name: 'window-close-symbolic', icon_size: 12}),
            accessible_name: `${this._texts.close ?? ''} ${name}`, can_focus: true, opacity: 0,
            width: size, height: size, x: this.width - size, y: px(FRAME + 4),
            style: `background-color: ${this._colors.surface}; color: ${this._colors.text};` +
                'border-radius: 11px;',
        });
        const show = () => {
            close.opacity = frame.hover || close.has_key_focus() ? 255 : 0;
        };
        frame.connect('notify::hover', show);
        close.connect('key-focus-in', show);
        close.connect('key-focus-out', show);
        // Its windows go to the desktop beside, as GNOME does it.
        close.connect('clicked', () => {
            const index = desktop.index();
            global.workspace_manager.remove_workspace(desktop, global.get_current_time());
            this._names.remove(index);
        });
        frame.add_child(close);
    }

    // The desktop is dragged by its name: a drag on its picture takes a window.
    _caption(desktop, words) {
        const style = `font-size: 9pt; color: ${this._colors.text};`;
        const label = new St.Label({text: words, style, y_align: Clutter.ActorAlign.CENTER});
        label.clutter_text.ellipsize = Pango.EllipsizeMode.END;
        const caption = new St.Bin({
            child: label, reactive: true, width: this.width + 2 * px(FRAME), height: px(CAPTION),
        });
        caption._delegate = {
            desktop,
            getDragActor: () => new St.Label({
                text: words,
                style: `${style} background-color: ${this._colors.surface}; padding: 8px 14px;` +
                    'border-radius: 10px;',
            }),
        };
        DND.makeDraggable(caption);
        return caption;
    }
}

export class OverviewParts {
    constructor(names) {
        this._names = names;
        this._side = '';
        this._dash = 'gnome';
        this._injections = null;
        this._strip = null;
        this._rect = null;
        this._placing = 0;
        this._hidDash = false;
    }

    get _controls() {
        return Main.overview._overview.controls;
    }

    // {strip: 'gnome', 'hidden' or a side, stripSize (percent of the screen's width), stripNames,
    // dash: 'gnome', 'top' or 'hidden', colors, texts}; null gives GNOME's overview back.
    set(config) {
        this._clear();
        if (!config || (config.strip === 'gnome' && config.dash === 'gnome'))
            return;
        this._config = config;
        this._side = SIDES.includes(config.strip) ? config.strip : '';
        this._dash = config.dash;
        const controls = this._controls;
        this._injections = new InjectionManager();
        const layout = Object.getPrototypeOf(controls.layout_manager);
        const cut = (...args) => this._cut(...args);
        this._injections.overrideMethod(layout, '_computeWorkspacesBoxForState', original =>
            function (state, ...rest) {
                return cut(this, state, original.call(this, state, ...rest));
            });
        this._injections.overrideMethod(layout, '_getAppDisplayBoxForState', original =>
            function (state, ...rest) {
                return cut(this, state, original.call(this, state, ...rest), true);
            });
        if (config.strip !== 'gnome') {
            this._injections.overrideMethod(ThumbnailsBox.prototype, '_updateShouldShow', () =>
                function () {
                    if (!this._shouldShow)
                        return;
                    this._shouldShow = false;
                    this.notify('should-show');
                });
            controls._thumbnailsBox._updateShouldShow();
        }
        if (this._dash !== 'gnome')
            this._moveDash(layout);
        if (this._side) {
            Main.overview.connectObject('showing', () => this._show(),
                'hidden', () => this._hide(), this);
            if (Main.overview.visible)
                this._show();
        }
        controls.layout_manager.layout_changed();
    }

    _clear() {
        Main.overview.disconnectObject(this);
        this._hide();
        if (this._placing)
            global.compositor.get_laters().remove(this._placing);
        this._placing = 0;
        this._rect = null;
        if (!this._injections)
            return;
        this._injections.clear();
        this._injections = null;
        this._side = '';
        const controls = this._controls;
        if (this._hidDash)
            controls.dash.show();
        this._hidDash = false;
        controls._thumbnailsBox._updateShouldShow();
        controls.layout_manager.layout_changed();
    }

    _size() {
        const monitor = Main.layoutManager.primaryIndex;
        const area = Main.layoutManager.getWorkAreaForMonitor(monitor);
        const percent = Math.max(5, Math.min(30, Number(this._config.stripSize) || 12));
        const width = Math.round(Main.layoutManager.monitors[monitor].width * percent / 100);
        return {width, height: Math.round(width * area.height / area.width)};
    }

    // The room that is left beside the strip for the windows, or the apps.
    _cut(layout, state, box, forApps = false) {
        if (state === ControlsState.HIDDEN && !forApps) {
            const area = layout._daylayerArea; // Without the dash that is at the top.
            if (area) {
                box.set_origin(...area.get_origin());
                box.set_size(...area.get_size());
            }
            return box;
        }
        const lies = this._side === 'top' || this._side === 'bottom';
        if (!this._side || (lies && (forApps || state === ControlsState.APP_GRID)))
            return box;
        const {width, height} = this._size();
        const depth = 2 * px(FRAME + PADDING) + (lies ? height + px(CAPTION) : width);
        const area = layout._workAreaBox;
        const {strip, rest} = cutSide(this._side, {
            x1: Math.max(box.x1, area.x1), x2: Math.min(box.x2, area.x2), y1: box.y1, y2: box.y2,
        }, depth, px(SPACING));
        if (rest.x2 - rest.x1 < px(LEAST) || rest.y2 - rest.y1 < px(LEAST) / 2)
            return box; // A small screen: over the windows then.
        if (state === ControlsState.WINDOW_PICKER && !forApps) {
            this._placeLater(strip);
            const by = px(SPACING); // Desktops below each other fill all of their room.
            const right = this._side === 'left' ? by : 0;
            const left = this._side === 'right' ? by : 0;
            rest.x1 += left;
            rest.x2 -= right;
            rest.y1 += by;
            rest.y2 -= by;
        }
        box.set_origin(rest.x1, rest.y1);
        box.set_size(rest.x2 - rest.x1, rest.y2 - rest.y1);
        return box;
    }

    // Once GNOME has laid out its own: nothing may move while it does.
    _placeLater({x1, y1, x2, y2}) {
        const {x, y} = Main.layoutManager.primaryMonitor;
        const rect = {
            x: Math.round(x + x1), y: Math.round(y + y1), width: Math.round(x2 - x1),
            height: Math.round(y2 - y1),
        };
        if (JSON.stringify(rect) === JSON.stringify(this._rect))
            return;
        this._rect = rect;
        this._placing ||= global.compositor.get_laters().add(Meta.LaterType.BEFORE_REDRAW, () => {
            this._placing = 0;
            this._strip?.place(this._inner());
            return GLib.SOURCE_REMOVE;
        });
    }

    _inner() {
        const by = px(PADDING);
        const rect = this._rect;
        return rect && {x: rect.x + by, y: rect.y + by,
            width: rect.width - 2 * by, height: rect.height - 2 * by};
    }

    _show() {
        if (this._strip)
            return;
        const {stripNames, colors, texts} = this._config;
        this._strip = new Strip({
            ...this._size(), lies: this._side === 'top' || this._side === 'bottom',
            showNames: stripNames, colors, texts, names: this._names,
        });
        this._strip.place(this._inner());
        const controls = this._controls;
        controls._stateAdjustment.connectObject('notify::value', () => this._fade(0), this);
        controls._searchController.connectObject('notify::search-active',
            () => this._fade(FADE_MS), this);
        this._fade(0);
    }

    _hide() {
        if (!this._strip)
            return;
        this._controls._stateAdjustment.disconnectObject(this);
        this._controls._searchController.disconnectObject(this);
        this._strip.destroy();
        this._strip = null;
    }

    // It comes and goes with the windows; beside the apps it stays if it is at a side.
    _fade(duration) {
        const {lies, actor} = this._strip;
        const {value} = this._controls._stateAdjustment;
        const searching = this._controls._searchController.searchActive;
        let shown = Math.min(1, value);
        if (lies)
            shown = searching ? 0 : Math.max(0, Math.min(value, 2 - value));
        actor.reactive = shown > 0;
        if (shown > 0)
            actor.show();
        actor.ease({
            opacity: Math.round(255 * shown), duration, mode: Clutter.AnimationMode.EASE_OUT_QUAD,
            onComplete: () => {
                actor.visible = shown > 0;
            },
        });
    }

    // GNOME lays out everything as if there were no dash, lower down when ours goes to the top.
    _moveDash(layout) {
        const hidden = this._dash === 'hidden';
        const {dash} = this._controls;
        if (hidden && dash.visible) {
            dash.hide();
            this._hidDash = true;
        }
        this._injections.overrideMethod(layout, 'vfunc_allocate', original =>
            function (container, box) {
                const own = this._dash;
                const area = this._workAreaBox;
                const width = box.get_width();
                let height = 0;
                if (!hidden) {
                    const free = box.get_height() - area.y1;
                    const most = Math.round(free * DASH_PART);
                    own.setMaxSize(width, most);
                    height = Math.min(own.get_preferred_height(width)[1], most);
                }
                this._dash = NO_DASH;
                this._daylayerArea = area;
                this._workAreaBox = area.copy();
                this._workAreaBox.y1 += height;
                try {
                    original.call(this, container, box);
                } finally {
                    this._dash = own;
                    this._workAreaBox = area;
                    this._daylayerArea = null;
                }
                if (hidden)
                    return;
                const place = new Clutter.ActorBox();
                place.set_origin(0, area.y1);
                place.set_size(width, height);
                own.allocate(place);
            });
    }
}
