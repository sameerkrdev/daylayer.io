// SPDX-License-Identifier: GPL-3.0-or-later
// What the chosen result asks for, as small fields beside the search text (CMD-133): Tab goes from
// one to the next, Enter runs the result, Escape goes back to the search.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Row {
    id: root

    property var row: null // The chosen result.
    // [{name, choices: [{label, value}], secret, optional}]. Kept while results are read again, so
    // that nothing typed is lost.
    property var fields: []
    property string rowTitle
    property bool typing: false // One of them has the keyboard.
    signal submitted
    signal leaving
    signal moved(int key) // Up or Down, for the list.
    signal edited

    function update() {
        const next = root.row?.fields ?? [];
        const title = root.row?.title ?? "";
        if (title === root.rowTitle && JSON.stringify(next) === JSON.stringify(root.fields))
            return;
        const had = root.typing;
        root.rowTitle = title;
        root.fields = next;
        if (had)
            root.leaving();
        root.edited();
    }

    function clear() {
        for (let i = 0; i < repeater.count; i++)
            (repeater.itemAt(i) as ArgumentField).text = "";
    }

    // The value for each; a choice may be typed by the start of its label.
    function values() {
        const all = [];
        for (let i = 0; i < repeater.count; i++)
            all.push((repeater.itemAt(i) as ArgumentField).value);
        return all;
    }

    function focusAt(index) {
        const item = repeater.itemAt(index) as ArgumentField;
        if (item)
            item.takeKeyboard();
        else
            root.leaving();
    }

    // Goes to the first one that must be filled in and is not. False when there is none.
    function focusMissing() {
        const all = root.values();
        const index = root.fields.findIndex((field, i) => !field.optional && all[i] === "");
        if (index >= 0)
            root.focusAt(index);
        return index >= 0;
    }

    onRowChanged: Qt.callLater(root.update)
    spacing: Tokens.space

    Repeater {
        id: repeater

        model: root.fields

        ArgumentField {
            required property int index
            required property var modelData

            field: modelData
            onTypingChanged: root.typing = typing
            onValueChanged: root.edited()
            onNext: root.focusAt(index + 1)
            onPrevious: root.focusAt(index - 1)
            onSubmitted: root.submitted()
            onEscaped: root.leaving()
            onMoved: key => root.moved(key)
        }
    }
}
