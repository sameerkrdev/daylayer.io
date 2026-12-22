// SPDX-License-Identifier: GPL-3.0-or-later
// Design tokens from doc/05-design-system.md. Values are proposals there. Theme and accent
// follow the user's choice in the settings window.
pragma Singleton

import QtQuick
import Daylayer

QtObject {
    readonly property bool dark: Preferences.theme === "dark" || (Preferences.theme !== "light" && Application.styleHints.colorScheme === Qt.ColorScheme.Dark)
    // Accent choices, [light, dark, fill]. Light and dark are for text and icons on each theme's
    // surfaces; fill is under white text (switches, main buttons) in both, at 4.5:1 or more.
    // Orange, the sunrise of the logo, is the default.
    readonly property var accents: ({
            orange: ["#B04A08", "#FFB866", "#C2510A"],
            blue: ["#0A5BC4", "#7DB4FF", "#0064D2"],
            green: ["#2F7D32", "#8FD694", "#2E7D32"],
            teal: ["#0F7B72", "#7FDCCF", "#00796B"],
            purple: ["#6E46B8", "#C4A7FF", "#6E46B8"],
            pink: ["#B83C7E", "#FF9FCF", "#B83C7E"]
        })

    // macOS-like neutral greys (doc/05-design-system.md).
    readonly property color canvas: dark ? "#121212" : "#F3F3F4" // The window, behind cards; text boxes.
    readonly property color side: dark ? "#1B1B1B" : "#FAFAFA" // Navigation.
    readonly property color surface: dark ? "#1A1A1A" : "#FFFFFF" // Cards, toolbars, palette.
    readonly property color elevated: dark ? "#252525" : "#F4F4F4" // Under the mouse.
    readonly property color selected: dark ? "#303030" : "#E3E3E5" // The chosen row or tool.
    readonly property color fill: dark ? "#2E2E2E" : "#E5E5E5" // Tracks of switches and tabs.
    readonly property color chip: dark ? "#5A5A5A" : "#FFFFFF" // The chosen tab on its track.
    readonly property color text: dark ? "#FFFFFF" : "#1D1D1F"
    readonly property color muted: dark ? "#A5A5A5" : "#606060"
    readonly property color border: dark ? "#383838" : "#E0E0E0" // Hairlines around cards and boxes.
    readonly property color shadow: dark ? "#66000000" : "#1F000000"
    readonly property color error: dark ? "#FF7A75" : "#B42318"
    readonly property var accentPair: accents[Preferences.accentColor] || accents.orange
    readonly property color focus: accentPair[dark ? 1 : 0]
    readonly property color accentFill: accentPair[2]
    readonly property color onAccent: "#FFFFFF" // Text and knobs on accentFill.
    readonly property color bright: accentPair[1] // The accent over a darkened screen.

    readonly property int space: 4
    readonly property int padSmall: 8
    readonly property int padMedium: 12
    readonly property int padLarge: 16
    readonly property int radiusControl: 10
    readonly property int radiusCard: 12
    readonly property int radiusTransient: 18
    readonly property int focusWidth: 2
    readonly property int toolWidth: 36 // A toolbar button.
    readonly property int toolHeight: 32
    readonly property int toolWidthSmall: 28 // One in the options column of a vertical toolbar.
    readonly property int toolColumn: 3 * toolWidthSmall + 2 * space // That column.

    // Point sizes scale with the OS text scale factor.
    readonly property real textBody: 10.5
    readonly property real textTitle: 18
    readonly property real textHint: 9

    readonly property int paletteWidth: 750
    readonly property int paletteRowHeight: 38
    readonly property int paletteRadius: 26 // Pills and panels sit 8 inside it with 18, the chosen row with 10.
    readonly property int paletteVisibleRows: Preferences.paletteRows
}
