// SPDX-License-Identifier: GPL-3.0-or-later
// Words in GNOME's top bar: the next meeting (NOT-081) or the numbers of the resource monitor
// (SYS-103), while the user has that on in Daylayer. Daylayer writes the words and sends them anew
// when they change; a click opens the schedule or the monitor in Daylayer.
import Clutter from 'gi://Clutter';
import St from 'gi://St';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as PanelMenu from 'resource:///org/gnome/shell/ui/panelMenu.js';

const LONGEST = 80; // Characters.

export class Meeting {
    constructor(pressed, name = 'daylayer-meeting') {
        this._name = name;
        this._pressed = pressed;
        this._button = null;
        this._label = null;
    }

    // Empty takes it away.
    set(words) {
        if (!words) {
            this._button?.destroy();
            this._button = null;
            this._label = null;
            return;
        }
        if (!this._button) {
            this._label = new St.Label({
                y_align: Clutter.ActorAlign.CENTER,
                style: 'font-feature-settings: "tnum";', // Digits of one width: nothing jumps.
            });
            this._button = new PanelMenu.Button(0.5, 'Daylayer', true); // Without a menu.
            this._button.add_child(this._label);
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
        const shown = String(words).slice(0, LONGEST);
        this._label.text = shown;
        this._button.accessible_name = shown;
    }
}
