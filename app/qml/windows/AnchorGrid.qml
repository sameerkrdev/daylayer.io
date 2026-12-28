// SPDX-License-Identifier: GPL-3.0-or-later
// Nine buttons for a place on the screen: "top-left", "top", "center" and so on. A click on the
// chosen one reports "".
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Grid {
    id: grid

    property string current
    signal chosen(string anchor)

    columns: 3
    spacing: Tokens.space

    Repeater {
        model: [["top-left", qsTr("Top left")], ["top", qsTr("Top")], ["top-right", qsTr("Top right")], ["left", qsTr("Left")], ["center", qsTr("Centre")], ["right", qsTr("Right")], ["bottom-left", qsTr("Bottom left")], ["bottom", qsTr("Bottom")], ["bottom-right", qsTr("Bottom right")]]

        IconButton {
            required property var modelData
            required property int index

            icon: `place:${index % 3 * 0.29},${Math.floor(index / 3) * 0.29},0.42,0.42`
            label: modelData[1]
            bordered: true
            checked: grid.current === modelData[0]
            onActivated: grid.chosen(checked ? "" : modelData[0])
        }
    }
}
