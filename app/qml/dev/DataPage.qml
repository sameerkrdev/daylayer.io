// SPDX-License-Identifier: GPL-3.0-or-later
// Databases and queues: the connection and what is in it on the left, the question and its answer
// on the right. Ctrl+Enter asks.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: page

    required property DevTools tools
    readonly property Databases backend: tools.databases
    property var editing: null // What the form starts with, while it is open.
    property bool removing: false
    property int part: -1
    readonly property bool chosen: backend.chosen.kind !== undefined
    readonly property string kind: backend.chosen.kind ?? ""
    readonly property bool sql: ["postgres", "mysql", "sqlite", "clickhouse"].includes(kind)

    function run(): void {
        backend.run(query.text);
    }

    Connections {
        target: page.backend

        function onQueryChanged(): void {
            if (query.text !== page.backend.query)
                query.text = page.backend.query;
        }
        function onChosenChanged(): void {
            page.part = -1;
            page.removing = false;
            search.text = "";
        }
    }
    Shortcut {
        enabled: page.visible && page.chosen && page.editing === null
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        onActivated: page.run()
    }

    Column {
        id: left

        width: 230
        spacing: Tokens.padSmall

        Row {
            spacing: Tokens.space

            PickList {
                visible: page.backend.connections.length > 0
                width: left.width - 3 * (Tokens.toolWidth + Tokens.space)
                title: qsTr("Connection")
                options: (page.chosen ? [] : [
                        {
                            value: "",
                            label: qsTr("Choose one")
                        }
                    ]).concat(page.backend.connections.map(one => ({
                            value: one.id,
                            label: one.name
                        })))
                current: page.backend.chosen.id ?? ""
                onChosen: value => {
                    page.editing = null;
                    page.backend.choose(value);
                }
            }
            IconButton {
                icon: "plus"
                label: qsTr("New connection")
                onActivated: page.editing = ({})
            }
            IconButton {
                visible: page.chosen
                icon: "pen"
                label: qsTr("Change this connection")
                onActivated: page.editing = page.backend.chosen
            }
            IconButton {
                visible: page.chosen
                icon: "trash"
                label: qsTr("Forget this connection")
                onActivated: page.removing = !page.removing
            }
        }
        Column {
            visible: page.removing
            width: parent.width
            spacing: Tokens.space

            Text {
                width: parent.width
                text: qsTr("Forget %1 and its password? The database itself stays as it is.").arg(page.backend.chosen.name ?? "")
                textFormat: Text.PlainText
                color: Tokens.text
                wrapMode: Text.Wrap
                font.pointSize: Tokens.textHint
            }
            Row {
                spacing: Tokens.space

                TextButton {
                    text: qsTr("Cancel")
                    onClicked: page.removing = false
                }
                TextButton {
                    primary: true
                    text: qsTr("Forget")
                    onClicked: page.backend.remove(page.backend.chosen.id)
                }
            }
        }
        Row {
            visible: page.chosen
            spacing: Tokens.space

            TextArea {
                id: search

                width: left.width - Tokens.toolWidth - Tokens.space
                singleLine: true
                tabMoves: true
                label: qsTr("Search")
                onTextChanged: page.backend.parts.search = text
            }
            IconButton {
                icon: "redo"
                label: qsTr("Read again")
                onActivated: page.backend.readParts()
            }
        }
    }
    ListView {
        id: parts

        visible: page.chosen
        y: left.height + Tokens.padSmall
        width: left.width
        height: parent.height - y
        clip: true
        model: page.backend.parts
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        activeFocusOnTab: true
        currentIndex: page.part
        highlightMoveDuration: 0
        Accessible.role: Accessible.List
        Accessible.name: qsTr("What is in it")
        Keys.onUpPressed: page.part = Math.max(0, page.part - 1)
        Keys.onDownPressed: page.part = Math.min(count - 1, page.part + 1)
        Keys.onReturnPressed: page.backend.openPart(page.part)

        delegate: Rectangle {
            id: entry

            required property int index
            // Named so that it is read again when the rows change.
            readonly property var values: page.backend.parts.count > index ? page.backend.parts.fields(index).map(field => field.value) : []
            readonly property string group: values[0] ?? ""

            width: ListView.view.width
            height: 28 * Tokens.scale
            radius: Tokens.radiusControl
            color: page.part === index ? Tokens.selected : (over.containsMouse ? Tokens.elevated : "transparent")
            Accessible.role: Accessible.ListItem
            Accessible.name: name.text

            Text {
                id: name

                x: Tokens.padSmall
                width: parent.width - 2 * x - amount.width - (amount.width > 0 ? Tokens.space : 0)
                height: parent.height
                verticalAlignment: Text.AlignVCenter
                text: (["", "public"].includes(entry.group) ? "" : entry.group + ".") + (entry.values[1] ?? "")
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                color: Tokens.text
                font.pointSize: Tokens.textBody
            }
            Text {
                id: amount

                anchors.right: parent.right
                anchors.rightMargin: Tokens.padSmall
                height: parent.height
                verticalAlignment: Text.AlignVCenter
                text: (entry.values[2] ?? "") === "view" ? qsTr("view") : (Number(entry.values[3]) > 0 ? Number(entry.values[3]).toLocaleString(Qt.locale(), "f", 0) : "")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
            }
            MouseArea {
                id: over

                anchors.fill: parent
                hoverEnabled: true
                onClicked: {
                    parts.forceActiveFocus();
                    page.part = entry.index;
                    page.editing = null;
                    page.backend.openPart(entry.index);
                }
            }
        }
        Text {
            visible: parts.count === 0
            width: parent.width
            text: page.backend.partsBusy ? qsTr("Reading…") : (page.backend.partsProblem !== "" ? page.backend.partsProblem : (page.backend.parts.all > 0 ? qsTr("Nothing found") : qsTr("Nothing in it")))
            textFormat: Text.PlainText
            color: page.backend.partsProblem !== "" ? Tokens.error : Tokens.muted
            wrapMode: Text.Wrap
            font.pointSize: Tokens.textHint
        }
    }

    Item {
        id: right

        x: left.width + Tokens.padLarge
        width: parent.width - x
        height: parent.height

        Loader {
            anchors.fill: parent
            active: page.editing !== null || page.backend.connections.length === 0

            sourceComponent: ConnectionForm {
                backend: page.backend
                values: page.editing ?? ({})
                onClosed: page.editing = null
            }
        }
        Text {
            visible: !page.chosen && page.editing === null && page.backend.connections.length > 0
            anchors.centerIn: parent
            text: qsTr("Choose a connection on the left")
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
        Item {
            visible: page.chosen && page.editing === null
            anchors.fill: parent

            TextArea {
                id: query

                width: parent.width
                height: Math.round(130 * Tokens.scale)
                monospace: true
                label: page.sql ? "SELECT …" : (page.kind === "redis" ? "GET key" : (page.kind === "mongodb" ? "db.getCollection(\"name\").find({})" : qsTr("topics, groups, describe TOPIC, read TOPIC 200")))
            }
            Row {
                id: buttons

                y: query.height + Tokens.padSmall
                spacing: Tokens.padSmall

                TextButton {
                    primary: true
                    icon: page.backend.busy ? "stop" : "play"
                    text: page.backend.busy ? qsTr("Stop") : qsTr("Run")
                    label: page.backend.busy ? qsTr("Stop") : qsTr("Run, Ctrl+Enter")
                    onClicked: page.backend.busy ? page.backend.stop() : page.run()
                }
                TextButton {
                    visible: page.kind !== "sqlite"
                    text: page.kind === "kafka" ? qsTr("Consumer groups") : (page.kind === "redis" ? qsTr("Server state") : qsTr("What runs now"))
                    onClicked: page.backend.showActivity()
                }
                TextButton {
                    visible: page.part >= 0
                    text: page.sql ? qsTr("Structure") : (page.kind === "mongodb" ? qsTr("Indexes") : (page.kind === "kafka" ? qsTr("Partitions") : qsTr("Time left")))
                    onClicked: page.backend.describePart(page.part)
                }
                PickList {
                    visible: page.backend.asked.length > 0
                    width: 130
                    title: qsTr("Asked before")
                    options: [
                        {
                            value: "",
                            label: qsTr("Asked before")
                        }
                    ].concat(page.backend.asked.map(text => ({
                                value: text,
                                label: text.replace(/\s+/g, " ")
                            })))
                    onChosen: value => {
                        if (value !== "")
                            query.text = value;
                    }
                }
            }
            Row {
                id: rowTools

                readonly property bool below: buttons.width + width + Tokens.padMedium > parent.width

                anchors.right: parent.right
                y: below ? buttons.y + buttons.height + Tokens.padSmall : buttons.y
                spacing: Tokens.padSmall

                TextArea {
                    width: 150
                    singleLine: true
                    tabMoves: true
                    label: qsTr("Search the rows")
                    onEdited: text => page.backend.rows.search = text
                }
                IconButton {
                    icon: "duplicate"
                    label: qsTr("Copy all rows as CSV")
                    enabled: page.backend.rows.all > 0
                    onActivated: page.backend.copyCsv()
                }
                IconButton {
                    icon: "download"
                    label: qsTr("Save all rows as CSV")
                    enabled: page.backend.rows.all > 0
                    onActivated: page.backend.saveCsv()
                }
            }
            Text {
                id: said

                y: (rowTools.below ? rowTools.y + rowTools.height : buttons.y + buttons.height) + Tokens.padSmall
                width: parent.width
                text: page.backend.busy ? qsTr("Asking…") : (page.backend.problem !== "" ? page.backend.problem : page.backend.note)
                textFormat: Text.PlainText
                color: page.backend.problem !== "" && !page.backend.busy ? Tokens.error : Tokens.muted
                wrapMode: Text.Wrap
                maximumLineCount: 6
                elide: Text.ElideRight
                font.pointSize: Tokens.textHint
                Accessible.role: Accessible.StatusBar
                Accessible.name: text
            }
            DevTable {
                id: answer

                y: said.y + Math.max(said.height, 14) + Tokens.padSmall
                width: parent.width - (whole.visible ? whole.width + Tokens.padMedium : 0)
                height: parent.height - y
                rows: page.backend.rows
                empty: page.backend.note === "" ? qsTr("Choose something on the left, or ask above") : qsTr("No rows")
                onCopied: text => page.tools.copy(text)
            }
            Card {
                id: whole

                visible: answer.row >= 0
                anchors.right: parent.right
                y: answer.y
                width: 280
                height: answer.height

                Flickable {
                    width: parent.width
                    height: whole.height - 2 * Tokens.padLarge
                    contentHeight: fields.implicitHeight
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds

                    ScrollThumb {}

                    Column {
                        id: fields

                        width: parent.width
                        spacing: Tokens.padSmall

                        Repeater {
                            model: answer.row >= 0 && answer.rows.count > 0 ? answer.rows.fields(answer.row) : []

                            Column {
                                id: field

                                required property var modelData

                                width: fields.width

                                Text {
                                    width: parent.width
                                    text: field.modelData.name
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    color: Tokens.muted
                                    font.pointSize: Tokens.textHint
                                }
                                TextEdit {
                                    width: parent.width
                                    text: page.tools.tidied(field.modelData.value.slice(0, 20000))
                                    textFormat: TextEdit.PlainText
                                    readOnly: true
                                    selectByMouse: true
                                    wrapMode: TextEdit.WrapAnywhere
                                    color: Tokens.text
                                    selectionColor: Tokens.focus
                                    font.pointSize: Tokens.textHint
                                    Accessible.role: Accessible.StaticText
                                    Accessible.name: text
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
