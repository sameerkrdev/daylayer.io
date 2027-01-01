// SPDX-License-Identifier: GPL-3.0-or-later
// Words in GNOME's top bar: the next meeting (NOT-081) or the numbers of the resource monitor
// (SYS-103), each behind its icon, while the user has that on in Daylayer. Daylayer writes the
// words and sends them anew when they change; a click opens the schedule or the monitor.
import Clutter from 'gi://Clutter';
import Gio from 'gi://Gio';
import St from 'gi://St';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as PanelMenu from 'resource:///org/gnome/shell/ui/panelMenu.js';

const LONGEST = 80; // Characters.
const ICONS = ['processor', 'memory', 'temperature']; // In icons/.

export class Meeting {
    constructor(pressed, name = 'daylayer-meeting') {
        this._name = name;
        this._pressed = pressed;
        this._button = null;
        this._row = null;
        this._labels = [];
        this._shape = null; // Which icons are there.
    }

    // `words` are also what a screen reader says; empty takes it all away. With `readings`,
    // [{icon, text}], these are shown in their place; `icon` is one of ICONS or empty.
    set(words, readings = [{icon: '', text: words}]) {
        if (!words) {
            this._button?.destroy();
            this._button = null;
            this._row = null;
            this._shape = null;
            return;
        }
        if (!this._button) {
            this._row = new St.BoxLayout({y_align: Clutter.ActorAlign.CENTER});
            this._button = new PanelMenu.Button(0.5, 'Daylayer', true); // Without a menu.
            this._button.add_child(this._row);
            this._button.connect('button-press-event', () => {
                this._pressed();
                return Clutter.EVENT_STOP;
            });
            this._button.connect('key-press-event', (_actor, event) => {
                const keys = [Clutter.KEY_Return, Clutter.KEY_KP_Enter, Clutter.KEY_space];
                if (!keys.includes(event.get_key_symbol()))
                    return Clutter.EVENT_PROPAGATE;
                this._pressed();
                return Clutter.EVENT_STOP;
            });
            Main.panel.addToStatusArea(this._name, this._button);
        }
        this._button.accessible_name = String(words).slice(0, LONGEST);
        const shape = readings.map(({icon}) => icon).join();
        if (shape !== this._shape) {
            this._shape = shape;
            this._row.destroy_all_children();
            this._labels = readings.map(({icon}, at) => this._add(icon, at === 0));
        }
        readings.forEach(({text}, at) => (this._labels[at].text = String(text).slice(0, LONGEST)));
    }

    _add(icon, isFirst) {
        const room = isFirst ? 0 : 10;
        if (ICONS.includes(icon)) {
            const file = Gio.File.new_for_uri(import.meta.url).get_parent()
                .resolve_relative_path(`icons/daylayer-${icon}-symbolic.svg`);
            this._row.add_child(new St.Icon({
                gicon: new Gio.FileIcon({file}), icon_size: 14, y_align: Clutter.ActorAlign.CENTER,
                style: `margin: 0 5px 0 ${room}px;`,
            }));
        }
        const label = new St.Label({
            y_align: Clutter.ActorAlign.CENTER,
            // Digits of one width: nothing jumps.
            style: `font-feature-settings: "tnum"; margin-left: ${ICONS.includes(icon) ? 0 : room}px;`,
        });
        this._row.add_child(label);
        return label;
    }
}
