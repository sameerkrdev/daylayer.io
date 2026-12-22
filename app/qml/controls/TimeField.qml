// SPDX-License-Identifier: GPL-3.0-or-later
// A box for a time of day in 24 hours, such as 20:00. changed() reports it only while it is one.
import QtQuick
import Daylayer

TextArea {
    id: field

    property string time
    readonly property bool valid: /^([01]?\d|2[0-3]):[0-5]\d$/.test(text)
    signal changed(string time)

    implicitWidth: 72
    singleLine: true
    text: time
    border.color: valid ? Tokens.border : Tokens.error
    onEdited: text => {
        if (valid)
            changed(text);
    }
}
