// SPDX-License-Identifier: GPL-3.0-or-later
// One extension's page in the store: what it is, pictures, how to use it, what to know, and its
// settings explained. `entry` is an ExtensionCatalog entry. An extension with a settings page of
// its own shows that page (`settingsPage`), which has its switch.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: detail

    required property var entry
    required property SettingsBackend backend
    property Component settingsPage: null
    signal back
    signal pageWanted(string page)

    spacing: Tokens.padMedium

    component Fact: Text {
        width: parent ? parent.width : 0
        color: Tokens.text
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textBody
    }

    TextButton {
        icon: "back"
        text: qsTr("All extensions")
        onClicked: detail.back()
    }
    Card {
        width: parent.width

        Item {
            width: parent.width
            height: Math.max(badge.height, about.implicitHeight)

            Rectangle {
                id: badge

                width: 64
                height: 64
                radius: Tokens.radiusCard
                color: Tokens.side

                Icon {
                    anchors.centerIn: parent
                    width: 36
                    height: 36
                    name: detail.entry.icon
                    color: Tokens.focus
                }
            }
            Column {
                id: about

                x: badge.width + Tokens.padLarge
                width: parent.width - x - (toggle.visible ? toggle.width + Tokens.padLarge : 0)
                spacing: Tokens.space

                Text {
                    width: parent.width
                    text: detail.entry.name
                    color: Tokens.text
                    wrapMode: Text.WordWrap
                    font.pointSize: 16
                    font.weight: Font.Bold
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
                Text {
                    width: parent.width
                    text: detail.entry.description
                    color: Tokens.text
                    wrapMode: Text.WordWrap
                    font.pointSize: Tokens.textBody
                }
                Text {
                    width: parent.width
                    text: [qsTr("Built into Daylayer"), "GPL-3.0-or-later", detail.entry.system ? qsTr("On at first") : qsTr("Off at first")].join("  ·  ")
                    color: Tokens.muted
                    wrapMode: Text.WordWrap
                    font.pointSize: Tokens.textHint
                }
            }
            Toggle {
                id: toggle

                visible: detail.settingsPage === null
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                checked: Preferences[detail.entry.setting]
                label: qsTr("Turn on %1").arg(detail.entry.name)
                onToggled: value => Preferences[detail.entry.setting] = value
            }
        }
    }

    // Pictures and short videos (GIF or WebP), side by side; wider than the page, they scroll.
    Flickable {
        visible: detail.entry.pictures.length > 0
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
                model: detail.entry.pictures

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
                        Accessible.name: qsTr("A picture of %1").arg(detail.entry.name)
                    }
                    AnimatedImage {
                        anchors.fill: parent
                        anchors.margins: 1
                        visible: frame.moving
                        source: frame.moving ? frame.source : ""
                        fillMode: Image.PreserveAspectFit
                        Accessible.role: Accessible.Animation
                        Accessible.name: qsTr("A short video of %1").arg(detail.entry.name)
                    }
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("How to use it")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Fact {
                text: qsTr("In the palette, type or press:")
                color: Tokens.muted
            }
            Repeater {
                model: detail.entry.uses

                Row {
                    id: use

                    required property var modelData

                    width: parent.width
                    spacing: Tokens.padMedium

                    Text {
                        width: Math.min(260, parent.width * 0.4)
                        text: use.modelData[0]
                        color: Tokens.focus
                        wrapMode: Text.WordWrap
                        font.pointSize: Tokens.textBody
                        font.family: "monospace"
                    }
                    Text {
                        width: parent.width - parent.spacing - Math.min(260, parent.width * 0.4)
                        text: use.modelData[1]
                        color: Tokens.text
                        wrapMode: Text.WordWrap
                        font.pointSize: Tokens.textBody
                    }
                }
            }
            Repeater {
                model: detail.entry.tips

                Fact {
                    required property string modelData

                    text: "•  " + modelData
                }
            }
        }
    }

    SectionHeader {
        visible: goodToKnow.visible
        text: qsTr("Good to know")
    }
    Card {
        id: goodToKnow

        visible: detail.entry.needs !== "" || detail.entry.online !== "" || detail.entry.limits.length > 0
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                visible: detail.entry.needs !== ""
                icon: "layers"
                title: qsTr("Needs")
                description: detail.entry.needs
            }
            SettingRow {
                icon: "link"
                title: qsTr("Goes online")
                description: detail.entry.online !== "" ? detail.entry.online : qsTr("Never. It works on this computer only.")
            }
            Repeater {
                model: detail.entry.limits

                SettingRow {
                    required property string modelData

                    icon: "check"
                    title: qsTr("Not tested yet")
                    description: modelData
                }
            }
        }
    }

    ShortcutCard {
        visible: (detail.entry.shortcut ?? "") !== "" && detail.settingsPage === null
        backend: detail.backend
        shortcut: detail.entry.shortcut ?? ""
    }
    SectionHeader {
        text: qsTr("Settings")
    }
    Loader {
        visible: detail.settingsPage !== null
        width: parent.width
        sourceComponent: detail.settingsPage
    }
    Card {
        visible: detail.settingsPage === null
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Fact {
                visible: detail.entry.settings.length === 0
                text: qsTr("It has no settings of its own. The switch at the top turns it on and off; it has no commands in the palette while it is off.")
            }
            Repeater {
                model: detail.entry.settings

                SettingRow {
                    id: setting

                    required property var modelData

                    icon: "sliders"
                    title: modelData.title
                    description: modelData.about

                    Text {
                        text: qsTr("At first: %1").arg(setting.modelData.value)
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                }
            }
            TextButton {
                visible: detail.entry.settings.length > 0
                icon: "sliders"
                text: qsTr("Change them in Command palette settings")
                onClicked: detail.pageWanted("palette")
            }
        }
    }
}
