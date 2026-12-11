// SPDX-License-Identifier: GPL-3.0-or-later
// A look at a result: a picture, or the start of a text, with a line of details. `info` comes
// from C++ (launcher/preview.h): {title, image, text, details, large, full}. Full ones are to read and scroll. Large ones fill the space
// with big letters or a picture with sharp edges, such as a QR code.
import QtQuick
import Daylayer

Rectangle {
    id: root

    property var info: ({})
    readonly property bool large: info.large === true
    readonly property bool full: info.full === true
    readonly property bool covers: large || full // All of the palette.

    function scroll(pages) {
        reader.contentY = Math.max(0, Math.min(reader.contentHeight - reader.height, reader.contentY + pages * reader.height));
    }

    onInfoChanged: reader.contentY = 0

    color: Tokens.surface
    Accessible.role: Accessible.StaticText
    Accessible.name: qsTr("Preview: %1 %2").arg(info.title || "").arg(info.details || "")

    Rectangle {
        width: 1
        height: parent.height
        color: Tokens.border
    }
    Text {
        id: titleText

        x: Tokens.padLarge
        y: Tokens.padMedium
        width: parent.width - 2 * x
        text: root.info.title || ""
        textFormat: Text.PlainText
        elide: Text.ElideMiddle
        color: Tokens.text
        font.pointSize: Tokens.textBody
        font.weight: Font.DemiBold
    }
    Item {
        id: middle

        anchors.top: titleText.bottom
        anchors.bottom: detailsText.top
        anchors.margins: Tokens.padMedium
        x: Tokens.padLarge
        width: parent.width - 2 * x
        clip: true

        Image {
            visible: source.toString() !== ""
            anchors.fill: parent
            source: root.info.image || ""
            // Pictures are read at the size they are shown; a QR code is drawn larger than it is.
            sourceSize: root.large ? undefined : Qt.size(width, height)
            fillMode: Image.PreserveAspectFit
            smooth: !root.large
            asynchronous: !root.large
        }
        Text {
            visible: root.large
            anchors.fill: parent
            text: root.large ? root.info.text || "" : ""
            textFormat: Text.PlainText
            color: Tokens.text
            wrapMode: Text.Wrap
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            fontSizeMode: Text.Fit
            minimumPointSize: Tokens.textBody
            font.pointSize: 72
        }
        Flickable {
            id: reader

            visible: root.full
            anchors.fill: parent
            contentHeight: readerText.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

            Text {
                id: readerText

                width: reader.width
                text: root.full ? root.info.text || "" : ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                lineHeight: 1.2
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
        }
        Text {
            visible: !root.covers
            anchors.fill: parent
            text: root.covers ? "" : root.info.text || ""
            textFormat: Text.PlainText
            color: Tokens.text
            wrapMode: Text.WrapAnywhere
            elide: Text.ElideRight
            font.family: "monospace"
            font.pointSize: Tokens.textHint
        }
    }
    Text {
        id: detailsText

        anchors.bottom: parent.bottom
        anchors.bottomMargin: Tokens.padMedium
        x: Tokens.padLarge
        width: parent.width - 2 * x
        text: root.info.details || ""
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        maximumLineCount: 3
        elide: Text.ElideRight
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }
}
