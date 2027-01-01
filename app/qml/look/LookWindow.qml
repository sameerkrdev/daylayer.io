// SPDX-License-Identifier: GPL-3.0-or-later
// The customisation window (see customiser.h): a drawing of the desktop on top, its pages on the
// left. Everything takes effect at once; Ctrl+Z takes the last change back, Escape closes.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property LookBackend backend
    property string page: "looks"
    readonly property var pages: [
        {
            page: "looks",
            icon: "star",
            tint: "#FF9F0A",
            label: qsTr("Looks")
        },
        {
            page: "colors",
            icon: "accent",
            tint: "#FF375F",
            label: qsTr("Colours")
        },
        {
            page: "wallpaper",
            icon: "image",
            tint: "#32ADE6",
            label: qsTr("Wallpaper")
        },
        {
            page: "dock",
            icon: "grid",
            tint: "#0A84FF",
            label: qsTr("Dock")
        },
        {
            page: "bar",
            icon: "minus",
            tint: "#5E5CE6",
            label: qsTr("Top bar")
        },
        {
            page: "blur",
            icon: "blur",
            tint: "#64748B",
            label: qsTr("Blur")
        },
        {
            page: "themes",
            icon: "layers",
            tint: "#30B0C7",
            label: qsTr("Themes and icons")
        },
        {
            page: "fonts",
            icon: "text",
            tint: "#8E8E93",
            label: qsTr("Fonts")
        },
        {
            page: "desktop",
            icon: "monitor",
            tint: "#A2845E",
            label: qsTr("Windows and desktop")
        }
    ]
    // Pages whose settings need the companion, all or in part.
    readonly property bool needsCompanion: ["looks", "dock", "bar", "blur", "themes", "desktop"].includes(page)

    title: qsTr("Customise")
    width: 920
    height: 760
    minimumWidth: 760
    minimumHeight: 520
    color: Tokens.canvas
    visible: false

    onPageChanged: flick.contentY = 0

    Shortcut {
        sequence: "Ctrl+Z"
        enabled: root.backend.canUndo
        onActivated: root.backend.undo()
    }
    Shortcut {
        sequences: ["Escape", "Ctrl+W"]
        onActivated: root.close()
    }

    Component {
        id: looksPage

        LookList {
            backend: root.backend
        }
    }
    Component {
        id: colorsPage

        LookColors {
            backend: root.backend
        }
    }
    Component {
        id: wallpaperPage

        LookWallpaper {
            backend: root.backend
        }
    }
    Component {
        id: dockPage

        LookDock {
            backend: root.backend
        }
    }
    Component {
        id: barPage

        LookBar {
            backend: root.backend
        }
    }
    Component {
        id: blurPage

        LookBlur {
            backend: root.backend
        }
    }
    Component {
        id: themesPage

        LookThemes {
            backend: root.backend
        }
    }
    Component {
        id: fontsPage

        LookFonts {
            backend: root.backend
        }
    }
    Component {
        id: desktopPage

        LookDesktop {
            backend: root.backend
        }
    }

    Rectangle {
        id: nav

        width: 210
        height: parent.height
        color: Tokens.side

        Column {
            x: Tokens.padSmall
            y: Tokens.padLarge
            width: parent.width - 2 * x
            spacing: 2

            Repeater {
                model: root.pages

                NavItem {
                    required property var modelData

                    icon: modelData.icon
                    tint: modelData.tint
                    label: modelData.label
                    current: root.page === modelData.page
                    onSelected: root.page = modelData.page
                }
            }
        }
    }
    Item {
        id: top

        x: nav.width + Tokens.padLarge
        y: Tokens.padLarge
        width: root.width - x - Tokens.padLarge
        height: 190

        LookPreview {
            id: preview

            height: parent.height
            width: Math.min(height * 16 / 9, parent.width - 190)
            values: root.backend.values
            accent: root.backend.accentHex(root.backend.values["org.gnome.desktop.interface/accent-color"] ?? "") || Tokens.focus
        }
        Column {
            x: preview.width + Tokens.padLarge
            width: parent.width - x
            spacing: Tokens.padSmall

            Text {
                width: parent.width
                text: root.pages.find(entry => entry.page === root.page).label
                color: Tokens.text
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textTitle
                font.bold: true
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Text {
                width: parent.width
                text: qsTr("Changes take effect at once.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
            TextButton {
                icon: "undo"
                text: qsTr("Undo")
                label: qsTr("Undo the last change, Ctrl+Z")
                enabled: root.backend.canUndo
                onClicked: root.backend.undo()
            }
        }
    }
    Flickable {
        id: flick

        x: top.x
        y: top.y + top.height + Tokens.padMedium
        width: top.width
        height: root.height - y
        contentHeight: content.implicitHeight + Tokens.padLarge
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        Column {
            id: content

            width: parent.width
            spacing: Tokens.padMedium

            Card {
                visible: root.backend.message !== ""
                width: parent.width

                Text {
                    width: parent.width
                    text: root.backend.message
                    textFormat: Text.PlainText
                    color: Tokens.text
                    wrapMode: Text.Wrap
                    font.pointSize: Tokens.textBody
                    Accessible.role: Accessible.AlertMessage
                    Accessible.name: text
                }
            }
            Card {
                visible: root.needsCompanion && root.backend.missing !== ""
                width: parent.width

                Text {
                    width: parent.width
                    text: root.backend.missing
                    color: Tokens.muted
                    wrapMode: Text.Wrap
                    font.pointSize: Tokens.textBody
                }
            }
            Loader {
                id: shown

                width: parent.width
                onLoaded: turn.restart()

                Arrive {
                    id: turn

                    target: shown
                    from: 1
                    rise: 10
                }

                sourceComponent: ({
                        looks: looksPage,
                        colors: colorsPage,
                        wallpaper: wallpaperPage,
                        dock: dockPage,
                        bar: barPage,
                        blur: blurPage,
                        themes: themesPage,
                        fonts: fontsPage,
                        desktop: desktopPage
                    })[root.page]
            }
        }
    }
}
