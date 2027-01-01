// SPDX-License-Identifier: GPL-3.0-or-later
// The sticky note on the desktop (NOT-123 to NOT-125, NOT-142 to NOT-144). It looks the same while
// it is read and while it is written: a click puts a text box in place of the part that was
// clicked. richText.js knows what the letters mean, noteSync.js what is saved.
import Atk from 'gi://Atk';
import Clutter from 'gi://Clutter';
import GLib from 'gi://GLib';
import GObject from 'gi://GObject';
import Graphene from 'gi://Graphene';
import Pango from 'gi://Pango';
import St from 'gi://St';

import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as PopupMenu from 'resource:///org/gnome/shell/ui/popupMenu.js';

import {ACTIONS, TABLE_ACTIONS, actionFor} from './noteKeys.js';
import {NoteSync} from './noteSync.js';
import {
    LONGEST, STYLE, attributes, besideWords, changedTable, checked, depthOf, difference, doubled,
    entered, hasStyle, indented, isAddress, linkAt, linked, moved, newText, placeOf, positionOf,
    prefixOf, readNote, replaced, shaped, shownText, styled, unmade, wordsOf, writeBlock, writeNote,
} from './richText.js';
import {FAINT_INK, INK, box, px, rgba, text} from './widgetParts.js';

const SAVE_AFTER = 400; // Milliseconds after the last key.
const ASK_AGAIN = 5; // Seconds without an answer.
const MOST_UNDO = 100;
const MOST_PICTURE = 20 * 1024 * 1024; // Bytes of PNG that are pasted.
const TEXT_SIZES = {small: 12, normal: 15, large: 20};
const STYLES = Object.keys(STYLE);
const PLAIN = {s: 0, w: null};
const NEW = {
    table: ['|  |  |', '| --- | --- |', '|  |  |'], codeBlock: ['```', '', '```'], rule: ['---'],
};

// The texts of the notes that are shown, by widget. They outlive the widgets: the extension is
// turned off while the screen is locked, and a text that Daylayer has not saved yet must not go.
const notes = new Map();

export function notesLeft() {
    return [...notes].filter(([, sync]) => sync.dirty);
}

// Nobody is there to answer any more.
export function notesUnanswered() {
    for (const sync of notes.values())
        sync.again();
}

export function forgetNote(id) {
    notes.delete(id);
}

// As wide as there is room, and as high as the picture then is.
const Picture = GObject.registerClass(class Picture extends St.Widget {
    _init({path, width, height}, more) {
        const uri = GLib.filename_to_uri(path, null).replace(/["\\]/g, encodeURIComponent);
        super._init({
            x_expand: true, reactive: true, request_mode: Clutter.RequestMode.HEIGHT_FOR_WIDTH,
            style: `background-image: url("${uri}"); background-size: contain; background-position: 0 0; border-radius: 6px;`,
            ...more,
        });
        this._size = [width, height];
    }

    vfunc_get_preferred_width() {
        return [0, this._size[0]];
    }

    vfunc_get_preferred_height(forWidth) {
        const [width, height] = this._size;
        const now = Math.round(height * Math.min(1, (forWidth < 0 ? width : forWidth) / width));
        return [now, now];
    }
});

// The ink is among them: the shell would leave it out.
function looksOf(lines, how = {}) {
    const ink = `0 4294967295 foreground ${INK}`;
    return Pango.AttrList.from_string([ink, attributes(lines, how)].filter(Boolean).join(', '));
}

// "Ctrl+Shift+X" for a key that is pressed.
function keysOf(event) {
    const state = event.get_state();
    const has = mask => (state & mask) !== 0;
    const symbol = event.get_key_symbol();
    const names = {
        [Clutter.KEY_Return]: 'Enter', [Clutter.KEY_KP_Enter]: 'Enter', [Clutter.KEY_Up]: 'Up',
        [Clutter.KEY_Down]: 'Down', [Clutter.KEY_F11]: 'F11',
    };
    // With Shift a digit is another sign, and which one depends on the keyboard.
    const row = event.get_key_code() - 9;
    const letter = String.fromCodePoint(Clutter.keysym_to_unicode(symbol) || 32).toUpperCase();
    let name = names[symbol] ?? (/^[A-Z]$/.test(letter) ? letter : '');
    if (!name && row >= 1 && row <= 10)
        name = `${row % 10}`;
    return (has(Clutter.ModifierType.CONTROL_MASK) ? 'Ctrl+' : '') +
        (has(Clutter.ModifierType.MOD1_MASK) ? 'Alt+' : '') +
        (has(Clutter.ModifierType.SHIFT_MASK) ? 'Shift+' : '') + name;
}

export class NoteView {
    constructor(host) {
        this._host = host;
        this.beat = null;
        this._size = TEXT_SIZES[host.spec.settings.textSize] ?? TEXT_SIZES.normal;
        this._undo = [];
        this._redo = [];
        this._pictures = {}; // {path, width, height} by what the note says.
        this._sync = notes.get(host.id) ?? new NoteSync();
        if (!host.preview)
            notes.set(host.id, this._sync);
        this._blocks = readNote(this._sync.text);
        this._at = null; // What is written: {block, row, cell}; a row and cell only in a table.
        this._spots = []; // What can be clicked to write there: {actor, at, line, chars}.
        this.actor = new St.Widget({
            x_expand: true, y_expand: true, layout_manager: new Clutter.BinLayout(),
        });
        this._column = box(true, 0, {x_expand: true, y_expand: true});
        this.actor.add_child(this._column);
        // Room for the scroll bar beside the words.
        this._page = box(true, 0, {x_expand: true, y_expand: true, style: 'padding-right: 10px;'});
        this._scroll = new St.ScrollView({
            x_expand: true, y_expand: true, overlay_scrollbars: true, child: this._page,
            hscrollbar_policy: St.PolicyType.NEVER, vscrollbar_policy: St.PolicyType.AUTOMATIC,
        });
        this._column.add_child(this._scroll);
        this._warning = text('', {size: 11, color: '#8a1c1c', wrap: true});
        this._warning.hide();
        this._column.add_child(this._warning);
        if (!host.preview)
            this._addOpen();
        this.actor.connect('destroy', () => {
            global.stage.disconnectObject(this);
            this._entry = null;
            this._menu?.destroy();
            for (const name of ['_saveId', '_askId', '_wantId'])
                this._stop(name);
        });
        this._draw();
        this._save();
    }

    tick() {}

    _stop(name) {
        if (this[name])
            GLib.source_remove(this[name]);
        this[name] = 0;
    }

    // What Daylayer says: the file's text, what its pictures are, or something to put in.
    update({text: words, warning = '', failed = false, pictures, insert}) {
        if (insert !== undefined) {
            this._insert(insert.split('\n'), this._place ?? null);
            return;
        }
        const other = pictures && JSON.stringify(pictures) !== JSON.stringify(this._pictures);
        this._pictures = pictures ?? this._pictures;
        this._warning.text = warning;
        this._warning.visible = warning !== '';
        if (failed) {
            this._sync.again(); // The timer of _save() tries it again.
            return;
        }
        if (typeof words !== 'string')
            return;
        this._stop('_askId');
        if (this._sync.received(words)) {
            this._blocks = readNote(words);
            this._go(this._entry ? this._at : null, this._selected);
        } else if (other) {
            this._go(this._entry ? this._at : null, this._selected);
        }
        this._save();
    }

    _save() {
        if (this._host.preview)
            return;
        const next = this._sync.next();
        if (next)
            this._host.tell({event: 'note', id: this._host.id, ...next});
        if (this._sync.dirty && !this._askId) {
            this._askId = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, ASK_AGAIN, () => {
                this._askId = 0;
                this._sync.again();
                this._save();
                return GLib.SOURCE_REMOVE;
            });
        }
    }

    // Sends what was typed at once.
    flush() {
        this._stop('_saveId');
        this._save();
    }

    // The note was changed: keeps how it was for Undo, and saves it soon.
    _changed() {
        const words = writeNote(this._blocks);
        if (words === this._sync.text)
            return true;
        if (words.length > LONGEST) {
            this._restore(this._before);
            return false;
        }
        if (this._before && !this._goesOn)
            this._undo.push(this._before);
        this._undo.splice(0, this._undo.length - MOST_UNDO);
        this._redo = [];
        this._sync.edit(words);
        this._saveSoon();
        return true;
    }

    _saveSoon() {
        this._stop('_saveId');
        this._saveId = GLib.timeout_add(GLib.PRIORITY_DEFAULT, SAVE_AFTER, () => {
            this._saveId = 0;
            this._save();
            return GLib.SOURCE_REMOVE;
        });
    }

    _keep() {
        this._before = {text: writeNote(this._blocks), at: this._at, selected: this._selected};
    }

    _restore({text: words, at, selected}) {
        this._blocks = readNote(words);
        this._go(at ?? this._at, selected);
    }

    _step(from, to) {
        const then = from.pop();
        if (!then)
            return;
        this._typedTo = -1;
        to.push({text: writeNote(this._blocks), at: this._at, selected: this._selected});
        this._restore(then);
        this._sync.edit(then.text);
        this._saveSoon();
    }

    // Drawing. The note is made anew whenever its parts change; while letters are typed only the
    // text box changes.

    _draw() {
        this._entry = null;
        this._spots = [];
        this._page.destroy_all_children();
        const list = box(true, 2, {x_expand: true, y_expand: true});
        for (const [index, block] of this._blocks.entries())
            list.add_child(this._block(block, index));
        const words = this._sync.text;
        if (!this._at && words.trim() === '') {
            list.destroy_all_children();
            this._spots = [];
            list.add_child(text('Click to write', {size: this._size, color: FAINT_INK}));
        }
        if (this._at) {
            const click = new Clutter.ClickGesture();
            click.connect('recognize', () => this._clicked());
            list.reactive = true;
            list.add_action(click);
            this._page.add_child(list);
            return;
        }
        const body = new St.Button({
            x_expand: true, y_expand: true, can_focus: true, child: list,
            x_align: Clutter.ActorAlign.FILL, y_align: Clutter.ActorAlign.FILL,
            accessible_name: `Sticky note. ${words}`.slice(0, 2000),
        });
        body.connect('clicked', () => body.hover || body.contains(this._under()) ? this._clicked() : this.edit());
        this._page.add_child(body);
        this._host.name(`Sticky note. ${words.split('\n')[0]}`);
    }

    _under() {
        const [x, y] = global.get_pointer();
        return global.stage.get_actor_at_pos(Clutter.PickMode.REACTIVE, x, y);
    }

    _block(block, index) {
        const here = this._at?.block === index;
        switch (block.type) {
        case 'rule':
            return new St.Widget({
                x_expand: true, style: `height: 1px; margin: 8px 0; background-color: ${rgba(INK, 0.3)};`,
            });
        case 'picture':
            return this._picture(block);
        case 'table':
            return this._table(block, index);
        case 'code': {
            const frame = new St.Bin({
                x_expand: true,
                style: `background-color: ${rgba(INK, 0.07)}; border-radius: 6px; padding: 6px 8px; margin: 2px 0;`,
            });
            frame.set_child(here ? this._box(block.lines) : this._words(block.lines, {block: index}));
            return frame;
        }
        default: {
            if (here)
                return this._box(block.lines);
            const list = box(true, 2, {x_expand: true});
            for (const [number, line] of block.lines.entries())
                list.add_child(this._line(line, {block: index}, number));
            return list;
        }
        }
    }

    // Words for reading, as the text box shows them.
    _words(lines, at, number = 0) {
        const label = text(lines.map(({chars}) => wordsOf(chars)).join('\n'),
            {size: this._size, color: INK, wrap: true});
        label.x_expand = true;
        const look = () => label.clutter_text.set_attributes(looksOf(lines, {words: true}));
        look();
        // The shell sets the look anew with its style.
        label.connect_after('style-changed', look);
        this._spots.push({actor: label, at, number, lines});
        return label;
    }

    _line(line, at, number) {
        const words = this._words([line], at, number);
        if (['text', 'heading'].includes(line.kind))
            return words;
        const row = box(false, 6, {x_expand: true});
        if (line.kind === 'quote') {
            const colors = {note: '#1a5fb4', tip: '#1f7a45', warning: '#b3541e'};
            // The shell takes the colour of one side from that of all.
            row.style = `padding: 1px 0 1px 8px; border: 0 solid ${colors[line.callout] ?? rgba(INK, 0.35)};` +
                'border-left-width: 3px;';
            if (line.callout)
                row.style += `background-color: ${rgba(colors[line.callout], 0.1)}; padding: 5px 8px;`;
            row.add_child(words);
            return row;
        }
        row.style = `spacing: 6px; padding-left: ${depthOf(line) * 9}px;`;
        if (line.kind === 'task') {
            const tick = new St.Button({
                can_focus: true, y_align: Clutter.ActorAlign.START, style: 'padding-top: 2px;',
                accessible_role: Atk.Role.CHECK_BOX,
                accessible_name: `${wordsOf(line.chars)}, ${line.done ? 'done' : 'not done'}`,
                child: new St.Icon({
                    icon_name: line.done ? 'checkbox-checked-symbolic' : 'checkbox-symbolic',
                    icon_size: this._size + 1, style: `color: ${INK};`,
                }),
            });
            tick.connect('clicked', () => {
                this._keep();
                Object.assign(line, {done: !line.done, raw: null});
                this._changed();
                this._go(this._at, this._selected);
            });
            row.add_child(tick);
        } else {
            row.add_child(text(prefixOf(line).trim(), {size: this._size, color: INK}));
        }
        row.add_child(words);
        return row;
    }

    _picture({name, target}) {
        const known = this._pictures[target];
        if (!known)
            return text(`🖼 ${name || target}`, {size: this._size, color: FAINT_INK, wrap: true});
        const picture = new Picture(known, {accessible_name: name || 'Picture', accessible_role: Atk.Role.IMAGE});
        picture.style += 'margin: 2px 0;';
        const click = new Clutter.ClickGesture();
        click.connect('recognize', () => this._host.act('link', target));
        picture.add_action(click);
        return picture;
    }

    _table(table, index) {
        const line = rgba(INK, 0.22);
        const grid = box(true, 0, {
            x_expand: true, y_expand: false, style: `border: 1px solid ${line}; margin: 4px 0;`,
        });
        for (const [row, {cells}] of table.rows.entries()) {
            const across = box(false, 0, {x_expand: true});
            across.layout_manager.homogeneous = true;
            grid.add_child(across);
            for (const [cell, lines] of cells.entries()) {
                const at = {block: index, row, cell};
                const here = JSON.stringify(at) === JSON.stringify(this._at);
                const frame = new St.Bin({
                    x_expand: true, y_expand: true, y_align: Clutter.ActorAlign.FILL,
                    style: `padding: 3px 6px; border: 0 solid ${line};` +
                        `border-left-width: ${cell > 0 ? 1 : 0}px; border-top-width: ${row > 0 ? 1 : 0}px;` +
                        `${row === 0 ? `font-weight: bold; background-color: ${rgba(INK, 0.06)};` : ''}`,
                });
                const words = here ? this._box(lines) : this._words(lines, at);
                words.y_align = Clutter.ActorAlign.START;
                frame.set_child(words);
                across.add_child(frame);
            }
        }
        return grid;
    }

    // At the top right while the pointer is on the note: the whole notes window with this note.
    _addOpen() {
        const open = new St.Button({
            x_align: Clutter.ActorAlign.END, y_align: Clutter.ActorAlign.START,
            x_expand: true, y_expand: true, can_focus: true, track_hover: true, opacity: 0,
            accessible_name: 'Open in Notes',
            child: new St.Icon({icon_name: 'view-fullscreen-symbolic', icon_size: 14}),
            style: `width: 28px; height: 28px; border-radius: 7px; margin-right: 10px; color: ${INK};` +
                'background-color: rgba(255,255,255,0.75);',
        });
        open.connect('clicked', () => this._host.act('open'));
        const look = () => {
            open.opacity = this._host.hovered() || open.has_key_focus() ? 255 : 0;
        };
        open.connect('key-focus-in', look);
        open.connect('key-focus-out', look);
        this.hover = look;
        this.actor.add_child(open);
    }

    // Writing.

    // Writes at the end of the note.
    edit() {
        if (this._at || this._host.preview)
            return;
        this._go({block: this._lastText()}, null);
    }

    // The last block, when it is text; a new one otherwise.
    _lastText() {
        if (this._blocks.at(-1).type !== 'text')
            this._blocks.push(newText());
        return this._blocks.length - 1;
    }

    // Where the pointer is: opens the link there, or writes there.
    _clicked() {
        if (this._host.preview)
            return;
        const [x, y] = global.get_pointer();
        let best = null;
        for (const spot of this._spots) {
            const [, left, top] = spot.actor.transform_stage_point(x, y);
            const {width, height} = spot.actor;
            const away = Math.max(0, -top, top - height) * 10 + Math.max(0, -left, left - width);
            if (!best || away < best.away)
                best = {...spot, away, left, top};
        }
        const [, , under] = this._page.transform_stage_point(x, y);
        const list = this._page.get_first_child();
        const last = (list instanceof St.Button ? list.child : list)?.get_last_child();
        const below = !last || under > last.allocation.y2;
        if (!best || (below && best.at.block !== this._blocks.length - 1)) {
            this._go({block: this._lastText()}, null);
            return;
        }
        // Counted in the words alone; the text box has something before each line.
        const area = best.actor.clutter_text;
        let position = area.coords_to_position(best.left, best.top);
        if (position < 0)
            position = [...area.text].length;
        let index = 0;
        while (index < best.lines.length - 1 && position > best.lines[index].chars.length) {
            position -= best.lines[index].chars.length + 1;
            index++;
        }
        const link = best.lines[index].chars[position]?.w;
        if (link && best.away === 0) {
            this._openLink(link);
            return;
        }
        const lines = this._linesAt(best.at);
        const there = positionOf(lines, best.number + index, position);
        this._go(best.at, {start: there, end: there});
    }

    _openLink({target, page}) {
        if (page)
            this._host.act('page', page);
        else
            this._host.act('link', target);
    }

    _linesAt({block, row, cell}) {
        const found = this._blocks[block];
        return found?.type === 'table' ? found.rows[row]?.cells[cell] : found?.lines;
    }

    // Writes at a place, {block, row, cell}; `selected` is the end of it when left out. Null stops.
    _go(at, selected = null) {
        const was = this._at;
        const scrolled = this._scroll.vadjustment.value;
        if (at && !this._linesAt(at))
            at = {block: this._lastText()};
        if (at && this._blocks[at.block].type === 'table' && at.row === undefined)
            at = {block: at.block, row: 0, cell: 0};
        this._at = at;
        if (at && !was)
            this._begin();
        this._draw();
        if (!at)
            return;
        if (this._page.get_stage())
            this._scroll.vadjustment.value = scrolled;
        const end = [...shownText(this._lines)].length;
        const now = selected ?? {start: end, end};
        this._select({start: Math.min(now.start, end), end: Math.min(now.end, end)});
        this._keep();
        this._entry.clutter_text.grab_key_focus();
    }

    // What holds while any part of the note is written.
    _begin() {
        this._front = global.display.focus_window;
        this._left = false;
        this._undo = [];
        this._redo = [];
        // The empty desktop takes no keyboard focus, so a click on it ends nothing by itself.
        global.stage.connectObject('captured-event', (_stage, event) => {
            if (event.type() !== Clutter.EventType.BUTTON_PRESS &&
                event.type() !== Clutter.EventType.TOUCH_BEGIN)
                return Clutter.EVENT_PROPAGATE;
            const on = global.stage.get_event_actor(event);
            this._left = !this.actor.contains(on) && !this._menu?.isOpen;
            if (this._entry?.contains(on))
                return this._pressed(event);
            if (Main.layoutManager._backgroundGroup.contains(on)) {
                this.stop();
                this._host.leave();
            }
            return Clutter.EVENT_PROPAGATE;
        }, this);
        this._addBar();
    }

    stop() {
        if (!this._at)
            return;
        global.stage.disconnectObject(this);
        this._menu?.destroy();
        this._menu = null;
        this._bar.destroy();
        this._bar = null;
        this._place = this._sourceLine();
        this._go(null);
        this.flush();
        if (!this._host.preview)
            this._host.tell({event: 'noteDone', id: this._host.id});
    }

    // A text box with `lines`, which then are this._lines.
    _box(lines) {
        this._lines = lines;
        const entry = new St.Entry({
            can_focus: true, x_expand: true, // No higher than its text, which it would centre.
            accessible_name: 'Sticky note',
            style: `font-size: ${this._size}px; color: ${INK}; caret-color: ${INK};` +
                'background-color: transparent; border: none; padding: 0; box-shadow: none;' +
                'selection-background-color: rgba(43,42,39,0.25); selected-color: #2b2a27;',
        });
        const area = entry.clutter_text;
        area.set({
            single_line_mode: false, activatable: false, line_wrap: true,
            line_wrap_mode: Pango.WrapMode.WORD_CHAR, max_length: LONGEST,
            y_align: Clutter.ActorAlign.START,
        });
        this._entry = entry;
        this._pending = null; // How the next letter looks, if not as the one before.
        this._want = null;
        area.set_text(shownText(lines));
        this._look();
        // The shell sets the look anew with its style, after this signal's own handlers.
        entry.connect_after('style-changed', () => this._entry === entry && this._look());
        area.connect('text-changed', () => this._entry === entry && this._typed());
        area.connect('cursor-changed', () => this._entry === entry && this._follow());
        // The other end of the selection, which the text box sets last.
        area.connect('notify::selection-bound', () => this._entry === entry && this._follow());
        area.connect('key-press-event', (_actor, event) => this._key(event));
        // The text box pastes before it tells of the key, and only texts.
        entry.connect('captured-event', (_actor, event) => {
            if (event.type() !== Clutter.EventType.KEY_PRESS || keysOf(event) !== 'Ctrl+V')
                return Clutter.EVENT_PROPAGATE;
            const types = St.Clipboard.get_default().get_mimetypes(St.ClipboardType.CLIPBOARD);
            if (!types.includes('image/png') || types.some(type => type.startsWith('text/plain')))
                return Clutter.EVENT_PROPAGATE;
            this._addPicture(true);
            return Clutter.EVENT_STOP;
        });
        // GNOME gives the keyboard back to the window in front whenever windows change, as when the
        // desktop icons are drawn anew. The note keeps it until the user goes elsewhere.
        area.connect('key-focus-out', () => {
            // Not while this same signal is still being told to others.
            GLib.idle_add(GLib.PRIORITY_DEFAULT_IDLE, () => {
                if (this._entry !== entry || area.has_key_focus() || this._bar?.hover ||
                    this._menu?.isOpen || this._asking)
                    return GLib.SOURCE_REMOVE;
                if (this._left || Main.modalCount > 0 || global.display.focus_window !== this._front)
                    this.stop();
                else
                    area.grab_key_focus();
                return GLib.SOURCE_REMOVE;
            });
        });
        return entry;
    }

    // Where the cursor and the other end of the selection are; -1 is the end of the text.
    _selection() {
        const area = this._entry.clutter_text;
        const length = [...area.text].length;
        const at = position => position < 0 ? length : position;
        return {start: at(area.selection_bound), end: at(area.cursor_position)};
    }

    _select({start, end}) {
        this._selected = {start, end};
        this._quiet = true;
        this._entry.clutter_text.set_selection(end, start);
        this._quiet = false;
        this._light();
    }

    _look() {
        this._entry.clutter_text.set_attributes(looksOf(this._lines));
    }

    // Shows the lines after they were changed, with `then` selected.
    _put(then) {
        const area = this._entry.clutter_text;
        const words = shownText(this._lines);
        this._quiet = true;
        if (area.text !== words)
            area.set_text(words);
        this._quiet = false;
        this._look();
        this._select(then);
        const block = this._blocks[this._at.block];
        if (block.type === 'table')
            block.rows[this._at.row].raw = null;
        if (this._changed())
            this._keep();
        this._follow();
    }

    // Changes the lines with one of richText.js's functions.
    _change(how, ...more) {
        const {start, end} = this._selection();
        this._put(how(this._lines, start, end, ...more));
    }

    _typed() {
        if (this._quiet)
            return;
        let words = this._entry.clutter_text.text;
        const shown = shownText(this._lines);
        if (words === shown)
            return;
        if (this._at.row !== undefined)
            words = words.replaceAll('\n', ' ');
        const {start, end, words: typed} = difference(shown, words, this._selected);
        const lines = typed.split('\n').length;
        let then;
        if (start < end && isAddress(typed) && !isAddress(shown.slice(start, end))) {
            then = linked(this._lines, start, end, typed); // An address pasted on words.
        } else {
            then = replaced(this._lines, start, end, typed, typed ? this._pending : null);
            this._pending = then.plain ? PLAIN : typed ? this._pending : null;
        }
        // The text box sets the cursor once more after this signal.
        this._want = {start: then.start, end: then.end};
        if (!this._wantId) {
            this._wantId = GLib.idle_add(GLib.PRIORITY_HIGH, () => {
                this._wantId = 0;
                this._want = null;
                return GLib.SOURCE_REMOVE;
            });
        }
        // Undo takes whole words back.
        this._goesOn = /^\S$/.test(typed) && start === end && start === this._typedTo;
        this._put(then);
        this._goesOn = false;
        this._typedTo = this._selected.end;
        if (lines > 1 && this._at.row === undefined)
            this._readAgain();
        else if (typed === '-' && this._ruleHere())
            this._insert(NEW.rule);
        else if (typed === '/')
            this._slash();
    }

    _ruleHere() {
        const {index} = placeOf(this._lines, this._selected.end);
        const line = this._lines[index];
        return line.kind === 'text' && wordsOf(line.chars) === '---';
    }

    // What was pasted may have a table or a code block in it.
    _readAgain() {
        const place = placeOf(this._lines, this._selected.end);
        const line = this._sourceLine();
        const blocks = readNote(writeNote(this._blocks));
        if (blocks.length === this._blocks.length)
            return;
        this._blocks = blocks;
        this._goLine(line, this._lines[place.index].chars.length - place.column);
    }

    // The line of the file that is written.
    _sourceLine() {
        const before = this._blocks.slice(0, this._at.block).flatMap(writeBlock).length;
        const block = this._blocks[this._at.block];
        if (block.type === 'table')
            return before + (this._at.row > 0 ? this._at.row + 1 : 0);
        return before + (block.type === 'code' ? 1 : 0) +
            placeOf(this._lines, this._selected.end).index;
    }

    // Writes in that line, `fromEnd` letters before its end, or in the next one that has words.
    _goLine(line, fromEnd = 0) {
        let at = 0;
        for (const [block, one] of this._blocks.entries()) {
            const {length} = writeBlock(one);
            if (line < at + length && ['text', 'code'].includes(one.type)) {
                const index = Math.max(0, Math.min(one.lines.length - 1,
                    line - at - (one.type === 'code' ? 1 : 0)));
                const end = positionOf(one.lines, index, Math.max(0, one.lines[index].chars.length - fromEnd));
                this._go({block}, {start: end, end});
                return;
            }
            if (line < at + length && one.type === 'table') {
                this._go({block, row: Math.max(0, line - at - 1), cell: 0});
                return;
            }
            at += length;
        }
        this._go({block: this._lastText()}, null);
    }

    // Puts lines of Markdown below the one that is written, or in its place when it is empty.
    _insert(lines, after = this._sourceLine()) {
        if (!this._at)
            this._keep();
        const all = writeNote(this._blocks).split('\n');
        const line = Math.min(after ?? all.length - 1, all.length - 1);
        const empty = /^\s*$|^---$/.test(all[line]);
        const at = empty ? line : line + 1;
        all.splice(at, empty ? 1 : 0, ...lines);
        // Something to go on writing in.
        const ends = lines[0].startsWith('|') || lines[0].startsWith('```') ? 0 : lines.length;
        if (all[at + lines.length] !== '')
            all.splice(at + lines.length, 0, '');
        this._blocks = readNote(all.join('\n'));
        this._changed();
        this._goLine(at + ends);
    }

    _addPicture(paste) {
        this._place = this._sourceLine();
        if (!paste) {
            this.stop(); // For the window to choose a file in.
            this._host.leave();
            this._host.tell({event: 'notePicture', id: this._host.id});
            return;
        }
        St.Clipboard.get_default().get_content(St.ClipboardType.CLIPBOARD, 'image/png', (_clipboard, bytes) => {
            const size = bytes?.get_size() ?? 0;
            if (size > 0 && size <= MOST_PICTURE)
                this._host.tell({event: 'notePicture', id: this._host.id, png: GLib.base64_encode(bytes.toArray())});
        });
    }

    // Puts the cursor right after the user moved it, and keeps it in sight.
    _follow() {
        if (this._quiet || !this._entry)
            return;
        const area = this._entry.clutter_text;
        if (area.text !== shownText(this._lines))
            return; // _typed() comes.
        const now = this._selection();
        const wanted = this._want ?? {
            start: besideWords(this._lines, now.start, this._selected.start),
            end: besideWords(this._lines, now.end, this._selected.end),
        };
        if (!this._want && (now.start !== this._selected.start || now.end !== this._selected.end))
            this._pending = null;
        if (wanted.start !== now.start || wanted.end !== now.end)
            this._select(wanted);
        else
            this._selected = now;
        if (this._before)
            this._before.selected = this._selected;
        this._light();
        if (!this._entry.get_stage() || this._entry.height < 1)
            return;
        const [, , y, height] = area.position_to_coords(area.cursor_position);
        const {y: top} = area.apply_relative_transform_to_point(this._page, new Graphene.Point3D({x: 0, y}));
        const adjustment = this._scroll.vadjustment;
        if (top < adjustment.value)
            adjustment.value = top;
        else if (top + height > adjustment.value + adjustment.page_size)
            adjustment.value = top + height - adjustment.page_size;
    }

    // A press in the text box: on a tick box, or with Ctrl on a link.
    _pressed(event) {
        const area = this._entry.clutter_text;
        const [x, y] = event.get_coords();
        const [, left, top] = area.transform_stage_point(x, y);
        const position = area.coords_to_position(left, top);
        if (position < 0)
            return Clutter.EVENT_PROPAGATE;
        const {index, column} = placeOf(this._lines, position);
        const [, first] = area.position_to_coords(positionOf(this._lines, index, 0));
        if (this._lines[index].kind === 'task' && column < 0 && left < first) {
            const at = positionOf(this._lines, index, 0);
            this._put({...checked(this._lines, at, at), ...this._selected});
            return Clutter.EVENT_STOP;
        }
        const link = linkAt(this._lines, position);
        if (link && (event.get_state() & Clutter.ModifierType.CONTROL_MASK)) {
            this._openLink(link.wrap);
            return Clutter.EVENT_STOP;
        }
        return Clutter.EVENT_PROPAGATE;
    }

    // Keys.

    _key(event) {
        // First to the input method, as the text box does, or this key would overtake the letters
        // that are still there, or end a word that is being composed.
        if (!(event.get_flags() & Clutter.EventFlags.FLAG_INPUT_METHOD) &&
            Main.inputMethod.vfunc_filter_key_event(event))
            return Clutter.EVENT_STOP;
        this._want = null;
        const symbol = event.get_key_symbol();
        const keys = keysOf(event);
        if (symbol === Clutter.KEY_Escape) {
            this.stop();
            this._host.leave();
            return Clutter.EVENT_STOP;
        }
        const id = actionFor(keys);
        if (id) {
            this.run(id);
            return Clutter.EVENT_STOP;
        }
        if (/^(Ctrl|Alt)\+/.test(keys))
            return Clutter.EVENT_PROPAGATE;
        const shift = keys.startsWith('Shift+');
        const block = this._blocks[this._at.block];
        const {start, end} = this._selection();
        const length = [...this._entry.clutter_text.text].length;
        switch (symbol) {
        case Clutter.KEY_Return:
        case Clutter.KEY_KP_Enter:
            if (block.type === 'table')
                this._leave(1);
            else if (shift)
                return Clutter.EVENT_PROPAGATE;
            else
                this._enter();
            return Clutter.EVENT_STOP;
        case Clutter.KEY_Tab:
        case Clutter.KEY_ISO_Left_Tab: {
            const back = shift || symbol === Clutter.KEY_ISO_Left_Tab;
            if (block.type === 'table')
                this._nextCell(back ? -1 : 1);
            else if (block.type === 'text')
                this._change(indented, !back);
            else if (!back)
                this._put(replaced(this._lines, start, end, '    '));
            return Clutter.EVENT_STOP;
        }
        case Clutter.KEY_BackSpace:
            return start === end && this._backspace(block, end) ? Clutter.EVENT_STOP : Clutter.EVENT_PROPAGATE;
        case Clutter.KEY_Up:
        case Clutter.KEY_Down:
            if (!shift && this._atEdge(symbol === Clutter.KEY_Up ? 0 : length, end)) {
                this._leave(symbol === Clutter.KEY_Up ? -1 : 1);
                return Clutter.EVENT_STOP;
            }
            return Clutter.EVENT_PROPAGATE;
        default:
            return Clutter.EVENT_PROPAGATE;
        }
    }

    // "/" on an empty line lists what can be put there.
    _slash() {
        const {index} = placeOf(this._lines, this._selected.end);
        if (this._at.row === undefined && wordsOf(this._lines[index].chars) === '/')
            this._openMenu();
    }

    _enter() {
        const {index} = placeOf(this._lines, this._selection().end);
        const line = this._lines[index];
        if (line.kind === 'text' && /^```[\w+#-]*$/.test(wordsOf(line.chars))) {
            const open = wordsOf(line.chars);
            this._put(replaced(this._lines, positionOf(this._lines, index, 0),
                positionOf(this._lines, index, open.length), ''));
            this._insert([open, '', '```']);
            return;
        }
        this._change(entered);
    }

    _backspace(block, position) {
        if (block.type === 'table')
            return position === 0;
        if (block.type === 'code') {
            if (position > 0)
                return false;
            if (shownText(block.lines) === '') {
                this._blocks.splice(this._at.block, 1, newText());
                this._changed();
                const line = this._sourceLine();
                this._blocks = readNote(writeNote(this._blocks));
                this._goLine(line);
            }
            return true;
        }
        const then = unmade(this._lines, position);
        if (then) {
            this._put(then);
            return true;
        }
        const before = this._blocks[this._at.block - 1];
        if (position > 0 || !before)
            return position === 0;
        if (['picture', 'rule'].includes(before.type)) {
            const line = this._sourceLine() - 1;
            const rest = [...shownText(this._lines.slice(0, 1))].length;
            this._blocks.splice(this._at.block - 1, 1);
            this._changed();
            this._blocks = readNote(writeNote(this._blocks));
            this._goLine(line, rest);
        } else {
            this._leave(-1);
        }
        return true;
    }

    // Whether the cursor is in the first or last line of the text box, as it is wrapped.
    _atEdge(edge, cursor) {
        const area = this._entry.clutter_text;
        return area.position_to_coords(edge)[2] === area.position_to_coords(cursor)[2];
    }

    // To the part above (-1) or below (1); below the last one a new line is made.
    _leave(step) {
        const {block, row, cell} = this._at;
        const table = this._blocks[block];
        if (table.type === 'table' && table.rows[row + step]) {
            this._go({block, row: row + step, cell});
            return;
        }
        let next = block + step;
        while (this._blocks[next] && !['text', 'code', 'table'].includes(this._blocks[next].type))
            next += step;
        const to = this._blocks[next];
        if (!to) {
            if (step > 0 && table.type !== 'text')
                this._go({block: this._lastText()}, null);
            return;
        }
        if (to.type === 'table')
            this._go({block: next, row: step > 0 ? 0 : to.rows.length - 1, cell: 0});
        else
            this._go({block: next}, step > 0 ? this._firstOf(to) : null);
    }

    _firstOf({lines}) {
        const at = positionOf(lines, 0, 0);
        return {start: at, end: at};
    }

    // The next cell; after the last one a new row.
    _nextCell(step) {
        const {block, row, cell} = this._at;
        const table = this._blocks[block];
        const columns = table.rows[0].cells.length;
        const next = row * columns + cell + step;
        if (next < 0)
            return;
        if (next >= table.rows.length * columns) {
            changedTable(table, {row});
            this._changed();
        }
        this._go({block, row: Math.floor(next / columns), cell: next % columns});
    }

    // Does what a key, a button or the menu asks for.
    run(id) {
        const {start, end} = this._selection();
        if (STYLES.includes(id)) {
            this._style(id);
        } else if (this._at.row === undefined && this._blocks[this._at.block].type === 'text' &&
            /^(text|heading\d|task|item|number|quote)$/.test(id)) {
            this._change(shaped, id);
        } else if (NEW[id] && this._at.row === undefined) {
            this._insert(NEW[id]);
        } else {
            const steps = {
                picture: () => this._addPicture(false),
                link: () => this._askLink(start, end),
                tick: () => this._blocks[this._at.block].type === 'text' && this._change(checked),
                up: () => this._change(moved, -1),
                down: () => this._change(moved, 1),
                double: () => this._at.row === undefined && this._change(doubled),
                undo: () => this._step(this._undo, this._redo),
                redo: () => this._step(this._redo, this._undo),
                new: () => this._host.another(),
                close: () => {
                    this.stop();
                    this._host.leave();
                },
                open: () => {
                    this.stop();
                    this._host.act('open');
                },
                row: () => this._changeTable({row: this._at.row}, 1, 0),
                column: () => this._changeTable({column: this._at.cell}, 0, 1),
                rowGone: () => this._changeTable({row: this._at.row, gone: true}, -1, 0),
                columnGone: () => this._changeTable({column: this._at.cell, gone: true}, 0, -1),
                tableGone: () => {
                    const line = this._sourceLine() - (this._at.row > 0 ? this._at.row + 1 : 0);
                    this._blocks.splice(this._at.block, 1, newText());
                    this._changed();
                    this._blocks = readNote(writeNote(this._blocks));
                    this._goLine(line);
                },
            };
            steps[id]?.();
        }
    }

    _changeTable(what, rows, cells) {
        const {block, row, cell} = this._at;
        const table = this._blocks[block];
        changedTable(table, what);
        this._changed();
        const within = (at, count) => Math.max(0, Math.min(count - 1, at));
        this._go({
            block, row: within(row + rows, table.rows.length),
            cell: within(cell + cells, table.rows[0].cells.length),
        });
    }

    // On the selection, or for what is typed next.
    _style(name) {
        const {start, end} = this._selection();
        if (start !== end) {
            this._put(styled(this._lines, start, end, name));
            return;
        }
        this._pending = {s: this._styleHere() ^ STYLE[name], w: null};
        this._light();
    }

    _styleHere() {
        if (this._pending)
            return this._pending.s;
        const {index, column} = placeOf(this._lines, this._selection().end);
        return this._lines[index].chars[column - 1]?.s ?? 0;
    }

    // Shows at the foot which styles the selection has.
    _light() {
        if (!this._bar || !this._entry)
            return;
        const {start, end} = this._selection();
        const here = this._styleHere();
        for (const [name, it] of this._lights) {
            const on = start === end ? here & STYLE[name] : hasStyle(this._lines, start, end, name);
            it.style = it.style.replace(/background-color: [^;]*;/,
                `background-color: ${on ? rgba(INK, 0.16) : 'transparent'};`);
        }
    }

    // The address of a link is typed at the foot of the note.
    _askLink(start, end) {
        const now = linkAt(this._lines, end);
        if (start === end && !now)
            return;
        const at = start === end ? now : {start, end};
        const entry = new St.Entry({
            text: now?.wrap.target ?? '', hint_text: 'https://', can_focus: true, x_expand: true,
            accessible_name: 'Address of the link',
            style: `font-size: 13px; color: ${INK}; caret-color: ${INK}; padding: 4px 8px;` +
                'background-color: rgba(255,255,255,0.7); border: none; border-radius: 6px;' +
                'selection-background-color: rgba(43,42,39,0.25); selected-color: #2b2a27;',
        });
        this._asking = entry;
        this._bar.hide();
        this._column.add_child(entry);
        const done = ok => {
            if (this._asking !== entry)
                return;
            this._asking = null;
            const address = entry.text.trim();
            this._bar?.show();
            GLib.idle_add(GLib.PRIORITY_DEFAULT, () => {
                entry.destroy();
                return GLib.SOURCE_REMOVE;
            });
            if (!this._entry)
                return;
            const whole = /^[\w-]+(\.[\w-]+)+(\/\S*)?$/.test(address) ? `https://${address}` : address;
            if (ok && (whole === '' || isAddress(whole))) {
                const {end: after} = linked(this._lines, at.start, at.end, whole);
                this._put({start: after, end: after});
            }
            this._entry.clutter_text.grab_key_focus();
        };
        entry.clutter_text.connect('activate', () => done(true));
        entry.clutter_text.connect('key-press-event', (_actor, event) => {
            if (event.get_key_symbol() !== Clutter.KEY_Escape)
                return Clutter.EVENT_PROPAGATE;
            done(false);
            return Clutter.EVENT_STOP;
        });
        entry.clutter_text.connect('key-focus-out', () => done(false));
        entry.clutter_text.grab_key_focus();
        entry.clutter_text.set_selection(-1, 0);
    }

    _addBar() {
        this._bar = box(false, 0, {x_align: Clutter.ActorAlign.START, reactive: true, track_hover: true});
        this._lights = new Map();
        const add = (label, name, run, style = '') => {
            const it = new St.Button({
                label, accessible_name: name, track_hover: true, can_focus: false,
                style: `width: 26px; height: 28px; border-radius: 6px; color: ${INK};` +
                    `font-size: 15px; background-color: transparent; ${style}`,
            });
            it.connect('clicked', () => {
                run();
                if (!this._menu?.isOpen)
                    this._entry?.clutter_text.grab_key_focus();
            });
            this._bar.add_child(it);
            return it;
        };
        const style = (label, id, look) => {
            const {name, keys} = ACTIONS.find(action => action.id === id);
            this._lights.set(id, add(label, `${name}, ${keys[0]}`, () => this.run(id), look));
        };
        style('B', 'bold', 'font-weight: bold;');
        style('I', 'italic', 'font-style: italic;');
        style('U', 'underline', 'text-decoration: underline;');
        style('S', 'strike', 'text-decoration: line-through;');
        add('☑', 'To-do list', () => this.run('task'));
        add('•', 'List', () => this.run('item'));
        this._more = add('+', 'Headings, tables, pictures and more', () => this._openMenu());
        add('A', 'Size of the text', () => {
            const sizes = Object.keys(TEXT_SIZES);
            const now = sizes.indexOf(this._host.spec.settings.textSize ?? 'normal');
            const next = sizes[(now + 1) % sizes.length];
            this._size = TEXT_SIZES[next];
            this._host.spec.settings.textSize = next;
            this._host.tell({event: 'set', id: this._host.id, key: 'textSize', value: next});
            this._go(this._at, this._selected);
        });
        this._column.add_child(this._bar);
    }

    _openMenu() {
        this._menu?.destroy();
        const menu = new PopupMenu.PopupMenu(this._more, 0.5, St.Side.TOP);
        this._menu = menu;
        Main.uiGroup.add_child(menu.actor);
        menu.actor.hide();
        new PopupMenu.PopupMenuManager(this._more).addMenu(menu);
        const list = this._at.row === undefined
            ? ACTIONS.filter(action => action.menu)
            : [...TABLE_ACTIONS, ...ACTIONS.filter(({id}) => ['mark', 'code', 'link'].includes(id))];
        for (const {id, name, keys = []} of list) {
            const item = new PopupMenu.PopupMenuItem(name);
            item.style = 'padding-top: 5px; padding-bottom: 5px;';
            if (keys.length > 0) {
                item.add_child(new St.Label({
                    text: keys[0], x_expand: true, x_align: Clutter.ActorAlign.END,
                    y_align: Clutter.ActorAlign.CENTER, style: 'font-size: 11px; padding-left: 24px;',
                    opacity: 160,
                }));
            }
            item.connect('activate', () => {
                this._unslash();
                this.run(id);
            });
            menu.addMenuItem(item);
        }
        menu.connect('open-state-changed', (_menu, open) => {
            if (!open)
                this._entry?.clutter_text.grab_key_focus();
        });
        menu.open();
        menu.actor.navigate_focus(null, St.DirectionType.TAB_FORWARD, false);
    }

    _unslash() {
        const {index} = placeOf(this._lines, this._selected.end);
        if (wordsOf(this._lines[index].chars) === '/') {
            const at = positionOf(this._lines, index, 0);
            this._put(replaced(this._lines, at, at + 1, ''));
        }
    }
}
