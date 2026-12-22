// SPDX-License-Identifier: GPL-3.0-or-later
// Snippets' settings: whether typing a keyword in any app puts in the snippet (ADR 0023), and what
// Enter does with one.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    readonly property bool expands: Preferences.snippetExpand !== "off"

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "text"
                title: qsTr("Put a snippet in when you type its keyword")
                description: qsTr("In any app that tells GNOME what is around its text cursor, with Daylayer's GNOME extension. While it is on, the extension looks at that text for your keywords, and keeps and sends nothing else. It never sees your keys, and leaves password boxes alone. Many terminals and some apps do not tell it: use the picker there.")

                Segmented {
                    wrapWidth: 260
                    options: [
                        {
                            value: "off",
                            label: qsTr("Off")
                        },
                        {
                            value: "now",
                            label: qsTr("At once")
                        },
                        {
                            value: "space",
                            label: qsTr("After a space")
                        }
                    ]
                    current: Preferences.snippetExpand
                    onChosen: value => Preferences.snippetExpand = value
                }
            }
            SettingRow {
                visible: page.expands
                icon: "select"
                title: qsTr("Inside words too")
                description: qsTr("Off, the keyword brb is left alone in xbrb. A keyword that starts with a sign, such as ;sig, works everywhere.")

                Toggle {
                    checked: Preferences.snippetInWords
                    label: qsTr("Inside words too")
                    onToggled: value => Preferences.snippetInWords = value
                }
            }
            SettingRow {
                visible: page.expands
                icon: "close"
                title: qsTr("Not in these apps")
                description: qsTr("One app per line, by its name or its id, such as Text Editor or org.gnome.TextEditor.")
            }
            TextArea {
                visible: page.expands
                width: parent.width
                implicitHeight: 80
                monospace: true
                label: qsTr("Not in these apps")
                text: Preferences.snippetIgnoredApps
                onEdited: text => Preferences.snippetIgnoredApps = text
            }
            Divider {}
            SettingRow {
                icon: "keyboard"
                title: qsTr("Enter on a snippet")
                description: qsTr("Paste types it into the app you were in, where Daylayer's extension can; otherwise it is copied. Ctrl+Enter does the other one.")

                Segmented {
                    options: [
                        {
                            value: "paste",
                            label: qsTr("Paste")
                        },
                        {
                            value: "copy",
                            label: qsTr("Copy")
                        }
                    ]
                    current: Preferences.snippetPrimary
                    onChosen: value => Preferences.snippetPrimary = value
                }
            }
        }
    }
}
