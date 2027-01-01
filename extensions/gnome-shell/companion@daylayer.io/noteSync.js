// SPDX-License-Identifier: GPL-3.0-or-later
// What is saved of a sticky note, and when (NOT-125). It knows nothing of the shell, so that Node can
// check it.

// Keeps a note's text until Daylayer says that it is in the file. One change is on its way at a
// time, with the text it was made from, so that Daylayer sees when the file changed meanwhile and
// keeps both.
export class NoteSync {
    constructor() {
        this.text = '';
        this.base = ''; // What the file has, as far as is known here.
        this.sent = null;
    }

    get dirty() {
        return this.text !== this.base;
    }

    edit(text) {
        this.text = text;
    }

    // What to send now, or null.
    next() {
        if (this.sent !== null || !this.dirty)
            return null;
        this.sent = this.text;
        return {text: this.text, base: this.base};
    }

    // No answer came, or it could not be saved: next() gives it again.
    again() {
        this.sent = null;
    }

    // The text that the file has. True when another text is to be shown.
    received(text) {
        if (this.sent !== null && text === this.sent) {
            this.base = text;
            this.sent = null;
            return false;
        }
        if (this.dirty)
            return false;
        const other = text !== this.text;
        this.base = text;
        this.text = text;
        return other;
    }
}
