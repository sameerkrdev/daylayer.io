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
                title: qsTr("My currency")
                description: qsTr("An amount without “in”, such as 20 usd, is turned into this one. A code such as EUR; empty for the one of the computer's language.")

                TextArea {
                    implicitWidth: 90
                    singleLine: true
                    label: Qt.locale().currencySymbol(Locale.CurrencyIsoCode)
                    text: Preferences.ownCurrency
                    onEdited: text => Preferences.ownCurrency = text
                }
            }
            Divider {}
            SettingRow {
                icon: "text"
                title: qsTr("Decimal separator")
                description: qsTr("With a comma, 1,5 is one and a half and answers read 1.234,5. A comma before just three digits, as in 1,234, stays a thousands separator. In min, max and other lists, part the numbers with semicolons.")

                Segmented {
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
            Divider {}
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
