// SPDX-License-Identifier: GPL-3.0-or-later
// Which touchpad gesture the fingers make (INP-100): from the shell's events to "three fingers
// began to go left", and how far they went since. It knows nothing of the shell, so that Node can
// check it (tests/companion).

const START = 16; // Pixels until the direction counts, as for GNOME's own trackers.
const CLEAR = 1.5; // A slanted start waits until one way is this much longer than the other,
const SURE = 48; // or until it went so far.
const START_PINCH = 0.12; // As log2 of the scale.
const PINCH_LENGTH = 400; // Pixels that a pinch to half the size counts as.
const RESTED_MS = 450; // Fingers that rest shorter make a tap.
const MEMORY_MS = 150; // For the speed at the end.

export const FINGERS = [3, 4];
export const KINDS = ['left', 'right', 'up', 'down', 'pinch-in', 'pinch-out', 'tap', 'hold'];
export const GESTURES = FINGERS.flatMap(count => KINDS.map(kind => `${count}-${kind}`));

// Reads events {type: 'swipe'|'pinch'|'hold', phase: 'begin'|'update'|'end'|'cancel', fingers,
// dx, dy, scale, time (ms)}. `has(id)` says whether Daylayer does something for a gesture. It
// calls `begin(id)`, `update({along, across, dx, dy})` in pixels along the direction it began in,
// and `end({speed, cancelled})`; or `once(id)` for a tap or a hold.
export class GestureReader {
    constructor(has, {begin, update, end, once}) {
        this._has = has;
        this._on = {begin, update, end, once};
        this._reset();
    }

    _reset() {
        this._id = null; // The gesture that goes on.
        this._left = false; // Not one of ours: GNOME's until the fingers leave.
        this._x = 0;
        this._y = 0;
        this._last = [];
        this._rested = 0;
    }

    // Ends what goes on, as when the feature is turned off.
    stop() {
        if (this._id)
            this._on.end({speed: 0, cancelled: true});
        this._reset();
    }

    // Lets go of what goes on without a word, until the fingers leave.
    leave() {
        this._reset();
        this._left = true;
    }

    // Whether the event is ours; the shell must not see it then.
    feed(event) {
        if (event.phase === 'begin') {
            this.stop();
            if (event.type === 'hold')
                this._rested = event.time;
        }
        if (!FINGERS.includes(event.fingers))
            return false;
        // Fingers that do not move quite alike make a pinch of a swipe.
        if (event.type === 'pinch' && !this._has(`${event.fingers}-pinch-in`) &&
            !this._has(`${event.fingers}-pinch-out`))
            event = {...event, type: 'swipe'};
        if (event.type === 'hold')
            return this._hold(event);
        return event.phase === 'end' || event.phase === 'cancel'
            ? this._end(event) : this._move(event);
    }

    _hold({phase, fingers, time}) {
        if (phase !== 'end' || !this._rested) // Cancelled ones become a swipe or a pinch.
            return false;
        const id = `${fingers}-${time - this._rested < RESTED_MS ? 'tap' : 'hold'}`;
        this._rested = 0;
        if (!this._has(id))
            return false;
        this._on.once(id);
        return true;
    }

    _kind(type) {
        if (type === 'pinch') {
            if (Math.abs(this._x) < START_PINCH * PINCH_LENGTH)
                return '';
            return this._x < 0 ? 'pinch-in' : 'pinch-out';
        }
        const far = Math.hypot(this._x, this._y);
        const [less, more] = [Math.abs(this._x), Math.abs(this._y)].sort((a, b) => a - b);
        if (far < START)
            return '';
        if (far < SURE && more < CLEAR * less)
            return 'unclear';
        if (Math.abs(this._x) > Math.abs(this._y))
            return this._x < 0 ? 'left' : 'right';
        return this._y < 0 ? 'up' : 'down';
    }

    _move({type, fingers, dx = 0, dy = 0, scale = 1, time}) {
        if (this._left)
            return false;
        if (type === 'pinch') {
            this._x = Math.log2(Math.max(0.05, scale)) * PINCH_LENGTH;
        } else {
            this._x += dx;
            this._y += dy;
        }
        if (!this._id) {
            const kind = this._kind(type);
            if (!kind)
                return false;
            if (kind === 'unclear')
                return true; // GNOME would decide now; it gets what follows if it is not ours.
            if (!this._has(`${fingers}-${kind}`)) {
                this._left = true;
                return false;
            }
            this._id = `${fingers}-${kind}`;
            this._on.begin(this._id);
        }
        const along = this._along();
        this._last = this._last.filter(one => one.time > time - MEMORY_MS);
        this._last.push({time, along});
        this._on.update({along, across: this._across(), dx: this._x, dy: this._y});
        return true;
    }

    _along() {
        const kind = this._id.slice(2);
        if (kind === 'up' || kind === 'down')
            return kind === 'up' ? -this._y : this._y;
        return kind === 'left' || kind === 'pinch-in' ? -this._x : this._x;
    }

    // To the right, or down for a gesture that goes sideways.
    _across() {
        return /up|down/.test(this._id) ? this._x : this._y;
    }

    // Fingers that leave one after the other cancel the gesture, says the touchpad. As for GNOME's
    // own swipes, that is an end like any other.
    _end() {
        if (!this._id) {
            this._reset();
            return false;
        }
        const [first, last] = [this._last[0], this._last.at(-1)];
        const speed = first && last.time > first.time
            ? (last.along - first.along) / (last.time - first.time) : 0;
        this._reset();
        this._on.end({speed, cancelled: false});
        return true;
    }
}

// Where something that follows the fingers comes to rest: the point nearest to where it is, or
// with a quick swipe (`speed` in points a second) the next one that way.
export function settle(points, progress, speed, cancelled, start) {
    if (points.length === 0)
        return progress;
    const nearest = to => points.reduce((a, b) => Math.abs(b - to) < Math.abs(a - to) ? b : a);
    if (cancelled)
        return nearest(start);
    if (Math.abs(speed) < 0.8)
        return nearest(progress);
    const ahead = points.filter(point => speed > 0 ? point > progress : point < progress);
    if (ahead.length === 0)
        return nearest(progress);
    return speed > 0 ? Math.min(...ahead) : Math.max(...ahead);
}

// How far one swipe goes, as with GNOME's own: from `start` to the points next to it.
export function reach(points, start) {
    const before = points.filter(point => point < start);
    const after = points.filter(point => point > start);
    return [before.at(-1) ?? points[0], after[0] ?? points.at(-1)];
}

// Which of `count` windows the fingers are at, `along` pixels after they began: 0 is the one in
// front, 1 the last one. An ordinary swipe means the last one; who goes on goes to the next ones,
// and who goes back stays. `rushed` is how far they were while the swipe was still a quick one,
// which goes no further however long it is. It stops at the ends.
export function windowAt(along, rushed, count) {
    const FIRST = 260; // About 2.5 cm on a touchpad.
    const NEXT = 110;
    const more = Math.ceil((along - Math.max(FIRST, rushed)) / NEXT);
    return Math.min(along < -40 ? 0 : 1 + Math.max(0, more), count - 1);
}

// For "snap": what the fingers mean after they went `dx`, `dy` from where they began.
export function snapTarget(dx, dy, reach = 60) {
    if (Math.abs(dx) >= reach)
        return dx < 0 ? 'left' : 'right';
    return dy <= -reach ? 'full' : '';
}

// The actions the user chose, from Daylayer: only for gestures there are, and only ids.
export function readActions(map) {
    const result = {};
    for (const [id, action] of Object.entries(map ?? {})) {
        if (GESTURES.includes(id) && typeof action === 'string' && action && action !== 'gnome' &&
            action.length <= 200)
            result[id] = action;
    }
    return result;
}
