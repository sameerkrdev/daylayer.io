// SPDX-License-Identifier: GPL-3.0-or-later
// A web address, what is behind it, and a button for each quality and format there is.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: root

    required property MediaBackend backend
    readonly property var found: backend.found
    readonly property bool ready: found.title !== undefined
    readonly property var kinds: [
        {
            value: "videos",
            label: qsTr("Video")
        },
        {
            value: "silent",
            label: qsTr("Video, no sound")
        },
        {
            value: "sounds",
            label: qsTr("Sound only")
        },
        {
            value: "pictures",
            label: qsTr("Pictures")
        }
    ].filter(kind => (found[kind.value] ?? []).length > 0)
    property string wanted: "videos"
    readonly property string kind: kinds.some(kind => kind.value === wanted) ? wanted : (kinds[0]?.value ?? "")
    property bool subtitles: false
    property string message: ""

    function clock(seconds: real): string {
        const whole = Math.round(seconds);
        const two = number => String(number).padStart(2, "0");
        const hours = Math.floor(whole / 3600);
        const minutes = Math.floor(whole / 60) % 60;
        return hours > 0 ? hours + ":" + two(minutes) + ":" + two(whole % 60) : minutes + ":" + two(whole % 60);
    }
    function look(): void {
        message = "";
        backend.lookUp(link.text);
    }

    spacing: Tokens.padLarge

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            Row {
                width: parent.width
                spacing: Tokens.padSmall

                TextArea {
                    id: link

                    width: parent.width - paste.width - get.width - 2 * parent.spacing
                    singleLine: true
                    label: qsTr("Paste a web address")
                    onAccepted: root.look()
                }
                TextButton {
                    id: paste

                    height: link.height
                    icon: "clipboard"
                    text: qsTr("Paste")
                    onClicked: link.pasteOver()
                }
                TextButton {
                    id: get

                    height: link.height
                    primary: true
                    enabled: root.backend.missing === "" && !root.backend.looking && link.text.trim() !== ""
                    text: root.backend.looking ? qsTr("Looking...") : qsTr("Get video")
                    onClicked: root.look()
                }
            }
            Text {
                width: parent.width
                text: qsTr("Works with YouTube, TikTok, Instagram, Facebook, X, Vimeo and many more. Some need you to be signed in, which is not possible here.")
                wrapMode: Text.WordWrap
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
        }
    }
    Text {
        visible: text !== ""
        width: parent.width
        text: root.message || (root.found.problem ?? "")
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Tokens.error
        font.pointSize: Tokens.textBody
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    Card {
        visible: root.ready
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Item {
                width: parent.width
                height: Math.max(picture.height, facts.implicitHeight)

                Rectangle {
                    id: picture

                    width: 230
                    height: 130
                    radius: Tokens.radiusControl
                    color: Tokens.fill
                    clip: true

                    Image {
                        anchors.fill: parent
                        source: root.found.picture ?? ""
                        fillMode: Image.PreserveAspectCrop
                    }
                    Rectangle {
                        visible: (root.found.seconds ?? 0) > 0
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
                            text: root.clock(root.found.seconds ?? 0)
                            color: "white"
                            font.pointSize: Tokens.textHint
                            font.weight: Font.Medium
                        }
                    }
                }
                Column {
                    id: facts

                    x: picture.width + Tokens.padMedium
                    width: parent.width - x
                    spacing: Tokens.space

                    Text {
                        width: parent.width
                        text: root.found.title ?? ""
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        color: Tokens.text
                        font.pointSize: Tokens.textBody + 1
                        font.weight: Font.DemiBold
                    }
                    Text {
                        width: parent.width
                        text: [root.found.who, root.found.site].filter(part => part).join(" · ")
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Tokens.muted
                        font.pointSize: Tokens.textBody
                    }
                    Text {
                        visible: (root.found.height ?? 0) > 0
                        text: qsTr("Up to %1").arg(root.found.height >= 2160 ? "4K" : root.found.height + "p")
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                    TextButton {
                        visible: (root.found.sounds ?? []).length > 0 || (root.found.videos ?? []).length > 0
                        icon: "sound"
                        text: qsTr("Download as MP3")
                        onClicked: root.message = root.backend.download("sound", false)
                    }
                }
            }
            Segmented {
                options: root.kinds
                current: root.kind
                onChosen: value => root.wanted = value
            }
            SettingRow {
                visible: root.found.subtitles === true && root.kind === "videos"
                icon: "text"
                title: qsTr("Subtitles as well")
                description: qsTr("As an SRT file beside the video.")

                Toggle {
                    label: qsTr("Subtitles as well")
                    checked: root.subtitles
                    onToggled: value => root.subtitles = value
                }
            }
            Column {
                width: parent.width

                Repeater {
                    model: root.found[root.kind] ?? []

                    Item {
                        id: row

                        required property var modelData
                        required property int index

                        width: parent.width
                        height: 54

                        Divider {
                            visible: row.index > 0
                        }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2

                            Row {
                                spacing: Tokens.padSmall

                                Text {
                                    text: row.modelData.name
                                    textFormat: Text.PlainText
                                    color: Tokens.text
                                    font.pointSize: Tokens.textBody
                                    font.weight: Font.Medium
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: row.modelData.kind
                                    textFormat: Text.PlainText
                                    color: Tokens.muted
                                    font.pointSize: Tokens.textHint
                                }
                            }
                            Text {
                                visible: text !== ""
                                text: row.modelData.size
                                color: Tokens.muted
                                font.pointSize: Tokens.textHint
                            }
                        }
                        TextButton {
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            primary: true
                            icon: "download"
                            text: qsTr("Download")
                            label: qsTr("Download %1 %2").arg(row.modelData.name).arg(row.modelData.kind)
                            onClicked: {
                                if (root.kind === "pictures")
                                    root.backend.savePictureFrom(row.modelData.url);
                                else
                                    root.message = root.backend.download(row.modelData.format, root.subtitles && root.kind === "videos");
                            }
                        }
                    }
                }
            }
        }
    }
}
