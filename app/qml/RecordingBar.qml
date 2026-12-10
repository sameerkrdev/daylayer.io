// SPDX-License-Identifier: GPL-3.0-or-later
// Small recording control: elapsed time and Stop. On GNOME Wayland the desktop places this
// window and it is recorded when it lies inside the recorded area.
import QtQuick
import Daylayer

Window {
    id: root

    required property CaptureController controller
    property int seconds: 0

    function clock(total) {
        const pad = n => String(n).padStart(2, "0");
        return pad(Math.floor(total / 3600)) + ":" + pad(Math.floor(total / 60) % 60) + ":" + pad(total % 60);
    }

    title: qsTr("Daylayer recording")
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    width: row.implicitWidth + 2 * Tokens.padMedium
    height: 44
    color: Tokens.surface

    Connections {
        function onRecordingChanged() {
            if (root.controller.recording)
                root.seconds = 0;
        }

        target: root.controller
    }

    Timer {
        interval: 1000
        repeat: true
        running: root.controller.recording
        onTriggered: root.seconds += 1
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: Tokens.border
        radius: Tokens.radiusControl
    }

    Row {
        id: row

        anchors.centerIn: parent
        spacing: Tokens.padSmall

        Rectangle {
            visible: root.controller.recording
            anchors.verticalCenter: parent.verticalCenter
            width: 10
            height: 10
            radius: 5
            color: Tokens.error
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.controller.recording ? root.clock(root.seconds) : root.controller.status
            color: Tokens.text
            font.pointSize: Tokens.textBody
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
        Rectangle {
            visible: root.controller.recording
            anchors.verticalCenter: parent.verticalCenter
            width: stopText.implicitWidth + 2 * Tokens.padMedium
            height: 30
            radius: Tokens.radiusControl
            color: Tokens.error
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Stop recording")
            Accessible.onPressAction: root.controller.stopRecording()

            Text {
                id: stopText

                anchors.centerIn: parent
                text: qsTr("Stop")
                color: Tokens.surface
                font.pointSize: Tokens.textBody
            }
            MouseArea {
                anchors.fill: parent
                onClicked: root.controller.stopRecording()
            }
        }
    }
}
