// SPDX-License-Identifier: GPL-3.0-or-later
// The parts of the desktop's look that GNOME has no setting for (ADR 0040): the top bar, blur, the
// dock's corners and growing icons, the shell theme and how fast things move. Everything it
// touches inside the shell is in this file. Each part is on its own: one that fails is taken back
// and logged once, the others go on. Nothing is written anywhere, so what a crash leaves behind is
// gone with the shell.
import Clutter from 'gi://Clutter';
import Cogl from 'gi://Cogl';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import GObject from 'gi://GObject';
import Graphene from 'gi://Graphene';
import Meta from 'gi://Meta';
import Shell from 'gi://Shell';
import St from 'gi://St';

import {InjectionManager} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as AppDisplay from 'resource:///org/gnome/shell/ui/appDisplay.js';
import * as Background from 'resource:///org/gnome/shell/ui/background.js';
import * as Layout from 'resource:///org/gnome/shell/ui/layout.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';

import {grown, inside, isThemeFile, partsOf, rgba, withStyle, withoutStyle} from './lookMath.js';
import {arrange} from './topbar.js';

const MOVE_MS = 150;
const GROW_MS = 120;
const LOOK_MS = 50; // How often a shown top bar looks whether it may hide again.
const FREE_MS = 100; // So long the top edge still holds the pointer once the bar is there.
const REBUILD_MS = 400; // After screens, themes or docks changed; they do so several times.
const DRIFT = 16; // A hand that rests moves the pointer so far, in pixels.
const FAR = 100000; // Off every screen.
const DOCK = 'dashtodockContainer'; // Of Ubuntu Dock and Dash to Dock.

// Rounded corners for a blurred surface, which has square ones by itself.
const Rounded = GObject.registerClass({
    GTypeName: 'DaylayerRounded',
}, class Rounded extends Shell.GLSLEffect {
    vfunc_build_pipeline() {
        this.add_glsl_snippet(Cogl.SnippetHook.FRAGMENT,
            'uniform vec2 daylayer_size;\nuniform float daylayer_radius;\n', `
vec2 half_size = daylayer_size * 0.5;
vec2 corner = abs(cogl_tex_coord_in[0].xy * daylayer_size - half_size) - half_size + daylayer_radius;
float beyond = length(max(corner, 0.0)) + min(max(corner.x, corner.y), 0.0) - daylayer_radius;
cogl_color_out *= clamp(0.5 - beyond, 0.0, 1.0);
`, false);
    }

    shape(width, height, radius) {
        this._size ??= this.get_uniform_location('daylayer_size');
        this._radius ??= this.get_uniform_location('daylayer_radius');
        this.set_uniform_float(this._size, 2, [width, height]);
        this.set_uniform_float(this._radius, 1, [radius]);
        this.queue_repaint();
    }
});

// What a part did, to take it back in the opposite order. Signals of things that are gone by then
// are no trouble for disconnectObject().
class Undo {
    constructor() {
        this._steps = [];
    }

    add(step) {
        this._steps.push(step);
    }

    on(object, signal, handler) {
        object.connectObject(signal, handler, this);
        this.add(() => object.disconnectObject(this));
    }

    // Runs `work` once after `ms`, and only the last one asked for.
    timer() {
        let id = 0;
        const stop = () => {
            if (id)
                GLib.source_remove(id);
            id = 0;
        };
        this.add(stop);
        return (ms, work) => {
            stop();
            id = GLib.timeout_add(GLib.PRIORITY_DEFAULT, ms, () => {
                id = 0;
                work();
                return GLib.SOURCE_REMOVE;
            });
        };
    }

    run() {
        for (const step of this._steps.splice(0).reverse()) {
            try {
                step();
            } catch (error) {
                console.warn(`Daylayer: could not take back a change of the look: ${error.message}`);
            }
        }
    }
}

// Adds to an actor's own style. Docks write that style again and again; ours is then added to
// what they wrote, a moment later so that they do not read their own change twice.
class Style {
    constructor(undo, actor, css) {
        this._actor = actor;
        this._css = '';
        this._later = undo.timer();
        undo.on(actor, 'notify::style', () => {
            if (this._css && !(this._actor?.get_style() ?? '').includes(this._css))
                this._later(0, () => this._write(this._css));
        });
        undo.on(actor, 'destroy', () => (this._actor = null));
        undo.add(() => this.set(''));
        this.set(css);
    }

    set(css) {
        if (css !== this._css)
            this._write(css);
    }

    _write(css) {
        const own = withoutStyle(this._actor?.get_style() ?? '', this._css);
        this._css = css;
        this._actor?.set_style(withStyle(own, css) || null);
    }
}

const ownColor = actor => actor.get_theme_node().get_background_color();

function find(actor, test) {
    for (const child of actor.get_children()) {
        const found = test(child) ? child : find(child, test);
        if (found)
            return found;
    }
    return null;
}

const byName = name => actor => actor.name === name;
const byClass = name => actor =>
    actor instanceof St.Widget && actor.has_style_class_name(name);

// A blurred picture of what is behind `target`, right below it, that goes where it goes. `windows`
// shows the windows there, otherwise the wallpaper, which costs less. The shell's own blur of the
// background has square corners and does not work inside menus, so this blurs a copy.
class Surface {
    constructor(undo, target, {strength, windows = false, inOverview = false,
        root = Main.uiGroup, monitor = Main.layoutManager.findIndexForActor(target)}) {
        this._target = target;
        this._windows = windows;
        this._inOverview = inOverview;
        this._monitor = Main.layoutManager.monitors[monitor];
        this._last = '';
        if (!this._monitor)
            throw new Error('there is no screen');
        let top = target;
        while (top.get_parent() !== root) {
            top = top.get_parent();
            if (!top)
                throw new Error('nowhere to put the blur');
        }
        this._frame = new St.Widget({visible: false, clip_to_allocation: true});
        this._layer = new St.Widget({clip_to_allocation: true});
        this._frame.add_child(this._layer);
        this._content = new St.Widget();
        this._layer.add_child(this._content);
        let manager = null;
        if (windows) {
            this._content.add_child(new Clutter.Clone({source: global.window_group}));
        } else {
            manager = new Background.BackgroundManager({
                container: this._content, monitorIndex: monitor, controlPosition: false,
            });
        }
        const {scale_factor: scale} = St.ThemeContext.get_for_stage(global.stage);
        this._layer.add_effect(new Shell.BlurEffect({
            mode: Shell.BlurMode.ACTOR, radius: strength * scale, brightness: 1,
        }));
        root.insert_child_below(this._frame, top);
        undo.add(() => {
            manager?.destroy();
            this._frame.destroy();
        });
        // It follows a frame late, which nobody sees in a blurred picture.
        undo.on(target, 'notify::mapped', () => this._watch());
        undo.on(target, 'destroy', () => {
            this._target = null;
            this._watch();
        });
        undo.add(() => global.stage.disconnectObject(this));
        this._watch();
    }

    _watch() {
        global.stage.disconnectObject(this);
        if (this._target?.mapped)
            global.stage.connectObject('after-paint', () => this._follow(), this);
        this._follow();
    }

    _follow() {
        const target = this._target;
        let at = null;
        if (target?.mapped && (this._inOverview || !Main.overview.visible)) {
            const {origin, size} = target.get_transformed_extents();
            at = inside({x: origin.x, y: origin.y, width: size.width, height: size.height},
                this._monitor);
        }
        if (!at) {
            if (this._frame.visible)
                this._frame.hide();
            this._last = '';
            return;
        }
        const opacity = target.get_paint_opacity();
        const radius = target.get_theme_node().get_border_radius(St.Corner.TOPLEFT);
        const now = [at.x, at.y, at.width, at.height, opacity, radius].join();
        if (now === this._last)
            return;
        this._last = now;
        this._frame.set_position(at.x, at.y);
        this._frame.set_size(at.width, at.height);
        this._frame.opacity = opacity;
        this._layer.set_size(at.width, at.height);
        const {x, y} = this._windows ? {x: 0, y: 0} : this._monitor;
        this._content.set_position(x - at.x, y - at.y);
        if (radius > 0 && !this._rounded) {
            this._rounded = new Rounded();
            this._frame.add_effect(this._rounded);
        }
        this._rounded?.shape(at.width, at.height,
            Math.min(radius, at.width / 2, at.height / 2));
        this._frame.show();
    }
}

// A surface with its own colour turned down, so that the blur behind it shows.
function seeThrough(undo, target, {strength, tint}, more) {
    new Style(undo, target, `background-color: ${rgba(ownColor(target), tint)};`);
    return new Surface(undo, target, {strength, ...more});
}

// The parts. Each gets what partsOf() made for it and an Undo.

function theme(undo, {file}) {
    const home = GLib.get_home_dir();
    const folders = [`${home}/.themes`, `${home}/.local/share/themes`, '/usr/share/themes'];
    if (!isThemeFile(file, folders) || !GLib.file_test(file, GLib.FileTest.IS_REGULAR))
        throw new Error('there is no such theme');
    const before = Main.getThemeStylesheet()?.get_path() ?? null;
    undo.add(() => {
        Main.setThemeStylesheet(before);
        Main.loadTheme();
    });
    Main.setThemeStylesheet(file);
    Main.loadTheme();
}

function speed(undo, {factor}) {
    const settings = St.Settings.get();
    const before = settings.slow_down_factor;
    undo.add(() => (settings.slow_down_factor = before));
    settings.slow_down_factor = factor;
}

function bar(undo, {alpha, height, floating}) {
    const {overview, panel} = Main;
    // Themes make the bar see-through in the overview; it keeps the look the user gave it.
    const same = () => panel.remove_style_pseudo_class('overview');
    undo.on(overview, 'showing', same); // After GNOME's own, which adds it.
    undo.add(() => {
        if (overview.visible)
            panel.add_style_pseudo_class('overview');
    });
    same();
    let shape = height > 0 ? `height: ${height}px;` : '';
    if (floating)
        shape += 'margin: 6px 8px 0 8px; border-radius: 14px;';
    new Style(undo, panel,
        alpha < 1 ? `${shape}background-color: ${rgba(ownColor(panel), alpha)};` : shape);
}

function barBlur(undo, {strength, windows}) {
    new Surface(undo, Main.panel, {
        strength, windows, monitor: Main.layoutManager.primaryIndex,
    });
}

function items(undo, {clock, hideActivities}) {
    const {panel, messageTray, sessionMode} = Main;
    const tray = messageTray.bannerAlignment;
    let from = null; // Where the clock was.
    let hid = false;
    const place = () => {
        const date = panel.statusArea.dateMenu?.container;
        const box = clock === 'left' ? panel._leftBox : panel._rightBox;
        const parent = date?.get_parent();
        if (clock !== 'center' && parent && parent !== box) {
            from = {parent, index: parent.get_children().indexOf(date)};
            parent.remove_child(date);
            box.add_child(date);
            messageTray.bannerAlignment = clock === 'left'
                ? Clutter.ActorAlign.START : Clutter.ActorAlign.END;
        }
        const activities = panel.statusArea.activities?.container;
        if (hideActivities && activities?.visible) {
            activities.hide();
            hid = true;
        }
    };
    undo.add(() => {
        const date = panel.statusArea.dateMenu?.container;
        if (from && date?.get_parent() && date.get_parent() !== from.parent) {
            date.get_parent().remove_child(date);
            from.parent.insert_child_at_index(date,
                Math.min(from.index, from.parent.get_n_children()));
            messageTray.bannerAlignment = tray;
        }
        if (hid && sessionMode.panel.left.includes('activities'))
            panel.statusArea.activities?.container.show();
    });
    place();
    // GNOME puts its own items back when the session changes; it hears of that before this.
    undo.on(sessionMode, 'updated', place);
}

function order(undo, {order: wanted}) {
    arrange(undo, wanted);
}

// How the dock hides and comes: the push it wants in pixels, and its times in ms. These are the
// dock's own defaults where there is none.
function dockHabits() {
    const id = 'org.gnome.shell.extensions.dash-to-dock';
    const settings = Gio.SettingsSchemaSource.get_default().lookup(id, true)
        ? new Gio.Settings({schema_id: id}) : null;
    const get = (key, otherwise) => settings?.get_double(key) ?? otherwise;
    return {
        push: get('pressure-threshold', 100),
        within: get('show-delay', 0.25) * 1000,
        stay: get('hide-delay', 0.2) * 1000,
        slide: get('animation-time', 0.2) * 1000,
    };
}

// The top bar slides away, and comes back as the dock does: when the pointer is pushed against the
// top edge. Resting there, as on a tab of a window, is not enough, and clicks at the edge go to
// the window. It also comes with its menus, and in the overview too. While it is away nothing runs.
function autohide(undo) {
    const {layoutManager, panel} = Main;
    const {panelBox, primaryMonitor} = layoutManager;
    if (!primaryMonitor)
        return;
    const look = undo.timer();
    const release = undo.timer();
    const habits = dockHabits();
    let pressure = null;
    let barrier = null;
    let shown = true;
    let unused = 0; // In ms.
    let pushed = null; // Where the pointer was when it was pushed, until it moves away from there.
    const track = affectsStruts => {
        layoutManager.untrackChrome(panelBox);
        layoutManager.trackChrome(panelBox, {affectsStruts, trackFullscreen: true});
    };
    undo.add(() => {
        panelBox.remove_transition('translation-y');
        panelBox.translation_y = 0;
        track(true);
    });
    track(false);

    // A maximised window covers the whole screen now, and GNOME would show it without what lies
    // over it, such as the bar. Under the bar it never does that. A real full screen may have it.
    const {compositor} = global;
    let drawn = false;
    const draw = wanted => {
        if (wanted === drawn)
            return;
        drawn = wanted;
        if (wanted)
            compositor.disable_unredirect();
        else
            compositor.enable_unredirect();
    };
    undo.add(() => draw(false));
    draw(!primaryMonitor.inFullscreen);

    const disarm = () => {
        pressure?.destroy(); // Takes its barriers along.
        barrier?.destroy();
        pressure = barrier = null;
    };
    undo.add(disarm);
    // Only while the bar is away, and not over a full screen, which would hold the pointer in.
    const arm = () => {
        disarm();
        if (shown || primaryMonitor.inFullscreen)
            return;
        const {x, y, width} = primaryMonitor;
        pressure = new Layout.PressureBarrier(habits.push, habits.within,
            Shell.ActionMode.NORMAL | Shell.ActionMode.OVERVIEW);
        barrier = new Meta.Barrier({
            backend: global.backend, x1: x + 1, x2: x + width - 1, y1: y, y2: y,
            directions: Meta.BarrierDirection.POSITIVE_Y,
        });
        pressure.addBarrier(barrier);
        pressure.connect('trigger', () => {
            // Not while something is dragged, such as a tab or a window.
            const pointer = global.get_pointer();
            if (pointer[2] & Clutter.ModifierType.BUTTON1_MASK)
                return;
            pushed = pointer;
            show(false);
        });
    };
    undo.on(global.display, 'in-fullscreen-changed', () => {
        draw(!primaryMonitor.inFullscreen);
        arm();
    });

    const isUsed = () => {
        const [x, y] = global.get_pointer();
        const focus = global.stage.key_focus;
        // As the dock, it stays until the pointer leaves, however long that rests there.
        if (pushed && Math.hypot(x - pushed[0], y - pushed[1]) > DRIFT)
            pushed = null;
        return pushed !== null || Boolean(panel.menuManager.activeMenu) ||
            (focus !== null && panel.contains(focus)) ||
            (y <= primaryMonitor.y + panelBox.height + DRIFT && y >= primaryMonitor.y &&
             x >= primaryMonitor.x && x < primaryMonitor.x + primaryMonitor.width);
    };
    const check = () => {
        unused = isUsed() ? 0 : unused + LOOK_MS;
        if (unused <= habits.stay) {
            look(LOOK_MS, check);
            return;
        }
        shown = false;
        // It only slides: fading would show the windows through a bar that is not see-through.
        panelBox.ease({
            translation_y: -panelBox.height,
            duration: habits.slide,
            mode: Clutter.AnimationMode.EASE_OUT_QUAD,
            // Not where a screen above this one could be. It stays mapped: GNOME's keys for its
            // menus work only then.
            onComplete: () => {
                if (!shown) {
                    panelBox.translation_y = -FAR;
                    arm();
                }
            },
        });
    };
    const show = atOnce => {
        if (!shown) {
            shown = true;
            release(habits.slide + FREE_MS, disarm);
            // On its way out it turns round where it is.
            const from = Math.max(panelBox.translation_y, -panelBox.height);
            panelBox.remove_transition('translation-y');
            panelBox.translation_y = atOnce ? 0 : from;
            panelBox.ease({
                translation_y: 0,
                duration: habits.slide,
                mode: Clutter.AnimationMode.EASE_OUT_QUAD,
            });
        }
        unused = 0;
        look(LOOK_MS, check);
    };
    for (const {menu} of [panel.statusArea.quickSettings, panel.statusArea.dateMenu].filter(Boolean)) {
        undo.on(menu, 'open-state-changed', (_menu, open) => {
            if (open)
                show(true); // The menu goes where the bar is.
        });
    }
    look(LOOK_MS, check);
}

// Icons that grow under the pointer, as those of macOS do.
function magnify(undo, container, background, strength) {
    const box = find(container, byName('dashtodockBox'));
    const view = find(container, byName('dashtodockBoxContainer'));
    if (!box || !view)
        throw new Error('this dock is built another way');
    const side = ['top', 'left', 'right'].find(name => container.has_style_class_name(name)) ??
        'bottom';
    const flat = side === 'top' || side === 'bottom';
    const [move, scale, length] = flat
        ? ['translation_x', 'scale_x', 'width'] : ['translation_y', 'scale_y', 'height'];
    const pivot = new Graphene.Point({
        x: {left: 0, right: 1}[side] ?? 0.5, y: {top: 0, bottom: 1}[side] ?? 0.5,
    });
    const clips = view.clip_to_view;
    const later = undo.timer();
    let since = 0; // When the pointer came, in ms; 0 while it is away.
    let gone = false;
    const grownItems = new Set();

    const icons = () => {
        const result = [];
        const look = actor => {
            for (const child of actor.get_children()) {
                if (!child.visible)
                    continue;
                if (!byClass('dash-item-container')(child))
                    look(child);
                else if (child.child)
                    result.push(child);
            }
        };
        look(view);
        return result;
    };
    const put = (actor, values, duration) => {
        if (duration > 0) {
            actor.ease({...values, duration, mode: Clutter.AnimationMode.EASE_OUT_QUAD});
            return;
        }
        for (const [name, value] of Object.entries(values)) {
            actor.remove_transition(name.replace('_', '-'));
            actor[name] = value;
        }
    };
    const rest = duration => {
        since = 0;
        for (const item of grownItems) {
            put(item, {[move]: 0}, duration);
            if (item.child)
                put(item.child, {scale_x: 1, scale_y: 1}, duration);
        }
        put(background, {[move]: 0, [scale]: 1}, duration);
    };
    // Its edges cut again what goes over them.
    const cut = () => {
        view.clip_to_view = clips;
        box.queue_relayout();
    };
    const grow = event => {
        const [stageX, stageY] = event.get_coords();
        const [ok, x, y] = box.transform_stage_point(stageX, stageY);
        const all = icons();
        const long = background[length];
        if (!ok || all.length === 0 || long <= 0)
            return;
        since ||= GLib.get_monotonic_time() / 1000;
        const duration = Math.max(0, GROW_MS - (GLib.get_monotonic_time() / 1000 - since));
        view.clip_to_view = false;
        box.remove_clip(); // The dock sets it again whenever it lays itself out.
        const places = all.map(item => {
            const {x: left, y: top} =
                item.apply_relative_transform_to_point(box, new Graphene.Point3D());
            return {start: (flat ? left : top) - item[move], size: item[length]};
        });
        const {icons: sizes, before, after} = grown(places, flat ? x : y, strength);
        all.forEach((item, i) => {
            if (!grownItems.has(item)) {
                grownItems.add(item);
                item.connectObject('destroy', () => grownItems.delete(item), undo);
            }
            item.child.pivot_point = pivot;
            put(item, {[move]: sizes[i].shift}, duration);
            put(item.child, {scale_x: sizes[i].scale, scale_y: sizes[i].scale}, duration);
        });
        put(background, {[move]: -before, [scale]: (long + before + after) / long}, duration);
    };
    undo.add(() => {
        if (gone)
            return;
        rest(0);
        cut();
        for (const item of grownItems) {
            item.disconnectObject(undo);
            if (item.child)
                item.child.pivot_point = new Graphene.Point();
        }
    });
    undo.on(container, 'destroy', () => {
        gone = true;
        grownItems.clear();
    });
    undo.on(box, 'motion-event', (_box, event) => {
        grow(event);
        return Clutter.EVENT_PROPAGATE;
    });
    undo.on(box, 'notify::hover', () => {
        if (!box.hover && since) {
            rest(MOVE_MS);
            later(MOVE_MS + 20, () => {
                if (!since)
                    cut();
            });
        }
    });
}

const docks = () => Main.uiGroup.get_children().filter(byName(DOCK));

function dock(undo, {radius, margin, magnify: strength, blur}) {
    for (const container of docks()) {
        const dash = find(container, byName('dash'));
        const background = dash && find(dash, byClass('dash-background'));
        if (!background)
            throw new Error('this dock is built another way');
        const css = [];
        if (radius >= 0)
            css.push(`border-radius: ${radius}px;`);
        if (blur)
            css.push(`background-color: ${rgba(ownColor(background), blur.tint)};`);
        if (css.length > 0)
            new Style(undo, background, css.join(''));
        if (margin > 0) {
            const side = ['top', 'left', 'right'].find(name =>
                container.has_style_class_name(name)) ?? 'bottom';
            new Style(undo, dash, `margin-${side}: ${margin}px;`);
        }
        if (blur) {
            new Surface(undo, background, {
                strength: blur.strength, windows: true,
                monitor: Main.layoutManager.findIndexForActor(container),
            });
        }
        if (strength > 0)
            magnify(undo, container, background, strength);
    }
}

function overview(undo, {strength, tint}) {
    const {overviewGroup, monitors} = Main.layoutManager;
    const color = rgba(ownColor(overviewGroup), tint);
    const {scale_factor: scale} = St.ThemeContext.get_for_stage(global.stage);
    monitors.forEach(({x, y, width, height}, monitorIndex) => {
        const frame = new St.Widget({x, y, width, height, clip_to_allocation: true});
        const picture = new St.Widget({width, height, clip_to_allocation: true});
        frame.add_child(picture);
        frame.add_child(new St.Widget({width, height, style: `background-color: ${color};`}));
        const manager = new Background.BackgroundManager({
            container: picture, monitorIndex, controlPosition: false,
        });
        picture.add_effect(new Shell.BlurEffect({
            mode: Shell.BlurMode.ACTOR, radius: strength * scale, brightness: 1,
        }));
        overviewGroup.insert_child_at_index(frame, 0);
        undo.add(() => {
            manager.destroy();
            frame.destroy();
        });
    });
}

function folders(undo, options) {
    const injections = new InjectionManager();
    const open = new Map(); // What was done to each open folder.
    const forget = dialog => {
        open.get(dialog)?.run();
        open.delete(dialog);
    };
    const add = dialog => {
        if (open.has(dialog) || !dialog.visible || !dialog._viewBox)
            return;
        const own = new Undo();
        open.set(dialog, own);
        seeThrough(own, dialog._viewBox, options, {
            inOverview: true, root: Main.layoutManager.overviewGroup,
            monitor: Main.layoutManager.primaryIndex,
        });
        own.on(dialog, 'notify::visible', () => !dialog.visible && forget(dialog));
        own.on(dialog, 'destroy', () => forget(dialog));
    };
    undo.add(() => {
        injections.clear();
        [...open.keys()].forEach(forget);
    });
    injections.overrideMethod(AppDisplay.AppFolderDialog.prototype, 'popup', original =>
        function (...args) {
            const result = original.apply(this, args);
            try {
                add(this);
            } catch (error) {
                console.warn(`Daylayer: no blur behind this folder: ${error.message}`);
                forget(this);
            }
            return result;
        });
}

function menus(undo, options) {
    const {quickSettings, dateMenu} = Main.panel.statusArea;
    for (const button of [quickSettings, dateMenu].filter(Boolean)) {
        seeThrough(undo, button.menu.box, options, {
            windows: true, inOverview: true, monitor: Main.layoutManager.primaryIndex,
        });
    }
}

function notifications(undo, options) {
    const bin = Main.messageTray._bannerBin;
    if (!bin)
        throw new Error('GNOME shows notifications another way');
    let banner = null;
    const forget = () => {
        banner?.run();
        banner = null;
    };
    undo.add(forget);
    undo.on(bin, 'child-removed', forget);
    undo.on(bin, 'child-added', (_bin, child) => {
        forget();
        banner = new Undo();
        try {
            seeThrough(banner, child, options, {
                windows: true, inOverview: true, monitor: Main.layoutManager.primaryIndex,
            });
        } catch (error) {
            console.warn(`Daylayer: no blur behind this notification: ${error.message}`);
            forget();
        }
    });
}

// In the order they start. The theme comes first: the others read its colours.
const PARTS = {
    theme, speed, bar, barBlur, items, order, autohide, dock, overview, folders, menus, notifications,
};
// Those that do not depend on the theme's colours or the screens.
const STEADY = ['theme', 'speed', 'items', 'order'];
// The bar would come out and the windows move each time a theme or a dock changes.
const OF_SCREENS = ['autohide'];

export class Look {
    constructor() {
        this._config = {};
        this._running = new Map(); // By name: {key, undo}.
        this._onBattery = false;
        this._watching = null; // An Undo, while there is anything to do.
    }

    // The settings, `{}` for GNOME as it is.
    set(config) {
        this._config = config ?? {};
        if (Object.keys(partsOf(this._config, false)).length > 0)
            this._watch();
        else
            this._unwatch();
        this._update();
    }

    destroy() {
        this.set({});
    }

    _watch() {
        if (this._watching)
            return;
        const undo = new Undo();
        this._watching = undo;
        const later = undo.timer();
        let screens = false; // Whether these changed too.
        const rebuild = () => later(REBUILD_MS, () => {
            const kept = screens ? STEADY : [...STEADY, ...OF_SCREENS];
            screens = false;
            for (const name of [...this._running.keys()].filter(key => !kept.includes(key)))
                this._stop(name);
            this._update();
        });
        undo.on(Main.layoutManager, 'monitors-changed', () => {
            screens = true;
            rebuild();
        });
        undo.on(St.ThemeContext.get_for_stage(global.stage), 'changed', rebuild);
        // Docks make themselves anew when one of their settings changes.
        undo.on(Main.uiGroup, 'child-added', (_group, child) => {
            if (child.name === DOCK)
                rebuild();
        });
        const cancel = new Gio.Cancellable();
        undo.add(() => cancel.cancel());
        Gio.DBusProxy.new_for_bus(Gio.BusType.SYSTEM, Gio.DBusProxyFlags.NONE, null,
            'org.freedesktop.UPower', '/org/freedesktop/UPower', 'org.freedesktop.UPower',
            cancel, (_source, result) => {
                try {
                    const proxy = Gio.DBusProxy.new_for_bus_finish(result);
                    const read = () => {
                        const now = proxy.get_cached_property('OnBattery')?.unpack() ?? false;
                        if (now === this._onBattery)
                            return;
                        this._onBattery = now;
                        this._update();
                    };
                    undo.on(proxy, 'g-properties-changed', read);
                    read();
                } catch (error) {
                    if (!error.matches?.(Gio.IOErrorEnum, Gio.IOErrorEnum.CANCELLED))
                        console.warn(`Daylayer: no word from the battery: ${error.message}`);
                }
            });
    }

    _unwatch() {
        this._watching?.run();
        this._watching = null;
        this._onBattery = false;
    }

    // Starts, changes and stops only what is different from before.
    _update() {
        const wanted = partsOf(this._config, this._onBattery);
        for (const [name, {key}] of [...this._running].reverse()) {
            if (JSON.stringify(wanted[name]) !== key)
                this._stop(name);
        }
        for (const [name, start] of Object.entries(PARTS)) {
            if (!wanted[name] || this._running.has(name))
                continue;
            const undo = new Undo();
            this._running.set(name, {key: JSON.stringify(wanted[name]), undo});
            try {
                start(undo, wanted[name]);
            } catch (error) {
                console.warn(`Daylayer: “${name}” of the look is off: ${error.message}`);
                undo.run(); // It is tried again when its settings change.
            }
        }
    }

    _stop(name) {
        this._running.get(name)?.undo.run();
        this._running.delete(name);
    }
}
