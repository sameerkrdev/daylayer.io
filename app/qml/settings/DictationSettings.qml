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
            medium: qsTr("Better still, and slow without a fast computer"),
            turbo: qsTr("Nearly the best, and faster than the other large ones"),
            large: qsTr("The fewest mistakes, and the slowest")
        })
    // The user's own model file for whisper-cli.
    readonly property string ownModel: Preferences.dictationModel.startsWith("/") ? Preferences.dictationModel : ""

    function modelTitle(model: var): string {
        if (model.program !== "tinyasr")
            return "Whisper " + model.id + "  ·  " + model.size;
        const names = model.languages.map(code => LocalTools.speechLanguages.find(language => language.value === code)?.label ?? code);
        return qsTr("TinyASR %1").arg(names.join(", ")) + "  ·  " + model.size;
    }
    // TinyASR has a model for each few languages: only those for the chosen one.
    function modelFits(model: var): bool {
        return model.languages.length === 0 || model.there || Preferences.dictationLanguage === "auto" || model.languages.includes(Preferences.dictationLanguage);
    }

    // In the order in which they are looked for.
    readonly property var microphones: (Preferences.dictationMicrophones || Preferences.dictationMicrophone).split("\n").filter(name => name !== "")

    readonly property var words: Preferences.dictationVocabulary.split("\n").map(word => word.trim()).filter(word => word !== "")
    // "App: how to write there", one per line.
    readonly property var styles: Preferences.dictationStyles.split("\n").filter(line => line.trim() !== "")
    readonly property var apps: DesktopExtras.apps()
    property int editing: -2 // The style in the dialog; -1 is a new one, -2 none.
    property string problem
    property bool allModels: false

    function addWords(typed: string): void {
        const added = typed.split(/[\n,]/).map(word => word.trim()).filter((word, at, all) => word !== "" && !words.includes(word) && all.indexOf(word) === at);
        if (added.length > 0)
            Preferences.dictationVocabulary = words.concat(added).join("\n");
        wordBox.text = "";
    }
    function appOf(line: string): string {
        return line.split(":")[0].trim();
    }
    function styleOf(line: string): string {
        return line.split(":").slice(1).join(":").trim();
    }
    function editStyle(index: int): void {
        const line = index < 0 ? "" : styles[index];
        appBox.text = appOf(line);
        styleBox.text = styleOf(line);
        problem = "";
        editing = index;
        if (index < 0)
            appBox.startEditing();
        else
            styleBox.startEditing();
    }
    function saveStyle(): void {
        const app = appBox.text.trim();
        const style = styleBox.text.replace(/\s+/g, " ").trim();
        if (app === "" || style === "")
            problem = qsTr("It needs an app and how to write there.");
        else if (app.includes(":"))
            problem = qsTr("The app's name cannot have a colon.");
        else if (styles.some((line, at) => at !== editing && appOf(line).toLowerCase() === app.toLowerCase()))
            problem = qsTr("%1 has a style already.").arg(app);
        else {
            const line = app + ": " + style;
            Preferences.dictationStyles = (editing < 0 ? styles.concat([line]) : styles.map((old, at) => at === editing ? line : old)).join("\n");
            editing = -2;
        }
    }

    function setMicrophones(names: var): void {
        Preferences.dictationMicrophones = names.join("\n");
        Preferences.dictationMicrophone = "";
    }

    spacing: Tokens.padMedium
    Component.onCompleted: RecordingDevices.refresh()

    Connections {
        target: SpeechModels
        function onFileChosen(path: string): void {
            Preferences.dictationModel = path;
        }
    }

    // Until the first model is there.
    Card {
        id: steps

        readonly property var chosen: SpeechModels.models.find(model => model.id === "base") ?? null // Whisper's; it knows all languages.
        readonly property bool ready: SpeechModels.models.some(model => model.there) || page.ownModel !== ""

        visible: !ready || SpeechModels.program === ""
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("1. Install Whisper")
                description: SpeechModels.program !== "" ? qsTr("Done.") : qsTr("The command is below. Whisper writes down what you say, on this computer.")
            }
            SettingRow {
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
                title: qsTr("3. Try it")
                description: qsTr("Press the dictation shortcut, speak, and press it again.")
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
    MissingProgram {
        width: parent.width
        visible: missing && Preferences.dictationModel.startsWith("tinyasr-")
        program: "tinyasr"
        purpose: qsTr("It runs the TinyASR model that you chose. It is made by others than Telegram, and needs Python 3.12.")
        onMissingChanged: SpeechModels.refresh()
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
        text: qsTr("Speaking")
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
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
            SettingRow {
                title: qsTr("Keys while it listens")
                description: Preferences.dictationKeys === "none" ? qsTr("Only the shortcut that started it finishes it.") : qsTr("The first finishes, the second cancels. Daylayer's GNOME extension takes them from the app in front only while it listens. The shortcut that started it finishes it too.")

                PickList {
                    title: qsTr("Keys while it listens")
                    options: [
                        {
                            value: "enter",
                            label: qsTr("Enter and Esc")
                        },
                        {
                            value: "control",
                            label: qsTr("Ctrl+Enter and Ctrl+Esc")
                        },
                        {
                            value: "none",
                            label: qsTr("None")
                        }
                    ]
                    current: Preferences.dictationKeys
                    onChosen: value => Preferences.dictationKeys = value
                }
            }
            SettingRow {
                title: qsTr("Music and videos")
                description: qsTr("While it listens. Lower turns them down to a fifth, and back up afterwards; it needs pw-dump and wpctl, which come with PipeWire and WirePlumber.")

                PickList {
                    title: qsTr("Music and videos")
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
                    current: Preferences.dictationLowerMedia ? "lower" : (Preferences.dictationPauseMedia ? "pause" : "")
                    onChosen: value => {
                        Preferences.dictationPauseMedia = value === "pause";
                        Preferences.dictationLowerMedia = value === "lower";
                    }
                }
            }
            SettingRow {
                title: qsTr("Show the words while you speak")
                description: qsTr("In the text box with the GNOME extension, otherwise in the pill, a second or more behind you, and they may still change. Needs whisper-cli, and uses more of the processor and battery. Larger models are further behind.")

                Toggle {
                    checked: Preferences.dictationLive
                    label: qsTr("Show the words while you speak")
                    onToggled: value => Preferences.dictationLive = value
                }
            }
            SettingRow {
                title: qsTr("Sounds")
                description: qsTr("A soft one when it begins to listen, and one when it stops.")

                Toggle {
                    checked: Preferences.dictationSounds
                    label: qsTr("Sounds")
                    onToggled: value => Preferences.dictationSounds = value
                }
            }
            SettingRow {
                title: qsTr("Language")
                description: qsTr("Any lets Whisper find out. Choosing yours is faster and makes fewer mistakes.")

                PickList {
                    title: qsTr("Language")
                    options: LocalTools.speechLanguages
                    current: Preferences.dictationLanguage
                    onChosen: value => Preferences.dictationLanguage = value
                }
            }
            SettingRow {
                title: qsTr("Your own words")
                description: qsTr("Names and terms that Whisper may not know, spelled as you want them. Several at once with commas.")

                Row {
                    spacing: Tokens.padSmall

                    TextArea {
                        id: wordBox

                        implicitWidth: 200
                        singleLine: true
                        label: qsTr("A name or term")
                        onAccepted: page.addWords(text)
                    }
                    TextButton {
                        anchors.verticalCenter: parent.verticalCenter
                        icon: "plus"
                        text: qsTr("Add")
                        label: qsTr("Add to your own words")
                        enabled: wordBox.text.trim() !== ""
                        onClicked: page.addWords(wordBox.text)
                    }
                }
            }
            Flow {
                visible: page.words.length > 0
                width: parent.width
                spacing: Tokens.padSmall

                Repeater {
                    model: page.words

                    Rectangle {
                        id: chip

                        required property string modelData
                        required property int index

                        width: chipText.width + chipClose.width + Tokens.padSmall + 2 * Tokens.space
                        height: 30
                        radius: Tokens.radiusControl
                        color: Tokens.fill

                        Text {
                            id: chipText

                            x: Tokens.padSmall
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, 320)
                            text: chip.modelData
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: Tokens.text
                            font.pointSize: Tokens.textBody
                        }
                        IconButton {
                            id: chipClose

                            anchors.right: parent.right
                            anchors.rightMargin: Tokens.space
                            anchors.verticalCenter: parent.verticalCenter
                            width: 24
                            height: 24
                            icon: "close"
                            label: qsTr("Remove %1").arg(chip.modelData)
                            onActivated: Preferences.dictationVocabulary = page.words.filter((word, at) => at !== chip.index).join("\n")
                        }
                    }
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
                title: qsTr("When it is written down")
                description: qsTr("Type puts it into the app you were in, with Daylayer's GNOME extension. Without that, and with Show, it comes up in the palette, where Enter copies it.")

                PickList {
                    title: qsTr("When it is written down")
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
            SettingRow {
                title: qsTr("Tidy it up")
                description: qsTr("Leaves out “um” and “uh”, and puts spaces, capitals and your own words right. With the language Any, “um” stays, because it is a word in German.")

                Toggle {
                    checked: Preferences.dictationTidy
                    label: qsTr("Tidy it up")
                    onToggled: value => Preferences.dictationTidy = value
                }
            }
            SettingRow {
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

    Sheet {
        parent: page.Window.contentItem ?? null // Out of the page, which scrolls.
        visible: page.editing > -2
        title: page.editing < 0 ? qsTr("New style") : qsTr("Edit style")
        icon: "microphone"
        onClosed: page.editing = -2
        onSubmitted: page.saveStyle()

        Column {
            width: parent.width
            spacing: Tokens.padSmall

            Row {
                width: parent.width
                spacing: Tokens.padSmall

                TextArea {
                    id: appBox

                    width: parent.width - appPick.width - parent.spacing
                    singleLine: true
                    tabMoves: true
                    label: qsTr("An app, or a website such as mail.google.com")
                }
                PickList {
                    id: appPick

                    anchors.verticalCenter: parent.verticalCenter
                    title: qsTr("Choose an app")
                    text: qsTr("Choose an app")
                    options: page.apps
                    onChosen: value => appBox.text = value
                }
            }
            TextArea {
                id: styleBox

                width: parent.width
                implicitHeight: 110
                wraps: true
                tabMoves: true
                label: qsTr("How to write there, such as: short and friendly")
            }
            FormButtons {
                problem: page.problem
                onSaved: page.saveStyle()
                onCancelled: page.editing = -2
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
                title: qsTr("Rewrite what I dictate")
                description: rewriting.where === "" ? qsTr("Off, or nobody can answer: turn on AI answers first.") : qsTr("Light corrects grammar and slips; Strong also shortens and orders it. The dictated text, your own words and the instructions below are sent to the model. %1. Your voice never is.").arg(rewriting.where)

                PickList {
                    title: qsTr("Rewrite what I dictate")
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
                    title: qsTr("A style for an app")
                    description: qsTr("How to write in one app, or on one website in the browser. Needs Daylayer's GNOME extension, which says which app is in front.")

                    TextButton {
                        icon: "plus"
                        text: qsTr("Add…")
                        label: qsTr("Add a style for an app")
                        onClicked: page.editStyle(-1)
                    }
                }
                Repeater {
                    model: page.styles

                    Item {
                        id: style

                        required property string modelData
                        required property int index
                        readonly property string app: page.appOf(modelData)

                        width: parent?.width ?? 0
                        height: Math.max(styleRow.height, 24)

                        PaletteIcon {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 24
                            height: 24
                            source: page.apps.find(app => app.value.toLowerCase() === style.app.toLowerCase())?.icon ?? "icon:monitor"
                            iconColor: Tokens.text
                        }
                        SettingRow {
                            id: styleRow

                            x: 24 + Tokens.padMedium
                            width: parent.width - x
                            title: style.app
                            description: page.styleOf(style.modelData)

                            Row {
                                spacing: 2

                                IconButton {
                                    icon: "pen"
                                    label: qsTr("Edit the style for %1").arg(style.app)
                                    onActivated: page.editStyle(style.index)
                                }
                                IconButton {
                                    icon: "trash"
                                    label: qsTr("Remove the style for %1").arg(style.app)
                                    onActivated: Preferences.dictationStyles = page.styles.filter((line, at) => at !== style.index).join("\n")
                                }
                            }
                        }
                    }
                }
            }
        }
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
                text: qsTr("Choose what writes down your words, and change it whenever you like. A model is downloaded once from its makers (%1), when you press Download, and checked. Your voice stays on this computer.").arg(SpeechModels.program === "whisper" ? "openaipublic.azureedge.net" : "huggingface.co")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
            Repeater {
                // Those that are here, until the others are asked for.
                model: SpeechModels.models.filter(model => page.modelFits(model) && (page.allModels || !steps.ready || model.there || model.id === SpeechModels.downloading))

                SettingRow {
                    id: model

                    required property var modelData
                    readonly property bool current: Preferences.dictationModel === modelData.id
                    readonly property bool coming: SpeechModels.downloading === modelData.id

                    title: page.modelTitle(modelData)
                    description: modelData.program === "tinyasr" ? qsTr("By Telegram. Small and quick, for these languages only. It does not look at your own words.") : page.modelNotes[modelData.id] ?? ""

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
            SettingRow {
                visible: page.allModels || page.ownModel !== ""
                title: qsTr("Your own Whisper model")
                description: page.ownModel !== "" ? page.ownModel.split("/").pop() : qsTr("Any other model file for whisper.cpp (ggml, .bin), such as one made for your language")

                Row {
                    spacing: Tokens.padSmall

                    TextButton {
                        text: qsTr("Choose a file…")
                        onClicked: SpeechModels.chooseFile()
                    }
                    TextButton {
                        visible: page.ownModel !== ""
                        enabled: false
                        text: qsTr("In use")
                    }
                }
            }
            TextButton {
                visible: steps.ready && SpeechModels.models.some(model => !model.there)
                text: page.allModels ? qsTr("Show fewer models") : qsTr("Show all models")
                onClicked: page.allModels = !page.allModels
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
}
