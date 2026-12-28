// SPDX-License-Identifier: GPL-3.0-or-later
// A width, height or offset: a letter, a number and its unit, which a click changes. An empty
// number is "Auto". `length` is {value, percent}, with `value` as it is typed.
import QtQuick
import Daylayer

Row {
    id: field

    property string letter
    property string label
    property string placeholder: qsTr("Auto")
    property var length: ({
            value: "",
            percent: true
        })
    property bool units: true // Off for one that is always a part of the screen.
    signal changed(var length)

    spacing: Tokens.space

    Text {
        width: 16
        anchors.verticalCenter: parent.verticalCenter
        text: field.letter
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }
    TextArea {
        width: field.width - 16 - unit.width - 2 * Tokens.space
        singleLine: true
        tabMoves: true
        label: field.placeholder
        Accessible.name: field.label
        text: field.length.value
        onEdited: text => field.changed({
                value: text.trim().replace(",", "."),
                percent: field.length.percent
            })
    }
    TextButton {
        id: unit

        anchors.verticalCenter: parent.verticalCenter
        width: 40
        enabled: field.units
        text: field.length.percent ? "%" : "px"
        label: field.length.percent ? qsTr("%1 as a part of the screen; press for pixels").arg(field.label) : qsTr("%1 in pixels; press for a part of the screen").arg(field.label)
        onClicked: field.changed({
            value: field.length.value,
            percent: !field.length.percent
        })
    }
}
