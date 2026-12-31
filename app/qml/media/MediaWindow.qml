// SPDX-License-Identifier: GPL-3.0-or-later
// The window of one media app (see media.h): the file tools, the video downloader or the video
// editor.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property MediaBackend backend
    required property string page // "tools", "download" or "editor".
    readonly property bool editing: page === "editor"

    title: editing ? qsTr("Video editor") : page === "download" ? qsTr("Video downloader") : qsTr("File tools")
    width: page === "download" ? 1120 : 1280
    height: page === "download" ? 740 : 800
    minimumWidth: 900
    minimumHeight: 600
    color: Tokens.canvas
    visible: false

    Shortcut {
        sequences: ["Ctrl+W", "Ctrl+Q"]
        onActivated: root.close()
    }

    Rectangle {
        id: header

        visible: root.editing
        width: parent.width
        height: visible ? 48 : 0
        color: Tokens.surface

        Row {
            anchors.right: parent.right
            anchors.rightMargin: Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            spacing: Tokens.space

            IconButton {
                icon: "plus"
                label: qsTr("New project. Undo brings this one back")
                onActivated: root.backend.editor.startNew()
            }
            IconButton {
                icon: "folder"
                label: qsTr("Open a project")
                onActivated: root.backend.editor.openProject()
            }
            IconButton {
                icon: "clipboard"
                label: qsTr("Save a copy of the project. Daylayer keeps the current one by itself")
                onActivated: root.backend.editor.saveProject()
            }
            IconButton {
                icon: "undo"
                label: qsTr("Undo (Ctrl+Z)")
                enabled: root.backend.editor.canUndo
                onActivated: root.backend.editor.undo()
            }
            IconButton {
                icon: "redo"
                label: qsTr("Redo (Ctrl+Shift+Z)")
                enabled: root.backend.editor.canRedo
                onActivated: root.backend.editor.redo()
            }
            IconButton {
                primary: true
                text: qsTr("Export")
                label: qsTr("Export the video as chosen under Exports (Ctrl+E)")
                enabled: root.backend.editor.length > 0
                onActivated: root.backend.editor.exportVideo(Preferences.videoFormat, Preferences.videoQuality, Preferences.videoHeight)
            }
        }
        Divider {
            anchors.bottom: parent.bottom
        }
    }
    Loader {
        focus: true
        y: header.height
        width: parent.width
        height: parent.height - y
        sourceComponent: root.editing ? editor : root.page === "download" ? download : tools
    }
    Component {
        id: tools

        MediaTools {
            backend: root.backend
        }
    }
    Component {
        id: download

        DownloadPage {
            backend: root.backend
        }
    }
    Component {
        id: editor

        VideoEditor {
            backend: root.backend
        }
    }
}
