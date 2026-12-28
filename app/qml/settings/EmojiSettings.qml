// SPDX-License-Identifier: GPL-3.0-or-later
// The Emoji feature's settings: the grid's columns, what Enter does and the skin tone.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: page

    Column {
        width: parent.width
        spacing: Tokens.padMedium

        SettingRow {
            title: qsTr("Columns")
            description: qsTr("Fewer columns show larger emoji. Ctrl++ and Ctrl+- change it in the palette too, and Ctrl+0 goes back to 8.")
        }
        Flow {
            width: parent.width
            spacing: Tokens.padMedium

            Repeater {
                model: [6, 7, 8, 9, 10]

                ColumnsPicture {
                    required property int modelData

                    columns: modelData
                    checked: Preferences.emojiColumns === modelData
                    onChosen: Preferences.emojiColumns = modelData
                }
            }
        }
        PrimaryActionRow {
            current: Preferences.emojiPrimary
            onChosen: value => Preferences.emojiPrimary = value
        }
        SettingRow {
            title: qsTr("Skin tone")
            description: qsTr("For every emoji that takes one. Ctrl+K on an emoji has the others.")

            Row {
                spacing: 2

                Repeater {
                    model: ["✋", "✋🏻", "✋🏼", "✋🏽", "✋🏾", "✋🏿"]

                    IconButton {
                        required property string modelData
                        required property int index

                        text: modelData
                        label: [qsTr("No skin tone"), qsTr("Light"), qsTr("Medium light"), qsTr("Medium"), qsTr("Medium dark"), qsTr("Dark")][index]
                        checked: Preferences.emojiTone === index
                        onActivated: Preferences.emojiTone = index
                    }
                }
            }
        }
    }
}
