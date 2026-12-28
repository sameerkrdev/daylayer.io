// SPDX-License-Identifier: GPL-3.0-or-later
// What fits a "/" at the start of the message in `input` (AI-173): the chat's model, a preset, or
// an AI command, whose prompt goes into the message box. Up and Down choose, Tab and Enter take:
// whoever owns the input passes its keys to handleKey().
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Panel {
    id: list

    required property AiBackend backend
    required property TextEdit input
    property string chatId
    property bool locked: false // The preset keeps the chat to its model.
    property int current: 0
    property bool dropped: false // Escape closed it for this text.
    // What follows the "/", or a line break for nothing.
    readonly property string typed: (input.text.match(/^\/([^\n]*)$/) ?? [])[1] ?? "\n"
    readonly property var kinds: [
        {
            kind: "model",
            title: qsTr("Model"),
            icon: "layers"
        },
        {
            kind: "preset",
            title: qsTr("Preset"),
            icon: "sliders"
        },
        {
            kind: "command",
            title: qsTr("AI command"),
            icon: "text"
        }
    ].filter(entry => entry.kind !== "model" || !locked)
    // [{kind, id, title, icon}], the kinds themselves without an id.
    readonly property var found: {
        if (!input.activeFocus || typed === "\n")
            return [];
        const words = typed.toLowerCase().split(/\s+/).filter(word => word !== "");
        if (words.length === 0)
            return kinds;
        const all = kinds.filter(entry => !typed.startsWith(entry.kind + " ")).concat(backend.commands.map(entry => row("command", entry.id, entry.name, entry.icon || "text")), backend.presets.map(entry => row("preset", entry.id, entry.name, entry.icon || "sliders")), locked ? [] : backend.models.map(entry => row("model", entry.ref, entry.label, "layers")));
        return all.filter(entry => words.every(word => (entry.kind + " " + entry.title).toLowerCase().includes(word))).slice(0, 8);
    }
    readonly property bool open: !dropped && found.length > 0

    function row(kind, id, title, icon) {
        return {
            kind: kind,
            id: id,
            title: title,
            icon: icon
        };
    }

    function move(by) {
        current = (current + by + found.length) % found.length;
    }

    function take(index) {
        const entry = found[index];
        let text = "";
        if (entry.id === undefined)
            text = "/" + entry.kind + " ";
        else if (entry.kind === "model")
            backend.setChatModel(chatId, entry.id);
        else if (entry.kind === "preset")
            backend.setChatPreset(chatId, entry.id);
        else
            text = backend.commandText(chatId, entry.id);
        input.text = text;
        input.cursorPosition = input.length;
    }

    // The keys of the box while it is open; Escape leaves the text alone.
    function handleKey(event): bool {
        if (!open)
            return false;
        if (event.key === Qt.Key_Up || event.key === Qt.Key_Down)
            move(event.key === Qt.Key_Up ? -1 : 1);
        else if ([Qt.Key_Tab, Qt.Key_Return, Qt.Key_Enter].includes(event.key))
            take(current);
        else if (event.key === Qt.Key_Escape)
            dropped = true;
        else
            return false;
        return true;
    }

    visible: open
    onTypedChanged: {
        current = 0;
        dropped = false;
    }

    Column {
        Repeater {
            model: list.found

            IconButton {
                required property var modelData
                required property int index

                icon: modelData.icon
                text: modelData.title
                label: modelData.title
                activeFocusOnTab: false
                checked: index === list.current
                onActivated: list.take(index)
            }
        }
    }
}
