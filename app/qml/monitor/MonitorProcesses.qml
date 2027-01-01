// SPDX-License-Identifier: GPL-3.0-or-later
// The running programs: find, sort, group, look closer, and end one of the user's own after a
// question. Up and Down choose, Delete ends, Shift+Delete forces.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: page

    required property ProcessTable processes
    property string chosen // The key of a row; rows move, so not its place.
    property bool chosenOwn: false
    property string asking // "end" or "force" while the question is open.
    property string said
    property var facts: []
    readonly property var columns: [
        {
            by: "name",
            title: qsTr("Name"),
            width: 0
        },
        {
            by: "id",
            title: qsTr("Number"),
            width: 80
        },
        {
            by: "processor",
            title: qsTr("Processor"),
            width: 90
        },
        {
            by: "memory",
            title: qsTr("Memory"),
            width: 90
        }
    ]
    readonly property real nameWidth: list.width - 80 - 90 - 90 - 2 * Tokens.padSmall

    function choose(entry: var): void {
        chosen = entry.key;
        chosenOwn = entry.own;
        asking = "";
        said = "";
        facts = processes.details(entry.key);
    }
    function ask(what: string): void {
        if (chosen === "" || !chosenOwn)
            return;
        asking = what;
        no.forceActiveFocus();
    }
    function answer(yes: bool): void {
        if (yes)
            said = processes.end(chosen, asking === "force");
        asking = "";
        list.forceActiveFocus();
    }

    Row {
        id: tools

        width: parent.width
        spacing: Tokens.padSmall

        TextArea {
            width: parent.width - shapes.width - 2 * parent.spacing - everyone.width
            singleLine: true
            tabMoves: true
            label: qsTr("Search by name or number")
            onEdited: text => page.processes.search = text
        }
        Segmented {
            id: shapes

            options: [
                {
                    value: "list",
                    label: qsTr("List")
                },
                {
                    value: "apps",
                    label: qsTr("By app")
                },
                {
                    value: "tree",
                    label: qsTr("Tree")
                }
            ]
            current: page.processes.shape
            onChosen: value => page.processes.shape = value
        }
        IconButton {
            id: everyone

            text: qsTr("Everyone's")
            label: qsTr("Also show the programs of the system and of other users")
            checked: page.processes.everyone
            bordered: true
            onActivated: page.processes.everyone = !page.processes.everyone
        }
    }
    Row {
        id: heads

        x: Tokens.padSmall
        y: tools.height + Tokens.padMedium
        height: 26

        Repeater {
            model: page.columns

            Text {
                id: head

                required property var modelData
                required property int index
                readonly property bool sorts: page.processes.sortBy === modelData.by

                width: index === 0 ? page.nameWidth : modelData.width
                height: parent.height
                text: modelData.title + (sorts ? (page.processes.upwards ? "  ▴" : "  ▾") : "")
                color: activeFocus ? Tokens.focus : (sorts ? Tokens.text : Tokens.muted)
                horizontalAlignment: index === 0 ? Text.AlignLeft : Text.AlignRight
                verticalAlignment: Text.AlignVCenter
                font.pointSize: Tokens.textHint
                font.weight: Font.Medium
                activeFocusOnTab: true
                Accessible.role: Accessible.ColumnHeader
                Accessible.name: qsTr("Sort by %1").arg(modelData.title)
                Accessible.onPressAction: page.processes.sortWith(modelData.by)
                Keys.onSpacePressed: page.processes.sortWith(modelData.by)
                Keys.onReturnPressed: page.processes.sortWith(modelData.by)

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: page.processes.sortWith(head.modelData.by)
                }
            }
        }
    }
    ListView {
        id: list

        y: heads.y + heads.height
        width: parent.width
        height: details.y - y - (details.height > 0 ? Tokens.padSmall : 0)
        clip: true
        model: page.processes
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        reuseItems: true
        highlightMoveDuration: 0
        activeFocusOnTab: true
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Running programs")
        // The choice stays with the program when the rows change places.
        onActiveFocusChanged: if (activeFocus && currentIndex < 0)
            currentIndex = 0
        Keys.onUpPressed: {
            decrementCurrentIndex();
            chooseCurrent();
        }
        Keys.onDownPressed: {
            incrementCurrentIndex();
            chooseCurrent();
        }
        Keys.onDeletePressed: event => page.ask(event.modifiers & Qt.ShiftModifier ? "force" : "end")

        function chooseCurrent(): void {
            if (currentItem)
                page.choose((currentItem as ProcessRow).entry);
        }

        delegate: ProcessRow {
            id: row

            width: ListView.view.width
            nameWidth: page.nameWidth
            widths: page.columns.slice(1).map(column => column.width)
            current: entry.key === page.chosen
            onPicked: {
                list.currentIndex = row.index;
                list.forceActiveFocus();
                page.choose(row.entry);
            }
        }
    }
    Text {
        visible: list.count === 0
        anchors.centerIn: list
        text: qsTr("Nothing found")
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }

    Card {
        id: details

        visible: page.chosen !== ""
        y: page.height - height
        width: parent.width
        height: visible ? inside.height + 2 * Tokens.padLarge : 0

        Column {
            id: inside

            width: parent.width
            spacing: Tokens.padSmall

            Repeater {
                model: page.asking === "" ? page.facts : []

                Text {
                    required property var modelData

                    width: inside.width
                    text: modelData.name + ": " + modelData.value
                    textFormat: Text.PlainText
                    color: Tokens.text
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    wrapMode: Text.WrapAnywhere
                    font.pointSize: Tokens.textHint
                }
            }
            Text {
                visible: text !== ""
                width: parent.width
                text: page.asking !== "" ? page.processes.warning(page.chosen, page.asking === "force") : (page.said !== "" ? page.said : (page.chosenOwn ? "" : qsTr("This one is not yours, so it cannot be ended here.")))
                textFormat: Text.PlainText
                color: Tokens.text
                wrapMode: Text.Wrap
                font.pointSize: Tokens.textBody
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
            Row {
                spacing: Tokens.padSmall

                TextButton {
                    visible: page.asking === ""
                    enabled: page.chosenOwn
                    text: qsTr("End…")
                    onClicked: page.ask("end")
                }
                TextButton {
                    visible: page.asking === ""
                    enabled: page.chosenOwn
                    text: qsTr("Force to end…")
                    onClicked: page.ask("force")
                }
                TextButton {
                    visible: page.asking === ""
                    icon: "folder"
                    text: qsTr("Show its folder")
                    onClicked: page.said = page.processes.openFolder(page.chosen)
                }
                TextButton {
                    id: no

                    visible: page.asking !== ""
                    text: qsTr("Cancel")
                    onClicked: page.answer(false)
                    Keys.onEscapePressed: page.answer(false)
                }
                TextButton {
                    visible: page.asking !== ""
                    primary: true
                    text: page.asking === "force" ? qsTr("Force to end") : qsTr("End")
                    onClicked: page.answer(true)
                    Keys.onEscapePressed: page.answer(false)
                }
            }
        }
    }
}
