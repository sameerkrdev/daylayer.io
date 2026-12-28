// SPDX-License-Identifier: GPL-3.0-or-later
// Emoji for ":" and two letters typed in `input`, as in Slack and Notion, at the text cursor. Up
// and Down choose, Tab and Enter take, Escape closes: the input forwards its keys here
// (Keys.forwardTo), and whoever has a Shortcut for Escape checks `visible` first. With `placeholders`,
// "{" lists those in the same way (CLP-060).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Panel {
    id: menu

    required property TextEdit input
    property bool emoji: true
    property var placeholders: [] // [{label, text}]
    property bool moved: false // Up or Down was pressed for this word.
    property int current: 0
    property bool dropped: false // Escape closed it for this word.
    // What follows the ":" up to the cursor. Two letters, so that ":D" stays as it is.
    readonly property string typed: emoji && input.activeFocus && Preferences.emojiEnabled ? (input.text.slice(0, input.cursorPosition).match(/(?:^|\s):(\w{2,})$/) ?? [])[1] ?? "" : ""
    // The same after "{"; null when there is none.
    readonly property var braced: input.activeFocus && placeholders.length > 0 ? (input.text.slice(0, input.cursorPosition).match(/\{([^{}"=\n]{0,20})$/) ?? [])[1] ?? null : null
    readonly property var found: braced !== null ? placeholders.filter(one => one.label.toLowerCase().includes(braced.toLowerCase()) || one.text.startsWith("{" + braced)).slice(0, 8).map(one => ({
                text: one.text,
                name: one.label
            })) : typed === "" ? [] : DesktopExtras.emoji(typed)

    function take(index: int): void {
        const end = input.cursorPosition;
        const chosen = found[index].text; // Changing the text changes `found`.
        const start = end - (braced ?? typed).length - 1;
        input.remove(start, end);
        input.insert(start, chosen);
        // What is to be written in a placeholder is selected.
        const name = chosen.match(/^(\{[^"]*")([^"]*)"/);
        if (name)
            input.select(start + name[1].length, start + name[1].length + name[2].length);
    }

    // Under the cursor, or over it where there is no room.
    function place(): void {
        if (!visible)
            return;
        const at = input.mapToItem(parent, input.cursorRectangle.x, input.cursorRectangle.y);
        const under = at.y + input.cursorRectangle.height + Tokens.space;
        x = Math.max(0, Math.min(at.x, parent.width - width));
        y = under + height <= parent.height ? under : Math.max(0, at.y - height - Tokens.space);
    }

    parent: input.Window.contentItem ?? input
    z: 1000
    visible: !dropped && found.length > 0
    function restart(): void {
        current = 0;
        dropped = false;
        moved = false;
        Qt.callLater(place);
    }

    onTypedChanged: restart()
    onBracedChanged: restart()
    onVisibleChanged: Qt.callLater(place)
    onHeightChanged: place()
    onWidthChanged: place()
    Keys.onPressed: event => {
        switch (event.key) {
        case Qt.Key_Up:
        case Qt.Key_Down:
            moved = true;
            current = (current + (event.key === Qt.Key_Up ? found.length - 1 : 1)) % found.length;
            break;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            if (braced === "" && !moved)
                return; // A brace at the end of a line, as in code.
            take(current);
            break;
        case Qt.Key_Tab:
            take(current);
            break;
        case Qt.Key_Escape:
            dropped = true;
            break;
        default:
            return;
        }
        event.accepted = true;
    }

    Column {
        Repeater {
            model: menu.found

            IconButton {
                required property var modelData
                required property int index

                text: menu.braced !== null ? modelData.name : modelData.text + "  " + modelData.name
                label: modelData.name
                activeFocusOnTab: false
                checked: index === menu.current
                onActivated: menu.take(index)
            }
        }
    }
}
