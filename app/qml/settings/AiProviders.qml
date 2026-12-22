// SPDX-License-Identifier: GPL-3.0-or-later
// Who can answer: Ollama, Claude Code and the servers and services that the user added, each with
// a test, and a form to add one. A key goes to the desktop's keyring, or stays in an environment
// variable whose name is set here.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property AiBackend backend
    property var results: ({}) // The last test's result by provider id: {ok, text}.
    property var form: null // The provider being edited: {id, note, keyPage, hasKey}; null for none.
    property bool useVariable: false
    property string problem

    function edit(provider, note) {
        nameBox.text = provider.name;
        addressBox.text = provider.address;
        variableBox.text = provider.keyVariable || "";
        keyBox.clear();
        useVariable = variableBox.text !== "";
        problem = "";
        form = {
            id: provider.id || "",
            note: note,
            keyPage: provider.keyPage || "",
            hasKey: provider.hasKey === true
        };
    }

    function save() {
        problem = backend.saveProvider(form.id, nameBox.text, addressBox.text, useVariable ? variableBox.text : "", useVariable ? "" : keyBox.text);
        if (problem !== "")
            return;
        keyBox.clear();
        form = null;
    }

    function remove(id) {
        if (Preferences.paletteAssistant.startsWith(id))
            Preferences.paletteAssistant = "auto";
        for (const surface of ["aiQuickModel", "aiChatModel", "aiCommandModel"]) {
            if (Preferences[surface].startsWith(id))
                Preferences[surface] = "";
        }
        backend.removeProvider(id);
    }

    function test(id) {
        setResult(id, true, qsTr("Asking…"));
        const chosen = Preferences.paletteAssistant;
        backend.test(id, chosen.startsWith(id + "/") ? chosen.slice(id.length + 1) : "");
    }

    function setResult(id, ok, text) {
        results = Object.assign({}, results, {
            [id]: {
                ok: ok,
                text: text
            }
        });
    }

    Connections {
        function onTested(provider: string, ok: bool, result: string) {
            card.setResult(provider, ok, result);
        }

        target: card.backend
    }

    Column {
        width: parent.width
        spacing: Tokens.padMedium

        Repeater {
            model: card.backend.providers

            Column {
                id: entry

                required property var modelData
                readonly property var result: card.results[modelData.id] ?? null

                width: parent.width
                spacing: Tokens.space

                SettingRow {
                    icon: entry.modelData.id === "claude" ? "text" : (entry.modelData.address.startsWith("http://") ? "monitor" : "link")
                    title: entry.modelData.name
                    description: {
                        if (entry.modelData.id === "claude")
                            return entry.modelData.installed ? qsTr("Claude Code with your own account, without any tools. Goes to Anthropic.") : qsTr("Claude Code is not installed.");
                        if (entry.modelData.id === "ollama")
                            return entry.modelData.installed ? qsTr("Free models that run on this computer.") : qsTr("Free models that run on this computer. Not installed: see ollama.com.");
                        const key = entry.modelData.keyVariable !== "" ? qsTr("Key from %1.").arg(entry.modelData.keyVariable) : (entry.modelData.hasKey ? qsTr("Key in the keyring.") : qsTr("No key."));
                        return [entry.modelData.address, key, entry.modelData.where + "."].join("  ·  ");
                    }

                    Row {
                        spacing: Tokens.space

                        TextButton {
                            visible: entry.modelData.installed || entry.modelData.id === "ollama"
                            text: qsTr("Test")
                            label: qsTr("Test %1").arg(entry.modelData.name)
                            onClicked: card.test(entry.modelData.id)
                        }
                        TextButton {
                            visible: entry.modelData.id === "ollama" && !entry.modelData.installed
                            text: qsTr("Open ollama.com")
                            onClicked: card.backend.openLink("https://ollama.com/download")
                        }
                        IconButton {
                            visible: entry.modelData.own
                            icon: "pen"
                            label: qsTr("Edit %1").arg(entry.modelData.name)
                            onActivated: card.edit(entry.modelData, "")
                        }
                        IconButton {
                            visible: entry.modelData.own
                            icon: "trash"
                            label: qsTr("Remove %1 and its key").arg(entry.modelData.name)
                            onActivated: card.remove(entry.modelData.id)
                        }
                    }
                }
                Text {
                    visible: entry.result !== null
                    x: 34
                    width: parent.width - x
                    text: entry.result?.text ?? ""
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: entry.result?.ok ? Tokens.muted : Tokens.error
                    font.pointSize: Tokens.textHint
                    Accessible.role: Accessible.AlertMessage
                    Accessible.name: text
                }
                Text {
                    visible: text !== "" && entry.result === null
                    x: 34
                    width: parent.width - x
                    text: entry.modelData.problem
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: Tokens.error
                    font.pointSize: Tokens.textHint
                }
                Row {
                    visible: entry.modelData.id === "ollama" && entry.modelData.installed
                    x: 34
                    spacing: Tokens.padSmall

                    TextArea {
                        id: pullBox

                        singleLine: true
                        implicitWidth: 260
                        label: qsTr("A model to get, such as llama3.2")
                        onAccepted: card.backend.pullModel(text)
                    }
                    TextButton {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Download")
                        onClicked: card.backend.pullModel(pullBox.text)
                    }
                    TextButton {
                        visible: entry.modelData.models.length === 0
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Start Ollama")
                        onClicked: card.backend.startOllama()
                    }
                }
                Text {
                    visible: entry.modelData.id === "ollama" && card.backend.pullStatus !== ""
                    x: 34
                    width: parent.width - x
                    text: card.backend.pullStatus
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }
        }
        Divider {
            width: parent.width
        }

        // Adding one.
        SettingRow {
            icon: "plus"
            title: qsTr("Add a server or service")
            description: qsTr("Any that speaks the OpenAI-compatible API. Those with a free tier say so.")
        }
        Flow {
            visible: card.form === null
            width: parent.width
            spacing: Tokens.padSmall

            Repeater {
                model: card.backend.knownServices

                TextButton {
                    required property var modelData

                    text: modelData.name
                    icon: modelData.local ? "monitor" : ""
                    onClicked: card.edit(modelData, modelData.note)
                }
            }
            TextButton {
                text: qsTr("Another...")
                onClicked: card.edit({
                    name: "",
                    address: ""
                }, qsTr("The address usually ends with /v1."))
            }
        }
        Column {
            visible: card.form !== null
            width: parent.width
            spacing: Tokens.padSmall

            Text {
                visible: text !== ""
                width: parent.width
                text: card.form?.note ?? ""
                wrapMode: Text.WordWrap
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            Row {
                width: parent.width
                spacing: Tokens.padSmall

                TextArea {
                    id: nameBox

                    implicitWidth: 160
                    singleLine: true
                    label: qsTr("Name")
                }
                TextArea {
                    id: addressBox

                    implicitWidth: parent.width - nameBox.width - parent.spacing
                    singleLine: true
                    label: qsTr("Address, such as https://example.com/v1")
                }
            }
            SettingRow {
                icon: "keyboard"
                title: qsTr("Key")
                description: card.useVariable ? qsTr("Daylayer reads the variable when it asks. It must be set for your whole session, for example in ~/.config/environment.d, not only in a terminal.") : qsTr("Kept in the desktop's keyring, never in Daylayer's own files. A server on this computer seldom needs one.")

                Segmented {
                    options: [
                        {
                            value: "keyring",
                            label: qsTr("Keyring")
                        },
                        {
                            value: "variable",
                            label: qsTr("Environment variable")
                        }
                    ]
                    current: card.useVariable ? "variable" : "keyring"
                    onChosen: value => card.useVariable = value === "variable"
                }
            }
            TextButton {
                visible: (card.form?.keyPage ?? "") !== ""
                icon: "link"
                text: qsTr("Get a key: opens %1 in your browser").arg((card.form?.keyPage ?? "").split("/")[2] ?? "")
                onClicked: card.backend.openLink(card.form.keyPage)
            }
            TextArea {
                id: variableBox

                visible: card.useVariable
                width: parent.width
                singleLine: true
                label: qsTr("The variable's name, such as GROQ_API_KEY")
            }
            Rectangle {
                visible: !card.useVariable
                width: parent.width
                height: 34
                radius: Tokens.radiusControl
                color: Tokens.canvas
                border.color: keyBox.activeFocus ? Tokens.focus : Tokens.border
                border.width: keyBox.activeFocus ? Tokens.focusWidth : 1

                TextInput {
                    id: keyBox

                    readonly property string hint: card.form?.hasKey ? qsTr("A new key; empty keeps the one there is") : qsTr("Paste the key")

                    anchors.fill: parent
                    anchors.leftMargin: Tokens.padSmall
                    anchors.rightMargin: Tokens.padSmall
                    verticalAlignment: TextInput.AlignVCenter
                    clip: true
                    echoMode: TextInput.Password
                    activeFocusOnTab: true
                    color: Tokens.text
                    selectionColor: Tokens.focus
                    selectedTextColor: Tokens.surface
                    font.pointSize: Tokens.textBody
                    Accessible.role: Accessible.EditableText
                    Accessible.passwordEdit: true
                    Accessible.name: hint

                    Text {
                        visible: keyBox.text === ""
                        anchors.verticalCenter: parent.verticalCenter
                        text: keyBox.hint
                        color: Tokens.muted
                        font: keyBox.font
                        Accessible.ignored: true
                    }
                }
            }
            Text {
                visible: card.problem !== ""
                width: parent.width
                text: card.problem
                wrapMode: Text.WordWrap
                color: Tokens.error
                font.pointSize: Tokens.textHint
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
            Row {
                spacing: Tokens.padSmall

                TextButton {
                    primary: true
                    text: qsTr("Save")
                    onClicked: card.save()
                }
                TextButton {
                    text: qsTr("Cancel")
                    onClicked: {
                        keyBox.clear();
                        card.form = null;
                    }
                }
            }
        }
    }
}
