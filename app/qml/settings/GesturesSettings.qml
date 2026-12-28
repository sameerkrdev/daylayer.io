// SPDX-License-Identifier: GPL-3.0-or-later
// What three and four fingers do on the touchpad (INP-100). What is not chosen here stays GNOME's.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property DesktopBackend parts: backend.desktopParts
    readonly property var chosen: {
        try {
            return JSON.parse(Preferences.gestureActions) ?? {};
        } catch (error) {
            return {};
        }
    }
    property string fingers: "3"
    property var commands: []
    readonly property var kinds: [
        {
            id: "left",
            name: qsTr("Swipe left"),
            gnome: qsTr("The next desktop")
        },
        {
            id: "right",
            name: qsTr("Swipe right"),
            gnome: qsTr("The desktop before")
        },
        {
            id: "up",
            name: qsTr("Swipe up"),
            gnome: qsTr("The overview, then the apps")
        },
        {
            id: "down",
            name: qsTr("Swipe down"),
            gnome: qsTr("Back from the overview")
        },
        {
            id: "pinch-in",
            name: qsTr("Pinch together"),
            gnome: ""
        },
        {
            id: "pinch-out",
            name: qsTr("Spread apart"),
            gnome: ""
        },
        {
            id: "tap",
            name: qsTr("Rest shortly, then lift"),
            gnome: ""
        },
        {
            id: "hold",
            name: qsTr("Rest for half a second, then lift"),
            gnome: ""
        }
    ]
    readonly property var opposite: ({
            left: "right",
            right: "left",
            up: "down",
            down: "up",
            "pinch-in": "pinch-out",
            "pinch-out": "pinch-in"
        })
    // These go with the fingers.
    readonly property var following: [
        {
            value: "desktop",
            label: qsTr("Switch the desktop")
        },
        {
            value: "windows",
            label: qsTr("Switch the window (Alt+Tab)")
        },
        {
            value: "overview",
            label: qsTr("Overview and apps")
        },
        {
            value: "volume",
            label: qsTr("Volume")
        },
        {
            value: "brightness",
            label: qsTr("Brightness")
        }
    ]
    readonly property var once: [
        {
            value: "maximize",
            label: qsTr("Maximise or restore")
        },
        {
            value: "fullscreen",
            label: qsTr("Full screen or back")
        },
        {
            value: "minimize",
            label: qsTr("Minimise")
        },
        {
            value: "close-window",
            label: qsTr("Close the window")
        },
        {
            value: "last-window",
            label: qsTr("The window used before")
        },
        {
            value: "show-desktop",
            label: qsTr("Show the desktop")
        },
        {
            value: "overview-toggle",
            label: qsTr("Open or close the overview")
        },
        {
            value: "apps",
            label: qsTr("Open the apps")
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
        },
        {
            value: "nothing",
            label: qsTr("Nothing")
        }
    ]

    function actionsFor(kind: string): var {
        const own = [
            {
                value: "gnome",
                label: qsTr("As GNOME")
            }
        ];
        const snap = [
            {
                value: "snap",
                label: qsTr("Snap: then to a side for a half")
            }
        ];
        const moves = kind === "tap" || kind === "hold" ? [] : following;
        return own.concat(moves, kind === "up" || kind === "down" ? snap : [], once, commands);
    }
    function choose(kind: string, action: string): void {
        const next = Object.assign({}, chosen);
        if (action === "gnome")
            delete next[fingers + "-" + kind];
        else
            next[fingers + "-" + kind] = action;
        // What goes with the fingers also goes back with them, unless that way has its own.
        const back = fingers + "-" + opposite[kind];
        if (following.some(move => move.value === action) && !(back in next))
            next[back] = action;
        Preferences.gestureActions = JSON.stringify(next);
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
        model: page.parts.others.filter(other => other.gestures)

        Notice {
            id: other

            required property var modelData

            text: qsTr("%1 also changes gestures. Use one of them, or a gesture may do two things. You can turn it on again in GNOME's Extensions.").arg(other.modelData.name)

            TextButton {
                text: qsTr("Turn off %1").arg(other.modelData.name)
                onClicked: page.parts.turnOff(other.modelData.id)
            }
        }
    }

    SectionHeader {
        text: qsTr("What your fingers do")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Fingers")
                description: qsTr("What you do not change stays as GNOME has it. Two fingers always scroll. What goes with your fingers, such as switching the desktop, is also set for the way back if that is still GNOME's.")

                PickList {
                    title: qsTr("Fingers")
                    options: [
                        {
                            value: "3",
                            label: qsTr("Three")
                        },
                        {
                            value: "4",
                            label: qsTr("Four")
                        }
                    ]
                    current: page.fingers
                    onChosen: value => page.fingers = value
                }
            }
            Repeater {
                model: page.kinds

                Item {
                    id: gesture

                    required property var modelData
                    readonly property string action: page.chosen[page.fingers + "-" + modelData.id] ?? "gnome"

                    width: parent?.width ?? 0
                    height: 60

                    GesturePicture {
                        id: hand

                        fingers: Number(page.fingers)
                        kind: gesture.modelData.id
                    }
                    Column {
                        anchors.left: hand.right
                        anchors.leftMargin: Tokens.padMedium
                        anchors.right: choice.left
                        anchors.rightMargin: Tokens.padMedium
                        y: (60 - height) / 2
                        spacing: 2

                        Text {
                            width: parent.width
                            text: gesture.modelData.name
                            color: Tokens.text
                            elide: Text.ElideRight
                            font.pointSize: Tokens.textBody
                            font.weight: Font.Medium
                        }
                        Text {
                            visible: gesture.action === "gnome"
                            width: parent.width
                            text: gesture.modelData.gnome !== "" ? gesture.modelData.gnome : qsTr("Nothing in GNOME")
                            color: Tokens.muted
                            elide: Text.ElideRight
                            font.pointSize: Tokens.textHint
                        }
                    }
                    PickList {
                        id: choice

                        anchors.right: parent.right
                        y: (60 - height) / 2
                        title: gesture.modelData.name
                        options: page.actionsFor(gesture.modelData.id)
                        current: gesture.action
                        onChosen: value => page.choose(gesture.modelData.id, value)
                    }
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Speed and reset")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Speed")
                description: qsTr("How far your fingers go for the gestures you chose here. More is a shorter way.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.gestureSpeed
                    from: 30
                    to: 300
                    stepSize: 10
                    suffix: " %"
                    label: qsTr("Speed of gestures")
                    onMoved: value => Preferences.gestureSpeed = value
                }
            }
            SettingRow {
                title: qsTr("Back to GNOME's gestures")
                description: qsTr("Forgets everything chosen on this page.")

                TextButton {
                    enabled: Object.keys(page.chosen).length > 0 || Preferences.gestureSpeed !== 100
                    text: qsTr("Back to GNOME's")
                    onClicked: {
                        Preferences.gestureActions = "{}";
                        Preferences.gestureSpeed = 100;
                    }
                }
            }
            Text {
                width: parent.width
                text: qsTr("With “Tap to click” on, GNOME makes a middle click of a quick tap with three fingers; let them rest a moment longer. Going back, forward and through tabs is not offered: GNOME has no way for it without made-up key presses.")
                color: Tokens.muted
                wrapMode: Text.Wrap
                font.pointSize: Tokens.textHint
            }
        }
    }
}
