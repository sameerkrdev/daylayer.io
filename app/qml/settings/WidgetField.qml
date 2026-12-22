// SPDX-License-Identifier: GPL-3.0-or-later
// One setting of a widget on the desktop, with the control for its type. Texts count when they are
// done (Enter, or leaving the box), so that a weather widget does not ask for half a name.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: root

    required property SettingsBackend backend
    required property string widgetId
    required property var field // {key, name, type, value, hint, options}
    readonly property string type: field?.type ?? ""
    readonly property bool written: ["text", "date", "lines"].includes(type)
    readonly property bool picked: ["note", "card"].includes(type)
    readonly property var items: type === "apps" && field.value !== "" ? field.value.split("\n") : []
    // Reading the apps takes a moment: only when they are needed, and once.
    readonly property var choices: picked || type === "apps" ? backend.desktopWidgets.choicesFor(type) : []
    signal changed(var value)

    function finish(): void {
        if (field && box.text !== field.value)
            changed(box.text);
    }

    spacing: Tokens.padSmall

    SettingRow {
        z: 1 // An open list covers what is below.
        title: root.field?.name ?? ""
        description: root.field?.hint ?? ""

        Loader {
            sourceComponent: ({
                    "switch": toggle,
                    choice: choice,
                    note: picker,
                    card: picker,
                    apps: adder,
                    folder: adder
                })[root.type] ?? null
        }
    }
    TextArea {
        id: box

        visible: root.written
        x: 34
        width: parent.width - x
        height: singleLine ? implicitHeight : 96
        singleLine: root.type !== "lines"
        tabMoves: true
        label: root.field?.name ?? ""
        onAccepted: root.finish()
        onEditingChanged: if (!editing)
            root.finish()
        Component.onCompleted: text = root.written ? root.field.value : ""
        Component.onDestruction: if (root.written && editing)
            root.finish()
    }
    Text {
        visible: root.type === "folder" && root.field.value !== ""
        x: 34
        width: parent.width - x
        text: root.type === "folder" ? root.field.value : ""
        textFormat: Text.PlainText
        color: Tokens.muted
        elide: Text.ElideMiddle
        font.pointSize: Tokens.textHint
    }
    Repeater {
        model: root.items

        SettingRow {
            id: item

            required property string modelData
            readonly property bool folder: modelData.startsWith("folder:")

            icon: folder ? "folder" : "grid"
            title: folder ? modelData.slice(7) : (root.choices.find(choice => choice.value === modelData)?.label ?? modelData.slice(4))

            TextButton {
                icon: "close"
                label: qsTr("Remove %1").arg(item.title)
                onClicked: root.changed(root.items.filter(other => other !== item.modelData).join("\n"))
            }
        }
    }

    Component {
        id: toggle

        Toggle {
            label: root.field.name
            checked: root.field.value === true
            onToggled: value => root.changed(value)
        }
    }
    Component {
        id: choice

        Segmented {
            wrapWidth: root.width * 0.55
            options: root.field.options.map(option => ({
                        value: String(option.value),
                        label: option.label
                    }))
            current: String(root.field.value)
            onChosen: value => root.changed(value)
        }
    }
    Component {
        id: picker

        PickList {
            title: root.field.name
            options: [
                {
                    value: "",
                    label: root.choices.length === 0 ? qsTr("There is none yet") : qsTr("None")
                },
                ...root.choices]
            current: root.field.value
            onChosen: value => root.changed(value)
        }
    }
    Component {
        id: adder

        Row {
            spacing: Tokens.padSmall

            PickList {
                visible: root.type === "apps"
                title: qsTr("Add an app")
                options: [
                    {
                        value: "",
                        label: qsTr("Add an app")
                    },
                    ...root.choices]
                onChosen: value => {
                    if (value !== "" && !root.items.includes(value))
                        root.changed([...root.items, value].join("\n"));
                }
            }
            TextButton {
                icon: "folder"
                text: root.type === "apps" ? qsTr("Add a folder…") : qsTr("Choose…")
                onClicked: root.backend.chooseFolder("widget:" + root.widgetId + ":" + root.field.key)
            }
        }
    }

    Connections {
        target: root.backend

        function onFolderChosen(key: string, path: string): void {
            if (key !== "widget:" + root.widgetId + ":" + root.field.key || path === "")
                return;
            const folder = "folder:" + path;
            if (root.type === "folder")
                root.changed(path);
            else if (!root.items.includes(folder))
                root.changed([...root.items, folder].join("\n"));
        }
    }
}
