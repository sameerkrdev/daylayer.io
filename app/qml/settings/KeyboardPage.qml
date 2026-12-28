// SPDX-License-Identifier: GPL-3.0-or-later
// Keyboard: what Escape does, the keys that go through lists, and the extra shortcut key.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Escape in the palette")
                description: qsTr("Step by step clears the search, then goes back, then closes.")

                PickList {
                    title: qsTr("Escape in the palette")
                    options: [
                        {
                            value: "steps",
                            label: qsTr("Go back or close")
                        },
                        {
                            value: "close",
                            label: qsTr("Close and return to the start")
                        }
                    ]
                    current: Preferences.paletteEscape
                    onChosen: value => Preferences.paletteEscape = value
                }
            }

            SettingRow {
                title: qsTr("Escape closes windows")
                description: qsTr("The settings, notes and AI chat windows. Ctrl+W always does.")

                Toggle {
                    checked: Preferences.settingsEscapeCloses
                    label: qsTr("Escape closes windows")
                    onToggled: value => Preferences.settingsEscapeCloses = value
                }
            }
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Navigation bindings")
                description: qsTr("Keys that go through a list, next to the arrows. With J and K, the actions open with Ctrl+Shift+K.")

                PickList {
                    title: qsTr("Navigation bindings")
                    options: [
                        {
                            value: "emacs",
                            label: qsTr("Emacs: Ctrl+N, P")
                        },
                        {
                            value: "vim",
                            label: qsTr("Vim: Ctrl+J, K")
                        },
                        {
                            value: "none",
                            label: qsTr("None")
                        }
                    ]
                    current: Preferences.paletteListKeys
                    onChosen: value => Preferences.paletteListKeys = value
                }
            }

            SettingRow {
                title: qsTr("Page navigation keys")
                description: qsTr("Next to Page Up and Page Down.")

                PickList {
                    title: qsTr("Page navigation keys")
                    options: [
                        {
                            value: "arrows",
                            label: qsTr("Arrows: Alt+↑, ↓")
                        },
                        {
                            value: "brackets",
                            label: qsTr("Brackets: Ctrl+[, ]")
                        }
                    ]
                    current: Preferences.palettePageKeys
                    onChosen: value => Preferences.palettePageKeys = value
                }
            }
        }
    }
    Card {
        visible: DesktopExtras.hasHyper || page.backend.ownsShortcuts
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                visible: DesktopExtras.hasHyper
                title: qsTr("Hyper key")
                description: page.backend.ownsShortcuts ? qsTr("Hold Caps Lock with another key for shortcuts that no app uses, such as Hyper+E. It changes GNOME's own keyboard setting; None puts back what was there.") : qsTr("Changes GNOME's own keyboard setting; None puts back what was there. Keys with Hyper work everywhere only with the GNOME extension.")

                PickList {
                    title: qsTr("Hyper key")
                    options: [
                        {
                            value: "",
                            label: qsTr("None")
                        },
                        {
                            value: "caps",
                            label: qsTr("Caps Lock")
                        }
                    ]
                    current: DesktopExtras.hyper ? "caps" : ""
                    onChosen: value => DesktopExtras.hyper = value !== ""
                }
            }
            SettingRow {
                visible: page.backend.ownsShortcuts
                title: qsTr("Wait for the second keys")
                description: qsTr("A shortcut can be two steps, such as Super+W and then T. This is how long Daylayer waits for the second one, with a list of them on the screen.")

                Stepper {
                    bordered: true
                    value: page.backend.shortcutWait
                    from: 500
                    to: 5000
                    stepSize: 250
                    suffix: " ms"
                    label: qsTr("Wait for the second keys")
                    onMoved: value => page.backend.shortcutWait = value
                }
            }
        }
    }
}
