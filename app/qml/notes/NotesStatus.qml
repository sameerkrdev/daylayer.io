// SPDX-License-Identifier: GPL-3.0-or-later
// The line at the foot of the notes window: what happened or where the cursor is, the tasks, a
// mistake in JSON, the text's size, line ends, encoding and type. The small window shows the first
// and the menu only.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: root

    required property NotesBackend backend
    required property bool compact
    readonly property NoteViewBackend view: backend.view
    readonly property bool isPage: ["page", "tasks", "markdown"].includes(backend.kind)
    signal placeWanted(int position)
    signal typeWanted
    signal zoomWanted
    signal actionsWanted
    signal lineWanted

    height: compact ? 52 : 40

    // A word at the foot that does something.
    component Word: Rectangle {
        id: word

        property string text
        property string label: text
        property bool alarm: false
        property bool checked: false
        signal activated

        anchors.verticalCenter: parent ? parent.verticalCenter : undefined
        width: wordText.implicitWidth + 2 * Tokens.padSmall
        height: 26
        radius: 8
        color: checked ? Tokens.selected : (wordMouse.containsMouse ? Tokens.elevated : "transparent")
        border.color: activeFocus ? Tokens.focus : "transparent"
        border.width: activeFocus ? Tokens.focusWidth : 0
        activeFocusOnTab: visible
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.checked: checked
        Accessible.onPressAction: activated()
        Keys.onSpacePressed: activated()
        Keys.onReturnPressed: activated()

        Text {
            id: wordText

            anchors.centerIn: parent
            text: word.text
            textFormat: Text.PlainText
            color: word.alarm ? Tokens.error : Tokens.muted
            font.pointSize: Tokens.textHint
        }
        MouseArea {
            id: wordMouse

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: word.activated()
        }
    }

    Text {
        id: facts

        x: Tokens.padLarge
        anchors.verticalCenter: parent.verticalCenter
        width: Math.max(0, side.x - x - Tokens.padSmall)
        text: {
            if (root.backend.message !== "")
                return root.backend.message;
            const parts = [];
            if (!root.compact)
                parts.push(qsTr("Line %1, column %2").arg(root.view.line).arg(root.view.column));
            if (root.view.chosen > 0)
                parts.push(qsTr("%1 chosen").arg(root.view.chosen));
            parts.push(root.view.words === 1 ? qsTr("1 word") : qsTr("%1 words").arg(root.view.words));
            parts.push(root.view.characters === 1 ? qsTr("1 character") : qsTr("%1 characters").arg(root.view.characters));
            return parts.join("  ·  ");
        }
        textFormat: Text.PlainText
        color: root.backend.message !== "" ? Tokens.text : Tokens.muted
        font.pointSize: Tokens.textHint
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
        Accessible.role: Accessible.StaticText
        Accessible.name: text

        MouseArea {
            anchors.fill: parent
            enabled: !root.compact && root.backend.message === ""
            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: root.lineWanted()
        }
    }
    Row {
        id: side

        anchors.right: parent.right
        anchors.rightMargin: Tokens.padSmall
        height: parent.height

        Word {
            visible: root.view.mistake !== ""
            text: root.view.mistake
            alarm: true
            onActivated: root.placeWanted(root.view.mistakeAt)
        }
        Word {
            visible: root.backend.kind === "json" && root.view.mistake === "" && !root.compact
            text: qsTr("No mistakes")
            onActivated: root.typeWanted()
        }
        Word {
            visible: root.view.tasks > 0
            text: qsTr("%1 of %2 done").arg(root.view.tasksDone).arg(root.view.tasks)
            onActivated: root.placeWanted(-1)
        }
        Repeater {
            model: root.backend.kind === "tasks" ? [
                {
                    id: "all",
                    title: qsTr("All")
                },
                {
                    id: "open",
                    title: qsTr("Open")
                },
                {
                    id: "done",
                    title: qsTr("Done")
                }
            ] : []

            Word {
                required property var modelData

                text: modelData.title
                label: qsTr("Show tasks: %1").arg(text)
                checked: root.view.filter === modelData.id
                onActivated: root.view.filter = modelData.id
            }
        }
        Word {
            visible: !root.compact
            text: Preferences.notesZoom + " %"
            label: qsTr("Text size %1. Back to normal").arg(text)
            onActivated: root.zoomWanted()
        }
        Word {
            visible: !root.compact && !root.isPage
            text: root.backend.lineEnds
            label: qsTr("Line ends: %1").arg(text)
            onActivated: root.actionsWanted()
        }
        Word {
            visible: !root.compact
            text: root.backend.encoding
            label: qsTr("Encoding: %1").arg(text)
            onActivated: root.actionsWanted()
        }
        Word {
            visible: !root.compact
            text: ({
                    page: qsTr("Page"),
                    tasks: qsTr("To-do"),
                    markdown: qsTr("Markdown"),
                    plain: qsTr("Plain text"),
                    json: "JSON"
                })[root.backend.kind] ?? root.backend.language
            label: qsTr("Type: %1. Turn into another").arg(text)
            onActivated: root.typeWanted()
        }
        FooterAction {
            quiet: true
            text: qsTr("Actions")
            keys: "Ctrl+K"
            onActivated: root.actionsWanted()
        }
    }
}
