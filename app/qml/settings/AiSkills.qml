// SPDX-License-Identifier: GPL-3.0-or-later
// Skills for the AI: folders with instructions that it follows when a task fits.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property AiToolsBackend tools

    Column {
        width: parent.width
        spacing: Tokens.padSmall

        SettingRow {
            title: qsTr("Skills")
            description: qsTr("Folders with a SKILL.md: instructions that the AI follows when a task fits, or when you name one with @. It only reads them; programs in them are not run. Turn on only what you have read.")

            TextButton {
                icon: "plus"
                text: qsTr("Add…")
                label: qsTr("Add a folder with skills")
                onClicked: card.tools.addSkillFolder()
            }
        }
        AiNotice {
            source: card.tools
        }
        Repeater {
            model: card.tools.skillFolders

            SettingRow {
                id: skillFolder

                required property string modelData

                title: modelData

                IconButton {
                    icon: "trash"
                    label: qsTr("Leave out the skills of %1").arg(skillFolder.modelData)
                    onActivated: card.tools.removeSkillFolder(skillFolder.modelData)
                }
            }
        }
        Repeater {
            model: card.tools.skills

            SettingRow {
                id: skill

                required property var modelData

                title: "@" + modelData.name
                description: modelData.description

                Toggle {
                    checked: skill.modelData.on
                    label: skill.modelData.name
                    onToggled: value => card.tools.setSkillOn(skill.modelData.folder, value)
                }
            }
        }
    }
}
