// SPDX-License-Identifier: GPL-3.0-or-later
// How the video is made into a file, and the files made so far.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: root

    required property MediaBackend backend
    readonly property VideoEditorBackend editor: backend.editor
    signal closed

    // `next` is the tool that opens with it then, or empty.
    function run(next: string): void {
        editor.exportVideo(Preferences.videoFormat, Preferences.videoQuality, Preferences.videoHeight, next);
    }

    color: Tokens.surface

    Flickable {
        anchors.fill: parent
        contentHeight: content.implicitHeight + 2 * Tokens.padMedium
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        Column {
            id: content

            x: Tokens.padLarge
            y: Tokens.padMedium
            width: parent.width - 2 * x
            spacing: Tokens.padMedium

            Item {
                width: parent.width
                height: 32

                SectionHeader {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Export")
                }
                IconButton {
                    anchors.right: parent.right
                    icon: "close"
                    label: qsTr("Back to the settings")
                    onActivated: root.closed()
                }
            }
            PickList {
                width: parent.width
                quiet: false
                title: qsTr("Format")
                options: [["mp4", qsTr("MP4 (H.264), plays everywhere")], ["hevc", qsTr("MP4 (H.265), smaller")], ["av1", qsTr("MP4 (AV1), smallest")], ["webm", qsTr("WebM (VP9), for websites")], ["mov", qsTr("MOV (ProRes), for other editors")], ["gif", qsTr("GIF, without sound")], ["mp3", qsTr("MP3, only the sound")]].map(entry => ({
                            value: entry[0],
                            label: entry[1]
                        }))
                current: Preferences.videoFormat
                onChosen: value => Preferences.videoFormat = value
            }
            PickList {
                visible: Preferences.videoFormat !== "mp3"
                width: parent.width
                quiet: false
                title: qsTr("Size")
                options: [["0", qsTr("As the project")], ["2160", "4K (2160p)"], ["1440", "1440p"], ["1080", "1080p"], ["720", "720p"], ["480", "480p"]].map(entry => ({
                            value: entry[0],
                            label: entry[1]
                        }))
                current: String(Preferences.videoHeight)
                onChosen: value => Preferences.videoHeight = Number(value)
            }
            Segmented {
                wrapWidth: parent.width
                options: [["small", qsTr("Small")], ["middle", qsTr("Medium")], ["good", qsTr("Good")]].map(entry => ({
                            value: entry[0],
                            label: entry[1]
                        }))
                current: Preferences.videoQuality
                onChosen: value => Preferences.videoQuality = value
            }
            TextButton {
                width: parent.width
                height: 36
                primary: true
                enabled: root.editor.length > 0
                icon: "film"
                text: qsTr("Export")
                onClicked: root.run("")
            }
            Text {
                width: parent.width
                text: qsTr("It goes to Videos/Daylayer.")
                wrapMode: Text.Wrap
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            JobList {
                width: parent.width
                backend: root.backend
            }
        }
    }
}
