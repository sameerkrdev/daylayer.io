// SPDX-License-Identifier: GPL-3.0-or-later
// A colour as a small square that opens a picker: a field for how strong and bright it is, a bar
// for its hue, and the colour as #RRGGBB. The owner keeps the colour: chosen() reports a new one
// with every movement, and finished() that the picker closed.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: swatch

    property color value
    property string label // Accessible name.
    property bool open: false
    // As picked; the colour alone forgets the hue of a grey.
    property real hue: 0
    property real strength: 0
    property real light: 0
    signal chosen(string color)
    signal finished

    function text(color: color): string {
        return color.toString().toUpperCase();
    }
    function read(color: color): void {
        if (color.hsvHue >= 0)
            hue = color.hsvHue;
        strength = color.hsvSaturation;
        light = color.hsvValue;
    }
    function pick(newHue: real, newStrength: real, newLight: real): void {
        const within = part => Math.max(0, Math.min(1, part));
        hue = within(newHue);
        strength = within(newStrength);
        light = within(newLight);
        chosen(text(Qt.hsva(hue, strength, light, 1)));
    }
    function toggle(): void {
        open = !open;
    }

    implicitWidth: 28
    implicitHeight: 28
    radius: Tokens.radiusControl
    color: value
    border.color: activeFocus || open ? Tokens.focus : Tokens.muted
    border.width: activeFocus || open ? Tokens.focusWidth : 1
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: label + ": " + text(value)
    Accessible.onPressAction: toggle()
    Keys.onSpacePressed: toggle()
    Keys.onReturnPressed: toggle()
    onOpenChanged: {
        if (open) {
            read(value);
            panel.place();
            hex.text = text(value);
            square.forceActiveFocus();
        } else {
            forceActiveFocus();
            finished();
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: swatch.toggle()
    }

    component Knob: Rectangle {
        width: 16
        height: 16
        radius: 8
        color: "transparent"
        border.width: 3
        border.color: "#FFFFFF"

        Rectangle {
            anchors.fill: parent
            anchors.margins: 3
            radius: width / 2
            color: "transparent"
            border.color: "#000000"
        }
    }

    MouseArea {
        id: veil

        parent: swatch.Window.contentItem ?? swatch
        anchors.fill: parent
        visible: swatch.open
        z: 1000
        onPressed: swatch.open = false
        onWheel: wheel => wheel.accepted = true

        Rectangle {
            id: panel

            function place(): void {
                const at = swatch.mapToItem(veil.parent, 0, 0);
                x = Math.max(Tokens.space, Math.min(at.x + swatch.width - width, veil.parent.width - width - Tokens.space));
                const below = at.y + swatch.height + Tokens.space;
                y = Math.max(Tokens.space, below + height > veil.parent.height ? at.y - height - Tokens.space : below);
            }

            width: 236
            height: inside.implicitHeight + 2 * Tokens.padMedium
            radius: Tokens.radiusCard
            color: Tokens.surface
            border.color: Tokens.border
            Accessible.role: Accessible.Dialog
            Accessible.name: swatch.label
            Keys.onShortcutOverride: event => event.accepted = event.key === Qt.Key_Escape
            Keys.onEscapePressed: swatch.open = false
            Keys.onReturnPressed: swatch.open = false

            MouseArea {
                anchors.fill: parent // Clicks here do not close it.
            }
            Column {
                id: inside

                x: Tokens.padMedium
                y: Tokens.padMedium
                width: parent.width - 2 * x
                spacing: Tokens.padSmall

                Rectangle {
                    id: square

                    width: parent.width
                    height: 140
                    color: Qt.hsva(swatch.hue, 1, 1, 1)
                    border.width: activeFocus ? Tokens.focusWidth : 0
                    border.color: Tokens.focus
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Slider
                    Accessible.name: qsTr("Left and right for how strong the colour is, up and down for how bright")
                    Keys.onLeftPressed: swatch.pick(swatch.hue, swatch.strength - 0.02, swatch.light)
                    Keys.onRightPressed: swatch.pick(swatch.hue, swatch.strength + 0.02, swatch.light)
                    Keys.onUpPressed: swatch.pick(swatch.hue, swatch.strength, swatch.light + 0.02)
                    Keys.onDownPressed: swatch.pick(swatch.hue, swatch.strength, swatch.light - 0.02)

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: square.border.width
                        gradient: Gradient {
                            orientation: Gradient.Horizontal

                            GradientStop {
                                position: 0
                                color: "#FFFFFFFF"
                            }
                            GradientStop {
                                position: 1
                                color: "#00FFFFFF"
                            }
                        }
                    }
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: square.border.width
                        gradient: Gradient {
                            GradientStop {
                                position: 0
                                color: "#00000000"
                            }
                            GradientStop {
                                position: 1
                                color: "#FF000000"
                            }
                        }
                    }
                    Knob {
                        x: swatch.strength * square.width - width / 2
                        y: (1 - swatch.light) * square.height - height / 2
                    }
                    MouseArea {
                        function take(mouse: MouseEvent): void {
                            swatch.pick(swatch.hue, mouse.x / width, 1 - mouse.y / height);
                        }

                        anchors.fill: parent
                        onPressed: mouse => {
                            square.forceActiveFocus();
                            take(mouse);
                        }
                        onPositionChanged: mouse => take(mouse)
                    }
                }
                Rectangle {
                    id: bar

                    width: parent.width
                    height: 16
                    radius: 8
                    border.width: activeFocus ? Tokens.focusWidth : 0
                    border.color: Tokens.focus
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Slider
                    Accessible.name: qsTr("Hue")
                    Accessible.description: Math.round(swatch.hue * 360) + "°"
                    Keys.onLeftPressed: swatch.pick(swatch.hue - 0.01, swatch.strength, swatch.light)
                    Keys.onRightPressed: swatch.pick(swatch.hue + 0.01, swatch.strength, swatch.light)
                    gradient: Gradient {
                        orientation: Gradient.Horizontal

                        GradientStop {
                            position: 0
                            color: "#FF0000"
                        }
                        GradientStop {
                            position: 1 / 6
                            color: "#FFFF00"
                        }
                        GradientStop {
                            position: 2 / 6
                            color: "#00FF00"
                        }
                        GradientStop {
                            position: 3 / 6
                            color: "#00FFFF"
                        }
                        GradientStop {
                            position: 4 / 6
                            color: "#0000FF"
                        }
                        GradientStop {
                            position: 5 / 6
                            color: "#FF00FF"
                        }
                        GradientStop {
                            position: 1
                            color: "#FF0000"
                        }
                    }

                    Knob {
                        x: swatch.hue * (bar.width - width)
                    }
                    MouseArea {
                        function take(mouse: MouseEvent): void {
                            swatch.pick((mouse.x - 8) / (width - 16), swatch.strength, swatch.light);
                        }

                        anchors.fill: parent
                        onPressed: mouse => {
                            bar.forceActiveFocus();
                            take(mouse);
                        }
                        onPositionChanged: mouse => take(mouse)
                    }
                }
                TextArea {
                    id: hex

                    readonly property bool good: /^#[0-9a-f]{6}$/i.test(text.trim())

                    width: parent.width
                    singleLine: true
                    monospace: true
                    label: qsTr("%1, as #RRGGBB").arg(swatch.label)
                    border.color: good ? (activeFocus ? Tokens.focus : Tokens.border) : Tokens.error
                    onAccepted: swatch.open = false
                    onEdited: text => {
                        if (!good)
                            return;
                        swatch.read(text.trim());
                        swatch.chosen(text.trim().toUpperCase());
                    }

                    // What is picked shows here, but typing is not disturbed.
                    Connections {
                        target: swatch
                        function onChosen(color: string): void {
                            if (!hex.editing)
                                hex.text = color;
                        }
                    }
                }
            }
        }
    }
}
