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

    // Daylayer's own colours, macOS-like neutral greys (doc/05-design-system.md). A theme the user
    // chose (ThemeCatalog) replaces some or all of them.
    readonly property var lightColors: ({
            canvas: "#F3F3F4",
            side: "#FAFAFA",
            surface: "#FFFFFF",
            elevated: "#F4F4F4",
            selected: "#E3E3E5",
            fill: "#E5E5E5",
            chip: "#FFFFFF",
            text: "#1D1D1F",
            muted: "#606060",
            border: "#E0E0E0",
            error: "#B42318"
        })
    readonly property var darkColors: ({
            canvas: "#121212",
            side: "#1B1B1B",
            surface: "#1A1A1A",
            elevated: "#252525",
            selected: "#303030",
            fill: "#2E2E2E",
            chip: "#5A5A5A",
            text: "#FFFFFF",
            muted: "#A5A5A5",
            border: "#383838",
            error: "#FF7A75"
        })
    readonly property var colors: withDefaults(ThemeCatalog.chosen(dark), dark)

    // Every colour of a theme for the light or dark look: its own, else Daylayer's.
    function withDefaults(theme: var, dark: bool): var {
        const pair = accents[Preferences.accentColor] || accents.orange;
        const all = Object.assign({
            accent: pair[dark ? 1 : 0],
            accentFill: pair[2],
            onAccent: "#FFFFFF"
        }, dark ? darkColors : lightColors, theme);
        all.surfaceEnd = all.surfaceEnd ?? all.surface;
        return all;
    }

    readonly property color canvas: colors.canvas // The window, behind cards; text boxes.
    readonly property color side: colors.side // Navigation.
    readonly property color surface: colors.surface // Cards, toolbars, palette.
    readonly property color surfaceEnd: colors.surfaceEnd // The palette's lower end; a gradient.
    readonly property color elevated: colors.elevated // Under the mouse.
    readonly property color selected: colors.selected // The chosen row or tool.
    readonly property color clear: Qt.alpha(elevated, 0) // Nothing; "transparent" fades through black.
    readonly property color fill: colors.fill // Tracks of switches and tabs.
    readonly property color chip: colors.chip // The chosen tab on its track.
    readonly property color text: colors.text
    readonly property color muted: colors.muted
    readonly property color border: colors.border // Hairlines around cards and boxes.
    readonly property color shadow: dark ? "#66000000" : "#1F000000"
    readonly property color error: colors.error
    readonly property var accentPair: accents[Preferences.accentColor] || accents.orange
    readonly property color focus: colors.accent
    readonly property color accentFill: colors.accentFill
    readonly property color onAccent: colors.onAccent // Text and knobs on accentFill.
    readonly property color bright: accentPair[1] // The accent over a darkened screen.

    // Motion, in ms: colours and what comes, and what moves. 0 while the desktop's animations are
    // off.
    readonly property int quick: DesktopExtras.animations ? 130 : 0
    readonly property int smooth: DesktopExtras.animations ? 260 : 0

    // The interface size the user chose, 1 to 1.3: text, the room around it and the palette.
    readonly property real scale: Math.max(1, Math.min(1.3, Preferences.interfaceSize))
    readonly property int space: Math.round(4 * scale)
    readonly property int padSmall: Math.round(8 * scale)
    readonly property int padMedium: Math.round(12 * scale)
    readonly property int padLarge: Math.round(16 * scale)
    readonly property int radiusControl: 10
    readonly property int radiusCard: 12
    readonly property int radiusTransient: 18
    readonly property int focusWidth: 2
    readonly property int toolWidth: 36 // A toolbar button.
    readonly property int toolHeight: 32
    readonly property int toolWidthSmall: 28 // One in the options column of a vertical toolbar.
    readonly property int toolColumn: 3 * toolWidthSmall + 2 * space // That column.

    // Point sizes scale with the OS text scale factor.
    readonly property real textBody: 10.5 * scale
    readonly property real textTitle: 18 * scale
    readonly property real textHint: 9 * scale

    readonly property int paletteWidth: Math.round(750 * scale)
    readonly property int paletteRowHeight: Math.round(38 * scale)
    readonly property int paletteRadius: 26 // Pills and panels sit 8 inside it with 18, the chosen row with 10.
    readonly property int paletteVisibleRows: Preferences.paletteRows
}
