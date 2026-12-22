// SPDX-License-Identifier: GPL-3.0-or-later
// Fonts (SYS-124): which, how large and how they are drawn, with a text to see them in.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property LookBackend backend
    readonly property string schema: "org.gnome.desktop.interface/"
    readonly property var kinds: [
        {
            value: "org.gnome.desktop.interface/font-name",
            label: qsTr("Interface")
        },
        {
            value: "org.gnome.desktop.interface/document-font-name",
            label: qsTr("Documents")
        },
        {
            value: "org.gnome.desktop.interface/monospace-font-name",
            label: qsTr("Fixed width")
        },
        {
            value: "org.gnome.desktop.wm.preferences/titlebar-font",
            label: qsTr("Title bars")
        }
    ].filter(kind => backend.values[kind.value] !== undefined)
    property string key: "org.gnome.desktop.interface/font-name"
    readonly property var families: Qt.fontFamilies()
    readonly property var font: backend.fontOf(backend.values[key] ?? "")

    function use(family: string): void {
        backend.change(key, backend.fontText(family, font.size));
    }

    spacing: Tokens.padMedium

    Card {
        visible: page.kinds.length > 0
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Segmented {
                options: page.kinds
                current: page.key
                onChosen: value => page.key = value
            }
            // The family without the words for its weight, which Qt does not take as a name.
            Text {
                width: parent.width
                text: qsTr("The quick brown fox jumps over the lazy dog. 0123456789 {}[]()")
                color: Tokens.text
                wrapMode: Text.WordWrap
                font.family: page.families.filter(name => page.font.family.startsWith(name)).sort((a, b) => b.length - a.length)[0] ?? page.font.family
                font.pointSize: Math.max(4, page.font.size)
            }
            SettingRow {
                icon: "text"
                title: page.font.family
                description: qsTr("Search for another one below.")

                Stepper {
                    from: 6
                    to: 32
                    stepSize: 1
                    value: page.font.size
                    label: qsTr("Font size")
                    onMoved: value => page.backend.change(page.key, page.backend.fontText(page.font.family, value))
                }
            }
            TextArea {
                id: search

                width: parent.width
                singleLine: true
                label: qsTr("Search fonts")
            }
            ListView {
                id: list

                model: page.families.filter(name => name.toLowerCase().includes(search.text.trim().toLowerCase()))
                width: parent.width
                height: Math.min(240, contentHeight)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                activeFocusOnTab: true
                keyNavigationEnabled: true
                highlightMoveDuration: 0
                Accessible.role: Accessible.List
                Accessible.name: qsTr("Fonts")
                Keys.onReturnPressed: page.use(model[currentIndex])
                Keys.onSpacePressed: page.use(model[currentIndex])

                delegate: Rectangle {
                    id: family

                    required property string modelData
                    required property int index

                    width: ListView.view.width
                    height: 32
                    radius: Tokens.radiusControl
                    color: mouse.containsMouse ? Tokens.elevated : (page.font.family === modelData ? Tokens.selected : "transparent")
                    border.color: list.activeFocus && ListView.isCurrentItem ? Tokens.focus : "transparent"
                    border.width: Tokens.focusWidth
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData
                    Accessible.checked: page.font.family === modelData
                    Accessible.onPressAction: page.use(modelData)

                    Text {
                        x: Tokens.padSmall
                        width: parent.width - 2 * x
                        anchors.verticalCenter: parent.verticalCenter
                        text: family.modelData
                        textFormat: Text.PlainText
                        color: Tokens.text
                        elide: Text.ElideRight
                        font.family: family.modelData
                        font.pointSize: Tokens.textBody
                    }
                    MouseArea {
                        id: mouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            list.currentIndex = family.index;
                            page.use(family.modelData);
                        }
                    }
                }
            }
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            LookPicks {
                backend: page.backend
                key: page.schema + "text-scaling-factor"
                kind: "number"
                icon: "fullscreen"
                title: qsTr("Size of all text")
                options: [
                    {
                        value: "0.9",
                        label: "90 %"
                    },
                    {
                        value: "1",
                        label: "100 %"
                    },
                    {
                        value: "1.1",
                        label: "110 %"
                    },
                    {
                        value: "1.25",
                        label: "125 %"
                    },
                    {
                        value: "1.5",
                        label: "150 %"
                    }
                ]
            }
            LookPicks {
                backend: page.backend
                key: page.schema + "font-hinting"
                icon: "text"
                title: qsTr("Hinting")
                description: qsTr("Fits letters to the pixels. Less keeps their shape, more is sharper on older screens.")
                options: [
                    {
                        value: "none",
                        label: qsTr("None")
                    },
                    {
                        value: "slight",
                        label: qsTr("Slight")
                    },
                    {
                        value: "medium",
                        label: qsTr("Medium")
                    },
                    {
                        value: "full",
                        label: qsTr("Full")
                    }
                ]
            }
            LookPicks {
                backend: page.backend
                key: page.schema + "font-antialiasing"
                icon: "text"
                title: qsTr("Smooth edges")
                options: [
                    {
                        value: "none",
                        label: qsTr("None")
                    },
                    {
                        value: "grayscale",
                        label: qsTr("Grey")
                    },
                    {
                        value: "rgba",
                        label: qsTr("Colour, for LCD")
                    }
                ]
            }
        }
    }
}
