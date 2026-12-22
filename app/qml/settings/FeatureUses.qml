// SPDX-License-Identifier: GPL-3.0-or-later
// How to use one feature: what to type and what you get, with a Try button where the palette can
// take the example (it types it in; nothing runs until you press Enter), then the tips.
// `entry` is an ExtensionCatalog entry. The feature pages and the guide both show it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: uses

    required property var entry
    required property SettingsBackend backend

    width: parent ? parent.width : 0

    Column {
        width: parent.width
        spacing: Tokens.padMedium

        Repeater {
            model: uses.entry.uses

            Item {
                id: use

                required property var modelData
                readonly property string tryText: modelData[2] ?? ""
                readonly property real typedWidth: Math.min(260, width * 0.4)

                width: parent.width
                height: Math.max(typed.implicitHeight, meaning.implicitHeight, tryButton.visible ? tryButton.height : 0)

                Text {
                    id: typed

                    width: use.typedWidth
                    text: use.modelData[0]
                    color: Tokens.focus
                    wrapMode: Text.WordWrap
                    font.pointSize: Tokens.textBody
                    font.family: "monospace"
                }
                Text {
                    id: meaning

                    x: use.typedWidth + Tokens.padMedium
                    width: parent.width - x - (tryButton.visible ? tryButton.width + Tokens.padMedium : 0)
                    text: use.modelData[1]
                    color: Tokens.text
                    wrapMode: Text.WordWrap
                    font.pointSize: Tokens.textBody
                }
                TextButton {
                    id: tryButton

                    visible: use.tryText !== "" && Preferences[uses.entry.setting]
                    anchors.right: parent.right
                    text: qsTr("Try it")
                    label: qsTr("Try %1 in the palette").arg(use.modelData[0])
                    onClicked: uses.backend.tryInPalette(use.tryText)
                }
            }
        }
        Repeater {
            model: uses.entry.tips

            Text {
                required property string modelData

                width: parent.width
                text: "•  " + modelData
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
        }
    }
}
