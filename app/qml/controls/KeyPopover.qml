// SPDX-License-Identifier: GPL-3.0-or-later
// What KeyField shows above itself while it waits for keys: how to press them, the keys held, and
// what the keys are for. The keyboard stays with the field. The palette has it in its list of actions.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: popover

    required property Item field
    property string keys // Held now, or the first step.
    property string message
    property bool canClear: false

    function place(): void {
        const at = field.mapToItem(parent, 0, 0);
        const above = at.y - height - Tokens.padSmall;
        x = Math.max(Tokens.padSmall, Math.min(at.x + (field.width - width) / 2, parent.width - width - Tokens.padSmall));
        y = above >= 0 ? above : at.y + field.height + Tokens.padSmall;
    }

    width: 320
    height: 160
    radius: Tokens.radiusTransient
    color: Tokens.surface
    border.color: Tokens.border

    Row {
        visible: popover.message === ""
        anchors.horizontalCenter: parent.horizontalCenter
        y: Tokens.padLarge
        spacing: Tokens.padSmall

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: popover.canClear ? qsTr("Press Backspace to delete") : qsTr("e.g.")
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        KeyCombo {
            visible: !popover.canClear
            anchors.verticalCenter: parent.verticalCenter
            trigger: "Ctrl+Alt+E"
            capHeight: 18
        }
    }
    Text {
        visible: popover.message !== ""
        x: Tokens.padLarge
        y: Tokens.padMedium
        width: parent.width - 2 * x
        horizontalAlignment: Text.AlignHCenter
        text: popover.message
        textFormat: Text.PlainText
        wrapMode: Text.WordWrap
        maximumLineCount: 3
        elide: Text.ElideRight
        color: Tokens.text
        font.pointSize: Tokens.textHint
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    KeyCombo {
        visible: popover.keys !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        y: 72
        trigger: popover.keys
        capHeight: 28
    }
    Text {
        visible: popover.keys === ""
        anchors.horizontalCenter: parent.horizontalCenter
        y: 78
        text: qsTr("Waiting for keys…")
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }
    Divider {
        y: foot.y
    }
    Item {
        id: foot

        y: parent.height - height
        width: parent.width
        height: 38

        Text {
            x: Tokens.padMedium
            width: closing.x - 2 * Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            text: popover.field.label // qmllint disable missing-property
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        Row {
            id: closing

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            spacing: Tokens.space

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Close")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            KeyCombo {
                anchors.verticalCenter: parent.verticalCenter
                trigger: "Esc"
                capHeight: 18
            }
        }
    }
}
