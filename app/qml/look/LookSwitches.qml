// SPDX-License-Identifier: GPL-3.0-or-later
// Switches for on-and-off settings of the desktop. `rows`: [{key, icon, title, description}].
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: switches

    required property LookBackend backend
    property var rows: []

    width: parent ? parent.width : 0
    spacing: Tokens.padMedium

    Repeater {
        model: switches.rows

        LookRow {
            id: row

            required property var modelData

            backend: switches.backend
            key: modelData.key
            icon: modelData.icon
            title: modelData.title
            description: modelData.description ?? ""

            Toggle {
                checked: row.value === true
                label: row.title
                onToggled: value => row.set(value)
            }
        }
    }
}
