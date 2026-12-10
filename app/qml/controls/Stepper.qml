// SPDX-License-Identifier: GPL-3.0-or-later
// − value + for a number, also changed with the mouse wheel over the value. `shown` lets the
// value be displayed differently from how it is stored (opacity 0.4 shown as 40%).
import QtQuick
import Daylayer

Row {
    id: stepper

    property string label // Shown before the buttons when `showLabel`, and the accessible name.
    property bool showLabel: true
    property real value
    property real from
    property real to
    property real stepSize: 1
    property real shown: value
    property string suffix
    property bool bordered: false
    signal moved(real value)

    function nudge(steps) {
        const next = Math.round(Math.max(from, Math.min(to, value + steps * stepSize)) * 100) / 100;
        if (next !== value)
            moved(next);
    }

    spacing: bordered ? 4 : 0

    Text {
        visible: stepper.showLabel && stepper.label !== ""
        anchors.verticalCenter: parent.verticalCenter
        rightPadding: 2
        text: stepper.label
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }
    IconButton {
        icon: "minus"
        label: qsTr("Less %1").arg(stepper.label)
        bordered: stepper.bordered
        enabled: stepper.value > stepper.from
        onActivated: stepper.nudge(-1)
    }
    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: 40
        height: 28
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
            font.pointSize: Tokens.textHint
        }
        MouseArea {
            anchors.fill: parent
            onWheel: wheel => stepper.nudge(wheel.angleDelta.y > 0 ? 1 : -1)
        }
    }
    IconButton {
        icon: "plus"
        label: qsTr("More %1").arg(stepper.label)
        bordered: stepper.bordered
        enabled: stepper.value < stepper.to
        onActivated: stepper.nudge(1)
    }
}
