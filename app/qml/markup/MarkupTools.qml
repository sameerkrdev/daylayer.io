// SPDX-License-Identifier: GPL-3.0-or-later
// The markup tools, and which of them make drawings that disappear (Preferences.drawingFadingTools).
//   tool: name used in marks and preferences, "" for selecting; icon: Icon name;
//   fades: the tool can make disappearing drawings. "ink", the disappearing pen, always does.
pragma Singleton

import QtQuick
import Daylayer

QtObject {
    readonly property var all: [
        {
            tool: "",
            icon: "select",
            label: qsTr("Select and move")
        },
        {
            tool: "pen",
            fades: true,
            icon: "pen",
            label: qsTr("Pen")
        },
        {
            tool: "ink",
            fades: true,
            icon: "ink",
            label: qsTr("Disappearing pen")
        },
        {
            tool: "marker",
            fades: true,
            icon: "marker",
            label: qsTr("Highlighter")
        },
        {
            tool: "line",
            fades: true,
            icon: "line",
            label: qsTr("Line")
        },
        {
            tool: "arrow",
            fades: true,
            icon: "arrow",
            label: qsTr("Arrow")
        },
        {
            tool: "box",
            fades: true,
            icon: "box",
            label: qsTr("Rectangle")
        },
        {
            tool: "ellipse",
            fades: true,
            icon: "ellipse",
            label: qsTr("Ellipse")
        },
        {
            tool: "text",
            fades: true,
            icon: "text",
            label: qsTr("Text")
        },
        {
            tool: "callout",
            icon: "callout",
            label: qsTr("Callout")
        },
        {
            tool: "step",
            fades: true,
            icon: "step",
            label: qsTr("Step: number, letter or dot, with an optional label")
        },
        {
            tool: "emoji",
            fades: true,
            icon: "emoji",
            label: qsTr("Emoji")
        },
        {
            tool: "blur",
            icon: "blur",
            label: qsTr("Blur or redact")
        },
        {
            tool: "eraser",
            icon: "eraser",
            label: qsTr("Eraser")
        }
    ]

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
