// SPDX-License-Identifier: GPL-3.0-or-later
// The Calculator feature's settings.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "calculator"
                title: qsTr("Pixels to the rem")
                description: qsTr("For CSS sizes such as “2 rem in px”. Browsers use 16 unless a page changes it.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.calculatorRemPixels
                    from: 1
                    to: 100
                    label: qsTr("Pixels to the rem")
                    onMoved: value => Preferences.calculatorRemPixels = value
                }
            }
        }
    }
}
