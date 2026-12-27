// SPDX-License-Identifier: GPL-3.0-or-later
// The guide: the palette's keys, then everything each feature can do, with examples to try. A
// feature that is off says so and can be turned on here.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    // The palette's keys, [keys, what they do].
    readonly property var basics: [[backend.builtInKeys("toggle-palette") || qsTr("The palette keys"), qsTr("Opens the palette from anywhere, and closes it")], ["↑ ↓  Enter", qsTr("Choose a row and do what it says")], ["Ctrl+K", qsTr("Everything else the chosen row can do: open with, copy, pin, give it keys")], ["Ctrl+Space", qsTr("A preview of the chosen file, clip or answer")], ["Ctrl+T", qsTr("Work on the text you selected in another app")], ["Esc", qsTr("Goes back, then closes")]]
    signal opened(string id)

    spacing: Tokens.padMedium

    Text {
        width: parent.width
        text: qsTr("Everything Daylayer can do. Try it types an example into the palette; nothing happens until you press Enter.")
        color: Tokens.muted
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textBody
    }
    SectionHeader {
        text: qsTr("The palette")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Repeater {
                model: page.basics

                Row {
                    id: basic

                    required property var modelData

                    width: parent.width
                    spacing: Tokens.padMedium

                    Text {
                        width: Math.min(260, parent.width * 0.4)
                        text: basic.modelData[0]
                        color: Tokens.focus
                        wrapMode: Text.WordWrap
                        font.pointSize: Tokens.textBody
                        font.family: "monospace"
                    }
                    Text {
                        width: parent.width - parent.spacing - Math.min(260, parent.width * 0.4)
                        text: basic.modelData[1]
                        color: Tokens.text
                        wrapMode: Text.WordWrap
                        font.pointSize: Tokens.textBody
                    }
                }
            }
        }
    }
    Repeater {
        model: ExtensionCatalog.all

        Column {
            id: feature

            required property var modelData
            readonly property bool on: Preferences[modelData.setting]

            width: parent.width
            spacing: Tokens.padMedium
            topPadding: Tokens.padSmall

            Item {
                width: parent.width
                height: open.height

                IconTile {
                    anchors.verticalCenter: parent.verticalCenter
                    icon: feature.modelData.icon
                    tint: feature.modelData.tint
                }
                Text {
                    x: 30
                    width: parent.width - x - open.width - Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    text: feature.on ? feature.modelData.name : qsTr("%1 (off)").arg(feature.modelData.name)
                    elide: Text.ElideRight
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: Font.DemiBold
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
                TextButton {
                    id: open

                    anchors.right: parent.right
                    text: feature.on ? qsTr("Settings") : qsTr("Turn on")
                    label: (feature.on ? qsTr("Open %1") : qsTr("Turn on %1")).arg(feature.modelData.name)
                    onClicked: {
                        if (feature.on)
                            page.opened(feature.modelData.id);
                        else
                            Preferences[feature.modelData.setting] = true;
                    }
                }
            }
            FeatureUses {
                entry: feature.modelData
                backend: page.backend
            }
        }
    }
}
