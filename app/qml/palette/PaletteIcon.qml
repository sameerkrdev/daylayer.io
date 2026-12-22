// SPDX-License-Identifier: GPL-3.0-or-later
// The icon of a palette row. `source` is "icon:" and an Icon name, "app:" and an icon of the
// desktop's theme or a picture file, "text:" and a character, "color:" and a colour, or
// "site:" and the host of a website, whose own icon shows once it is there (WebPictures).
import QtQuick
import Daylayer

Item {
    id: root

    property string source
    property color iconColor: Tokens.muted
    readonly property string kind: source.slice(0, source.indexOf(":"))
    readonly property string value: source.slice(source.indexOf(":") + 1)

    width: 28
    height: 28

    Icon {
        visible: root.kind === "icon" || (root.kind === "site" && siteIcon.source.toString() === "")
        anchors.centerIn: parent
        name: root.kind === "site" ? "link" : (visible ? root.value : "")
        color: root.iconColor
    }
    Image {
        id: siteIcon

        visible: root.kind === "site"
        anchors.fill: parent
        anchors.margins: 2
        sourceSize: Qt.size(64, 64)
        fillMode: Image.PreserveAspectFit
        source: visible && Preferences.webIcons && WebPictures.revision >= 0 ? WebPictures.icon(root.value) : ""
        Accessible.ignored: true
    }
    // Only for a row that stays on the screen, not for each that typing brings up.
    Timer {
        running: root.visible && Preferences.webIcons && root.kind === "site" && root.value !== "" && siteIcon.source.toString() === ""
        interval: 700
        onTriggered: WebPictures.wantIcon(root.value)
    }
    Image {
        visible: root.kind === "app"
        anchors.fill: parent
        sourceSize: Qt.size(width, height)
        fillMode: Image.PreserveAspectFit // Of a thumbnail.
        source: visible ? "image://app-icon/" + encodeURI(root.value).replace(/#/g, "%23") : ""
        Accessible.ignored: true
    }
    Text {
        visible: root.kind === "text"
        anchors.centerIn: parent
        text: visible ? root.value : ""
        color: Tokens.text
        font.pixelSize: root.height * 0.8
        Accessible.ignored: true
    }
    Rectangle {
        visible: root.kind === "color"
        anchors.fill: parent
        radius: Tokens.radiusControl
        color: visible ? root.value : "transparent"
        border.color: Tokens.border
    }
}
