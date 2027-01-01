// SPDX-License-Identifier: GPL-3.0-or-later
// The video editor: the project at the top, what can be added on the left, the preview in the
// middle, the settings of what is chosen or the export on the right, and the timeline below. Space
// plays, S cuts, F holds the picture, M sets a marker, Delete removes, the arrows step by one
// picture.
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
    property bool exporting: false // The export is on the right, in place of the settings.
    property var carried: null // The name of the file that is dragged out of the list.
    property point carriedTo

    function choose(kind: string, index: int): void {
        root.kind = kind;
        root.index = index;
        if (kind !== "")
            exporting = false;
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
        const whole = Math.floor(seconds + 0.05);
        return Math.floor(whole / 60) + ":" + String(whole % 60).padStart(2, "0");
    }
    // Where on the timeline something from the list would land; null if not on it.
    function spotFor(sound: bool, at: point): var {
        return at.y > timeline.y ? timeline.spotAt(at.x, at.y - timeline.y, sound) : null;
    }
    function letGo(): void {
        carried = null;
        timeline.hover(null);
    }
    function useIn(id: string): void {
        if (id === "download")
            backend.toDownloader("");
        else if (id === "picture")
            editor.takePicture();
        else if (id === "subtitles")
            editor.listenForSubtitles();
        else if (id === "tools") {
            exporting = true;
            exportPanel.run("file-tools");
        } else
            UseIn.send(id, editor.path);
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
        else if (control && event.key === Qt.Key_E) {
            exporting = true;
            exportPanel.run("");
        } else if (control && event.key === Qt.Key_D && chosen !== null)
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

    AppBar {
        id: bar

        note: root.message !== "" ? root.message : root.editor.listening ? qsTr("Writing down what is said…") : root.editor.path === "" ? root.editor.name : root.editor.saved ? qsTr("%1, saved by itself").arg(root.editor.name) : qsTr("%1, saving…").arg(root.editor.name)
        alert: root.message !== ""

        PickList {
            anchors.verticalCenter: parent?.verticalCenter
            quiet: false
            opens: false
            icon: "folder"
            text: qsTr("Projects")
            title: qsTr("Projects")
            label: title
            current: root.editor.path
            onOpenChanged: if (open)
                options = [[":new", qsTr("New project")], [":open", qsTr("Open a project from a file…")]].concat(root.editor.projects().map(one => [one.path, qsTr("%1, %2").arg(one.name).arg(one.changed)])).concat(root.editor.path === "" ? [] : [[":copy", qsTr("Save a copy of this one…")], [":remove", qsTr("Move this one to the trash")]]).map(entry => ({
                            value: entry[0],
                            label: entry[1]
                        }))
            onChosen: value => {
                root.choose("", -1);
                if (value === ":new")
                    root.editor.startNew();
                else if (value === ":open")
                    root.editor.openProject();
                else if (value === ":copy")
                    root.editor.saveProject();
                else if (value === ":remove")
                    root.editor.removeProject();
                else
                    root.editor.openPath(value);
            }
        }
        IconButton {
            icon: "undo"
            label: qsTr("Undo (Ctrl+Z)")
            enabled: root.editor.canUndo
            onActivated: root.editor.undo()
        }
        IconButton {
            icon: "redo"
            label: qsTr("Redo (Ctrl+Shift+Z)")
            enabled: root.editor.canRedo
            onActivated: root.editor.redo()
        }
        trailing: [
            UseInButton {
                anchors.verticalCenter: parent?.verticalCenter
                places: [["download", "download", "#FF375F", qsTr("Video downloader"), qsTr("Get another video or a song")], ["picture", "image", "#0A84FF", qsTr("Image editor"), qsTr("This picture of the video")], ["tools", "layers", "#30B158", qsTr("File tools"), qsTr("Make the finished video smaller")], ["subtitles", "text", "#248A3D", qsTr("Subtitles from speech"), qsTr("Written on this computer")]].filter(place => root.editor.length > 0 || place[0] === "download").map(place => ({
                            id: place[0],
                            icon: place[1],
                            tint: place[2],
                            name: place[3],
                            detail: place[4]
                        })).concat(root.editor.path === "" ? [] : UseIn.places("project", ""))

                function send(id: string): void {
                    root.useIn(id);
                }
            },
            TextButton {
                anchors.verticalCenter: parent?.verticalCenter
                primary: true
                text: qsTr("Export")
                label: qsTr("Export the video (Ctrl+E starts it at once)")
                enabled: root.editor.length > 0
                onClicked: root.exporting = !root.exporting
            }
        ]
    }
    Rectangle {
        id: rail

        y: bar.height
        width: 88
        height: timeline.y - y
        color: Tokens.side

        Column {
            x: Tokens.padSmall
            y: Tokens.padSmall
            width: parent.width - 2 * x
            spacing: 2
            Accessible.role: Accessible.PageTabList
            Accessible.name: qsTr("What to add")

            Repeater {
                model: [["files", "film", qsTr("Files")], ["download", "download", qsTr("Download")], ["text", "text", qsTr("Text")], ["transitions", "swap", qsTr("Transitions")], ["sound", "sound", qsTr("Sound")]]

                ToolTab {
                    required property var modelData

                    height: 54
                    icon: modelData[1]
                    text: modelData[2]
                    current: root.panel === modelData[0]
                    onChosen: root.panel = modelData[0]
                }
            }
        }
        Divider {
            vertical: true
            anchors.right: parent.right
            height: parent.height
        }
    }
    VideoShelf {
        id: shelf

        x: rail.width
        y: bar.height
        width: 236
        height: timeline.y - y
        backend: root.backend
        editor: root.editor
        project: root.project
        panel: root.panel
        kind: root.kind
        index: root.index
        onTextAdded: {
            root.editor.addText();
            root.choose("texts", root.project.texts.length - 1);
        }
        onCarried: (file, name, sound, at) => {
            root.carried = name;
            root.carriedTo = root.mapFromItem(null, at.x, at.y);
            timeline.hover(root.spotFor(sound, root.carriedTo));
        }
        onDropped: (file, sound, at) => {
            root.editor.add(file, root.spotFor(sound, root.mapFromItem(null, at.x, at.y)) ?? {});
            root.letGo();
        }
        onLetGo: root.letGo()
    }

    // The preview.
    Item {
        id: stage

        x: shelf.x + shelf.width
        y: bar.height
        width: parent.width - x - settings.width
        height: timeline.y - y

        Rectangle {
            anchors.fill: parent
            color: Tokens.canvas
        }
        Divider {
            vertical: true
            height: parent.height
        }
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
                    icon: root.editor.playing ? "pause" : "play"
                    label: root.editor.playing ? qsTr("Pause (Space)") : qsTr("Play (Space)")
                    enabled: root.editor.length > 0
                    onActivated: root.editor.playOrPause()
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    leftPadding: Tokens.padSmall
                    text: root.clock(root.editor.position) + " / " + root.clock(root.editor.length)
                    color: Tokens.muted
                    font.pointSize: Tokens.textBody
                    font.features: ({
                            "tnum": 1
                        })
                }
            }
        }
    }

    ClipSettings {
        id: settings

        x: parent.width - width
        y: bar.height
        width: 284
        height: timeline.y - y
        visible: !root.exporting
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
    ExportPanel {
        id: exportPanel

        x: settings.x
        y: settings.y
        width: settings.width
        height: settings.height
        visible: root.exporting
        backend: root.backend
        onClosed: root.exporting = false
    }
    Divider {
        vertical: true
        x: settings.x
        y: settings.y
        height: settings.height
    }
    VideoTimeline {
        id: timeline

        y: parent.height - height
        width: parent.width
        height: Math.min(300, parent.height * 0.4)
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
            text: root.carried ?? ""
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
            color: Tokens.onAccent
            font.pointSize: Tokens.textHint
        }
    }
}
