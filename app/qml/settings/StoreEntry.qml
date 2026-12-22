// SPDX-License-Identifier: GPL-3.0-or-later
// An extension in the store: who made it, what it may do, its pictures, and a button to install or
// update it. `entry` is one of ExtensionStore.entries. Its texts show as plain text, and its
// pictures come checked from C++; QML loads nothing.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property var entry
    required property ExtensionStore store
    property bool open: false
    property var pictures: []
    property bool asked: false // For the pictures.
    signal opening(bool open)

    function loadPictures() {
        if (!card.open || card.asked || card.entry.pictures === 0)
            return;
        card.asked = true;
        card.store.loadPictures(card.entry.id);
    }

    component Lines: Text {
        width: parent?.width ?? 0
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }

    width: parent?.width ?? 0
    onOpenChanged: loadPictures()
    Component.onCompleted: loadPictures()

    Connections {
        function onPictureReady(id, index, picture) {
            if (id === card.entry.id)
                card.pictures = card.pictures.concat(picture);
        }

        target: card.store
    }

    Column {
        width: parent.width
        spacing: Tokens.padMedium

        SettingRow {
            icon: "grid"
            title: card.entry.name
            description: card.entry.withdrawn !== "" ? qsTr("Withdrawn: %1").arg(card.entry.withdrawn) : card.entry.description + "\n" + qsTr("By %1, version %2").arg(card.entry.author).arg(card.entry.version)

            Row {
                spacing: Tokens.space

                IconButton {
                    icon: "chevron"
                    checked: card.open
                    label: qsTr("Show more about %1").arg(card.entry.name)
                    onActivated: card.opening(!card.open)
                }
                // It opens first, so that nobody installs what they have not seen.
                TextButton {
                    readonly property bool working: card.store.installing === card.entry.id

                    visible: card.entry.withdrawn === "" && (card.entry.installed === "" || card.entry.update)
                    enabled: card.store.installing === ""
                    primary: card.open
                    text: working ? qsTr("Installing…") : (card.entry.update ? qsTr("Update") : qsTr("Install"))
                    onClicked: {
                        if (card.open)
                            card.store.install(card.entry.id);
                        else
                            card.opening(true);
                    }
                }
            }
        }
        Lines {
            visible: card.entry.installed !== ""
            text: card.entry.developing ? qsTr("You are loading it from a folder.") : qsTr("Installed: version %1").arg(card.entry.installed)
        }
        Lines {
            visible: card.entry.update && card.entry.added.length > 0
            text: qsTr("New in this version, it also:") + "\n" + card.entry.added.map(line => "•  " + line).join("\n")
            color: Tokens.error
        }
        Column {
            visible: card.open
            width: parent.width
            spacing: Tokens.padMedium

            Lines {
                text: card.entry.permissions.length > 0 ? qsTr("What it may do") + "\n" + card.entry.permissions.map(line => "•  " + line).join("\n") : qsTr("It asks for no permissions.")
                color: Tokens.text
            }
            Lines {
                text: qsTr("Commands") + "\n" + card.entry.commands.map(command => "•  " + command.title + (command.description ? ": " + command.description : "")).join("\n")
            }
            Flickable {
                visible: card.pictures.length > 0
                width: parent.width
                height: 200
                contentWidth: row.width
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Row {
                    id: row

                    height: parent.height
                    spacing: Tokens.padSmall

                    Repeater {
                        model: card.pictures

                        Image {
                            required property string modelData

                            height: 200
                            fillMode: Image.PreserveAspectFit
                            source: modelData
                            sourceSize.height: 400
                            Accessible.role: Accessible.Graphic
                            Accessible.name: qsTr("A picture of %1").arg(card.entry.name)
                        }
                    }
                }
            }
            Lines {
                text: qsTr("Licence %1, published %2").arg(card.entry.license).arg(card.entry.published)
            }
            TextButton {
                icon: "link"
                text: qsTr("Read its code in the browser")
                onClicked: card.store.openSource(card.entry.id)
            }
        }
    }
}
