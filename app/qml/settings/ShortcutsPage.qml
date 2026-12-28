// SPDX-License-Identifier: GPL-3.0-or-later
// The alias, the keys and a box to tick for everything the palette has, in groups that open: the
// apps, then each feature, whose box turns it on and off. While something is searched for or
// filtered (ShortcutsFilter), only what fits shows, open.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    property string query
    property string show: "all"
    property string feature
    property string open // The group that is open.
    readonly property bool filtered: query.trim() !== "" || show !== "all" || feature !== ""
    property int changes: 0
    signal opened(string page)

    spacing: Tokens.padMedium

    SuggestedKeys {
        visible: suggestions.length > 0 && !page.filtered
        width: parent.width
        backend: page.backend
    }
    Text {
        visible: page.filtered && found.commands.length === 0
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        topPadding: 3 * Tokens.padLarge
        text: qsTr("No commands match")
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }
    CommandTable {
        id: found

        visible: page.filtered && commands.length > 0
        width: parent.width
        backend: page.backend
        commands: page.filtered && page.changes >= 0 ? page.backend.shortcutCommands(page.query, page.feature, page.show) : []
        onChanged: page.changes++
    }
    Repeater {
        model: page.filtered ? [] : [
            {
                id: "installed",
                name: qsTr("Applications"),
                icon: "grid",
                tint: "#5E5CE6"
            },
            ...[...ExtensionCatalog.all].sort((a, b) => a.name.localeCompare(b.name))]

        Column {
            id: group

            required property var modelData
            readonly property bool isOpen: page.open === modelData.id
            readonly property var commands: isOpen && page.changes >= 0 ? (modelData.id === "installed" ? page.backend.installedApps() : page.backend.commandsOf(modelData.id)) : []

            width: page.width
            spacing: Tokens.space

            Rectangle {
                width: parent.width
                height: 48
                radius: Tokens.radiusCard
                color: groupMouse.containsMouse ? Tokens.elevated : Tokens.surface
                border.color: activeFocus ? Tokens.focus : "transparent"
                border.width: activeFocus ? Tokens.focusWidth : 0
                activeFocusOnTab: true
                Accessible.role: Accessible.Button
                Accessible.name: group.modelData.name
                Accessible.onPressAction: groupMouse.flip()
                Keys.onSpacePressed: groupMouse.flip()
                Keys.onReturnPressed: groupMouse.flip()

                MouseArea {
                    id: groupMouse

                    function flip(): void {
                        page.open = group.isOpen ? "" : group.modelData.id;
                    }

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: flip()
                }
                Row {
                    x: Tokens.padLarge
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Tokens.padSmall

                    IconTile {
                        anchors.verticalCenter: parent.verticalCenter
                        icon: group.modelData.icon
                        tint: group.modelData.tint
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: group.modelData.name
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                        font.weight: Font.Medium
                    }
                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 12
                        height: 12
                        rotation: group.isOpen ? 90 : 0
                        name: "chevron"
                        color: Tokens.muted
                    }
                }
                CheckBox {
                    visible: group.modelData.setting !== undefined
                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padLarge
                    anchors.verticalCenter: parent.verticalCenter
                    checked: visible && Preferences[group.modelData.setting]
                    label: qsTr("Turn on %1").arg(group.modelData.name)
                    onToggled: value => {
                        Preferences[group.modelData.setting] = value;
                        DesktopExtras.changed();
                        later.restart();
                    }
                }
            }
            CommandTable {
                visible: group.isOpen && group.commands.length > 0
                width: parent.width
                backend: page.backend
                titled: true
                commands: group.commands
                onChanged: page.changes++
            }
            Card {
                visible: group.isOpen && group.commands.length === 0
                width: parent.width

                SettingRow {
                    readonly property bool off: group.modelData.setting !== undefined && !Preferences[group.modelData.setting]

                    title: off ? qsTr("%1 is off").arg(group.modelData.name) : qsTr("It has no commands of its own")
                    description: off ? qsTr("Tick its box to use it. Its commands show here then.") : ""

                    TextButton {
                        text: qsTr("Open its page")
                        onClicked: page.opened(group.modelData.id)
                    }
                }
            }
        }
    }
    Timer {
        id: later

        interval: 1200 // The palette lists its commands a moment later.
        onTriggered: page.changes++
    }
}
