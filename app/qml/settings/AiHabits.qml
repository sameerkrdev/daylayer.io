// SPDX-License-Identifier: GPL-3.0-or-later
// Which chat opens (AI-160), when old ones go to the archive (AI-161), and what Enter and Tab do
// in the palette (AI-170, AI-172).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    Column {
        width: parent.width
        spacing: Tokens.padMedium

        SettingRow {
            icon: "callout"
            title: qsTr("Chats and answers")
            description: qsTr("The chat window and an empty question in the palette open with your last chat for a while, then with a new one. A question typed in the search always starts its own.")
        }
        SettingRow {
            icon: "timer"
            title: qsTr("Start a new chat after")

            PickList {
                title: qsTr("Start a new chat after")
                options: [
                    {
                        value: "0",
                        label: qsTr("Always")
                    },
                    {
                        value: "5",
                        label: qsTr("5 minutes")
                    },
                    {
                        value: "15",
                        label: qsTr("15 minutes")
                    },
                    {
                        value: "30",
                        label: qsTr("30 minutes")
                    },
                    {
                        value: "60",
                        label: qsTr("1 hour")
                    },
                    {
                        value: "1440",
                        label: qsTr("1 day")
                    },
                    {
                        value: "-1",
                        label: qsTr("Never")
                    }
                ]
                current: String(Preferences.aiNewChatAfter)
                onChosen: value => Preferences.aiNewChatAfter = Number(value)
            }
        }
        SettingRow {
            icon: "folder"
            title: qsTr("Archive chats not used for")
            description: qsTr("When the chat window opens. Pinned chats and those with an answer you have not read stay.")

            PickList {
                title: qsTr("Archive chats not used for")
                options: [
                    {
                        value: "0",
                        label: qsTr("Never")
                    },
                    {
                        value: "1",
                        label: qsTr("1 day")
                    },
                    {
                        value: "7",
                        label: qsTr("7 days")
                    },
                    {
                        value: "30",
                        label: qsTr("30 days")
                    },
                    {
                        value: "90",
                        label: qsTr("90 days")
                    }
                ]
                current: String(Preferences.aiArchiveAfter)
                onChosen: value => Preferences.aiArchiveAfter = Number(value)
            }
        }
        SettingRow {
            icon: "keyboard"
            title: qsTr("Enter on an answer in the palette")
            description: Preferences.aiEnter === "type" ? qsTr("Types it into the app you were in, where Daylayer's extension can. It is copied too.") : (Preferences.aiEnter === "chat" ? qsTr("Goes on in the chat window.") : qsTr("Copies it."))

            Segmented {
                options: [
                    {
                        value: "copy",
                        label: qsTr("Copy")
                    },
                    {
                        value: "type",
                        label: qsTr("Type in")
                    },
                    {
                        value: "chat",
                        label: qsTr("Chat")
                    }
                ]
                current: Preferences.aiEnter
                onChosen: value => Preferences.aiEnter = value
            }
        }
        SettingRow {
            icon: "keyboard"
            title: qsTr("Tab in the palette asks in")

            Segmented {
                options: [
                    {
                        value: "quick",
                        label: qsTr("The palette")
                    },
                    {
                        value: "chat",
                        label: qsTr("The chat window")
                    }
                ]
                current: Preferences.aiTab
                onChosen: value => Preferences.aiTab = value
            }
        }
        SettingRow {
            icon: "info"
            title: qsTr("Show “Ask AI” with its key beside the search")

            Toggle {
                checked: Preferences.aiTabHint
                label: qsTr("Show “Ask AI” with its key beside the search")
                onToggled: value => Preferences.aiTabHint = value
            }
        }
    }
}
