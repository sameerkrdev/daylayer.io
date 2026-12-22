// SPDX-License-Identifier: GPL-3.0-or-later
// MCP servers (AI-128 to AI-131): programs and addresses with more tools. A list with status, log
// and tools, a form for one, and the review of an imported file. Nothing starts from an import.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Card {
    id: card

    required property AiToolsBackend tools
    property var form: null // {id, http, names} of the server being edited; null for none.
    property var values: ({}) // What was typed for variables or the header, by name.
    property string open: "" // The server whose tools and log show.
    property string problem
    property bool pasting: false
    readonly property var states: ({
            stopped: qsTr("Not running. It starts with a chat that needs it."),
            starting: qsTr("Starting…"),
            running: qsTr("Running."),
            failed: qsTr("Failed.")
        })

    function edit(server) {
        nameBox.text = server.name ?? "";
        programBox.text = server.program ?? "";
        argumentsBox.text = (server.arguments ?? []).join("\n");
        addressBox.text = server.address ?? "";
        headerBox.text = server.header ?? "";
        clientBox.text = server.clientId ?? "";
        instructionsBox.text = server.instructions ?? "";
        variablesBox.text = (server.variables ?? []).join(" ");
        values = {};
        problem = "";
        form = {
            id: server.id ?? "",
            http: (server.address ?? "") !== ""
        };
    }

    function names() {
        if (form?.http)
            return headerBox.text.trim() === "" ? [] : [headerBox.text.trim()];
        return variablesBox.text.split(/\s+/).filter(name => name !== "");
    }

    function save() {
        const secrets = {};
        for (const name of names())
            secrets[name] = values[name] ?? "";
        problem = tools.saveServer({
            id: form.id,
            name: nameBox.text,
            program: form.http ? "" : programBox.text,
            arguments: form.http ? [] : argumentsBox.text.split("\n").filter(line => line !== ""),
            address: form.http ? addressBox.text : "",
            header: headerBox.text,
            clientId: clientBox.text,
            instructions: instructionsBox.text,
            secrets: secrets
        });
        if (problem === "") {
            form = null;
            values = {};
        }
    }

    Column {
        width: parent.width
        spacing: Tokens.padSmall

        SettingRow {
            icon: "layers"
            title: qsTr("MCP servers")
            description: qsTr("Programs and services that give the AI more tools. A program runs with your rights and can do all that you can: add only what you trust. Its tools are off at first, and each call asks.")

            Row {
                spacing: Tokens.padSmall

                TextButton {
                    icon: "plus"
                    text: qsTr("New")
                    label: qsTr("New MCP server")
                    onClicked: card.edit({})
                }
                TextButton {
                    text: qsTr("Import…")
                    label: qsTr("Import MCP servers from a file")
                    onClicked: card.tools.importServers()
                }
                TextButton {
                    text: qsTr("Paste…")
                    label: qsTr("Import MCP servers from a text")
                    onClicked: card.pasting = !card.pasting
                }
            }
        }

        // An import, one by one.
        Column {
            visible: card.pasting
            width: parent.width
            spacing: Tokens.padSmall

            TextArea {
                id: pasteBox

                width: parent.width
                implicitHeight: 120
                label: qsTr("Paste JSON with “mcpServers”")
            }
            TextButton {
                text: qsTr("Read it")
                onClicked: {
                    card.tools.readImport(pasteBox.text);
                    pasteBox.text = "";
                    card.pasting = false;
                }
            }
        }
        Text {
            visible: card.tools.imports.length > 0
            width: parent.width
            text: qsTr("Found in the file. Look at what each one runs or where it goes before you add it.")
            wrapMode: Text.WordWrap
            color: Tokens.text
            font.pointSize: Tokens.textBody
        }
        Repeater {
            model: card.tools.imports

            SettingRow {
                id: found

                required property var modelData
                required property int index

                icon: "code"
                title: modelData.name
                description: [modelData.what, modelData.variables === "" ? "" : qsTr("Values for: %1").arg(modelData.variables), modelData.note].filter(line => line !== "").join("\n")

                TextButton {
                    enabled: found.modelData.note === ""
                    text: qsTr("Add")
                    label: qsTr("Add %1").arg(found.modelData.name)
                    onClicked: card.problem = card.tools.addImport(found.index)
                }
            }
        }
        TextButton {
            visible: card.tools.imports.length > 0
            text: qsTr("Leave out the rest")
            onClicked: card.tools.dropImports()
        }

        // One server.
        Column {
            visible: card.form !== null
            width: parent.width
            spacing: Tokens.padSmall

            TextArea {
                id: nameBox

                width: parent.width
                singleLine: true
                label: qsTr("Name")
            }
            Segmented {
                options: [
                    {
                        value: "program",
                        label: qsTr("A program")
                    },
                    {
                        value: "http",
                        label: qsTr("An address")
                    }
                ]
                current: card.form?.http ? "http" : "program"
                onChosen: value => card.form = {
                        id: card.form.id,
                        http: value === "http"
                    }
            }
            TextArea {
                id: programBox

                visible: !card.form?.http
                width: parent.width
                singleLine: true
                label: qsTr("The program, such as npx or /usr/bin/uvx")
            }
            TextArea {
                id: argumentsBox

                visible: !card.form?.http
                width: parent.width
                implicitHeight: 90
                label: qsTr("Its arguments, one a line. Other programs can see them: no keys here")
            }
            TextArea {
                id: variablesBox

                visible: !card.form?.http
                width: parent.width
                singleLine: true
                label: qsTr("Names of environment variables it needs, such as GITHUB_TOKEN")
            }
            TextArea {
                id: addressBox

                visible: card.form?.http === true
                width: parent.width
                singleLine: true
                label: qsTr("Address, such as https://example.com/mcp")
            }
            TextArea {
                id: headerBox

                visible: card.form?.http === true
                width: parent.width
                singleLine: true
                label: qsTr("A header for the key, such as Authorization; nothing for a sign-in in the browser")
            }
            TextArea {
                id: clientBox

                visible: card.form?.http === true && headerBox.text.trim() === ""
                width: parent.width
                singleLine: true
                label: qsTr("Client ID, only if the sign-in asks for one")
            }
            Repeater {
                // By text, so that the boxes stay while other things change.
                model: card.form === null ? [] : card.names()

                PassphraseField {
                    required property string modelData

                    width: parent.width
                    label: card.form?.id ? qsTr("%1: empty keeps what there is").arg(modelData) : (card.form?.http ? qsTr("%1, such as: Bearer abc").arg(modelData) : modelData)
                    onTextChanged: card.values[modelData] = text
                }
            }
            Text {
                visible: card.names().length > 0
                width: parent.width
                text: qsTr("Values are kept in the keyring. The program gets these and a few common ones such as PATH and HOME, nothing else of your environment.")
                wrapMode: Text.WordWrap
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            TextArea {
                id: instructionsBox

                width: parent.width
                implicitHeight: 80
                wraps: true
                label: qsTr("Your instructions for its tools, such as: Only look at my own projects")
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
                        card.values = {};
                        card.form = null;
                        card.problem = "";
                    }
                }
            }
        }
        Text {
            visible: card.problem !== ""
            width: parent.width
            text: card.problem
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: Tokens.error
            font.pointSize: Tokens.textHint
            Accessible.role: Accessible.AlertMessage
            Accessible.name: text
        }

        Repeater {
            model: card.tools.servers

            Column {
                id: entry

                required property var modelData
                readonly property bool runs: modelData.state === "running" || modelData.state === "starting"

                width: parent.width
                spacing: Tokens.padSmall

                SettingRow {
                    icon: entry.modelData.address === "" ? "code" : "link"
                    title: entry.modelData.name
                    description: entry.modelData.what + "\n" + (entry.modelData.on ? card.states[entry.modelData.state] : qsTr("Off.")) + (entry.modelData.problem === "" ? "" : " " + entry.modelData.problem)

                    Row {
                        spacing: 2

                        IconButton {
                            icon: "chevron"
                            label: qsTr("Tools and log of %1").arg(entry.modelData.name)
                            checked: card.open === entry.modelData.id
                            onActivated: card.open = card.open === entry.modelData.id ? "" : entry.modelData.id
                        }
                        IconButton {
                            enabled: entry.modelData.on
                            icon: entry.runs ? "stop" : "play"
                            label: (entry.runs ? qsTr("Stop %1") : qsTr("Start %1")).arg(entry.modelData.name)
                            onActivated: {
                                if (entry.runs)
                                    card.tools.stopServer(entry.modelData.id);
                                else
                                    card.tools.startServer(entry.modelData.id);
                            }
                        }
                        IconButton {
                            icon: "pen"
                            label: qsTr("Edit %1").arg(entry.modelData.name)
                            onActivated: card.edit(entry.modelData)
                        }
                        IconButton {
                            icon: "trash"
                            label: qsTr("Remove %1 and its values").arg(entry.modelData.name)
                            onActivated: card.tools.removeServer(entry.modelData.id)
                        }
                        Toggle {
                            anchors.verticalCenter: parent.verticalCenter
                            checked: entry.modelData.on
                            label: entry.modelData.name
                            onToggled: value => card.tools.setServerOn(entry.modelData.id, value)
                        }
                    }
                }
                ServerSignIn {
                    visible: entry.modelData.on && entry.modelData.canSignIn
                    x: 34
                    width: parent.width - x
                    tools: card.tools
                    server: entry.modelData
                }
                Column {
                    visible: card.open === entry.modelData.id
                    x: 34
                    width: parent.width - x
                    spacing: Tokens.padSmall

                    Text {
                        visible: own.rows.length === 0
                        width: parent.width
                        text: qsTr("Start it to see its tools.")
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                    AiToolList {
                        id: own

                        width: parent.width
                        tools: card.tools
                        rows: parent.visible ? card.tools.tools.filter(tool => tool.server === entry.modelData.id) : []
                    }
                    Text {
                        visible: text !== ""
                        width: parent.width
                        text: parent.visible ? entry.modelData.log : ""
                        textFormat: Text.PlainText
                        wrapMode: Text.WrapAnywhere
                        color: Tokens.muted
                        font.family: "monospace"
                        font.pointSize: Tokens.textHint
                    }
                }
            }
        }
    }
}
