// SPDX-License-Identifier: GPL-3.0-or-later
// Design tokens from doc/05-design-system.md. Values are proposals there. Theme and accent
// follow the user's choice in the settings window.
pragma Singleton

import QtQuick
import Daylayer

QtObject {
    readonly property bool dark: Preferences.theme === "dark" || (Preferences.theme !== "light" && Application.styleHints.colorScheme === Qt.ColorScheme.Dark)
    // Accent choices, [light, dark]. Blue is the focus colour of the design doc.
    readonly property var accents: ({
            blue: ["#356AC3", "#8EB9FF"],
            green: ["#2F7D32", "#8FD694"],
            teal: ["#0F7B72", "#7FDCCF"],
            purple: ["#6E46B8", "#C4A7FF"],
            pink: ["#B83C7E", "#FF9FCF"],
            orange: ["#B5531A", "#FFB27A"]
        })

    readonly property color canvas: dark ? "#121417" : "#F6F7F8"
    readonly property color surface: dark ? "#1B1E23" : "#FFFFFF"
    readonly property color elevated: dark ? "#24282E" : "#FFFFFF"
    readonly property color text: dark ? "#F0F2F4" : "#202329"
    readonly property color muted: dark ? "#AAB3BD" : "#5C6570"
    readonly property color border: dark ? "#353A43" : "#DCE0E4"
    readonly property color accent: dark ? "#CBEA9A" : "#3B6419"
    readonly property color error: dark ? "#FF9B91" : "#B42318"
    readonly property color focus: (accents[Preferences.accent] || accents.blue)[dark ? 1 : 0]

    readonly property int space: 4
    readonly property int padSmall: 8
    readonly property int padMedium: 12
    readonly property int padLarge: 16
    readonly property int radiusControl: 8
    readonly property int radiusCard: 12
    readonly property int radiusTransient: 16
    readonly property int focusWidth: 2
    readonly property int toolWidth: 34 // A toolbar button.
    readonly property int toolWidthSmall: 28 // One in the options column of a vertical toolbar.
    readonly property int toolColumn: 3 * toolWidthSmall + 2 * space // That column.

    // Point sizes scale with the OS text scale factor.
    readonly property real textBody: 13
    readonly property real textTitle: 20
    readonly property real textHint: 11

    readonly property int paletteWidth: 720
    readonly property int paletteRowHeight: 44
    readonly property int paletteVisibleRows: Preferences.paletteRows
}
