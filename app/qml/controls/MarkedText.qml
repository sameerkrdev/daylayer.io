// SPDX-License-Identifier: GPL-3.0-or-later
// A text in which the words in `marks` stand out, as what a search found. Without any it is
// plain text.
import QtQuick
import Daylayer

Text {
    property string plain
    property var marks: []

    function escaped(part: string): string {
        return part.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/\n/g, "<br>");
    }
    function marked(): string {
        // The longest first, so that a word is marked whole.
        const words = [...marks].sort((a, b) => b.length - a.length).map(word => word.replace(/[.*+?^${}()|[\]\\]/g, "\\$&"));
        const any = new RegExp(words.join("|"), "gi");
        let result = "";
        let from = 0;
        for (let hit = any.exec(plain); hit; hit = any.exec(plain)) {
            result += escaped(plain.slice(from, hit.index)) + `<span style="background-color:${Tokens.accentFill};color:${Tokens.onAccent}">${escaped(hit[0])}</span>`;
            from = any.lastIndex;
        }
        return result + escaped(plain.slice(from));
    }

    text: marks.length > 0 ? marked() : plain
    textFormat: marks.length > 0 ? Text.RichText : Text.PlainText
}
