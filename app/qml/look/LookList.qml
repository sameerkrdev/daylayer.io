// SPDX-License-Identifier: GPL-3.0-or-later
// The customisation window's first page (SYS-110): whole looks, saving and sharing them, and
// putting everything back.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property LookBackend backend

    spacing: Tokens.padMedium

    Flow {
        width: parent.width
        spacing: Tokens.padMedium

        Repeater {
            model: page.backend.looks

            Rectangle {
                id: card

                required property var modelData
                required property int index

                function use(): void {
                    page.backend.useLook(index);
                }

                width: (page.width - 2 * Tokens.padMedium) / 3
                height: texts.y + texts.implicitHeight + Tokens.padSmall
                radius: Tokens.radiusCard
                color: mouse.containsMouse ? Tokens.elevated : Tokens.surface
                border.color: activeFocus ? Tokens.focus : "transparent"
                border.width: Tokens.focusWidth
                activeFocusOnTab: true
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Use the look %1").arg(modelData.name)
                Accessible.description: modelData.about
                Accessible.onPressAction: use()
                Keys.onSpacePressed: use()
                Keys.onReturnPressed: use()

                LookPreview {
                    id: picture

                    x: Tokens.padSmall
                    y: Tokens.padSmall
                    width: parent.width - 2 * x
                    height: width * 0.58
                    values: card.modelData.values
                    accent: page.backend.accentHex(card.modelData.values["org.gnome.desktop.interface/accent-color"] ?? "") || Tokens.focus
                }
                Column {
                    id: texts

                    x: Tokens.padMedium
                    y: picture.y + picture.height + Tokens.padSmall
                    width: parent.width - 2 * x
                    spacing: 2

                    Text {
                        width: parent.width - (card.modelData.own ? 32 : 0)
                        text: card.modelData.name
                        textFormat: Text.PlainText
                        color: Tokens.text
                        elide: Text.ElideRight
                        font.pointSize: Tokens.textBody
                        font.weight: Font.Medium
                    }
                    Text {
                        visible: text !== ""
                        width: parent.width
                        text: card.modelData.about
                        color: Tokens.muted
                        wrapMode: Text.WordWrap
                        font.pointSize: Tokens.textHint
                    }
                }
                MouseArea {
                    id: mouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: card.use()
                }
                IconButton {
                    visible: card.modelData.own
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: Tokens.space
                    icon: "trash"
                    label: qsTr("Delete the look %1").arg(card.modelData.name)
                    onActivated: page.backend.deleteLook(card.index)
                }
            }
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "duplicate"
                title: qsTr("Save this look")
                description: qsTr("As the desktop is now, to come back to. The same name replaces it.")

                Row {
                    spacing: Tokens.padSmall

                    TextArea {
                        id: name

                        implicitWidth: 170
                        singleLine: true
                        label: qsTr("Name")
                        onAccepted: page.backend.saveLook(text)
                    }
                    TextButton {
                        text: qsTr("Save")
                        enabled: name.text.trim() !== ""
                        onClicked: page.backend.saveLook(name.text)
                    }
                }
            }
            SettingRow {
                icon: "link"
                title: qsTr("Share looks as files")
                description: qsTr("A file names settings, themes and pictures. It cannot start anything, and one you add is used only when you press it.")

                Row {
                    spacing: Tokens.padSmall

                    TextButton {
                        text: qsTr("Export")
                        label: qsTr("Export the look as it is now")
                        onClicked: page.backend.exportLook()
                    }
                    TextButton {
                        text: qsTr("Import")
                        label: qsTr("Import a look from a file")
                        onClicked: page.backend.importLook()
                    }
                }
            }
            Divider {}
            SettingRow {
                icon: "undo"
                title: qsTr("Put everything back")
                description: qsTr("Every setting as it was before Daylayer first changed it. A schedule for dark mode stays as you set it.")

                TextButton {
                    text: qsTr("Put back")
                    label: qsTr("Put everything back")
                    enabled: page.backend.canPutBack
                    onClicked: page.backend.putBack()
                }
            }
        }
    }
}
