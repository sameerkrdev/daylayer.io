// SPDX-License-Identifier: GPL-3.0-or-later
// The tabs that join the parts of the media app: its tools, the video editor and the image editor.
import QtQuick
import Daylayer

Segmented {
    options: [
        {
            value: "tools",
            label: qsTr("Tools")
        },
        {
            value: "editor",
            label: qsTr("Video editor")
        },
        {
            value: "image",
            label: qsTr("Image editor")
        }
    ]
}
