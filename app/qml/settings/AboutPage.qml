// SPDX-License-Identifier: GPL-3.0-or-later
// About: the version, what is new, the licences of what is built in, and reporting a problem.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    property string shown // The document that is open.

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "info"
                title: qsTr("Daylayer %1").arg(page.backend.version)
                description: qsTr("Free and open-source software under GPL-3.0-or-later. Local-first: no account, no telemetry.")
            }
            Divider {}
            SettingRow {
                icon: "bell"
                title: qsTr("Report a problem")
                description: qsTr("Opens the project's issue page in your browser. Daylayer sends nothing itself.")

                TextButton {
                    text: qsTr("Open the page")
                    onClicked: page.backend.reportProblem()
                }
            }
        }
    }
    Repeater {
        model: [
            {
                file: "CHANGELOG.md",
                icon: "star",
                title: qsTr("What is new"),
                description: qsTr("Every change, newest first.")
            },
            {
                file: "LICENSE",
                icon: "text",
                title: qsTr("Daylayer's licence"),
                description: qsTr("GNU General Public License, version 3 or later.")
            },
            {
                file: "LICENSE.Figtree",
                icon: "text",
                title: qsTr("Figtree, the font"),
                description: qsTr("SIL Open Font License 1.1.")
            },
            {
                file: "LICENSE.Unicode",
                icon: "emoji",
                title: qsTr("Emoji names"),
                description: qsTr("From Unicode and CLDR, under the Unicode License.")
            }
        ]

        Card {
            id: entry

            required property var modelData
            readonly property bool open: page.shown === modelData.file

            width: parent.width

            Column {
                width: parent.width
                spacing: Tokens.padMedium

                SettingRow {
                    icon: entry.modelData.icon
                    title: entry.modelData.title
                    description: entry.modelData.description

                    TextButton {
                        text: entry.open ? qsTr("Close") : qsTr("Read")
                        label: entry.open ? qsTr("Close %1").arg(entry.modelData.title) : qsTr("Read %1").arg(entry.modelData.title)
                        onClicked: page.shown = entry.open ? "" : entry.modelData.file
                    }
                }
                Text {
                    visible: entry.open
                    width: parent.width
                    text: entry.open ? page.backend.document(entry.modelData.file) : ""
                    textFormat: entry.modelData.file.endsWith(".md") ? Text.MarkdownText : Text.PlainText
                    wrapMode: Text.Wrap
                    color: Tokens.text
                    linkColor: Tokens.focus
                    font.pointSize: Tokens.textHint
                }
            }
        }
    }
    Card {
        width: parent.width

        SettingRow {
            icon: "layers"
            title: qsTr("Built with")
            description: qsTr("Qt 6 (LGPL-3.0), KSyntaxHighlighting (MIT), and for recording FFmpeg (LGPL-2.1 or later) and PipeWire (MIT). They come with your Linux distribution, with their licence texts.")
        }
    }
}
