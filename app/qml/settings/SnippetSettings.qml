// SPDX-License-Identifier: GPL-3.0-or-later
// Snippets' settings: whether typing a keyword in any app puts in the snippet (ADR 0023), and what
// Enter does with one.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    readonly property bool expands: Preferences.snippetExpand !== "off"

    // For the command table below the page.
    function optionsFor(commands: var): var {
        return {
            "page.snippets": searchOptions
        };
    }

    spacing: Tokens.padMedium

    Component {
        id: searchOptions

        PrimaryActionRow {
            current: Preferences.snippetPrimary
            onChosen: value => Preferences.snippetPrimary = value
        }
    }

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Snippet expansion")
                description: qsTr("Puts a snippet in when you type its keyword, in any app that tells GNOME what is around its text cursor, with Daylayer's GNOME extension. While it is on, the extension looks at that text for your keywords, and keeps and sends nothing else. It never sees your keys, and leaves password boxes alone. Many terminals and some apps do not tell it: use the Snippets page there.")

                Toggle {
                    checked: page.expands
                    label: qsTr("Snippet expansion")
                    onToggled: value => Preferences.snippetExpand = value ? "now" : "off"
                }
            }
            SettingRow {
                visible: page.expands
                title: qsTr("Expansion mode")
                description: qsTr("A delimiter is a space, a new line or a punctuation mark after the keyword.")

                PickList {
                    title: qsTr("Expansion mode")
                    options: [
                        {
                            value: "now",
                            label: qsTr("Immediately")
                        },
                        {
                            value: "space",
                            label: qsTr("After a delimiter, keeping it")
                        },
                        {
                            value: "discard",
                            label: qsTr("After a delimiter, leaving it out")
                        }
                    ]
                    current: Preferences.snippetExpand
                    onChosen: value => Preferences.snippetExpand = value
                }
            }
            SettingRow {
                visible: page.expands
                title: qsTr("Expand within words")
                description: qsTr("Off, the keyword brb is left alone in xbrb. A keyword that starts with a sign, such as ;sig, works everywhere.")

                Toggle {
                    checked: Preferences.snippetInWords
                    label: qsTr("Expand within words")
                    onToggled: value => Preferences.snippetInWords = value
                }
            }
            SettingRow {
                visible: page.expands
                title: qsTr("Disabled apps")
                description: qsTr("Keywords stay as you typed them there.")
            }
            AppField {
                visible: page.expands
                width: parent.width
                label: qsTr("Disabled apps")
                text: Preferences.snippetIgnoredApps
                onEdited: text => Preferences.snippetIgnoredApps = text
            }
        }
    }
}
