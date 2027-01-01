// SPDX-License-Identifier: GPL-3.0-or-later
// What a page with several things has: the videos of a playlist, the pictures of a post. All are
// ticked at first; one button saves the ticked ones into a folder.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: root

    required property MediaBackend backend
    readonly property var items: backend.found.items ?? []
    readonly property bool gallery: backend.found.gallery === true
    property var skipped: ({}) // The places without a tick.
    readonly property var chosen: items.map((item, index) => index).filter(index => !skipped[index])
    property string what: "1080"
    property string message: ""
    signal inside(string address) // Look at a list inside this one.

    function tick(index: int): void {
        const next = Object.assign({}, skipped);
        if (next[index])
            delete next[index];
        else
            next[index] = true;
        skipped = next;
    }
    function tickAll(all: bool): void {
        const next = {};
        if (!all)
            items.forEach((item, index) => next[index] = true);
        skipped = next;
    }

    // Not when only the picture of the page has arrived.
    readonly property string address: backend.found.link ?? ""
    onAddressChanged: {
        skipped = {};
        message = "";
    }

    Item {
        id: top

        width: parent.width
        height: 36

        CheckBox {
            id: all

            anchors.verticalCenter: parent.verticalCenter
            label: qsTr("All")
            checked: root.chosen.length === root.items.length
            some: root.chosen.length > 0 && !checked
            onToggled: value => root.tickAll(value)
        }
        Text {
            anchors.left: all.right
            anchors.leftMargin: Tokens.padSmall
            anchors.right: quality.left
            anchors.verticalCenter: parent.verticalCenter
            text: root.backend.found.more ? qsTr("The first %1 are listed. With all ticked, the rest is saved too.").arg(root.items.length) : qsTr("%1 of %2 chosen").arg(root.chosen.length).arg(root.items.length)
            elide: Text.ElideRight
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
        Segmented {
            id: quality

            visible: !root.gallery
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            options: [
                {
                    value: "best",
                    label: qsTr("Best")
                },
                {
                    value: "1080",
                    label: "1080p"
                },
                {
                    value: "720",
                    label: "720p"
                },
                {
                    value: "480",
                    label: "480p"
                },
                {
                    value: "sound",
                    label: "MP3"
                }
            ]
            current: root.what
            onChosen: value => root.what = value
        }
    }
    ListView {
        id: list

        y: top.height + Tokens.padMedium
        width: parent.width
        height: foot.y - y - Tokens.padMedium
        clip: true
        spacing: Tokens.padSmall
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        model: root.items.length
        Accessible.role: Accessible.List
        Accessible.name: qsTr("What to save")

        delegate: Rectangle {
            id: row

            required property int index
            readonly property var item: root.items[index] ?? ({})
            readonly property bool checked: !root.skipped[index]

            width: ListView.view.width
            height: 56
            radius: Tokens.radiusCard
            color: rowMouse.containsMouse ? Tokens.elevated : Tokens.surface
            border.color: Tokens.border

            MouseArea {
                id: rowMouse

                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.tick(row.index)
            }
            CheckBox {
                id: tick

                x: Tokens.padMedium
                anchors.verticalCenter: parent.verticalCenter
                label: row.item.name ?? ""
                checked: row.checked
                onToggled: root.tick(row.index)
            }
            VideoCard {
                id: cover

                x: tick.x + tick.width + Tokens.padMedium
                anchors.verticalCenter: parent.verticalCenter
                width: 64
                height: 40
                icon: row.item.list ? "folder" : root.gallery ? "image" : "film"
                Component.onCompleted: picture = root.backend.itemPicture(row.index)

                Connections {
                    target: root.backend
                    function onItemPictureReady(index: int, picture: string): void {
                        if (index === row.index)
                            cover.picture = picture;
                    }
                }
            }
            Text {
                x: cover.x + cover.width + Tokens.padMedium
                width: end.x - x - Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                text: row.item.name ?? ""
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textBody
                font.weight: Font.Medium
            }
            Row {
                id: end

                anchors.right: parent.right
                anchors.rightMargin: Tokens.padMedium
                anchors.verticalCenter: parent.verticalCenter
                spacing: Tokens.padSmall

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.item.kind || (row.item.seconds > 0 ? cover.clock(row.item.seconds) : "")
                    color: Tokens.muted
                    font.pointSize: Tokens.textBody
                }
                TextButton {
                    visible: (row.item.list ?? "") !== ""
                    text: qsTr("Look inside")
                    label: qsTr("Look inside %1").arg(row.item.name ?? "")
                    onClicked: root.inside(row.item.list)
                }
            }
        }
    }
    Column {
        id: foot

        width: parent.width
        anchors.bottom: parent.bottom
        spacing: Tokens.padSmall

        Text {
            visible: text !== ""
            width: parent.width
            text: root.message
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: Tokens.error
            font.pointSize: Tokens.textBody
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        Item {
            width: parent.width
            height: 44

            TextButton {
                anchors.verticalCenter: parent.verticalCenter
                quiet: true
                icon: "folder"
                text: qsTr("Downloads")
                label: qsTr("It is saved in a folder in Downloads. Open Downloads")
                onClicked: root.backend.openDownloads()
            }
            TextButton {
                anchors.right: parent.right
                height: parent.height
                primary: true
                enabled: root.chosen.length > 0
                icon: "download"
                text: root.chosen.length === root.items.length ? qsTr("Download all") : qsTr("Download %1").arg(root.chosen.length)
                onClicked: root.message = root.backend.downloadItems(root.chosen, root.what)
            }
        }
    }
}
