// SPDX-License-Identifier: GPL-3.0-or-later
// What goes along with a message to the AI (AI-081), a card each: [{title, icon, details, picture,
// text}]. Pressing a card shows the text or picture that is sent; `removable` ones can be taken
// away before that.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: cards

    property var items: []
    property bool removable: false
    property bool compact: false // In the palette: it never takes the keyboard.
    property int open: -1 // The card whose text shows.
    signal removed(int index)

    spacing: Tokens.space
    onItemsChanged: if (open >= items.length)
        open = -1

    Flow {
        width: parent.width
        spacing: Tokens.space

        Repeater {
            model: cards.items

            Rectangle {
                id: card

                required property var modelData
                required property int index
                readonly property bool opens: modelData.text !== "" || picture !== ""
                readonly property string picture: modelData.picture ?? ""

                function toggle() {
                    if (opens)
                        cards.open = cards.open === index ? -1 : index;
                }

                width: Math.min(cards.width, mark.width + words.width + (removeButton.visible ? removeButton.width : 0) + 3 * Tokens.padSmall)
                height: Math.max(words.height + Tokens.padSmall, picture !== "" ? 48 : 34)
                radius: Tokens.radiusControl
                color: Tokens.elevated
                border.color: activeFocus ? Tokens.focus : Tokens.border
                border.width: activeFocus ? Tokens.focusWidth : 1
                activeFocusOnTab: opens && !cards.compact
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Attached: %1").arg(modelData.title)
                Accessible.description: modelData.details
                Accessible.onPressAction: toggle()
                Keys.onSpacePressed: toggle()

                MouseArea {
                    anchors.fill: parent
                    enabled: card.opens
                    cursorShape: card.opens ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: card.toggle()
                }
                Icon {
                    id: mark

                    x: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    width: card.picture !== "" ? 40 : 16
                    height: 16
                    name: card.picture !== "" ? "" : card.modelData.icon
                    color: Tokens.muted

                    Image {
                        visible: card.picture !== ""
                        anchors.centerIn: parent
                        width: 40
                        height: 40
                        source: card.picture
                        sourceSize.height: 80
                        fillMode: Image.PreserveAspectCrop
                        clip: true
                    }
                }
                Column {
                    id: words

                    anchors.left: mark.right
                    anchors.leftMargin: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(260, Math.max(name.implicitWidth, details.visible ? details.implicitWidth : 0))

                    Text {
                        id: name

                        width: parent.width
                        text: card.modelData.title
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        color: Tokens.text
                        font.pointSize: Tokens.textHint
                    }
                    Text {
                        id: details

                        visible: text !== ""
                        width: parent.width
                        text: card.modelData.details
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                }
                IconButton {
                    id: removeButton

                    visible: cards.removable
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    icon: "close"
                    label: qsTr("Do not attach %1").arg(card.modelData.title)
                    iconColor: Tokens.muted
                    activeFocusOnTab: !cards.compact
                    onActivated: cards.removed(card.index)
                }
            }
        }
    }
    Rectangle {
        visible: cards.open >= 0
        width: parent.width
        height: Math.min(large.visible ? 320 : 140, Math.max(large.visible ? large.height : 0, content.height) + Tokens.padSmall)
        radius: Tokens.radiusControl
        color: Tokens.canvas
        border.color: Tokens.border

        Flickable {
            anchors.fill: parent
            anchors.margins: Tokens.space
            contentHeight: large.visible ? large.height : content.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            Image {
                id: large

                visible: source.toString() !== ""
                width: Math.min(parent.width, implicitWidth)
                height: visible && implicitWidth > 0 ? implicitHeight * width / implicitWidth : 0
                source: cards.items[cards.open]?.picture ?? ""
            }
            Text {
                id: content

                visible: !large.visible
                width: parent.width
                text: cards.items[cards.open]?.text ?? ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Tokens.text
                font.pointSize: Tokens.textHint
            }
        }
    }
}
