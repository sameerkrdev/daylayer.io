// SPDX-License-Identifier: GPL-3.0-or-later
// The welcome tour over the settings window: a few steps about the palette, features, keys and
// privacy. It shows on the first start (Preferences.tourSeen) and again from Home. Esc or Skip
// ends it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: tour

    required property SettingsBackend backend
    property int step: 0
    readonly property string paletteKeys: backend.builtInKeys("toggle-palette") || qsTr("the palette keys")
    readonly property var steps: [
        {
            icon: "star",
            title: qsTr("Welcome to Daylayer"),
            text: qsTr("Small tools for your whole day, in one place: a command palette, screenshots, recordings, clipboard history, emoji and more. Everything runs on this computer.")
        },
        {
            icon: "search",
            title: qsTr("Press %1 anywhere").arg(paletteKeys),
            text: qsTr("The palette opens over whatever you are doing. Type an app, a file, a sum such as 12% of 80, a unit such as 10 km in miles, or a command such as dark mode, then press Enter.")
        },
        {
            icon: "keyboard",
            title: qsTr("Every row can do more"),
            text: qsTr("Ctrl+K shows everything the chosen row can do: open with, copy, pin, rename, give it its own keys. Ctrl+Space shows a preview. Esc goes back.")
        },
        {
            icon: "layers",
            title: qsTr("Turn on what you need"),
            text: qsTr("Every feature is an extension. The everyday ones are on; turn on others, such as screenshots or clipboard history, under Features in this window. Each one has its own page with its settings and how to use it.")
        },
        {
            icon: "clipboard",
            title: qsTr("Keys for the things you use most"),
            text: qsTr("Screenshots, recordings, emoji and the clipboard have their own keys, and any command in the palette can get some. Change them under Shortcuts.")
        },
        {
            icon: "check",
            title: qsTr("Private by design"),
            text: qsTr("No account, no telemetry. Nothing goes online until you choose a row that says so, such as a web search or the weather.")
        }
    ]
    readonly property bool last: step === steps.length - 1
    signal done

    function finish() {
        Preferences.tourSeen = true;
        tour.done();
    }

    color: Tokens.shadow
    focus: visible
    Keys.onEscapePressed: finish()
    Keys.onRightPressed: if (!last)
        step++
    Keys.onLeftPressed: if (step > 0)
        step--
    onVisibleChanged: if (visible) {
        step = 0;
        forceActiveFocus();
    }

    // Clicks stay on the tour.
    MouseArea {
        anchors.fill: parent
    }

    // A soft edge, then the card.
    Rectangle {
        x: card.x - 1
        y: card.y + 2
        width: card.width + 2
        height: card.height + 2
        radius: card.radius + 1
        color: Tokens.shadow
    }
    Rectangle {
        id: card

        anchors.centerIn: parent
        width: Math.min(520, parent.width - 4 * Tokens.padLarge)
        height: content.implicitHeight + 2 * Tokens.padLarge * 2
        radius: Tokens.radiusTransient
        color: Tokens.surface
        border.color: Tokens.border
        Accessible.role: Accessible.Dialog
        Accessible.name: tour.steps[tour.step].title

        Column {
            id: content

            x: Tokens.padLarge * 2
            y: Tokens.padLarge * 2
            width: parent.width - 2 * x
            spacing: Tokens.padLarge

            Rectangle {
                width: 64
                height: 64
                radius: Tokens.radiusCard
                color: Tokens.canvas
                border.color: Tokens.border

                Logo {
                    visible: tour.step === 0
                    anchors.centerIn: parent
                    width: 44
                    height: 44
                }
                Icon {
                    visible: tour.step > 0
                    anchors.centerIn: parent
                    width: 32
                    height: 32
                    name: tour.steps[tour.step].icon
                    color: Tokens.focus
                }
            }
            Text {
                width: parent.width
                text: tour.steps[tour.step].title
                color: Tokens.text
                wrapMode: Text.WordWrap
                font.pointSize: 17
                font.weight: Font.Bold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Text {
                width: parent.width
                height: Math.max(implicitHeight, 4 * fontMetrics.lineSpacing) // Steps keep one height.
                text: tour.steps[tour.step].text
                color: Tokens.text
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textBody
                lineHeight: 1.15
            }
            FontMetrics {
                id: fontMetrics

                font.pointSize: Tokens.textBody
            }
            Item {
                width: parent.width
                height: next.height

                // Where in the tour: one dot per step.
                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 6
                    Accessible.role: Accessible.StaticText
                    Accessible.name: qsTr("Step %1 of %2").arg(tour.step + 1).arg(tour.steps.length)

                    Repeater {
                        model: tour.steps.length

                        Rectangle {
                            required property int index

                            width: index === tour.step ? 18 : 6
                            height: 6
                            radius: 3
                            color: index === tour.step ? Tokens.accentFill : Tokens.fill

                            Behavior on width {
                                NumberAnimation {
                                    duration: 120
                                }
                            }
                        }
                    }
                }
                Row {
                    anchors.right: parent.right
                    spacing: Tokens.padSmall

                    TextButton {
                        visible: !tour.last
                        text: qsTr("Skip")
                        onClicked: tour.finish()
                    }
                    TextButton {
                        visible: tour.step > 0
                        text: qsTr("Back")
                        onClicked: tour.step--
                    }
                    TextButton {
                        visible: tour.last
                        text: qsTr("Done")
                        onClicked: tour.finish()
                    }
                    TextButton {
                        id: next

                        primary: true
                        text: tour.last ? qsTr("Open the palette") : qsTr("Next")
                        onClicked: {
                            if (!tour.last) {
                                tour.step++;
                                return;
                            }
                            tour.finish();
                            tour.backend.tryInPalette("");
                        }
                    }
                }
            }
        }
    }
}
