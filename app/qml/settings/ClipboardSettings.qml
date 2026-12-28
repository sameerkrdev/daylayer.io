// SPDX-License-Identifier: GPL-3.0-or-later
// The Clipboard history feature's settings: what is kept and for how long, the apps whose
// copies are left out, and the options of its commands.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    // For the command table below the page.
    function optionsFor(commands: var): var {
        return {
            "page.clipboard": historyOptions,
            "clipboard.paste-next": sequenceOptions
        };
    }

    spacing: Tokens.padMedium

    Connections {
        function onClipboardKeepChanged() {
            askKeyring.restart();
        }

        target: Preferences
    }
    // After Preferences has saved the change, which takes it half a second.
    Timer {
        id: askKeyring

        interval: 800
        onTriggered: ClipboardVault.check()
    }

    Component {
        id: historyOptions

        Column {
            width: parent?.width ?? 0
            spacing: Tokens.padMedium

            PrimaryActionRow {
                current: Preferences.clipboardPrimary
                onChosen: value => Preferences.clipboardPrimary = value
            }
            SettingRow {
                title: qsTr("Prefer pasting as plain text")
                description: qsTr("Leaves out bold, colours and links. Alt+Shift+Enter does it once.")

                Toggle {
                    checked: Preferences.clipboardPlain
                    label: qsTr("Prefer pasting as plain text")
                    onToggled: value => Preferences.clipboardPlain = value
                }
            }
            LinkPreviewsRow {}
            SettingRow {
                title: qsTr("Update history after action")
                description: qsTr("A clip you use goes to the top, as if you copied it again.")

                Toggle {
                    checked: Preferences.clipboardToTop
                    label: qsTr("Update history after action")
                    onToggled: value => Preferences.clipboardToTop = value
                }
            }
        }
    }
    Component {
        id: sequenceOptions

        Column {
            width: parent?.width ?? 0
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Start again after")
                description: qsTr("Then the next paste is the newest clip.")

                PickList {
                    title: qsTr("Start again after")
                    options: [30, 60, 180].map(seconds => ({
                                value: String(seconds),
                                label: qsTr("%1 seconds").arg(seconds)
                            }))
                    current: String(Preferences.sequenceSeconds)
                    onChosen: value => Preferences.sequenceSeconds = Number(value)
                }
            }
            SettingRow {
                title: qsTr("New line after each text")
                description: qsTr("So that the clips stand below each other.")

                Toggle {
                    checked: Preferences.sequenceNewLine
                    label: qsTr("New line after each text")
                    onToggled: value => Preferences.sequenceNewLine = value
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("What is kept")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Keep history for")
                description: qsTr("Older clips go. Pinned clips stay.")

                PickList {
                    readonly property var spans: [
                        {
                            value: "1",
                            label: qsTr("1 day")
                        },
                        {
                            value: "7",
                            label: qsTr("1 week")
                        },
                        {
                            value: "30",
                            label: qsTr("1 month")
                        },
                        {
                            value: "90",
                            label: qsTr("3 months")
                        },
                        {
                            value: "180",
                            label: qsTr("6 months")
                        },
                        {
                            value: "365",
                            label: qsTr("1 year")
                        },
                        {
                            value: "0",
                            label: qsTr("Unlimited")
                        }
                    ]

                    title: qsTr("Keep history for")
                    current: String(Preferences.clipboardDays)
                    // A number of days from before this was a list stays in it.
                    options: spans.some(span => span.value === current) ? spans : [
                        {
                            value: current,
                            label: qsTr("%1 days").arg(current)
                        }
                    ].concat(spans)
                    onChosen: value => Preferences.clipboardDays = Number(value)
                }
            }
            SettingRow {
                title: qsTr("Clips kept")
                description: qsTr("The oldest go when there are more. Pinned clips stay.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.clipboardMost
                    from: 10
                    to: 1000
                    stepSize: 10
                    label: qsTr("Clips kept")
                    onMoved: value => Preferences.clipboardMost = value
                }
            }
            SettingRow {
                title: qsTr("Keep it after a restart")
                description: qsTr("Saves the history encrypted in Daylayer's data folder. The key is in the desktop's keyring only: without it nobody can read the history, not even you.")

                Toggle {
                    checked: Preferences.clipboardKeep
                    label: qsTr("Keep it after a restart")
                    onToggled: value => Preferences.clipboardKeep = value
                }
            }
            SettingRow {
                visible: Preferences.clipboardKeep && ClipboardVault.problem !== ""
                title: qsTr("The history is not saved as it should be")
                description: ClipboardVault.problem

                Row {
                    spacing: Tokens.padSmall

                    TextButton {
                        text: qsTr("Try again")
                        onClicked: ClipboardVault.tryAgain()
                    }
                    TextButton {
                        visible: ClipboardVault.lost
                        text: qsTr("Start a new history")
                        onClicked: ClipboardVault.startAnew()
                    }
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Search")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Text recognition")
                description: Preferences.readerEnabled ? qsTr("Find copied pictures by the words in them. Reads them, and your screenshots, on this computer, and keeps the text in a file only you can read. Turning it off deletes the file.") : qsTr("Turn on the feature Read text and codes first.")

                Toggle {
                    enabled: Preferences.readerEnabled
                    checked: Preferences.readerIndex && enabled
                    label: qsTr("Text recognition")
                    onToggled: value => {
                        Preferences.readerIndex = value;
                        if (value)
                            LocalTools.readPictures();
                        else
                            LocalTools.forgetPictures();
                    }
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Privacy")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Disabled apps")
                description: qsTr("What you copy in these apps is not kept, such as in your password manager. Needs Daylayer's GNOME extension, which says where a copy came from.")
            }
            AppField {
                width: parent.width
                label: qsTr("Disabled apps")
                text: Preferences.clipboardIgnoredApps
                onEdited: text => Preferences.clipboardIgnoredApps = text
            }
            SettingRow {
                title: qsTr("Forget everything")
                description: qsTr("Pinned clips and the saved history too. Turning the feature off only stops it from remembering more.")

                TextButton {
                    id: forget

                    property bool sure: false

                    text: sure ? qsTr("Press again to forget") : qsTr("Forget")
                    onClicked: {
                        if (sure)
                            ClipboardVault.forgetAll();
                        sure = !sure;
                    }
                }
            }
        }
    }
}
