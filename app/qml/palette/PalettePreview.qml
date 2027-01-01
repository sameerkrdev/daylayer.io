// SPDX-License-Identifier: GPL-3.0-or-later
// A look at a result: a picture, or the start of a text, with a line of details. `info` comes
// from C++ (launcher/preview.h): {title, image, text, color, details, metadata, large, full, link}. Full ones
// are to read and scroll. Large ones fill the space with big letters or a picture with sharp
// edges, such as a QR code. `metadata`, [{label, value}], shows as Raycast's Information rows.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: root

    property var info: ({})
    readonly property bool large: info.large === true
    readonly property bool full: info.full === true
    readonly property bool covers: large || full // All of the palette.
    readonly property var metadata: info.metadata ?? []
    // What the page of a link says about itself, once it is there and if the user wants that.
    readonly property string link: info.link ?? ""
    readonly property var page: link !== "" && Preferences.webPreviews && WebPictures.revision >= 0 ? WebPictures.page(link) : ({})

    function scroll(pages) {
        reader.contentY = Math.max(0, Math.min(reader.contentHeight - reader.height, reader.contentY + pages * reader.height));
    }

    onInfoChanged: reader.contentY = 0
    onLinkChanged: if (ask.running)
        ask.restart()

    color: Tokens.surface
    Accessible.role: Accessible.StaticText
    Accessible.name: qsTr("Preview: %1 %2").arg(info.title || "").arg(info.details || "")

    // For a link that stays chosen, not for each on the way there.
    Timer {
        id: ask

        interval: 600
        running: root.visible && Preferences.webPreviews && root.link !== ""
        onTriggered: WebPictures.wantPage(root.link)
    }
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
        visible: text !== ""
        text: root.page.title || root.info.title || ""
        textFormat: Text.PlainText
        elide: Text.ElideMiddle
        color: Tokens.text
        font.pointSize: Tokens.textBody
        font.weight: Font.DemiBold
    }
    Item {
        id: middle

        anchors.top: titleText.visible ? titleText.bottom : parent.top
        anchors.bottom: root.metadata.length > 0 && !root.covers ? facts.top : detailsText.top
        anchors.margins: Tokens.padMedium
        x: Tokens.padLarge
        width: parent.width - 2 * x
        clip: true

        Image {
            visible: source.toString() !== ""
            anchors.fill: parent
            source: root.info.image || root.page.image || ""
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

            ScrollThumb {}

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
        Rectangle {
            id: swatch

            visible: !root.covers && (root.info.color ?? "") !== ""
            width: parent.width
            height: visible ? Math.min(140, parent.height * 0.6) : 0
            radius: Tokens.radiusControl
            color: visible ? root.info.color : "transparent"
            border.color: Tokens.border
        }
        Text {
            visible: !root.covers && !root.page.image
            anchors.fill: parent
            anchors.topMargin: swatch.visible ? swatch.height + Tokens.padMedium : 0
            text: root.covers ? "" : root.info.text || ""
            textFormat: Text.PlainText
            color: Tokens.text
            wrapMode: Text.WrapAnywhere
            elide: Text.ElideRight
            font.family: "monospace"
            font.pointSize: Tokens.textHint
        }
    }
    // Information: one row per fact, the label on the left and the value on the right. It scrolls
    // when there are more than fit under the preview.
    Flickable {
        id: facts

        visible: root.metadata.length > 0 && !root.covers
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Tokens.padSmall
        x: Tokens.padLarge
        width: parent.width - 2 * x
        height: Math.min(contentHeight, root.height * 0.45)
        contentHeight: factColumn.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        Column {
            id: factColumn

            width: parent.width

            Text {
                width: parent.width
                bottomPadding: Tokens.space
                text: qsTr("Information")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
                font.weight: Font.Medium
            }
            Repeater {
                model: facts.visible ? root.metadata : []

                Item {
                    id: fact

                    required property int index
                    required property var modelData

                    width: facts.width
                    height: 28

                    Rectangle {
                        visible: fact.index % 2 === 0
                        anchors.fill: parent
                        anchors.leftMargin: -Tokens.padSmall
                        anchors.rightMargin: -Tokens.padSmall
                        radius: 6
                        color: Tokens.elevated
                    }
                    Text {
                        id: label

                        anchors.verticalCenter: parent.verticalCenter
                        text: fact.modelData.label
                        textFormat: Text.PlainText
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, parent.width - label.width - Tokens.padMedium)
                        text: fact.modelData.value
                        textFormat: Text.PlainText
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideMiddle
                        color: Tokens.text
                        font.pointSize: Tokens.textHint
                    }
                }
            }
        }
    }
    Text {
        id: detailsText

        visible: !facts.visible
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
