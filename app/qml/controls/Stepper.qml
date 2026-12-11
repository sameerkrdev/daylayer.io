// SPDX-License-Identifier: GPL-3.0-or-later
// − value + for a number, also changed with the mouse wheel over the value. `shown` lets the
// value be displayed differently from how it is stored (opacity 0.4 shown as 40%). `compact`
// fits it in the options column of a vertical toolbar.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Row {
    id: stepper

    property string label // Accessible name; the owner shows the label.
    property real value
    property real from
    property real to
    property real stepSize: 1
    property real shown: value
    property string suffix
    property bool bordered: false
    property bool compact: false
    signal moved(real value)

    function nudge(steps) {
        const next = Math.round(Math.max(from, Math.min(to, value + steps * stepSize)) * 100) / 100;
        if (next !== value)
            moved(next);
    }

    spacing: bordered ? 4 : 0

    component Step: IconButton {
        property int by

        width: stepper.compact ? Tokens.toolWidthSmall : Tokens.toolWidth
        height: stepper.compact ? 24 : Tokens.toolHeight
        icon: by > 0 ? "plus" : "minus"
        label: (by > 0 ? qsTr("More %1") : qsTr("Less %1")).arg(stepper.label)
        bordered: stepper.bordered
        enabled: by > 0 ? stepper.value < stepper.to : stepper.value > stepper.from
        onActivated: stepper.nudge(by)
    }

    Step {
        by: -1
    }
    Rectangle {
        width: stepper.compact ? 36 : 40
        height: stepper.compact ? 24 : Tokens.toolHeight
        radius: Tokens.radiusControl
        color: stepper.bordered ? Tokens.canvas : "transparent"
        border.color: stepper.bordered ? Tokens.border : "transparent"
        Accessible.role: Accessible.SpinBox
        Accessible.name: stepper.label
        Accessible.description: valueText.text

        Text {
            id: valueText

            anchors.centerIn: parent
            text: Math.round(stepper.shown) + stepper.suffix
            color: Tokens.text
            font.pointSize: stepper.compact ? 10 : Tokens.textHint
        }
        MouseArea {
            anchors.fill: parent
            onWheel: wheel => stepper.nudge(wheel.angleDelta.y > 0 ? 1 : -1)
        }
    }
    Step {
        by: 1
    }
}
