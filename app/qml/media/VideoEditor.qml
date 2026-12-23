// SPDX-License-Identifier: GPL-3.0-or-later
// The video editor: what can be added on the left, the preview in the middle, the settings of what
// is chosen on the right, and the timeline below. Space plays, S cuts, F holds the picture, M sets
// a marker, Delete removes, the arrows step by one picture.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

FocusScope {
    id: root

    required property MediaBackend backend
    readonly property VideoEditorBackend editor: backend.editor
    readonly property var project: editor.project
    property string panel: "files"
    property string kind: "" // Of what is chosen: "clips", "texts", "pictures", "music" or none.
    property int index: -1
    readonly property var chosen: kind === "" ? null : (project[kind][index] ?? null)
    property string message: ""
    property var carried: null // The file that is dragged out of the list.
    property point carriedTo

    function choose(kind: string, index: int): void {
        root.kind = kind;
        root.index = index;
    }
    function removeChosen(): void {
        if (chosen === null)
            return;
        const kind = root.kind;
        const index = root.index;
        choose("", -1);
        editor.remove(kind, index);
    }
    function clock(seconds: real): string {
        const tenths = Math.round(seconds * 10);
        return Math.floor(tenths / 600) + ":" + String(Math.floor(tenths / 10) % 60).padStart(2, "0") + "." + tenths % 10;
    }

    focus: true
    Keys.onPressed: event => {
        const control = event.modifiers & Qt.ControlModifier;
        const shift = event.modifiers & Qt.ShiftModifier;
        const step = shift ? 1 : 1 / project.fps;
        event.accepted = true;
        if (control && event.key === Qt.Key_Z)
            shift ? editor.redo() : editor.undo();
        else if (control && event.key === Qt.Key_Y)
            editor.redo();
        else if (control && event.key === Qt.Key_E)
            editor.exportVideo(Preferences.videoFormat, Preferences.videoQuality, Preferences.videoHeight);
        else if (control && event.key === Qt.Key_D && chosen !== null)
            editor.duplicate(kind, index);
        else if (event.key === Qt.Key_Space && !control)
            editor.playOrPause();
        else if (event.key === Qt.Key_S && !control)
            editor.split(kind, index);
        else if (event.key === Qt.Key_Delete || event.key === Qt.Key_Backspace)
            removeChosen();
        else if (event.key === Qt.Key_M)
            timeline.mark();
        else if (event.key === Qt.Key_F)
            editor.freeze();
        else if (event.key === Qt.Key_Left)
            editor.seek(editor.position - step);
        else if (event.key === Qt.Key_Right)
            editor.seek(editor.position + step);
        else if (event.key === Qt.Key_Home)
            editor.seek(0);
        else if (event.key === Qt.Key_End)
            editor.seek(editor.length);
        else if (event.key === Qt.Key_Escape && kind !== "")
            choose("", -1);
        else
            event.accepted = false;
    }

    Connections {
        function onFailed(text: string) {
            root.message = text;
        }
        function onProjectChanged() {
            root.message = "";
        }

        target: root.editor
    }

    // What can be added.
    Rectangle {
        id: rail

        width: 76
        height: timeline.y
        color: Tokens.side

        Column {
            x: Tokens.space
            y: Tokens.padSmall
            width: parent.width - 2 * x
            spacing: Tokens.space
            Accessible.role: Accessible.PageTabList
            Accessible.name: qsTr("What to add")

            Repeater {
                model: [
                    {
                        panel: "files",
                        icon: "film",
                        label: qsTr("Files")
                    },
                    {
                        panel: "texts",
                        icon: "text",
                        label: qsTr("Text")
                    },
                    {
                        panel: "transitions",
                        icon: "layers",
                        label: qsTr("Transitions")
                    },
                    {
                        panel: "results",
                        icon: "folder",
                        label: qsTr("Exports")
                    }
                ]

                Rectangle {
                    id: tab

                    required property var modelData
                    readonly property bool current: root.panel === modelData.panel

                    width: parent.width
                    height: 54
                    radius: Tokens.radiusControl
                    color: current ? Tokens.selected : (tabMouse.containsMouse ? Tokens.elevated : "transparent")
                    border.color: activeFocus ? Tokens.focus : "transparent"
                    border.width: activeFocus ? Tokens.focusWidth : 0
                    activeFocusOnTab: true
                    Accessible.role: Accessible.PageTab
                    Accessible.name: modelData.label
                    Accessible.selected: current
                    Accessible.onPressAction: root.panel = modelData.panel
                    Keys.onSpacePressed: root.panel = modelData.panel

                    Icon {
                        y: 9
                        anchors.horizontalCenter: parent.horizontalCenter
                        name: tab.modelData.icon
                        color: Tokens.text
                    }
                    Text {
                        y: 32
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: tab.modelData.label
                        color: tab.current ? Tokens.text : Tokens.muted
                        font.pointSize: 8
                    }
                    MouseArea {
                        id: tabMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.panel = tab.modelData.panel
                    }
                }
            }
        }
    }
    Rectangle {
        id: shelf

        x: rail.width
        width: 260
        height: timeline.y
        color: Tokens.surface

        Flickable {
            anchors.fill: parent
            contentHeight: shelfContent.implicitHeight + 2 * Tokens.padMedium
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: shelfContent

                x: Tokens.padMedium
                y: Tokens.padMedium
                width: parent.width - 2 * x
                spacing: Tokens.padMedium

                Column {
                    visible: root.panel === "files"
                    width: parent.width
                    spacing: Tokens.padMedium

                    TextButton {
                        primary: true
                        icon: "plus"
                        text: qsTr("Bring in files")
                        onClicked: root.editor.chooseFiles()
                    }
                    Text {
                        width: parent.width
                        text: root.editor.files.length === 0 ? qsTr("Or drop videos, pictures and music here. Your files are not changed and stay on this computer.") : qsTr("Click a file to add it to the end of the video, or drag it to its place on the timeline.")
                        wrapMode: Text.Wrap
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                    Repeater {
                        model: root.editor.files

                        Rectangle {
                            id: file

                            required property var modelData

                            width: shelfContent.width
                            height: 60
                            radius: Tokens.radiusControl
                            color: fileMouse.containsMouse ? Tokens.elevated : Tokens.canvas
                            border.color: activeFocus ? Tokens.focus : Tokens.border
                            border.width: activeFocus ? Tokens.focusWidth : 1
                            activeFocusOnTab: true
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Add %1 to the video").arg(modelData.name)
                            Accessible.onPressAction: root.editor.place(modelData.file, false)
                            Keys.onSpacePressed: root.editor.place(modelData.file, false)

                            MouseArea {
                                id: fileMouse

                                anchors.fill: parent
                                hoverEnabled: true
                                property point begin
                                property bool dragged: false

                                function spot(): var {
                                    const over = root.carriedTo.y > timeline.y;
                                    return over ? timeline.spotAt(root.carriedTo.x, root.carriedTo.y - timeline.y, file.modelData.kind === "sound") : null;
                                }

                                cursorShape: Qt.PointingHandCursor
                                preventStealing: true
                                onPressed: mouse => {
                                    begin = Qt.point(mouse.x, mouse.y);
                                    dragged = false;
                                }
                                onPositionChanged: mouse => {
                                    if (!pressed || (!dragged && Math.hypot(mouse.x - begin.x, mouse.y - begin.y) < 6))
                                        return;
                                    dragged = true;
                                    root.carriedTo = mapToItem(root, mouse.x, mouse.y);
                                    root.carried = file.modelData;
                                    timeline.hover(spot());
                                }
                                onReleased: {
                                    if (!dragged)
                                        root.editor.place(file.modelData.file, false);
                                    else
                                        root.editor.placeAt(file.modelData.file, spot() ?? {});
                                    root.carried = null;
                                    timeline.hover(null);
                                }
                                onCanceled: {
                                    root.carried = null;
                                    timeline.hover(null);
                                }
                            }
                            Rectangle {
                                x: 6
                                y: 6
                                width: 72
                                height: 48
                                radius: 6
                                color: Tokens.fill
                                clip: true

                                Icon {
                                    anchors.centerIn: parent
                                    visible: thumbnail.status !== Image.Ready
                                    name: file.modelData.kind === "sound" ? "sound" : "film"
                                    color: Tokens.muted
                                }
                                Image {
                                    id: thumbnail

                                    anchors.fill: parent
                                    asynchronous: true
                                    sourceSize.width: 160
                                    fillMode: Image.PreserveAspectCrop
                                    source: file.modelData.picture
                                    Accessible.ignored: true
                                }
                            }
                            Text {
                                x: 86
                                y: 8
                                width: parent.width - x - 6
                                text: file.modelData.name
                                textFormat: Text.PlainText
                                elide: Text.ElideMiddle
                                color: Tokens.text
                                font.pointSize: Tokens.textHint
                            }
                            Text {
                                x: 86
                                y: 32
                                text: file.modelData.seconds > 0 ? root.clock(file.modelData.seconds) : qsTr("Picture")
                                color: Tokens.muted
                                font.pointSize: Tokens.textHint
                            }
                            Row {
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.margins: 2

                                IconButton {
                                    visible: file.modelData.kind !== "sound"
                                    icon: "toFront"
                                    label: qsTr("Put it over the video, at the playhead")
                                    onActivated: root.editor.place(file.modelData.file, true)
                                }
                                IconButton {
                                    icon: "close"
                                    label: qsTr("Take it off this list")
                                    onActivated: root.editor.forget(file.modelData.file)
                                }
                            }
                        }
                    }
                }
                Column {
                    visible: root.panel === "texts"
                    width: parent.width
                    spacing: Tokens.padMedium

                    TextButton {
                        primary: true
                        icon: "text"
                        text: qsTr("Add text")
                        onClicked: {
                            root.editor.addText();
                            root.choose("texts", root.project.texts.length - 1);
                        }
                    }
                    TextButton {
                        icon: "note"
                        text: qsTr("Subtitles from a file")
                        onClicked: root.editor.chooseSubtitles()
                    }
                    Text {
                        width: parent.width
                        text: qsTr("Text starts at the playhead. Drag it in the preview to move it.")
                        wrapMode: Text.Wrap
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                }
                Column {
                    visible: root.panel === "transitions"
                    width: parent.width
                    spacing: Tokens.space

                    Text {
                        width: parent.width
                        text: root.kind === "clips" && root.index < root.project.clips.length - 1 ? qsTr("From the chosen clip to the next one:") : qsTr("Choose a clip that has another one after it.")
                        wrapMode: Text.Wrap
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                    Repeater {
                        model: [["", qsTr("None, a cut")], ["fade", qsTr("Fade")], ["dissolve", qsTr("Dissolve")], ["fadeblack", qsTr("Through black")], ["fadewhite", qsTr("Through white")], ["wipeleft", qsTr("Wipe left")], ["wiperight", qsTr("Wipe right")], ["slideleft", qsTr("Slide left")], ["slideright", qsTr("Slide right")], ["slideup", qsTr("Slide up")], ["slidedown", qsTr("Slide down")], ["circleopen", qsTr("Circle")], ["zoomin", qsTr("Zoom in")], ["pixelize", qsTr("Pixels")], ["wipeup", qsTr("Wipe up")], ["wipedown", qsTr("Wipe down")], ["smoothleft", qsTr("Soft wipe left")], ["smoothright", qsTr("Soft wipe right")], ["smoothup", qsTr("Soft wipe up")], ["smoothdown", qsTr("Soft wipe down")], ["circleclose", qsTr("Circle, closing")], ["radial", qsTr("Clock")], ["hblur", qsTr("Blur")], ["diagtl", qsTr("Corner")], ["hlslice", qsTr("Slices")], ["coverleft", qsTr("Cover")], ["revealleft", qsTr("Reveal")], ["squeezeh", qsTr("Squeeze")]]

                        NavItem {
                            required property var modelData

                            enabled: root.kind === "clips" && root.index < root.project.clips.length - 1
                            dimmed: !enabled
                            icon: "layers"
                            label: modelData[1]
                            current: enabled && root.chosen?.transition === modelData[0]
                            onSelected: root.editor.change("clips", root.index, {
                                transition: modelData[0]
                            })
                        }
                    }
                }
                Column {
                    visible: root.panel === "results"
                    width: parent.width
                    spacing: Tokens.padMedium

                    SectionHeader {
                        text: qsTr("Export")
                    }
                    PickList {
                        width: parent.width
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
                        options: [
                            {
                                value: "small",
                                label: qsTr("Small")
                            },
                            {
                                value: "middle",
                                label: qsTr("Middle")
                            },
                            {
                                value: "good",
                                label: qsTr("Good")
                            }
                        ]
                        current: Preferences.videoQuality
                        onChosen: value => Preferences.videoQuality = value
                    }
                    Text {
                        width: parent.width
                        text: qsTr("It goes to Videos/Daylayer.")
                        wrapMode: Text.Wrap
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                    TextButton {
                        primary: true
                        enabled: root.editor.length > 0
                        icon: "film"
                        text: qsTr("Export")
                        onClicked: root.editor.exportVideo(Preferences.videoFormat, Preferences.videoQuality, Preferences.videoHeight)
                    }
                    JobList {
                        width: parent.width
                        backend: root.backend
                    }
                }
            }
        }
    }

    // The preview.
    Item {
        id: stage

        x: shelf.x + shelf.width
        width: parent.width - x - settings.width
        height: timeline.y

        MouseArea {
            anchors.fill: parent
            onClicked: {
                root.forceActiveFocus();
                root.choose("", -1);
            }
        }
        Rectangle {
            id: screen

            readonly property real shape: root.project.width / root.project.height
            readonly property real roomWidth: stage.width - 2 * Tokens.padLarge
            readonly property real roomHeight: transport.y - 2 * Tokens.padMedium

            width: Math.min(roomWidth, roomHeight * shape)
            height: width / shape
            x: (stage.width - width) / 2
            y: Tokens.padMedium + (roomHeight - height) / 2
            color: root.project.background

            VideoView {
                anchors.fill: parent
                picture: root.editor.picture
                Accessible.role: Accessible.Graphic
                Accessible.name: qsTr("Preview of the video")
            }
            Text {
                visible: root.project.clips.length === 0
                anchors.centerIn: parent
                width: parent.width - 2 * Tokens.padLarge
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: qsTr("Bring in a file and click it to start")
                color: "#FFFFFF"
                style: Text.Outline
                styleColor: "#000000"
                font.pointSize: Tokens.textBody
            }
            MouseArea {
                enabled: root.kind === "texts" || root.kind === "pictures"
                anchors.fill: parent
                cursorShape: enabled ? Qt.SizeAllCursor : Qt.ArrowCursor
                onPositionChanged: mouse => root.editor.change(root.kind, root.index, {
                        x: Math.max(0, Math.min(1, mouse.x / width)),
                        y: Math.max(0, Math.min(1, mouse.y / height))
                    })
            }
        }
        Text {
            visible: root.message !== ""
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: transport.top
            width: parent.width - 2 * Tokens.padLarge
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: root.message
            textFormat: Text.PlainText
            color: Tokens.error
            font.pointSize: Tokens.textHint
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }
        Item {
            id: transport

            y: parent.height - height
            width: parent.width
            height: 48

            Row {
                anchors.centerIn: parent
                spacing: Tokens.space

                IconButton {
                    icon: "toStart"
                    label: qsTr("To the start (Home)")
                    onActivated: root.editor.seek(0)
                }
                IconButton {
                    icon: "back"
                    label: qsTr("One picture back (Left)")
                    onActivated: root.editor.seek(root.editor.position - 1 / root.project.fps)
                }
                IconButton {
                    primary: true
                    icon: root.editor.playing ? "pause" : "play"
                    label: root.editor.playing ? qsTr("Pause (Space)") : qsTr("Play (Space)")
                    enabled: root.editor.length > 0
                    onActivated: root.editor.playOrPause()
                }
                IconButton {
                    icon: "chevron"
                    label: qsTr("One picture on (Right)")
                    onActivated: root.editor.seek(root.editor.position + 1 / root.project.fps)
                }
                IconButton {
                    icon: "camera"
                    label: qsTr("Open this picture in the image editor")
                    enabled: root.editor.length > 0
                    onActivated: root.editor.takePicture()
                }
            }
            Text {
                anchors.right: parent.right
                anchors.rightMargin: Tokens.padLarge
                anchors.verticalCenter: parent.verticalCenter
                text: root.clock(root.editor.position) + " / " + root.clock(root.editor.length)
                color: Tokens.muted
                font.pointSize: Tokens.textHint
                font.features: ({
                        "tnum": 1
                    })
            }
        }
    }

    ClipSettings {
        id: settings

        x: parent.width - width
        width: 280
        height: timeline.y
        editor: root.editor
        project: root.project
        kind: root.chosen === null ? "" : root.kind
        index: root.index
        chosen: root.chosen
        onRemoved: root.removeChosen()
        onMoved: to => {
            root.editor.move(root.index, to);
            root.choose("clips", to);
        }
    }
    VideoTimeline {
        id: timeline

        y: parent.height - height
        width: parent.width
        height: Math.min(360, parent.height * 0.44)
        editor: root.editor
        project: root.project
        kind: root.kind
        index: root.index
        onChosen: (kind, index) => {
            root.forceActiveFocus();
            root.choose(kind, index);
        }
        onRemoved: root.removeChosen()
    }
    DropArea {
        anchors.fill: parent
        function spot(drag: var): var {
            if (drag.y < timeline.y)
                return null;
            const sound = /\.(mp3|m4a|aac|wav|flac|ogg|oga|opus|wma)$/i.test(drag.urls[0]);
            return timeline.spotAt(drag.x, drag.y - timeline.y, sound);
        }

        onEntered: drag => drag.accepted = drag.hasUrls
        onPositionChanged: drag => timeline.hover(spot(drag))
        onExited: timeline.hover(null)
        onDropped: drop => {
            root.editor.bring(drop.urls, spot(drop) ?? {});
            timeline.hover(null);
        }
    }
    // A file that is dragged out of the list.
    Rectangle {
        visible: root.carried !== null
        x: root.carriedTo.x + 8
        y: root.carriedTo.y + 8
        width: Math.min(200, carriedName.implicitWidth + 16)
        height: 28
        radius: Tokens.radiusControl
        color: Tokens.accentFill
        opacity: 0.9

        Text {
            id: carriedName

            x: 8
            width: parent.width - 16
            anchors.verticalCenter: parent.verticalCenter
            text: root.carried?.name ?? ""
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
            color: Tokens.onAccent
            font.pointSize: Tokens.textHint
        }
    }
}
