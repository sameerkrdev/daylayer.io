// SPDX-License-Identifier: GPL-3.0-or-later
// Which cells of the free grid (WRK-090) are chosen: from one cell to another, whichever comes
// first. It knows nothing of the shell, so that Node can check it.

export class Cells {
    constructor(columns, rows) {
        this.columns = columns;
        this.rows = rows;
        this.from = [0, 0];
        this.to = [0, 0];
    }

    _kept([column, row]) {
        return [Math.max(0, Math.min(this.columns - 1, column)),
            Math.max(0, Math.min(this.rows - 1, row))];
    }

    start(cell) {
        this.from = this._kept(cell);
        this.to = this.from;
    }

    stretch(cell) {
        this.to = this._kept(cell);
    }

    // The cells nearest to `zone`, [x, y, width, height] as parts of the screen.
    around([x, y, width, height]) {
        const {columns, rows} = this;
        this.start([Math.round(x * columns), Math.round(y * rows)]);
        this.stretch([Math.max(this.from[0], Math.round((x + width) * columns) - 1),
            Math.max(this.from[1], Math.round((y + height) * rows) - 1)]);
    }

    // The arrow keys: all of it moves, or with `stretching` only the end does.
    move(columns, rows, stretching) {
        if (stretching) {
            this.stretch([this.to[0] + columns, this.to[1] + rows]);
            return;
        }
        const [left, top, right, bottom] = this.box();
        const x = Math.max(-left, Math.min(this.columns - 1 - right, columns));
        const y = Math.max(-top, Math.min(this.rows - 1 - bottom, rows));
        this.from = [this.from[0] + x, this.from[1] + y];
        this.to = [this.to[0] + x, this.to[1] + y];
    }

    // The first and last column and row: [left, top, right, bottom].
    box() {
        const [a, b] = [this.from, this.to];
        return [Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.max(a[0], b[0]),
            Math.max(a[1], b[1])];
    }

    has(column, row) {
        const [left, top, right, bottom] = this.box();
        return column >= left && column <= right && row >= top && row <= bottom;
    }

    zone() {
        const [left, top, right, bottom] = this.box();
        return [left / this.columns, top / this.rows, (right - left + 1) / this.columns,
            (bottom - top + 1) / this.rows];
    }
}
