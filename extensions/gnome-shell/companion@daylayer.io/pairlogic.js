// SPDX-License-Identifier: GPL-3.0-or-later
// Shortcuts of two steps, "<Super>w" and then "t" (INP-120). It knows nothing of the shell, so that
// Node can check it (tests/companion).

export const MODIFIERS = ['control', 'alt', 'shift', 'super', 'hyper'];

// "<Super><Shift>Left" as {held: Set, key: 'Left'}.
export function readStep(accelerator) {
    const held = new Set();
    const key = accelerator.replace(/<([^>]+)>/g, (_all, name) => {
        const low = name.toLowerCase();
        held.add(low === 'primary' || low === 'ctrl' ? 'control' : low);
        return '';
    });
    return {held, key};
}

// The pairs by their first step: Map(accelerator -> [{id, second, shown, title}]). What does not
// look like a pair is left out.
export function byFirst(pairs) {
    const groups = new Map();
    for (const pair of Array.isArray(pairs) ? pairs : []) {
        const {id, first, second, shown, title} = pair ?? {};
        if ([id, first, second, shown, title].some(one => typeof one !== 'string') || !first ||
            !second)
            continue;
        if (!groups.has(first))
            groups.set(first, []);
        groups.get(first).push({id, second: readStep(second), shown, title});
    }
    return groups;
}

const sameSet = (a, b) => a.size === b.size && [...a].every(one => b.has(one));

// Which of `choices` the pressed key means. `is(name)` says whether the key is the one called
// that. Modifiers of the first step may still be held, as people do.
export function findStep(choices, held, firstHeld, is) {
    const named = choices.filter(({second}) => is(second.key));
    const without = new Set([...held].filter(one => !firstHeld.has(one)));
    return named.find(({second}) => sameSet(second.held, held)) ??
        named.find(({second}) => sameSet(second.held, without)) ?? null;
}

// Waits for the second step: `after(ms, run)` starts a timer and gives what stops it; `done(id)`
// is called once, with null when nothing was chosen.
export class PairWait {
    constructor({choices, firstHeld, wait, after, done}) {
        this._choices = choices;
        this._firstHeld = firstHeld;
        this._done = done;
        this._stopTimer = after(wait, () => {
            this._stopTimer = null;
            this.end(null);
        });
    }

    // A key that is no modifier and is not held since before.
    key(held, is) {
        this.end(findStep(this._choices, held, this._firstHeld, is)?.id ?? null);
    }

    end(id) {
        const done = this._done;
        this._done = null;
        this._stopTimer?.();
        this._stopTimer = null;
        done?.(id);
    }
}

// Whether the app with this WM class pastes with Ctrl+Shift+V, as terminals do.
export function pastesWithShift(name) {
    return /term|console|konsole|ptyxis|kgx|kitty|alacritty|ghostty|tilix|^foot/i.test(name ?? '');
}
