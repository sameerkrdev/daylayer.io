// SPDX-License-Identifier: GPL-3.0-or-later
// What is set for one chat, at the right of the chat window: its name, the model, the preset, how
// it answers, its project and the tools it may use (AI-092, AI-134, AI-192).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: panel

    required property AiBackend backend
    property string chatId
    property var chat: ({}) // As AiBackend.chat() gives it.
    readonly property bool picking: picker.visible
    signal closed
    signal aboveChosen(bool above)

    function closePicker(): void {
        picker.visible = false;
    }

    // A name above what is chosen for it.
    component Field: Column {
        default property alias control: place.data
        property alias title: name.text

        width: parent?.width ?? 0
        spacing: Tokens.space

        Text {
            id: name

            width: parent.width
            color: Tokens.muted
            font.pointSize: Tokens.textHint
            font.weight: Font.Medium
        }
        Item {
            id: place

            width: parent.width
            height: childrenRect.height
        }
    }

    color: Tokens.side
    onVisibleChanged: if (!visible)
        closePicker()
    onChatIdChanged: closePicker()

    Rectangle {
        width: 1
        height: parent.height
        color: Tokens.border
    }
    Text {
        id: heading

        x: Tokens.padLarge
        height: 52
        verticalAlignment: Text.AlignVCenter
        text: qsTr("Chat settings")
        color: Tokens.text
        font.pointSize: Tokens.textBody
        font.weight: Font.DemiBold
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }
    IconButton {
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padMedium
        anchors.verticalCenter: heading.verticalCenter
        icon: "close"
        label: qsTr("Close the chat settings (Ctrl+.)")
        onActivated: panel.closed()
    }
    Flickable {
        x: Tokens.padLarge
        y: heading.height
        width: parent.width - 2 * x
        height: parent.height - y
        contentHeight: fields.height + Tokens.padLarge
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        Column {
            id: fields

            width: parent.width
            spacing: Tokens.padLarge

            Field {
                visible: panel.chat.started === true
                title: qsTr("Title")

                TextArea {
                    width: parent.width
                    singleLine: true
                    tabMoves: true
                    label: qsTr("The chat's name")
                    text: panel.chat.title ?? ""
                    onAccepted: panel.backend.rename(panel.chatId, text)
                    onEditingChanged: if (!editing && text.trim() !== "" && text !== panel.chat.title)
                        panel.backend.rename(panel.chatId, text)
                }
            }
            Field {
                title: qsTr("Model")

                TextButton {
                    width: parent.width
                    enabled: !panel.chat.locked
                    opens: true
                    text: panel.chat.modelLabel || qsTr("Choose a model")
                    label: panel.chat.locked ? qsTr("The preset answers with this model only") : qsTr("The model that answers: %1").arg(text)
                    onClicked: picker.visible = !picker.visible
                }
            }
            Field {
                visible: panel.backend.presets.length > 0
                title: qsTr("Preset")

                PickList {
                    title: qsTr("Preset")
                    options: [
                        {
                            value: "",
                            label: qsTr("No preset")
                        }
                    ].concat(panel.backend.presets.map(entry => ({
                                value: entry.id,
                                label: entry.name
                            })))
                    current: panel.chat.preset ?? ""
                    onChosen: value => panel.backend.setChatPreset(panel.chatId, value)
                }
            }
            Field {
                visible: panel.chat.creative === true
                title: qsTr("Creativity")

                PickList {
                    title: qsTr("Creativity")
                    options: [
                        {
                            value: "",
                            label: qsTr("As usual")
                        },
                        {
                            value: "none",
                            label: qsTr("None")
                        },
                        {
                            value: "low",
                            label: qsTr("Low")
                        },
                        {
                            value: "medium",
                            label: qsTr("Medium")
                        },
                        {
                            value: "high",
                            label: qsTr("High")
                        }
                    ]
                    current: panel.chat.creativity ?? ""
                    onChosen: value => panel.backend.setCreativity(panel.chatId, value)
                }
            }
            Field {
                visible: (panel.chat.efforts ?? []).length > 0
                title: qsTr("How long it thinks first")

                PickList {
                    readonly property var names: ({
                            none: qsTr("Not at all"),
                            low: qsTr("Short"),
                            medium: qsTr("Medium"),
                            high: panel.chat.efforts?.length === 2 ? qsTr("Thinks") : qsTr("Long")
                        })

                    title: qsTr("How long it thinks first")
                    options: [
                        {
                            value: "",
                            label: qsTr("As usual")
                        }
                    ].concat((panel.chat.efforts ?? []).map(value => ({
                                value: value,
                                label: names[value]
                            })))
                    current: panel.chat.effort ?? ""
                    onChosen: value => panel.backend.setEffort(panel.chatId, value)
                }
            }
            Field {
                visible: panel.backend.tools.projects.length > 0
                title: qsTr("Project")

                PickList {
                    title: qsTr("Project")
                    options: [
                        {
                            value: "",
                            label: qsTr("No project")
                        }
                    ].concat(panel.backend.tools.projects.map(entry => ({
                                value: entry.id,
                                label: entry.name
                            })))
                    current: panel.chat.project ?? ""
                    onChosen: value => panel.backend.setChatProject(panel.chatId, value)
                }
            }
            Field {
                visible: panel.backend.tools.on
                title: qsTr("Tools")

                ChatTools {
                    width: parent.width
                    backend: panel.backend
                    chatId: panel.chatId
                    chat: panel.chat
                }
            }
            Divider {}
            Row {
                width: parent.width
                spacing: Tokens.padSmall

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - above.width - parent.spacing
                    text: qsTr("Keep this window over the others")
                    wrapMode: Text.Wrap
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                }
                Toggle {
                    id: above

                    anchors.verticalCenter: parent.verticalCenter
                    checked: Preferences.aiOnTop
                    label: qsTr("Keep this window over the others")
                    onToggled: value => panel.aboveChosen(value)
                }
            }
            TextButton {
                enabled: panel.chat.started === true && !panel.chat.busy
                text: qsTr("Summarise earlier messages")
                label: qsTr("Summarise the earlier messages for the model")
                onClicked: panel.backend.summarise(panel.chatId)
            }
        }
    }
    ModelPicker {
        id: picker

        visible: false
        x: Tokens.padSmall
        y: heading.height + Tokens.padSmall
        width: parent.width - 2 * x
        height: Math.min(420, parent.height - y - Tokens.padSmall)
        backend: panel.backend
        current: panel.chat.model ?? ""
        extra: [
            {
                ref: "",
                label: qsTr("As in Settings"),
                where: panel.backend.revision >= 0 ? panel.backend.whereOf(Preferences.aiChatModel) : ""
            }
        ]
        onClosed: panel.closePicker()
        onChosen: ref => {
            panel.backend.setChatModel(panel.chatId, ref);
            closed();
        }
    }
}
