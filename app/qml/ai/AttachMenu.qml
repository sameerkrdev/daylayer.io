// SPDX-License-Identifier: GPL-3.0-or-later
// Chooses what goes along with the next message of a chat (AI-080, AI-082), for the chat window
// and the palette. Nothing is sent by it. It takes the keyboard while it is visible.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: menu

    required property var backend // An AiBackend.
    property string chatId
    property string kind: "" // "note", "clip" or "event" while one of those is chosen.
    readonly property var actions: [
        {
            what: "file",
            title: qsTr("A file"),
            details: qsTr("Text, a picture, a PDF or an office document")
        },
        {
            what: "selection",
            title: qsTr("Selected text"),
            details: qsTr("Of the app you were in")
        },
        {
            what: "note",
            title: qsTr("A note"),
            details: ""
        },
        {
            what: "clip",
            title: qsTr("Something copied"),
            details: qsTr("From the clipboard history")
        },
        {
            what: "event",
            title: qsTr("A calendar event"),
            details: ""
        },
        {
            what: "area",
            title: qsTr("An area of the screen"),
            details: qsTr("A picture that is never saved")
        },
        {
            what: "page",
            title: qsTr("The page in the browser"),
            details: qsTr("Its text, or what is selected in it")
        },
        {
            what: "window",
            title: qsTr("The window in front"),
            details: qsTr("A picture that is never saved")
        },
        {
            what: "screen",
            title: qsTr("The whole screen"),
            details: qsTr("A picture that is never saved")
        }
    ]
    readonly property var found: kind === "" ? actions.filter(entry => (entry.what !== "page" || (Preferences.browserEnabled && Preferences.browserPages)) && entry.title.toLowerCase().includes(search.text.toLowerCase())) : backend.offers(kind, search.text)
    signal closed

    function take(index) {
        const entry = found[index];
        if (!entry)
            return;
        if (kind !== "") {
            backend.attachOffer(chatId, index);
        } else if (entry.what === "file") {
            backend.attachFile(chatId);
        } else if (entry.what === "selection") {
            backend.attachSelection(chatId);
        } else if (entry.what === "page") {
            backend.attachPage(chatId);
        } else if (["area", "window", "screen"].includes(entry.what)) {
            backend.attachScreen(chatId, entry.what);
        } else {
            search.clear();
            kind = entry.what;
            list.currentIndex = 0;
            return;
        }
        closed();
    }

    onVisibleChanged: if (visible) {
        kind = "";
        search.clear();
        list.currentIndex = 0;
        search.forceActiveFocus();
    }

    implicitWidth: 340
    implicitHeight: 300
    radius: Tokens.radiusCard
    color: Tokens.surface
    border.color: Tokens.border

    TextInput {
        id: search

        x: Tokens.padMedium
        width: parent.width - 2 * x
        height: 40
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        color: Tokens.text
        selectionColor: Tokens.focus
        selectedTextColor: Tokens.surface
        font.pointSize: Tokens.textBody
        Accessible.role: Accessible.EditableText
        Accessible.name: menu.kind === "" ? qsTr("What to attach") : qsTr("Search")
        onTextEdited: list.currentIndex = 0
        Keys.onUpPressed: list.decrementCurrentIndex()
        Keys.onDownPressed: list.incrementCurrentIndex()
        Keys.onEscapePressed: {
            if (menu.kind !== "")
                menu.kind = "";
            else
                menu.closed();
        }
        onAccepted: menu.take(list.currentIndex)

        Text {
            visible: search.text === ""
            anchors.verticalCenter: parent.verticalCenter
            text: search.Accessible.name
            color: Tokens.muted
            font: search.font
            Accessible.ignored: true
        }
    }
    Divider {
        y: 40
        width: parent.width
    }
    ListView {
        id: list

        x: Tokens.space
        y: 41 + Tokens.space
        width: parent.width - 2 * x
        height: parent.height - y - Tokens.space
        clip: true
        model: menu.found
        highlightMoveDuration: 0
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        Accessible.role: Accessible.List
        Accessible.name: qsTr("What to attach")

        delegate: Rectangle {
            id: row

            required property var modelData
            required property int index

            width: ListView.view.width
            height: 42
            radius: Tokens.radiusControl
            color: ListView.isCurrentItem ? Tokens.selected : "transparent"
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.title
            Accessible.description: modelData.details

            Column {
                x: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - 2 * x

                Text {
                    width: parent.width
                    text: row.modelData.title
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                }
                Text {
                    visible: text !== ""
                    width: parent.width
                    text: row.modelData.details
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onPositionChanged: list.currentIndex = row.index
                onClicked: menu.take(row.index)
            }
        }
    }
    Text {
        visible: list.count === 0
        anchors.centerIn: parent
        text: qsTr("Nothing found")
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }
}
