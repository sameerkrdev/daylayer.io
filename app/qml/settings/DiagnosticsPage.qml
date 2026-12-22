// SPDX-License-Identifier: GPL-3.0-or-later
// What a bug report needs to know about this computer, to read and copy (diagnostics.h).
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    property bool copied: false
    readonly property var sections: Diagnostics.facts.map(fact => fact.section).filter((name, at, all) => all.indexOf(name) === at)

    spacing: Tokens.padMedium
    Component.onCompleted: Diagnostics.refresh()

    Card {
        width: parent.width

        SettingRow {
            icon: "info"
            title: page.copied ? qsTr("Copied") : qsTr("For a bug report")
            description: qsTr("Copies what is below as text. Your name, your folders and this computer's name are left out, and so is everything you wrote or copied. Daylayer sends it nowhere.")

            Row {
                spacing: Tokens.padSmall

                TextButton {
                    text: qsTr("Look again")
                    onClicked: {
                        page.copied = false;
                        Diagnostics.refresh();
                    }
                }
                TextButton {
                    icon: "clipboard"
                    primary: true
                    text: qsTr("Copy")
                    onClicked: {
                        Diagnostics.copy();
                        page.copied = true;
                    }
                }
                TextButton {
                    text: qsTr("Report a problem")
                    onClicked: page.backend.reportProblem()
                }
            }
        }
    }
    Repeater {
        model: page.sections

        Column {
            id: section

            required property string modelData

            width: parent.width
            spacing: Tokens.padSmall

            SectionHeader {
                text: section.modelData
            }
            Card {
                width: parent.width

                Column {
                    width: parent.width
                    spacing: Tokens.padSmall

                    Repeater {
                        model: Diagnostics.facts.filter(fact => fact.section === section.modelData)

                        Item {
                            id: fact

                            required property var modelData

                            width: parent.width
                            height: Math.max(name.implicitHeight, value.implicitHeight)
                            Accessible.role: Accessible.StaticText
                            Accessible.name: name.text + ": " + value.text

                            Text {
                                id: name

                                width: parent.width * 0.4
                                text: fact.modelData.name
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                                color: Tokens.muted
                                font.pointSize: Tokens.textBody
                                Accessible.ignored: true
                            }
                            Text {
                                id: value

                                x: name.width + Tokens.padMedium
                                width: parent.width - x
                                text: fact.modelData.value
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                                color: Tokens.text
                                font.pointSize: Tokens.textBody
                                Accessible.ignored: true
                            }
                        }
                    }
                }
            }
        }
    }
}
