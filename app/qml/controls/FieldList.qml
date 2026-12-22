// SPDX-License-Identifier: GPL-3.0-or-later
// Things to fill in, one under the other: the form of an extension, or its preferences. `fields`
// is [{name, title, description, type: "text", "lines", "password", "choice" or "switch",
// choices: [{value, label}], value, required, problem}]; `values` has what is in them by name.
// Their texts come from others, so all of them show as plain text.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: list

    property var fields: []
    property var values: ({})
    signal submitted // Enter in a field of one line.

    function set(name, value) {
        const next = Object.assign({}, list.values);
        next[name] = value;
        list.values = next;
    }

    // Gives the first one the keyboard.
    function startEditing() {
        const first = list.nextItemInFocusChain(true);
        if (first)
            first.forceActiveFocus(Qt.TabFocusReason);
    }

    // QML's JavaScript has no Object.fromEntries().
    onFieldsChanged: values = fields.reduce((all, field) => Object.assign(all, {
            [field.name]: field.value
        }), {})
    spacing: Tokens.padMedium

    Repeater {
        model: list.fields

        Column {
            id: field

            required property var modelData
            readonly property string type: modelData.type
            readonly property string label: modelData.title + (modelData.required ? " *" : "")

            width: list.width
            spacing: Tokens.space
            z: choice.open ? 1 : 0

            Text {
                width: parent.width
                text: field.label
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Tokens.text
                font.pointSize: Tokens.textBody
                font.weight: Font.Medium
            }
            Text {
                visible: text !== ""
                width: parent.width
                text: field.modelData.description
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            TextArea {
                visible: field.type === "text" || field.type === "lines"
                enabled: visible
                width: parent.width
                height: field.type === "lines" ? 120 : implicitHeight
                singleLine: field.type !== "lines"
                wraps: field.type === "lines"
                tabMoves: true
                label: field.label
                text: field.type === "text" || field.type === "lines" ? field.modelData.value : ""
                onEdited: text => list.set(field.modelData.name, text)
                onAccepted: list.submitted()
            }
            PassphraseField {
                visible: field.type === "password"
                enabled: visible
                width: parent.width
                label: field.label
                text: field.type === "password" ? field.modelData.value : ""
                onTextChanged: if (field.type === "password")
                    list.set(field.modelData.name, text)
                onAccepted: list.submitted()
            }
            PickList {
                id: choice

                visible: field.type === "choice"
                enabled: visible
                title: field.label
                options: field.modelData.choices
                current: list.values[field.modelData.name] ?? ""
                onChosen: value => list.set(field.modelData.name, value)
            }
            Toggle {
                visible: field.type === "switch"
                enabled: visible
                label: field.label
                checked: list.values[field.modelData.name] === "true"
                onToggled: value => list.set(field.modelData.name, value ? "true" : "")
            }
            Text {
                visible: text !== ""
                width: parent.width
                text: field.modelData.problem
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Tokens.error
                font.pointSize: Tokens.textHint
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
        }
    }
}
