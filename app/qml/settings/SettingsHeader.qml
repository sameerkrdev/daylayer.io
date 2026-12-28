// SPDX-License-Identifier: GPL-3.0-or-later
// The top of the settings window's pages: back and forward, the page's name once its own heading has
// scrolled away, and at the right what belongs to the page (`content`), such as a feature's switch.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: header

    default property alias content: trailing.data
    property bool canGoBack: false
    property bool canGoForward: false
    property string title
    property bool titled: false // Whether the name shows.
    signal back
    signal forward

    implicitHeight: 52

    Rectangle {
        id: pill

        x: Tokens.padMedium
        anchors.verticalCenter: parent.verticalCenter
        width: ways.width
        height: ways.height
        radius: height / 2
        color: Tokens.surface
        border.color: Tokens.border

        Row {
            id: ways

            Way {
                icon: "back"
                label: qsTr("Back (Alt+Left)")
                enabled: header.canGoBack
                onActivated: header.back()
            }
            Rectangle {
                width: 1
                height: 14
                anchors.verticalCenter: parent.verticalCenter
                color: Tokens.border
            }
            Way {
                icon: "chevron"
                label: qsTr("Forward (Alt+Right)")
                enabled: header.canGoForward
                onActivated: header.forward()
            }
        }
    }

    component Way: IconButton {
        width: 34
        height: 28
        radius: 14
    }

    Text {
        anchors.left: pill.right
        anchors.leftMargin: Tokens.padMedium
        anchors.right: trailing.left
        anchors.verticalCenter: parent.verticalCenter
        text: header.title
        textFormat: Text.PlainText
        elide: Text.ElideRight
        color: Tokens.text
        font.pointSize: Tokens.textBody
        font.weight: Font.DemiBold
        opacity: header.titled ? 1 : 0

        Behavior on opacity {
            NumberAnimation {
                duration: 120
            }
        }
    }
    Row {
        id: trailing

        anchors.right: parent.right
        anchors.rightMargin: Tokens.padLarge
        height: parent.height
        spacing: Tokens.padSmall
    }
    // The page passes under it.
    Rectangle {
        visible: header.titled
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Tokens.border
        opacity: 0.7
    }
}
