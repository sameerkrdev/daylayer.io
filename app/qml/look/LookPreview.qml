// SPDX-License-Identifier: GPL-3.0-or-later
// A small picture of the desktop as `values` (ids as in core/look/look_settings.h) would make it:
// wallpaper, top bar, dock and a window. It is a drawing, not a copy of the screen.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: preview

    required property var values
    property string accent: "#3584E4"
    property bool hasBar: true
    readonly property real unit: height / 100
    readonly property bool dark: at("org.gnome.desktop.interface/color-scheme", "default") === "prefer-dark"
    readonly property string picture: at("org.gnome.desktop.background/picture-options", "zoom") === "none" ? "" : at("org.gnome.desktop.background/picture-uri" + (dark ? "-dark" : ""), "")
    readonly property string side: at("org.gnome.shell.extensions.dash-to-dock/dock-position", "BOTTOM")
    readonly property bool upright: side === "LEFT" || side === "RIGHT"
    readonly property bool fullDock: at("org.gnome.shell.extensions.dash-to-dock/extend-height", false)
    readonly property bool floating: at("daylayer.bar/floating", false)

    function at(id: string, otherwise: var): var {
        return values[id] ?? otherwise;
    }
    // GNOME writes colours with 12 digits as well.
    function colorOf(id: string, otherwise: string): string {
        const text = at(id, otherwise);
        return text.length === 13 ? "#" + text.slice(1, 3) + text.slice(5, 7) + text.slice(9, 11) : text;
    }

    implicitWidth: 320
    implicitHeight: 180
    radius: Tokens.radiusControl
    clip: true
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("A drawing of the desktop in this look")

    Rectangle {
        anchors.fill: parent
        radius: preview.radius
        gradient: Gradient {
            orientation: preview.at("org.gnome.desktop.background/color-shading-type", "vertical") === "horizontal" ? Gradient.Horizontal : Gradient.Vertical

            GradientStop {
                position: 0
                color: preview.picture === "" ? preview.colorOf("org.gnome.desktop.background/primary-color", preview.dark ? "#1B2140" : "#BFD7F2") : (preview.dark ? "#1B2140" : "#BFD7F2")
            }
            GradientStop {
                position: 1
                color: {
                    if (preview.picture !== "")
                        return preview.dark ? "#3B2A4F" : "#F1DDD3";
                    const second = preview.at("org.gnome.desktop.background/color-shading-type", "vertical") === "solid" ? "primary" : "secondary";
                    return preview.colorOf(`org.gnome.desktop.background/${second}-color`, preview.dark ? "#3B2A4F" : "#F1DDD3");
                }
            }
        }
    }
    Image {
        anchors.fill: parent
        visible: status === Image.Ready
        source: preview.picture.endsWith(".xml") ? "" : preview.picture
        sourceSize.width: 640
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
    }

    // A window.
    Rectangle {
        id: sample

        anchors.centerIn: parent
        width: parent.width * 0.44
        height: 46 * preview.unit
        radius: 4 * preview.unit
        color: preview.dark ? "#2E2E32" : "#FAFAFB"
        border.color: preview.dark ? "#4A4A4E" : "#D6D6DA"

        Row {
            readonly property string layout: preview.at("org.gnome.desktop.wm.preferences/button-layout", ":close")

            x: layout.split(":")[0].includes("close") ? 4 * preview.unit : parent.width - width - 4 * preview.unit
            y: 4 * preview.unit
            spacing: 2 * preview.unit

            Repeater {
                model: ["close", "minimize", "maximize"].filter(name => preview.at("org.gnome.desktop.wm.preferences/button-layout", ":close").includes(name)).length

                Rectangle {
                    width: 4 * preview.unit
                    height: width
                    radius: width / 2
                    color: preview.dark ? "#6C6C72" : "#B9B9C0"
                }
            }
        }
        Column {
            x: 6 * preview.unit
            y: 14 * preview.unit
            spacing: 4 * preview.unit

            Repeater {
                model: [0.7, 0.8, 0.5]

                Rectangle {
                    required property real modelData

                    width: (sample.width - 12 * preview.unit) * modelData
                    height: 3 * preview.unit
                    radius: height / 2
                    color: preview.dark ? "#57575D" : "#DCDCE0"
                }
            }
            Rectangle {
                width: 20 * preview.unit
                height: 7 * preview.unit
                radius: height / 3
                color: preview.accent
            }
        }
    }

    // The top bar.
    Rectangle {
        id: bar

        readonly property real gap: preview.floating ? 2 * preview.unit : 0
        readonly property string clock: preview.at("daylayer.bar/clock", "center")

        visible: preview.hasBar
        x: gap
        y: gap
        width: parent.width - 2 * gap
        height: (preview.at("daylayer.bar/height", 0) || 32) / 4.6 * preview.unit
        radius: preview.floating ? height / 2 : 0
        color: {
            const blurred = preview.at("daylayer.bar/blur", false);
            const share = blurred ? preview.at("daylayer.blur/tint", 30) : preview.at("daylayer.bar/opacity", 100);
            return Qt.rgba(0, 0, 0, Math.max(0.12, share / 100));
        }

        Rectangle {
            visible: !preview.at("daylayer.bar/hideActivities", false)
            x: 4 * preview.unit
            anchors.verticalCenter: parent.verticalCenter
            width: 8 * preview.unit
            height: 2 * preview.unit
            radius: height / 2
            color: "#FFFFFF"
        }
        Text {
            x: bar.clock === "left" ? 16 * preview.unit : bar.clock === "right" ? parent.width - width - 4 * preview.unit : (parent.width - width) / 2
            anchors.verticalCenter: parent.verticalCenter
            text: preview.at("org.gnome.desktop.interface/clock-format", "24h") === "12h" ? "10:09 AM" : "10:09"
            color: "#FFFFFF"
            font.pixelSize: Math.max(5, 4 * preview.unit)
            font.weight: Font.DemiBold
        }
        Row {
            x: parent.width - width - (bar.clock === "right" ? 28 : 4) * preview.unit
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2 * preview.unit

            Repeater {
                model: 3

                Rectangle {
                    width: 2.6 * preview.unit
                    height: width
                    radius: width / 2
                    color: "#FFFFFF"
                }
            }
        }
    }

    // The dock.
    Rectangle {
        id: dock

        readonly property real icon: Math.max(5, Math.min(16, preview.at("org.gnome.shell.extensions.dash-to-dock/dash-max-icon-size", 48) / 5)) * preview.unit
        readonly property real gap: preview.fullDock ? 0 : (2 + preview.at("daylayer.dock/margin", 0) / 5) * preview.unit
        readonly property real thick: icon + 4 * preview.unit
        readonly property real along: 5 * (icon + 2 * preview.unit) + 3 * preview.unit
        readonly property real room: preview.hasBar ? bar.y + bar.height : 0
        readonly property real corner: preview.at("daylayer.dock/radius", -1)

        width: preview.upright ? thick : (preview.fullDock ? parent.width : along)
        height: preview.upright ? (preview.fullDock ? parent.height - room : along) : thick
        x: {
            if (preview.side === "LEFT")
                return gap;
            return preview.side === "RIGHT" ? parent.width - width - gap : (parent.width - width) / 2;
        }
        y: {
            if (preview.upright)
                return room + (parent.height - room - height) / 2;
            return preview.side === "TOP" ? room + gap : parent.height - height - gap;
        }
        radius: corner >= 0 ? Math.min(thick / 2, corner / 4 * preview.unit) : (preview.fullDock ? 0 : thick / 3)
        color: preview.dark ? "#B0202024" : "#B0F4F4F6"

        Grid {
            anchors.centerIn: parent
            columns: preview.upright ? 1 : 5
            spacing: 2 * preview.unit

            Repeater {
                model: ["#E95678", "#F5A623", "#3FB27F", "#4A90E2", "#9B6BD6"]

                Rectangle {
                    required property string modelData
                    required property int index

                    width: dock.icon
                    height: width
                    radius: width * 0.26
                    color: modelData
                    // The one under the pointer, with icons that grow.
                    scale: index === 2 ? 1 + preview.at("daylayer.dock/magnify", 0) / 200 : 1
                    transformOrigin: ({
                            LEFT: Item.Left,
                            RIGHT: Item.Right,
                            TOP: Item.Top
                        })[preview.side] ?? Item.Bottom
                }
            }
        }
    }
    Rectangle {
        anchors.fill: parent
        radius: preview.radius
        color: "transparent"
        border.color: Tokens.border
    }
}
