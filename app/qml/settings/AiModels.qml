// SPDX-License-Identifier: GPL-3.0-or-later
// Every model that the providers list (AI-092), with what is known about it, a switch that takes
// it out of the lists, and for those of Ollama a way to delete it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property AiBackend backend
    property bool open: false
    property string deleting: "" // The model whose delete button was pressed once.
    readonly property int most: 60 // Rows: some services list hundreds.
    // Read again with each revision. The compiler drops a property that is read but not used.
    readonly property var all: backend.revision >= 0 && open ? backend.modelList() : []
    readonly property var found: {
        const words = searchBox.text.toLowerCase().split(/\s+/);
        return all.filter(entry => words.every(word => (entry.provider + " " + entry.name).toLowerCase().includes(word)));
    }

    Column {
        width: parent.width
        spacing: Tokens.padSmall

        SettingRow {
            icon: "sliders"
            title: qsTr("Models")
            description: qsTr("What each can do, as far as its server says. Those that are off are not offered anywhere.")

            TextButton {
                text: card.open ? qsTr("Hide") : qsTr("Show")
                label: card.open ? qsTr("Hide the models") : qsTr("Show the models")
                onClicked: card.open = !card.open
            }
        }
        TextArea {
            id: searchBox

            visible: card.open
            width: parent.width
            singleLine: true
            label: qsTr("Search models")
        }
        Text {
            visible: card.open && card.found.length === 0
            width: parent.width
            wrapMode: Text.WordWrap
            text: card.all.length === 0 ? qsTr("No models are known yet. Press Test at a provider above.") : qsTr("No model has these words")
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        Repeater {
            model: card.found.slice(0, card.most)

            Item {
                id: row

                required property var modelData

                width: parent.width
                height: words.height + Tokens.padSmall

                Column {
                    id: words

                    x: 34
                    anchors.verticalCenter: parent.verticalCenter
                    width: buttons.x - x - Tokens.padSmall

                    Text {
                        width: parent.width
                        text: row.modelData.name
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        color: row.modelData.on ? Tokens.text : Tokens.muted
                        font.pointSize: Tokens.textBody
                    }
                    Text {
                        width: parent.width
                        text: [row.modelData.provider, row.modelData.parameters, row.modelData.size, row.modelData.context, row.modelData.abilities].filter(part => part !== "").join("  ·  ")
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                }
                Row {
                    id: buttons

                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Tokens.padSmall

                    IconButton {
                        visible: row.modelData.asksSees
                        icon: "image"
                        checked: row.modelData.sees
                        label: row.modelData.sees ? qsTr("%1 gets pictures. Its server does not say whether it can see them").arg(row.modelData.name) : qsTr("%1 gets only the text in pictures. Press if it can see them").arg(row.modelData.name)
                        onActivated: card.backend.setModelSees(row.modelData.ref, !row.modelData.sees)
                    }
                    IconButton {
                        readonly property bool asks: card.deleting === row.modelData.ref

                        visible: row.modelData.local
                        icon: "trash"
                        text: asks ? qsTr("Delete?") : ""
                        label: asks ? qsTr("Press again to delete %1 from this computer").arg(row.modelData.name) : qsTr("Delete %1").arg(row.modelData.name)
                        iconColor: asks ? Tokens.error : Tokens.text
                        onActivated: {
                            if (asks)
                                card.backend.deleteModel(row.modelData.name);
                            card.deleting = asks ? "" : row.modelData.ref;
                        }
                    }
                    Toggle {
                        anchors.verticalCenter: parent.verticalCenter
                        checked: row.modelData.on
                        label: qsTr("Offer %1").arg(row.modelData.name)
                        onToggled: value => card.backend.setModelOn(row.modelData.ref, value)
                    }
                }
            }
        }
        Text {
            visible: card.found.length > card.most
            text: qsTr("And %1 more. Search to find them.").arg(card.found.length - card.most)
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }
}
