// SPDX-License-Identifier: GPL-3.0-or-later
// The form for a snippet or a quick link (see entry_form.h): its name, its text or address with
// the placeholders coloured, a menu that puts one in, and what else it can have. Ctrl+Enter
// saves, Escape closes; with changes, Escape asks once.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property EntryFormBackend backend
    property string problem
    property bool leaving: false // Escape was pressed once with changes in the form.
    property bool inserting: false
    readonly property var wrong: backend.mistakes(valueBox.text)
    readonly property bool changed: nameBox.text !== backend.entry.name || valueBox.text !== backend.entry.value || keywordBox.text !== backend.entry.keyword || tagsBox.text !== backend.entry.tags || iconBox.text !== backend.entry.icon

    // What the Insert menu offers: {label, text}.
    readonly property var placeholders: [
        {
            label: qsTr("Something to type"),
            text: "{argument name=\"name\"}"
        },
        {
            label: qsTr("Something to type, with a default"),
            text: "{argument name=\"name\" default=\"text\"}"
        },
        {
            label: qsTr("A choice from a list"),
            text: "{argument name=\"tone\" options=\"friendly, formal\"}"
        },
        {
            label: qsTr("The copied text"),
            text: "{clipboard}"
        },
        {
            label: qsTr("The text copied before that"),
            text: "{clipboard offset=1}"
        },
        {
            label: qsTr("The selected text"),
            text: "{selection}"
        },
        {
            label: qsTr("Today's date"),
            text: "{date}"
        },
        {
            label: qsTr("A date in your own format"),
            text: "{date format=\"EEEE d MMMM yyyy\"}"
        },
        {
            label: qsTr("The date in a week"),
            text: "{date offset=\"+1w\"}"
        },
        {
            label: qsTr("The time"),
            text: "{time}"
        },
        {
            label: qsTr("The weekday"),
            text: "{day}"
        },
        {
            label: qsTr("A sum"),
            text: "{calculator 6*7}"
        },
        {
            label: qsTr("Another snippet"),
            text: "{snippet name=\"name\"}"
        },
        {
            label: qsTr("A new UUID"),
            text: "{uuid}"
        }
    ]

    function save() {
        problem = backend.save({
            name: nameBox.text,
            value: valueBox.text,
            keyword: keywordBox.text,
            tags: tagsBox.text,
            icon: iconBox.text
        });
        if (problem === "")
            close();
    }

    function leave() {
        if (inserting)
            inserting = false;
        else if (changed && !leaving)
            leaving = true;
        else
            close();
    }

    title: backend.link ? (backend.isNew ? qsTr("New quick link") : qsTr("Edit quick link")) : (backend.isNew ? qsTr("New snippet") : qsTr("Edit snippet"))
    width: 560
    height: backend.link ? 470 : 560
    minimumWidth: 440
    minimumHeight: 440
    color: Tokens.canvas
    visible: false

    Component.onCompleted: {
        nameBox.text = backend.entry.name;
        valueBox.text = backend.entry.value;
        keywordBox.text = backend.entry.keyword;
        tagsBox.text = backend.entry.tags;
        iconBox.text = backend.entry.icon;
        if (backend.entry.name === "")
            nameBox.startEditing();
        else
            valueBox.startEditing();
    }

    Shortcut {
        sequences: ["Ctrl+Return", "Ctrl+Enter", "Ctrl+S"]
        onActivated: root.save()
    }
    Shortcut {
        sequence: "Escape"
        onActivated: root.leave()
    }

    component Label: Text {
        color: Tokens.muted
        font.pointSize: Tokens.textHint
        font.weight: Font.Medium
    }

    Column {
        id: head

        x: Tokens.padLarge
        y: Tokens.padLarge
        width: parent.width - 2 * x
        spacing: Tokens.space + 2

        Label {
            text: qsTr("Name")
        }
        TextArea {
            id: nameBox

            width: parent.width
            singleLine: true
            tabMoves: true
            label: root.backend.link ? qsTr("Such as Issues") : qsTr("Such as Address")
            onAccepted: valueBox.startEditing()
        }
    }

    Item {
        id: valueHead

        anchors.top: head.bottom
        anchors.topMargin: Tokens.padMedium
        x: Tokens.padLarge
        width: parent.width - 2 * x
        height: insertButton.height

        Label {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 2
            text: root.backend.link ? qsTr("Address") : qsTr("Text")
        }
        TextButton {
            id: insertButton

            anchors.right: parent.right
            height: 26
            icon: "plus"
            text: qsTr("Insert")
            label: qsTr("Insert a placeholder")
            onClicked: root.inserting = !root.inserting
        }
    }
    TextArea {
        id: valueBox

        anchors.top: valueHead.bottom
        anchors.topMargin: Tokens.space + 2
        anchors.bottom: hint.top
        anchors.bottomMargin: Tokens.space + 2
        x: Tokens.padLarge
        width: parent.width - 2 * x
        wraps: true
        tabMoves: true
        label: root.backend.link ? qsTr("https://github.com/{owner}/{repo}/issues") : qsTr("What the snippet types, on as many lines as you need")

        PlaceholderHighlighter {
            target: valueBox.textDocument
            shorthand: root.backend.link
            valid: Tokens.focus
            wrong: Tokens.error
        }
    }
    Text {
        id: hint

        anchors.bottom: more.top
        anchors.bottomMargin: Tokens.padMedium
        x: Tokens.padLarge
        width: parent.width - 2 * x
        text: {
            if (root.wrong.length > 0)
                return qsTr("Not a placeholder Daylayer knows, so it stays as it is: %1").arg(root.wrong.join("  "));
            return root.backend.link ? qsTr("A name in braces, such as {repo}, is a blank you fill in when you open the link. {query} takes everything you type.") : qsTr("What is coloured is filled in when you use the snippet.");
        }
        color: root.wrong.length > 0 ? Tokens.error : Tokens.muted
        font.pointSize: Tokens.textHint
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
        textFormat: Text.PlainText
    }

    Row {
        id: more

        readonly property real column: (width - spacing) / 2

        anchors.bottom: foot.top
        anchors.bottomMargin: Tokens.padMedium
        x: Tokens.padLarge
        width: parent.width - 2 * x
        spacing: Tokens.padMedium

        Column {
            visible: !root.backend.link
            width: more.column
            spacing: Tokens.space + 2

            Label {
                text: qsTr("Keyword")
            }
            TextArea {
                id: keywordBox

                width: parent.width
                singleLine: true
                tabMoves: true
                label: qsTr("Such as ;addr")
                onAccepted: tagsBox.startEditing()
            }
        }
        Column {
            visible: root.backend.link
            width: more.column
            spacing: Tokens.space + 2

            Label {
                text: qsTr("Icon")
            }
            TextArea {
                id: iconBox

                width: parent.width
                height: tagsBox.height // An emoji's line is lower.
                singleLine: true
                tabMoves: true
                label: qsTr("An emoji or a letter")
                onAccepted: tagsBox.startEditing()
            }
        }
        Column {
            width: more.column
            spacing: Tokens.space + 2

            Label {
                text: qsTr("Tags")
            }
            TextArea {
                id: tagsBox

                width: parent.width
                singleLine: true
                tabMoves: true
                label: qsTr("Such as work, home")
                onAccepted: root.save()
            }
        }
    }

    Item {
        id: foot

        anchors.bottom: parent.bottom
        anchors.bottomMargin: Tokens.padLarge
        x: Tokens.padLarge
        width: parent.width - 2 * x
        height: 30

        Text {
            anchors.verticalCenter: parent.verticalCenter
            width: buttons.x - Tokens.padMedium
            text: root.leaving ? qsTr("Press Escape again to close without saving.") : root.problem
            color: Tokens.error
            font.pointSize: Tokens.textHint
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            textFormat: Text.PlainText
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        Row {
            id: buttons

            anchors.right: parent.right
            spacing: Tokens.padSmall

            TextButton {
                text: qsTr("Cancel")
                onClicked: root.close()
            }
            TextButton {
                primary: true
                text: qsTr("Save")
                onClicked: root.save()
            }
        }
    }

    // The Insert menu, under its button.
    MouseArea {
        visible: root.inserting
        anchors.fill: parent
        onClicked: root.inserting = false
    }
    Rectangle {
        id: menu

        visible: root.inserting
        y: valueHead.y + valueHead.height + Tokens.space
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padLarge
        width: Math.min(400, parent.width - 2 * Tokens.padLarge)
        height: Math.min(choices.contentHeight + 2 * Tokens.padSmall, root.height - y - Tokens.padLarge)
        radius: Tokens.radiusCard
        color: Tokens.surface
        border.color: Tokens.border
        onVisibleChanged: if (visible) {
            choices.currentIndex = 0;
            choices.forceActiveFocus();
        }

        ListView {
            id: choices

            function take(): void {
                root.inserting = false;
                valueBox.insert(root.placeholders[currentIndex].text);
            }

            anchors.fill: parent
            anchors.margins: Tokens.padSmall
            clip: true
            model: root.placeholders
            highlightMoveDuration: 0
            boundsBehavior: Flickable.StopAtBounds
            Accessible.role: Accessible.PopupMenu
            Accessible.name: qsTr("Insert a placeholder")
            Keys.onReturnPressed: take()
            Keys.onEnterPressed: take()

            delegate: Rectangle {
                id: choice

                required property var modelData
                required property int index

                width: ListView.view.width
                height: 32
                radius: Tokens.radiusControl
                color: ListView.isCurrentItem ? Tokens.selected : "transparent"
                Accessible.role: Accessible.MenuItem
                Accessible.name: modelData.label

                Text {
                    id: choiceLabel

                    x: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    text: choice.modelData.label
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                }
                Text {
                    anchors.left: choiceLabel.right
                    anchors.right: parent.right
                    anchors.margins: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    horizontalAlignment: Text.AlignRight
                    text: choice.modelData.text
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onPositionChanged: choices.currentIndex = choice.index
                    onClicked: choices.take()
                }
            }
        }
    }
}
