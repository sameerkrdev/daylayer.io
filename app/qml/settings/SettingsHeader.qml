// SPDX-License-Identifier: GPL-3.0-or-later
// The top of the settings window's pages: back, where this page is, and the search for a
// setting. `trail` is a list of {label, page}, this page last; those without a page only say
// what the next one belongs to.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: header

    property bool canGoBack: false
    property var trail: []
    signal back
    signal opened(string page)
    signal searchWanted

    implicitHeight: 48

    IconButton {
        id: backButton

        x: Tokens.padMedium
        anchors.verticalCenter: parent.verticalCenter
        icon: "back"
        label: qsTr("Back (Alt+Left)")
        enabled: header.canGoBack
        onActivated: header.back()
    }
    Row {
        anchors.left: backButton.right
        anchors.leftMargin: Tokens.padSmall
        anchors.right: searchButton.left
        anchors.verticalCenter: parent.verticalCenter
        spacing: Tokens.space
        clip: true

        Repeater {
            model: header.trail

            Row {
                id: step

                required property var modelData
                required property int index
                readonly property bool last: index === header.trail.length - 1
                readonly property bool leads: !last && modelData.page !== ""

                spacing: Tokens.space

                Icon {
                    visible: step.index > 0
                    anchors.verticalCenter: parent.verticalCenter
                    width: 14
                    height: 14
                    name: "chevron"
                    color: Tokens.muted
                }
                Rectangle {
                    width: words.implicitWidth + 2 * Tokens.space
                    height: words.implicitHeight + Tokens.space
                    radius: Tokens.radiusControl
                    color: stepMouse.containsMouse ? Tokens.elevated : "transparent"
                    border.color: activeFocus ? Tokens.focus : "transparent"
                    border.width: activeFocus ? Tokens.focusWidth : 0
                    activeFocusOnTab: step.leads
                    Accessible.role: step.leads ? Accessible.Link : Accessible.StaticText
                    Accessible.name: step.modelData.label
                    Accessible.onPressAction: header.opened(step.modelData.page)
                    Keys.onSpacePressed: header.opened(step.modelData.page)
                    Keys.onReturnPressed: header.opened(step.modelData.page)

                    Text {
                        id: words

                        anchors.centerIn: parent
                        text: step.modelData.label
                        textFormat: Text.PlainText
                        color: step.last ? Tokens.text : Tokens.muted
                        font.pointSize: Tokens.textBody
                        font.weight: step.last ? Font.DemiBold : Font.Normal
                    }
                    MouseArea {
                        id: stepMouse

                        anchors.fill: parent
                        enabled: step.leads
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: header.opened(step.modelData.page)
                    }
                }
            }
        }
    }
    TextButton {
        id: searchButton

        anchors.right: parent.right
        anchors.rightMargin: Tokens.padLarge
        anchors.verticalCenter: parent.verticalCenter
        width: Math.max(implicitWidth, Math.min(320, header.width / 5)) // Grows with the window.
        icon: "search"
        text: qsTr("Search")
        label: qsTr("Search all settings (Ctrl+F)")
        onClicked: header.searchWanted()
    }
}
