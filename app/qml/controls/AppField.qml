// SPDX-License-Identifier: GPL-3.0-or-later
// A list of apps, kept as text with one app per line: a chip for each and a button that adds one.
// "Edit as text" is for what is no app's name, such as a file name or "Slack = 10".
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: field

    property string text
    property string label // Accessible name.
    property var groups: [] // More to choose from, before the apps: [{value, label}].
    property bool writing: false
    readonly property var lines: text.split("\n").map(line => line.trim()).filter(line => line !== "")
    readonly property var apps: DesktopExtras.apps()
    signal edited(string text)

    function about(line: string): var {
        const name = line.split("=")[0].trim().toLowerCase();
        return groups.concat(apps).find(option => option.value.toLowerCase() === name) ?? null;
    }

    spacing: Tokens.padSmall

    Flow {
        visible: !field.writing
        width: parent.width
        spacing: Tokens.padSmall

        Repeater {
            model: field.lines

            Rectangle {
                id: chip

                required property string modelData
                required property int index
                readonly property var app: field.about(modelData)

                width: Math.min(field.width, inside.implicitWidth + Tokens.padSmall + Tokens.space)
                height: 30
                radius: Tokens.radiusControl
                color: Tokens.fill

                Row {
                    id: inside

                    x: Tokens.padSmall
                    height: parent.height
                    spacing: Tokens.space

                    PaletteIcon {
                        visible: source !== ""
                        anchors.verticalCenter: parent.verticalCenter
                        width: 18
                        height: 18
                        source: chip.app?.icon ?? ""
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, field.width - 80)
                        text: chip.app !== null && !chip.modelData.includes("=") ? chip.app.label : chip.modelData
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                    }
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 24
                        height: 24
                        icon: "close"
                        label: qsTr("Remove %1").arg(chip.modelData)
                        onActivated: field.edited(field.lines.filter((line, at) => at !== chip.index).join("\n"))
                    }
                }
            }
        }
        PickList {
            title: field.label
            options: field.groups.concat(field.apps).filter(option => !field.lines.some(line => line.split("=")[0].trim().toLowerCase() === option.value.toLowerCase()))
            icon: "plus"
            text: qsTr("Add an app")
            label: field.label + ": " + qsTr("Add an app")
            onChosen: value => field.edited(field.lines.concat([value]).join("\n"))
        }
        TextButton {
            text: qsTr("Edit as text")
            label: field.label + ": " + text
            onClicked: field.writing = true
        }
    }
    TextArea {
        visible: field.writing
        width: parent.width
        implicitHeight: 90
        monospace: true
        label: field.label
        text: field.text
        onEdited: text => field.edited(text)
    }
    TextButton {
        visible: field.writing
        text: qsTr("Done")
        onClicked: field.writing = false
    }
}
