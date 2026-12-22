// SPDX-License-Identifier: GPL-3.0-or-later
// The places of this screen's layouts in GNOME's window menu, the one a right-click on a title bar
// opens (WRK-107, ADR 0037). GNOME builds the menu first; this adds to its end, so that a mistake
// here leaves the menu as it was.
import Clutter from 'gi://Clutter';
import St from 'gi://St';

import {InjectionManager} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as PopupMenu from 'resource:///org/gnome/shell/ui/popupMenu.js';
import {WindowMenu} from 'resource:///org/gnome/shell/ui/windowMenu.js';

const MOST = 8;
const IN_ROW = 4;

// The actors in rows of `inRow`.
export function rowsOf(actors, inRow) {
    const rows = new St.BoxLayout({
        orientation: Clutter.Orientation.VERTICAL, style: 'spacing: 8px;',
    });
    for (let start = 0; start < actors.length; start += inRow) {
        const row = new St.BoxLayout({style: 'spacing: 8px;'});
        actors.slice(start, start + inRow).forEach(actor => row.add_child(actor));
        rows.add_child(row);
    }
    return rows;
}

// A small layout whose places can be clicked, and are lit under the pointer.
function clickableLayout(tiler, layout, clicked) {
    const {accent, selected} = tiler.colors;
    const style = color => `background-color: ${color}; border-radius: 4px;`;
    const {actor, cells, boxes} = tiler.picture(layout, {size: 0.5});
    cells.forEach((cell, index) => {
        const button = new St.Button({
            ...cell, style: style(selected), can_focus: true, track_hover: true,
            accessible_name: `${layout.name ?? ''} ${index + 1}`,
        });
        button.connect('notify::hover', () => {
            button.style = style(button.hover ? accent : selected);
        });
        button.connect('clicked', () => clicked(index));
        actor.replace_child(boxes[index], button);
    });
    return actor;
}

export class WindowMenuPlaces {
    constructor(tiler) {
        this._tiler = tiler;
        this._injections = null;
    }

    set(on) {
        if (on === Boolean(this._injections))
            return;
        if (!on) {
            this._injections.clear();
            this._injections = null;
            return;
        }
        this._injections = new InjectionManager();
        const add = (menu, window) => this._add(menu, window);
        this._injections.overrideMethod(WindowMenu.prototype, '_buildMenu', original =>
            function (window) {
                original.call(this, window);
                try {
                    add(this, window);
                } catch (error) {
                    console.warn(`Daylayer companion: window menu: ${error.message}`);
                }
            });
    }

    _add(menu, window) {
        const tiler = this._tiler;
        const layouts = tiler.layoutsFor(window.get_monitor()).slice(0, MOST);
        if (layouts.length === 0 || !tiler.usable(window))
            return;
        const {texts} = tiler;
        menu.addMenuItem(new PopupMenu.PopupSeparatorMenuItem());
        for (const [which, words] of [['best', texts.best], ['left', texts.leftmost],
            ['right', texts.rightmost]]) {
            if (words)
                menu.addAction(words, () => tiler.toPlace(window, which));
        }
        const item = new PopupMenu.PopupBaseMenuItem({reactive: false, can_focus: false});
        item.add_child(rowsOf(layouts.map(layout => clickableLayout(tiler, layout, index => {
            menu.close();
            tiler.toLayout(window, layout, index);
        })), IN_ROW));
        menu.addMenuItem(item);
    }
}
