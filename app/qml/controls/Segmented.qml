// SPDX-License-Identifier: GPL-3.0-or-later
// One choice out of a few, as joined buttons that wrap when given a width. `options` is a list of
// {value, label}.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Flow {
    id: segmented

    property var options: []
    property string current
    signal chosen(string value)

    spacing: 0

    Repeater {
        model: segmented.options

        Rectangle {
            id: segment

            required property var modelData
            readonly property bool checked: segmented.current === modelData.value

            width: segmentText.implicitWidth + 2 * Tokens.padMedium
            height: 30
            radius: Tokens.radiusControl
            color: checked ? Tokens.focus : (segmentMouse.containsMouse ? Tokens.elevated : Tokens.canvas)
            border.color: activeFocus ? Tokens.focus : Tokens.border
            border.width: activeFocus ? Tokens.focusWidth : 1
            activeFocusOnTab: true
            Accessible.role: Accessible.RadioButton
            Accessible.name: modelData.label
            Accessible.checked: checked
            Accessible.onPressAction: segmented.chosen(modelData.value)
            Keys.onSpacePressed: segmented.chosen(modelData.value)

            Text {
                id: segmentText

                anchors.centerIn: parent
                text: segment.modelData.label
                color: segment.checked ? Tokens.surface : Tokens.text
                font.pointSize: Tokens.textHint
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
