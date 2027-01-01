// SPDX-License-Identifier: GPL-3.0-or-later
// Work on texts: change one, try a regular expression, or compare two.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: page

    required property DevTools tools
    property string mode: "change"
    property string tool: "Format JSON"
    property bool anyCase: false
    property string result
    property var found: ({})
    property var lines: []

    function work(): void {
        if (mode === "change")
            result = tools.changed(tool, first.text);
        else if (mode === "regex")
            found = tools.matches(pattern.text, first.text, anyCase, replacement.text);
        else
            lines = tools.compared(first.text, second.text);
    }

    onModeChanged: work()
    onToolChanged: work()
    onAnyCaseChanged: work()

    Timer {
        id: soon

        interval: 200
        onTriggered: page.work()
    }

    Row {
        id: bar

        width: parent.width
        spacing: Tokens.padSmall

        Segmented {
            id: modes

            options: [
                {
                    value: "change",
                    label: qsTr("Change")
                },
                {
                    value: "regex",
                    label: qsTr("Regular expression")
                },
                {
                    value: "compare",
                    label: qsTr("Compare")
                }
            ]
            current: page.mode
            onChosen: value => page.mode = value
        }
        PickList {
            visible: page.mode === "change"
            title: qsTr("What to do")
            options: page.tools.textTools
            current: page.tool
            onChosen: value => page.tool = value
        }
        TextArea {
            id: pattern

            visible: page.mode === "regex"
            width: (bar.width - modes.width - anyCaseButton.width - 3 * Tokens.padSmall) * 0.6
            singleLine: true
            tabMoves: true
            monospace: true
            label: qsTr("Expression, such as (\\w+)@(\\w+)")
            onTextChanged: soon.restart()
        }
        TextArea {
            id: replacement

            visible: page.mode === "regex"
            width: (bar.width - modes.width - anyCaseButton.width - 3 * Tokens.padSmall) * 0.4
            singleLine: true
            tabMoves: true
            monospace: true
            label: qsTr("Replace with, such as \\2")
            onTextChanged: soon.restart()
        }
        IconButton {
            id: anyCaseButton

            visible: page.mode === "regex"
            text: "Aa"
            label: qsTr("Treat small and capital letters alike")
            checked: page.anyCase
            bordered: true
            onActivated: page.anyCase = !page.anyCase
        }
    }

    TextArea {
        id: first

        y: bar.height + Tokens.padMedium
        width: (parent.width - Tokens.padMedium) / 2
        height: page.mode === "compare" ? (parent.height - y - Tokens.padMedium) * 0.4 : parent.height - y
        monospace: true
        label: page.mode === "compare" ? qsTr("Before") : qsTr("Text")
        onTextChanged: soon.restart()
    }
    TextArea {
        id: second

        visible: page.mode === "compare"
        x: first.width + Tokens.padMedium
        y: first.y
        width: first.width
        height: first.height
        monospace: true
        label: qsTr("After")
        onTextChanged: soon.restart()
    }
    TextArea {
        visible: page.mode === "change"
        x: first.width + Tokens.padMedium
        y: first.y
        width: first.width
        height: first.height
        monospace: true
        label: first.text === "" ? qsTr("Result") : qsTr("This does not fit the text")
        text: page.result

        IconButton {
            visible: page.result !== ""
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Tokens.space
            icon: "duplicate"
            label: qsTr("Copy the result")
            onActivated: page.tools.copy(page.result)
        }
    }
    ListView {
        visible: page.mode === "regex"
        x: first.width + Tokens.padMedium
        y: first.y
        width: first.width
        height: first.height - (replaced.visible ? replaced.height + Tokens.padSmall : 0)
        clip: true
        spacing: Tokens.space
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        model: page.found.matches ?? []

        header: Text {
            width: ListView.view.width
            bottomPadding: Tokens.padSmall
            text: page.found.problem !== undefined ? page.found.problem : qsTr("%1 matches").arg((page.found.matches ?? []).length)
            textFormat: Text.PlainText
            color: page.found.problem !== undefined ? Tokens.error : Tokens.muted
            wrapMode: Text.Wrap
            font.pointSize: Tokens.textHint
        }
        delegate: Card {
            id: match

            required property var modelData

            width: ListView.view.width

            Column {
                width: parent.width
                spacing: Tokens.space

                Text {
                    width: parent.width
                    text: match.modelData.text
                    textFormat: Text.PlainText
                    wrapMode: Text.WrapAnywhere
                    maximumLineCount: 6
                    color: Tokens.text
                    font.family: "monospace"
                    font.pointSize: Tokens.textBody
                }
                Text {
                    width: parent.width
                    text: [qsTr("at %1").arg(match.modelData.at)].concat(match.modelData.groups.map((group, index) => (index + 1) + ": " + group)).join("   ")
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }
        }
    }
    TextArea {
        id: replaced

        visible: page.mode === "regex" && page.found.replaced !== undefined
        x: first.width + Tokens.padMedium
        anchors.bottom: parent.bottom
        width: first.width
        height: page.height * 0.35
        monospace: true
        label: qsTr("Replaced")
        text: page.found.replaced ?? ""
    }
    ListView {
        id: compared

        visible: page.mode === "compare"
        y: first.y + first.height + Tokens.padMedium
        width: parent.width
        height: parent.height - y
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        model: page.lines

        delegate: Rectangle {
            id: line

            required property var modelData
            readonly property bool gone: modelData.kind === "gone"
            readonly property bool added: modelData.kind === "new"

            width: ListView.view.width
            height: words.height
            color: gone ? "#33FF453A" : (added ? "#3330D158" : "transparent")
            Accessible.role: Accessible.StaticText
            Accessible.name: (gone ? qsTr("Gone: ") : (added ? qsTr("New: ") : "")) + modelData.text

            Text {
                id: words

                x: Tokens.padSmall
                width: parent.width - 2 * x
                text: (line.gone ? "− " : (line.added ? "+ " : "  ")) + line.modelData.text
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                color: Tokens.text
                font.family: "monospace"
                font.pointSize: Tokens.textHint
            }
        }
    }
}
