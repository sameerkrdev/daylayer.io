// SPDX-License-Identifier: GPL-3.0-or-later
// The Translator's settings: what Enter does, the usual languages, who translates, and commands for
// fixed pairs of languages.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property var launcher: backend.launcher
    readonly property var languages: launcher.languages()
    property bool making: false
    signal commandsEdited

    // For the command table below the page: the commands made here can go again.
    function optionsFor(commands: var): var {
        return commands.filter(command => command.id.startsWith("palette.translate-")).reduce((all, command) => Object.assign(all, {
                [command.id]: removal
            }), {});
    }

    spacing: Tokens.padMedium

    Component {
        id: removal

        SettingRow {
            id: removing

            property string commandId

            title: qsTr("Remove this command")

            TextButton {
                text: qsTr("Remove")
                onClicked: {
                    page.launcher.removeTranslation(removing.commandId);
                    page.commandsEdited();
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Languages")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Default source language")

                PickList {
                    title: qsTr("Default source language")
                    options: page.languages
                    current: Preferences.translateFrom
                    onChosen: value => Preferences.translateFrom = value
                }
            }
            SettingRow {
                title: qsTr("Default target language")

                PickList {
                    title: qsTr("Default target language")
                    options: page.languages.slice(1)
                    current: Preferences.translateTo
                    onChosen: value => Preferences.translateTo = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Translating")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Translate with")
                description: Preferences.translateWith === "offline" ? qsTr("Argos Translate on this computer. No text goes to a website, also when a language is missing.") : qsTr("MyMemory, a free website. It needs no installation, and gets the text and the two languages.")

                PickList {
                    title: qsTr("Translate with")
                    options: [
                        {
                            value: "mymemory",
                            label: qsTr("MyMemory")
                        },
                        {
                            value: "offline",
                            label: qsTr("This computer")
                        }
                    ]
                    current: Preferences.translateWith
                    onChosen: value => Preferences.translateWith = value
                }
            }
            MissingProgram {
                visible: missing && Preferences.translateWith === "offline"
                width: parent.width
                program: "argos-translate"
                purpose: qsTr("It translates on this computer. The window Translate then says how to get a language.")
            }
            SettingRow {
                visible: Preferences.translateWith !== "offline"
                title: qsTr("Translate while I type")
                description: qsTr("In the window Translate, whenever you pause. Everything you type there then goes to MyMemory (mymemory.translated.net), also what you did not finish.")

                Toggle {
                    checked: Preferences.translateLive
                    label: qsTr("Translate while I type")
                    onToggled: value => Preferences.translateLive = value
                }
            }
            SettingRow {
                title: qsTr("Use the selected text as source")
                description: qsTr("The window Translate opens with it. Nothing is sent before you translate.")

                Toggle {
                    checked: Preferences.translateSelection
                    label: qsTr("Use the selected text as source")
                    onToggled: value => Preferences.translateSelection = value
                }
            }
            SettingRow {
                title: qsTr("Primary action")
                description: qsTr("What Ctrl+Enter does with a translation. Pasting needs Daylayer's GNOME extension; without it the translation is copied.")

                PickList {
                    title: qsTr("Primary action")
                    options: [
                        {
                            value: "paste",
                            label: qsTr("Paste to the active app")
                        },
                        {
                            value: "copy",
                            label: qsTr("Copy")
                        }
                    ]
                    current: Preferences.translatePrimary
                    onChosen: value => Preferences.translatePrimary = value
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Your own commands")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Custom commands")
                description: qsTr("A command for two languages you often use. It is in the list below, where it can have an alias and a hotkey.")

                TextButton {
                    text: qsTr("Create command")
                    onClicked: page.making = true
                }
            }
        }
    }

    Loader {
        visible: false // The sheet is in the window; a column would keep its place.
        active: page.making
        sourceComponent: Sheet {
            id: sheet

            property string from: Preferences.translateFrom === "auto" ? "en" : Preferences.translateFrom
            property string to: Preferences.translateTo

            title: qsTr("New translate command")
            icon: "text"
            tint: "#0A84FF"
            cardWidth: 480
            onClosed: page.making = false
            onSubmitted: {
                if (from === to)
                    return;
                page.launcher.addTranslation(from, to);
                page.commandsEdited();
                closed();
            }

            Column {
                width: parent.width
                spacing: Tokens.padMedium

                SettingRow {
                    title: qsTr("Translate from")

                    PickList {
                        title: qsTr("Translate from")
                        options: page.languages.slice(1)
                        current: sheet.from
                        onChosen: value => sheet.from = value
                    }
                }
                SettingRow {
                    title: qsTr("Translate to")

                    PickList {
                        title: qsTr("Translate to")
                        options: page.languages.slice(1)
                        current: sheet.to
                        onChosen: value => sheet.to = value
                    }
                }
                Row {
                    anchors.right: parent.right
                    spacing: Tokens.padSmall

                    TextButton {
                        text: qsTr("Cancel")
                        onClicked: sheet.closed()
                    }
                    TextButton {
                        primary: true
                        enabled: sheet.from !== sheet.to
                        text: qsTr("Create command")
                        onClicked: sheet.submitted()
                    }
                }
            }
        }
    }
}
