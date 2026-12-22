// SPDX-License-Identifier: GPL-3.0-or-later
// Run with: node --test tests/companion/*.test.js
import assert from "node:assert/strict";
import { test } from "node:test";
import {
    AT_SIDE,
    HALVES,
    QUARTERS,
    around,
    bottomIsFree,
    cardGrid,
    choosePlace,
    cornerIsFree,
    cornerRadius,
    cutSide,
    inside,
    keepsStrip,
    movedEntry,
    placeBeside,
    sideNear,
    stripRect,
    zoneRect,
} from "../../extensions/gnome-shell/companion@daylayer.io/geometry.js";

const screen = { x: 0, y: 0, width: 1000, height: 800 };
const area = { x: 0, y: 30, width: 1000, height: 770 };
const places = zones => zones.map(zone => zoneRect(zone, area, 0, false));

test("a zone gets half a gap on each inner side", () => {
    const [a, b] = HALVES.map(zone => zoneRect(zone, area, 10, true));
    assert.deepEqual(a, { x: 10, y: 40, width: 485, height: 750 });
    assert.equal(b.x - (a.x + a.width), 10);
    assert.equal(zoneRect([0, 0, 1, 1], area, 10, false).width, 1000);
});

test("zones that are joined give the one around them", () => {
    assert.deepEqual(around([QUARTERS[0], QUARTERS[2]]), [0, 0, 0.5, 1]);
});

test("each side offers only places that touch it", () => {
    const touches = {
        left: zone => zone[0] === 0,
        right: zone => zone[0] + zone[2] > 0.999,
        bottom: zone => zone[1] + zone[3] > 0.999,
    };
    for (const [side, options] of Object.entries(AT_SIDE)) {
        for (const { zones, offers } of options)
            assert.ok(offers.length > 0 && offers.every(at => touches[side](zones[at])), side);
    }
});

test("the side the pointer is near", () => {
    assert.equal(sideNear(screen, area, 5, 400, 50), "left");
    assert.equal(sideNear(screen, area, 990, 400, 50), "right");
    assert.equal(sideNear(screen, area, 500, 10, 50), "top"); // On the top bar.
    assert.equal(sideNear(screen, area, 500, 790, 50), "bottom");
    assert.equal(sideNear(screen, area, 500, 400, 50), "");
    assert.equal(sideNear(screen, area, 1500, 400, 50), "");
    assert.equal(sideNear(screen, area, 20, 35, 50), "top"); // The nearer one.
});

test("a strip stays on the screen and holds the pointer", () => {
    for (const side of ["left", "right", "top", "bottom"]) {
        const strip = stripRect(side, area, 500, 100, 3, 35);
        assert.ok(strip.x >= area.x && strip.y >= area.y, side);
        assert.ok(strip.x + strip.width <= 1000 && strip.y + strip.height <= 800, side);
    }
    const left = stripRect("left", area, 500, 100, 5, 400);
    assert.deepEqual(left, { x: 0, y: 150, width: 100, height: 500 });
    assert.ok(keepsStrip("left", left, screen, 0, 400, 20));
    assert.ok(keepsStrip("left", left, screen, 110, 400, 20));
    assert.ok(!keepsStrip("left", left, screen, 130, 400, 20));
    const top = stripRect("top", area, 500, 100, 0, 0);
    assert.ok(keepsStrip("top", top, screen, 500, 2, 20)); // Between it and the edge.
    // Longer than the screen: as long as there is room.
    assert.equal(stripRect("top", area, 5000, 100, 0, 0).width, 1000);
});

test("the place a window should have", () => {
    const [topLeft, , , bottomRight] = places(QUARTERS);
    assert.equal(choosePlace("best", places(QUARTERS), [topLeft]), 1);
    assert.equal(choosePlace("best", places([[0, 0, 0.3, 1], [0.3, 0, 0.7, 1]]), []), 1);
    // Nothing is free: the one with the least in it.
    const small = { ...bottomRight, width: 100 };
    assert.equal(choosePlace("best", places(HALVES), [topLeft, small]), 1);
    assert.equal(choosePlace("left", places(QUARTERS), []), 0);
    assert.equal(choosePlace("right", places(QUARTERS), []), 1);
    assert.equal(choosePlace("best", [], []), -1);
    assert.equal(choosePlace("nothing", places(HALVES), []), -1);
});

test("the place beside", () => {
    const all = places([[0, 0, 0.5, 1], [0.5, 0, 0.5, 0.5], [0.5, 0.5, 0.5, 0.5]]);
    assert.equal(placeBeside(all, all[0], "right"), 1);
    assert.equal(placeBeside(all, all[1], "down"), 2);
    assert.equal(placeBeside(all, all[2], "left"), 0);
    assert.equal(placeBeside(all, all[0], "left"), -1);
    assert.equal(placeBeside(all, all[0], "up"), -1);
});

test("cards fill the width, one in a narrow place", () => {
    assert.deepEqual(cardGrid(6, 600), { inRow: 3, card: 192 });
    assert.deepEqual(cardGrid(1, 600), { inRow: 1, card: 320 });
    assert.deepEqual(cardGrid(6, 100), { inRow: 1, card: 100 });
});

test("a window without a shadow has square corners", () => {
    const frame = { width: 500, height: 400 };
    assert.equal(cornerRadius(-1, frame, frame), 0);
    assert.equal(cornerRadius(-1, frame, { width: 550, height: 450 }), 15);
    assert.equal(cornerRadius(8, frame, frame), 8);
});

test("cutting a side off a box", () => {
    const box = { x1: 0, y1: 0, x2: 100, y2: 80 };
    assert.deepEqual(cutSide("left", box, 20, 5),
        { strip: { ...box, x2: 20 }, rest: { ...box, x1: 25 } });
    assert.deepEqual(cutSide("bottom", box, 20, 5),
        { strip: { ...box, y1: 60 }, rest: { ...box, y2: 55 } });
});

test("a desktop's name moves with it", () => {
    assert.deepEqual(movedEntry(["a", "b", "c"], 0, 2), ["b", "c", "a"]);
    assert.deepEqual(movedEntry(["a"], 0, 2), ["", "", "a"]);
    assert.deepEqual(movedEntry([], 2, 0), []);
});

test("a corner beside another screen is not one", () => {
    const two = [screen, { x: 1000, y: 0, width: 800, height: 600 }];
    assert.ok(cornerIsFree(two, 0, "top-left"));
    assert.ok(!cornerIsFree(two, 0, "top-right"));
    assert.ok(cornerIsFree(two, 0, "bottom-right"));
    assert.ok(!cornerIsFree(two, 1, "top-left"));
    assert.ok(bottomIsFree(two, 0));
    assert.ok(!bottomIsFree([screen, { ...screen, y: screen.height }], 0));
    assert.ok(inside(screen, 0, 0) && !inside(screen, 1000, 0));
});
