// SPDX-License-Identifier: GPL-3.0-or-later
// The text of sticky notes (NOT-123 to NOT-125): the Markdown that their buttons write, how it is
// shown, and what is saved when. It knows nothing of the shell, so that Node can check it.
// Positions count characters as Clutter does, whole code points, not JavaScript's units.

const MARKS = {
    bold: ['**', '**'], italic: ['*', '*'], underline: ['<u>', '</u>'], strike: ['~~', '~~'],
};
const TASK = /^(\s*)[-*+] \[([ xX])\] /;
const LIST = /^(\s*)[-*+] (?!\[[ xX]\] )/;
const HEADING = /^(#{1,6}) /;
const LONGEST = 100000; // As Daylayer takes them.

const letters = text => [...text];
const bytes = text => new TextEncoder().encode(text).length;
const escaped = text => text.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');

// Edits give {text, start, end}: the new text and what is selected then.

// Puts a mark around the selection, or takes it away. Without a selection, around the cursor.
export function marked(text, start, end, what) {
    const [open, close] = MARKS[what].map(letters);
    const all = letters(text);
    const [from, to] = [Math.min(start, end), Math.max(start, end)];
    const before = all.slice(0, from);
    const inner = all.slice(from, to);
    const after = all.slice(to);
    const mark = open[0];
    const ends = before.slice(-open.length).join('') === open.join('') &&
        after.slice(0, close.length).join('') === close.join('');
    // One star inside two is bold, not italic; three are both.
    const run = list => list.findIndex(letter => letter !== mark);
    const stars = Math.min(run([...before.toReversed(), '']), run([...after, '']));
    const inside = what === 'italic' ? ends && stars % 2 === 1 : ends;
    if (inside) {
        return {
            text: [...before.slice(0, -open.length), ...inner, ...after.slice(close.length)]
                .join('').slice(0, LONGEST),
            start: from - open.length, end: to - open.length,
        };
    }
    return {
        text: [...before, ...open, ...inner, ...close, ...after].join(''),
        start: from + open.length, end: to + open.length,
    };
}

// Changes every line that the selection touches; the cursor stays at the end of the last one.
function withLines(text, start, end, change) {
    const all = letters(text);
    const [from, to] = [Math.min(start, end), Math.max(start, end)];
    const first = all.lastIndexOf('\n', from - 1) + 1;
    const next = all.indexOf('\n', to);
    const last = next < 0 ? all.length : next;
    const kept = from === 0 ? 0 : first; // lastIndexOf(…, -1) looks at the last one.
    const lines = all.slice(kept, last).join('').split('\n');
    const now = letters(change(lines).join('\n'));
    const at = kept + now.length;
    return {
        text: [...all.slice(0, kept), ...now, ...all.slice(last)].join(''),
        start: from === to ? at : kept, end: at,
    };
}

const bare = line => line.replace(TASK, '$1').replace(LIST, '$1');

// Makes the lines tasks ("task") or list items ("list"), or plain again when they all are.
export function listed(text, start, end, what) {
    const shape = what === 'task' ? TASK : LIST;
    const sign = what === 'task' ? '- [ ] ' : '- ';
    return withLines(text, start, end, lines => {
        const already = lines.every(line => shape.test(line));
        return lines.map(line => already ? bare(line) : bare(line).replace(/^\s*/, `$&${sign}`));
    });
}

// Enter in a list: the next item, or the end of the list when the item is empty. Null for a plain
// new line.
export function continued(text, cursor) {
    const all = letters(text);
    const start = cursor === 0 ? 0 : all.lastIndexOf('\n', cursor - 1) + 1;
    const line = all.slice(start, cursor).join('');
    const found = line.match(TASK) ?? line.match(LIST);
    if (!found)
        return null;
    if (line.length === found[0].length) {
        return {
            text: [...all.slice(0, start), ...all.slice(cursor)].join(''), start, end: start,
        };
    }
    const next = letters(`\n${found[1]}- ${TASK.test(line) ? '[ ] ' : ''}`);
    const at = cursor + next.length;
    return {text: [...all.slice(0, cursor), ...next, ...all.slice(cursor)].join(''), start: at, end: at};
}

// Ticks the task on line number `line`, or takes the tick away.
export function ticked(text, line) {
    const lines = text.split('\n');
    lines[line] = lines[line]?.replace(/^(\s*[-*+] \[)([ xX])(\] )/,
        (_all, before, tick, after) => before + (tick === ' ' ? 'x' : ' ') + after);
    return line < lines.length && lines[line] !== undefined ? lines.join('\n') : text;
}

// The marks of a line as [{what, start, end, open, close}], positions in JavaScript's units, for
// markup() and attributes(). What is in `code` stays as it is.
function spansOf(line) {
    const found = [];
    const taken = [];
    const free = (from, to) => !taken.some(([a, b]) => from < b && a < to);
    const look = (pattern, what, open, close) => {
        for (const match of line.matchAll(pattern)) {
            const from = match.index;
            const to = from + match[0].length;
            // Only its signs are used up: bold may have italic in it.
            if (free(from, from + open) && free(to - close, to)) {
                found.push({what, start: from, end: to, open, close});
                taken.push(...(what === 'code' ? [[from, to]] : [[from, from + open], [to - close, to]]));
            }
        }
    };
    look(/`[^`]+`/g, 'code', 1, 1);
    look(/\*\*(?=\S).*?\S?\*\*/g, 'bold', 2, 2);
    look(/~~(?=\S).*?\S?~~/g, 'strike', 2, 2);
    look(/<u>.+?<\/u>/g, 'underline', 3, 4);
    look(/(?<![*\w])\*(?=[^\s*]).*?[^\s*]\*(?!\*)|(?<![*\w])\*[^\s*]\*(?!\*)/g, 'italic', 1, 1);
    return found.filter(span => span.end - span.start > span.open + span.close);
}

const TAGS = {bold: 'b', italic: 'i', strike: 's', underline: 'u', code: 'tt'};

// A line as Pango markup without its signs. Everything the user wrote is escaped.
export function markup(line) {
    const spans = spansOf(line);
    const at = new Map(); // What to write at a position, and how many characters it takes there.
    const put = (position, skip, words) => {
        const now = at.get(position) ?? {skip: 0, words: ''};
        at.set(position, {skip: Math.max(now.skip, skip), words: now.words + words});
    };
    // Tags must nest: split them at every edge.
    const edges = [...new Set(spans.flatMap(({start, end, open, close}) =>
        [start + open, end - close]))].sort((a, b) => a - b);
    for (const {start, end, open, close} of spans) {
        put(start, open, '');
        put(end - close, close, '');
    }
    let result = '';
    let from = 0;
    for (const to of [...edges, line.length]) {
        const active = spans.filter(({start, end, open, close}) =>
            start + open <= from && from < end - close);
        let piece = '';
        for (let i = from; i < to;) {
            const skip = at.get(i)?.skip ?? 0;
            if (skip > 0) {
                i += skip;
            } else {
                piece += line[i];
                i++;
            }
        }
        const tags = active.map(({what}) => TAGS[what]);
        if (piece) {
            result += tags.map(tag => `<${tag}>`).join('') + escaped(piece) +
                tags.toReversed().map(tag => `</${tag}>`).join('');
        }
        from = to;
    }
    return result;
}

// The note for reading: [{kind, markup, plain, level, done, indent, line}], `kind` being 'text',
// 'heading', 'task' or 'item'.
export function linesOf(text) {
    return text.split('\n').map((line, number) => {
        const task = line.match(TASK);
        const item = line.match(LIST);
        const heading = line.match(HEADING);
        const sign = task ?? item ?? heading;
        const rest = sign ? line.slice(sign[0].length) : line;
        let kind = 'text';
        if (sign)
            kind = task ? 'task' : item ? 'item' : 'heading';
        return {
            kind, markup: markup(rest), plain: rest, line: number,
            level: heading ? heading[1].length : 0,
            done: Boolean(task) && task[2] !== ' ',
            indent: task || item ? Math.min(6, Math.floor(sign[1].length / 2)) : 0,
        };
    });
}

// How the text looks while it is edited, for Pango.AttrList.from_string(): the marks as they will
// be, their signs faint. Positions there count bytes.
export function attributes(text) {
    const parts = [];
    const add = (from, to, what) => parts.push(`${from} ${to} ${what}`);
    const looks = {
        bold: 'weight bold', italic: 'style italic', strike: 'strikethrough true',
        underline: 'underline single', code: 'family Monospace',
    };
    const faint = 'foreground-alpha 26000';
    let at = 0;
    for (const line of text.split('\n')) {
        const byte = index => at + bytes(line.slice(0, index));
        for (const {what, start, end, open, close} of spansOf(line)) {
            add(byte(start + open), byte(end - close), looks[what]);
            add(byte(start), byte(start + open), faint);
            add(byte(end - close), byte(end), faint);
        }
        const heading = line.match(HEADING);
        if (heading) {
            add(at, byte(heading[0].length), faint);
            add(at, byte(line.length), 'weight bold');
        }
        at += bytes(line) + 1;
    }
    return parts.join('\n');
}

// Keeps a note's text until Daylayer says that it is in the file. One change is on its way at a
// time, with the text it was made from, so that Daylayer sees when the file changed meanwhile and
// keeps both.
export class NoteSync {
    constructor() {
        this.text = '';
        this.base = ''; // What the file has, as far as is known here.
        this.sent = null;
    }

    get dirty() {
        return this.text !== this.base;
    }

    edit(text) {
        this.text = text;
    }

    // What to send now, or null.
    next() {
        if (this.sent !== null || !this.dirty)
            return null;
        this.sent = this.text;
        return {text: this.text, base: this.base};
    }

    // No answer came, or it could not be saved: next() gives it again.
    again() {
        this.sent = null;
    }

    // The text that the file has. True when another text is to be shown.
    received(text) {
        if (this.sent !== null && text === this.sent) {
            this.base = text;
            this.sent = null;
            return false;
        }
        if (this.dirty)
            return false;
        const other = text !== this.text;
        this.base = text;
        this.text = text;
        return other;
    }
}
