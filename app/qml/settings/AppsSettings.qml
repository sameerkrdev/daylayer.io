// SPDX-License-Identifier: GPL-3.0-or-later
// The Apps feature's settings: what an app's hotkey does, apps that are asked to close when they
// are not used, more folders to look for apps in, and every app with its alias and hotkey.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property var apps: DesktopExtras.apps()
    // "Slack = 10" as {name, minutes}; "" for the usual time.
    readonly property var quits: Preferences.autoQuitApps.split("\n").filter(line => line.trim() !== "").map(line => ({
                name: line.split("=")[0].trim(),
                minutes: line.includes("=") ? line.split("=")[1].trim() : ""
            }))
    property var all: backend.installedApps()

    function setQuits(rules: var): void {
        Preferences.autoQuitApps = rules.map(rule => rule.minutes === "" ? rule.name : rule.name + " = " + rule.minutes).join("\n");
        DesktopExtras.changed();
    }
    function times(own: string): var {
        const minutes = [1, 3, 5, 10, 15, 30, 60];
        if (own !== "" && !minutes.includes(Number(own)))
            minutes.push(Number(own));
        return minutes.sort((a, b) => a - b).map(count => ({
                    value: String(count),
                    label: count === 1 ? qsTr("1 minute") : qsTr("%1 minutes").arg(count)
                }));
    }

    spacing: Tokens.padMedium

    SectionHeader {
        text: qsTr("Hotkeys")
    }
    Card {
        width: parent.width

        SettingRow {
            title: qsTr("An app's hotkey also hides it")
            description: qsTr("Pressed while the app is in front already, its hotkey hides the app's windows. Needs Daylayer's GNOME extension.")

            Toggle {
                checked: Preferences.appKeysHide
                label: qsTr("An app's hotkey also hides it")
                onToggled: value => Preferences.appKeysHide = value
            }
        }
    }
    SectionHeader {
        text: qsTr("Auto quit")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Quit unused apps")
                description: qsTr("They are asked to close, as with their close button, after a time without the keyboard. Never while they play or record sound, or while a window asks something or shows unsaved work in its title. Needs Daylayer's GNOME extension.")

                PickList {
                    title: qsTr("Quit unused apps")
                    icon: "plus"
                    options: page.apps.filter(app => !page.quits.some(rule => rule.name.toLowerCase() === app.value.toLowerCase()))
                    text: qsTr("Add an app")
                    onChosen: value => page.setQuits(page.quits.concat([
                            {
                                name: value,
                                minutes: ""
                            }
                        ]))
                }
            }
            Repeater {
                model: page.quits

                Item {
                    id: rule

                    required property var modelData
                    required property int index
                    readonly property var app: page.apps.find(app => app.value.toLowerCase() === modelData.name.toLowerCase()) ?? null

                    width: parent.width
                    height: 34

                    PaletteIcon {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 22
                        height: 22
                        source: rule.app?.icon ?? "icon:grid"
                    }
                    Text {
                        x: 22 + Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        width: controls.x - x - Tokens.padSmall
                        text: rule.modelData.name
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                    }
                    Row {
                        id: controls

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Tokens.padSmall

                        PickList {
                            title: qsTr("Quit %1 after").arg(rule.modelData.name)
                            options: [
                                {
                                    value: "",
                                    label: qsTr("Usual time")
                                }
                            ].concat(page.times(rule.modelData.minutes))
                            current: rule.modelData.minutes
                            onChosen: value => page.setQuits(page.quits.map((one, at) => at !== rule.index ? one : ({
                                            name: one.name,
                                            minutes: value
                                        })))
                        }
                        IconButton {
                            anchors.verticalCenter: parent.verticalCenter
                            icon: "minus"
                            label: qsTr("Remove %1").arg(rule.modelData.name)
                            onActivated: page.setQuits(page.quits.filter((one, at) => at !== rule.index))
                        }
                    }
                }
            }
            SettingRow {
                title: qsTr("Usual time")
                description: qsTr("Without use, for the apps above that have no time of their own.")

                PickList {
                    title: qsTr("Usual time")
                    options: page.times(String(Preferences.autoQuitMinutes))
                    current: String(Preferences.autoQuitMinutes)
                    onChosen: value => {
                        Preferences.autoQuitMinutes = Number(value);
                        DesktopExtras.changed();
                    }
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Where to look")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Also look for apps in")
                description: qsTr("Daylayer finds the .desktop files and AppImages in these folders. The usual places, Flatpak and Snap are there already.")
            }
            LineList {
                width: parent.width
                backend: page.backend
                label: qsTr("Also look for apps in")
                text: Preferences.appsAlsoIn
                onEdited: text => Preferences.appsAlsoIn = text
            }
        }
    }
    SectionHeader {
        text: qsTr("All apps")
    }
    TextArea {
        id: filter

        width: parent.width
        singleLine: true
        tabMoves: true
        label: qsTr("Search apps")
    }
    CommandTable {
        width: parent.width
        backend: page.backend
        titled: true
        most: 8
        commands: page.all.filter(app => app.title.toLowerCase().includes(filter.text.trim().toLowerCase()))
        onChanged: page.all = page.backend.installedApps()
    }
}
