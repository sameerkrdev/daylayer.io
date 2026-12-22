// SPDX-License-Identifier: GPL-3.0-or-later
// The bar for finding and replacing in the open text (NOT-007). Ctrl+F opens it and Ctrl+H opens it
// with the line to replace. The view does the work; `chosen` says what to select.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: root

    required property NoteViewBackend view
    required property int start // Of the selection in the text.
    required property int end
    required property bool locked
    required property var menuKey // function(event): bool, for an open menu.
    property bool replacing: false
    property bool matchCase: false
    property bool wholeWord: false
    signal chosen(int start, int end)
    signal closed
    signal replaceWanted(string text)

    function open(words: string, withReplace: bool): void {
        replacing = withReplace;
        visible = true;
        if (words !== "" && !words.includes("\n"))
            query.text = words;
        query.forceActiveFocus();
        query.selectAll();
        search();
    }
    function search(): void {
        view.search(visible ? query.text : "", matchCase, wholeWord);
    }
    function go(back: bool): void {
        const place = view.next(back ? start : end, back);
        if (place.x >= 0)
            chosen(place.x, place.y);
    }
    function replaceOne(): void {
        // The find that is chosen; without one, the next is chosen first.
        if (view.findNumber(start) > 0 && end - start === query.text.length)
            replaceWanted(replacement.text);
        go(false);
    }

    function handleKey(event): bool {
        if (menuKey(event))
            return true;
        const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
        if (event.key === Qt.Key_Escape) {
            closed();
            return true;
        }
        if (enter && replacement.activeFocus) {
            if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier))
                view.replaceAll(replacement.text);
            else
                replaceOne();
            return true;
        }
        if (enter) {
            go((event.modifiers & Qt.ShiftModifier) !== 0);
            return true;
        }
        return false;
    }

    visible: false
    height: lines.implicitHeight + 2 * Tokens.space
    radius: Tokens.radiusControl
    color: Tokens.elevated
    border.color: Tokens.border
    onVisibleChanged: search()
    onMatchCaseChanged: search()
    onWholeWordChanged: search()

    component Field: TextInput {
        id: field

        property string hint

        height: 30
        verticalAlignment: TextInput.AlignVCenter
        leftPadding: Tokens.padSmall
        rightPadding: Tokens.padSmall
        clip: true
        color: Tokens.text
        selectionColor: Tokens.focus
        selectedTextColor: Tokens.surface
        font.pointSize: Tokens.textBody
        activeFocusOnTab: true
        Accessible.role: Accessible.EditableText
        Accessible.name: hint

        Rectangle {
            z: -1
            anchors.fill: parent
            radius: Tokens.radiusControl
            color: Tokens.canvas
            border.color: field.activeFocus ? Tokens.focus : Tokens.border
        }
        Text {
            anchors.fill: parent
            leftPadding: Tokens.padSmall
            verticalAlignment: Text.AlignVCenter
            visible: field.text === ""
            text: field.hint
            color: Tokens.muted
            font: field.font
            Accessible.ignored: true
        }
    }

    Column {
        id: lines

        x: Tokens.space
        y: Tokens.space
        width: parent.width - 2 * x
        spacing: Tokens.space

        Row {
            width: parent.width
            spacing: Tokens.space

            Field {
                id: query

                width: parent.width - buttons.width - parent.spacing
                hint: qsTr("Find")
                onTextChanged: root.search()
                Keys.onPressed: event => {
                    event.accepted = root.handleKey(event);
                }

                Text {
                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    visible: query.text !== ""
                    text: {
                        if (root.view.finds === 0)
                            return qsTr("Not found");
                        const at = root.view.findNumber(root.start);
                        return at > 0 ? qsTr("%1 of %2").arg(at).arg(root.view.finds) : root.view.finds.toString();
                    }
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }
            }
            Row {
                id: buttons

                IconButton {
                    text: "Aa"
                    checked: root.matchCase
                    label: qsTr("Match capital letters")
                    onActivated: root.matchCase = !root.matchCase
                }
                IconButton {
                    text: "[ab]"
                    checked: root.wholeWord
                    label: qsTr("Whole words only")
                    onActivated: root.wholeWord = !root.wholeWord
                }
                IconButton {
                    icon: "back"
                    label: qsTr("Previous (Shift+F3)")
                    onActivated: root.go(true)
                }
                IconButton {
                    icon: "chevron"
                    label: qsTr("Next (F3)")
                    onActivated: root.go(false)
                }
                IconButton {
                    icon: "swap"
                    checked: root.replacing
                    label: qsTr("Replace (Ctrl+H)")
                    onActivated: root.replacing = !root.replacing
                }
                IconButton {
                    icon: "close"
                    label: qsTr("Close (Esc)")
                    onActivated: root.closed()
                }
            }
        }
        Row {
            visible: root.replacing
            width: parent.width
            spacing: Tokens.space

            Field {
                id: replacement

                width: parent.width - replaceButtons.width - parent.spacing
                hint: qsTr("Replace with")
                Keys.onPressed: event => {
                    event.accepted = root.handleKey(event);
                }
            }
            Row {
                id: replaceButtons

                spacing: Tokens.space

                TextButton {
                    enabled: !root.locked && root.view.finds > 0
                    text: qsTr("Replace")
                    onClicked: root.replaceOne()
                }
                TextButton {
                    enabled: !root.locked && root.view.finds > 0
                    text: qsTr("All")
                    label: qsTr("Replace all")
                    onClicked: root.view.replaceAll(replacement.text)
                }
            }
        }
    }
}
