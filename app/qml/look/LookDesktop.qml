// SPDX-License-Identifier: GPL-3.0-or-later
// Windows and desktop, and sounds (SYS-125 to SYS-127). Workspaces, hot corners and tiling are on
// the Windows feature's page; what GNOME's own settings do well is only linked.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property LookBackend backend
    readonly property string wm: "org.gnome.desktop.wm.preferences/"
    readonly property string buttons: backend.values[wm + "button-layout"] ?? ":close"
    readonly property bool atLeft: buttons.split(":")[0].includes("close")

    // Close is always there: a window without it can only be closed with keys.
    function setButtons(left: bool, minimize: bool, maximize: bool): void {
        const names = (minimize ? ["minimize"] : []).concat(maximize ? ["maximize"] : []);
        backend.change(wm + "button-layout", left ? ["close"].concat(names).join(",") + ":" : ":" + names.concat("close").join(","));
    }

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Windows")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            LookRow {
                backend: page.backend
                key: page.wm + "button-layout"
                icon: "swap"
                title: qsTr("Buttons on the")

                Segmented {
                    options: [
                        {
                            value: "left",
                            label: qsTr("Left")
                        },
                        {
                            value: "right",
                            label: qsTr("Right")
                        }
                    ]
                    current: page.atLeft ? "left" : "right"
                    onChosen: value => page.setButtons(value === "left", page.buttons.includes("minimize"), page.buttons.includes("maximize"))
                }
            }
            LookRow {
                backend: page.backend
                key: page.wm + "button-layout"
                icon: "minus"
                title: qsTr("Minimise button")

                Toggle {
                    checked: page.buttons.includes("minimize")
                    label: qsTr("Minimise button")
                    onToggled: value => page.setButtons(page.atLeft, value, page.buttons.includes("maximize"))
                }
            }
            LookRow {
                backend: page.backend
                key: page.wm + "button-layout"
                icon: "box"
                title: qsTr("Maximise button")

                Toggle {
                    checked: page.buttons.includes("maximize")
                    label: qsTr("Maximise button")
                    onToggled: value => page.setButtons(page.atLeft, page.buttons.includes("minimize"), value)
                }
            }
            LookPicks {
                backend: page.backend
                key: page.wm + "action-double-click-titlebar"
                icon: "select"
                title: qsTr("Double click on a title bar")
                options: [
                    {
                        value: "toggle-maximize",
                        label: qsTr("Maximises")
                    },
                    {
                        value: "toggle-maximize-vertically",
                        label: qsTr("Full height")
                    },
                    {
                        value: "minimize",
                        label: qsTr("Minimises")
                    },
                    {
                        value: "none",
                        label: qsTr("Nothing")
                    }
                ]
            }
            LookPicks {
                backend: page.backend
                key: page.wm + "focus-mode"
                icon: "mouse"
                title: qsTr("A window gets the keyboard")
                options: [
                    {
                        value: "click",
                        label: qsTr("With a click")
                    },
                    {
                        value: "sloppy",
                        label: qsTr("Under the pointer")
                    },
                    {
                        value: "mouse",
                        label: qsTr("Only under it")
                    }
                ]
            }
            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: "org.gnome.mutter/center-new-windows",
                        icon: "monitor",
                        title: qsTr("New windows in the middle")
                    },
                    {
                        key: "org.gnome.desktop.interface/enable-animations",
                        icon: "play",
                        title: qsTr("Animations")
                    }
                ]
            }
            LookPicks {
                backend: page.backend
                key: "daylayer.windows/speed"
                kind: "number"
                icon: "timer"
                title: qsTr("How fast things move")
                description: qsTr("Needs Daylayer's GNOME extension.")
                options: [
                    {
                        value: "50",
                        label: qsTr("Twice as fast")
                    },
                    {
                        value: "75",
                        label: qsTr("Faster")
                    },
                    {
                        value: "100",
                        label: qsTr("GNOME's")
                    },
                    {
                        value: "150",
                        label: qsTr("Slower")
                    }
                ]
            }
            SettingRow {
                icon: "layers"
                title: qsTr("Workspaces, hot corners and tiling")
                description: qsTr("They are on the page of the Windows feature.")

                TextButton {
                    text: qsTr("Open")
                    label: qsTr("Open the Windows settings")
                    onClicked: page.backend.openFeature("windows")
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Desktop icons")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Text {
                visible: page.backend.icons === ""
                width: parent.width
                text: qsTr("No extension for desktop icons is on that has settings here. GNOME itself shows none.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textBody
            }
            LookPicks {
                backend: page.backend
                key: page.backend.icons + "/icon-size"
                icon: "grid"
                title: qsTr("Size")
                options: [
                    {
                        value: "tiny",
                        label: qsTr("Tiny")
                    },
                    {
                        value: "small",
                        label: qsTr("Small")
                    },
                    {
                        value: "standard",
                        label: qsTr("Normal")
                    },
                    {
                        value: "large",
                        label: qsTr("Large")
                    }
                ]
            }
            LookPicks {
                backend: page.backend
                key: page.backend.icons + "/start-corner"
                icon: "move"
                title: qsTr("New icons go to")
                options: [
                    {
                        value: "top-left",
                        label: qsTr("Top left")
                    },
                    {
                        value: "top-right",
                        label: qsTr("Top right")
                    },
                    {
                        value: "bottom-left",
                        label: qsTr("Bottom left")
                    },
                    {
                        value: "bottom-right",
                        label: qsTr("Bottom right")
                    }
                ]
            }
            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: page.backend.icons + "/show-home",
                        icon: "folder",
                        title: qsTr("Home folder")
                    },
                    {
                        key: page.backend.icons + "/show-trash",
                        icon: "trash",
                        title: qsTr("Rubbish bin")
                    },
                    {
                        key: page.backend.icons + "/show-volumes",
                        icon: "folder",
                        title: qsTr("Drives")
                    }
                ]
            }
        }
    }
    SectionHeader {
        text: qsTr("Sound and more")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: "org.gnome.desktop.sound/event-sounds",
                        icon: "sound",
                        title: qsTr("Sounds for events"),
                        description: qsTr("Which ones is on the Themes page.")
                    }
                ]
            }
            SettingRow {
                icon: "mouse"
                title: qsTr("In GNOME's settings")
                description: qsTr("GNOME has these already.")

                Row {
                    spacing: Tokens.padSmall

                    TextButton {
                        text: qsTr("Mouse and touchpad")
                        onClicked: page.backend.openSettings("mouse")
                    }
                    TextButton {
                        text: qsTr("Sound")
                        onClicked: page.backend.openSettings("sound")
                    }
                    TextButton {
                        text: qsTr("Screens")
                        onClicked: page.backend.openSettings("display")
                    }
                }
            }
        }
    }
}
