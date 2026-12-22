// SPDX-License-Identifier: GPL-3.0-or-later
// The widgets on the desktop: what works for all of them, adding one, and the settings of each.
// Everything but texts and files can also be changed on the desktop, with a right-click.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property DesktopWidgetsBackend desk: backend.desktopWidgets
    readonly property var widgets: desk.widgets
    // Only another list of ids makes the cards anew: they may hold a text that is being typed.
    readonly property string idList: widgets.map(widget => widget.id).join(" ")
    readonly property var ids: idList === "" ? [] : idList.split(" ")
    property string open // The id of the widget whose settings are shown.
    property string said

    // Brings a card into view.
    signal shown(Item item)

    function openWanted(): void {
        const id = desk.takeWanted();
        const at = ids.indexOf(id);
        if (at < 0)
            return;
        open = id;
        shown(cards.itemAt(at));
    }

    spacing: Tokens.padMedium
    Component.onCompleted: openWanted()

    Connections {
        target: page.desk

        function onSettingsWanted() {
            page.openWanted();
        }
    }

    Card {
        visible: page.desk.missing !== ""
        width: parent.width

        SettingRow {
            icon: "info"
            title: qsTr("Nothing is on the desktop yet")
            description: page.desk.missing

            TextButton {
                visible: page.desk.canSetUp
                primary: true
                text: qsTr("Set it up")
                label: qsTr("Turn on Daylayer's GNOME extension")
                onClicked: page.said = page.desk.setUp()
            }
        }
    }
    OtherExtension {
        width: parent.width
        widgets: page.desk
    }
    Card {
        visible: page.said !== ""
        width: parent.width

        SettingRow {
            icon: "info"
            title: page.said
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "mouse"
                title: qsTr("Edit on the desktop")
                description: qsTr("Shows the widgets above your windows, with a gallery to drag new ones from. Escape ends it.")

                TextButton {
                    primary: true
                    text: qsTr("Edit widgets")
                    onClicked: page.said = page.desk.show("edit")
                }
            }
            SettingRow {
                icon: "layers"
                title: qsTr("Lock the widgets")
                description: qsTr("They cannot be moved, resized or removed by accident. You can still use them.")

                Toggle {
                    label: qsTr("Lock the widgets")
                    checked: Preferences.desktopWidgetsLocked
                    onToggled: value => Preferences.desktopWidgetsLocked = value
                }
            }
            SettingRow {
                icon: "image"
                title: qsTr("Hide all widgets")
                description: qsTr("They keep their places and texts.")

                Toggle {
                    label: qsTr("Hide all widgets")
                    checked: Preferences.desktopWidgetsHidden
                    onToggled: value => Preferences.desktopWidgetsHidden = value
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Add a widget")
    }
    Card {
        width: parent.width

        Flow {
            width: parent.width
            spacing: Tokens.padSmall

            Repeater {
                model: page.desk.kinds

                TextButton {
                    id: kind

                    required property var modelData

                    icon: modelData.icon
                    text: modelData.name
                    label: qsTr("Add %1: %2").arg(modelData.name).arg(modelData.description)
                    onClicked: {
                        const problem = page.desk.add(modelData.kind);
                        page.said = problem !== "" ? problem : "";
                        if (problem === "")
                            page.open = page.ids[page.ids.length - 1] ?? "";
                    }
                }
            }
        }
    }

    SectionHeader {
        visible: page.ids.length > 0
        text: qsTr("Your widgets")
    }
    Repeater {
        id: cards

        model: page.ids

        Card {
            id: card

            required property string modelData
            readonly property var widget: page.widgets.find(widget => widget.id === modelData) ?? ({
                    name: "",
                    title: "",
                    icon: "",
                    fields: []
                })
            readonly property bool opened: page.open === modelData

            width: page.width
            z: opened ? 1 : 0 // Its open list covers the cards below.

            Column {
                width: parent.width
                spacing: Tokens.padMedium

                SettingRow {
                    icon: card.widget.icon
                    title: card.widget.name
                    description: card.widget.title

                    Row {
                        spacing: Tokens.padSmall

                        TextButton {
                            visible: card.widget.fields.length > 0
                            text: card.opened ? qsTr("Close") : qsTr("Settings")
                            label: qsTr("Settings of %1").arg(card.widget.name)
                            onClicked: page.open = card.opened ? "" : card.modelData
                        }
                        TextButton {
                            icon: "trash"
                            label: qsTr("Remove %1").arg(card.widget.name)
                            onClicked: page.said = page.desk.remove(card.modelData)
                        }
                    }
                }
                Repeater {
                    model: card.opened ? card.widget.fields.length : 0

                    WidgetField {
                        required property int index

                        width: parent.width
                        z: 100 - index // An open list covers the fields below.
                        backend: page.backend
                        widgetId: card.modelData
                        field: card.widget.fields[index] ?? null
                        onChanged: value => page.said = page.desk.change(card.modelData, field.key, value)
                    }
                }
            }
        }
    }
}
