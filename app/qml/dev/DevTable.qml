// SPDX-License-Identifier: GPL-3.0-or-later
// A table with a heading to sort by, whose edges change the widths. A click or the arrow keys
// choose a cell; Ctrl+C copies it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: table

    required property TableRows rows
    property string empty: qsTr("Nothing here")
    property int row: -1
    property var held: null // What the chosen row says, to find it again.
    property int column: 0
    property var widths: ({}) // By column, once the user changed them.
    property var natural: []
    readonly property real lineHeight: 26 * Tokens.scale
    signal picked
    signal copied(string text)

    function widthOf(index: int): real {
        return widths[index] ?? natural[index] ?? 100;
    }
    function measure(): void {
        natural = rows.columns.map((name, index) => Math.max(56, Math.min(340, rows.letters(index) * letter.advanceWidth + 2 * Tokens.padSmall + 4)));
        view.forceLayout();
    }
    function choose(toRow: int, toColumn: int): void {
        if (rows.count === 0)
            return;
        row = Math.max(0, Math.min(rows.count - 1, toRow));
        held = rows.entry(row);
        column = Math.max(0, Math.min(rows.columns.length - 1, toColumn));
        view.positionViewAtCell(Qt.point(column, row), TableView.Contain);
        picked();
    }

    Component.onCompleted: measure()

    TextMetrics {
        id: letter

        text: "n"
        font.pointSize: Tokens.textHint
    }
    Connections {
        target: table.rows

        function onColumnsChanged(): void {
            table.widths = ({});
            table.row = -1;
            table.column = 0;
            table.natural = [];
            view.contentX = 0;
            view.contentY = 0;
        }
        function onViewChanged(): void {
            // Sorted, or read again: the same thing may be in another row.
            if (table.row >= 0)
                table.row = table.rows.find(table.held);
            // The first rows are here only now.
            if (table.natural.length === 0 || !view.moving)
                Qt.callLater(table.measure);
        }
    }

    Rectangle {
        id: heads

        width: parent.width
        height: table.lineHeight
        radius: Tokens.radiusControl / 2
        color: Tokens.fill
        clip: true

        Row {
            x: -view.contentX

            Repeater {
                model: table.rows.columns

                Item {
                    id: head

                    required property string modelData
                    required property int index
                    readonly property bool sorts: table.rows.sorted === index

                    width: table.widthOf(index)
                    height: table.lineHeight

                    Text {
                        anchors.fill: parent
                        anchors.leftMargin: Tokens.padSmall
                        anchors.rightMargin: Tokens.padSmall
                        text: head.modelData + (head.sorts ? (table.rows.upwards ? "  ▴" : "  ▾") : "")
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        verticalAlignment: Text.AlignVCenter
                        color: parent.activeFocus ? Tokens.focus : (head.sorts ? Tokens.text : Tokens.muted)
                        font.pointSize: Tokens.textHint
                        font.weight: Font.Medium
                    }
                    activeFocusOnTab: true
                    Accessible.role: Accessible.ColumnHeader
                    Accessible.name: qsTr("Sort by %1").arg(modelData)
                    Accessible.onPressAction: table.rows.sortWith(index)
                    Keys.onSpacePressed: table.rows.sortWith(index)
                    Keys.onReturnPressed: table.rows.sortWith(index)

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: table.rows.sortWith(head.index)
                    }
                    MouseArea {
                        property real from: 0

                        anchors.right: parent.right
                        width: 8
                        height: parent.height
                        cursorShape: Qt.SplitHCursor
                        preventStealing: true
                        onPressed: mouse => from = mouse.x
                        onPositionChanged: mouse => {
                            const next = Object.assign({}, table.widths);
                            next[head.index] = Math.max(40, head.width + mouse.x - from);
                            table.widths = next;
                            view.forceLayout();
                        }

                        Rectangle {
                            anchors.right: parent.right
                            width: 1
                            height: parent.height
                            color: Tokens.border
                        }
                    }
                }
            }
        }
    }
    TableView {
        id: view

        y: heads.height + 2
        width: parent.width
        height: parent.height - y
        clip: true
        model: table.rows
        boundsBehavior: Flickable.StopAtBounds
        columnWidthProvider: index => table.widthOf(index)
        rowHeightProvider: () => table.lineHeight
        activeFocusOnTab: true
        Accessible.role: Accessible.Table
        Accessible.name: qsTr("%1 rows").arg(table.rows.count)
        Keys.onPressed: event => {
            const page = Math.max(1, Math.floor(height / table.lineHeight) - 1);
            const move = ({
                    [Qt.Key_Up]: [-1, 0],
                    [Qt.Key_Down]: [1, 0],
                    [Qt.Key_Left]: [0, -1],
                    [Qt.Key_Right]: [0, 1],
                    [Qt.Key_PageUp]: [-page, 0],
                    [Qt.Key_PageDown]: [page, 0]
                })[event.key];
            if (move)
                table.choose(table.row + move[0], table.column + move[1]);
            else if (event.matches(StandardKey.Copy) && table.row >= 0)
                table.copied(table.rows.at(table.row, table.column));
            else
                return;
            event.accepted = true;
        }

        delegate: Rectangle {
            id: cell

            required property int row
            required property int column
            required property string words
            required property bool missing
            readonly property bool chosen: table.row === row

            implicitWidth: 100
            implicitHeight: table.lineHeight
            color: chosen ? Tokens.selected : (row % 2 ? Tokens.surface : Tokens.canvas)
            border.color: Tokens.focus
            border.width: chosen && table.column === column && view.activeFocus ? 1 : 0
            Accessible.role: Accessible.Cell
            Accessible.name: missing ? qsTr("no value") : words

            Text {
                anchors.fill: parent
                anchors.leftMargin: Tokens.padSmall
                anchors.rightMargin: Tokens.padSmall
                text: cell.missing ? "—" : cell.words
                textFormat: Text.PlainText
                color: cell.missing ? Tokens.muted : (cell.words === "running" ? "#30B158" : Tokens.text)
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
                font.pointSize: Tokens.textHint
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    view.forceActiveFocus();
                    table.choose(cell.row, cell.column);
                }
            }
        }
    }
    Text {
        visible: table.rows.count === 0
        anchors.centerIn: parent
        width: Math.min(implicitWidth, parent.width - 2 * Tokens.padLarge)
        text: table.rows.all > 0 ? qsTr("Nothing found") : table.empty
        textFormat: Text.PlainText
        color: Tokens.muted
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
        font.pointSize: Tokens.textBody
    }
}
