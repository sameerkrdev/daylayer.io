// SPDX-License-Identifier: GPL-3.0-or-later
// Design tokens from doc/05-design-system.md. Values are proposals there. Theme and accent
// follow the user's choice in the settings window.
pragma Singleton

import QtQuick
import Daylayer

QtObject {
    readonly property bool dark: Preferences.theme === "dark" || (Preferences.theme !== "light" && Application.styleHints.colorScheme === Qt.ColorScheme.Dark)
    // Accent choices, [light, dark]. Orange, the sunrise of the logo, is the default.
    readonly property var accents: ({
            orange: ["#B04A08", "#FFB866"],
            blue: ["#356AC3", "#8EB9FF"],
            green: ["#2F7D32", "#8FD694"],
            teal: ["#0F7B72", "#7FDCCF"],
            purple: ["#6E46B8", "#C4A7FF"],
            pink: ["#B83C7E", "#FF9FCF"]
        })

    readonly property color canvas: dark ? "#171A31" : "#FAFAFD" // Behind cards, and in text boxes.
    readonly property color side: dark ? "#1C1F38" : "#F1F1F9" // Navigation, and tracks of controls.
    readonly property color surface: dark ? "#20233D" : "#FFFFFF" // Also text on an accent.
    readonly property color elevated: dark ? "#2A2E4E" : "#F1F1F9" // Under the mouse.
    readonly property color selected: dark ? "#373C66" : "#E6E5F6"
    readonly property color text: dark ? "#F5F3FB" : "#20233D"
    readonly property color muted: dark ? "#B4B7D3" : "#5C5F7E"
    readonly property color border: dark ? "#3B4068" : "#DCDCEB"
    readonly property color error: dark ? "#FF9B91" : "#B42318"
    readonly property var accentPair: accents[Preferences.accentColor] || accents.orange
    readonly property color focus: accentPair[dark ? 1 : 0]
    readonly property color bright: accentPair[1] // The accent over a darkened screen.

    readonly property int space: 4
    readonly property int padSmall: 8
    readonly property int padMedium: 12
    readonly property int padLarge: 16
    readonly property int radiusControl: 10
    readonly property int radiusCard: 14
    readonly property int radiusTransient: 20
    readonly property int focusWidth: 2
    readonly property int toolWidth: 36 // A toolbar button.
    readonly property int toolHeight: 32
    readonly property int toolWidthSmall: 28 // One in the options column of a vertical toolbar.
    readonly property int toolColumn: 3 * toolWidthSmall + 2 * space // That column.

    // Point sizes scale with the OS text scale factor.
    readonly property real textBody: 12
    readonly property real textTitle: 20
    readonly property real textHint: 10.5

    readonly property int paletteWidth: 720
    readonly property int paletteRowHeight: 48
    readonly property int paletteVisibleRows: Preferences.paletteRows
}
