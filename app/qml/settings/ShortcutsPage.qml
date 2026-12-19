// SPDX-License-Identifier: GPL-3.0-or-later
// A key combination and a short name (alias) for every command of the palette.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    property var commands: []

    function refresh() {
        commands = backend.palette.commands(filter.text);
    }

    component CommandRow: Item {
        property string keys
    }

    spacing: Tokens.padMedium
    Component.onCompleted: refresh()

    Text {
        width: parent.width
        text: page.backend.ownsShortcuts ? qsTr("Give any command, app or script a key combination, or a short name to type in the palette. Keys work everywhere. A red box means something else already uses those keys.") : qsTr("Give any command, app or script a key combination, or a short name to type in the palette. Keys work while the palette is open; GNOME asks once before they also work everywhere.")
        color: Tokens.muted
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textBody
    }
    TextArea {
        id: filter

        width: parent.width
        singleLine: true
        label: qsTr("Search commands, apps and scripts")
        onEdited: page.refresh()
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            Item {
                width: parent.width
                height: 20

                Text {
                    anchors.right: parent.right
                    anchors.rightMargin: 150 + Tokens.padMedium
                    width: 130
                    text: qsTr("Short name")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                Text {
                    anchors.right: parent.right
                    width: 150
                    text: qsTr("Keys")
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }
            Repeater {
                id: rows

                model: page.commands

                CommandRow {
                    id: row

                    required property var modelData
                    keys: modelData.keys

                    width: parent.width
                    height: 36

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - 320
                        text: row.modelData.title
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                    }
                    TextArea {
                        anchors.right: keyField.left
                        anchors.rightMargin: Tokens.padMedium
                        anchors.verticalCenter: parent.verticalCenter
                        implicitWidth: 130
                        singleLine: true
                        label: qsTr("None")
                        text: row.modelData.alias
                        onEdited: text => page.backend.palette.setAlias(row.modelData.id, text)
                    }
                    KeyField {
                        id: keyField

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: 150
                        combination: true
                        label: page.backend.takenShortcuts.includes(row.modelData.id) ? qsTr("Keys for %1, used by something else").arg(row.modelData.title) : qsTr("Keys for %1").arg(row.modelData.title)
                        key: row.keys
                        // Something else already has them.
                        border.color: page.backend.takenShortcuts.includes(row.modelData.id) && !activeFocus ? Tokens.error : (activeFocus ? Tokens.focus : Tokens.border)
                        onKeysPressed: (key, modifiers) => {
                            const keys = page.backend.palette.keysText(key, modifiers);
                            if (keys === "")
                                return;
                            // Two commands cannot have the same keys.
                            for (let i = 0; i < rows.count; ++i) {
                                const other = rows.itemAt(i) as CommandRow;
                                if (other.keys === keys)
                                    other.keys = "";
                            }
                            row.keys = keys;
                            page.backend.palette.setKeys(row.modelData.id, keys);
                        }
                        onCaptured: {
                            row.keys = "";
                            page.backend.palette.setKeys(row.modelData.id, "");
                        }
                    }
                }
            }
        }
    }
}
