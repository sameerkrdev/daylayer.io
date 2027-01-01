// SPDX-License-Identifier: GPL-3.0-or-later
// Themes and icons (SYS-123): those installed on this computer, by kind.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property LookBackend backend
    property string kind: "icons"
    readonly property var kinds: ({
            icons: {
                key: "org.gnome.desktop.interface/icon-theme",
                folder: "~/.local/share/icons",
                about: qsTr("The pictures of apps, folders and files.")
            },
            cursors: {
                key: "org.gnome.desktop.interface/cursor-theme",
                folder: "~/.local/share/icons",
                about: qsTr("The pointer. Some apps take it only after they are started again.")
            },
            gtk: {
                key: "org.gnome.desktop.interface/gtk-theme",
                folder: "~/.local/share/themes",
                about: qsTr("The look of older apps. Newer GNOME apps, such as Files and Settings, ignore it and follow only the mode and the accent colour.")
            },
            shell: {
                key: "daylayer.shell/theme",
                folder: "~/.local/share/themes",
                about: qsTr("The top bar, menus and overview. A theme made for another GNOME can look broken: choose GNOME's own to go back. Needs Daylayer's GNOME extension.")
            },
            sounds: {
                key: "org.gnome.desktop.sound/theme-name",
                folder: "~/.local/share/sounds",
                about: qsTr("The sounds of the desktop.")
            }
        })
    readonly property var now: kinds[kind]

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Segmented {
                options: [
                    {
                        value: "icons",
                        label: qsTr("Icons")
                    },
                    {
                        value: "cursors",
                        label: qsTr("Pointer")
                    },
                    {
                        value: "gtk",
                        label: qsTr("Older apps")
                    },
                    {
                        value: "shell",
                        label: qsTr("Shell")
                    },
                    {
                        value: "sounds",
                        label: qsTr("Sounds")
                    }
                ]
                current: page.kind
                onChosen: value => page.kind = value
            }
            Text {
                width: parent.width
                text: page.now.about
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
            ListView {
                id: list

                // Read again when another kind is shown, not whenever a setting changes.
                model: page.kind === "shell" ? [""].concat(page.backend.themes("shell")) : page.backend.themes(page.kind)
                width: parent.width
                height: Math.min(340, contentHeight)
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                ScrollThumb {}

                activeFocusOnTab: true
                keyNavigationEnabled: true
                highlightMoveDuration: 0
                Accessible.role: Accessible.List
                Accessible.name: page.now.about
                Keys.onReturnPressed: page.backend.change(page.now.key, model[currentIndex])
                Keys.onSpacePressed: page.backend.change(page.now.key, model[currentIndex])

                delegate: Rectangle {
                    id: theme

                    required property string modelData
                    required property int index
                    readonly property bool chosen: page.backend.values[page.now.key] === modelData

                    width: ListView.view.width
                    height: 40
                    radius: Tokens.radiusControl
                    color: mouse.containsMouse ? Tokens.elevated : (chosen ? Tokens.selected : "transparent")
                    border.color: list.activeFocus && ListView.isCurrentItem ? Tokens.focus : "transparent"
                    border.width: Tokens.focusWidth
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: label.text
                    Accessible.checked: chosen
                    Accessible.onPressAction: page.backend.change(page.now.key, modelData)

                    Text {
                        id: label

                        x: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - x - pictures.width - check.width - 3 * Tokens.padSmall
                        text: theme.modelData === "" ? qsTr("GNOME's own") : theme.modelData
                        textFormat: Text.PlainText
                        color: Tokens.text
                        elide: Text.ElideRight
                        font.pointSize: Tokens.textBody
                    }
                    Row {
                        id: pictures

                        anchors.right: check.left
                        anchors.rightMargin: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Tokens.padSmall

                        Repeater {
                            model: page.kind === "icons" ? page.backend.iconsOf(theme.modelData) : []

                            Image {
                                required property string modelData

                                width: 26
                                height: 26
                                source: modelData
                                sourceSize: Qt.size(52, 52)
                                asynchronous: true
                            }
                        }
                    }
                    Icon {
                        id: check

                        anchors.right: parent.right
                        anchors.rightMargin: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        opacity: theme.chosen ? 1 : 0
                        name: "check"
                        color: Tokens.focus
                    }
                    MouseArea {
                        id: mouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            list.currentIndex = theme.index;
                            page.backend.change(page.now.key, theme.modelData);
                        }
                    }
                }
            }
            Text {
                width: parent.width
                text: qsTr("To add one, unpack it into %1 so that its folder is right in there, then open this page again. Daylayer unpacks no themes itself.").arg(page.now.folder)
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
        }
    }
    Card {
        width: parent.width

        LookPicks {
            backend: page.backend
            key: "org.gnome.desktop.interface/cursor-size"
            kind: "number"
            title: qsTr("Pointer size")
            options: [
                {
                    value: "24",
                    label: qsTr("Normal")
                },
                {
                    value: "32",
                    label: qsTr("Medium")
                },
                {
                    value: "48",
                    label: qsTr("Large")
                },
                {
                    value: "64",
                    label: qsTr("Larger")
                }
            ]
        }
    }
}
