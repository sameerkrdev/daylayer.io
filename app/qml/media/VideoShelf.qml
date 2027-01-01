// SPDX-License-Identifier: GPL-3.0-or-later
// What can be added to the video, one `panel` at a time: files, downloads, text, transitions or
// sound. A file is clicked to add it at the end, or dragged to its place on the timeline.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: root

    required property MediaBackend backend
    required property VideoEditorBackend editor
    required property var project
    required property string panel
    required property string kind // Of what is chosen on the timeline.
    required property int index
    readonly property var chosen: kind === "clips" ? (project.clips[index] ?? null) : null
    readonly property bool joins: chosen !== null && index < project.clips.length - 1
    // From the downloader and the screen recorder, as RecentThings gives them.
    property var recent: []
    readonly property var downloads: backend.saved.filter(one => !one.folder && ["video", "sound", "image"].includes(backend.kindOf(one.path)))
    signal textAdded
    signal carried(string file, string name, bool sound, point at)
    signal dropped(string file, bool sound, point at)
    signal letGo

    function readRecent(): void {
        recent = RecentThings.newest(["download", "recording"], 6).filter(one => one.film !== "");
    }

    color: Tokens.surface
    onPanelChanged: readRecent()
    Component.onCompleted: readRecent()
    Window.onActiveChanged: if (Window.active)
        readRecent()

    component Hint: Text {
        width: parent?.width ?? 0
        wrapMode: Text.Wrap
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }
    component Tiles: Grid {
        readonly property real room: (width - spacing) / 2

        width: parent?.width ?? 0
        columns: 2
        spacing: Tokens.padSmall
        rowSpacing: Tokens.padMedium
    }
    // One of the files that are brought in.
    component Brought: FileTile {
        id: brought

        required property var modelData

        width: (parent as Tiles)?.room ?? 0
        picture: modelData.picture
        icon: modelData.kind === "sound" ? "sound" : "film"
        seconds: modelData.seconds
        name: modelData.name
        label: qsTr("Add %1 to the video").arg(modelData.name)
        onChosen: root.editor.place(modelData.file, false)
        onCarried: at => root.carried(modelData.file, modelData.name, modelData.kind === "sound", at)
        onDropped: at => root.dropped(modelData.file, modelData.kind === "sound", at)
        onLetGo: root.letGo()

        SmallButton {
            visible: brought.modelData.kind !== "sound"
            icon: "toFront"
            label: qsTr("Put it over the video, at the playhead")
            onActivated: root.editor.place(brought.modelData.file, true)
        }
        SmallButton {
            icon: "close"
            label: qsTr("Take it off this list")
            onActivated: root.editor.forget(brought.modelData.file)
        }
    }
    component SmallButton: IconButton {
        width: 24
        height: 24
        bordered: true
        opacity: (parent?.parent as FileTile)?.inUse || activeFocus ? 1 : 0
    }
    // One of another tool.
    component Other: FileTile {
        required property string path

        readonly property bool sound: root.backend.kindOf(path) === "sound"

        width: (parent as Tiles)?.room ?? 0
        icon: sound ? "sound" : "film"
        lines: 2
        label: qsTr("Add %1 to the video").arg(name)
        onChosen: root.editor.add(path, {
            kind: "end"
        })
        onCarried: at => root.carried(path, name, sound, at)
        onDropped: at => root.dropped(path, sound, at)
        onLetGo: root.letGo()
    }

    Flickable {
        anchors.fill: parent
        contentHeight: content.implicitHeight + 2 * Tokens.padMedium
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        Column {
            id: content

            x: Tokens.padMedium
            y: Tokens.padMedium
            width: parent.width - 2 * x
            spacing: Tokens.padMedium

            TextButton {
                visible: root.panel === "files" || root.panel === "sound"
                width: parent.width
                height: 36
                primary: true
                icon: "plus"
                text: root.panel === "sound" ? qsTr("Bring in music") : qsTr("Bring in files")
                onClicked: root.editor.chooseFiles()
            }
            Hint {
                readonly property int count: tiles.count

                visible: root.panel === "files" || root.panel === "sound"
                text: count > 0 ? qsTr("Click one to add it, or drag it to its place below.") : root.panel === "sound" ? qsTr("Or drop music here. It starts at the playhead.") : qsTr("Or drop videos, pictures and music here. Your files are not changed and stay on this computer.")
            }
            Tiles {
                visible: tiles.count > 0 && (root.panel === "files" || root.panel === "sound")

                Repeater {
                    id: tiles

                    model: root.editor.files.filter(file => root.panel !== "sound" || file.kind === "sound")
                    delegate: Brought {}
                }
            }
            SectionHeader {
                visible: root.panel === "files" && root.recent.length > 0
                text: qsTr("From your other tools")
            }
            Tiles {
                visible: root.panel === "files" && root.recent.length > 0

                Repeater {
                    model: root.panel === "files" ? root.recent : []

                    delegate: Other {
                        required property var modelData

                        path: modelData.path
                        picture: modelData.picture
                        film: modelData.film
                        name: modelData.what + ", " + modelData.when
                        label: qsTr("Add %1 to the video").arg(modelData.title)
                    }
                }
            }

            Column {
                visible: root.panel === "download"
                width: parent.width
                spacing: Tokens.padMedium

                Hint {
                    text: qsTr("Paste the address of a video or a song. The downloader shows what there is, and hands it back with “Use in…”.")
                }
                TextArea {
                    id: address

                    width: parent.width
                    singleLine: true
                    label: qsTr("Web address")
                    onAccepted: find.clicked()
                }
                TextButton {
                    id: find

                    width: parent.width
                    primary: true
                    icon: "download"
                    text: address.text.trim() === "" ? qsTr("Open the downloader") : qsTr("Find it")
                    onClicked: root.backend.toDownloader(address.text.trim())
                }
                SectionHeader {
                    visible: root.downloads.length > 0
                    text: qsTr("Downloaded before")
                }
                Tiles {
                    Repeater {
                        model: root.panel === "download" ? root.downloads : []

                        delegate: Other {
                            required property var modelData

                            path: modelData.path
                            picture: modelData.picture ?? ""
                            film: root.backend.kindOf(modelData.path) === "video" ? modelData.path : ""
                            seconds: modelData.seconds ?? 0
                            name: modelData.title
                        }
                    }
                }
            }

            Column {
                visible: root.panel === "text"
                width: parent.width
                spacing: Tokens.padMedium

                TextButton {
                    width: parent.width
                    height: 36
                    primary: true
                    icon: "text"
                    text: qsTr("Add text")
                    onClicked: root.textAdded()
                }
                Hint {
                    text: qsTr("Text starts at the playhead. Drag it in the preview to move it.")
                }
                SectionHeader {
                    text: qsTr("Subtitles")
                }
                TextButton {
                    width: parent.width
                    enabled: root.project.clips.length > 0
                    icon: root.editor.listening ? "close" : "microphone"
                    text: root.editor.listening ? qsTr("Writing it down… Stop") : qsTr("From what is said")
                    label: root.editor.listening ? qsTr("Stop writing down what is said") : text
                    onClicked: root.editor.listening ? root.editor.stopListening() : root.editor.listenForSubtitles()
                }
                TextButton {
                    width: parent.width
                    icon: "note"
                    text: qsTr("From a file")
                    onClicked: root.editor.chooseSubtitles()
                }
                Hint {
                    text: qsTr("What is said is written down on this computer, with the speech model of Dictation.")
                }
            }

            Column {
                visible: root.panel === "transitions"
                width: parent.width
                spacing: Tokens.space

                Hint {
                    text: root.joins ? qsTr("From the chosen clip to the next one:") : qsTr("Choose a clip that has another one after it.")
                }
                Repeater {
                    model: [["", qsTr("None, a cut")], ["fade", qsTr("Fade")], ["dissolve", qsTr("Dissolve")], ["fadeblack", qsTr("Through black")], ["fadewhite", qsTr("Through white")], ["wipeleft", qsTr("Wipe left")], ["wiperight", qsTr("Wipe right")], ["slideleft", qsTr("Slide left")], ["slideright", qsTr("Slide right")], ["slideup", qsTr("Slide up")], ["slidedown", qsTr("Slide down")], ["circleopen", qsTr("Circle")], ["zoomin", qsTr("Zoom in")], ["pixelize", qsTr("Pixels")], ["wipeup", qsTr("Wipe up")], ["wipedown", qsTr("Wipe down")], ["smoothleft", qsTr("Soft wipe left")], ["smoothright", qsTr("Soft wipe right")], ["smoothup", qsTr("Soft wipe up")], ["smoothdown", qsTr("Soft wipe down")], ["circleclose", qsTr("Circle, closing")], ["radial", qsTr("Clock")], ["hblur", qsTr("Blur")], ["diagtl", qsTr("Corner")], ["hlslice", qsTr("Slices")], ["coverleft", qsTr("Cover")], ["revealleft", qsTr("Reveal")], ["squeezeh", qsTr("Squeeze")]]

                    NavItem {
                        required property var modelData

                        enabled: root.joins
                        dimmed: !enabled
                        icon: "swap"
                        label: modelData[1]
                        current: enabled && root.chosen?.transition === modelData[0]
                        onSelected: root.editor.change("clips", root.index, {
                            transition: modelData[0]
                        })
                    }
                }
            }
        }
    }
}
