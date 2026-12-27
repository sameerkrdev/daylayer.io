// SPDX-License-Identifier: GPL-3.0-or-later
// One choice out of a few, as macOS draws it: a grey track with the chosen one raised on a light
// chip. With a `wrapWidth` they wrap at it. `options` is a list of {value, label}.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: segmented

    property var options: []
    property string current
    property real wrapWidth: 0
    signal chosen(string value)

    implicitWidth: flow.childrenRect.width + 2 * flow.x
    implicitHeight: flow.childrenRect.height + 2 * flow.y
    radius: Tokens.radiusControl + 2
    color: Tokens.fill

    Flow {
        id: flow

        x: 2
        y: 2
        width: segmented.wrapWidth > 0 ? segmented.wrapWidth - 2 * x : undefined

        Repeater {
            model: segmented.options

            Rectangle {
                id: segment

                required property var modelData
                readonly property bool checked: segmented.current === modelData.value

                width: segmentText.implicitWidth + 2 * Tokens.padMedium
                height: 28
                radius: segmented.radius - flow.x
                color: checked ? Tokens.chip : (segmentMouse.containsMouse ? Tokens.elevated : "transparent")
                border.color: activeFocus ? Tokens.focus : Tokens.border
                border.width: activeFocus ? Tokens.focusWidth : (checked ? 1 : 0)
                activeFocusOnTab: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.label
                Accessible.checked: checked
                Accessible.onPressAction: segmented.chosen(modelData.value)
                Keys.onSpacePressed: segmented.chosen(modelData.value)
                Keys.onReturnPressed: segmented.chosen(modelData.value)
                Keys.onEnterPressed: segmented.chosen(modelData.value)

                Text {
                    id: segmentText

                    anchors.centerIn: parent
                    text: segment.modelData.label
                    textFormat: Text.PlainText
                    color: Tokens.text
                    font.pointSize: Tokens.textHint
                    font.weight: segment.checked ? Font.DemiBold : Font.Normal
                }
                MouseArea {
                    id: segmentMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: segmented.chosen(segment.modelData.value)
                }
            }
        }
    }
}
