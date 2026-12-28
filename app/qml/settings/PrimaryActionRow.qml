// SPDX-License-Identifier: GPL-3.0-or-later
// What Enter does with a clip, a snippet or an emoji: "paste" or "copy".
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

SettingRow {
    id: row

    property string current
    signal chosen(string value)

    title: qsTr("Primary action")
    description: qsTr("What Enter does. Paste puts it into the app you were in, where Daylayer's GNOME extension can; otherwise it is copied. Ctrl+Enter does the other one.")

    PickList {
        title: qsTr("Primary action")
        options: [
            {
                value: "paste",
                label: qsTr("Paste to the active app")
            },
            {
                value: "copy",
                label: qsTr("Copy to the clipboard")
            }
        ]
        current: row.current
        onChosen: value => row.chosen(value)
    }
}
