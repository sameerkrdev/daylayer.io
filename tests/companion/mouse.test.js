// SPDX-License-Identifier: GPL-3.0-or-later
import assert from 'node:assert/strict';
import {test} from 'node:test';

import {Shake} from '../../extensions/gnome-shell/companion@daylayer.io/mouselogic.js';

const feed = (shake, points) => points.some(([at, x, y]) => shake.add(at, x, y));

test('moving there and back quickly is a shake', () => {
    const points = Array.from({length: 40}, (_, i) =>
        [i * 12, 500 + 150 * Math.sin(i * 0.9), 400]);
    assert.ok(feed(new Shake(), points));
});

test('a long way across the screen is none', () => {
    assert.ok(!feed(new Shake(), Array.from({length: 40}, (_, i) => [i * 12, i * 48, i * 20])));
});

test('slow or small movements are none', () => {
    const wave = (ms, size) => Array.from({length: 60}, (_, i) =>
        [i * ms, 500 + size * Math.sin(i * 0.9), 400]);
    assert.ok(!feed(new Shake(), wave(100, 150)));
    assert.ok(!feed(new Shake(), wave(12, 10)));
});

test('the effort says how hard to shake', () => {
    const points = Array.from({length: 40}, (_, i) => [i * 12, 500 + 30 * Math.sin(i * 0.9), 400]);
    const shaken = effort => {
        const shake = new Shake();
        return points.some(([at, x, y]) => shake.add(at, x, y, effort));
    };
    assert.ok(shaken(0.6));
    assert.ok(!shaken(1.8));
});
