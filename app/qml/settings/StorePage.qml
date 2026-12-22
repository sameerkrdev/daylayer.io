// SPDX-License-Identifier: GPL-3.0-or-later
// The settings of the feature "Extension store": the store itself, what is installed, and the
// folders that the user develops in. The list is downloaded when this page opens while the feature
// is on, never otherwise (ADR 0010).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property ExtensionStore store
    required property Extensions extensions
    property string show: "all"
    property string problem: ""
    // The one that shows everything. Kept here: the rows are made anew when something changes.
    property string opened: ""
    readonly property bool on: Preferences.extensionsEnabled
    readonly property int updates: store.entries.filter(entry => entry.update).length
    readonly property var found: store.entries.filter(entry => {
        if (page.show === "installed" ? entry.installed === "" : page.show === "updates" ? !entry.update : (entry.withdrawn !== "" && entry.installed === ""))
            return false;
        const text = [entry.name, entry.description, entry.author].concat(entry.commands.map(command => command.title)).join(" ").toLowerCase();
        return search.text.toLowerCase().split(/\s+/).every(word => text.includes(word));
    })

    spacing: Tokens.padMedium
    // A moment later: C++ reads the switch from the file that QML writes.
    onOnChanged: opening.restart()
    Component.onCompleted: opening.restart()

    Timer {
        id: opening

        interval: 400
        onTriggered: if (page.on)
            page.store.open()
    }
    Connections {
        function onFailed(message) {
            page.problem = message;
        }

        target: page.extensions
    }

    Text {
        visible: page.problem !== "" || page.store.problem !== ""
        width: parent.width
        text: page.problem || page.store.problem
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Tokens.error
        font.pointSize: Tokens.textBody
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
    MissingProgram {
        width: parent.width
        program: "bwrap"
        purpose: qsTr("Extensions run in its sandbox. Without it they do not start, unless you let one run with your rights.")
    }

    SectionHeader {
        text: qsTr("Store")
    }
    Card {
        visible: !page.store.exists
        width: parent.width

        SettingRow {
            icon: "info"
            title: qsTr("The store is not open yet")
            description: qsTr("Nothing is downloaded. You can write an extension of your own and load its folder below.")
        }
    }
    Row {
        visible: page.store.exists && page.on
        spacing: Tokens.padSmall

        TextArea {
            id: search

            singleLine: true
            label: qsTr("Search extensions")
        }
        Segmented {
            current: page.show
            options: [
                {
                    value: "all",
                    label: qsTr("All")
                },
                {
                    value: "installed",
                    label: qsTr("Installed")
                },
                {
                    value: "updates",
                    label: page.updates > 0 ? qsTr("Updates (%1)").arg(page.updates) : qsTr("Updates")
                }
            ]
            onChosen: value => page.show = value
        }
    }
    Text {
        visible: page.store.exists && page.on && page.found.length === 0
        width: parent.width
        text: page.store.loading ? qsTr("Loading the list from %1…").arg(page.store.address) : qsTr("Nothing here.")
        color: Tokens.muted
        wrapMode: Text.Wrap
        font.pointSize: Tokens.textBody
    }
    Repeater {
        model: page.on ? page.found : []

        StoreEntry {
            required property var modelData

            entry: modelData
            store: page.store
            open: page.opened === "store " + modelData.id
            onOpening: open => page.opened = open ? "store " + modelData.id : ""
        }
    }

    SectionHeader {
        text: qsTr("On this computer")
    }
    Card {
        visible: page.extensions.installed.length === 0
        width: parent.width

        SettingRow {
            icon: "grid"
            title: qsTr("No extensions yet")
            description: qsTr("Those you install or load from a folder are listed here, with their settings.")
        }
    }
    Repeater {
        model: page.extensions.installed

        InstalledExtension {
            required property var modelData

            entry: modelData
            extensions: page.extensions
            open: page.opened === modelData.folder
            onOpening: open => page.opened = open ? modelData.folder : ""
        }
    }

    SectionHeader {
        text: qsTr("Write your own")
    }
    Card {
        width: parent.width

        SettingRow {
            icon: "code"
            title: qsTr("Load a folder while developing")
            description: qsTr("A folder with a daylayer.json. It stays where it is, and is read again when a file in it changes. Start one with: daylayer extension new my-extension")

            TextButton {
                icon: "folder"
                text: qsTr("Load a folder…")
                onClicked: page.extensions.addFolder()
            }
        }
    }
}
