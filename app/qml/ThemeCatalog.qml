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
        },
        {
            name: "Meadow",
            dark: false,
            colors: {
                canvas: "#EEF4EB",
                side: "#F7FAF5",
                surface: "#FCFDFC",
                elevated: "#EBF3E8",
                selected: "#DBE8D4",
                fill: "#DEE8D9",
                chip: "#FCFDFC",
                text: "#1B2914",
                muted: "#546949",
                border: "#D3DFCE",
                error: "#B32419",
                accent: "#247B32",
                accentFill: "#268235",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Rosewater",
            dark: false,
            colors: {
                canvas: "#F7E9EC",
                side: "#FBF4F6",
                surface: "#FEFBFC",
                elevated: "#F5E5E9",
                selected: "#EDCFD6",
                fill: "#EBD5DB",
                chip: "#FEFBFC",
                text: "#291419",
                muted: "#724F58",
                border: "#E3C9D0",
                error: "#B32419",
                accent: "#A82454",
                accentFill: "#B12559",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Lavender field",
            dark: false,
            colors: {
                canvas: "#EEE9F7",
                side: "#F6F4FB",
                surface: "#FCFBFE",
                elevated: "#EBE5F5",
                selected: "#DACFED",
                fill: "#DDD5EB",
                chip: "#FCFBFE",
                text: "#1C1429",
                muted: "#5C4F72",
                border: "#D3C9E3",
                error: "#B32419",
                accent: "#572E9E",
                accentFill: "#5B30A6",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Mint tea",
            dark: false,
            colors: {
                canvas: "#EAF5F1",
                side: "#F5FAF8",
                surface: "#FBFEFD",
                elevated: "#E7F3EF",
                selected: "#D2E9E2",
                fill: "#D8E9E3",
                chip: "#FBFEFD",
                text: "#142922",
                muted: "#49695F",
                border: "#CCE0DA",
                error: "#B32419",
                accent: "#0D7769",
                accentFill: "#0E8171",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Lemon peel",
            dark: false,
            colors: {
                canvas: "#F9F6E7",
                side: "#FCFBF3",
                surface: "#FEFEFB",
                elevated: "#F8F5E2",
                selected: "#F2ECCA",
                fill: "#EFEBD2",
                chip: "#FEFEFB",
                text: "#292614",
                muted: "#6C684B",
                border: "#E7E3C5",
                error: "#B32419",
                accent: "#9B5E08",
                accentFill: "#A56409",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Cloud",
            dark: false,
            colors: {
                canvas: "#EDEFF2",
                side: "#F6F7F9",
                surface: "#FCFCFD",
                elevated: "#EAEDF0",
                selected: "#D8DDE4",
                fill: "#DCE0E5",
                chip: "#FCFCFD",
                text: "#141D29",
                muted: "#4F5E72",
                border: "#D1D5DB",
                error: "#B32419",
                accent: "#2450A8",
                accentFill: "#2554B1",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Plum",
            dark: true,
            colors: {
                canvas: "#140B14",
                side: "#1D111D",
                surface: "#211221",
                elevated: "#301D30",
                selected: "#422942",
                fill: "#3C253C",
                chip: "#654865",
                text: "#F9F1F9",
                muted: "#C2A3C2",
                border: "#4C334C",
                error: "#FF837A",
                accent: "#F288DD",
                accentFill: "#B8289B",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Graphite",
            dark: true,
            colors: {
                canvas: "#0E0F10",
                side: "#161618",
                surface: "#18191B",
                elevated: "#242628",
                selected: "#333538",
                fill: "#2E3033",
                chip: "#54565A",
                text: "#F1F3F9",
                muted: "#A3ADC2",
                border: "#3D3F42",
                error: "#FF837A",
                accent: "#95C3E4",
                accentFill: "#3A79A6",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Northern lights",
            dark: true,
            colors: {
                canvas: "#091115",
                side: "#0E1A20",
                surface: "#0F1D24",
                surfaceEnd: "#261B37",
                elevated: "#182B34",
                selected: "#233C48",
                fill: "#203641",
                chip: "#425E6C",
                text: "#F1F6F9",
                muted: "#A3B8C2",
                border: "#2E4652",
                error: "#FF837A",
                accent: "#92E8C8",
                accentFill: "#288060",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Cocoa",
            dark: true,
            colors: {
                canvas: "#140F0B",
                side: "#1E1610",
                surface: "#211812",
                elevated: "#31251C",
                selected: "#433328",
                fill: "#3D2E24",
                chip: "#665447",
                text: "#F9F4F1",
                muted: "#C2B0A3",
                border: "#4D3E32",
                error: "#FF837A",
                accent: "#F5CC84",
                accentFill: "#96691D",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Violet hour",
            dark: true,
            colors: {
                canvas: "#0D0A15",
                side: "#130F1F",
                surface: "#151122",
                elevated: "#201A32",
                selected: "#2E2645",
                fill: "#29223F",
                chip: "#4E4469",
                text: "#F3F1F9",
                muted: "#ABA3C2",
                border: "#38304F",
                error: "#FF837A",
                accent: "#937EFC",
                accentFill: "#371BC5",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Copper",
            dark: true,
            colors: {
                canvas: "#110F0E",
                side: "#191615",
                surface: "#1C1817",
                elevated: "#292523",
                selected: "#393432",
                fill: "#342F2D",
                chip: "#5B5553",
                text: "#F9F3F1",
                muted: "#C2ABA3",
                border: "#433E3C",
                error: "#FF837A",
                accent: "#F5AE84",
                accentFill: "#B45822",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Cherry night",
            dark: true,
            colors: {
                canvas: "#140B0D",
                side: "#1E1014",
                surface: "#211216",
                surfaceEnd: "#2D1D16",
                elevated: "#311C21",
                selected: "#43282F",
                fill: "#3D242A",
                chip: "#66474F",
                text: "#F9F1F3",
                muted: "#C2A3AB",
                border: "#4D3239",
                error: "#FF837A",
                accent: "#F88195",
                accentFill: "#C11F3A",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Midnight",
            dark: true,
            colors: {
                canvas: "#080D16",
                side: "#0D1321",
                surface: "#0F1625",
                elevated: "#182035",
                selected: "#25314B",
                fill: "#202A41",
                chip: "#414E6C",
                text: "#F1F3F8",
                muted: "#B4BCCF",
                border: "#2D3852",
                error: "#FF8F87",
                accent: "#7EB4FC",
                accentFill: "#1D61CD",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Deep sea",
            dark: true,
            colors: {
                canvas: "#061113",
                side: "#0B1B1E",
                surface: "#0C1F23",
                elevated: "#152E33",
                selected: "#21434A",
                fill: "#1D393F",
                chip: "#3D646B",
                text: "#F1F7F8",
                muted: "#B4CBCF",
                border: "#294A51",
                error: "#FF8F87",
                accent: "#5AE2D4",
                accentFill: "#0D736F",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Pine forest",
            dark: true,
            colors: {
                canvas: "#09110D",
                side: "#0F1A15",
                surface: "#111E18",
                elevated: "#1B2D24",
                selected: "#2A4236",
                fill: "#24382F",
                chip: "#466255",
                text: "#F1F8F5",
                muted: "#B4CFC3",
                border: "#31493E",
                error: "#FF8F87",
                accent: "#7DD4A3",
                accentFill: "#1C6E45",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Slate",
            dark: true,
            colors: {
                canvas: "#181C20",
                side: "#1F2328",
                surface: "#22262C",
                elevated: "#2D3339",
                selected: "#3E444C",
                fill: "#373D44",
                chip: "#5C636B",
                text: "#F1F5F8",
                muted: "#B4C1CF",
                border: "#464C53",
                error: "#FF8F87",
                accent: "#86C2EA",
                accentFill: "#27699B",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Indigo ink",
            dark: true,
            colors: {
                canvas: "#0D0D1B",
                side: "#131325",
                surface: "#151529",
                elevated: "#1F1F38",
                selected: "#2E2E4D",
                fill: "#282843",
                chip: "#4B4B6D",
                text: "#F1F1F8",
                muted: "#B4B4CF",
                border: "#363654",
                error: "#FF8F87",
                accent: "#9CA8FC",
                accentFill: "#464FCE",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Espresso",
            dark: true,
            colors: {
                canvas: "#16110D",
                side: "#201813",
                surface: "#241B16",
                elevated: "#322720",
                selected: "#46382F",
                fill: "#3D3129",
                chip: "#66574C",
                text: "#F8F4F1",
                muted: "#CFBFB4",
                border: "#4E4037",
                error: "#FF8F87",
                accent: "#EDBB82",
                accentFill: "#955023",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Wine cellar",
            dark: true,
            colors: {
                canvas: "#150A0E",
                side: "#1F0F15",
                surface: "#231118",
                elevated: "#321B23",
                selected: "#472934",
                fill: "#3E232D",
                chip: "#684652",
                text: "#F8F1F4",
                muted: "#CFB4BE",
                border: "#4F313C",
                error: "#FF8F87",
                accent: "#F692B4",
                accentFill: "#AE2959",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Desert night",
            dark: true,
            colors: {
                canvas: "#16130E",
                side: "#1F1B14",
                surface: "#231E17",
                elevated: "#302A21",
                selected: "#443D31",
                fill: "#3B352B",
                chip: "#645B4E",
                text: "#F8F6F1",
                muted: "#CFC4B4",
                border: "#4C4439",
                error: "#FF8F87",
                accent: "#F6C451",
                accentFill: "#8E550B",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Neon arcade",
            dark: true,
            colors: {
                canvas: "#0E0915",
                side: "#150E20",
                surface: "#171024",
                surfaceEnd: "#122630",
                elevated: "#231933",
                selected: "#342749",
                fill: "#2D223F",
                chip: "#52446A",
                text: "#F4F1F8",
                muted: "#BEB4CF",
                border: "#3B2F50",
                error: "#FF8F87",
                accent: "#FC7EE2",
                accentFill: "#B125B1",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Storm",
            dark: true,
            colors: {
                canvas: "#1E2224",
                side: "#252A2D",
                surface: "#282D30",
                elevated: "#333A3D",
                selected: "#444C4F",
                fill: "#3D4447",
                chip: "#636A6E",
                text: "#F1F6F8",
                muted: "#B4C6CF",
                border: "#4C5357",
                error: "#FF8F87",
                accent: "#F7D964",
                accentFill: "#30647E",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Aubergine",
            dark: true,
            colors: {
                canvas: "#150C17",
                side: "#1D1221",
                surface: "#211425",
                elevated: "#2E1E33",
                selected: "#422D48",
                fill: "#39283E",
                chip: "#614B68",
                text: "#F7F1F8",
                muted: "#C9B4CF",
                border: "#49354F",
                error: "#FF8F87",
                accent: "#DCA8FA",
                accentFill: "#873DB8",
                onAccent: "#FFFFFF"
            }
        },
        {
            name: "Sunset strip",
            dark: true,
            colors: {
                canvas: "#140E1B",
                side: "#1B1425",
                surface: "#1E1629",
                surfaceEnd: "#381921",
                elevated: "#2B2037",
                selected: "#3C2F4C",
                fill: "#352942",
                chip: "#5B4C6C",
                text: "#F5F1F8",
                muted: "#C1B4CF",
                border: "#443753",
                error: "#FF8F87",
                accent: "#FBA174",
                accentFill: "#B33D19",
                onAccent: "#FFFFFF"
            }
        }
    ]
    // builtIn end
    readonly property var own: read(Preferences.themes)
    readonly property var all: builtIn.concat(own)
    // What the Themes page lists: the user's own and those in use. The gallery has the rest.
    readonly property var chosenOnes: all.filter(theme => own.some(mine => mine.name === theme.name) || theme.name === (theme.dark ? Preferences.themeDark : Preferences.themeLight))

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
