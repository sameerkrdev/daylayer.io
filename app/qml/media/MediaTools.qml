// SPDX-License-Identifier: GPL-3.0-or-later
// The media app's tools: the list of them on the left; the files, options and results of the
// chosen one on the right. Files can be dropped anywhere on it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: root

    required property MediaBackend backend
    readonly property var tool: catalog.all[backend.tool] ?? catalog.all["compress"]
    readonly property bool byLink: backend.tool === "download"
    property var values: ({}) // What the user chose, by tool and option.
    property string message: ""

    function valueOf(option: var): var {
        return values[backend.tool + "/" + option.key] ?? option.start;
    }
    function setValue(option: var, value: var): void {
        values = Object.assign({}, values, {
            [backend.tool + "/" + option.key]: value
        });
    }
    function start(): void {
        const options = {};
        for (const option of tool.options)
            options[option.key] = valueOf(option);
        message = backend.start(options);
    }

    ToolCatalog {
        id: catalog
    }
    Connections {
        function onPageChanged() {
            root.message = "";
        }

        target: root.backend
    }

    Rectangle {
        id: side

        width: 220
        height: parent.height
        color: Tokens.side

        Flickable {
            anchors.fill: parent
            contentHeight: tools.implicitHeight + 2 * Tokens.padMedium
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: tools

                x: Tokens.padSmall
                y: Tokens.padMedium
                width: parent.width - 2 * x
                spacing: Tokens.padMedium
                Accessible.role: Accessible.PageTabList
                Accessible.name: qsTr("Tools")

                Repeater {
                    model: catalog.groups

                    Column {
                        id: group

                        required property var modelData

                        width: tools.width
                        spacing: 2

                        SectionHeader {
                            x: 6
                            text: group.modelData.name
                        }
                        Repeater {
                            model: group.modelData.ids

                            NavItem {
                                required property string modelData

                                icon: catalog.all[modelData].icon
                                tint: catalog.all[modelData].tint
                                label: catalog.all[modelData].name
                                current: root.backend.tool === modelData
                                onSelected: root.backend.tool = modelData
                            }
                        }
                    }
                }
            }
        }
    }

    Flickable {
        id: body

        x: side.width
        width: parent.width - x
        height: parent.height
        contentHeight: page.implicitHeight + 2 * Tokens.padLarge
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: page

            x: Math.max(Tokens.padLarge, (body.width - width) / 2)
            y: Tokens.padLarge
            width: Math.min(760, body.width - 2 * Tokens.padLarge)
            spacing: Tokens.padLarge

            Column {
                width: parent.width
                spacing: Tokens.space

                Text {
                    text: root.tool.name
                    color: Tokens.text
                    font.pointSize: Tokens.textTitle
                    font.weight: Font.DemiBold
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
                Text {
                    width: parent.width
                    text: root.tool.about
                    wrapMode: Text.Wrap
                    color: Tokens.muted
                    font.pointSize: Tokens.textBody
                }
                Text {
                    visible: root.backend.missing !== ""
                    width: parent.width
                    text: qsTr("Not installed on this computer: %1").arg(root.backend.missing)
                    wrapMode: Text.Wrap
                    color: Tokens.error
                    font.pointSize: Tokens.textBody
                }
            }

            // The files.
            Rectangle {
                visible: !root.byLink
                width: parent.width
                height: Math.max(130, fileList.implicitHeight + 2 * Tokens.padMedium)
                radius: Tokens.radiusCard
                color: drops.containsDrag ? Tokens.selected : Tokens.surface
                border.color: drops.containsDrag ? Tokens.focus : Tokens.border

                Column {
                    id: fileList

                    x: Tokens.padMedium
                    width: parent.width - 2 * x
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Tokens.padSmall

                    Repeater {
                        model: root.backend.files

                        Item {
                            id: file

                            required property var modelData
                            required property int index

                            width: fileList.width
                            height: 32

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - about.width - removal.width - 2 * Tokens.padMedium
                                text: file.modelData.name
                                textFormat: Text.PlainText
                                elide: Text.ElideMiddle
                                color: Tokens.text
                                font.pointSize: Tokens.textBody
                            }
                            Text {
                                id: about

                                anchors.right: removal.left
                                anchors.rightMargin: Tokens.padSmall
                                anchors.verticalCenter: parent.verticalCenter
                                text: file.modelData.details
                                color: Tokens.muted
                                font.pointSize: Tokens.textHint
                            }
                            IconButton {
                                id: removal

                                anchors.right: parent.right
                                icon: "close"
                                label: qsTr("Take %1 off the list").arg(file.modelData.name)
                                onActivated: root.backend.removeFile(file.index)
                            }
                        }
                    }
                    Text {
                        visible: root.backend.files.length === 0
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Drop files here. They stay on this computer.")
                        wrapMode: Text.Wrap
                        color: Tokens.muted
                        font.pointSize: Tokens.textBody
                    }
                    TextButton {
                        anchors.horizontalCenter: parent.horizontalCenter
                        icon: "plus"
                        text: root.backend.files.length === 0 ? qsTr("Choose files") : qsTr("Add more")
                        onClicked: root.backend.chooseFiles()
                    }
                }
            }

            DownloadPage {
                visible: root.byLink
                width: parent.width
                backend: root.backend
            }

            // The options.
            Repeater {
                model: root.tool.options

                Column {
                    id: option

                    required property var modelData
                    readonly property var value: root.valueOf(modelData)

                    width: page.width
                    spacing: Tokens.space

                    SectionHeader {
                        text: option.modelData.label
                    }
                    Segmented {
                        visible: option.modelData.choices !== undefined
                        wrapWidth: page.width
                        options: option.modelData.choices ?? []
                        current: String(option.value)
                        onChosen: value => root.setValue(option.modelData, value)
                    }
                    Toggle {
                        visible: typeof option.modelData.start === "boolean"
                        label: option.modelData.label
                        checked: option.value === true
                        onToggled: value => root.setValue(option.modelData, value)
                    }
                    TextArea {
                        visible: typeof option.modelData.start === "string" && option.modelData.choices === undefined
                        width: 200
                        singleLine: true
                        label: option.modelData.label
                        onEdited: text => root.setValue(option.modelData, text)
                        onAccepted: root.start()
                        Component.onCompleted: text = visible ? String(option.value) : ""
                    }
                }
            }

            TextButton {
                visible: !root.byLink
                primary: true
                enabled: root.backend.missing === "" && root.backend.files.length > 0
                text: root.tool.action
                onClicked: root.start()
            }
            Text {
                visible: root.message !== ""
                width: parent.width
                text: root.message
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Tokens.error
                font.pointSize: Tokens.textBody
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
            JobList {
                width: parent.width
                backend: root.backend
            }
        }
    }
    DropArea {
        id: drops

        anchors.fill: parent
        onEntered: drag => drag.accepted = drag.hasUrls && !root.byLink
        onDropped: drop => root.backend.addFiles(drop.urls)
    }
}
