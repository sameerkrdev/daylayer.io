// SPDX-License-Identifier: GPL-3.0-or-later
// The settings of Dictation: what it needs, the speech model, the microphone, the language, the
// user's own words, and what happens with the text.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    property AiBackend ai // Set by SettingsWindow.qml.
    readonly property var modelNotes: ({
            tiny: qsTr("Fastest, with the most mistakes"),
            base: qsTr("Fast, good for clear speech"),
            small: qsTr("Slower, clearly better"),
            turbo: qsTr("The best here; needs a fast computer")
        })

    // In the order in which they are looked for.
    readonly property var microphones: (Preferences.dictationMicrophones || Preferences.dictationMicrophone).split("\n").filter(name => name !== "")

    function setMicrophones(names: var): void {
        Preferences.dictationMicrophones = names.join("\n");
        Preferences.dictationMicrophone = "";
    }

    spacing: Tokens.padMedium
    Component.onCompleted: RecordingDevices.refresh()

    // Until the first model is there.
    Card {
        id: steps

        readonly property var chosen: SpeechModels.models.find(model => model.id === "base") ?? null
        readonly property bool ready: SpeechModels.models.some(model => model.there)

        visible: !ready || SpeechModels.program === ""
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: SpeechModels.program !== "" ? "check" : "sliders"
                title: qsTr("1. Install Whisper")
                description: SpeechModels.program !== "" ? qsTr("Done.") : qsTr("The command is below. Whisper writes down what you say, on this computer.")
            }
            SettingRow {
                icon: steps.ready ? "check" : "download"
                title: qsTr("2. Download a speech model")
                description: steps.ready ? qsTr("Done.") : qsTr("“base” is a good start. Others are below.")

                TextButton {
                    visible: !steps.ready && steps.chosen !== null
                    primary: true
                    enabled: SpeechModels.downloading === ""
                    text: SpeechModels.downloading !== "" ? Math.floor(SpeechModels.progress * 100) + " %" : qsTr("Download %1").arg(steps.chosen?.size ?? "")
                    onClicked: {
                        Preferences.dictationModel = "base";
                        SpeechModels.download("base");
                    }
                }
            }
            SettingRow {
                icon: "microphone"
                title: qsTr("3. Try it")
                description: qsTr("Press the shortcut above, speak, and press it again.")
            }
        }
    }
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
                title: qsTr("Microphones")
                description: page.microphones.length === 0 ? qsTr("The desktop's own. Add yours to choose, such as a headset first and the built-in one after it.") : qsTr("The first one that is connected is used, and the desktop's own when none is.")

                PickList {
                    visible: options.length > 1
                    title: qsTr("Add a microphone")
                    options: [
                        {
                            value: "",
                            label: qsTr("Add")
                        }
                    ].concat(RecordingDevices.microphones.filter(device => !page.microphones.includes(device.value)))
                    current: ""
                    onChosen: value => {
                        if (value !== "")
                            page.setMicrophones(page.microphones.concat([value]));
                    }
                }
            }
            Repeater {
                model: page.microphones

                SettingRow {
                    id: microphone

                    required property string modelData
                    required property int index
                    readonly property var device: RecordingDevices.microphones.find(device => device.value === modelData)

                    title: qsTr("%1. %2").arg(index + 1).arg(device?.label ?? modelData)
                    description: device ? "" : qsTr("Not connected")

                    Row {
                        spacing: 2

                        IconButton {
                            visible: microphone.index > 0
                            text: "↑"
                            label: qsTr("Look for %1 earlier").arg(microphone.title)
                            onActivated: {
                                const names = Array.from(page.microphones);
                                names.splice(microphone.index - 1, 0, names.splice(microphone.index, 1)[0]);
                                page.setMicrophones(names);
                            }
                        }
                        IconButton {
                            icon: "trash"
                            label: qsTr("Take %1 off the list").arg(microphone.title)
                            onActivated: page.setMicrophones(page.microphones.filter(name => name !== microphone.modelData))
                        }
                    }
                }
            }
            Divider {}
            SettingRow {
                icon: "pause"
                title: qsTr("Music and videos")
                description: qsTr("While it listens. Lower turns them down to a fifth, and back up afterwards; it needs pw-dump and wpctl, which come with PipeWire and WirePlumber.")

                Segmented {
                    options: [
                        {
                            value: "",
                            label: qsTr("Go on")
                        },
                        {
                            value: "lower",
                            label: qsTr("Lower")
                        },
                        {
                            value: "pause",
                            label: qsTr("Pause")
                        }
                    ]
                    current: Preferences.dictationPauseMedia ? "pause" : (Preferences.dictationLowerMedia ? "lower" : "")
                    onChosen: value => {
                        Preferences.dictationPauseMedia = value === "pause";
                        Preferences.dictationLowerMedia = value === "lower";
                    }
                }
            }
            Divider {}
            SettingRow {
                icon: "sound"
                title: qsTr("Sounds")
                description: qsTr("A soft one when it begins to listen, and one when it stops.")

                Toggle {
                    checked: Preferences.dictationSounds
                    label: qsTr("Sounds")
                    onToggled: value => Preferences.dictationSounds = value
                }
            }
            Divider {}
            SettingRow {
                icon: "text"
                title: qsTr("Language")
                description: qsTr("Any lets Whisper find out. Choosing yours is faster and makes fewer mistakes.")

                PickList {
                    title: qsTr("Language")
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
        text: qsTr("Try it")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "microphone"
                title: qsTr("Practise here")
                description: qsTr("Say something, then press the button again. It goes into the field below only.")

                TextButton {
                    text: qsTr("Start or finish")
                    onClicked: LocalTools.practise()
                }
            }
            TextArea {
                id: practice

                width: parent.width
                implicitHeight: 80
                wraps: true
                label: qsTr("What you said")

                Connections {
                    function onPractised(text: string) {
                        practice.text = text;
                    }

                    target: LocalTools
                }
            }
        }
    }

    SectionHeader {
        text: qsTr("Rewriting with AI")
    }
    Card {
        width: parent.width

        Column {
            id: rewriting

            readonly property string where: page.ai?.revision >= 0 ? page.ai.whereOf(Preferences.dictationRewriteModel) : ""

            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "callout"
                title: qsTr("Rewrite what I dictate")
                description: rewriting.where === "" ? qsTr("Off, or nobody can answer: turn on AI answers first.") : qsTr("Light corrects grammar and slips; Strong also shortens and orders it. The dictated text, your own words and the instructions below are sent to the model. %1. Your voice never is.").arg(rewriting.where)

                Segmented {
                    options: [
                        {
                            value: "none",
                            label: qsTr("None")
                        },
                        {
                            value: "light",
                            label: qsTr("Light")
                        },
                        {
                            value: "strong",
                            label: qsTr("Strong")
                        }
                    ]
                    current: Preferences.dictationRewrite
                    onChosen: value => Preferences.dictationRewrite = value
                }
            }
            Column {
                visible: Preferences.dictationRewrite !== "none"
                width: parent.width
                spacing: Tokens.padMedium

                SettingRow {
                    icon: "layers"
                    title: qsTr("Model")

                    PickList {
                        title: qsTr("Model that rewrites")
                        options: [
                            {
                                value: "",
                                label: qsTr("As AI answers")
                            }
                        ].concat((page.ai?.models ?? []).map(model => ({
                                    value: model.ref,
                                    label: model.label
                                })))
                        current: Preferences.dictationRewriteModel
                        onChosen: value => Preferences.dictationRewriteModel = value
                    }
                }
                SettingRow {
                    icon: "pen"
                    title: qsTr("Your instructions")
                    description: qsTr("For everything you dictate, such as: British spelling, no exclamation marks.")
                }
                TextArea {
                    width: parent.width
                    implicitHeight: 70
                    wraps: true
                    label: qsTr("Your instructions")
                    text: Preferences.dictationInstructions
                    onEdited: text => Preferences.dictationInstructions = text
                }
                SettingRow {
                    icon: "grid"
                    title: qsTr("A style for an app")
                    description: qsTr("One app per line, its name and how to write there. Needs Daylayer's GNOME extension, which says which app is in front.")
                }
                TextArea {
                    width: parent.width
                    implicitHeight: 90
                    label: qsTr("Slack: short and friendly")
                    text: Preferences.dictationStyles
                    onEdited: text => Preferences.dictationStyles = text
                }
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
                description: LocalTools.dictationStatistics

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
