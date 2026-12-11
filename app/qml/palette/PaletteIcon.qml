// SPDX-License-Identifier: GPL-3.0-or-later
// The icon of a palette row. `source` is "icon:" and an Icon name, "app:" and an icon of the
// desktop's theme or a picture file, "text:" and a character, or "color:" and a colour.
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
        visible: root.kind === "icon"
        anchors.centerIn: parent
        name: visible ? root.value : ""
        color: root.iconColor
    }
    Image {
        visible: root.kind === "app"
        anchors.fill: parent
        sourceSize: Qt.size(width, height)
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
