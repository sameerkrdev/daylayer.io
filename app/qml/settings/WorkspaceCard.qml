// SPDX-License-Identifier: GPL-3.0-or-later
// One workspace: a picture of its places, its apps, its keys and "Open". "Edit" shows its windows,
// what each opens and where it goes; one that is taken out can be added back until it is saved.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property var workspace // One of backend.tiling.workspaces.
    required property SettingsBackend backend
    property bool editing: false
    property bool deleting: false
    property var windows: [] // While it is edited; `gone` marks those taken out.
    property var typed: ({}) // What each opens, by its place in `windows`, as it is typed.
    property string others
    property string message
    readonly property var screenNames: [...new Set(workspace.windows.map(window => window.screen))]

    function edit(): void {
        windows = workspace.windows;
        typed = {};
        others = workspace.others;
        editing = true;
    }
    function change(index: int, changes: var): void {
        windows = windows.map((window, at) => at === index ? Object.assign({}, window, changes) : window);
    }
    function save(): void {
        message = backend.tiling.changeWorkspace(workspace.name, windows.map((window, at) => Object.assign({}, window, {
                argument: typed[at] ?? window.argument
            })).filter(window => !window.gone), others);
        editing = message !== "";
    }

    Column {
        width: parent.width
        spacing: Tokens.padMedium

        Item {
            width: parent.width
            height: 90

            ZonePicture {
                id: picture

                width: 160
                height: 90
                // Screens side by side.
                zones: card.workspace.windows.map(window => Object.assign({}, window, {
                        x: (card.screenNames.indexOf(window.screen) + window.x) / card.screenNames.length,
                        width: window.width / card.screenNames.length
                    }))
                icons: card.workspace.windows.map(window => window.icon)
                label: qsTr("Where the windows of %1 go").arg(card.workspace.name)
            }
            Column {
                anchors.left: picture.right
                anchors.leftMargin: Tokens.padLarge
                anchors.right: buttons.left
                anchors.rightMargin: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                spacing: Tokens.space

                Text {
                    width: parent.width
                    text: card.workspace.name
                    textFormat: Text.PlainText
                    color: Tokens.text
                    elide: Text.ElideRight
                    font.pointSize: 14
                    font.weight: Font.DemiBold
                }
                Text {
                    width: parent.width
                    text: qsTr("%1 windows, %2 screens").arg(card.workspace.windows.length).arg(card.screenNames.length) + (card.workspace.keys !== "" ? "  ·  " + card.workspace.keys : "")
                    color: Tokens.muted
                    elide: Text.ElideRight
                    font.pointSize: Tokens.textHint
                }
            }
            Row {
                id: buttons

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Tokens.padSmall

                TextButton {
                    visible: !card.editing
                    text: qsTr("Edit")
                    label: qsTr("Edit %1").arg(card.workspace.name)
                    onClicked: card.edit()
                }
                IconButton {
                    visible: !card.editing
                    icon: "trash"
                    label: qsTr("Delete %1").arg(card.workspace.name)
                    onActivated: card.deleting = true
                }
                TextButton {
                    primary: true
                    text: qsTr("Open")
                    label: qsTr("Open %1").arg(card.workspace.name)
                    onClicked: card.message = card.backend.tiling.openWorkspace(card.workspace.name)
                }
            }
        }
        Item {
            visible: card.deleting
            width: parent.width
            height: 30

            Text {
                anchors.left: parent.left
                anchors.right: sure.left
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Delete “%1”? Windows stay where they are.").arg(card.workspace.name)
                textFormat: Text.PlainText
                color: Tokens.text
                elide: Text.ElideRight
                font.pointSize: Tokens.textBody
            }
            Row {
                id: sure

                anchors.right: parent.right
                spacing: Tokens.padSmall

                TextButton {
                    text: qsTr("Keep it")
                    onClicked: card.deleting = false
                }
                TextButton {
                    text: qsTr("Delete")
                    onClicked: card.message = card.backend.tiling.deleteWorkspace(card.workspace.name)
                }
            }
        }
        Text {
            visible: card.message !== ""
            width: parent.width
            text: card.message
            color: Tokens.error
            wrapMode: Text.Wrap
            font.pointSize: Tokens.textHint
        }

        Repeater {
            model: card.editing ? card.windows : []

            Item {
                id: row

                required property var modelData
                required property int index
                readonly property bool gone: modelData.gone === true

                width: parent?.width ?? 0
                height: 48

                Row {
                    id: app

                    anchors.verticalCenter: parent.verticalCenter
                    width: 190
                    opacity: row.gone ? 0.45 : 1
                    spacing: Tokens.padSmall

                    Image {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 24
                        height: 24
                        sourceSize: Qt.size(48, 48)
                        source: row.modelData.icon !== "" ? "image://app-icon/" + encodeURI(row.modelData.icon).replace(/#/g, "%23") : ""
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 104
                        text: row.modelData.name
                        textFormat: Text.PlainText
                        color: Tokens.text
                        elide: Text.ElideRight
                        font.pointSize: Tokens.textBody
                    }
                    ZonePicture {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 32
                        height: 20
                        zones: [row.modelData]
                        chosen: 0
                        label: qsTr("Its place")
                    }
                }
                TextArea {
                    anchors.left: app.right
                    anchors.leftMargin: Tokens.padSmall
                    anchors.right: desktop.left
                    anchors.rightMargin: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    height: 36
                    enabled: !row.gone
                    singleLine: true
                    tabMoves: true
                    label: qsTr("Opens: a link, a file or a folder")
                    text: card.typed[row.index] ?? row.modelData.argument
                    // Kept without making the row again, which would end the typing.
                    onEdited: text => card.typed[row.index] = text
                }
                Stepper {
                    id: desktop

                    anchors.right: out.left
                    anchors.rightMargin: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    enabled: !row.gone
                    bordered: true
                    boxWidth: 84
                    value: row.modelData.desktop
                    from: 0
                    to: 36
                    suffix: ""
                    label: qsTr("GNOME desktop, 0 for the one you are on")
                    onMoved: value => card.change(row.index, {
                            desktop: value
                        })
                }
                TextButton {
                    id: out

                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.gone ? qsTr("Add back") : qsTr("Remove")
                    label: row.gone ? qsTr("Add %1 back").arg(row.modelData.name) : qsTr("Remove %1").arg(row.modelData.name)
                    onClicked: card.change(row.index, {
                        gone: !row.gone
                    })
                }
            }
        }
        SettingRow {
            visible: card.editing
            icon: "layers"
            title: qsTr("Other windows")
            description: qsTr("On the same desktop, when it opens.")

            Segmented {
                options: [
                    {
                        value: "",
                        label: qsTr("Stay")
                    },
                    {
                        value: "minimize",
                        label: qsTr("Minimise")
                    },
                    {
                        value: "close",
                        label: qsTr("Close")
                    }
                ]
                current: card.others
                onChosen: value => card.others = value
            }
        }
        Item {
            visible: card.editing
            width: parent.width
            height: 30

            Text {
                anchors.left: parent.left
                anchors.right: done.left
                anchors.rightMargin: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Links, folders and window places are saved on this computer only. The number is the GNOME desktop; 0 is the one you are on.")
                color: Tokens.muted
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                font.pointSize: Tokens.textHint
            }
            Row {
                id: done

                anchors.right: parent.right
                spacing: Tokens.padSmall

                TextButton {
                    text: qsTr("Cancel")
                    onClicked: {
                        card.editing = false;
                        card.message = "";
                    }
                }
                TextButton {
                    primary: true
                    text: qsTr("Save")
                    onClicked: card.save()
                }
            }
        }
    }
}
