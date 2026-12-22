// SPDX-License-Identifier: GPL-3.0-or-later
// Commands with their short name, keys and switch, as Raycast's extension settings. `commands` is
// PaletteModel::commands(). Keys another command has are taken over only after asking.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: table

    required property SettingsBackend backend
    property var commands: []
    signal changed

    // Keys pressed for `id` that belong to another command: {id, keys, owner, builtIn}, or null.
    property var conflict: null
    readonly property int aliasWidth: 120
    readonly property int keysWidth: 140

    function use(id, keys) {
        // One of Daylayer's own gives them up.
        if (conflict?.builtIn && keys !== "")
            backend.setBuiltInKeys(conflict.builtIn, "");
        conflict = null;
        backend.palette.setKeys(id, keys);
        changed();
    }

    Column {
        width: parent.width
        spacing: Tokens.padSmall

        Item {
            width: parent.width
            height: 20

            Text {
                text: qsTr("Command")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            Text {
                x: parent.width - 40 - table.keysWidth - table.aliasWidth - 2 * Tokens.padMedium
                text: qsTr("Short name")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            Text {
                x: parent.width - 40 - table.keysWidth - Tokens.padMedium
                text: qsTr("Keys")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
        }
        Text {
            visible: table.commands.length === 0
            text: qsTr("No commands match")
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
        Repeater {
            model: table.commands

            Column {
                id: row

                required property var modelData
                readonly property bool taken: table.backend.takenShortcuts.includes(modelData.id)
                readonly property bool asking: table.conflict !== null && table.conflict.id === modelData.id

                width: parent.width
                spacing: Tokens.space

                Item {
                    width: parent.width
                    height: 36

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: aliasField.x - Tokens.padMedium
                        text: row.modelData.title
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: row.modelData.enabled ? Tokens.text : Tokens.muted
                        font.pointSize: Tokens.textBody
                    }
                    TextArea {
                        id: aliasField

                        anchors.right: keyField.left
                        anchors.rightMargin: Tokens.padMedium
                        anchors.verticalCenter: parent.verticalCenter
                        implicitWidth: table.aliasWidth
                        singleLine: true
                        label: qsTr("None")
                        text: row.modelData.alias
                        onEdited: text => table.backend.palette.setAlias(row.modelData.id, text)
                    }
                    KeyField {
                        id: keyField

                        x: parent.width - 40 - table.keysWidth - Tokens.padMedium
                        anchors.verticalCenter: parent.verticalCenter
                        width: table.keysWidth
                        combination: true
                        label: row.taken ? qsTr("Keys for %1, used by something else").arg(row.modelData.title) : qsTr("Keys for %1").arg(row.modelData.title)
                        key: row.modelData.keys
                        border.color: row.taken && !activeFocus ? Tokens.error : (activeFocus ? Tokens.focus : Tokens.border)
                        onKeysPressed: (key, modifiers) => {
                            const keys = table.backend.palette.keysText(key, modifiers);
                            if (keys === "")
                                return;
                            focus = false;
                            const owner = table.backend.palette.commands("").find(command => command.keys === keys && command.id !== row.modelData.id);
                            const builtIn = table.backend.builtInWith(keys);
                            if (owner || builtIn.id !== undefined)
                                table.conflict = {
                                    id: row.modelData.id,
                                    keys,
                                    owner: owner ? owner.title : builtIn.title,
                                    builtIn: builtIn.id
                                };
                            else
                                table.use(row.modelData.id, keys);
                        }
                        onCaptured: table.use(row.modelData.id, "")
                    }
                    Toggle {
                        // Without this one there is no way back to the settings.
                        visible: row.modelData.id !== "app.settings"
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        checked: row.modelData.enabled
                        label: qsTr("Show %1 in the palette").arg(row.modelData.title)
                        onToggled: value => {
                            table.backend.palette.setCommandEnabled(row.modelData.id, value);
                            table.changed();
                        }
                    }
                }
                Row {
                    visible: row.asking
                    anchors.right: parent.right
                    spacing: Tokens.padSmall

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: row.asking ? qsTr("%1 belongs to “%2”.").arg(table.conflict.keys).arg(table.conflict.owner) : ""
                        textFormat: Text.PlainText
                        color: Tokens.error
                        font.pointSize: Tokens.textHint
                    }
                    TextButton {
                        text: qsTr("Use it here")
                        primary: true
                        onClicked: table.use(table.conflict.id, table.conflict.keys)
                    }
                    TextButton {
                        text: qsTr("Cancel")
                        onClicked: table.conflict = null
                    }
                }
            }
        }
    }
}
