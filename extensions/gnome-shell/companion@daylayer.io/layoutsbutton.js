// SPDX-License-Identifier: GPL-3.0-or-later
// A button in GNOME's top bar with small pictures of the layouts (WRK-105, ADR 0037): a click
// chooses the one for this desktop and screen. Under them: a new layout, the layouts in Daylayer,
// and automatic tiling.
import St from 'gi://St';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as PanelMenu from 'resource:///org/gnome/shell/ui/panelMenu.js';
import * as PopupMenu from 'resource:///org/gnome/shell/ui/popupMenu.js';

import {rowsOf} from './windowmenu.js';

const IN_ROW = 3;
const MOST = 15; // More of them are in Daylayer.

export class LayoutsButton {
    constructor(tiler) {
        this._tiler = tiler;
        this._button = new PanelMenu.Button(0.5, tiler.texts.layouts ?? 'Daylayer');
        this._button.add_child(new St.Icon({
            icon_name: 'view-grid-symbolic', style_class: 'system-status-icon',
        }));
        this._button.menu.connect('open-state-changed', (_menu, open) => {
            if (open)
                this.update(); // The desktop may be another one.
        });
        Main.panel.addToStatusArea('daylayer-layouts', this._button);
    }

    destroy() {
        this._button.destroy();
        this._button = null;
    }

    update() {
        const {menu} = this._button;
        const {texts, automatic} = this._tiler;
        menu.removeAll();
        Main.layoutManager.monitors.forEach((_monitor, index, all) =>
            this._addScreen(menu, index, all.length > 1));
        menu.addMenuItem(new PopupMenu.PopupSeparatorMenuItem());
        const tiling = new PopupMenu.PopupSwitchMenuItem(texts.automatic ?? '', automatic);
        tiling.connect('toggled', () => this._tiler.ask('automatic'));
        menu.addMenuItem(tiling);
        menu.addAction(texts.newLayout ?? '', () => this._tiler.ask('new-layout'));
        menu.addAction(texts.editLayouts ?? '', () => this._tiler.ask('edit-layout'));
    }

    _addScreen(menu, monitor, several) {
        const layouts = this._tiler.layoutsFor(monitor).slice(0, MOST);
        if (several) {
            menu.addMenuItem(new PopupMenu.PopupSeparatorMenuItem(
                `${this._tiler.texts.screen ?? ''} ${monitor + 1}`));
        }
        const item = new PopupMenu.PopupBaseMenuItem({reactive: false, can_focus: false});
        item.add_child(rowsOf(layouts.map((layout, index) => {
            const {actor} = this._tiler.picture(layout,
                {size: 0.8, framed: index === 0}); // The first is the one in use.
            const choice = new St.Button({
                child: actor, can_focus: true, accessible_name: layout.name ?? '',
            });
            choice.connect('clicked', () => {
                menu.close();
                this._tiler.useLayout(layout, monitor);
            });
            return choice;
        }), IN_ROW));
        menu.addMenuItem(item);
    }
}
