// SPDX-License-Identifier: GPL-3.0-or-later
// Run with: node --test tests/companion/*.test.js
import assert from "node:assert/strict";
import { test } from "node:test";
import {
    grown,
    inside,
    isThemeFile,
    partsOf,
    rgba,
    withStyle,
    withoutStyle,
} from "../../extensions/gnome-shell/companion@daylayer.io/lookMath.js";

test("does nothing without settings", () => {
    assert.deepEqual(partsOf({}, false), {});
    assert.deepEqual(partsOf(null, false), {});
    assert.deepEqual(
        partsOf({ bar: { opacity: 100, height: 0, clock: "center" }, dock: { radius: -1 }, windows: { speed: 100 } }),
        {},
    );
});

test("gives each part what it needs", () => {
    const parts = partsOf({
        bar: { opacity: 40, blur: true, autohide: true, clock: "right" },
        dock: { magnify: 50, blur: true },
        blur: { overview: true, strength: 60, tint: 20, batteryOff: false },
        windows: { speed: 50 },
        shell: { file: "/usr/share/themes/A/gnome-shell/gnome-shell.css" },
    }, true);
    assert.deepEqual(parts.bar, { alpha: 0.2, height: 0, floating: false });
    assert.deepEqual(parts.barBlur, { strength: 60, windows: true });
    assert.deepEqual(parts.items, { clock: "right", hideActivities: false });
    assert.deepEqual(parts.dock, { radius: -1, margin: 0, magnify: 0.5, blur: { strength: 60, tint: 0.2 } });
    assert.deepEqual(parts.overview, { strength: 60, tint: 0.2 });
    assert.deepEqual(parts.speed, { factor: 0.5 });
    assert.ok(parts.autohide && parts.theme);
});

test("rests the blur on battery", () => {
    const parts = partsOf({ bar: { blur: true, opacity: 40 }, blur: { menus: true } }, true);
    assert.deepEqual(Object.keys(parts), ["bar"]);
    assert.equal(parts.bar.alpha, 0.4);
});

test("keeps numbers in range and other things out", () => {
    const parts = partsOf({
        bar: { opacity: -5, height: 900, clock: "x" },
        dock: { radius: "12", margin: NaN, magnify: 900 },
        windows: { speed: 1 },
    });
    assert.deepEqual(parts.bar, { alpha: 0, height: 64, floating: false });
    assert.equal(parts.dock.radius, -1);
    assert.equal(parts.dock.margin, 0);
    assert.equal(parts.dock.magnify, 1);
    assert.equal(parts.speed.factor, 0.25);
    assert.equal(parts.items, undefined);
});

test("icons grow under the pointer, which stays on its icon", () => {
    const icons = [0, 1, 2, 3, 4, 5, 6].map((i) => ({ start: i * 60, size: 50 }));
    const middle = icons[3].start + 25;
    const { icons: result, before, after } = grown(icons, middle, 0.5);
    assert.equal(result[3].scale, 1.5);
    assert.ok(Math.abs(result[3].shift) < 1e-9);
    assert.equal(result[0].scale, 1);
    assert.ok(Math.abs(before - after) < 1e-9);
    assert.ok(result[2].scale > result[1].scale && result[2].shift < 0 && result[4].shift > 0);
    // No icon covers the next one.
    for (let i = 1; i < icons.length; i++) {
        const edge = (n, side) => icons[n].start + 25 + result[n].shift + side * 25 * result[n].scale;
        assert.ok(edge(i, -1) - edge(i - 1, 1) > 9.99);
    }
    assert.deepEqual(grown([], 5, 1), { icons: [], before: 0, after: 0 });
});

test("cuts at the edge of the screen", () => {
    const screen = { x: 0, y: 0, width: 100, height: 100 };
    assert.deepEqual(inside({ x: 10, y: 90, width: 20, height: 30 }, screen), { x: 10, y: 90, width: 20, height: 10 });
    assert.equal(inside({ x: 10, y: 100, width: 20, height: 30 }, screen), null);
});

test("takes only style sheets of installed themes", () => {
    const folders = ["/usr/share/themes", "/home/a/.themes"];
    assert.ok(isThemeFile("/home/a/.themes/My Theme/gnome-shell/gnome-shell.css", folders));
    assert.ok(!isThemeFile("/home/a/.themes/../x/gnome-shell/gnome-shell.css", folders));
    assert.ok(!isThemeFile("/home/a/.themes/x/y/gnome-shell/gnome-shell.css", folders));
    assert.ok(!isThemeFile("/tmp/gnome-shell/gnome-shell.css", folders));
});

test("adds a style and takes it away again", () => {
    const ours = "margin: 4px;";
    assert.equal(withStyle("color: red", ours), "color: red;margin: 4px;");
    assert.equal(withStyle("", ours), ours);
    assert.equal(withoutStyle(withStyle("color: red;", ours), ours), "color: red;");
    assert.equal(withoutStyle("a: b;margin: 4px;c: d", ours), "a: b;c: d");
    assert.equal(withoutStyle("a: b", ""), "a: b");
    assert.equal(rgba({ red: 1, green: 2, blue: 3 }, 0.255), "rgba(1, 2, 3, 0.26)");
});
