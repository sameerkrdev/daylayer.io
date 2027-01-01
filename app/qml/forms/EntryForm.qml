// SPDX-License-Identifier: GPL-3.0-or-later
// The form for a snippet or a quick link (see entry_form.h). A snippet has its text on the left,
// and its name, icon, keyword and tags on the right; a link has one column. "{" or a button puts a
// placeholder in. Ctrl+Enter saves, Escape closes; with changes, Escape asks once.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer
import "../controls/iconPaths.js" as Lines

Window {
    id: root

    required property EntryFormBackend backend
    property string problem
    property bool leaving: false // Escape was pressed once with changes in the form.
    property bool inserting: false
    property string icon // "icon:" and a name, a letter or emoji, or empty.
    property string app
    property var tags: []
    readonly property bool link: backend.link
    readonly property var wrong: backend.mistakes(valueBox.text)
    readonly property bool changed: nameBox.text !== backend.entry.name || valueBox.text !== backend.entry.value || keywordBox.text !== backend.entry.keyword || tags.join() !== backend.entry.tags.join() || icon !== backend.entry.icon || app !== backend.entry.app
    // The icons by name, and a letter or emoji that is in use already.
    readonly property var icons: [
        {
            value: "",
            label: link ? qsTr("The website's icon") : qsTr("Default icon")
        }
    ].concat(icon !== "" && !icon.startsWith("icon:") ? [
        {
            value: icon,
            label: icon
        }
    ] : [], Object.keys(Lines.paths).map(name => ({
                value: "icon:" + name,
                label: name.replace(/([A-Z])/g, " $1").toLowerCase(),
                icon: "icon:" + name
            })))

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
            tags,
            icon,
            app
        });
        if (problem === "")
            close();
        else if (nameBox.text.trim() === "")
            nameBox.startEditing();
    }

    function leave() {
        if (inserting)
            inserting = false;
        else if (changed && !leaving)
            leaving = true;
        else
            close();
    }

    title: link ? (backend.isNew ? qsTr("New quick link") : qsTr("Edit quick link")) : (backend.isNew ? qsTr("New snippet") : qsTr("Edit snippet"))
    width: 780
    height: 500
    minimumWidth: 600
    minimumHeight: 420
    color: Tokens.surface
    visible: false

    Component.onCompleted: {
        nameBox.text = backend.entry.name;
        valueBox.text = backend.entry.value;
        keywordBox.text = backend.entry.keyword;
        tags = backend.entry.tags;
        icon = backend.entry.icon;
        app = backend.entry.app;
        if (valueBox.text !== "")
            nameBox.edit();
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
    Connections {
        function onFolderChosen(folder) {
            valueBox.text = folder.toString();
            if (nameBox.text === "")
                nameBox.text = decodeURIComponent(valueBox.text.replace(/\/+$/, "").split("/").pop());
        }

        target: root.backend
    }

    // A label over its field, or for a link at its left.
    component Field: Item {
        id: field

        property string label
        default property alias content: holder.data

        width: parent?.width ?? 0
        implicitHeight: holder.y + holder.childrenRect.height

        Text {
            x: root.link ? -width - Tokens.padMedium : 0
            y: root.link ? Tokens.padSmall : 0
            text: field.label
            color: Tokens.muted
            font.pointSize: Tokens.textHint
            font.weight: Font.Medium
        }
        Item {
            id: holder

            y: root.link ? 0 : 24
            width: parent.width
            height: childrenRect.height
        }
    }

    Item {
        id: body

        anchors.fill: parent
        anchors.margins: Tokens.padLarge
        anchors.bottomMargin: foot.height + Tokens.padMedium

        Item {
            id: value

            x: root.link ? Math.round(parent.width * 0.26) : 0
            width: Math.round(parent.width * (root.link ? 0.52 : 0.47))
            height: root.link ? 130 : parent.height

            Text {
                id: valueLabel

                x: root.link ? -width - Tokens.padMedium : 0
                y: root.link ? Tokens.padSmall : 0
                text: root.link ? qsTr("Link") : qsTr("Snippet")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
                font.weight: Font.Medium
            }
            TextArea {
                id: valueBox

                emoji: !root.link
                placeholders: root.placeholders
                y: root.link ? 0 : 24
                width: parent.width
                height: tools.y - y - Tokens.space
                wraps: true
                tabMoves: true
                label: root.link ? qsTr("https://github.com/{owner}/{repo}/issues") : qsTr("What the snippet types, on as many lines as you need")

                PlaceholderHighlighter {
                    target: valueBox.textDocument
                    shorthand: root.link
                    valid: Tokens.focus
                    wrong: Tokens.error
                }
            }
            Row {
                id: tools

                anchors.bottom: hint.top
                anchors.bottomMargin: Tokens.space
                spacing: Tokens.padSmall

                TextButton {
                    height: 26
                    activeFocusOnTab: false // Typing { does the same, and Tab goes to the name.
                    icon: "plus"
                    text: qsTr("Placeholder")
                    label: qsTr("Insert a placeholder")
                    onClicked: root.inserting = !root.inserting
                }
                TextButton {
                    visible: root.link
                    height: 26
                    icon: "folder"
                    text: qsTr("Folder")
                    label: qsTr("Choose a folder to open")
                    onClicked: root.backend.chooseFolder()
                }
            }
            Text {
                id: hint

                anchors.bottom: parent.bottom
                width: parent.width
                height: 2 * Math.ceil(hintLine.height) + 4 // The lines of a Text are a little higher.
                text: {
                    if (root.wrong.length > 0)
                        return qsTr("Not a placeholder Daylayer knows, so it stays as it is: %1").arg(root.wrong.join("  "));
                    return root.link ? qsTr("A name in braces, such as {repo}, is a blank you fill in when you open the link. {query} takes everything you type.") : qsTr("Type { for what is filled in when you use it, such as the copied text or today's date.");
                }
                color: root.wrong.length > 0 ? Tokens.error : Tokens.muted
                font.pointSize: Tokens.textHint
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                textFormat: Text.PlainText

                TextMetrics {
                    id: hintLine

                    font: hint.font
                    text: "Ag"
                }
            }
        }

        Column {
            x: root.link ? value.x : value.width + Tokens.padLarge
            y: root.link ? value.height + Tokens.padMedium : 0
            width: root.link ? value.width : parent.width - x
            spacing: Tokens.padMedium

            Field {
                label: qsTr("Name and icon")

                TextArea {
                    id: nameBox

                    emoji: true
                    width: parent.width - iconList.width - Tokens.padSmall
                    singleLine: true
                    tabMoves: true
                    label: root.link ? qsTr("Such as Issues") : qsTr("Such as Address")
                    onAccepted: root.save()
                }
                PickList {
                    id: iconList

                    anchors.right: parent.right
                    width: 56
                    height: nameBox.height
                    quiet: false
                    title: qsTr("Icon")
                    text: ""
                    creates: qsTr("Use the letter or emoji %1")
                    options: root.icons
                    current: root.icon
                    onChosen: value => root.icon = value.startsWith("icon:") ? value : Array.from(value).slice(0, 2).join("")

                    PaletteIcon {
                        x: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        width: 18
                        height: 18
                        source: root.icon === "" ? (root.link ? "icon:link" : "icon:text") : (root.icon.startsWith("icon:") ? root.icon : "text:" + root.icon)
                        iconColor: Tokens.text
                    }
                }
            }
            Field {
                visible: !root.link
                label: qsTr("Keyword")

                TextArea {
                    id: keywordBox

                    width: parent.width
                    singleLine: true
                    tabMoves: true
                    label: qsTr("Such as ;addr")
                    onAccepted: root.save()
                }
            }
            Field {
                visible: root.link
                label: qsTr("Open with")

                PickList {
                    quiet: false
                    title: qsTr("Open with")
                    options: root.link ? root.backend.apps : []
                    current: root.app
                    onChosen: value => root.app = value
                }
            }
            Field {
                label: qsTr("Tags")

                TagField {
                    width: parent.width
                    label: qsTr("Tags")
                    tags: root.tags
                    known: root.backend.tags
                    onEdited: tags => root.tags = tags
                }
            }
        }
    }

    // The foot, as the palette's: what is wrong at the left, saving at the right.
    Item {
        id: foot

        anchors.bottom: parent.bottom
        width: parent.width
        height: 52

        Text {
            x: Tokens.padLarge
            anchors.verticalCenter: parent.verticalCenter
            width: buttons.x - x - Tokens.padMedium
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
        Pill {
            id: buttons

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            width: buttonRow.implicitWidth + 2 * Tokens.space

            Row {
                id: buttonRow

                anchors.centerIn: parent
                spacing: Tokens.space

                FooterAction {
                    text: qsTr("Cancel")
                    quiet: true
                    keys: "Esc"
                    onActivated: root.close()
                }
                FooterAction {
                    text: root.link ? qsTr("Save quick link") : qsTr("Save snippet")
                    keys: "Ctrl+↵"
                    onActivated: root.save()
                }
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
        x: body.x + value.x
        y: body.y + (root.link ? value.height - hint.height : Tokens.padLarge)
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

            ScrollThumb {}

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
