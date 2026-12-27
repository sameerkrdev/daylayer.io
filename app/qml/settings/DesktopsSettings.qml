// SPDX-License-Identifier: GPL-3.0-or-later
// GNOME's desktops by mouse (WRK-110): how they lie, the small ones in the overview, their names,
// hot corners and scrolling.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property DesktopBackend parts: backend.desktopParts
    property var commands: []
    readonly property var corners: {
        try {
            return JSON.parse(Preferences.desktopsCorners) ?? {};
        } catch (error) {
            return {};
        }
    }
    readonly property var places: [
        {
            id: "top-left",
            name: qsTr("Top left")
        },
        {
            id: "top-right",
            name: qsTr("Top right")
        },
        {
            id: "bottom-left",
            name: qsTr("Bottom left")
        },
        {
            id: "bottom-right",
            name: qsTr("Bottom right")
        },
        {
            id: "bottom",
            name: qsTr("The whole bottom edge")
        }
    ]
    readonly property var actions: [
        {
            value: "nothing",
            label: qsTr("Nothing")
        },
        {
            value: "overview-toggle",
            label: qsTr("Overview")
        },
        {
            value: "apps",
            label: qsTr("Apps")
        },
        {
            value: "show-desktop",
            label: qsTr("Show the desktop")
        },
        {
            value: "desktop-next",
            label: qsTr("Next desktop")
        },
        {
            value: "desktop-previous",
            label: qsTr("Desktop before")
        },
        {
            value: "last-window",
            label: qsTr("The window used before")
        },
        {
            value: "notifications",
            label: qsTr("Notifications")
        },
        {
            value: "quick-settings",
            label: qsTr("Quick settings")
        },
        {
            value: "palette",
            label: qsTr("Daylayer's palette")
        },
        {
            value: "clipboard",
            label: qsTr("Clipboard history")
        },
        {
            value: "screenshot",
            label: qsTr("Screenshot")
        }
    ]
    readonly property bool ownStrip: !["gnome", "hidden"].includes(Preferences.desktopsStrip)

    // GNOME has a corner of its own only at the top left.
    function actionsFor(place: string): var {
        const own = place === "top-left" ? [
            {
                value: "gnome",
                label: qsTr("As GNOME")
            }
        ] : [];
        return own.concat(actions, commands);
    }
    function choose(place: string, action: string): void {
        const next = Object.assign({}, corners);
        next[place] = action;
        Preferences.desktopsCorners = JSON.stringify(next);
    }

    spacing: Tokens.padMedium
    Component.onCompleted: {
        commands = backend.commandActions();
        parts.look();
    }

    Notice {
        visible: page.backend.companionRuns && page.parts.missing !== ""
        text: page.parts.missing
    }
    Repeater {
        model: page.parts.others.filter(other => other.desktops)

        Notice {
            id: other

            required property var modelData

            text: qsTr("%1 also changes the desktops or the overview. Use one of them. You can turn it on again in GNOME's Extensions.").arg(other.modelData.name)

            TextButton {
                text: qsTr("Turn off %1").arg(other.modelData.name)
                onClicked: page.parts.turnOff(other.modelData.id)
            }
        }
    }

    SectionHeader {
        text: qsTr("In the overview")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Row {
                spacing: Tokens.padMedium

                Icon {
                    y: 6
                    name: "layers"
                    color: Tokens.text
                }
                Column {
                    spacing: Tokens.padSmall

                    Text {
                        text: qsTr("Small desktops")
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                        font.weight: Font.Medium
                    }
                    Segmented {
                        wrapWidth: page.width - 90
                        options: [
                            {
                                value: "gnome",
                                label: qsTr("As GNOME")
                            },
                            {
                                value: "left",
                                label: qsTr("Left")
                            },
                            {
                                value: "right",
                                label: qsTr("Right")
                            },
                            {
                                value: "top",
                                label: qsTr("Top")
                            },
                            {
                                value: "bottom",
                                label: qsTr("Bottom")
                            },
                            {
                                value: "hidden",
                                label: qsTr("None")
                            }
                        ]
                        current: Preferences.desktopsStrip
                        onChosen: value => Preferences.desktopsStrip = value
                    }
                    Text {
                        visible: page.ownStrip
                        width: page.width - 90
                        text: qsTr("Click one to go there, drag windows between them, drag a desktop by its name to another place, and close it with the button that comes when you point at it.")
                        color: Tokens.muted
                        wrapMode: Text.Wrap
                        font.pointSize: Tokens.textHint
                    }
                }
            }
            SettingRow {
                visible: page.ownStrip
                icon: "sliders"
                title: qsTr("Size of the small desktops")
                description: qsTr("Percent of the screen.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.desktopsStripSize
                    from: 5
                    to: 30
                    suffix: " %"
                    label: qsTr("Size of the small desktops")
                    onMoved: value => Preferences.desktopsStripSize = value
                }
            }
            SettingRow {
                visible: page.ownStrip
                icon: "text"
                title: qsTr("Names under them")
                description: qsTr("A desktop is also dragged by its name.")

                Toggle {
                    checked: Preferences.desktopsStripNames
                    label: qsTr("Names under the small desktops")
                    onToggled: value => Preferences.desktopsStripNames = value
                }
            }
            SettingRow {
                icon: "horizontal"
                title: qsTr("Dash")
                description: qsTr("The row of apps in the overview. Not with Ubuntu Dock, which takes its place.")

                Segmented {
                    options: [
                        {
                            value: "gnome",
                            label: qsTr("Bottom")
                        },
                        {
                            value: "top",
                            label: qsTr("Top")
                        },
                        {
                            value: "hidden",
                            label: qsTr("None")
                        }
                    ]
                    current: Preferences.desktopsDash
                    onChosen: value => Preferences.desktopsDash = value
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Going between desktops")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "vertical"
                title: qsTr("Where the next desktop is")
                description: qsTr("Below also turns GNOME's keys and swipes for it: up and down, and the overview to the sides.")

                Segmented {
                    options: [
                        {
                            value: "beside",
                            label: qsTr("Beside")
                        },
                        {
                            value: "below",
                            label: qsTr("Below")
                        }
                    ]
                    current: Preferences.desktopsVertical ? "below" : "beside"
                    onChosen: value => Preferences.desktopsVertical = value === "below"
                }
            }
            SettingRow {
                icon: "scroll"
                title: qsTr("Scroll on the top bar")
                description: qsTr("Goes to the next desktop or the one before.")

                Toggle {
                    checked: Preferences.desktopsScrollBar
                    label: qsTr("Scroll on the top bar")
                    onToggled: value => Preferences.desktopsScrollBar = value
                }
            }
            SettingRow {
                icon: "mouse"
                title: qsTr("Scroll at a side of the screen")
                description: qsTr("On the outermost line of pixels, which takes clicks there too.")

                Segmented {
                    options: [
                        {
                            value: "",
                            label: qsTr("Off")
                        },
                        {
                            value: "left",
                            label: qsTr("Left")
                        },
                        {
                            value: "right",
                            label: qsTr("Right")
                        }
                    ]
                    current: Preferences.desktopsScrollEdge
                    onChosen: value => Preferences.desktopsScrollEdge = value
                }
            }
            SettingRow {
                icon: "info"
                title: qsTr("Show the name when the desktop changes")

                Toggle {
                    checked: Preferences.desktopsSign
                    label: qsTr("Show the name when the desktop changes")
                    onToggled: value => Preferences.desktopsSign = value
                }
            }
            SettingRow {
                icon: "pen"
                title: qsTr("Names")
                description: qsTr("One per line, the first desktop first. This is GNOME's own setting, so other programs show them too, and they stay when you turn this off.")
            }
            TextArea {
                width: parent.width
                implicitHeight: 96
                label: qsTr("Names of the desktops")
                text: page.parts.names.join("\n")
                onEditingChanged: if (!editing)
                    page.parts.setNames(text)
                Component.onDestruction: page.parts.setNames(text)
            }
        }
    }

    SectionHeader {
        text: qsTr("Corners of the screen")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            Text {
                width: parent.width
                text: qsTr("Push the pointer into a corner. Not while you drag, and not over an app in full screen.")
                color: Tokens.muted
                wrapMode: Text.Wrap
                font.pointSize: Tokens.textBody
            }
            Repeater {
                model: page.places

                Item {
                    id: corner

                    required property var modelData

                    width: parent?.width ?? 0
                    height: 30

                    Text {
                        height: 30
                        verticalAlignment: Text.AlignVCenter
                        text: corner.modelData.name
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                    }
                    PickList {
                        id: choice

                        anchors.right: parent.right
                        title: corner.modelData.name
                        options: page.actionsFor(corner.modelData.id)
                        current: page.corners[corner.modelData.id] ?? (corner.modelData.id === "top-left" ? "gnome" : "nothing")
                        onChosen: value => page.choose(corner.modelData.id, value)
                    }
                }
            }
        }
    }
}
