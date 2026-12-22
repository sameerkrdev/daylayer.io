// SPDX-License-Identifier: GPL-3.0-or-later
// A shortcut shown as key caps. `trigger` is the desktop's description, such as
// "Press <Control><Alt>space" from the GlobalShortcuts portal, or plain keys such as "Ctrl+K".
// A second step after the first, "Meta+W, T", comes after a small arrow.
// Ctrl, Alt, Shift and Super together, or the Hyper key, are one cap with a star (CMD-146).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Row {
    id: combo

    property string trigger
    property int capHeight: 26
    readonly property var keys: stepsOf(trigger).map(step => shortened(keysOf(step))).reduce((all, step) => all.length > 0 ? all.concat(["›"], step) : step, [])

    // All four modifiers are what other keyboards call Hyper.
    function shortened(names) {
        const all = ["Ctrl", "Alt", "Shift"];
        const four = all.every(name => names.includes(name)) && (names.includes("Super") || names.includes("Meta"));
        const rest = four ? names.filter(name => !all.includes(name) && name !== "Super" && name !== "Meta") : names.filter(name => name !== "Hyper");
        return four || names.includes("Hyper") ? ["✦"].concat(rest) : names;
    }

    function stepsOf(text) {
        return text ? text.split(/, (?=.)/) : [];
    }

    // "Press <Control><Alt>space" → ["Ctrl", "Alt", "Space"].
    function keysOf(text) {
        if (!text)
            return [];
        const plain = text.replace(/^Press /, "");
        if (!plain.includes("<"))
            return plain.split(/\+(?=.)/);
        const names = {
            Control: "Ctrl",
            Primary: "Ctrl",
            Alt: "Alt",
            Shift: "Shift",
            Super: "Super",
            Meta: "Meta"
        };
        const result = (plain.match(/<[^>]+>/g) || []).map(m => names[m.slice(1, -1)] || m.slice(1, -1));
        const key = plain.replace(/<[^>]+>/g, "");
        if (key.length > 0)
            result.push(key.length === 1 ? key.toUpperCase() : key.charAt(0).toUpperCase() + key.slice(1));
        return result;
    }

    spacing: 3
    Accessible.role: Accessible.StaticText
    Accessible.name: keys.length > 0 ? stepsOf(trigger).map(step => keysOf(step).join(" + ")).join(qsTr(", then ")) : qsTr("No shortcut")

    Repeater {
        model: combo.keys

        Rectangle {
            id: keycap

            required property string modelData

            readonly property bool between: modelData === "›"

            width: between ? keyText.implicitWidth + 4 : Math.max(combo.capHeight, keyText.implicitWidth + Tokens.padSmall)
            height: combo.capHeight
            radius: 6
            color: between ? "transparent" : Tokens.elevated
            border.width: between ? 0 : 1
            border.color: Tokens.border

            Text {
                id: keyText

                anchors.centerIn: parent
                text: keycap.modelData
                color: keycap.between ? Tokens.muted : Tokens.text
                font.pointSize: Tokens.textHint
                font.weight: Font.Medium
            }
        }
    }
    Text {
        visible: combo.keys.length === 0
        anchors.verticalCenter: parent.verticalCenter
        text: qsTr("Not set")
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }
}
