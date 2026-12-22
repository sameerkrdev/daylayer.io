// SPDX-License-Identifier: GPL-3.0-or-later
// The settings of Dictation: what it needs, the speech model, the microphone, the language, the
// user's own words, and what happens with the text.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    readonly property var modelNotes: ({
            tiny: qsTr("Fastest, with the most mistakes"),
            base: qsTr("Fast, good for clear speech"),
            small: qsTr("Slower, clearly better"),
            turbo: qsTr("The best here; needs a fast computer")
        })

    spacing: Tokens.padMedium
    Component.onCompleted: RecordingDevices.refresh()

    MissingProgram {
        width: parent.width
        program: "pw-record"
        purpose: qsTr("It records the microphone.")
    }
    MissingProgram {
        width: parent.width
        // OpenAI's own whisper does as well.
        visible: missing && SpeechModels.program === ""
        program: "whisper-cli"
        purpose: qsTr("It writes down what you say, on this computer.")
        onMissingChanged: SpeechModels.refresh()
    }

    SectionHeader {
        text: qsTr("Speech model")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Text {
                width: parent.width
                text: SpeechModels.program === "whisper" ? qsTr("Whisper needs a model file. It is downloaded once from OpenAI (openaipublic.azureedge.net), when you press Download, and checked. Your voice stays on this computer.") : qsTr("Whisper needs a model file. It is downloaded once from the makers of whisper.cpp (huggingface.co), when you press Download, and checked. Your voice stays on this computer.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
            Repeater {
                model: SpeechModels.models

                SettingRow {
                    id: model

                    required property var modelData
                    readonly property bool current: Preferences.dictationModel === modelData.id
                    readonly property bool coming: SpeechModels.downloading === modelData.id

                    icon: current && modelData.there ? "check" : "layers"
                    title: modelData.id + "  ·  " + modelData.size
                    description: page.modelNotes[modelData.id] ?? ""

                    Row {
                        spacing: Tokens.padSmall

                        Text {
                            visible: model.coming
                            anchors.verticalCenter: parent.verticalCenter
                            text: Math.floor(SpeechModels.progress * 100) + " %"
                            color: Tokens.text
                            font.pointSize: Tokens.textHint
                        }
                        TextButton {
                            visible: model.coming
                            text: qsTr("Cancel")
                            label: qsTr("Cancel the download")
                            onClicked: SpeechModels.cancel()
                        }
                        TextButton {
                            visible: !model.modelData.there && !model.coming
                            enabled: SpeechModels.downloading === ""
                            text: qsTr("Download %1").arg(model.modelData.size)
                            onClicked: {
                                Preferences.dictationModel = model.modelData.id;
                                SpeechModels.download(model.modelData.id);
                            }
                        }
                        TextButton {
                            visible: model.modelData.there
                            enabled: !model.current
                            text: model.current ? qsTr("In use") : qsTr("Use")
                            onClicked: Preferences.dictationModel = model.modelData.id
                        }
                        IconButton {
                            visible: model.modelData.there && model.modelData.own
                            icon: "trash"
                            label: qsTr("Delete the model %1").arg(model.modelData.id)
                            onActivated: SpeechModels.remove(model.modelData.id)
                        }
                    }
                }
            }
            Text {
                visible: SpeechModels.problem !== ""
                width: parent.width
                text: SpeechModels.problem
                color: Tokens.error
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                font.pointSize: Tokens.textHint
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }
    }

    SectionHeader {
        text: qsTr("Speaking")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "microphone"
                title: qsTr("Microphone")

                Segmented {
                    wrapWidth: 360
                    options: [
                        {
                            value: "",
                            label: qsTr("System default")
                        }
                    ].concat(RecordingDevices.microphones)
                    current: Preferences.dictationMicrophone
                    onChosen: value => Preferences.dictationMicrophone = value
                }
            }
            Divider {}
            SettingRow {
                icon: "text"
                title: qsTr("Language")
                description: qsTr("Any lets Whisper find out. Choosing yours is faster and makes fewer mistakes.")

                Segmented {
                    wrapWidth: 360
                    options: LocalTools.speechLanguages
                    current: Preferences.dictationLanguage
                    onChosen: value => Preferences.dictationLanguage = value
                }
            }
            Divider {}
            SettingRow {
                icon: "pen"
                title: qsTr("Your own words")
                description: qsTr("Names and terms that Whisper may not know, one per line, spelled as you want them.")
            }
            TextArea {
                width: parent.width
                implicitHeight: 100
                label: qsTr("Your own words")
                text: Preferences.dictationVocabulary
                onEdited: text => Preferences.dictationVocabulary = text
            }
        }
    }

    SectionHeader {
        text: qsTr("The text")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "keyboard"
                title: qsTr("When it is written down")
                description: qsTr("Type puts it into the app you were in, with Daylayer's GNOME extension. Without that, and with Show, it comes up in the palette, where Enter copies it.")

                Segmented {
                    options: [
                        {
                            value: "type",
                            label: qsTr("Type")
                        },
                        {
                            value: "copy",
                            label: qsTr("Show")
                        }
                    ]
                    current: Preferences.dictationOutput
                    onChosen: value => Preferences.dictationOutput = value
                }
            }
            Divider {}
            SettingRow {
                icon: "check"
                title: qsTr("Tidy it up")
                description: qsTr("Leaves out “um” and “uh”, and puts spaces, capitals and your own words right. With the language Any, “um” stays, because it is a word in German.")

                Toggle {
                    checked: Preferences.dictationTidy
                    label: qsTr("Tidy it up")
                    onToggled: value => Preferences.dictationTidy = value
                }
            }
            Divider {}
            SettingRow {
                icon: "clipboard"
                title: qsTr("Keep a history")
                description: qsTr("The last 200 texts, in a file only you can read, under Past dictations in the palette. The sound is always deleted once it is written down. Turning it off deletes the history.")

                Toggle {
                    checked: Preferences.dictationHistory
                    label: qsTr("Keep a history")
                    onToggled: value => {
                        Preferences.dictationHistory = value;
                        if (!value)
                            LocalTools.forgetDictations();
                    }
                }
            }
            SettingRow {
                visible: Preferences.dictationHistory
                icon: "layers"
                title: LocalTools.dictations === 1 ? qsTr("1 text") : qsTr("%1 texts").arg(LocalTools.dictations)

                TextButton {
                    icon: "trash"
                    text: qsTr("Delete them")
                    enabled: LocalTools.dictations > 0
                    onClicked: LocalTools.forgetDictations()
                }
            }
        }
    }
}
