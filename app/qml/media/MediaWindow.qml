// SPDX-License-Identifier: GPL-3.0-or-later
// The media app (see media.h): tools and the video editor in one window. The third tab goes to the
// image editor, which has a window of its own with the same tabs.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property MediaBackend backend
    readonly property bool editing: backend.page === "editor"

    title: editing ? qsTr("Video editor") : qsTr("Media tools")
    width: 1280
    height: 800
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

        width: parent.width
        height: 48
        color: Tokens.surface

        MediaSwitch {
            x: Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            current: root.backend.page
            onChosen: value => {
                if (value === "image")
                    root.backend.editImage("");
                else
                    root.backend.page = value;
            }
        }
        Row {
            visible: root.editing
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
        sourceComponent: root.editing ? editor : tools
    }
    Component {
        id: tools

        MediaTools {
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
