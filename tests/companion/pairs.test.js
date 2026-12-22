// SPDX-License-Identifier: GPL-3.0-or-later
// Run with: node --test tests/companion/*.test.js
import assert from "node:assert/strict";
import { test } from "node:test";
import {
    PairWait,
    byFirst,
    findStep,
    pastesWithShift,
    readStep,
} from "../../extensions/gnome-shell/companion@daylayer.io/pairlogic.js";

const pair = (id, second, first = "<Super>w") => ({ id, first, second, shown: second, title: id });
const held = (...names) => new Set(names);
const key = pressed => name => name === pressed;

test("a step is modifiers and a key", () => {
    assert.deepEqual(readStep("<Super><Primary>Left"), { held: held("super", "control"), key: "Left" });
    assert.deepEqual(readStep("t"), { held: held(), key: "t" });
});

test("pairs with the same first step are together", () => {
    const groups = byFirst([pair("a", "t"), pair("b", "l"), pair("c", "t", "<Super>e"),
        { id: 7, first: "x", second: "y" }, null, pair("d", "")]);
    assert.deepEqual([...groups.keys()], ["<Super>w", "<Super>e"]);
    assert.deepEqual(groups.get("<Super>w").map(one => one.id), ["a", "b"]);
    assert.equal(byFirst("no").size, 0);
});

test("the second step, also with the first one's modifiers still down", () => {
    const choices = byFirst([pair("a", "t"), pair("b", "<Super>t"), pair("c", "<Control>Left")])
        .get("<Super>w");
    const first = held("super");
    assert.equal(findStep(choices, held(), first, key("t")).id, "a");
    assert.equal(findStep(choices, held("super"), first, key("t")).id, "b");
    assert.equal(findStep(choices, held("super", "control"), first, key("Left")).id, "c");
    assert.equal(findStep(choices, held("control"), first, key("t")), null);
    assert.equal(findStep(choices, held(), first, key("Left")), null);
});

// A clock that goes on by hand.
function waiting() {
    const told = [];
    let timer = null;
    const wait = new PairWait({
        choices: byFirst([pair("a", "t")]).get("<Super>w"), firstHeld: held("super"), wait: 1500,
        after: (_ms, run) => {
            timer = run;
            return () => (timer = null);
        },
        done: id => told.push(id),
    });
    return { told, wait, run: () => timer?.(), runs: () => timer !== null };
}

test("a pair ends once: by its key, a wrong key, or the time", () => {
    const right = waiting();
    right.wait.key(held(), key("t"));
    right.run();
    right.wait.end(null);
    assert.deepEqual(right.told, ["a"]);
    assert.ok(!right.runs());

    const wrong = waiting();
    wrong.wait.key(held(), key("x"));
    assert.deepEqual(wrong.told, [null]);

    const late = waiting();
    late.run();
    late.wait.key(held(), key("t"));
    assert.deepEqual(late.told, [null]);
});

test("terminals paste with Shift", () => {
    for (const name of ["org.gnome.Terminal", "gnome-terminal-server", "org.gnome.Ptyxis", "kitty", "org.wezfurlong.wezterm"])
        assert.ok(pastesWithShift(name), name);
    for (const name of ["google-chrome", "Code", "org.gnome.TextEditor", "firefox", null])
        assert.ok(!pastesWithShift(name), name);
});
