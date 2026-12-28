// SPDX-License-Identifier: GPL-3.0-or-later
// Commands with their alias, keys and a box to tick, as Raycast's extension settings. `commands` is
// PaletteModel::commands(). Keys another command has are taken over only after asking. `options`
// has settings of single commands, components by command id: a chevron opens them in the list.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: table

    required property SettingsBackend backend
    property var commands: []
    property var options: ({})
    property int most: 0 // Shows only so many at first; 0 is all.
    property bool all: false
    readonly property bool folded: !all && most > 0 && commands.length > most + 2
    property bool titled: false // Names above the columns.
    property string open // The command whose options show.
    signal changed

    // Keys pressed for `id` that something else has: keyClash() with `id` and `keys`, or null.
    property var conflict: null
    // Less in a small window, so that the names can be read.
    readonly property int aliasWidth: width < 560 ? 84 : 120
    readonly property int keysWidth: width < 560 ? 140 : 190

    function use(id, keys) {
        conflict = null;
        backend.palette.setKeys(id, keys);
    }

    Component.onCompleted: backend.readGnomeKeys()

    Connections {
        // Here, on another page or in the palette. Later: the row that did it is replaced.
        function onShortcutsChanged() {
            Qt.callLater(table.changed);
        }

        target: table.backend.palette
    }

    Column {
        width: parent.width
        spacing: Tokens.space

        Item {
            visible: table.titled
            width: parent.width
            height: 24

            Text {
                text: qsTr("Name")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            Text {
                x: parent.width - 40 - table.keysWidth - table.aliasWidth - 2 * Tokens.padMedium + Tokens.padSmall
                text: qsTr("Alias")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            Text {
                x: parent.width - 40 - table.keysWidth - Tokens.padMedium + Tokens.padSmall
                text: qsTr("Hotkey")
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
            model: table.folded ? table.commands.slice(0, table.most) : table.commands

            Column {
                id: row

                required property int index
                required property var modelData
                readonly property var options: table.options[modelData.id]
                readonly property bool taken: table.backend.takenShortcuts.includes(modelData.id)
                readonly property bool asking: table.conflict !== null && table.conflict.id === modelData.id

                width: parent.width
                spacing: Tokens.space

                Divider {
                    visible: row.index > 0
                    opacity: 0.45
                }
                Item {
                    width: parent.width
                    height: 38

                    HoverHandler {
                        id: rowHover
                    }

                    PaletteIcon {
                        id: rowIcon

                        anchors.verticalCenter: parent.verticalCenter
                        width: 20
                        height: 20
                        source: row.modelData.icon
                        iconColor: Tokens.text
                        opacity: row.modelData.enabled ? 1 : 0.5
                    }
                    Text {
                        id: rowTitle

                        x: rowIcon.width + Tokens.padMedium
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, aliasField.x - x - Tokens.padMedium - (chevron.visible ? chevron.width : 0))
                        text: row.modelData.title
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: row.modelData.enabled ? Tokens.text : Tokens.muted
                        font.pointSize: Tokens.textBody
                    }
                    IconButton {
                        id: chevron

                        visible: row.options !== undefined
                        anchors.left: rowTitle.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: 24
                        height: 24
                        label: qsTr("Options of %1").arg(row.modelData.title)
                        onActivated: table.open = table.open === row.modelData.id ? "" : row.modelData.id

                        Icon {
                            anchors.centerIn: parent
                            width: 12
                            height: 12
                            rotation: table.open === row.modelData.id ? 90 : 0
                            name: "chevron"
                            color: Tokens.muted
                        }
                    }
                    TextArea {
                        id: aliasField

                        anchors.right: keyField.left
                        anchors.rightMargin: Tokens.padMedium
                        anchors.verticalCenter: parent.verticalCenter
                        implicitWidth: table.aliasWidth
                        singleLine: true
                        label: qsTr("Add alias")
                        color: rowHover.hovered || editing ? Tokens.canvas : "transparent"
                        border.color: editing ? Tokens.focus : (rowHover.hovered ? Tokens.border : "transparent")
                        text: row.modelData.alias
                        onEdited: text => table.backend.palette.setAlias(row.modelData.id, text)
                    }
                    KeyField {
                        id: keyField

                        x: parent.width - 40 - table.keysWidth - Tokens.padMedium
                        anchors.verticalCenter: parent.verticalCenter
                        width: table.keysWidth
                        combination: true
                        quiet: true
                        pairs: table.backend.ownsShortcuts // The portal knows only one step.
                        paletteModel: table.backend.palette
                        label: row.taken ? qsTr("Keys for %1, used by something else").arg(row.modelData.title) : qsTr("Keys for %1").arg(row.modelData.title)
                        key: row.modelData.keys
                        border.color: activeFocus ? Tokens.focus : (row.taken ? Tokens.error : (lit ? Tokens.border : "transparent"))
                        onRecorded: keys => {
                            table.conflict = null; // An earlier question is over.
                            const clash = table.backend.keyClash(row.modelData.id, keys);
                            if (clash.text)
                                table.conflict = Object.assign({
                                    id: row.modelData.id,
                                    keys
                                }, clash);
                            else
                                table.use(row.modelData.id, keys);
                        }
                        onCaptured: table.use(row.modelData.id, "")

                        IconButton {
                            anchors.right: parent.right
                            anchors.rightMargin: 3
                            anchors.verticalCenter: parent.verticalCenter
                            z: 1
                            visible: rowHover.hovered && row.modelData.keys !== "" && !keyField.activeFocus
                            width: 24
                            height: 24
                            icon: "close"
                            label: qsTr("Remove the keys of %1").arg(row.modelData.title)
                            onActivated: table.use(row.modelData.id, "")
                        }
                    }
                    CheckBox {
                        // Without this one there is no way back to the settings.
                        visible: row.modelData.id !== "app.settings"
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        checked: row.modelData.enabled
                        label: qsTr("Show %1 in the palette").arg(row.modelData.title)
                        onToggled: value => {
                            table.backend.palette.setCommandEnabled(row.modelData.id, value);
                        }
                    }
                }
                Loader {
                    active: row.options !== undefined && table.open === row.modelData.id
                    x: rowIcon.width + Tokens.padMedium
                    width: parent.width - x
                    sourceComponent: row.options ?? null
                    onLoaded: if ("commandId" in item)
                        item.commandId = row.modelData.id
                }
                Text {
                    visible: text !== ""
                    width: parent.width
                    text: keyField.message !== "" ? keyField.message : (row.asking ? table.conflict.text : "")
                    textFormat: Text.PlainText
                    horizontalAlignment: Text.AlignRight
                    wrapMode: Text.WordWrap
                    color: keyField.message !== "" ? Tokens.muted : Tokens.error
                    font.pointSize: Tokens.textHint
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }
                Row {
                    visible: row.asking
                    anchors.right: parent.right
                    spacing: Tokens.padSmall

                    TextButton {
                        visible: row.asking && table.conflict.take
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
        TextButton {
            visible: table.folded
            text: qsTr("Show all %1").arg(table.commands.length)
            onClicked: table.all = true
        }
    }
}
