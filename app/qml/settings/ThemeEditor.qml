// SPDX-License-Identifier: GPL-3.0-or-later
// Changes a theme: its name, look and colours, with a preview and a warning for text that is hard
// to read. Nothing is saved until Save. `original` is the name of the user's theme that it
// replaces; empty adds a new one.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: editor

    property var theme // {name, dark, colors}
    property string original
    readonly property var colors: Tokens.withDefaults(theme.colors, theme.dark)
    readonly property var problems: ThemeFiles.problems(colors)
    readonly property var names: ({
            canvas: qsTr("Window"),
            side: qsTr("Sidebar"),
            surface: qsTr("Cards and the palette"),
            elevated: qsTr("Under the mouse"),
            selected: qsTr("The chosen row"),
            fill: qsTr("Tracks of switches"),
            chip: qsTr("The chosen tab"),
            text: qsTr("Text"),
            muted: qsTr("Quieter text"),
            border: qsTr("Borders"),
            error: qsTr("Errors"),
            accent: qsTr("Accent, as text and outline"),
            accentFill: qsTr("Accent, behind text"),
            onAccent: qsTr("Text on the accent"),
            surfaceEnd: qsTr("The palette's lower end, for a gradient")
        })
    signal saved(string name)
    signal cancelled

    function change(values) {
        theme = Object.assign({}, theme, values);
    }
    function setColor(name, value) {
        const next = Object.assign({}, theme.colors);
        if (value === "")
            delete next[name];
        else
            next[name] = value.toUpperCase();
        change({
            colors: next
        });
    }

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "pen"
                title: qsTr("Name")

                TextArea {
                    implicitWidth: 240
                    singleLine: true
                    label: qsTr("Name of the theme")
                    text: editor.theme.name
                    onEdited: text => editor.change({
                            name: text
                        })
                }
            }
            SettingRow {
                icon: "theme"
                title: qsTr("For the look")
                description: qsTr("A theme is used while the desktop, or your choice in General, is light or dark.")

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
                        })
                }
            }
        }
    }
    ThemePreview {
        width: parent.width
        height: 230
        colors: editor.colors
    }
    Card {
        width: parent.width

        SettingRow {
            icon: editor.problems.length > 0 ? "info" : "check"
            title: editor.problems.length > 0 ? qsTr("Some text is hard to read") : qsTr("All text is easy to read")
            description: editor.problems.length > 0 ? editor.problems.map(p => qsTr("%1 on %2: %3 to 1").arg(editor.names[p.front]).arg(editor.names[p.back].toLowerCase()).arg(p.ratio.toFixed(1))).join("\n") + "\n" + qsTr("Text needs 4.5 to 1 or more.") : qsTr("Every pair has a contrast of 4.5 to 1 or more.")
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            Text {
                width: parent.width
                text: qsTr("Write each colour as #RRGGBB. An empty one is Daylayer's own; the accent then follows your accent colour.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
            Repeater {
                model: ThemeFiles.colorNames

                Item {
                    id: colorRow

                    required property string modelData

                    width: parent.width
                    height: 36

                    Rectangle {
                        id: swatch

                        anchors.verticalCenter: parent.verticalCenter
                        width: 26
                        height: 26
                        radius: 13
                        color: editor.colors[colorRow.modelData]
                        border.color: Tokens.muted
                    }
                    Text {
                        anchors.left: swatch.right
                        anchors.leftMargin: Tokens.padMedium
                        anchors.verticalCenter: parent.verticalCenter
                        text: editor.names[colorRow.modelData]
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                    }
                    TextArea {
                        id: field

                        readonly property bool good: text.trim() === "" || /^#[0-9a-f]{6}$/i.test(text.trim())

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        implicitWidth: 120
                        singleLine: true
                        monospace: true
                        label: qsTr("%1, as #RRGGBB").arg(editor.names[colorRow.modelData])
                        // Read once: it must not change under the user's hands.
                        Component.onCompleted: text = editor.theme.colors[colorRow.modelData] ?? ""
                        border.color: good ? (activeFocus ? Tokens.focus : Tokens.border) : Tokens.error
                        onEdited: text => {
                            if (good)
                                editor.setColor(colorRow.modelData, text.trim());
                        }
                    }
                }
            }
        }
    }
    Text {
        id: message

        visible: text !== ""
        width: parent.width
        color: Tokens.error
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        font.pointSize: Tokens.textBody
    }
    Row {
        spacing: Tokens.padSmall

        TextButton {
            text: qsTr("Save")
            primary: true
            onClicked: {
                // The same check as for an imported file. A theme keeps its own full set, so that
                // a change of the default or the accent does not change it.
                const checked = ThemeFiles.read(ThemeFiles.write(Object.assign({}, editor.theme, {
                    colors: Object.keys(editor.theme.colors).length > 0 ? editor.theme.colors : editor.colors
                })));
                message.text = checked.error ?? "";
                if (checked.error === undefined)
                    editor.saved(ThemeCatalog.save(checked, editor.original));
            }
        }
        TextButton {
            text: qsTr("Cancel")
            onClicked: editor.cancelled()
        }
    }
}
