// SPDX-License-Identifier: GPL-3.0-or-later
// Tags as chips, and a list to add one that is in use or a new one.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Flow {
    id: field

    property var tags: []
    property var known: []
    property string label // Accessible name.
    signal edited(var tags)

    spacing: Tokens.space

    Repeater {
        model: field.tags

        Rectangle {
            id: chip

            required property string modelData
            required property int index

            width: Math.min(field.width, name.width + remove.width + Tokens.padSmall + Tokens.space)
            height: 30
            radius: Tokens.radiusControl
            color: Tokens.fill

            Text {
                id: name

                x: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, field.width - 50)
                text: chip.modelData
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
            IconButton {
                id: remove

                anchors.right: parent.right
                anchors.rightMargin: 2
                anchors.verticalCenter: parent.verticalCenter
                width: 24
                height: 24
                icon: "close"
                label: qsTr("Remove %1").arg(chip.modelData)
                onActivated: field.edited(field.tags.filter((tag, at) => at !== chip.index))
            }
        }
    }
    PickList {
        title: field.label
        text: qsTr("Add a tag")
        label: field.label + ": " + text
        creates: qsTr("Create: %1")
        options: field.known.filter(tag => !field.tags.includes(tag)).map(tag => ({
                    value: tag,
                    label: tag
                }))
        onChosen: value => {
            const tag = value.replace(/[#,]/g, "").trim();
            if (tag !== "" && !field.tags.includes(tag))
                field.edited(field.tags.concat([tag]));
        }
    }
}
