// SPDX-License-Identifier: GPL-3.0-or-later
// The text of sticky notes (NOT-124, NOT-142 to NOT-144): Markdown read into lines of styled
// letters, changed there, and written again. So the widget can show a note without any sign, also
// while it is written. A line that was not changed is written as it was. It knows nothing of the
// shell, so that Node can check it. Positions count whole characters, as Clutter does.
//
// A note is a list of blocks: {type: 'text', lines}, {type: 'code', open, lines, close},
// {type: 'table', rows, head}, {type: 'picture', raw, name, target} and {type: 'rule', raw}.
// A line is {kind, level, indent, sign, number, done, callout, chars, raw}; `kind` is 'text',
// 'heading', 'item', 'task', 'number', 'quote' or, in a code block, 'code'.
// A letter is {c, s, w}: itself, its styles as bits of STYLE, and the link it is in or null.

export const LONGEST = 100000; // As Daylayer takes them.

// The outermost sign first.
const ORDER = ['strike', 'underline', 'mark', 'bold', 'italic', 'code'];
export const STYLE = Object.fromEntries(ORDER.map((name, index) => [name, 1 << index]));
const SIGNS = {
    strike: ['~~', '~~'], underline: ['<u>', '</u>'], mark: ['==', '=='], bold: ['**', '**'],
};

// As Daylayer's own notes read them, in core/notes/note_text.cpp.
const LIST = /^([ \t]*)([-*+]|\d{1,9}[.)])([ \t]+)(\[[ xX]\][ \t]+)?/;
const HEADING = /^ {0,3}(#{1,6})[ \t]+/;
const QUOTE = /^ {0,3}(?:> ?)+/;
const CALLOUT = /^\[!(note|tip|warning)\][ \t]*/i;
const RULE = /^ {0,3}([-*_])(?:[ \t]*\1){2,}[ \t]*$/;
const FENCE = /^ {0,3}(`{3,}|~{3,})(.*)$/;
const ROW = /^\s*\|/;
const UNDER_HEAD = /^\s*\|?\s*:?-+:?\s*(?:\|\s*:?-+:?\s*)*\|?\s*$/;
const PICTURE = /^\s*!\[([^\]]*)\]\((?:<([^>]*)>|([^)\s]*))(?:\s+"[^"]*")?\)\s*$/;

const INDENT = '    '; // Enough for an item under "1. " as well.

// Reading.

// The signs and styles in a line, as [{from, to, style, wrap, open, close}] in JavaScript's units.
function spansOf(line) {
    const found = [];
    const closed = []; // Nothing is styled in these.
    const free = (from, to) => !closed.some(([a, b]) => from < b && a < to);
    const add = (match, open, close, more) =>
        found.push({from: match.index, to: match.index + match[0].length, open, close, ...more});
    const close = match => closed.push([match.index, match.index + match[0].length]);
    for (const match of line.matchAll(/(?<!`)(`+)(?!`)(.+?)(?<!`)\1(?!`)/g)) {
        add(match, match[1].length, match[1].length, {style: 'code'});
        close(match);
    }
    for (const match of line.matchAll(/\[\[([^[\]|#]+)(?:#[^[\]|]*)?(?:\|([^[\]|]+))?\]\]/g)) {
        if (!free(match.index, match.index + match[0].length))
            continue;
        const open = match[2] ? match[0].length - match[2].length - 2 : 2;
        add(match, open, 2, {
            wrap: {page: match[1].trim(), open: match[0].slice(0, open), close: ']]'},
        });
        close(match);
    }
    // A picture among words shows its name. Without one it stays as it was written.
    for (const match of line.matchAll(/(!?\[)([^\]]+)(\]\((?:<([^>]*)>|([^)\s]*))(?:\s+"[^"]*")?\))/g)) {
        if (!free(match.index, match.index + match[0].length))
            continue;
        add(match, match[1].length, match[3].length, {
            wrap: {target: match[4] ?? match[5], open: match[1], close: match[3]},
        });
        const end = match.index + match[0].length;
        closed.push([match.index, match.index + match[1].length], [end - match[3].length, end]);
    }
    for (const match of line.matchAll(/\bhttps?:\/\/[^\s<>"]*[^\s<>".,;:!?)\]'*_~=]/g)) {
        if (free(match.index, match.index + match[0].length)) {
            add(match, 0, 0, {wrap: {target: match[0], open: '', close: ''}});
            close(match);
        }
    }
    const style = (pattern, name, open, end) => {
        for (const match of line.matchAll(pattern)) {
            const last = match.index + match[0].length;
            if (free(match.index, match.index + open) && free(last - end, last))
                add(match, open, end, {style: name});
        }
    };
    style(/<u>.+?<\/u>/g, 'underline', 3, 4);
    style(/==(?=[^\s=]).*?(?<=[^\s=])==(?!=)/g, 'mark', 2, 2);
    style(/(\*\*|__)(?=\S)(.+?)(?<=\S)\1(?!\*)/g, 'bold', 2, 2);
    style(/(~~)(?=\S)(.+?)(?<=\S)\1/g, 'strike', 2, 2);
    style(/(?<![\w*])\*(?![\s*]).*?(?<![\s*])\*(?![\w*])/g, 'italic', 1, 1);
    style(/(?<!\w)_(?![\s_]).*?(?<![\s_])_(?!\w)/g, 'italic', 1, 1);
    style(/(?<=\*\*)\*(?![\s*]).*?(?<![\s*])\*(?=\*\*)/g, 'italic', 1, 1);
    return found;
}

// A line's words as letters.
export function readWords(words) {
    const chars = [];
    const spans = words.length > 4000 ? [] : spansOf(words);
    let at = 0;
    for (const c of words) {
        let s = 0;
        let w = null;
        let hidden = false;
        for (const span of spans) {
            if (at < span.from || at >= span.to)
                continue;
            if (at < span.from + span.open || at >= span.to - span.close)
                hidden = true;
            else if (span.style)
                s |= STYLE[span.style];
            else
                w = span.wrap;
        }
        if (!hidden)
            chars.push({c, s, w});
        at += c.length;
    }
    return chars;
}

const plainLine = (chars = []) => ({
    kind: 'text', level: 0, indent: '', sign: '', number: 0, done: false, callout: '', chars, raw: null,
});

function readLine(raw) {
    const line = {...plainLine(), raw};
    let from = 0;
    const heading = raw.match(HEADING);
    const quote = raw.match(QUOTE);
    const list = raw.match(LIST);
    if (heading) {
        line.kind = 'heading';
        line.level = heading[1].length;
        from = heading[0].length;
    } else if (quote) {
        line.kind = 'quote';
        from = quote[0].length;
        const callout = raw.slice(from).match(CALLOUT);
        if (callout) {
            line.callout = callout[1].toLowerCase();
            from += callout[0].length;
        }
    } else if (list) {
        const number = /^\d/.test(list[2]);
        line.kind = list[4] ? 'task' : number ? 'number' : 'item';
        line.indent = list[1];
        line.sign = number ? list[2].at(-1) : list[2];
        line.number = number ? parseInt(list[2]) : 0;
        line.done = Boolean(list[4]) && list[4][1] !== ' ';
        from = list[0].length;
    }
    line.chars = readWords(raw.slice(from));
    return line;
}

const cellOf = (words = '') => ({...plainLine(readWords(words)), kind: 'cell'});

// The cells of a row. "\|" is a sign in a cell.
function readRow(raw) {
    const cells = raw.trim().replace(/^\|/, '').replace(/(?<!\\)\|$/, '').split(/(?<!\\)\|/);
    return cells.map(cell => [cellOf(cell.trim().replaceAll('\\|', '|'))]);
}

// The blocks of a note. There is always one.
export function readNote(source) {
    const blocks = [];
    const lines = source.split('\n');
    for (let i = 0; i < lines.length; i++) {
        const raw = lines[i];
        const fence = raw.match(FENCE);
        if (fence && !fence[2].includes('`')) {
            const sign = new RegExp(`^ {0,3}\\${fence[1][0]}{${Math.min(fence[1].length, 1000)},}[ \\t]*$`);
            let end = i + 1;
            while (end < lines.length && !sign.test(lines[end]))
                end++;
            const inside = lines.slice(i + 1, end);
            blocks.push({
                type: 'code', open: raw, close: lines[end] ?? null,
                lines: inside.map(line => ({
                    ...plainLine([...line].map(c => ({c, s: 0, w: null}))), kind: 'code', raw: line,
                })),
            });
            i = end;
            continue;
        }
        if (RULE.test(raw)) {
            blocks.push({type: 'rule', raw});
            continue;
        }
        const picture = raw.match(PICTURE);
        if (picture) {
            blocks.push({type: 'picture', raw, name: picture[1], target: picture[2] ?? picture[3]});
            continue;
        }
        if (ROW.test(raw) && UNDER_HEAD.test(lines[i + 1] ?? '') && lines[i + 1].includes('-')) {
            let end = i + 2;
            while (end < lines.length && ROW.test(lines[end]))
                end++;
            const head = lines[i + 1];
            const rows = [raw, ...lines.slice(i + 2, end)].map(line => ({raw: line, cells: readRow(line)}));
            const columns = Math.max(...rows.map(({cells}) => cells.length));
            for (const {cells} of rows) {
                while (cells.length < columns)
                    cells.push([cellOf()]);
            }
            blocks.push({type: 'table', head, rows});
            i = end - 1;
            continue;
        }
        if (blocks.at(-1)?.type !== 'text')
            blocks.push({type: 'text', lines: []});
        blocks.at(-1).lines.push(readLine(raw));
    }
    return blocks;
}

// Writing.

// Letters in a run that `of` finds the same in, as [[value, letters]].
function runs(chars, of) {
    const result = [];
    for (const char of chars) {
        const value = of(char);
        if (result.length > 0 && result.at(-1)[0] === value)
            result.at(-1)[1].push(char);
        else
            result.push([value, [char]]);
    }
    return result;
}

export const wordsOf = chars => chars.map(({c}) => c).join('');

// Puts signs around the words, not around the spaces at their ends, where they would not count.
function around(chars, [open, close], inner) {
    const blank = ({c}) => /^\s$/.test(c);
    let from = 0;
    let to = chars.length;
    while (from < to && blank(chars[from]))
        from++;
    while (to > from && blank(chars[to - 1]))
        to--;
    if (from === to)
        return wordsOf(chars);
    return wordsOf(chars.slice(0, from)) + open + inner(chars.slice(from, to)) + close +
        wordsOf(chars.slice(to));
}

function writeStyles(chars, order, italic) {
    if (order.length === 0)
        return wordsOf(chars);
    const [name, ...rest] = order;
    return runs(chars, ({s}) => Boolean(s & STYLE[name])).map(([on, part]) => {
        if (!on)
            return writeStyles(part, rest, italic);
        if (name === 'code') {
            const sign = part.some(({c}) => c === '`') ? '``' : '`';
            return sign + wordsOf(part) + sign;
        }
        const signs = name === 'italic' ? [italic, italic] : SIGNS[name];
        return around(part, signs, inner => writeStyles(inner, rest, italic));
    }).join('');
}

export function writeWords(chars) {
    // One star beside two others would not be read as one.
    const italic = chars.some(({s}) => s & STYLE.bold) ? '_' : '*';
    return runs(chars, ({w}) => w).map(([wrap, part]) => {
        // An address that was changed is the words it has now.
        const words = writeStyles(part, ORDER, italic);
        return wrap ? wrap.open + words + wrap.close : words;
    }).join('');
}

function writeLine(line) {
    if (line.raw !== null)
        return line.raw;
    const sign = line.number > 0 || line.kind === 'number'
        ? `${line.number}${line.sign || '.'}` : line.sign || '-';
    const words = writeWords(line.chars);
    switch (line.kind) {
    case 'heading': return `${'#'.repeat(line.level)} ${words}`;
    case 'quote': return `> ${line.callout ? `[!${line.callout}] ` : ''}${words}`;
    case 'item': return `${line.indent}${sign} ${words}`;
    case 'number': return `${line.indent}${sign} ${words}`;
    case 'task': return `${line.indent}${sign} [${line.done ? 'x' : ' '}] ${words}`;
    case 'code': return wordsOf(line.chars);
    default: return words;
    }
}

export function writeBlock(block) {
    switch (block.type) {
    case 'text': return block.lines.map(writeLine);
    case 'code':
        return [block.open, ...block.lines.map(writeLine), ...(block.close === null ? [] : [block.close])];
    case 'table': {
        const rows = block.rows.map(({raw, cells}) => raw ??
            `| ${cells.map(([line]) => writeWords(line.chars).replaceAll('|', '\\|')).join(' | ')} |`);
        return [rows[0], block.head, ...rows.slice(1)];
    }
    default: return [block.raw];
    }
}

export const writeNote = blocks => blocks.flatMap(writeBlock).join('\n');

// What is shown of a block's `lines`, and what was changed in it. All of them change the lines
// they are given and answer with what is selected then, as {start, end}.

const PREFIX = {note: '▎ℹ ', tip: '▎✓ ', warning: '▎⚠ '};

export const depthOf = line => Math.min(6, Math.floor(line.indent.replaceAll('\t', INDENT).length / 2));

// What stands before the words of a line in the editor.
export function prefixOf(line) {
    const space = '   '.repeat(depthOf(line));
    switch (line.kind) {
    case 'item': return `${space}• `;
    case 'task': return `${space}${line.done ? '☑' : '☐'} `;
    case 'number': return `${space}${line.number}${line.sign || '.'} `;
    case 'quote': return PREFIX[line.callout] ?? '▎ ';
    default: return '';
    }
}

export const shownText = lines =>
    lines.map(line => prefixOf(line) + wordsOf(line.chars)).join('\n');

// Where a position is: the line, and the letter in it; below 0 in what stands before the words.
export function placeOf(lines, position) {
    let at = 0;
    for (const [index, line] of lines.entries()) {
        const before = [...prefixOf(line)].length;
        const end = at + before + line.chars.length;
        if (position <= end || index === lines.length - 1)
            return {index, column: Math.min(position, end) - at - before};
        at = end + 1;
    }
    return {index: 0, column: 0};
}

export function positionOf(lines, index, column) {
    let at = 0;
    for (const line of lines.slice(0, index))
        at += [...prefixOf(line)].length + line.chars.length + 1;
    return at + [...prefixOf(lines[index])].length + column;
}

// A position that is in what stands before the words, moved out of it. Going back from the first
// letter leads to the line above.
export function besideWords(lines, position, before = -1) {
    const {index, column} = placeOf(lines, position);
    if (column >= 0)
        return position;
    const first = positionOf(lines, index, 0);
    return before === first && position === first - 1 && index > 0
        ? positionOf(lines, index - 1, lines[index - 1].chars.length) : first;
}

const sorted = (start, end) => [Math.min(start, end), Math.max(start, end)];

// What is typed at a place looks like the letter before it. Code and links end with their last
// letter.
function styleAt(line, column) {
    const before = line.chars[column - 1];
    const after = line.chars[column];
    if (!before)
        return {s: 0, w: null};
    return {
        s: before.s & ~(after && after.s & STYLE.code ? 0 : STYLE.code),
        w: after && after.w === before.w ? before.w : null,
    };
}

// Reads the line again as it will be read from the file, so that "**" typed after some words makes
// them bold, and "# " a heading. True when signs went.
function settle(lines, index) {
    const line = lines[index];
    if (line.kind === 'code')
        return false;
    if (line.kind === 'cell') {
        const chars = readWords(writeWords(line.chars));
        const gone = wordsOf(chars) !== wordsOf(line.chars);
        if (gone)
            line.chars = chars;
        return gone;
    }
    let raw = writeLine({...line, raw: null});
    if (line.kind === 'text') {
        raw = raw.replace(/^(\s*)\[\] /, '$1- [ ] ').replace(/^(\s*)• /, '$1- ')
            .replace(/^(\s*)([☐☑]) /u, (_all, space, box) => `${space}- [${box === '☑' ? 'x' : ' '}] `)
            .replace(/^▎ ?/, '> ');
    }
    if (line.kind === 'text' && /^ {0,3}>$/.test(raw))
        return false; // The space comes next.
    if (line.kind === 'item')
        raw = raw.replace(/^(\s*[-*+] )\[\] /, '$1[ ] ');
    const now = readLine(raw);
    if (now.kind !== line.kind || wordsOf(now.chars) !== wordsOf(line.chars)) {
        now.raw = null;
        lines[index] = now;
        return true;
    }
    return false;
}

// Puts `words` in place of what is between the two positions. `style` is {s, w} for them; without
// it they look like the letter before. The answer has `plain` when signs turned into a style: what
// is typed next does not have it.
export function replaced(lines, start, end, words, style = null) {
    const [from, to] = sorted(start, end);
    const first = placeOf(lines, from);
    const last = placeOf(lines, to);
    const line = lines[first.index];
    // Deleting only what stands before the words takes the line out of its list.
    if (words === '' && from < to && first.index === last.index && last.column <= 0) {
        lines[first.index] = {...plainLine(line.chars), kind: ['code', 'cell'].includes(line.kind) ? line.kind : 'text'};
        const at = positionOf(lines, first.index, 0);
        return {start: at, end: at};
    }
    const look = style ?? styleAt(line, Math.max(0, first.column));
    const tail = lines[last.index].chars.slice(Math.max(0, last.column));
    const parts = words.split('\n').map(part => [...part].map(c => ({c, ...look})));
    const head = line.chars.slice(0, Math.max(0, first.column));
    const made = parts.map((part, index) => index === 0
        ? {...line, chars: [...head, ...part], raw: null}
        : {...plainLine(part), kind: ['code', 'cell'].includes(line.kind) ? line.kind : 'text'});
    made.at(-1).chars.push(...tail);
    lines.splice(first.index, last.index - first.index + 1, ...made);
    const index = first.index + made.length - 1;
    let plain = false;
    for (let i = first.index; i <= index && words !== ''; i++)
        plain = settle(lines, i) || plain;
    const at = positionOf(lines, index, Math.max(0, lines[index].chars.length - tail.length));
    return {start: at, end: at, plain};
}

const isNumber = line => line?.kind === 'number';

// Counts the numbered lines on from the first one of each list.
function renumber(lines) {
    const last = new Map(); // The number before, for each depth.
    for (const line of lines) {
        const depth = depthOf(line);
        for (const other of [...last.keys()]) {
            if (other > depth || (other === depth && !isNumber(line)))
                last.delete(other);
        }
        if (!isNumber(line))
            continue;
        const number = last.has(depth) ? last.get(depth) + 1 : line.number;
        if (number !== line.number)
            Object.assign(line, {number, raw: null});
        last.set(depth, number);
    }
}

// Enter: the next item of a list or quote, its end when the item is empty, or a new line.
export function entered(lines, start, end) {
    const [from, to] = sorted(start, end);
    if (from < to)
        replaced(lines, from, to, '');
    const place = placeOf(lines, besideWords(lines, from));
    const line = lines[place.index];
    const goesOn = ['item', 'task', 'number', 'quote', 'code'].includes(line.kind);
    let index = place.index + 1;
    if (goesOn && line.kind !== 'code' && line.chars.length === 0) {
        index = place.index;
        if (line.indent)
            lines[index] = {...line, indent: lessIndent(line.indent), raw: null};
        else
            lines[index] = plainLine();
    } else {
        const tail = line.chars.slice(place.column);
        // At the start of a heading the new line comes above it.
        const above = line.kind === 'heading' && place.column === 0 && tail.length > 0;
        if (above) {
            lines.splice(place.index, 0, plainLine());
        } else {
            if (tail.length > 0)
                Object.assign(line, {chars: line.chars.slice(0, place.column), raw: null});
            lines.splice(index, 0, goesOn
                ? {...line, chars: tail, done: false, callout: '', number: line.number && line.number + 1, raw: null}
                : plainLine(tail));
        }
    }
    renumber(lines);
    const at = positionOf(lines, index, 0);
    return {start: at, end: at};
}

// Backspace at the first letter of a list item, quote or heading makes it an ordinary line. Null
// when it deletes as anywhere else.
export function unmade(lines, position) {
    const {index, column} = placeOf(lines, position);
    const line = lines[index];
    if (column !== 0 || ['text', 'code', 'cell'].includes(line.kind))
        return null;
    lines[index] = plainLine(line.chars);
    renumber(lines);
    const at = positionOf(lines, index, 0);
    return {start: at, end: at};
}

// The letters between two positions.
function lettersIn(lines, start, end) {
    const [from, to] = sorted(start, end).map(position => placeOf(lines, position));
    return lines.slice(from.index, to.index + 1).flatMap((line, i, all) => {
        const first = i === 0 ? Math.max(0, from.column) : 0;
        const last = i === all.length - 1 ? Math.max(0, to.column) : line.chars.length;
        return line.chars.slice(first, last).map((char, at) => ({line, char, at: first + at}));
    });
}

// Whether all of the selection has a style.
export const hasStyle = (lines, start, end, name) => {
    const letters = lettersIn(lines, start, end);
    return letters.length > 0 && letters.every(({char}) => char.s & STYLE[name]);
};

// Puts a style on the selection, or takes it away when all of it has the style.
export function styled(lines, start, end, name) {
    const on = !hasStyle(lines, start, end, name);
    for (const {line, at} of lettersIn(lines, start, end)) {
        if (line.kind === 'code')
            continue;
        const {s, ...rest} = line.chars[at];
        line.chars[at] = {...rest, s: on ? s | STYLE[name] : s & ~STYLE[name]};
        line.raw = null;
        // Markdown has no italic part of a word.
        const word = char => char && /[\p{L}\p{N}_]/u.test(char.c);
        if (name !== 'italic')
            continue;
        for (const step of [-1, 1]) {
            for (let i = at; word(line.chars[i]) && word(line.chars[i + step]); i += step) {
                const next = line.chars[i + step];
                line.chars[i + step] = {...next, s: on ? next.s | STYLE.italic : next.s & ~STYLE.italic};
            }
        }
    }
    return {start, end};
}

// What can be written in a Markdown link.
export const isAddress = words => /^(?:https?:\/\/|mailto:)[^\s<>]+$/.test(words);

// The selected words as a link to `address`, or no link any more without one.
export function linked(lines, start, end, address) {
    const wrap = address ? {target: address, open: '[', close: `](<${address}>)`} : null;
    for (const {line, at} of lettersIn(lines, start, end)) {
        line.chars[at] = {...line.chars[at], w: wrap};
        line.raw = null;
    }
    return {start, end};
}

// The whole link at a position, as {start, end, wrap}, or null.
export function linkAt(lines, position) {
    const {index, column} = placeOf(lines, position);
    const {chars} = lines[index];
    const wrap = (chars[column] ?? chars[column - 1])?.w ?? chars[column - 1]?.w;
    if (!wrap || column < 0)
        return null;
    const first = chars.findIndex(({w}) => w === wrap);
    const last = chars.findLastIndex(({w}) => w === wrap);
    return {start: positionOf(lines, index, first), end: positionOf(lines, index, last + 1), wrap};
}

// Changes every line that the selection touches, and keeps the same letters selected.
function withLines(lines, start, end, change) {
    const places = [start, end].map(position => placeOf(lines, position));
    const [from, to] = sorted(places[0].index, places[1].index);
    const touched = lines.slice(from, to + 1);
    change(touched, from, to);
    renumber(lines);
    const [first, last] = places.map(({index, column}) => positionOf(lines, index, Math.max(0, column)));
    return {start: first, end: last};
}

// Makes the lines 'item', 'task', 'number', 'quote', 'text' or 'heading1' to 'heading3', or plain
// again when they are all that.
export function shaped(lines, start, end, what) {
    const level = parseInt(what.at(-1)) || 0;
    const kind = level ? 'heading' : what;
    return withLines(lines, start, end, touched => {
        const already = touched.every(line => line.kind === kind && line.level === level);
        for (const line of touched) {
            const {chars, indent} = line;
            const listed = ['item', 'task', 'number'].includes(kind);
            Object.assign(line, plainLine(chars), already ? {} : {
                kind, level, indent: listed ? indent : '', number: kind === 'number' ? 1 : 0,
            });
        }
    });
}

const lessIndent = indent => indent.replace(/^(?:\t| {1,4})/, '');

// Moves list items in or out.
export function indented(lines, start, end, more) {
    return withLines(lines, start, end, touched => {
        for (const line of touched) {
            if (['item', 'task', 'number'].includes(line.kind)) {
                line.indent = more ? INDENT + line.indent : lessIndent(line.indent);
                line.raw = null;
            }
        }
    });
}

// Ticks the tasks, or takes the ticks away when all have one. Other lines become tasks.
export function checked(lines, start, end) {
    const [from, to] = sorted(placeOf(lines, start).index, placeOf(lines, end).index);
    const tasks = lines.slice(from, to + 1).filter(line => line.kind === 'task');
    if (tasks.length === 0)
        return shaped(lines, start, end, 'task');
    const done = !tasks.every(line => line.done);
    for (const line of tasks)
        Object.assign(line, {done, raw: null});
    return {start, end};
}

// Moves the lines one up (-1) or down (1), if there is room.
export function moved(lines, start, end, step) {
    const places = [start, end].map(position => placeOf(lines, position));
    const [from, to] = sorted(places[0].index, places[1].index);
    if (from + step < 0 || to + step >= lines.length)
        return {start, end};
    const [other] = lines.splice(step < 0 ? from - 1 : to + 1, 1);
    lines.splice(step < 0 ? to : from, 0, other);
    renumber(lines);
    const [first, last] = places.map(({index, column}) =>
        positionOf(lines, index + step, Math.max(0, column)));
    return {start: first, end: last};
}

// The lines once more below themselves; the copy is selected as they were.
export function doubled(lines, start, end) {
    const places = [start, end].map(position => placeOf(lines, position));
    const [from, to] = sorted(places[0].index, places[1].index);
    const copies = lines.slice(from, to + 1).map(line => ({...line, chars: [...line.chars]}));
    lines.splice(to + 1, 0, ...copies);
    renumber(lines);
    const [first, last] = places.map(({index, column}) =>
        positionOf(lines, index + copies.length, Math.max(0, column)));
    return {start: first, end: last};
}

// Tables.

// A row below `row`, or a column after `column`. `gone` takes them away; the last one stays.
export function changedTable(table, {row = -1, column = -1, gone = false}) {
    if (row >= 0) {
        if (!gone)
            table.rows.splice(row + 1, 0, {raw: null, cells: table.rows[0].cells.map(() => [cellOf()])});
        else if (table.rows.length > 1)
            table.rows.splice(row, 1);
    }
    if (column >= 0 && (!gone || table.rows[0].cells.length > 1)) {
        const signs = table.head.trim().replace(/^\||\|$/g, '').split('|').map(sign => sign.trim());
        for (const one of table.rows) {
            one.raw = null;
            one.cells.splice(...gone ? [column, 1] : [column + 1, 0, [cellOf()]]);
        }
        signs.splice(...gone ? [column, 1] : [column + 1, 0, '---']);
        table.head = `| ${table.rows[0].cells.map((_cell, i) => signs[i] || '---').join(' | ')} |`;
    }
}

export const newTable = () => readNote('|  |  |\n| --- | --- |\n|  |  |')[0];
export const newCode = () => readNote('```\n\n```')[0];
export const newText = () => ({type: 'text', lines: [plainLine()]});

// Looks.

const FAINT = '#6b675d';
const LOOKS = {
    bold: ['weight bold'], italic: ['style italic'], strike: ['strikethrough true'],
    underline: ['underline single'], mark: ['background #ffd54a'],
    code: ['family Monospace', 'background #000000', 'background-alpha 4500'],
};
const bytes = text => new TextEncoder().encode(text).length;

// How much larger a heading is than the text.
export const headingScale = level => [1.5, 1.3, 1.15][level - 1] ?? 1.05;

// How lines look, for Pango.AttrList.from_string(). Positions there count bytes. `words` leaves out
// what the editor puts before the words.
export function attributes(lines, {words = false} = {}) {
    const parts = [];
    const add = (from, to, what) => to > from && parts.push(`${from} ${to} ${what}`);
    let at = 0;
    for (const line of lines) {
        const before = words ? 0 : bytes(prefixOf(line));
        const end = at + before + bytes(wordsOf(line.chars));
        if (line.kind === 'heading') {
            add(at, end, 'weight bold');
            add(at, end, `scale ${headingScale(line.level)}`);
        } else if (line.kind === 'code') {
            add(at, end, 'family Monospace');
        } else if (line.kind === 'quote') {
            add(at, at + before, `foreground ${FAINT}`);
        } else if (line.kind === 'task' && line.done) {
            add(at + before, end, 'strikethrough true');
            add(at + before, end, `foreground ${FAINT}`);
        }
        let from = at + before;
        for (const [, part] of runs(line.chars, ({s, w}) => `${s} ${w ? 1 : 0}`)) {
            const to = from + bytes(wordsOf(part));
            for (const name of ORDER) {
                if (part[0].s & STYLE[name])
                    LOOKS[name].forEach(look => add(from, to, look));
            }
            if (part[0].w) {
                add(from, to, 'foreground #1a5fb4');
                add(from, to, 'underline single');
            }
            from = to;
        }
        at = end + 1;
    }
    return parts.join('\n');
}

// What changed between two texts, as {start, end, words}: what was there, and what came instead.
// `selected` is what was selected before, which tells equal letters apart.
export function difference(before, after, selected = null) {
    const [old, now] = [[...before], [...after]];
    if (selected) {
        const [start, end] = sorted(selected.start, selected.end);
        const rest = old.length - end;
        const fits = now.length >= start + rest && old.slice(0, start).join('') === now.slice(0, start).join('') &&
            old.slice(end).join('') === now.slice(now.length - rest).join('');
        if (fits)
            return {start, end, words: now.slice(start, now.length - rest).join('')};
    }
    let start = 0;
    while (start < old.length && start < now.length && old[start] === now[start])
        start++;
    let rest = 0;
    while (rest < old.length - start && rest < now.length - start && old.at(-1 - rest) === now.at(-1 - rest))
        rest++;
    return {start, end: old.length - rest, words: now.slice(start, now.length - rest).join('')};
}
