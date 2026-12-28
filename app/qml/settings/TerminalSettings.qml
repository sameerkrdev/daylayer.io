// SPDX-License-Identifier: GPL-3.0-or-later
// The Terminal feature's settings: scripts.
import QtQuick
import Daylayer

Card {
    id: card

    required property SettingsBackend backend

    Column {
        width: parent.width
        spacing: Tokens.padMedium

        SettingRow {
            title: qsTr("Your own scripts")
            description: qsTr("A script that you make here starts from a template that shows how to give it a title, an icon, a folder to run in and arguments.")

            TextButton {
                text: qsTr("New script")
                onClicked: card.backend.tryInPalette("New script")
            }
        }
        SettingRow {
            title: qsTr("Also look for scripts in")
            description: qsTr("Folders beside ~/.local/share/daylayer/scripts. Every file in them that may be run is listed in the palette, so add only folders you trust.")
        }
        LineList {
            width: parent.width
            backend: card.backend
            label: qsTr("Also look for scripts in")
            text: Preferences.scriptsAlsoIn
            onEdited: text => {
                Preferences.scriptsAlsoIn = text;
                DesktopExtras.changed();
            }
        }
    }
}
