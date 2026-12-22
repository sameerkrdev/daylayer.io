// SPDX-License-Identifier: GPL-3.0-or-later
// Colour themes: the built-in ones and the user's own (Preferences.themes). A theme is {name,
// dark, colors}; `dark` says which look it is for, and `colors` has names and values as
// Tokens.lightColors, plus accent, accentFill and onAccent. One that is missing stays Daylayer's.
// tests/unit/test_theme.cpp checks the built-in ones for names and contrast.
pragma Singleton

import QtQuick
import Daylayer

QtObject {
    id: catalog

    // builtIn begin
    readonly property var builtIn: [
        {
            name: "Paper",
            dark: false,
            colors: {
                canvas: "#F4EFE4",
                side: "#F9F5EC",
                surface: "#FFFCF5",
                elevated: "#F3ECDD",
                selected: "#E9DFC9",
                fill: "#E8DFCC",
                chip: "#FFFCF5",
                text: "#2E261B",
                muted: "#655947",
                border: "#DFD4BE",
                error: "#A32414",
                accent: "#7F4B0E",
                accentFill: "#8A5212",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Harbour",
            dark: false,
            colors: {
                canvas: "#EAF0F4",
                side: "#F3F7FA",
                surface: "#FCFEFF",
                elevated: "#EAF1F6",
                selected: "#D3E1EB",
                fill: "#D9E4EC",
                chip: "#FCFEFF",
                text: "#14242F",
                muted: "#4A5D6B",
                border: "#CDDAE3",
                error: "#A8202B",
                accent: "#0B5F7D",
                accentFill: "#0F6786",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Ink",
            dark: false,
            colors: {
                canvas: "#FFFFFF",
                side: "#FFFFFF",
                surface: "#FFFFFF",
                elevated: "#EDEDED",
                selected: "#D6D6D6",
                fill: "#DDDDDD",
                chip: "#FFFFFF",
                text: "#000000",
                muted: "#333333",
                border: "#767676",
                error: "#8F0000",
                accent: "#00318F",
                accentFill: "#00318F",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Night harbour",
            dark: true,
            colors: {
                canvas: "#0C151C",
                side: "#121D26",
                surface: "#13202A",
                elevated: "#1C2C38",
                selected: "#263A49",
                fill: "#223441",
                chip: "#3D566A",
                text: "#EDF4F8",
                muted: "#A3B6C3",
                border: "#2C4150",
                error: "#FF8A85",
                accent: "#7CCBE8",
                accentFill: "#1C6E8E",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Moss",
            dark: true,
            colors: {
                canvas: "#10150F",
                side: "#171E15",
                surface: "#192117",
                elevated: "#242E20",
                selected: "#313D2B",
                fill: "#2B3726",
                chip: "#4B5C43",
                text: "#F1F5EC",
                muted: "#AEBBA4",
                border: "#38462F",
                error: "#FF8F7F",
                accent: "#B5D77F",
                accentFill: "#4F7526",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Ember",
            dark: true,
            colors: {
                canvas: "#17100E",
                side: "#201714",
                surface: "#231916",
                elevated: "#31231E",
                selected: "#432F28",
                fill: "#3B2A24",
                chip: "#654A3F",
                text: "#FBF1EC",
                muted: "#C6B0A6",
                border: "#4A352D",
                error: "#FF9187",
                accent: "#FFB08A",
                accentFill: "#B0481C",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Blackout",
            dark: true,
            colors: {
                canvas: "#000000",
                side: "#000000",
                surface: "#000000",
                elevated: "#1C1C1C",
                selected: "#383838",
                fill: "#303030",
                chip: "#595959",
                text: "#FFFFFF",
                muted: "#D0D0D0",
                border: "#8A8A8A",
                error: "#FF9A94",
                accent: "#FFD84D",
                accentFill: "#FFD84D",
                onAccent: "#000000"
            }
        }
    ]
    // builtIn end
    readonly property var own: read(Preferences.themes)
    readonly property var all: builtIn.concat(own)

    // The user's themes. They were checked when they came in (ThemeFiles); this keeps a settings
    // file changed by hand from breaking the colours.
    function read(json: string): var {
        try {
            const list = JSON.parse(json);
            const good = theme => typeof theme?.name === "string" && Object.values(theme.colors ?? {}).every(c => /^#[0-9a-f]{6}$/i.test(c));
            return Array.isArray(list) ? list.filter(good) : [];
        } catch (error) {
            return [];
        }
    }
    function find(name: string): var {
        return all.find(theme => theme.name === name) ?? null;
    }
    // The colours of the theme in use for the light or dark look; none for Daylayer's own.
    function chosen(dark: bool): var {
        const theme = find(dark ? Preferences.themeDark : Preferences.themeLight);
        return theme && theme.dark === dark ? theme.colors : {};
    }
    // Uses a theme for its look; without one, Daylayer's own for the `dark` or light look.
    function use(name: string, dark: bool): void {
        if (dark)
            Preferences.themeDark = name;
        else
            Preferences.themeLight = name;
    }
    // Adds a theme, or puts it in the place of the user's theme `old`. The name it got: a number
    // is added when another theme has it.
    function save(theme: var, old: string): string {
        const others = own.filter(t => t.name !== old);
        const taken = builtIn.concat(others).map(t => t.name);
        let name = theme.name;
        for (let i = 2; taken.includes(name); i++)
            name = theme.name + " " + i;
        const saved = {
            name,
            dark: theme.dark,
            colors: theme.colors
        };
        const at = own.findIndex(t => t.name === old);
        const list = own.slice();
        if (at >= 0)
            list[at] = saved;
        else
            list.push(saved);
        for (const dark of [false, true]) {
            const key = dark ? "themeDark" : "themeLight";
            if (at >= 0 && Preferences[key] === old)
                Preferences[key] = theme.dark === dark ? name : "";
        }
        Preferences.themes = JSON.stringify(list);
        return name;
    }
    function remove(name: string): void {
        if (Preferences.themeLight === name)
            Preferences.themeLight = "";
        if (Preferences.themeDark === name)
            Preferences.themeDark = "";
        Preferences.themes = JSON.stringify(own.filter(t => t.name !== name));
    }
}
