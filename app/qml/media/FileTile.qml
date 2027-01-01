// SPDX-License-Identifier: GPL-3.0-or-later
// A file as a picture with its name below, to click or to drag to the timeline. Its children are
// small buttons that show under the mouse and with the keyboard.
import QtQuick
import Daylayer

Item {
    id: tile

    property string picture
    property string film // A video whose picture stands in for `picture`.
    property string icon: "film"
    property real seconds: 0
    property string name
    property string label: name // Accessible name.
    property int lines: 1 // Of the name; more than one for words, one for the name of a file.
    default property alias buttons: row.data
    readonly property bool inUse: hover.hovered || activeFocus // The buttons then show.
    signal chosen
    signal carried(point at) // In the scene.
    signal dropped(point at)
    signal letGo

    height: card.height + caption.height + Tokens.space
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: chosen()
    Keys.onSpacePressed: chosen()
    Keys.onReturnPressed: chosen()
    Keys.onEnterPressed: chosen()

    HoverHandler {
        id: hover
    }
    VideoCard {
        id: card

        width: parent.width
        height: Math.round(width * 0.72)
        picture: tile.picture
        icon: tile.icon
        seconds: tile.seconds

        ClipStrip {
            visible: tile.picture === "" && tile.film !== ""
            anchors.fill: parent
            cover: true
            previews: RecentThings.previews
            file: tile.film
        }
    }
    Rectangle {
        anchors.fill: card
        radius: card.radius
        color: "transparent"
        border.color: tile.activeFocus || hover.hovered ? Tokens.focus : Tokens.border
        border.width: tile.activeFocus ? Tokens.focusWidth : 1
    }
    Text {
        id: caption

        y: card.height + Tokens.space
        width: parent.width
        text: tile.name
        textFormat: Text.PlainText
        wrapMode: tile.lines > 1 ? Text.Wrap : Text.NoWrap
        maximumLineCount: tile.lines
        elide: tile.lines > 1 ? Text.ElideRight : Text.ElideMiddle
        color: Tokens.text
        font.pointSize: Tokens.textHint
    }
    MouseArea {
        id: mouse

        property point begin
        property bool dragged: false

        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        preventStealing: true
        onPressed: mouse => {
            begin = Qt.point(mouse.x, mouse.y);
            dragged = false;
        }
        onPositionChanged: mouse => {
            if (!pressed || (!dragged && Math.hypot(mouse.x - begin.x, mouse.y - begin.y) < 6))
                return;
            dragged = true;
            tile.carried(mapToItem(null, mouse.x, mouse.y));
        }
        onReleased: mouse => dragged ? tile.dropped(mapToItem(null, mouse.x, mouse.y)) : tile.chosen()
        onCanceled: tile.letGo()
    }
    Row {
        id: row

        anchors.right: card.right
        anchors.top: card.top
        anchors.margins: Tokens.space
        spacing: Tokens.space
    }
    onFilmChanged: if (film !== "" && picture === "")
        RecentThings.addCover(film)
    Component.onCompleted: filmChanged()
}
