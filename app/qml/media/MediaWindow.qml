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

    title: page === "editor" ? qsTr("Video editor") : page === "download" ? qsTr("Video downloader") : qsTr("File tools")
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

    Loader {
        focus: true
        anchors.fill: parent
        sourceComponent: root.page === "editor" ? editor : root.page === "download" ? download : tools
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
