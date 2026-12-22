// SPDX-License-Identifier: GPL-3.0-or-later
// The AI answers feature's settings: which assistant answers.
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
                icon: "emoji"
                title: qsTr("Answer questions with")
                description: qsTr("Claude needs its command line program and your account, and gets the text you send. Ollama works on this computer. Nothing is sent until you choose a row that says so.")

                Segmented {
                    wrapWidth: 360
                    options: [
                        {
                            value: "auto",
                            label: qsTr("What is installed")
                        },
                        {
                            value: "claude",
                            label: "Claude"
                        },
                        {
                            value: "ollama",
                            label: "Ollama"
                        },
                        {
                            value: "off",
                            label: qsTr("Off")
                        }
                    ]
                    current: Preferences.paletteAssistant
                    onChosen: value => Preferences.paletteAssistant = value
                }
            }
        }
    }
}
