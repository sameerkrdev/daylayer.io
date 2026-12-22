// SPDX-License-Identifier: GPL-3.0-or-later
// Run with: node --test tests/companion/*.test.js
import assert from "node:assert/strict";
import { test } from "node:test";
import {
    GESTURES,
    GestureReader,
    reach,
    readActions,
    settle,
    snapTarget, windowAt,
} from "../../extensions/gnome-shell/companion@daylayer.io/gesturelogic.js";

function reader(...ours) {
    const log = [];
    const result = new GestureReader(id => ours.includes(id), {
        begin: id => log.push(["begin", id]),
        update: move => log.push(["update", Math.round(move.along)]),
        end: ({ speed, cancelled }) => log.push(["end", speed > 0, cancelled]),
        once: id => log.push(["once", id]),
    });
    return { log, feed: event => result.feed({ fingers: 3, time: 0, ...event }), result };
}

const swipe = (phase, more = {}) => ({ type: "swipe", phase, ...more });

test("a swipe to the left follows the fingers", () => {
    const { log, feed } = reader("3-left");
    assert.equal(feed(swipe("begin")), false);
    assert.equal(feed(swipe("update", { dx: -4, time: 5 })), false); // Not clear yet.
    assert.equal(feed(swipe("update", { dx: -20, dy: 3, time: 15 })), true);
    assert.equal(feed(swipe("update", { dx: -20, time: 25 })), true);
    assert.equal(feed(swipe("end", { time: 30 })), true);
    assert.deepEqual(log,
        [["begin", "3-left"], ["update", 24], ["update", 44], ["end", true, false]]);
});

test("GNOME keeps the gestures nobody changed", () => {
    const { log, feed } = reader("3-left");
    feed(swipe("begin"));
    assert.equal(feed(swipe("update", { dy: -30 })), false);
    assert.equal(feed(swipe("update", { dx: -300 })), false); // It stays GNOME's to the end.
    assert.equal(feed(swipe("end")), false);
    assert.equal(feed(swipe("begin", { fingers: 2 })), false);
    assert.equal(feed(swipe("update", { fingers: 2, dx: -300 })), false);
    assert.deepEqual(log, []);
});

test("a swipe back goes below nothing, and fingers that leave one by one end it like others", () => {
    const { log, feed } = reader("4-up");
    feed(swipe("begin", { fingers: 4 }));
    feed(swipe("update", { fingers: 4, dy: -20, time: 10 }));
    feed(swipe("update", { fingers: 4, dy: 50, time: 20 }));
    feed(swipe("cancel", { fingers: 4, time: 21 }));
    assert.deepEqual(log,
        [["begin", "4-up"], ["update", 20], ["update", -30], ["end", false, false]]);
});

test("a slanted start waits until the direction is clear", () => {
    const { log, feed } = reader("3-left");
    feed(swipe("begin"));
    assert.equal(feed(swipe("update", { dx: -12, dy: -14, time: 10 })), true); // Not GNOME's yet.
    assert.deepEqual(log, []);
    assert.equal(feed(swipe("update", { dx: -20, dy: -2, time: 20 })), true);
    assert.deepEqual(log, [["begin", "3-left"], ["update", 32]]);
});

test("pinching", () => {
    const { log, feed } = reader("3-pinch-in", "3-pinch-out");
    const pinch = (phase, scale) => feed({ type: "pinch", phase, scale });
    pinch("begin", 1);
    assert.equal(pinch("update", 0.98), false);
    assert.equal(pinch("update", 0.5), true);
    pinch("end", 0.5);
    pinch("begin", 1);
    pinch("update", 2);
    pinch("end", 2);
    assert.deepEqual(log.filter(entry => entry[0] !== "end"),
        [["begin", "3-pinch-in"], ["update", 400], ["begin", "3-pinch-out"], ["update", 400]]);
});

test("a short rest is a tap, a long one a hold", () => {
    const { log, feed } = reader("3-tap", "3-hold");
    const hold = (phase, time) => feed({ type: "hold", phase, time });
    hold("begin", 1000);
    assert.equal(hold("end", 1200), true);
    hold("begin", 2000);
    hold("end", 2900);
    hold("begin", 3000);
    assert.equal(hold("cancel", 3900), false); // The fingers began to move.
    assert.deepEqual(log, [["once", "3-tap"], ["once", "3-hold"]]);
});

test("a new gesture, or turning it off, ends the one before", () => {
    const { log, feed, result } = reader("3-left");
    feed(swipe("begin"));
    feed(swipe("update", { dx: -30 }));
    feed(swipe("begin"));
    feed(swipe("update", { dx: -30 }));
    result.stop();
    result.stop();
    assert.equal(log.filter(entry => entry[0] === "begin").length, 2);
    assert.equal(log.filter(entry => entry[0] === "end").length, 2);
});

test("where it comes to rest", () => {
    assert.equal(settle([0, 1, 2], 1.4, 0, false, 1), 1);
    assert.equal(settle([0, 1, 2], 1.6, 0, false, 1), 2);
    assert.equal(settle([0, 1, 2], 1.2, 3, false, 1), 2);
    assert.equal(settle([0, 1, 2], 0.8, -3, false, 1), 0);
    assert.equal(settle([0, 1, 2], 1.9, 3, true, 1), 1);
    assert.equal(settle([0, 1, 2], 2, 3, false, 1), 2);
    assert.equal(settle([], 0.5, 0, false, 0), 0.5);
});

test("down, hold, then to the side", () => {
    assert.equal(snapTarget(0, 80), "");
    assert.equal(snapTarget(-70, 80), "left");
    assert.equal(snapTarget(70, 80), "right");
    assert.equal(snapTarget(10, -70), "full");
});

test("only known gestures and plain ids are taken", () => {
    assert.equal(GESTURES.length, 16);
    assert.deepEqual(readActions({
        "3-left": "desktop", "3-up": "gnome", "5-left": "desktop", "4-up": 7, "4-tap": "",
        "4-hold": "x".repeat(201),
    }), { "3-left": "desktop" });
    assert.deepEqual(readActions(null), {});
});

test("one swipe goes one step", () => {
    assert.deepEqual(reach([0, 1, 2, 3], 1), [0, 2]);
    assert.deepEqual(reach([0, 1, 2], 0), [0, 1]);
    assert.deepEqual(reach([0, 1, 2], 2), [1, 2]);
    assert.deepEqual(reach([0, 1, 2], 1.4), [1, 2]); // Caught on its way.
    assert.deepEqual(reach([0], 0), [0, 0]);
});

test("a gesture that failed rests until the fingers leave", () => {
    const { log, feed, result } = reader("3-left");
    feed(swipe("begin"));
    feed(swipe("update", { dx: -20, time: 10 }));
    result.leave();
    assert.equal(feed(swipe("update", { dx: -40, time: 20 })), false);
    assert.equal(feed(swipe("end", { time: 30 })), false);
    feed(swipe("begin", { time: 100 }));
    assert.equal(feed(swipe("update", { dx: -20, time: 110 })), true);
    assert.deepEqual(log.filter(([what]) => what !== "update"), [["begin", "3-left"], ["begin", "3-left"]]);
});

test("a swipe that the touchpad takes for a pinch", () => {
    const { log, feed } = reader("3-left");
    const pinch = (phase, more = {}) => feed({ type: "pinch", phase, scale: 1.05, ...more });
    pinch("begin");
    assert.equal(pinch("update", { dx: -30, dy: 4, time: 10 }), true);
    pinch("end", { time: 12 });
    assert.deepEqual(log[0], ["begin", "3-left"]);
    // Not where a pinch has an action.
    const other = reader("3-left", "3-pinch-in");
    other.feed({ type: "pinch", phase: "begin", scale: 1 });
    assert.equal(other.feed({ type: "pinch", phase: "update", scale: 1, dx: -30 }), false);
});

test("an ordinary swipe goes to the last window, a longer one further", () => {
    assert.equal(windowAt(30, 30, 5), 1);
    assert.equal(windowAt(250, 100, 5), 1);
    assert.equal(windowAt(900, 900, 5), 1); // A quick one, however long.
    assert.equal(windowAt(950, 900, 5), 2); // Going on from there.
    assert.equal(windowAt(300, 100, 5), 2);
    assert.equal(windowAt(400, 100, 5), 3);
    assert.equal(windowAt(5000, 100, 5), 4); // Not round to the first ones.
    assert.equal(windowAt(-60, 0, 5), 0); // Back: stay.
    assert.equal(windowAt(200, 100, 1), 0);
});
