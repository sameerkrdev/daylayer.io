// SPDX-License-Identifier: GPL-3.0-or-later
// Backups: what goes into a file, what a file would change before it is restored, and backups on
// a schedule.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property BackupBackend backup: backend.backup
    property var ticked: backup.parts().filter(part => !part.isPrivate).map(part => part.id)
    property bool encrypting: false
    property string message
    property bool failed: false
    property string writtenTo
    // An opened backup.
    property string path
    property var opened: null // As BackupBackend.open() gives it.
    property var restoring: []
    property string safetyCopy // Made before the last restore; empty when there was none.

    property bool beside: false // The message is about saving, and shown at its button.

    function say(text, problem) {
        message = text;
        beside = false;
        failed = problem === true;
        writtenTo = "";
        safetyCopy = "";
    }
    function toggled(list, id, on) {
        return on ? list.concat([id]) : list.filter(other => other !== id);
    }
    function open(passphrase) {
        const result = backup.open(path, passphrase);
        if (result.error !== undefined)
            say(result.error, true);
        else
            say("");
        opened = result.error === undefined || result.locked ? result : null;
        // Private parts are in a file only because they were ticked, but ask again here.
        restoring = (result.parts ?? []).filter(part => part.count > 0 && !part.isPrivate).map(part => part.id);
    }

    spacing: Tokens.padMedium

    Connections {
        function onChosen(path: string) {
            page.path = path;
            page.open("");
        }

        target: page.backup
    }

    // One part of a backup, with a tick in front.
    component Tick: Item {
        id: tick

        property bool checked: false
        property string title
        property string description
        signal changed(bool on)

        width: parent ? parent.width : 0
        height: Math.max(26, tickTexts.implicitHeight)
        activeFocusOnTab: true
        Accessible.role: Accessible.CheckBox
        Accessible.name: title
        Accessible.checked: checked
        Accessible.onPressAction: changed(!checked)
        Keys.onSpacePressed: changed(!checked)

        Rectangle {
            y: 2
            width: 20
            height: 20
            radius: 6
            color: tick.checked ? Tokens.accentFill : Tokens.canvas
            border.color: tick.activeFocus ? Tokens.focus : (tick.checked ? Tokens.accentFill : Tokens.muted)
            border.width: tick.activeFocus ? Tokens.focusWidth : 1

            Icon {
                visible: tick.checked
                anchors.centerIn: parent
                width: 14
                height: 14
                name: "check"
                color: Tokens.onAccent
            }
        }
        Column {
            id: tickTexts

            x: 34
            width: parent.width - x

            Text {
                width: parent.width
                text: tick.title
                color: Tokens.text
                font.pointSize: Tokens.textBody
                font.weight: Font.Medium
            }
            Text {
                visible: text !== ""
                width: parent.width
                text: tick.description
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: tick.changed(!tick.checked)
        }
    }

    Rectangle {
        visible: page.message !== "" && !page.beside
        width: parent.width
        height: Math.max(said.implicitHeight, 34) + 2 * Tokens.padMedium
        radius: Tokens.radiusControl
        color: "transparent"
        border.color: page.failed ? Tokens.error : Tokens.border

        Text {
            id: said

            anchors.verticalCenter: parent.verticalCenter
            x: Tokens.padMedium
            width: parent.width - 2 * x - (saidButtons.width > 0 ? saidButtons.width + Tokens.padMedium : 0)
            text: page.message
            textFormat: Text.PlainText
            color: page.failed ? Tokens.error : Tokens.text
            wrapMode: Text.Wrap
            font.pointSize: Tokens.textBody
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
        Row {
            id: saidButtons

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            spacing: Tokens.padSmall

            TextButton {
                visible: page.safetyCopy !== ""
                text: qsTr("Undo…")
                label: qsTr("Undo the restore: look at the copy made before it")
                onClicked: {
                    page.path = page.safetyCopy;
                    page.open("");
                }
            }
            TextButton {
                visible: page.writtenTo !== ""
                text: qsTr("Show in folder")
                onClicked: page.backup.showInFolder(page.writtenTo)
            }
        }
    }

    // Shown first while a backup is open.
    SectionHeader {
        visible: page.opened !== null
        text: qsTr("Restore")
    }
    Card {
        visible: page.opened !== null
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                visible: page.opened?.locked === true
                title: qsTr("This file is locked")
                description: qsTr("Type the passphrase it was made with.")

                Row {
                    spacing: Tokens.padSmall

                    PassphraseField {
                        id: unlock

                        label: qsTr("Passphrase")
                        onAccepted: page.open(text)
                    }
                    TextButton {
                        text: qsTr("Open")
                        primary: true
                        onClicked: page.open(unlock.text)
                    }
                }
            }
            Text {
                visible: page.opened?.parts !== undefined
                width: parent.width
                text: qsTr("Made %1. Nothing has changed yet. What you tick replaces what is there now; the clipboard history is added to. A copy of the present state is saved first.").arg(page.opened?.created ?? "")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textBody
            }
            Repeater {
                model: page.opened?.parts ?? []

                Column {
                    id: part

                    required property var modelData

                    width: parent.width
                    spacing: 2

                    Tick {
                        enabled: part.modelData.count > 0
                        checked: page.restoring.includes(part.modelData.id)
                        title: part.modelData.title
                        description: [part.modelData.id === "scripts" ? "" : (part.modelData.count === 0 ? qsTr("Nothing changes") : qsTr("Changes: %1").arg(part.modelData.count)), part.modelData.note].filter(text => text !== "").join(". ")
                        onChanged: on => page.restoring = page.toggled(page.restoring, part.modelData.id, on)
                    }
                    Repeater {
                        model: part.modelData.changes

                        Text {
                            required property var modelData

                            x: 34
                            width: part.width - x
                            text: modelData.sign + " " + modelData.text + (modelData.detail !== "" ? ": " + modelData.detail : "")
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: modelData.sign === "−" ? Tokens.error : Tokens.text
                            font.pointSize: Tokens.textHint
                        }
                    }
                    Text {
                        visible: part.modelData.count > part.modelData.changes.length
                        x: 34
                        text: qsTr("and %1 more").arg(part.modelData.count - part.modelData.changes.length)
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                }
            }
            Row {
                spacing: Tokens.padSmall

                TextButton {
                    visible: page.restoring.length > 0
                    text: qsTr("Restore what is ticked")
                    primary: true
                    onClicked: {
                        const result = page.backup.restore(page.restoring);
                        page.opened = null;
                        page.say(result.error ?? qsTr("Restored. What was there before is in %1").arg(result.saved), result.error !== undefined);
                        page.safetyCopy = result.saved ?? "";
                    }
                }
                TextButton {
                    text: qsTr("Cancel")
                    onClicked: {
                        page.opened = null;
                        page.say("");
                    }
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Back up")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Repeater {
                model: page.backup.parts()

                Column {
                    id: choice

                    required property var modelData
                    required property int index

                    width: parent.width
                    spacing: Tokens.padMedium

                    // Before the first private one.
                    Text {
                        visible: choice.modelData.id === "clipboard"
                        width: parent.width
                        topPadding: Tokens.padSmall
                        text: qsTr("Private. Whoever gets the file can read these, unless you lock it. Copied text can hold passwords.")
                        color: Tokens.error
                        wrapMode: Text.WordWrap
                        font.pointSize: Tokens.textHint
                    }
                    Tick {
                        checked: page.ticked.includes(choice.modelData.id)
                        title: choice.modelData.title
                        description: choice.modelData.description
                        onChanged: on => page.ticked = page.toggled(page.ticked, choice.modelData.id, on)
                    }
                }
            }
            SettingRow {
                title: qsTr("Lock it with a passphrase")
                description: page.backup.canEncrypt ? qsTr("Encrypted with AES-256 by GnuPG. Without the passphrase nobody can open it, and there is no way to get it back.") : qsTr("Needs GnuPG, the gpg program, which is not installed.")

                Toggle {
                    enabled: page.backup.canEncrypt
                    opacity: enabled ? 1 : 0.5
                    checked: page.encrypting
                    label: qsTr("Lock it with a passphrase")
                    onToggled: value => page.encrypting = value
                }
            }
            Flow {
                visible: page.encrypting
                x: 34
                width: parent.width - x
                spacing: Tokens.padSmall

                PassphraseField {
                    id: first

                    label: qsTr("Passphrase, 8 characters or more")
                }
                PassphraseField {
                    id: second

                    label: qsTr("The same again")
                }
            }
            Row {
                spacing: Tokens.padSmall

                TextButton {
                    text: qsTr("Save to Downloads")
                    primary: true
                    onClicked: {
                        if (page.encrypting && first.text.length < 8) {
                            page.say(qsTr("The passphrase needs 8 characters or more."), true);
                            page.beside = true;
                            return;
                        }
                        if (page.encrypting && first.text !== second.text) {
                            page.say(qsTr("The two passphrases are not the same."), true);
                            page.beside = true;
                            return;
                        }
                        const result = page.backup.save(page.ticked, page.encrypting ? first.text : "");
                        page.say(result.error ?? qsTr("Saved to %1").arg(result.path), result.error !== undefined);
                        page.writtenTo = result.path ?? "";
                        page.beside = true;
                        if (result.error === undefined) {
                            first.text = "";
                            second.text = "";
                        }
                    }
                }
                TextButton {
                    icon: "folder"
                    text: qsTr("Restore from a file…")
                    onClicked: page.backup.choose()
                }
                TextButton {
                    visible: page.beside && page.writtenTo !== ""
                    text: qsTr("Show in folder")
                    onClicked: page.backup.showInFolder(page.writtenTo)
                }
            }
            Text {
                visible: page.beside && page.message !== ""
                width: parent.width
                text: page.message
                textFormat: Text.PlainText
                color: page.failed ? Tokens.error : Tokens.text
                wrapMode: Text.Wrap
                font.pointSize: Tokens.textBody
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }
    }

    SectionHeader {
        text: qsTr("Back up by itself")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("How often")
                description: qsTr("Everything but the private parts, and not locked. Choose a folder that another program syncs to have it on your other computers too.")

                PickList {
                    title: qsTr("How often")
                    options: [
                        {
                            value: "off",
                            label: qsTr("Off")
                        },
                        {
                            value: "daily",
                            label: qsTr("Daily")
                        },
                        {
                            value: "weekly",
                            label: qsTr("Weekly")
                        },
                        {
                            value: "monthly",
                            label: qsTr("Monthly")
                        }
                    ]
                    current: Preferences.backupEvery
                    onChosen: value => {
                        Preferences.backupEvery = value;
                        soon.restart();
                    }
                }
            }
            FolderRow {
                visible: Preferences.backupEvery !== "off"
                backend: page.backend
                key: "backupFolder"
                path: Preferences.backupFolder
                fallback: qsTr("Documents, Daylayer backups")
            }
            SettingRow {
                visible: Preferences.backupEvery !== "off"
                title: qsTr("Keep the newest")
                description: qsTr("Older ones that this computer made are removed.")

                Stepper {
                    bordered: true
                    value: Preferences.backupKeep
                    from: 1
                    to: 30
                    label: qsTr("Backups to keep")
                    onMoved: value => Preferences.backupKeep = value
                }
            }
            SettingRow {
                visible: Preferences.backupEvery !== "off"
                title: page.backup.status !== "" ? page.backup.status : qsTr("No backup made yet")

                TextButton {
                    text: qsTr("Back up now")
                    onClicked: page.backup.runSchedule(true)
                }
            }
        }
    }
    // Once the setting is in the file, which C++ reads.
    Timer {
        id: soon

        interval: 1500
        onTriggered: page.backup.runSchedule()
    }
}
