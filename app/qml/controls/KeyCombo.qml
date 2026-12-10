// SPDX-License-Identifier: GPL-3.0-or-later
// A shortcut shown as key caps. `trigger` is the desktop's description, such as
// "Press <Control><Alt>space" from the GlobalShortcuts portal.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Row {
    id: combo

    property string trigger
    readonly property var keys: keysOf(trigger)

    // "Press <Control><Alt>space" → ["Ctrl", "Alt", "Space"].
    function keysOf(text) {
        if (!text)
            return [];
        const plain = text.replace(/^Press /, "");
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

    spacing: 4
    Accessible.role: Accessible.StaticText
    Accessible.name: keys.length > 0 ? keys.join(" + ") : qsTr("No shortcut")

    Repeater {
        model: combo.keys

        Rectangle {
            id: keycap

            required property string modelData

            width: Math.max(28, keyText.implicitWidth + 2 * Tokens.padSmall)
            height: 26
            radius: 6
            color: Tokens.elevated
            border.color: Tokens.border

            Text {
                id: keyText

                anchors.centerIn: parent
                text: keycap.modelData
                color: Tokens.text
                font.pointSize: Tokens.textHint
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
