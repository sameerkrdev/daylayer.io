// SPDX-License-Identifier: GPL-3.0-or-later
// A bordered text box, one line or several (scrolls when the text is longer than the box). The
// owner keeps the text: set `text`, and edited() reports what the user typed. In one line,
// Enter reports accepted().
import QtQuick
import Daylayer

Rectangle {
    id: area

    property alias text: input.text
    property string label // Accessible name, also shown as a hint while the box is empty.
    property bool singleLine: false
    property bool monospace: false // Read once, when the box is made.
    signal edited(string text)
    signal accepted

    implicitWidth: 240
    implicitHeight: singleLine ? input.contentHeight + 2 * Tokens.padSmall : 180
    radius: Tokens.radiusControl
    color: Tokens.canvas
    border.color: input.activeFocus ? Tokens.focus : Tokens.border
    border.width: input.activeFocus ? Tokens.focusWidth : 1

    TextMetrics {
        id: space

        font: input.font
        text: " "
    }

    Flickable {
        id: flick

        anchors.fill: parent
        anchors.margins: Tokens.padSmall
        contentWidth: input.contentWidth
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

            width: Math.max(flick.width, contentWidth)
            height: Math.max(flick.height, contentHeight)
            color: Tokens.text
            selectionColor: Tokens.focus
            selectedTextColor: Tokens.surface
            selectByMouse: true
            persistentSelection: true
            wrapMode: TextEdit.NoWrap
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
                color: Tokens.muted
                font: input.font
            }
        }
    }
}
