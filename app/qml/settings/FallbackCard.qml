// SPDX-License-Identifier: GPL-3.0-or-later
// The commands that take what was typed when nothing fits it, in their order: moved with the arrows,
// taken out with the minus, and added again from the list.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: card

    required property var launcher
    property var uses: []
    readonly property var offered: uses.filter(use => use.offered)

    function refresh(): void {
        uses = launcher.fallbackUses();
    }

    spacing: Tokens.padMedium
    Component.onCompleted: refresh()

    Item {
        width: parent.width
        height: Math.max(words.implicitHeight, adding.height)

        Column {
            id: words

            width: adding.x - Tokens.padMedium

            SectionHeader {
                text: qsTr("Fallback commands")
            }
            Text {
                width: parent.width
                text: qsTr("They take what you typed when nothing fits it.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
        }
        PickList {
            id: adding

            visible: options.length > 0
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            quiet: false
            title: qsTr("Add a fallback command")
            text: qsTr("Add")
            options: card.uses.filter(use => !use.offered).map(use => ({
                        value: use.key,
                        label: use.title
                    }))
            onChosen: key => {
                card.launcher.offerUse(key, true);
                card.refresh();
            }
        }
    }
    Card {
        visible: card.offered.length > 0
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.space

            Repeater {
                model: card.offered

                Item {
                    id: row

                    required property var modelData
                    required property int index

                    width: parent.width
                    height: 34

                    PaletteIcon {
                        id: rowIcon

                        anchors.verticalCenter: parent.verticalCenter
                        width: 20
                        height: 20
                        source: row.modelData.icon
                    }
                    Text {
                        x: rowIcon.width + Tokens.padMedium
                        width: buttons.x - x - Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        text: row.modelData.title
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                    }
                    Row {
                        id: buttons

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter

                        IconButton {
                            icon: "forward"
                            label: qsTr("Move %1 up").arg(row.modelData.title)
                            enabled: row.index > 0
                            onActivated: {
                                card.launcher.moveUse(row.modelData.key, card.offered[row.index - 1].key);
                                card.refresh();
                            }
                        }
                        IconButton {
                            icon: "backward"
                            label: qsTr("Move %1 down").arg(row.modelData.title)
                            enabled: row.index < card.offered.length - 1
                            onActivated: {
                                card.launcher.moveUse(row.modelData.key, card.offered[row.index + 1].key);
                                card.refresh();
                            }
                        }
                        IconButton {
                            icon: "minus"
                            label: qsTr("Take %1 out").arg(row.modelData.title)
                            onActivated: {
                                card.launcher.offerUse(row.modelData.key, false);
                                card.refresh();
                            }
                        }
                    }
                }
            }
        }
    }
}
