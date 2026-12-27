// SPDX-License-Identifier: GPL-3.0-or-later
// − value + for a number, also changed with the mouse wheel over the value. `shown` lets the
// value be displayed differently from how it is stored (opacity 0.4 shown as 40%). `compact`
// fits it in the options column of a vertical toolbar. With `editable` a number can be typed
// into it; that needs `shown` to be `value`.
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
    property bool editable: false
    property real boxWidth: compact ? 36 : Math.max(40, valueText.implicitWidth + 12)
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
        width: stepper.boxWidth
        height: stepper.compact ? 24 : Tokens.toolHeight
        radius: Tokens.radiusControl
        color: stepper.bordered ? Tokens.canvas : "transparent"
        border.color: stepper.bordered ? Tokens.border : "transparent"
        Accessible.role: Accessible.SpinBox
        Accessible.name: stepper.label
        Accessible.description: valueText.text
        Accessible.editable: stepper.editable

        TextInput {
            id: valueText

            function restore() {
                text = Qt.binding(() => Math.round(stepper.shown) + (activeFocus ? "" : stepper.suffix));
            }

            anchors.centerIn: parent
            width: parent.width - 4
            horizontalAlignment: TextInput.AlignHCenter
            readOnly: !stepper.editable
            activeFocusOnTab: stepper.editable
            selectByMouse: stepper.editable
            inputMethodHints: Qt.ImhFormattedNumbersOnly
            text: Math.round(stepper.shown) + (activeFocus ? "" : stepper.suffix)
            color: Tokens.text
            selectionColor: Tokens.selected
            selectedTextColor: Tokens.text
            font.pointSize: stepper.compact ? 10 : Tokens.textHint
            onActiveFocusChanged: if (activeFocus && stepper.editable)
                selectAll()
            onEditingFinished: {
                const typed = parseFloat(text);
                if (!isNaN(typed))
                    stepper.moved(Math.max(stepper.from, Math.min(stepper.to, typed)));
                restore();
                focus = false;
            }
            // Before a shortcut of the window, which would close it.
            Keys.onShortcutOverride: event => event.accepted = event.key === Qt.Key_Escape
            Keys.onEscapePressed: {
                restore();
                focus = false;
            }
        }
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.NoButton
            onWheel: wheel => {
                wheel.accepted = wheel.phase !== Qt.ScrollMomentum;
                if (wheel.accepted)
                    stepper.nudge(wheel.angleDelta.y > 0 ? 1 : -1);
            }
        }
    }
    Step {
        by: 1
    }
}
