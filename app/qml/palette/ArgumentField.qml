// SPDX-License-Identifier: GPL-3.0-or-later
// One field of ArgumentFields.qml: a text, a password, or one of a few choices, which Up and Down
// go through.
import QtQuick
import Daylayer

Rectangle {
    id: root

    required property var field // {name, choices: [{label, value}], secret, optional}
    property alias text: input.text
    readonly property bool typing: input.activeFocus
    readonly property var choice: field.choices.find(choice => input.text !== "" && choice.label.toLowerCase().startsWith(input.text.toLowerCase())) ?? null
    readonly property string value: field.choices.length > 0 ? (choice?.value ?? "") : input.text
    signal next
    signal previous
    signal submitted
    signal escaped
    signal moved(int key)

    function takeKeyboard() {
        input.forceActiveFocus();
        input.selectAll();
    }

    function step(by) {
        const count = root.field.choices.length;
        const at = root.choice ? root.field.choices.indexOf(root.choice) : (by > 0 ? -1 : count);
        input.text = root.field.choices[(at + by + count) % count].label;
        input.selectAll();
    }

    width: Math.max(70, Math.min(170, Math.max(name.implicitWidth, input.contentWidth) + 2 * Tokens.padSmall))
    height: 30
    radius: Tokens.radiusControl
    color: Tokens.canvas
    border.color: input.activeFocus ? Tokens.focus : (root.field.choices.length > 0 && input.text !== "" && !root.choice ? Tokens.error : Tokens.border)
    border.width: input.activeFocus ? Tokens.focusWidth : 1

    TextInput {
        id: input

        anchors.fill: parent
        anchors.leftMargin: Tokens.padSmall
        anchors.rightMargin: Tokens.padSmall
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        echoMode: root.field.secret ? TextInput.Password : TextInput.Normal
        color: Tokens.text
        selectionColor: Tokens.focus
        selectedTextColor: Tokens.surface
        font.pointSize: Tokens.textBody
        Accessible.role: Accessible.EditableText
        Accessible.name: root.field.name
        Accessible.description: root.field.choices.length > 0 ? qsTr("Up and Down go through the choices") : ""

        Keys.onPressed: event => {
            const key = event.key;
            event.accepted = true;
            if (key === Qt.Key_Return || key === Qt.Key_Enter)
                root.submitted();
            else if (key === Qt.Key_Escape)
                root.escaped();
            else if (key === Qt.Key_Tab || (key === Qt.Key_Right && cursorPosition === length && selectedText === ""))
                root.next();
            else if (key === Qt.Key_Backtab || ((key === Qt.Key_Left || key === Qt.Key_Backspace) && cursorPosition === 0 && selectedText === ""))
                root.previous();
            else if (key === Qt.Key_Up || key === Qt.Key_Down)
                root.field.choices.length > 0 ? root.step(key === Qt.Key_Down ? 1 : -1) : root.moved(key);
            else
                event.accepted = false;
        }

        Text {
            id: name

            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, parent.width)
            visible: input.text === ""
            text: root.field.name
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Tokens.muted
            font: input.font
            Accessible.ignored: true
        }
    }
}
