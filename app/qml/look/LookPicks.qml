// SPDX-License-Identifier: GPL-3.0-or-later
// A setting of the desktop with a few choices. `options` is a list of {value, label}. The values
// are texts here; `kind` says what the setting itself is: "text", "number" or "flag".
import QtQuick
import Daylayer

LookRow {
    id: row

    property var options: []
    property string kind: "text"
    // Wide enough for all in one line? Otherwise they wrap.
    readonly property real most: width * 0.58
    readonly property real line: words.advanceWidth + 2 * Tokens.padMedium * options.length + 8

    function choose(text: string): void {
        if (kind === "flag")
            set(text === "true");
        else
            set(kind === "number" ? Number(text) : text);
    }

    Segmented {
        wrapWidth: row.line > row.most ? row.most : 0
        options: row.options
        current: String(row.value)
        onChosen: value => row.choose(value)

        TextMetrics {
            id: words

            text: row.options.map(option => option.label).join("")
            font.pointSize: Tokens.textHint
            font.weight: Font.DemiBold
        }
    }
}
