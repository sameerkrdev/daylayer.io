// SPDX-License-Identifier: GPL-3.0-or-later
// A list kept as text with one line for each: rows with a minus, and a plus for one more. With
// `backend` the plus opens the desktop's chooser, for folders or, with `files`, for files. Without
// it a line is typed, such as a pattern.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: list

    property string text
    property string label // Accessible name.
    property string hint: label // In the empty box of a line to type.
    property SettingsBackend backend: null
    property bool files: false
    property var builtIn: [] // Lines that are always there, behind a button.
    property bool showBuiltIn: false
    readonly property var lines: text.split("\n").map(line => line.trim()).filter(line => line !== "")
    readonly property string key: "line:" + label
    signal edited(string text)

    function add(line: string): void {
        const typed = line.trim();
        if (typed !== "" && !lines.includes(typed))
            edited(lines.concat([typed]).join("\n"));
    }
    function addTyped(): void {
        add(typing.text);
        typing.text = "";
    }

    spacing: Tokens.space

    Connections {
        function onFolderChosen(key: string, path: string): void {
            if (key === list.key)
                list.add(path);
        }

        target: list.backend
    }
    Repeater {
        model: list.lines

        Rectangle {
            id: row

            required property string modelData
            required property int index

            width: list.width
            height: 34
            radius: Tokens.radiusControl
            color: Tokens.fill

            Text {
                x: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                width: remove.x - x - Tokens.padSmall
                text: row.modelData
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
            IconButton {
                id: remove

                anchors.right: parent.right
                anchors.rightMargin: Tokens.space
                anchors.verticalCenter: parent.verticalCenter
                width: 26
                height: 26
                icon: "minus"
                label: qsTr("Remove %1").arg(row.modelData)
                onActivated: list.edited(list.lines.filter((line, at) => at !== row.index).join("\n"))
            }
        }
    }
    Row {
        width: parent.width
        spacing: Tokens.padSmall

        TextArea {
            id: typing

            visible: list.backend === null
            width: parent.width - plus.width - parent.spacing
            singleLine: true
            tabMoves: true
            label: list.hint
            onAccepted: list.addTyped()
        }
        TextButton {
            id: plus

            anchors.verticalCenter: parent.verticalCenter
            icon: "plus"
            text: list.backend === null ? qsTr("Add") : list.files ? qsTr("Add a file…") : qsTr("Add a folder…")
            label: list.label + ": " + text
            enabled: list.backend !== null || typing.text.trim() !== ""
            onClicked: {
                if (list.backend === null)
                    list.addTyped();
                else if (list.files)
                    list.backend.addFile(list.key, "");
                else
                    list.backend.chooseFolder(list.key);
            }
        }
    }
    TextButton {
        visible: list.builtIn.length > 0
        quiet: true
        text: list.showBuiltIn ? qsTr("Hide the built-in ones") : qsTr("Show the %1 built-in ones").arg(list.builtIn.length)
        onClicked: list.showBuiltIn = !list.showBuiltIn
    }
    Text {
        visible: list.showBuiltIn && list.builtIn.length > 0
        width: parent.width
        text: list.builtIn.join(", ")
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }
}
