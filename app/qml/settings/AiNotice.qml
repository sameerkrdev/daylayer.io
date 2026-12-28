// SPDX-License-Identifier: GPL-3.0-or-later
// What the AI's backend or its tools said last, on a page of theirs.
import QtQuick
import Daylayer

Text {
    id: notice

    required property var source // An AiBackend or an AiToolsBackend.

    width: parent?.width ?? 0
    visible: text !== ""
    textFormat: Text.PlainText
    wrapMode: Text.Wrap
    color: Tokens.muted
    font.pointSize: Tokens.textHint
    Accessible.role: Accessible.AlertMessage
    Accessible.name: text

    Connections {
        function onMessage(text) {
            notice.text = text;
        }

        target: notice.source
    }
}
