// SPDX-License-Identifier: GPL-3.0-or-later
// The text of sticky notes: what the widget shows of Markdown, and what it writes again.
import assert from 'node:assert/strict';
import {test} from 'node:test';

import {
    attributes, besideWords, changedTable, checked, difference, doubled, entered, hasStyle, indented,
    linkAt, linked, moved, placeOf, prefixOf, readNote, replaced, shaped, shownText, styled, unmade,
    writeNote, wordsOf,
} from '../../extensions/gnome-shell/companion@daylayer.io/richText.js';

// A note whose first block is being written. "|" in the shown text is the cursor or the two ends
// of the selection.
function at(source, shown) {
    const blocks = readNote(source);
    const {lines} = blocks[0];
    const parts = shown.split('|');
    assert.equal(parts.join(''), shownText(lines));
    const start = [...parts[0]].length;
    const end = parts.length > 2 ? start + [...parts[1]].length : start;
    return {blocks, lines, start, end};
}
function shownAt(lines, {start, end}) {
    const all = [...shownText(lines)];
    all.splice(Math.max(start, end), 0, ...start === end ? [] : ['|']);
    all.splice(Math.min(start, end), 0, '|');
    return all.join('');
}
function changes(source, shown, how, wanted, shownThen) {
    const {blocks, lines, start, end} = at(source, shown);
    const then = how(lines, start, end);
    assert.equal(writeNote(blocks), wanted);
    if (shownThen !== undefined)
        assert.equal(shownAt(lines, then), shownThen);
}
const type = words => (lines, start, end) => {
    let then = {start, end};
    for (const letter of words)
        then = replaced(lines, then.start, then.end, letter, then.plain ? {s: 0, w: null} : null);
    return then;
};

test('a note that nobody changes stays as it is, sign for sign', () => {
    for (const note of [
        '', '\n', 'one\n\n two', '# A\n* x\n + y\n1) z\n- [X] d\n> q\n>> r',
        '**a** __b__ *c* _d_ ~~e~~ `f` <u>g</u> ==h==', '```js\n**a**\n```\n', '```\nopen',
        '| a | b |\n|:--|--:|\n| 1 | \\| |\nafter', '---\n![x](p.png)\n***', '|no table|', '\tx\r',
        '[a](<b c>) [[Page#x|name]] https://a.b/c_d_e',
    ])
        assert.equal(writeNote(readNote(note)), note);
});

test('no sign shows, while it is read and while it is written', () => {
    const shown = source => shownText(readNote(source)[0].lines);
    assert.equal(shown('**Milk** and *bread*, ~~eggs~~ `x*y*` <u>u</u> ==h=='),
        'Milk and bread, eggs x*y* u h');
    assert.equal(shown('***both*** **a _b_** __c__ _d_'), 'both a b c d');
    assert.equal(shown('# Title\n- a\n    - [x] b\n3. c\n> d\n> [!tip] e'),
        'Title\n• a\n      ☑ b\n3. c\n▎ d\n▎✓ e');
    assert.equal(shown('[site](https://a.b) [[Page|name]] ![pic](p.png)'), 'site name pic');
    // What is no mark stays.
    assert.equal(shown('2 * 3 * 4, a*b*c, snake_case_name, a == b, **'),
        '2 * 3 * 4, a*b*c, snake_case_name, a == b, **');
});

test('styles are put on and taken away', () => {
    const style = name => (lines, start, end) => styled(lines, start, end, name);
    changes('buy milk', 'buy |milk|', style('bold'), 'buy **milk**', 'buy |milk|');
    changes('buy **milk**', 'buy |milk|', style('bold'), 'buy milk');
    changes('buy **milk**', 'buy m|il|k', style('bold'), 'buy **m**il**k**');
    changes('buy **milk** now', '|buy milk| now', style('italic'), '_buy_ **_milk_** now');
    changes('a b', '|a |b', style('bold'), '**a** b');
    // An italic part of a word cannot be written in Markdown.
    changes('bread', 'b|re|ad', style('italic'), '*bread*');
    changes('- one\n- two', '• o|ne\n• tw|o', style('strike'), '- o~~ne~~\n- ~~tw~~o');
    for (const [name, wanted] of [
        ['underline', '<u>x</u>'], ['mark', '==x=='], ['code', '`x`'], ['strike', '~~x~~'],
    ])
        changes('x', '|x|', style(name), wanted);
    const {lines} = at('**a** b', 'a b|');
    assert.equal(hasStyle(lines, 0, 1, 'bold'), true);
    assert.equal(hasStyle(lines, 0, 2, 'bold'), false);
});

test('all styles together are read as they were written', () => {
    const names = ['strike', 'underline', 'mark', 'bold', 'italic', 'code'];
    for (let bits = 0; bits < 64; bits++) {
        const blocks = readNote('one two three');
        for (const [index, name] of names.entries()) {
            if (bits & (1 << index))
                styled(blocks[0].lines, 4, index % 2 ? 13 : 7, name);
        }
        const again = readNote(writeNote(blocks))[0].lines[0];
        assert.equal(wordsOf(again.chars), 'one two three', writeNote(blocks));
        const looks = ({chars}) => chars.map(({c, s}) => c === ' ' ? 0 : s);
        assert.deepEqual(looks(again), looks(blocks[0].lines[0]), writeNote(blocks));
    }
});

test('what is typed keeps the style before it, and signs turn into one', () => {
    changes('**a** b', 'a| b', type('bc'), '**abc** b', 'abc| b');
    changes('`a` b', 'a| b', type('c'), '`a`c b');
    changes('**a**', 'a|', type(' b'), '**a b**');
    changes('x', 'x|', type(' **bold** y'), 'x **bold** y', 'x bold y|');
    changes('', '|', type('# Title'), '# Title', 'Title|');
    changes('', '|', type('- a'), '- a', '• a|');
    changes('', '|', type('[] a'), '- [ ] a', '☐ a|');
    changes('- b', '• |b', type('[] '), '- [ ] b', '☐ |b');
    changes('', '|', type('1. a'), '1. a');
    changes('', '|', type('> a'), '> a', '▎ a|');
    changes('words', '|words', type('## '), '## words', '|words');
    changes('a 😀 b', 'a 😀| b', type('!'), 'a 😀! b', 'a 😀!| b');
});

test('what is pasted is read as Markdown', () => {
    const paste = words => (lines, start, end) => replaced(lines, start, end, words);
    changes('a z', 'a| z', paste('b\n- **c**\n☑ d'), 'ab\n- **c**\n- [x] d z', 'ab\n• c\n☑ d| z');
    changes('- one\n- two\n- three', '• o|ne\n• two\n• th|ree', paste('X'), '- oXree', '• oX|ree');
});

test('Enter goes on with a list, and ends it', () => {
    changes('- one', '• one|', entered, '- one\n- ', '• one\n• |');
    changes('- one\n- ', '• one\n• |', entered, '- one\n', '• one\n|');
    changes('- one\n    - ', '• one\n      • |', entered, '- one\n- ');
    changes('- [x] one', '☑ o|ne', entered, '- [x] o\n- [ ] ne', '☑ o\n☐ |ne');
    changes('1. a\n2. b', '1. a|\n2. b', entered, '1. a\n2. \n3. b', '1. a\n2. |\n3. b');
    changes('# Title', 'Title|', entered, '# Title\n', 'Title\n|');
    changes('# Title', '|Title', entered, '\n# Title', '\n|Title');
    changes('a**bc**', 'ab|c', entered, 'a**b**\n**c**', 'ab\n|c');
});

test('the cursor is never before the words, and Backspace there ends the list', () => {
    const {lines} = at('- one\n- two', '• one\n• |two');
    assert.equal(besideWords(lines, 6), 8);
    assert.equal(besideWords(lines, 7, 8), 5); // Left from the first letter.
    assert.equal(besideWords(lines, 0), 2);
    assert.deepEqual(placeOf(lines, 9), {index: 1, column: 1});
    changes('- one\n- two', '• one\n• |two', (all, start) => unmade(all, start), '- one\ntwo', '• one\n|two');
    assert.equal(unmade(readNote('plain')[0].lines, 0), null);
    // The sign alone, as Ctrl+Backspace deletes it.
    changes('- one', '|• |one', (all, start, end) => replaced(all, start, end, ''), 'one', '|one');
});

test('lines change their kind, move and double', () => {
    const shape = what => (lines, start, end) => shaped(lines, start, end, what);
    changes('a\nb', 'a|\nb|', shape('task'), '- [ ] a\n- [ ] b', '☐ a|\n☐ b|');
    changes('- [ ] a', '☐ a|', shape('task'), 'a');
    changes('- a\n- b', '|• a\n• b|', shape('number'), '1. a\n2. b');
    changes('## a', 'a|', shape('heading1'), '# a');
    changes('- a\n- b', '• a\n• b|', (...all) => indented(...all, true), '- a\n    - b');
    changes('- a\n    - b', '• a\n      • b|', (...all) => indented(...all, false), '- a\n- b');
    changes('* [ ] a', '☐ a|', checked, '* [x] a');
    changes('a\nb\nc', 'a\nb|\nc', (...all) => moved(...all, -1), 'b\na\nc', 'b|\na\nc');
    changes('a\nb', 'a|\nb', (...all) => moved(...all, -1), 'a\nb', 'a|\nb');
    changes('a\n**b**', 'a\nb|', doubled, 'a\n**b**\n**b**', 'a\nb\nb|');
});

test('words become a link', () => {
    changes('see here', 'see |here|', (...all) => linked(...all, 'https://a.b/c d'.replace(' ', '%20')),
        'see [here](<https://a.b/c%20d>)');
    const {lines} = at('see [here](https://a.b) now', 'see he|re now');
    assert.deepEqual([linkAt(lines, 6).start, linkAt(lines, 6).end], [4, 8]);
    assert.equal(linkAt(lines, 6).wrap.target, 'https://a.b');
    assert.equal(linkAt(lines, 1), null);
    assert.equal(linkAt(readNote('[[My page]]')[0].lines, 2).wrap.page, 'My page');
});

test('tables are cells', () => {
    const source = '| **a** | b |\n|---|:-:|\n| 1 |';
    const blocks = readNote(source);
    const [table] = blocks;
    assert.equal(table.type, 'table');
    assert.deepEqual(table.rows.map(({cells}) => cells.map(([line]) => wordsOf(line.chars))),
        [['a', 'b'], ['1', '']]);
    table.rows[1].raw = null;
    replaced(table.rows[1].cells[1], 0, 0, 'x|y');
    assert.equal(writeNote(blocks), '| **a** | b |\n|---|:-:|\n| 1 | x\\|y |');
    changedTable(table, {row: 1});
    changedTable(table, {column: 0});
    assert.equal(writeNote(blocks),
        '| **a** |  | b |\n| --- | --- | :-: |\n| 1 |  | x\\|y |\n|  |  |  |');
    changedTable(table, {row: 2, gone: true});
    changedTable(table, {column: 1, gone: true});
    assert.equal(writeNote(blocks), '| **a** | b |\n| --- | :-: |\n| 1 | x\\|y |');
    assert.deepEqual(readNote(writeNote(blocks))[0].rows[1].cells.length, 2);
});

test('what was typed is found in the new text', () => {
    assert.deepEqual(difference('aab', 'aaab', {start: 1, end: 1}), {start: 1, end: 1, words: 'a'});
    assert.deepEqual(difference('one two', 'one', {start: 7, end: 7}), {start: 3, end: 7, words: ''});
    assert.deepEqual(difference('😀b', '😀xb'), {start: 1, end: 1, words: 'x'});
    assert.deepEqual(difference('abcd', 'aXd', {start: 1, end: 3}), {start: 1, end: 3, words: 'X'});
});

test('the looks are for what is shown', () => {
    // "é" has two bytes, "• " four.
    assert.equal(attributes(readNote('é **b**\n- *c*')[0].lines), '3 4 weight bold\n9 10 style italic');
    assert.equal(attributes(readNote('# A')[0].lines), '0 1 weight bold\n0 1 scale 1.5');
    assert.equal(prefixOf(readNote('- [x] a')[0].lines[0]), '☑ ');
});
