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
    property bool folds: false // Three examples first.
    property bool all: !folds

    width: parent ? parent.width : 0
    onEntryChanged: all = !folds

    // "Selected text, then Ctrl+T" as words and shortcuts: [{words} or {keys}], word by word, so
    // that a long one can go on in the next line.
    function piecesOf(text: string): var {
        const keys = /((?:(?:Ctrl|Alt|Shift|Super|Meta)\+)+(?:[A-Za-z]+|[^\s,.;)])|\bF\d{1,2}\b|^\/$)/;
        const pieces = [];
        text.split(keys).forEach((part, i) => {
            if (i % 2 === 1)
                pieces.push({
                    keys: part
                });
            else
                (part.match(/\S+/g) || []).forEach(word => pieces.push({
                        words: word
                    }));
        });
        return pieces;
    }

    Column {
        width: parent.width
        spacing: 0

        Repeater {
            model: uses.all ? uses.entry.uses : uses.entry.uses.slice(0, 3)

            Item {
                id: use

                required property var modelData
                required property int index
                readonly property string tryText: modelData[2] ?? ""
                readonly property real titleWidth: Math.min(280, width * 0.4)

                width: parent.width
                height: Math.max(title.implicitHeight, meaning.implicitHeight, 28) + 2 * Tokens.padSmall

                Divider {
                    visible: use.index > 0
                }
                Flow {
                    id: title

                    width: use.titleWidth
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4
                    Accessible.role: Accessible.StaticText
                    Accessible.name: use.modelData[0]

                    Repeater {
                        model: uses.piecesOf(use.modelData[0])

                        Item {
                            id: piece

                            required property var modelData
                            readonly property bool isKeys: modelData.keys !== undefined

                            width: isKeys ? caps.width : word.implicitWidth
                            height: 22

                            Text {
                                id: word

                                visible: !piece.isKeys
                                width: Math.min(implicitWidth, use.titleWidth)
                                anchors.verticalCenter: parent.verticalCenter
                                text: piece.modelData.words ?? ""
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                color: Tokens.text
                                font.pointSize: Tokens.textBody
                                font.weight: Font.Medium
                                Accessible.ignored: true
                            }
                            KeyCombo {
                                id: caps

                                visible: piece.isKeys
                                anchors.verticalCenter: parent.verticalCenter
                                trigger: piece.modelData.keys ?? ""
                                capHeight: 22
                                Accessible.ignored: true
                            }
                        }
                    }
                }
                Text {
                    id: meaning

                    x: use.titleWidth + Tokens.padLarge
                    width: parent.width - x - (tryButton.visible ? tryButton.width + Tokens.padMedium : 0)
                    anchors.verticalCenter: parent.verticalCenter
                    text: use.modelData[1]
                    color: Tokens.muted
                    wrapMode: Text.WordWrap
                    font.pointSize: Tokens.textBody
                }
                TextButton {
                    id: tryButton

                    visible: use.tryText !== "" && Preferences[uses.entry.setting]
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Try it")
                    label: qsTr("Try %1 in the palette").arg(use.modelData[0])
                    onClicked: uses.backend.tryInPalette(use.tryText)
                }
            }
        }
        TextButton {
            visible: !uses.all && uses.entry.uses.length > 3
            text: qsTr("Show all %1").arg(uses.entry.uses.length)
            onClicked: uses.all = true
        }
        Item {
            visible: uses.entry.tips?.length > 0
            width: 1
            height: Tokens.padSmall
        }
        Repeater {
            model: uses.entry.tips

            Text {
                required property string modelData

                width: parent.width
                topPadding: Tokens.space
                text: "•  " + modelData
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
        }
    }
}
