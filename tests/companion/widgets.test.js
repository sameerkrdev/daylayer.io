// SPDX-License-Identifier: GPL-3.0-or-later
// Run with: node --test tests/companion/*.test.js
import assert from 'node:assert/strict';
import {test} from 'node:test';

import {
    SIZES, fitted, freePlace, placeFor, resized, seatAfter, setupKey, snapped,
} from '../../extensions/gnome-shell/companion@daylayer.io/places.js';
import {
    NoteSync, attributes, continued, linesOf, listed, marked, markup, ticked,
} from '../../extensions/gnome-shell/companion@daylayer.io/stickyText.js';
import {
    clockText, daysUntil, hands, monthDays, shownTime, untilNext,
} from '../../extensions/gnome-shell/companion@daylayer.io/times.js';

const LAPTOP = {key: 'laptop', width: 1920, height: 1168};
const DESK = {key: 'desk', width: 2560, height: 1408};

test('a set of monitors has one name in any order', () => {
    assert.equal(setupKey([LAPTOP, DESK]), setupKey([DESK, LAPTOP]));
    assert.notEqual(setupKey([LAPTOP]), setupKey([DESK]));
});

test('a widget stays on the screen when the monitors change', () => {
    const at = {screen: 'desk', x: 2200, y: 1200, width: 336, height: 160};
    const both = setupKey([DESK, LAPTOP]);
    const widget = {places: {[both]: at}, last: at};
    assert.deepEqual(placeFor(widget, [DESK, LAPTOP]), at);
    // Only the laptop is left.
    assert.deepEqual(placeFor(widget, [LAPTOP]),
        {screen: 'laptop', x: 1584, y: 1008, width: 336, height: 160});
    // Moved there, and the desk's monitor is back.
    const moved = {screen: 'laptop', x: 0, y: 0, width: 336, height: 160};
    widget.places[setupKey([LAPTOP])] = moved;
    widget.last = moved;
    assert.deepEqual(placeFor(widget, [LAPTOP]), moved);
    assert.deepEqual(placeFor(widget, [DESK, LAPTOP]), at);
    assert.equal(placeFor({places: {}}, [LAPTOP]), null);
    assert.equal(placeFor(widget, []), null);
});

test('places are on the grid and on the screen', () => {
    const place = snapped({x: 25, y: -40, width: 160, height: 160}, LAPTOP);
    assert.deepEqual(place, {screen: 'laptop', x: 32, y: 0, width: 160, height: 160});
    assert.deepEqual(fitted({x: 5, y: 5, width: 5000, height: 160}, LAPTOP),
        {screen: 'laptop', x: 0, y: 5, width: 1920, height: 160});
    const note = {screen: 'laptop', x: 0, y: 0, width: 240, height: 240};
    assert.equal(resized(note, -500, 20, LAPTOP).width, 128);
    assert.equal(resized(note, -500, 20, LAPTOP).height, 256);
    assert.equal(resized({...note, y: 1000}, 0, 900, LAPTOP).height, 168);
});

test('a note is resized by any edge, and the other one stays', () => {
    const note = {screen: 'laptop', x: 640, y: 320, width: 240, height: 240};
    assert.deepEqual(resized(note, -64, 32, LAPTOP, -1, 0), {...note, x: 576, width: 304});
    assert.deepEqual(resized(note, -64, 32, LAPTOP, 0, -1), {...note, y: 352, height: 208});
    assert.deepEqual(resized(note, 900, 900, LAPTOP, -1, -1),
        {...note, x: 752, y: 464, width: 128, height: 96});
    assert.deepEqual(resized(note, -900, 0, LAPTOP, -1, 0), {...note, x: 0, width: 880});
});

test('a new widget takes a free place', () => {
    const taken = [];
    for (let i = 0; i < 8; i++)
        taken.push(freePlace(SIZES.small, LAPTOP, taken));
    for (const [index, a] of taken.entries()) {
        assert.ok(a.x >= 0 && a.x + a.width <= LAPTOP.width);
        for (const b of taken.slice(index + 1)) {
            assert.ok(a.x >= b.x + b.width + 16 || b.x >= a.x + a.width + 16 ||
                a.y >= b.y + b.height + 16 || b.y >= a.y + a.height + 16);
        }
    }
    assert.deepEqual(freePlace([900, 900], {key: 's', width: 800, height: 600}, []),
        {screen: 's', x: 0, y: 0, width: 800, height: 600});
});

test('widgets are above the desktop icons and below windows', () => {
    assert.equal(seatAfter(['background', 'desktop', 'window', 'window']), 1);
    assert.equal(seatAfter(['background', 'window', 'desktop']), 0);
    assert.equal(seatAfter(['background', 'other', 'desktop', 'widgets']), 2);
    assert.equal(seatAfter([]), -1);
});

test('marks go on and off', () => {
    assert.deepEqual(marked('buy milk', 4, 8, 'bold'), {text: 'buy **milk**', start: 6, end: 10});
    assert.deepEqual(marked('buy **milk**', 6, 10, 'bold'), {text: 'buy milk', start: 4, end: 8});
    assert.deepEqual(marked('buy milk', 8, 4, 'underline'),
        {text: 'buy <u>milk</u>', start: 7, end: 11});
    // Italic in bold is three stars, and back.
    assert.equal(marked('**milk**', 2, 6, 'italic').text, '***milk***');
    assert.equal(marked('***milk***', 3, 7, 'italic').text, '**milk**');
    // Emoji are one character for Clutter.
    assert.deepEqual(marked('🥛 milk', 2, 6, 'strike'), {text: '🥛 ~~milk~~', start: 4, end: 8});
    assert.deepEqual(marked('', 0, 0, 'bold'), {text: '****', start: 2, end: 2});
});

test('lists and tasks', () => {
    assert.equal(listed('a\nb', 0, 3, 'task').text, '- [ ] a\n- [ ] b');
    assert.equal(listed('- [ ] a\n- [x] b', 0, 15, 'task').text, 'a\nb');
    assert.equal(listed('- [ ] a', 7, 7, 'list').text, '- a');
    assert.equal(listed('one\n  two', 6, 6, 'list').text, 'one\n  - two');
    assert.equal(listed('one', 0, 0, 'list').text, '- one');
    assert.equal(listed('\none', 0, 0, 'list').text, '- \none');
    assert.deepEqual(continued('- a', 3), {text: '- a\n- ', start: 6, end: 6});
    assert.deepEqual(continued('- [x] a', 7), {text: '- [x] a\n- [ ] ', start: 14, end: 14});
    assert.deepEqual(continued('- a\n- ', 6), {text: '- a\n', start: 4, end: 4});
    assert.equal(continued('plain', 5), null);
    assert.equal(ticked('x\n- [ ] a\n- [ ] b', 2), 'x\n- [ ] a\n- [x] b');
    assert.equal(ticked('- [x] a', 0), '- [ ] a');
    assert.equal(ticked('- [x] a', 9), '- [x] a');
});

test('markup shows the marks and nothing else', () => {
    assert.equal(markup('a **b** c'), 'a <b>b</b> c');
    assert.equal(markup('<b>x</b> & <u>y</u>'), '&lt;b&gt;x&lt;/b&gt; &amp; <u>y</u>');
    assert.equal(markup('**a *b* c**'), '<b>a </b><b><i>b</i></b><b> c</b>');
    assert.equal(markup('`**a**`'), '<tt>**a**</tt>');
    assert.equal(markup('2 * 3 * 4'), '2 * 3 * 4');
    assert.equal(markup('****'), '****');
    // Marks that cross each other still give tags that nest.
    assert.equal(markup('**a ~~b** c~~'), '<b>a </b><b><s>b</s></b><s> c</s>');
});

test('lines of a note', () => {
    const lines = linesOf('# Shop\n- [x] milk\n  - [ ] bread\n- eggs\nend');
    assert.deepEqual(lines.map(line => line.kind), ['heading', 'task', 'task', 'item', 'text']);
    assert.deepEqual(lines.map(line => line.done), [false, true, false, false, false]);
    assert.equal(lines[2].indent, 1);
    assert.equal(lines[1].markup, 'milk');
    assert.equal(lines[2].line, 2);
});

test('attributes count bytes', () => {
    assert.equal(attributes('é **b**'),
        '5 6 weight bold\n3 5 foreground-alpha 26000\n6 8 foreground-alpha 26000');
    assert.equal(attributes('plain'), '');
});

test('a note that changes on both sides keeps its base', () => {
    const sync = new NoteSync();
    assert.equal(sync.received('one'), true);
    sync.edit('one two');
    assert.deepEqual(sync.next(), {text: 'one two', base: 'one'});
    sync.edit('one two three');
    assert.equal(sync.next(), null); // One at a time.
    assert.equal(sync.received('one two'), false);
    assert.deepEqual(sync.next(), {text: 'one two three', base: 'one two'});
    sync.received('one two three');
    assert.equal(sync.dirty, false);
    // Someone else changes the file while this one types: theirs is not taken as the base.
    sync.edit('mine');
    assert.equal(sync.received('theirs'), false);
    assert.deepEqual(sync.next(), {text: 'mine', base: 'one two three'});
    // Daylayer went away before it answered.
    sync.again();
    assert.deepEqual(sync.next(), {text: 'mine', base: 'one two three'});
    sync.received('mine');
    assert.equal(sync.received('later, elsewhere'), true);
    assert.equal(sync.text, 'later, elsewhere');
});

test('undoing while a change is on its way sends the old text again', () => {
    const sync = new NoteSync();
    sync.received('a');
    sync.edit('ab');
    sync.next();
    sync.edit('a');
    assert.equal(sync.received('ab'), false);
    assert.deepEqual(sync.next(), {text: 'a', base: 'ab'});
});

test('times', () => {
    assert.deepEqual(hands(15, 30, 0), {hour: 105, minute: 180, second: 0});
    assert.equal(untilNext(60000 * 5 + 59000, false), 1005);
    assert.equal(untilNext(1500, true), 505);
    const days = monthDays(2026, 11, 1); // December 2026 starts on a Tuesday.
    assert.equal(days.length, 42);
    assert.deepEqual(days[0], {day: 30, month: 10, year: 2026, other: true});
    assert.deepEqual(days[1], {day: 1, month: 11, year: 2026, other: false});
    assert.equal(monthDays(2026, 12, 1)[4].year, 2027);
    assert.equal(monthDays(2026, 12, 1)[4].other, false);
    const now = new Date(2026, 11, 22, 23, 59);
    assert.equal(daysUntil('2026-12-25', now), 3);
    assert.equal(daysUntil('2026-12-22', now), 0);
    assert.equal(daysUntil('2026-02-30', now), null);
    assert.equal(daysUntil('soon', now), null);
    assert.equal(shownTime({mode: 'timer', length: 60000, started: 1000, passed: 0}, 11000), 50000);
    assert.equal(shownTime({mode: 'timer', length: 60000, started: 1000, passed: 0}, 99000), 0);
    assert.equal(shownTime({mode: 'stopwatch', passed: 5000, started: 0}, 99000), 5000);
    assert.equal(clockText(245000, false), '4:05');
    assert.equal(clockText(500, true), '0:01');
    assert.equal(clockText(3729000, false), '1:02:09');
});
