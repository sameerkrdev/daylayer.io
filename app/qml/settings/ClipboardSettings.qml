// SPDX-License-Identifier: GPL-3.0-or-later
// The Clipboard history feature's settings: what is kept and for how long, what Enter does and
// the apps whose copies are left out.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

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

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "folder"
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
                icon: "info"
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
            SettingRow {
                icon: "layers"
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
                icon: "calculator"
                title: qsTr("Days kept")
                description: qsTr("Older clips go. Pinned clips stay. 0 keeps them for as long as there is room.")

                Stepper {
                    bordered: true
                    editable: true
                    value: Preferences.clipboardDays
                    from: 0
                    to: 365
                    label: qsTr("Days kept")
                    onMoved: value => Preferences.clipboardDays = value
                }
            }
            SettingRow {
                icon: "trash"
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
            SettingRow {
                icon: "keyboard"
                title: qsTr("Enter in the history")
                description: qsTr("Paste types the clip into the app you were in, where Daylayer's extension can; otherwise it is copied. Ctrl+Enter does the other one.")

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
                    current: Preferences.clipboardPrimary
                    onChosen: value => Preferences.clipboardPrimary = value
                }
            }
            SettingRow {
                icon: "forward"
                title: qsTr("Move a used clip to the top")
                description: qsTr("As if you copied it again. Otherwise the history stays in the order you copied.")

                Toggle {
                    checked: Preferences.clipboardToTop
                    label: qsTr("Move a used clip to the top")
                    onToggled: value => Preferences.clipboardToTop = value
                }
            }
            SettingRow {
                icon: "close"
                title: qsTr("Leave out copies from these apps")
                description: qsTr("Such as your password manager. Needs Daylayer's GNOME extension, which says where a copy came from.")
            }
            AppField {
                width: parent.width
                label: qsTr("Leave out copies from these apps")
                text: Preferences.clipboardIgnoredApps
                onEdited: text => Preferences.clipboardIgnoredApps = text
            }
        }
    }
}
