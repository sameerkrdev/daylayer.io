// SPDX-License-Identifier: GPL-3.0-or-later
// One option in a toolbar: its control (the child) and, with `showLabel`, its label. The label
// goes before the control, or above it when `vertical`.
import QtQuick
import Daylayer

Item {
    id: option

    default property alias control: slot.data
    property string label
    property bool vertical: false
    property bool showLabel: true // False: the control speaks for itself.

    width: vertical ? Tokens.toolColumn : slot.x + slot.width
    height: vertical ? slot.y + slot.height : Tokens.toolHeight

    Text {
        id: caption

        visible: option.showLabel
        x: option.vertical ? (Tokens.toolColumn - width) / 2 : Tokens.padSmall
        y: option.vertical ? 0 : (option.height - height) / 2
        text: option.label
        color: Tokens.muted
        font.pointSize: option.vertical ? 9 : Tokens.textHint
        Accessible.ignored: true
    }
    Row {
        id: slot

        x: option.vertical ? (Tokens.toolColumn - width) / 2 : (option.showLabel ? caption.x + caption.implicitWidth + Tokens.space : 0)
        y: option.vertical && option.showLabel ? caption.height : 0
        spacing: Tokens.space
    }
}
