// SPDX-License-Identifier: GPL-3.0-or-later
// The chats: which one opens (AI-160), when old ones go to the archive (AI-161), what is saved, how
// a message is sent, what happens while an answer comes, and what Enter and Tab do in the palette
// (AI-170, AI-172).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Chats")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Which chat opens")
                description: qsTr("The chat window and an empty question in the palette open with your last chat for a while, then with a new one. A question typed in the search always starts its own.")
            }
            SettingRow {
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
                title: qsTr("Save chats")
                description: qsTr("On this computer, in files that only you can read. Off, new messages are kept until Daylayer ends; chats saved before stay until you delete them. AI commands are never saved, unless you go on with one in the chat window.")

                Toggle {
                    checked: Preferences.aiHistory
                    label: qsTr("Save chats")
                    onToggled: value => Preferences.aiHistory = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Writing and answers")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Send with")
                description: qsTr("In the chat window. Shift+Enter always starts a new line.")

                PickList {
                    title: qsTr("Send with")
                    options: [
                        {
                            value: "enter",
                            label: qsTr("Enter")
                        },
                        {
                            value: "control",
                            label: qsTr("Ctrl+Enter")
                        }
                    ]
                    current: Preferences.aiSendKey
                    onChosen: value => Preferences.aiSendKey = value
                }
            }
            SettingRow {
                title: qsTr("A message sent while an answer comes")
                description: Preferences.aiFollowUp === "steer" ? qsTr("Stops the answer and is sent at once. %1").arg(otherKey) : qsTr("Waits until the answer is whole. %1").arg(otherKey)

                readonly property string otherKey: Preferences.aiSendKey === "control" ? qsTr("Ctrl+Shift+Enter does the other.") : qsTr("Ctrl+Enter does the other.")

                PickList {
                    title: qsTr("A message sent while an answer comes")
                    options: [
                        {
                            value: "queue",
                            label: qsTr("Waits")
                        },
                        {
                            value: "steer",
                            label: qsTr("Steers it")
                        }
                    ]
                    current: Preferences.aiFollowUp
                    onChosen: value => Preferences.aiFollowUp = value
                }
            }
            SettingRow {
                title: qsTr("Notify me when an answer is there")
                description: qsTr("Only while you are not looking at the chat. Automations always do.")

                Toggle {
                    checked: Preferences.aiNotify
                    label: qsTr("Notify me when an answer is there")
                    onToggled: value => Preferences.aiNotify = value
                }
            }
            SettingRow {
                title: qsTr("Keep the screen on while it answers")
                description: qsTr("The computer does not go to sleep either.")

                Toggle {
                    checked: Preferences.aiStayAwake
                    label: qsTr("Keep the screen on while it answers")
                    onToggled: value => Preferences.aiStayAwake = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("In the palette")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Enter on an answer in the palette")
                description: Preferences.aiEnter === "type" ? qsTr("Types it into the app you were in, where Daylayer's extension can. It is copied too.") : (Preferences.aiEnter === "chat" ? qsTr("Goes on in the chat window.") : qsTr("Copies it."))

                PickList {
                    title: qsTr("Enter on an answer in the palette")
                    options: [
                        {
                            value: "type",
                            label: qsTr("Type in")
                        },
                        {
                            value: "copy",
                            label: qsTr("Copy")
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
                title: qsTr("Tab in the palette asks in")

                PickList {
                    title: qsTr("Tab in the palette asks in")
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
                title: qsTr("Show “Ask AI” with its key beside the search")

                Toggle {
                    checked: Preferences.aiTabHint
                    label: qsTr("Show “Ask AI” with its key beside the search")
                    onToggled: value => Preferences.aiTabHint = value
                }
            }
        }
    }
}
