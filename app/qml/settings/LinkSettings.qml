// SPDX-License-Identifier: GPL-3.0-or-later
// Quick links' settings, and the user's own links with their alias and hotkey.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property var launcher: backend.launcher
    readonly property bool active: Window.active
    readonly property bool on: Preferences.linksEnabled
    property var links: []

    function refresh(): void {
        links = on ? backend.palette.commands("", 100000, true).filter(command => command.id.startsWith("link:")) : [];
    }
    function change(id: string, action: string): void {
        launcher.changeLinkAs(id, action);
        later.restart();
    }

    spacing: Tokens.padMedium
    Component.onCompleted: refresh()
    onOnChanged: later.restart() // The palette lists them a moment later.
    onActiveChanged: refresh() // After the form, which is a window of its own.

    Timer {
        id: later

        interval: 1200
        onTriggered: page.refresh()
    }
    Component {
        id: linkActions

        Row {
            id: actions

            property string commandId
            property bool sure: false

            spacing: Tokens.padSmall

            TextButton {
                text: qsTr("Edit")
                onClicked: page.change(actions.commandId, "edit")
            }
            TextButton {
                text: qsTr("Duplicate")
                onClicked: page.change(actions.commandId, "duplicate")
            }
            TextButton {
                text: qsTr("Copy the link")
                onClicked: page.change(actions.commandId, "copy")
            }
            TextButton {
                text: actions.sure ? qsTr("Press again to delete") : qsTr("Delete")
                onClicked: {
                    if (actions.sure)
                        page.change(actions.commandId, "delete");
                    actions.sure = !actions.sure;
                }
            }
        }
    }

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            LinkPreviewsRow {}
            SettingRow {
                title: qsTr("Pass selected text as argument")
                description: qsTr("A link with one blank opens with the text you have selected, or copied where the selection cannot be read. Otherwise you type it.")

                Toggle {
                    checked: Preferences.linkSelection
                    label: qsTr("Pass selected text as argument")
                    onToggled: value => Preferences.linkSelection = value
                }
            }
        }
    }
    Item {
        visible: page.on
        width: parent.width
        height: Math.max(heading.implicitHeight, newLink.height)

        SectionHeader {
            id: heading

            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Your quick links")
        }
        TextButton {
            id: newLink

            anchors.right: parent.right
            icon: "plus"
            text: qsTr("New quick link")
            onClicked: page.launcher.newLink()
        }
    }
    Text {
        visible: page.on && page.links.length === 0
        text: qsTr("None yet.")
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }
    CommandTable {
        visible: page.links.length > 0
        width: parent.width
        backend: page.backend
        commands: page.links
        options: page.links.reduce((all, link) => Object.assign(all, {
                [link.id]: linkActions
            }), {})
        onChanged: page.refresh()
    }
}
