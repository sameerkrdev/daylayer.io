// SPDX-License-Identifier: GPL-3.0-or-later
// The "Enable <module>" card at the top of a module page. `module` is a SettingsModules entry.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: enableCard

    property var module: null

    width: parent ? parent.width : 0

    SettingRow {
        icon: enableCard.module ? enableCard.module.icon : ""
        title: enableCard.module ? qsTr("Enable %1").arg(enableCard.module.name) : ""
        description: enableCard.module ? enableCard.module.description : ""

        Toggle {
            checked: enableCard.module !== null && Preferences[enableCard.module.setting]
            label: enableCard.module ? qsTr("Enable %1").arg(enableCard.module.name) : ""
            onToggled: value => Preferences[enableCard.module.setting] = value
        }
    }
}
