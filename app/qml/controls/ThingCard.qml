// SPDX-License-Identifier: GPL-3.0-or-later
// A note, a project, a picture or another file as a card: its picture, its name and what it is, as
// RecentThings tells. A click opens it in its tool.
import QtQuick
import Daylayer

Rectangle {
    id: card

    required property var thing // {title, what, when, place, path, picture, film, kind}
    readonly property real fitting: words.x + Math.max(title.implicitWidth, detail.implicitWidth) + Tokens.padMedium

    function open(): void {
        UseIn.send(thing.place, thing.path);
    }

    height: 64
    radius: Tokens.radiusCard
    scale: mouse.pressed ? 0.98 : 1
    color: mouse.containsMouse ? Tokens.elevated : Tokens.surface
    border.color: activeFocus ? Tokens.focus : Tokens.border
    border.width: activeFocus ? Tokens.focusWidth : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Open %1").arg(thing.title)
    Accessible.description: detail.text
    Accessible.onPressAction: open()
    Keys.onSpacePressed: open()
    Keys.onReturnPressed: open()
    Keys.onEnterPressed: open()
    Component.onCompleted: if (thing.film !== "" && thing.picture === "")
        RecentThings.addCover(thing.film)

    Behavior on color {
        Fade {}
    }
    Behavior on scale {
        Glide {}
    }

    Rectangle {
        id: picture

        x: Tokens.padSmall
        anchors.verticalCenter: parent.verticalCenter
        width: 64
        height: 46
        radius: 6
        color: card.thing.kind === "note" ? "#FFE9A8" : Tokens.fill
        clip: true

        Icon {
            anchors.centerIn: parent
            name: card.thing.kind === "note" ? "note" : card.thing.film !== "" || card.thing.kind === "project" ? "film" : card.thing.kind === "download" ? "download" : "note"
            color: card.thing.kind === "note" ? "#8A6100" : Tokens.muted
        }
        ClipStrip {
            visible: card.thing.film !== "" && card.thing.picture === ""
            anchors.fill: parent
            cover: true
            previews: RecentThings.previews
            file: card.thing.film
        }
        Image {
            anchors.fill: parent
            source: card.thing.picture
            sourceSize.width: 160
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            Accessible.ignored: true
        }
    }
    Column {
        id: words

        x: picture.x + picture.width + Tokens.padMedium
        width: parent.width - x - Tokens.padSmall
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        Text {
            id: title

            width: parent.width
            text: card.thing.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Tokens.text
            font.pointSize: Tokens.textBody
            font.weight: Font.Medium
        }
        Text {
            id: detail

            width: parent.width
            text: qsTr("%1  ·  %2").arg(card.thing.what).arg(card.thing.when)
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }
    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: card.open()
    }
}
