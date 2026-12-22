// SPDX-License-Identifier: GPL-3.0-or-later
// A key combination, a short name (alias) and a switch for every command of the palette.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    property var commands: []

    property string feature // An ExtensionCatalog id; empty for all.
    property string show: "all" // Or keys, or none.

    function refresh() {
        commands = backend.shortcutCommands(filter.text, feature, show);
    }

    spacing: Tokens.padMedium
    Component.onCompleted: refresh()

    Text {
        width: parent.width
        text: page.backend.ownsShortcuts ? qsTr("Give any command, app or script its own keys, or a short name to type in the palette. Keys work everywhere: one such as F5, some together, or two one after the other. A red box means something else already uses those keys.") : qsTr("Give any command, app or script a key combination, or a short name to type in the palette. Keys work while the palette is open; GNOME asks once before they also work everywhere.")
        color: Tokens.muted
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textBody
    }
    Card {
        visible: DesktopExtras.hasHyper
        width: parent.width

        SettingRow {
            icon: "keyboard"
            title: qsTr("Caps Lock as the Hyper key")
            description: page.backend.ownsShortcuts ? qsTr("Hold Caps Lock with another key for shortcuts that no app uses, such as Hyper+E. It changes GNOME's own keyboard setting; turning it off puts back what was there.") : qsTr("Changes GNOME's own keyboard setting; turning it off puts back what was there. Keys with Hyper work everywhere only with the GNOME extension.")

            Toggle {
                checked: DesktopExtras.hyper
                label: qsTr("Caps Lock as the Hyper key")
                onToggled: value => DesktopExtras.hyper = value
            }
        }
    }
    Card {
        visible: page.backend.ownsShortcuts
        width: parent.width

        SettingRow {
            icon: "timer"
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
    TextArea {
        id: filter

        width: parent.width
        singleLine: true
        label: qsTr("Search commands, apps and scripts")
        onEdited: page.refresh()
    }
    Item {
        width: parent.width
        height: Math.max(shown.height, features.height)

        Segmented {
            id: shown

            options: [
                {
                    value: "all",
                    label: qsTr("All")
                },
                {
                    value: "keys",
                    label: qsTr("With keys")
                },
                {
                    value: "none",
                    label: qsTr("Without")
                }
            ]
            current: page.show
            onChosen: value => {
                page.show = value;
                page.refresh();
            }
        }
        TextButton {
            id: features

            anchors.right: parent.right
            text: page.feature === "" ? qsTr("Every feature") : ExtensionCatalog.find(page.feature).name
            label: qsTr("Show the commands of: %1").arg(text)
            onClicked: choosing.visible = !choosing.visible
        }
    }
    Flow {
        id: choosing

        visible: false
        width: parent.width
        spacing: Tokens.padSmall

        Repeater {
            model: [
                {
                    id: "",
                    name: qsTr("Every feature")
                }
            ].concat(ExtensionCatalog.all)

            TextButton {
                required property var modelData

                text: modelData.name
                primary: page.feature === modelData.id
                onClicked: {
                    page.feature = modelData.id;
                    choosing.visible = false;
                    page.refresh();
                }
            }
        }
    }
    SuggestedKeys {
        width: parent.width
        backend: page.backend
        onChanged: page.refresh()
    }
    CommandTable {
        width: parent.width
        backend: page.backend
        commands: page.commands
        onChanged: page.refresh()
    }
}
