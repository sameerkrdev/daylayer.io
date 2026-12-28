// SPDX-License-Identifier: GPL-3.0-or-later
// The user's own sites to search with "!": a list, and a form to add one.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property SettingsBackend backend
    property string kind: "parameter"
    property string problem: ""

    function add() {
        problem = backend.addSite(keyBox.text, addressBox.text, kind, parameterBox.text);
        if (problem === "") {
            keyBox.text = "";
            addressBox.text = "";
        }
    }

    Column {
        width: parent.width
        spacing: Tokens.padMedium

        Text {
            width: parent.width
            text: qsTr("Type “!yt lofi” in the palette to search YouTube, or “!” to see all sites. Add your own here; one with the same letters comes first.")
            color: Tokens.muted
            wrapMode: Text.WordWrap
            font.pointSize: Tokens.textHint
        }
        Repeater {
            model: card.backend.sites

            Item {
                id: site

                required property var modelData

                width: parent.width
                height: 30

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 100
                    text: "!" + site.modelData.key
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: Font.DemiBold
                }
                Text {
                    x: 108
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - x - 40
                    text: site.modelData.link
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                IconButton {
                    anchors.right: parent.right
                    icon: "trash"
                    label: qsTr("Remove !%1").arg(site.modelData.key)
                    onActivated: card.backend.removeSite(site.modelData.key)
                }
            }
        }
        Divider {
            visible: card.backend.sites.length > 0
        }
        Row {
            width: parent.width
            spacing: Tokens.padSmall

            TextArea {
                id: keyBox

                implicitWidth: 100
                singleLine: true
                label: qsTr("Letters")
            }
            TextArea {
                id: addressBox

                implicitWidth: parent.width - keyBox.width - addButton.width - 2 * parent.spacing
                singleLine: true
                label: qsTr("Address, such as https://example.com/search")
            }
            TextButton {
                id: addButton

                anchors.verticalCenter: parent.verticalCenter
                icon: "plus"
                text: qsTr("Add")
                onClicked: card.add()
            }
        }
        SettingRow {
            title: qsTr("How the site takes your words")
            description: card.kind === "parameter" ? qsTr("The address, then ?%1=your words").arg(parameterBox.text || "q") : card.kind === "path" ? qsTr("The address, then /your words") : qsTr("For sites without a search: your search engine looks only there")

            Row {
                spacing: Tokens.padSmall

                TextArea {
                    id: parameterBox

                    visible: card.kind === "parameter"
                    implicitWidth: 80
                    singleLine: true
                    label: qsTr("Name")
                    text: "q"
                }
                PickList {
                    title: qsTr("How the site takes your words")
                    anchors.verticalCenter: parent.verticalCenter
                    width: 280
                    options: [
                        {
                            value: "parameter",
                            label: qsTr("Parameter")
                        },
                        {
                            value: "path",
                            label: qsTr("Path")
                        },
                        {
                            value: "within",
                            label: qsTr("No search")
                        }
                    ]
                    current: card.kind
                    onChosen: value => card.kind = value
                }
            }
        }
        Text {
            width: parent.width
            text: card.problem !== "" ? card.problem : qsTr("Or put {query} in the address where your words go: https://example.com/find/{query}/all")
            color: card.problem !== "" ? Tokens.error : Tokens.muted
            wrapMode: Text.WordWrap
            font.pointSize: Tokens.textHint
        }
    }
}
