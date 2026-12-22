// SPDX-License-Identifier: GPL-3.0-or-later
// Which tools and MCP servers one chat may use (AI-192). It only takes away: what is off in the
// settings is not here, and what asks there asks here too.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Panel {
    id: panel

    required property AiBackend backend
    property string chatId
    property var chat: ({}) // As AiBackend.chat() gives it.

    Column {
        spacing: Tokens.padSmall

        Row {
            spacing: Tokens.padSmall

            Toggle {
                anchors.verticalCenter: parent.verticalCenter
                checked: panel.chat.tools === true
                label: qsTr("Tools in this chat")
                onToggled: value => panel.backend.setChatTools(panel.chatId, value)
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Tools in this chat")
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
        }
        Text {
            visible: panel.backend.tools.groups.length === 0
            text: qsTr("No tool is on. They are in Daylayer's settings, AI answers.")
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        Flow {
            visible: panel.chat.tools === true && panel.backend.tools.groups.length > 0
            width: 340
            spacing: Tokens.space

            Repeater {
                model: panel.backend.tools.groups

                IconButton {
                    required property var modelData
                    readonly property bool used: !(panel.chat.toolsOff ?? []).includes(modelData.group)

                    text: modelData.name
                    label: (used ? qsTr("%1: this chat may use it") : qsTr("%1: this chat may not use it")).arg(modelData.name)
                    bordered: true
                    checked: used
                    onActivated: panel.backend.setChatGroup(panel.chatId, modelData.group, !used)
                }
            }
        }
    }
}
