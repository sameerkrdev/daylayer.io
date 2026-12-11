// SPDX-License-Identifier: GPL-3.0-or-later
// The pictures on the video and the webcam, the top one first: to put them in order, size them
// and take pictures off. `chosen` is an index in Preferences.layers(), or -1.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: list

    property size videoSize: Qt.size(1920, 1080) // In pixels.
    property int chosen: -1
    readonly property var layers: Preferences.layers()
    readonly property bool webcam: Preferences.recordWebcam && Preferences.recordSource !== "none"
    // The pictures' indexes and "webcam", from the bottom up.
    readonly property var order: {
        const all = layers.map((_, i) => i);
        if (webcam)
            all.splice(Math.min(Preferences.webcamLayer, all.length), 0, "webcam");
        return all;
    }
    signal chose(int index)
    signal pictureWanted

    // Swaps the entry at `at` (in `order`) with the one above it (by 1) or below it (by -1).
    function shift(at, by) {
        const next = order.slice();
        [next[at], next[at + by]] = [next[at + by], next[at]];
        const pictures = next.filter(entry => entry !== "webcam");
        const under = next.indexOf("webcam");
        Preferences.setLayers(pictures.map(i => layers[i]), under >= 0 ? under : Preferences.webcamLayer);
        const moved = next[at + by];
        if (moved !== "webcam")
            chose(pictures.indexOf(moved));
    }
    function remove(index) {
        const rest = layers.filter((_, i) => i !== index);
        Preferences.setLayers(rest, Preferences.webcamLayer - (index < Preferences.webcamLayer ? 1 : 0));
        chose(-1);
    }

    spacing: Tokens.padSmall

    SettingRow {
        icon: "layers"
        title: qsTr("Pictures on the video")
        description: list.layers.length === 0 ? qsTr("Add a logo or any picture. Drag it on the capture screen, and its corners resize it.") : qsTr("The top one covers the others. Click one to size it.")

        IconButton {
            icon: "image"
            text: qsTr("Add")
            label: qsTr("Add a picture to the video")
            bordered: true
            onActivated: list.pictureWanted()
        }
    }
    Repeater {
        model: list.order.slice().reverse()

        delegate: Rectangle {
            id: row

            required property var modelData
            required property int index
            readonly property bool isWebcam: modelData === "webcam"
            readonly property int at: list.order.length - 1 - index // In `order`.

            x: 34
            width: list.width - x
            height: Tokens.toolHeight + 8
            radius: Tokens.radiusControl
            color: !isWebcam && list.chosen === modelData ? Tokens.selected : "transparent"

            MouseArea {
                anchors.fill: parent
                enabled: !row.isWebcam
                onClicked: list.chose(list.chosen === row.modelData ? -1 : row.modelData)
            }
            Row {
                anchors.verticalCenter: parent.verticalCenter
                x: Tokens.padSmall
                spacing: Tokens.space

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: row.isWebcam ? "webcam" : "image"
                    width: 18
                    height: 18
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: row.width - 4 * Tokens.toolWidth - 3 * Tokens.space - 18 - 2 * Tokens.padSmall
                    elide: Text.ElideMiddle
                    text: row.isWebcam ? qsTr("Webcam") : decodeURIComponent(String(list.layers[row.modelData].file).replace(/^.*\//, ""))
                    color: Tokens.text
                    font.pointSize: Tokens.textHint
                }
                IconButton {
                    icon: "forward"
                    label: qsTr("Up: covers more")
                    enabled: row.at < list.order.length - 1
                    onActivated: list.shift(row.at, 1)
                }
                IconButton {
                    icon: "backward"
                    label: qsTr("Down: covered by more")
                    enabled: row.at > 0
                    onActivated: list.shift(row.at, -1)
                }
                IconButton {
                    visible: !row.isWebcam
                    icon: "trash"
                    label: qsTr("Take it off the video")
                    onActivated: list.remove(row.modelData)
                }
            }
        }
    }
    SizeEditor {
        readonly property var picture: list.layers[list.chosen] ?? null

        visible: picture !== null
        x: 34
        width: list.width - x
        videoSize: list.videoSize
        partWidth: picture?.width ?? 0
        partHeight: picture?.height ?? 0
        locked: !(picture?.free ?? false)
        onSized: (w, h) => Preferences.setLayer(list.chosen, {
                width: w,
                height: h
            })
        onLockToggled: Preferences.setLayer(list.chosen, {
            free: !(picture?.free ?? false)
        })
    }
}
