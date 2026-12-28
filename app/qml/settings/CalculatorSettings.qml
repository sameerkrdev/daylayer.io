// SPDX-License-Identifier: GPL-3.0-or-later
// The Calculator feature's settings.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property var launcher: backend.launcher

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Numbers")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Decimal separator")
                description: qsTr("With a comma, 1,5 is one and a half and answers read 1.234,5. A comma before just three digits, as in 1,234, stays a thousands separator. In min, max and other lists, part the numbers with semicolons.")

                PickList {
                    title: qsTr("Decimal separator")
                    options: [
                        {
                            value: "auto",
                            label: qsTr("As my language")
                        },
                        {
                            value: "point",
                            label: "1.5"
                        },
                        {
                            value: "comma",
                            label: "1,5"
                        }
                    ]
                    current: Preferences.calculatorDecimal
                    onChosen: value => Preferences.calculatorDecimal = value
                }
            }
            SettingRow {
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
    SectionHeader {
        text: qsTr("History")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Calculator history")
                description: clear.sure ? qsTr("Pinned answers go too. Press again if you are sure.") : qsTr("Answers you copied or pasted, for three months, in a file only you can read. Pinned ones stay longer. Never passwords.")

                TextButton {
                    id: clear

                    property bool sure: false

                    icon: "trash"
                    text: sure ? qsTr("Sure?") : qsTr("Clear")
                    onClicked: {
                        if (sure)
                            page.launcher.clearCalculations();
                        sure = !sure;
                    }
                }
            }
        }
    }
}
