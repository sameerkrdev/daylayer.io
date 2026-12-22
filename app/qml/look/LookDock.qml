// SPDX-License-Identifier: GPL-3.0-or-later
// The dock (SYS-116 to SYS-118): the settings of Ubuntu Dock or Dash to Dock, and what the
// companion adds to them.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property LookBackend backend
    readonly property string schema: "org.gnome.shell.extensions.dash-to-dock/"

    spacing: Tokens.padMedium

    Card {
        visible: page.backend.dock === ""
        width: parent.width

        Text {
            width: parent.width
            text: qsTr("No dock is on. GNOME's own dash shows only in the overview and has no settings. Turn on Ubuntu Dock or Dash to Dock in the Extensions app to have a dock on the desktop; then its settings are here.")
            color: Tokens.text
            wrapMode: Text.WordWrap
            font.pointSize: Tokens.textBody
        }
    }
    Card {
        visible: page.backend.dock !== ""
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            LookPicks {
                backend: page.backend
                key: page.schema + "dock-position"
                icon: "move"
                title: qsTr("Side")
                options: [
                    {
                        value: "LEFT",
                        label: qsTr("Left")
                    },
                    {
                        value: "BOTTOM",
                        label: qsTr("Bottom")
                    },
                    {
                        value: "RIGHT",
                        label: qsTr("Right")
                    },
                    {
                        value: "TOP",
                        label: qsTr("Top")
                    }
                ]
            }
            LookPicks {
                backend: page.backend
                key: page.schema + "extend-height"
                kind: "flag"
                icon: "box"
                title: qsTr("Shape")
                options: [
                    {
                        value: "false",
                        label: qsTr("Floating")
                    },
                    {
                        value: "true",
                        label: qsTr("Full panel")
                    }
                ]
            }
            LookSlider {
                backend: page.backend
                key: page.schema + "dash-max-icon-size"
                icon: "grid"
                title: qsTr("Icon size")
                from: 16
                to: 96
                stepSize: 2
            }
            SettingRow {
                id: hiding

                readonly property var values: page.backend.values

                visible: values[page.schema + "dock-fixed"] !== undefined
                icon: "toBack"
                title: qsTr("Hide")
                description: qsTr("A hidden dock comes when the pointer pushes against its edge.")

                Segmented {
                    options: [
                        {
                            value: "never",
                            label: qsTr("Never")
                        },
                        {
                            value: "windows",
                            label: qsTr("Under windows")
                        },
                        {
                            value: "always",
                            label: qsTr("Always")
                        }
                    ]
                    current: {
                        if (hiding.values[page.schema + "dock-fixed"])
                            return "never";
                        return hiding.values[page.schema + "intellihide"] ? "windows" : "always";
                    }
                    onChosen: value => {
                        const values = {};
                        values[page.schema + "dock-fixed"] = value === "never";
                        values[page.schema + "autohide"] = true;
                        values[page.schema + "intellihide"] = value !== "always";
                        page.backend.changeAll(values);
                    }
                }
            }
            LookPicks {
                backend: page.backend
                key: page.schema + "transparency-mode"
                icon: "blur"
                title: qsTr("Opacity")
                options: [
                    {
                        value: "DEFAULT",
                        label: qsTr("The theme's")
                    },
                    {
                        value: "FIXED",
                        label: qsTr("Own")
                    },
                    {
                        value: "DYNAMIC",
                        label: qsTr("Near windows")
                    }
                ]
            }
            LookSlider {
                backend: page.backend
                key: page.schema + "background-opacity"
                visible: value !== undefined && page.backend.values[page.schema + "transparency-mode"] === "FIXED"
                icon: "blur"
                title: qsTr("How opaque")
                factor: 0.01
                stepSize: 5
                suffix: " %"
            }
            LookPicks {
                backend: page.backend
                key: page.schema + "running-indicator-style"
                icon: "dotted"
                title: qsTr("Signs of running apps")
                options: [
                    {
                        value: "DEFAULT",
                        label: qsTr("Plain")
                    },
                    {
                        value: "DOTS",
                        label: qsTr("Dots")
                    },
                    {
                        value: "DASHES",
                        label: qsTr("Dashes")
                    },
                    {
                        value: "SQUARES",
                        label: qsTr("Squares")
                    },
                    {
                        value: "SEGMENTED",
                        label: qsTr("Segments")
                    },
                    {
                        value: "SOLID",
                        label: qsTr("Line")
                    }
                ]
            }
            LookPicks {
                backend: page.backend
                key: page.schema + "click-action"
                icon: "select"
                title: qsTr("A click on a running app")
                options: [
                    {
                        value: "minimize",
                        label: qsTr("Minimises it")
                    },
                    {
                        value: "cycle-windows",
                        label: qsTr("Next window")
                    },
                    {
                        value: "previews",
                        label: qsTr("Shows its windows")
                    },
                    {
                        value: "focus-or-appspread",
                        label: qsTr("Spreads its windows")
                    },
                    {
                        value: "launch",
                        label: qsTr("New window")
                    },
                    {
                        value: "skip",
                        label: qsTr("Only goes there")
                    }
                ]
            }
            Divider {}
            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: page.schema + "multi-monitor",
                        icon: "monitor",
                        title: qsTr("On every screen")
                    },
                    {
                        key: page.schema + "show-trash",
                        icon: "trash",
                        title: qsTr("Rubbish bin")
                    },
                    {
                        key: page.schema + "show-mounts",
                        icon: "folder",
                        title: qsTr("Drives")
                    },
                    {
                        key: page.schema + "show-show-apps-button",
                        icon: "grid",
                        title: qsTr("Button for all apps")
                    },
                    {
                        key: page.schema + "show-apps-at-top",
                        icon: "toFront",
                        title: qsTr("That button first")
                    }
                ]
            }
        }
    }
    SectionHeader {
        visible: page.backend.dock !== ""
        text: qsTr("Added by Daylayer")
    }
    Card {
        visible: page.backend.dock !== ""
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            LookPicks {
                backend: page.backend
                key: "daylayer.dock/radius"
                kind: "number"
                icon: "box"
                title: qsTr("Corners")
                options: [
                    {
                        value: "-1",
                        label: qsTr("The theme's")
                    },
                    {
                        value: "0",
                        label: qsTr("Square")
                    },
                    {
                        value: "12",
                        label: qsTr("Soft")
                    },
                    {
                        value: "24",
                        label: qsTr("Round")
                    }
                ]
            }
            LookSlider {
                backend: page.backend
                key: "daylayer.dock/margin"
                icon: "move"
                title: qsTr("Room to the edge")
                from: 0
                to: 40
                stepSize: 2
                suffix: " px"
            }
            LookSwitches {
                backend: page.backend
                rows: [
                    {
                        key: "daylayer.dock/blur",
                        icon: "blur",
                        title: qsTr("Blur"),
                        description: qsTr("Blurs what is behind the dock. How much is on the Blur page.")
                    }
                ]
            }
            LookSlider {
                backend: page.backend
                key: "daylayer.dock/magnify"
                icon: "search"
                title: qsTr("Icons grow under the pointer")
                description: qsTr("As on macOS. 0 is off.")
                from: 0
                to: 100
                stepSize: 10
                suffix: " %"
            }
        }
    }
}
