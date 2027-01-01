// SPDX-License-Identifier: GPL-3.0-or-later
// Run with: node --test tests/companion/*.test.js
import assert from "node:assert/strict";
import { test } from "node:test";
import {
    arranged,
    cleanOrder,
    numbered,
} from "../../extensions/gnome-shell/companion@daylayer.io/barlogic.js";
import { partsOf } from "../../extensions/gnome-shell/companion@daylayer.io/lookMath.js";

const now = { left: ["activities"], center: ["clock"], right: ["a", "b", "c", "system"] };

test("puts items into the wanted order and box", () => {
    assert.deepEqual(arranged(now, { left: ["clock"], center: [], right: ["c", "a", "b", "system", "activities"] }), {
        left: ["clock"],
        center: [],
        right: ["c", "a", "b", "system", "activities"],
    });
});

test("leaves new items where they came, after the same neighbour", () => {
    const order = { left: ["activities"], center: ["clock"], right: ["system", "a", "gone"] };
    assert.deepEqual(arranged(now, order).right, ["system", "a", "b", "c"]);
    assert.deepEqual(arranged({ left: [], center: [], right: ["new", "a"] }, order).right, ["new", "a"]);
});

test("loses and doubles nothing", () => {
    const order = { left: ["system", "b"], center: ["x"], right: ["activities"] };
    const all = (boxes) => Object.values(boxes).flat().sort();
    assert.deepEqual(all(arranged(now, order)), all(now));
});

test("takes only an order that makes sense", () => {
    assert.equal(cleanOrder(""), null);
    assert.equal(cleanOrder("{"), null);
    assert.equal(cleanOrder('{"left":[]}'), null);
    assert.deepEqual(cleanOrder('{"left":["a",1,"a",""],"right":["a","b"],"other":["c"]}'), {
        left: ["a"],
        center: [],
        right: ["b"],
    });
    assert.deepEqual(numbered(["a", "b", "a"]), ["a", "b", "a#2"]);
});

test("the order has the clock's place too", () => {
    const parts = partsOf({ bar: { clock: "right", hideActivities: true, order: '{"left":["dateMenu"]}' } });
    assert.deepEqual(parts.items, { clock: "center", hideActivities: true });
    assert.deepEqual(parts.order.order.left, ["dateMenu"]);
    assert.equal(partsOf({ bar: { order: "" } }).order, undefined);
});
