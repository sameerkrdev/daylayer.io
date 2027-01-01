// SPDX-License-Identifier: GPL-3.0-or-later
// The file tools. They start with a place to drop files and all tools; with a file open, they show
// it in the middle, the tools that fit it at the left and the chosen one's options at the right.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: root

    required property MediaBackend backend

    ToolCatalog {
        id: catalog
    }
    Loader {
        focus: true
        anchors.fill: parent
        sourceComponent: root.backend.files.length > 0 ? open : start
    }
    Component {
        id: open

        ToolFile {
            backend: root.backend
            catalog: catalog
        }
    }
    Component {
        id: start

        Flickable {
            id: flick

            contentHeight: page.implicitHeight + 2 * Tokens.padLarge
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            Column {
                id: page

                x: 2 * Tokens.padLarge
                y: Tokens.padLarge
                width: flick.width - 2 * x
                spacing: 2 * Tokens.padMedium

                Rectangle {
                    width: parent.width
                    height: 150
                    radius: Tokens.radiusTransient
                    color: drops.containsDrag ? Tokens.selected : Tokens.side

                    Canvas {
                        readonly property color line: drops.containsDrag ? Tokens.focus : Qt.alpha(Tokens.muted, 0.5)

                        anchors.fill: parent
                        onLineChanged: requestPaint()
                        onPaint: {
                            const ctx = getContext("2d");
                            ctx.reset();
                            ctx.strokeStyle = line;
                            ctx.lineWidth = 1.5;
                            ctx.setLineDash([5, 4]);
                            ctx.roundedRect(1, 1, width - 2, height - 2, 18, 18);
                            ctx.stroke();
                        }
                    }
                    Row {
                        anchors.centerIn: parent
                        spacing: 2 * Tokens.padMedium

                        Row {
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: -10

                            IconTile {
                                size: 46
                                icon: "film"
                                tint: "#5E5CE6"
                            }
                            IconTile {
                                size: 46
                                icon: "image"
                                tint: "#0A84FF"
                            }
                            IconTile {
                                size: 46
                                icon: "note"
                                tint: "#FF453A"
                            }
                        }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: Tokens.space

                            Text {
                                text: qsTr("Drop a video, sound, picture or PDF")
                                color: Tokens.text
                                font.pointSize: Tokens.textTitle - 2
                                font.weight: Font.DemiBold
                            }
                            Text {
                                text: qsTr("You then see it here, with only the tools that fit it. Files stay on this computer.")
                                color: Tokens.muted
                                font.pointSize: Tokens.textBody
                            }
                        }
                        TextButton {
                            anchors.verticalCenter: parent.verticalCenter
                            height: 42
                            primary: true
                            icon: "plus"
                            text: qsTr("Choose files")
                            onClicked: {
                                root.backend.tool = "";
                                root.backend.chooseFiles();
                            }
                        }
                    }
                }
                Repeater {
                    model: catalog.groups

                    Item {
                        id: group

                        required property var modelData

                        width: page.width
                        height: tiles.implicitHeight

                        SectionHeader {
                            y: Tokens.padLarge
                            text: group.modelData.name
                        }
                        Grid {
                            id: tiles

                            x: 96
                            width: parent.width - x
                            columns: width > 1000 ? 4 : 3
                            spacing: 10

                            Repeater {
                                model: group.modelData.ids

                                Rectangle {
                                    id: tile

                                    required property string modelData
                                    readonly property var tool: catalog.all[modelData]

                                    function choose(): void {
                                        root.backend.tool = modelData;
                                        root.backend.chooseFiles();
                                    }

                                    width: (tiles.width - (tiles.columns - 1) * tiles.spacing) / tiles.columns
                                    height: 58
                                    radius: Tokens.radiusCard
                                    color: tileMouse.containsMouse ? Tokens.elevated : Tokens.surface
                                    border.color: activeFocus ? Tokens.focus : Tokens.border
                                    border.width: activeFocus ? Tokens.focusWidth : 1
                                    activeFocusOnTab: true
                                    Accessible.role: Accessible.Button
                                    Accessible.name: tool.name
                                    Accessible.description: tool.about
                                    Accessible.onPressAction: choose()
                                    Keys.onSpacePressed: choose()
                                    Keys.onReturnPressed: choose()

                                    IconTile {
                                        id: mark

                                        x: Tokens.padMedium
                                        anchors.verticalCenter: parent.verticalCenter
                                        size: 34
                                        icon: tile.tool.icon
                                        tint: tile.tool.tint
                                    }
                                    Column {
                                        x: mark.x + mark.width + Tokens.padMedium
                                        width: parent.width - x - Tokens.padSmall
                                        anchors.verticalCenter: parent.verticalCenter

                                        Text {
                                            width: parent.width
                                            elide: Text.ElideRight
                                            text: tile.tool.name
                                            color: Tokens.text
                                            font.pointSize: Tokens.textBody
                                            font.weight: Font.DemiBold
                                        }
                                        Text {
                                            width: parent.width
                                            elide: Text.ElideRight
                                            text: tile.tool.brief
                                            color: Tokens.muted
                                            font.pointSize: Tokens.textHint
                                        }
                                    }
                                    MouseArea {
                                        id: tileMouse

                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: tile.choose()
                                    }
                                }
                            }
                        }
                    }
                }
                JobList {
                    width: parent.width
                    backend: root.backend
                    without: "file-tools"
                }
            }
        }
    }
    DropArea {
        id: drops

        anchors.fill: parent
        onEntered: drag => drag.accepted = drag.hasUrls
        onDropped: drop => root.backend.addFiles(drop.urls)
    }
}
