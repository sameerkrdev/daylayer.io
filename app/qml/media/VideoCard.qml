// SPDX-License-Identifier: GPL-3.0-or-later
// A picture with rounded corners and how long the video or sound is. Without a picture it shows
// an icon.
import QtQuick
import Daylayer

Rectangle {
    id: card

    property string picture
    property real seconds: 0
    property string icon: "film"
    default property alias content: inner.data

    // "1:02:10" or "0:38".
    function clock(seconds: real): string {
        const whole = Math.round(seconds);
        const two = number => String(number).padStart(2, "0");
        const hours = Math.floor(whole / 3600);
        const minutes = Math.floor(whole / 60) % 60;
        return hours > 0 ? hours + ":" + two(minutes) + ":" + two(whole % 60) : minutes + ":" + two(whole % 60);
    }

    radius: Tokens.radiusControl
    color: Tokens.fill
    clip: true

    Icon {
        anchors.centerIn: parent
        name: card.icon
        color: Tokens.muted
    }
    Image {
        anchors.fill: parent
        source: card.picture
        fillMode: Image.PreserveAspectCrop
        Accessible.ignored: true
    }
    Item {
        id: inner

        anchors.fill: parent
    }
    Rectangle {
        visible: card.seconds > 0
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 6
        width: long_.implicitWidth + 10
        height: long_.implicitHeight + 4
        radius: 4
        color: "#CC000000"

        Text {
            id: long_

            anchors.centerIn: parent
            text: card.clock(card.seconds)
            color: "white"
            font.pointSize: Tokens.textHint
            font.weight: Font.Medium
        }
    }
}
