// SPDX-License-Identifier: GPL-3.0-or-later
// Dashboard: one card per module with its switch, description and shortcut.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    signal opened(string page)

    spacing: Tokens.padMedium

    FontMetrics {
        id: lines

        font.pointSize: Tokens.textHint
    }
    SectionHeader {
        text: qsTr("Modules")
    }
    Grid {
        id: moduleGrid

        width: parent.width
        columns: width > 620 ? 2 : 1
        spacing: Tokens.padMedium

        Repeater {
            model: SettingsModules.all

            Card {
                id: moduleCard

                required property var modelData
                readonly property bool on: modelData.setting === "" || Preferences[modelData.setting]

                width: (moduleGrid.width - (moduleGrid.columns - 1) * moduleGrid.spacing) / moduleGrid.columns
                clickable: true
                Accessible.name: modelData.name
                onClicked: page.opened(modelData.page)

                Column {
                    width: parent.width
                    spacing: Tokens.padSmall

                    Item {
                        width: parent.width
                        height: 28

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: moduleCard.modelData.icon
                            color: Tokens.focus
                        }
                        Text {
                            x: 30
                            anchors.verticalCenter: parent.verticalCenter
                            text: moduleCard.modelData.name
                            color: Tokens.text
                            font.pointSize: Tokens.textBody
                            font.weight: Font.DemiBold
                        }
                        Toggle {
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            visible: moduleCard.modelData.setting !== ""
                            checked: moduleCard.on
                            label: qsTr("Enable %1").arg(moduleCard.modelData.name)
                            onToggled: value => Preferences[moduleCard.modelData.setting] = value
                        }
                        Text {
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            visible: moduleCard.modelData.setting === ""
                            text: qsTr("Always on")
                            color: Tokens.muted
                            font.pointSize: Tokens.textHint
                        }
                    }
                    Text {
                        width: parent.width
                        height: Math.max(implicitHeight, 2 * lines.lineSpacing) // Cards in a row are equally tall.
                        opacity: moduleCard.on ? 1 : 0.5
                        text: moduleCard.modelData.description
                        color: Tokens.muted
                        wrapMode: Text.WordWrap
                        font.pointSize: Tokens.textHint
                    }
                    KeyCombo {
                        opacity: moduleCard.on ? 1 : 0.5
                        trigger: page.backend.shortcuts[moduleCard.modelData.shortcut] || ""
                    }
                }
            }
        }
    }
    Text {
        width: parent.width
        text: qsTr("More modules (clipboard, notes, files, system tools) will appear here as they are built.")
        color: Tokens.muted
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textHint
    }
}
