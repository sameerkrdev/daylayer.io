// SPDX-License-Identifier: GPL-3.0-or-later
// The settings of Text from pictures: what it needs, the languages, and finding pictures by their
// text.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    readonly property var chosen: Preferences.readerLanguages.split("+").filter(code => code !== "")

    function toggleLanguage(code) {
        const rest = chosen.filter(other => other !== code);
        Preferences.readerLanguages = (rest.length < chosen.length ? rest : chosen.concat([code])).join("+");
    }

    spacing: Tokens.padMedium
    Component.onCompleted: LocalTools.refresh()

    MissingProgram {
        id: tesseract

        width: parent.width
        program: "tesseract"
        purpose: qsTr("It reads the text.")
        onMissingChanged: LocalTools.refresh()
    }
    MissingProgram {
        width: parent.width
        program: "zbarimg"
        purpose: qsTr("It reads QR codes and barcodes.")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "text"
                title: qsTr("Languages in the pictures")
                description: qsTr("Automatic is your system's language and English. Fewer languages are faster and make fewer mistakes. More of them come as packages, such as tesseract-ocr-deu for German.")
            }
            Flow {
                width: parent.width
                spacing: Tokens.space

                IconButton {
                    text: qsTr("Automatic")
                    label: text
                    bordered: true
                    checked: page.chosen.length === 0
                    onActivated: Preferences.readerLanguages = ""
                }
                Repeater {
                    model: LocalTools.textLanguages

                    IconButton {
                        required property var modelData

                        text: modelData.label
                        label: modelData.label
                        bordered: true
                        checked: page.chosen.includes(modelData.value)
                        onActivated: page.toggleLanguage(modelData.value)
                    }
                }
            }
            Divider {}
            SettingRow {
                icon: "search"
                title: qsTr("Find pictures by their text")
                description: qsTr("Reads your screenshots and the pictures in the clipboard history, and keeps the text in a file only you can read. Search for it in Screenshots and recordings and in the clipboard history; text:invoice looks at the text alone. Turning it off deletes the file.")

                Toggle {
                    checked: Preferences.readerIndex
                    label: qsTr("Find pictures by their text")
                    onToggled: value => {
                        Preferences.readerIndex = value;
                        if (value)
                            LocalTools.readPictures();
                        else
                            LocalTools.forgetPictures();
                    }
                }
            }
            SettingRow {
                visible: Preferences.readerIndex
                icon: "layers"
                title: LocalTools.picturesRead === 1 ? qsTr("1 picture read so far") : qsTr("%1 pictures read so far").arg(LocalTools.picturesRead)
                description: qsTr("Delete forgets the text. While the switch is on, the pictures are read again later.")

                TextButton {
                    icon: "trash"
                    text: qsTr("Delete the text")
                    enabled: LocalTools.picturesRead > 0
                    onClicked: LocalTools.forgetPictures()
                }
            }
        }
    }
}
