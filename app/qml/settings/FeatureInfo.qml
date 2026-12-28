// SPDX-License-Identifier: GPL-3.0-or-later
// What to know about a feature, over its page: pictures, how to use it, what it needs, whether it
// goes online, and its limits. `entry` is an ExtensionCatalog entry.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Sheet {
    id: sheet

    required property var entry
    required property SettingsBackend backend

    title: entry.name
    icon: entry.icon
    tint: entry.tint
    cardWidth: 720

    Column {
        width: parent.width
        spacing: Tokens.padMedium

        // Pictures and short videos (GIF or WebP), side by side; wider than the page, they scroll.
        Flickable {
            visible: sheet.entry.pictures.length > 0
            width: parent.width
            height: 280
            contentWidth: pictures.width
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            Row {
                id: pictures

                height: parent.height
                spacing: Tokens.padMedium

                Repeater {
                    model: sheet.entry.pictures

                    Rectangle {
                        id: frame

                        required property string modelData
                        readonly property url source: ExtensionCatalog.pictures + modelData
                        readonly property bool moving: /\.(gif|webp)$/i.test(modelData)

                        height: pictures.height
                        width: height * 720 / 508 // The palette's own shape, as in the guide.
                        radius: Tokens.radiusCard
                        color: Tokens.side
                        border.color: Tokens.border

                        Image {
                            anchors.fill: parent
                            anchors.margins: 1
                            visible: !frame.moving
                            source: frame.moving ? "" : frame.source
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            smooth: true
                            Accessible.role: Accessible.Graphic
                            Accessible.name: qsTr("A picture of %1").arg(sheet.entry.name)
                        }
                        AnimatedImage {
                            anchors.fill: parent
                            anchors.margins: 1
                            visible: frame.moving
                            source: frame.moving ? frame.source : ""
                            fillMode: Image.PreserveAspectFit
                            Accessible.role: Accessible.Animation
                            Accessible.name: qsTr("A short video of %1").arg(sheet.entry.name)
                        }
                    }
                }
            }
        }
        FeatureUses {
            entry: sheet.entry
            backend: sheet.backend
        }
        Card {
            id: goodToKnow

            // Always: whether it goes online matters for each feature.
            width: parent.width

            Column {
                width: parent.width
                spacing: Tokens.padMedium

                SettingRow {
                    visible: sheet.entry.needs !== ""
                    title: qsTr("Needs")
                    description: sheet.entry.needs
                }
                SettingRow {
                    title: qsTr("Goes online")
                    description: sheet.entry.online !== "" ? sheet.entry.online : qsTr("Never. It works on this computer only.")
                }
                Repeater {
                    model: sheet.entry.limits

                    SettingRow {
                        required property string modelData

                        title: qsTr("Known limit")
                        description: modelData
                    }
                }
                SettingRow {
                    visible: sheet.entry.beta === true
                    title: qsTr("This feature is new")
                    description: qsTr("Tell us when something does not work. It opens the project's page in your browser.")

                    TextButton {
                        text: qsTr("Report a problem")
                        onClicked: sheet.backend.reportProblem()
                    }
                }
            }
        }
    }
}
