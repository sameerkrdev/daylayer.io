// SPDX-License-Identifier: GPL-3.0-or-later
// The names of tools, servers and skills that fit an "@" being typed in `input` (AI-117). Up and
// Down choose, Tab and Enter take: whoever owns the input passes its keys to take() and move().
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Panel {
    id: list

    required property AiToolsBackend tools
    required property TextEdit input
    property int current: 0
    property bool dropped: false // Escape closed it for this word.
    // The "@" and what follows it up to the cursor, or nothing.
    readonly property string typed: (input.text.slice(0, input.cursorPosition).match(/(?:^|\s)@([\w-]*)$/) ?? [])[1] ?? "\n"
    readonly property var names: typed === "\n" || tools.revision < 0 ? [] : tools.mentions(typed).slice(0, 8)
    readonly property bool open: input.activeFocus && !dropped && names.length > 0 && names[0] !== typed

    function move(by) {
        current = (current + by + names.length) % names.length;
    }

    function take(name) {
        const end = input.cursorPosition;
        input.remove(end - typed.length, end);
        input.insert(input.cursorPosition, name + " ");
    }

    visible: open
    onTypedChanged: {
        current = 0;
        dropped = false;
    }

    Column {
        Repeater {
            model: list.names

            IconButton {
                required property string modelData
                required property int index

                text: "@" + modelData
                label: qsTr("Use %1").arg(modelData)
                activeFocusOnTab: false
                checked: index === list.current
                onActivated: list.take(modelData)
            }
        }
    }
}
