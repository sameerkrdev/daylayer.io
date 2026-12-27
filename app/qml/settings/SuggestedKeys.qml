// SPDX-License-Identifier: GPL-3.0-or-later
// Free keys for commands that are used often and have none, to add with one click.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property SettingsBackend backend
    property var suggestions: []

    function refresh() {
        suggestions = backend.suggestedKeys();
    }
    function add(list) {
        for (const suggestion of list)
            backend.palette.setKeys(suggestion.id, suggestion.keys);
    }

    visible: suggestions.length > 0
    Component.onCompleted: refresh()

    Connections {
        function onShortcutsChanged() {
            Qt.callLater(card.refresh);
        }

        target: card.backend.palette
    }

    Column {
        width: parent.width
        spacing: Tokens.padSmall

        SettingRow {
            icon: "keyboard"
            title: qsTr("Suggested keys")
            description: qsTr("You use these often. The keys are free in Daylayer; another app may use them.")

            TextButton {
                text: qsTr("Add all")
                onClicked: card.add(card.suggestions)
            }
        }
        Repeater {
            model: card.suggestions

            Item {
                id: row

                required property var modelData

                width: parent.width
                height: 36

                Text {
                    x: 34
                    width: buttons.x - x - Tokens.padMedium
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
                    spacing: Tokens.padSmall

                    KeyCombo {
                        anchors.verticalCenter: parent.verticalCenter
                        trigger: row.modelData.keys
                    }
                    TextButton {
                        text: qsTr("Add")
                        label: qsTr("Add %1 for %2").arg(row.modelData.keys).arg(row.modelData.title)
                        onClicked: card.add([row.modelData])
                    }
                    TextButton {
                        text: qsTr("Dismiss")
                        label: qsTr("Dismiss keys for %1").arg(row.modelData.title)
                        onClicked: {
                            Preferences.suggestionsDismissed += row.modelData.id + "\n";
                            // C++ reads the file, which is written a moment later.
                            card.suggestions = card.suggestions.filter(s => s.id !== row.modelData.id);
                        }
                    }
                }
            }
        }
    }
}
