// SPDX-License-Identifier: GPL-3.0-or-later
// A bordered text box, one line or several (scrolls when the text is longer than the box). The
// owner keeps the text: set `text`, and edited() reports what the user typed. In one line,
// Enter reports accepted(). In a form, `tabMoves` makes Tab go to the next box. With `emoji`, ":"
// and two letters list emoji: for prose, not for code or queries. `placeholders`, [{label, text}], are
// listed for "{".
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: area

    property alias text: input.text
    property string label // Accessible name, also shown as a hint while the box is empty.
    property bool singleLine: false
    property bool wraps: false // For prose; otherwise long lines scroll.
    property bool monospace: false // Read once, when the box is made.
    property bool tabMoves: false
    property bool emoji: false
    property var placeholders: []
    readonly property alias textDocument: input.textDocument
    readonly property alias editing: input.activeFocus
    signal edited(string text)
    signal accepted

    // Gives it the keyboard, with everything selected.
    function edit() {
        input.forceActiveFocus();
        input.selectAll();
    }
    // Puts `words` in place of the selection and goes on typing after them.
    function insert(words: string): void {
        input.remove(input.selectionStart, input.selectionEnd);
        input.insert(input.cursorPosition, words);
        input.forceActiveFocus();
    }
    // Puts what was copied in place of everything.
    function pasteOver(): void {
        input.forceActiveFocus();
        input.selectAll();
        input.paste();
    }
    function selectAll(): void {
        input.selectAll();
    }
    function startEditing(): void {
        input.forceActiveFocus();
    }

    implicitWidth: 240
    implicitHeight: singleLine ? input.contentHeight + 2 * Tokens.padSmall : 180
    radius: Tokens.radiusControl
    color: Tokens.canvas
    border.color: input.activeFocus ? Tokens.focus : Tokens.border
    border.width: input.activeFocus ? Tokens.focusWidth : 1

    // A window's own Escape waits while the emoji are listed.
    Keys.onShortcutOverride: event => event.accepted = event.key === Qt.Key_Escape && (emojiMenu.item as EmojiMenu)?.visible === true

    Loader {
        id: emojiMenu

        readonly property TextEdit box: input

        active: area.emoji || area.placeholders.length > 0
        sourceComponent: EmojiMenu {
            input: emojiMenu.box
            emoji: area.emoji
            placeholders: area.placeholders
        }
    }
    TextMetrics {
        id: space

        font: input.font
        text: " "
    }

    Flickable {
        id: flick

        anchors.fill: parent
        anchors.margins: Tokens.padSmall
        contentWidth: area.wraps ? width : input.contentWidth
        contentHeight: input.contentHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        // Keeps the cursor in view while typing.
        function follow(r) {
            if (contentX >= r.x)
                contentX = r.x;
            else if (contentX + width <= r.x + r.width)
                contentX = r.x + r.width - width;
            if (contentY >= r.y)
                contentY = r.y;
            else if (contentY + height <= r.y + r.height)
                contentY = r.y + r.height - height;
        }

        TextEdit {
            id: input

            width: area.wraps ? flick.width : Math.max(flick.width, contentWidth)
            height: Math.max(flick.height, contentHeight)
            color: Tokens.text
            selectionColor: Tokens.focus
            selectedTextColor: Tokens.surface
            selectByMouse: true
            persistentSelection: true
            wrapMode: area.wraps ? TextEdit.Wrap : TextEdit.NoWrap
            activeFocusOnTab: area.tabMoves
            Keys.forwardTo: emojiMenu.item ? [emojiMenu.item] : []
            Keys.onTabPressed: event => {
                event.accepted = area.tabMoves;
                if (area.tabMoves)
                    nextItemInFocusChain(true).forceActiveFocus(Qt.TabFocusReason);
            }
            Keys.onBacktabPressed: event => {
                event.accepted = area.tabMoves;
                if (area.tabMoves)
                    nextItemInFocusChain(false).forceActiveFocus(Qt.BacktabFocusReason);
            }
            font.pointSize: Tokens.textBody
            tabStopDistance: 4 * space.advanceWidth
            Accessible.role: Accessible.EditableText
            Accessible.name: area.label
            Keys.onReturnPressed: event => {
                event.accepted = area.singleLine;
                if (area.singleLine)
                    area.accepted();
            }
            Keys.onEnterPressed: event => {
                event.accepted = area.singleLine;
                if (area.singleLine)
                    area.accepted();
            }
            onTextChanged: if (activeFocus)
                area.edited(text)
            onCursorRectangleChanged: flick.follow(cursorRectangle)
            Component.onCompleted: if (area.monospace)
                font.family = "monospace"

            Text {
                visible: input.length === 0 && !input.activeFocus
                text: area.label
                textFormat: Text.PlainText
                color: Tokens.muted
                font: input.font
            }
        }
    }
}
