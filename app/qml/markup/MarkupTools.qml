// SPDX-License-Identifier: GPL-3.0-or-later
// The markup tools, the keys that choose them (Preferences.toolKeys), and which of them make
// drawings that disappear (Preferences.drawingFadingTools).
//   tool: name used in marks and preferences, "" for selecting; key: the letter or digit that
//   chooses it unless the user set another; icon: Icon name; short: the name under it;
//   fades: the tool can make disappearing drawings. "ink", the disappearing pen, always does.
pragma Singleton

import QtQuick
import Daylayer

QtObject {
    readonly property var all: [
        {
            tool: "",
            key: "V",
            icon: "select",
            label: qsTr("Select and move"),
            short: qsTr("Move")
        },
        {
            tool: "pen",
            key: "P",
            fades: true,
            icon: "pen",
            label: qsTr("Pen"),
            short: qsTr("Pen")
        },
        {
            tool: "ink",
            key: "D",
            fades: true,
            icon: "ink",
            label: qsTr("Disappearing pen"),
            short: qsTr("Fading pen")
        },
        {
            tool: "marker",
            key: "H",
            fades: true,
            icon: "marker",
            label: qsTr("Highlighter"),
            short: qsTr("Marker")
        },
        {
            tool: "line",
            key: "L",
            fades: true,
            icon: "line",
            label: qsTr("Line"),
            short: qsTr("Line")
        },
        {
            tool: "arrow",
            key: "A",
            fades: true,
            icon: "arrow",
            label: qsTr("Arrow"),
            short: qsTr("Arrow")
        },
        {
            tool: "box",
            key: "R",
            fades: true,
            icon: "box",
            label: qsTr("Rectangle"),
            short: qsTr("Box")
        },
        {
            tool: "ellipse",
            key: "O",
            fades: true,
            icon: "ellipse",
            label: qsTr("Ellipse"),
            short: qsTr("Circle")
        },
        {
            tool: "text",
            key: "T",
            fades: true,
            icon: "text",
            label: qsTr("Text"),
            short: qsTr("Text")
        },
        {
            tool: "callout",
            key: "C",
            icon: "callout",
            label: qsTr("Callout"),
            short: qsTr("Note")
        },
        {
            tool: "step",
            key: "S",
            fades: true,
            icon: "step",
            label: qsTr("Step: number, letter or dot, with an optional label"),
            short: qsTr("Steps")
        },
        {
            tool: "emoji",
            fades: true,
            icon: "emoji",
            label: qsTr("Emoji"),
            short: qsTr("Emoji")
        },
        {
            tool: "blur",
            key: "B",
            icon: "blur",
            label: qsTr("Blur or redact"),
            short: qsTr("Blur")
        },
        {
            tool: "eraser",
            key: "E",
            icon: "eraser",
            label: qsTr("Eraser"),
            short: qsTr("Eraser")
        }
    ]

    readonly property var customKeys: {
        const keys = {};
        for (const entry of Preferences.toolKeys.split(" ").filter(e => e.includes("=")))
            keys[entry.split("=")[0]] = entry.split("=")[1];
        return keys;
    }

    // The key of an entry of `all`, or "".
    function keyOf(entry: var): string {
        const custom = customKeys[entry.tool];
        return custom !== undefined ? custom : (entry.key || "");
    }

    // The tool a key chooses, or undefined.
    function toolFor(key: string): var {
        const entry = key === "" ? undefined : all.find(t => keyOf(t) === key);
        return entry ? entry.tool : undefined;
    }

    // Gives a tool a key, taking it from the tool that had it. "" leaves the tool without one.
    function setKey(tool: string, key: string) {
        const keys = Object.assign({}, customKeys);
        const other = toolFor(key);
        if (other !== undefined)
            keys[other] = "";
        keys[tool] = key;
        Preferences.toolKeys = Object.keys(keys).map(t => t + "=" + keys[t]).join(" ");
    }

    // "Line (L)".
    function labelWithKey(entry: var): string {
        const key = keyOf(entry);
        return key === "" ? entry.label : qsTr("%1 (%2)").arg(entry.label).arg(key);
    }

    function canFade(tool: string): bool {
        return all.some(t => t.tool === tool && t.fades);
    }

    function fades(tool: string): bool {
        return canFade(tool) && (tool === "ink" || Preferences.drawingFadingTools.split(" ").includes(tool));
    }

    function setFades(tool: string, on: bool) {
        const others = Preferences.drawingFadingTools.split(" ").filter(t => t !== "" && t !== tool);
        Preferences.drawingFadingTools = (on ? others.concat([tool]) : others).join(" ");
    }
}
