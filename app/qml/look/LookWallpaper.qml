// SPDX-License-Identifier: GPL-3.0-or-later
// Wallpaper (SYS-115): the pictures on this computer, one of the user's own, a slideshow, or
// colours, for the light and the dark mode.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property LookBackend backend
    readonly property string schema: "org.gnome.desktop.background/"
    property string where: "both"
    property int minutes: 30
    // [upper colour, lower colour], our own.
    readonly property var gradients: [["#F6D5C3", "#8FB8DE"], ["#FFB88C", "#DE6262"], ["#A8E6CF", "#3B8D99"], ["#C9D6FF", "#8E9EDB"], ["#232946", "#0F1020"], ["#3A1C71", "#141E30"], ["#134E5E", "#0B1F26"], ["#4A4E57", "#17181B"]]

    function useColors(upper: string, lower: string): void {
        const values = {};
        values[schema + "primary-color"] = upper;
        values[schema + "secondary-color"] = lower;
        values[schema + "color-shading-type"] = upper === lower ? "solid" : "vertical";
        values[schema + "picture-options"] = "none";
        backend.changeAll(values);
    }

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "image"
                title: qsTr("Change it for")
                description: qsTr("GNOME keeps one wallpaper for light mode and one for dark mode.")

                Segmented {
                    options: [
                        {
                            value: "both",
                            label: qsTr("Both")
                        },
                        {
                            value: "light",
                            label: qsTr("Light")
                        },
                        {
                            value: "dark",
                            label: qsTr("Dark")
                        }
                    ]
                    current: page.where
                    onChosen: value => page.where = value
                }
            }
            GridView {
                id: grid

                readonly property int columns: 4

                width: parent.width
                height: Math.min(300, contentHeight)
                cellWidth: Math.floor(width / columns)
                cellHeight: Math.round(cellWidth * 0.62)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: page.backend.wallpapers()
                activeFocusOnTab: true
                keyNavigationEnabled: true
                Accessible.role: Accessible.List
                Accessible.name: qsTr("Wallpapers")
                Keys.onReturnPressed: page.backend.setPicture(model[currentIndex], page.where)
                Keys.onSpacePressed: page.backend.setPicture(model[currentIndex], page.where)

                delegate: Item {
                    id: tile

                    required property string modelData
                    required property int index
                    readonly property string name: decodeURIComponent(modelData.split("/").pop())
                    readonly property bool chosen: page.backend.values[page.schema + "picture-uri"] === modelData || page.backend.values[page.schema + "picture-uri-dark"] === modelData

                    width: grid.cellWidth
                    height: grid.cellHeight
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Use the wallpaper %1").arg(name)
                    Accessible.onPressAction: page.backend.setPicture(modelData, page.where)

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 4
                        radius: 6
                        color: Tokens.fill
                        border.color: tile.chosen || (grid.activeFocus && tile.GridView.isCurrentItem) ? Tokens.focus : "transparent"
                        border.width: Tokens.focusWidth

                        Text {
                            visible: picture.status !== Image.Ready
                            anchors.fill: parent
                            anchors.margins: Tokens.space
                            text: tile.name
                            textFormat: Text.PlainText
                            color: Tokens.muted
                            wrapMode: Text.Wrap
                            elide: Text.ElideRight
                            font.pointSize: Tokens.textHint
                        }
                        Image {
                            id: picture

                            anchors.fill: parent
                            anchors.margins: Tokens.focusWidth
                            source: tile.modelData
                            sourceSize.width: 240
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            grid.currentIndex = tile.index;
                            page.backend.setPicture(tile.modelData, page.where);
                        }
                    }
                }
            }
            SettingRow {
                icon: "folder"
                title: qsTr("Your own picture")
                description: qsTr("It is used from where it is, so keep it there. Pictures in ~/.local/share/backgrounds are in the list above.")

                TextButton {
                    text: qsTr("Choose")
                    label: qsTr("Choose a picture as the wallpaper")
                    onClicked: page.backend.choosePicture(page.where)
                }
            }
            LookPicks {
                backend: page.backend
                key: page.schema + "picture-options"
                icon: "fullscreen"
                title: qsTr("Fit")
                options: [
                    {
                        value: "zoom",
                        label: qsTr("Fill")
                    },
                    {
                        value: "scaled",
                        label: qsTr("Whole")
                    },
                    {
                        value: "centered",
                        label: qsTr("Centre")
                    },
                    {
                        value: "stretched",
                        label: qsTr("Stretch")
                    },
                    {
                        value: "wallpaper",
                        label: qsTr("Tiles")
                    },
                    {
                        value: "spanned",
                        label: qsTr("All screens")
                    }
                ]
            }
        }
    }
    SectionHeader {
        text: qsTr("Slideshow")
    }
    Card {
        width: parent.width

        SettingRow {
            icon: "film"
            title: qsTr("A folder's pictures in turn")
            description: qsTr("GNOME changes them by itself, also while Daylayer is off. After adding pictures, choose the folder again.")

            Row {
                spacing: Tokens.padSmall

                Stepper {
                    from: 5
                    to: 240
                    stepSize: 5
                    value: page.minutes
                    suffix: qsTr(" min")
                    label: qsTr("Minutes for each picture")
                    onMoved: value => page.minutes = value
                }
                TextButton {
                    text: qsTr("Choose folder")
                    onClicked: page.backend.chooseSlideshow(page.minutes)
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Colours")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Flow {
                width: parent.width
                spacing: Tokens.padSmall

                Repeater {
                    model: page.gradients

                    Rectangle {
                        id: sample

                        required property var modelData

                        width: 62
                        height: 40
                        radius: 8
                        border.color: activeFocus ? Tokens.focus : Tokens.border
                        border.width: activeFocus ? Tokens.focusWidth : 1
                        activeFocusOnTab: true
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("Wallpaper from %1 to %2").arg(modelData[0]).arg(modelData[1])
                        Accessible.onPressAction: page.useColors(modelData[0], modelData[1])
                        Keys.onSpacePressed: page.useColors(modelData[0], modelData[1])
                        gradient: Gradient {
                            GradientStop {
                                position: 0
                                color: sample.modelData[0]
                            }
                            GradientStop {
                                position: 1
                                color: sample.modelData[1]
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.useColors(sample.modelData[0], sample.modelData[1])
                        }
                    }
                }
            }
            SettingRow {
                icon: "accent"
                title: qsTr("Your own colours")
                description: qsTr("Such as #2E3440. The same twice gives one plain colour. They are the same in light and dark mode.")

                Row {
                    id: own

                    readonly property bool valid: /^#[0-9a-f]{6}$/i.test(upper.text) && /^#[0-9a-f]{6}$/i.test(lower.text)

                    spacing: Tokens.padSmall

                    TextArea {
                        id: upper

                        implicitWidth: 92
                        singleLine: true
                        label: qsTr("Top")
                    }
                    TextArea {
                        id: lower

                        implicitWidth: 92
                        singleLine: true
                        label: qsTr("Bottom")
                    }
                    TextButton {
                        text: qsTr("Use")
                        label: qsTr("Use these colours as the wallpaper")
                        enabled: own.valid
                        onClicked: page.useColors(upper.text, lower.text)
                    }
                }
            }
        }
    }
    Text {
        width: parent.width
        text: qsTr("The lock screen shows the same wallpaper, blurred: GNOME has no setting for another one. Daylayer downloads no pictures.")
        color: Tokens.muted
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textHint
    }
}
