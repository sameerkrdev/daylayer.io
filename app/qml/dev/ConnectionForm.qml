// SPDX-License-Identifier: GPL-3.0-or-later
// The form for a new connection, or to change one. An address such as postgres://… pasted into
// its first box fills in the rest.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Flickable {
    id: form

    required property Databases backend
    property var values: ({}) // What the form starts with.
    property string kind: values.kind ?? "postgres"
    property bool encrypted: values.encrypted ?? false
    property bool readOnly: values.readOnly ?? true
    readonly property bool sql: ["postgres", "mysql", "sqlite", "clickhouse"].includes(kind)
    readonly property bool onServer: kind !== "sqlite"
    readonly property bool byProgram: kind === "mongodb" || kind === "kafka"
    signal closed

    function fill(from: var): void {
        kind = from.kind ?? "postgres";
        encrypted = from.encrypted ?? false;
        readOnly = from.readOnly ?? true;
        name.text = from.name ?? "";
        host.text = from.host ?? "localhost";
        port.text = from.port ? String(from.port) : "";
        user.text = from.user ?? "";
        database.text = from.database ?? "";
        file.text = from.file ?? "";
        container.text = from.container ?? "";
        password.text = from.password ?? "";
    }
    function save(): void {
        if (kind === "sqlite" && file.text.trim() === "") {
            file.startEditing();
            return;
        }
        backend.save({
            id: values.id ?? "",
            name: name.text,
            kind: kind,
            host: host.text,
            port: Number(port.text) || 0,
            user: user.text,
            database: database.text,
            file: file.text,
            container: container.text,
            encrypted: encrypted,
            readOnly: readOnly && sql
        }, password.text);
        closed();
    }

    onValuesChanged: fill(values) // "New" or "Change" while it is open.
    contentHeight: column.implicitHeight + Tokens.padLarge
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    ScrollThumb {}

    Keys.onEscapePressed: closed()

    Connections {
        target: form.backend

        function onFileChosen(path: string): void {
            file.text = path;
        }
    }

    component Line: Column {
        id: line

        property string title
        default property alias content: place.data

        width: parent.width
        spacing: Tokens.space

        Text {
            text: line.title
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        Item {
            id: place

            width: parent.width
            height: childrenRect.height
        }
    }

    Column {
        id: column

        width: Math.min(560, form.width)
        spacing: Tokens.padMedium

        Text {
            text: form.values.id ? qsTr("Change the connection") : qsTr("New connection")
            color: Tokens.text
            font.pointSize: Tokens.textTitle
            font.weight: Font.DemiBold
            Accessible.role: Accessible.Heading
        }
        Line {
            visible: !form.values.id
            title: qsTr("Address, if you have one. It fills in the rest")

            TextArea {
                width: parent.width
                singleLine: true
                tabMoves: true
                label: "postgres://user:password@localhost:5432/shop"
                onEdited: text => {
                    const found = form.backend.fromUrl(text);
                    if (found.kind)
                        form.fill(found);
                }
            }
        }
        Segmented {
            wrapWidth: parent.width
            options: [
                {
                    value: "postgres",
                    label: "PostgreSQL"
                },
                {
                    value: "mysql",
                    label: "MySQL, MariaDB"
                },
                {
                    value: "sqlite",
                    label: "SQLite"
                },
                {
                    value: "clickhouse",
                    label: "ClickHouse"
                },
                {
                    value: "redis",
                    label: "Redis"
                },
                {
                    value: "mongodb",
                    label: "MongoDB"
                },
                {
                    value: "kafka",
                    label: "Kafka"
                }
            ]
            current: form.kind
            onChosen: value => {
                form.kind = value;
                port.text = "";
            }
        }
        Line {
            title: qsTr("Name, as you like")

            TextArea {
                id: name

                width: parent.width
                singleLine: true
                tabMoves: true
                label: qsTr("Name")
            }
        }
        Line {
            visible: !form.onServer
            title: qsTr("File")

            TextArea {
                id: file

                width: parent.width - choose.width - Tokens.padSmall
                singleLine: true
                tabMoves: true
                label: qsTr("Path of the file")
            }
            TextButton {
                id: choose

                anchors.right: parent.right
                icon: "folder"
                text: qsTr("Choose…")
                onClicked: form.backend.chooseFile()
            }
        }
        Line {
            visible: form.onServer
            title: qsTr("Server and port")

            TextArea {
                id: host

                width: parent.width - port.width - Tokens.padSmall
                singleLine: true
                tabMoves: true
                text: "localhost"
                label: qsTr("Server")
            }
            TextArea {
                id: port

                anchors.right: parent.right
                width: 100
                singleLine: true
                tabMoves: true
                label: String(form.backend.usualPort(form.kind))
            }
        }
        Line {
            visible: form.byProgram
            title: form.kind === "kafka" ? qsTr("Docker container of Kafka, whose tools are used. Empty: those installed here") : qsTr("Docker container of MongoDB, whose mongosh is used. Empty: the one installed here")

            TextArea {
                id: container

                width: parent.width
                singleLine: true
                tabMoves: true
                label: qsTr("Container")
            }
        }
        Line {
            visible: form.onServer && form.kind !== "kafka"
            title: form.kind === "redis" ? qsTr("Number of the database") : qsTr("Database")

            TextArea {
                id: database

                width: parent.width
                singleLine: true
                tabMoves: true
                label: form.kind === "redis" ? "0" : qsTr("Database")
            }
        }
        Line {
            visible: form.onServer && form.kind !== "kafka"
            title: form.values.id ? qsTr("User and password. An empty password keeps the one that is saved") : qsTr("User and password")

            TextArea {
                id: user

                width: (parent.width - Tokens.padSmall) / 2
                singleLine: true
                tabMoves: true
                label: qsTr("User")
            }
            PassphraseField {
                id: password

                anchors.right: parent.right
                width: user.width
                label: qsTr("Password")
                onAccepted: form.save()
            }
        }
        SettingRow {
            visible: form.onServer && !form.byProgram || form.kind === "mongodb"
            width: parent.width
            title: qsTr("Encrypted (TLS)")
            description: form.encrypted ? "" : qsTr("Without it, the password can be read on the way to the server. Fine on this computer.")

            Toggle {
                label: qsTr("Encrypted (TLS)")
                checked: form.encrypted
                onToggled: form.encrypted = !form.encrypted
            }
        }
        SettingRow {
            visible: form.sql
            width: parent.width
            title: qsTr("Only read")
            description: qsTr("The server refuses to change anything. Against mistakes, not against someone who means it.")

            Toggle {
                label: qsTr("Only read")
                checked: form.readOnly
                onToggled: form.readOnly = !form.readOnly
            }
        }
        Text {
            width: parent.width
            text: qsTr("The password is kept in your desktop's keyring.")
            color: Tokens.muted
            wrapMode: Text.Wrap
            font.pointSize: Tokens.textHint
        }
        Row {
            spacing: Tokens.padSmall

            TextButton {
                text: qsTr("Cancel")
                onClicked: form.closed()
            }
            TextButton {
                primary: true
                text: qsTr("Save and open")
                onClicked: form.save()
            }
        }
    }
}
