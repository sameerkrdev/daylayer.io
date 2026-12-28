// SPDX-License-Identifier: GPL-3.0-or-later
// The studio's right pane: the name, look and colours of `theme`, {name, dark, colors}, and a
// warning for text that is hard to read. It changes nothing itself: changed() reports the new
// theme, with what changed, so that a colour that is still being picked is one step to undo.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: editor

    required property var theme
    readonly property var colors: Tokens.withDefaults(theme.colors, theme.dark)
    readonly property bool gradient: theme.colors.surfaceEnd !== undefined && theme.colors.surfaceEnd !== colors.surface
    readonly property var problems: ThemeFiles.problems(colors)
    readonly property var names: ({
            canvas: qsTr("Window"),
            side: qsTr("Sidebar"),
            surface: gradient ? qsTr("Start colour") : qsTr("Colour"),
            surfaceEnd: qsTr("End colour"),
            elevated: qsTr("Under the mouse"),
            selected: qsTr("Chosen row"),
            fill: qsTr("Tracks of switches"),
            chip: qsTr("Chosen tab"),
            text: qsTr("Text"),
            muted: qsTr("Quieter text"),
            border: qsTr("Borders"),
            error: qsTr("Errors"),
            accent: qsTr("Accent text"),
            accentFill: qsTr("Accent buttons"),
            onAccent: qsTr("Text on the accent")
        })
    signal changed(var theme, string what)
    signal settled // The next change of the same thing is another step.

    function change(values: var, what: string): void {
        changed(Object.assign({}, theme, values), what);
    }
    function setColor(name: string, value: string): void {
        const next = Object.assign({}, theme.colors);
        if (value === "")
            delete next[name];
        else
            next[name] = value;
        change({
            colors: next
        }, name);
    }

    spacing: Tokens.padSmall

    component Heading: Text {
        topPadding: Tokens.padSmall
        color: Tokens.muted
        font.pointSize: Tokens.textHint
        font.weight: Font.DemiBold
    }
    component Colour: Item {
        id: colour

        required property string modelData

        width: parent?.width ?? 0
        height: 32

        Text {
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - own.width - swatch.width - Tokens.padSmall
            text: editor.names[colour.modelData]
            elide: Text.ElideRight
            color: Tokens.text
            font.pointSize: Tokens.textBody
        }
        IconButton {
            id: own

            anchors.right: swatch.left
            anchors.rightMargin: Tokens.space
            anchors.verticalCenter: parent.verticalCenter
            width: visible ? 24 : 0
            height: 24
            visible: colour.modelData.toLowerCase().includes("accent") && editor.theme.colors[colour.modelData] !== undefined
            icon: "close"
            label: qsTr("Follow my accent colour instead")
            onActivated: {
                editor.setColor(colour.modelData, "");
                editor.settled();
            }
        }
        ColorSwatch {
            id: swatch

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            value: editor.colors[colour.modelData]
            label: editor.names[colour.modelData]
            onChosen: color => editor.setColor(colour.modelData, color)
            onFinished: editor.settled()
        }
    }

    TextArea {
        width: parent.width
        singleLine: true
        label: qsTr("Name of the theme")
        text: editor.theme.name
        onEdited: text => editor.change({
                name: text
            }, "name")
    }
    Segmented {
        options: [
            {
                value: "light",
                label: qsTr("Light")
            },
            {
                value: "dark",
                label: qsTr("Dark")
            }
        ]
        current: editor.theme.dark ? "dark" : "light"
        onChosen: value => editor.change({
                dark: value === "dark"
            }, "look")
    }
    Heading {
        text: qsTr("Background")
    }
    Segmented {
        options: [
            {
                value: "solid",
                label: qsTr("Solid")
            },
            {
                value: "gradient",
                label: qsTr("Gradient")
            }
        ]
        current: editor.gradient ? "gradient" : "solid"
        onChosen: value => {
            if (value === current)
                return;
            // Starts with something to see: a little of the accent.
            const end = Qt.tint(editor.colors.surface, Qt.alpha(editor.colors.accentFill, 0.18));
            editor.setColor("surfaceEnd", value === "solid" ? "" : end.toString().toUpperCase());
            editor.settled();
        }
    }
    Repeater {
        model: editor.gradient ? ["surface", "surfaceEnd"] : ["surface"]

        Colour {}
    }
    Heading {
        text: qsTr("Main colours")
    }
    Repeater {
        model: ["text", "muted", "selected", "accent", "accentFill", "onAccent"]

        Colour {}
    }
    Heading {
        text: qsTr("Other colours")
    }
    Repeater {
        model: ["canvas", "side", "elevated", "fill", "chip", "border", "error"]

        Colour {}
    }
    Heading {
        text: editor.problems.length > 0 ? qsTr("Some text is hard to read") : qsTr("All text is easy to read")
        color: editor.problems.length > 0 ? Tokens.error : Tokens.muted
    }
    Text {
        visible: editor.problems.length > 0
        width: parent.width
        text: editor.problems.map(p => qsTr("%1 on %2: %3 to 1").arg(editor.names[p.front]).arg(editor.names[p.back].toLowerCase()).arg(p.ratio.toFixed(1))).join("\n") + "\n" + qsTr("Text needs 4.5 to 1 or more.")
        color: Tokens.muted
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textHint
    }
}
