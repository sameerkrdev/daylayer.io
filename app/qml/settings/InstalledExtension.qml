// SPDX-License-Identifier: GPL-3.0-or-later
// An extension that is on this computer: its switch, what it may do, its commands, its settings
// and, while it is developed, its log. `entry` is one of Extensions.installed. All its texts come
// from its author, so they show as plain text.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property var entry
    required property Extensions extensions
    property bool open: false
    property bool removing: false // Asks once more.
    property bool saved: false
    property string log: extensions.log(entry.id)
    signal opening(bool open)

    // A list of plain lines.
    component Lines: Text {
        width: parent?.width ?? 0
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }

    Column {
        width: parent.width
        spacing: Tokens.padMedium

        SettingRow {
            icon: card.entry.developing ? "code" : "grid"
            title: card.entry.name + (card.entry.version ? " " + card.entry.version : "")
            description: card.entry.problem || card.entry.withdrawn || card.entry.description

            Row {
                spacing: Tokens.space

                IconButton {
                    icon: "chevron"
                    checked: card.open
                    label: qsTr("Show more about %1").arg(card.entry.name)
                    onActivated: card.opening(!card.open)
                }
                Toggle {
                    anchors.verticalCenter: parent.verticalCenter
                    enabled: card.entry.problem === "" && card.entry.withdrawn === ""
                    checked: card.entry.on
                    label: qsTr("Turn on %1").arg(card.entry.name)
                    onToggled: value => card.extensions.setOn(card.entry.id, value)
                }
            }
        }
        Lines {
            visible: card.entry.withdrawn !== ""
            text: qsTr("The store has withdrawn it, so Daylayer turned it off.")
            color: Tokens.error
        }

        // Without a sandbox nothing runs until the user says so.
        Column {
            visible: card.entry.needsConsent
            width: parent.width
            spacing: Tokens.padSmall

            Lines {
                text: qsTr("It does not run, because there is no sandbox here: %1 Without one, its program can do everything that you can: read and delete your files, see what other programs of yours keep, and send it anywhere. Allow this only if you know who made it and have a reason to trust them. The question comes back with its next version.").arg(card.extensions.sandboxProblem)
                color: Tokens.error
            }
            TextButton {
                text: qsTr("Let it run with my rights")
                onClicked: card.extensions.allowUnboxed(card.entry.id)
            }
        }

        Column {
            visible: card.open
            width: parent.width
            spacing: Tokens.padMedium

            Lines {
                visible: card.entry.permissions.length > 0
                text: qsTr("What it may do") + "\n" + card.entry.permissions.map(line => "•  " + line).join("\n")
            }
            Lines {
                visible: card.entry.permissions.length === 0
                text: qsTr("It asks for no permissions.")
            }
            Lines {
                text: qsTr("Commands") + "\n" + card.entry.commands.map(command => "•  " + command.title + (command.description ? ": " + command.description : "")).join("\n")
            }
            Lines {
                text: qsTr("By %1, licence %2. Its files are in %3").arg(card.entry.author).arg(card.entry.license).arg(card.entry.folder)
            }
            FieldList {
                id: fields

                visible: card.entry.preferences.length > 0
                width: parent.width
                fields: card.entry.preferences
                onSubmitted: card.save()
                onValuesChanged: card.saved = false
            }
            TextButton {
                visible: card.entry.preferences.length > 0
                text: card.saved ? qsTr("Saved") : qsTr("Save its settings")
                onClicked: card.save()
            }
            Lines {
                visible: card.entry.preferences.some(field => field.type === "password")
                text: qsTr("Passwords are kept in your keyring. They are not shown here; type a new one to replace one.")
            }
            Row {
                spacing: Tokens.padSmall

                TextButton {
                    visible: !card.entry.developing
                    icon: "trash"
                    text: card.removing ? qsTr("Delete it with its data and settings?") : qsTr("Uninstall")
                    onClicked: {
                        if (card.removing)
                            card.extensions.uninstall(card.entry.id);
                        card.removing = !card.removing;
                    }
                }
                TextButton {
                    visible: card.removing
                    text: qsTr("Keep it")
                    onClicked: card.removing = false
                }
                TextButton {
                    visible: card.entry.developing
                    icon: "close"
                    text: qsTr("Stop loading this folder")
                    onClicked: card.extensions.removeFolder(card.entry.folder)
                }
            }
            Lines {
                visible: card.entry.developing || text !== ""
                text: card.log !== "" ? card.log : (card.entry.developing ? qsTr("The log is empty. It fills once you use a command of the extension.") : "")
                font.family: "monospace"
                Accessible.name: qsTr("Log")
            }
        }
    }

    function save() {
        for (const field of card.entry.preferences) {
            const value = fields.values[field.name] ?? "";
            if (value !== field.value)
                card.extensions.setPreference(card.entry.id, field.name, value);
        }
        card.saved = true;
    }

    width: parent?.width ?? 0

    Connections {
        function onLogChanged(id) {
            if (id === card.entry.id)
                card.log = card.extensions.log(id);
        }

        target: card.extensions
    }
}
