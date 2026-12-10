// SPDX-License-Identifier: GPL-3.0-or-later
// Frame presets and the current frame style (CAP-013 to CAP-016), shared by the image editor and
// the screenshot overlay. The choices themselves live in Preferences (studio* keys).
pragma Singleton

import QtQuick
import Daylayer

QtObject {
    // Gradient presets: [first, second] colours, drawn top left to bottom right.
    readonly property var gradients: [["#A1C4FD", "#C2E9FB"], ["#FBC2EB", "#A6C1EE"], ["#FDCBF1", "#E6DEE9"], ["#84FAB0", "#8FD3F4"], ["#F6D365", "#FDA085"], ["#FF9A9E", "#FECFEF"], ["#667EEA", "#764BA2"], ["#43E97B", "#38F9D7"], ["#FA709A", "#FEE140"], ["#30CFD0", "#330867"], ["#232526", "#414345"], ["#0F2027", "#2C5364"]]
    readonly property var solids: ["#FFFFFF", "#E9EDF5", "#F5EFE6", "#FFE8E8", "#E7F6EC", "#E6F0FF", "#F1E8FF", "#1F2329", "#0B0D10"]
    readonly property var ratios: [
        {
            value: "auto",
            label: qsTr("Auto")
        },
        {
            value: "1:1",
            label: qsTr("Square 1:1")
        },
        {
            value: "4:5",
            label: qsTr("Portrait 4:5")
        },
        {
            value: "4:3",
            label: qsTr("Classic 4:3")
        },
        {
            value: "16:9",
            label: qsTr("Wide 16:9")
        },
        {
            value: "9:16",
            label: qsTr("Story 9:16")
        }
    ]
    // The frame style for composeFrame() in app/studio.cpp, from the preferences.
    readonly property var style: ({
            background: Preferences.studioBackground,
            colors: Preferences.studioBackground === "gradient" ? FrameStyle.gradients[Math.min(Preferences.studioGradient, FrameStyle.gradients.length - 1)] : [Preferences.studioColor, Preferences.studioColor],
            angle: 45,
            image: Preferences.studioImage,
            padding: Preferences.studioPadding,
            radius: Preferences.studioRadius,
            shadow: Preferences.studioShadow,
            ratio: Preferences.studioRatio === "auto" ? [0, 0] : Preferences.studioRatio.split(":").map(Number)
        })
}
