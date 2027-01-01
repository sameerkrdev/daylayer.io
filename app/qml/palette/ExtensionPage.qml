// SPDX-License-Identifier: GPL-3.0-or-later
// A page of an extension that is not a list (ADR 0033): a text with facts below it, or a form.
// `info` is PalettePage::cover: {kind: "detail", html, facts: [{label, value}]} or {kind: "form",
// title, fields, submit}. The HTML comes from answerHtml(), which leaves nothing in it that loads.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Rectangle {
    id: page

    property var info: ({})
    readonly property bool form: info.kind === "form"
    readonly property bool shown: form || info.kind === "detail"
    // "submit" with the values, or "link" with an address.
    signal happened(string event, var value)
    signal closed

    function scroll(pages) {
        reader.contentY = Math.max(0, Math.min(reader.contentHeight - reader.height, reader.contentY + pages * reader.height));
    }

    // From the search field.
    function handleKey(event) {
        const scrolls = {
            [Qt.Key_Up]: -0.2,
            [Qt.Key_Down]: 0.2,
            [Qt.Key_PageUp]: -0.9,
            [Qt.Key_PageDown]: 0.9
        };
        if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier))
            return false;
        if (event.key in scrolls) {
            page.scroll(scrolls[event.key]);
            return true;
        }
        if (page.form && [Qt.Key_Return, Qt.Key_Enter, Qt.Key_Tab].includes(event.key)) {
            fields.startEditing();
            return true;
        }
        return false;
    }

    function submit() {
        page.happened("submit", fields.values);
    }

    onInfoChanged: {
        reader.contentY = 0;
        if (info.kind === "form") // `form` may not have followed yet.
            Qt.callLater(fields.startEditing);
    }
    color: Tokens.surface
    Keys.onPressed: event => {
        const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
        if (enter && event.modifiers & Qt.ControlModifier)
            page.submit();
        else if (event.key === Qt.Key_Escape)
            page.closed();
        else
            return;
        event.accepted = true;
    }

    // The rows below get no mouse.
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
    }
    Flickable {
        id: reader

        anchors.fill: parent
        anchors.margins: Tokens.padLarge
        contentHeight: content.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollThumb {}

        Column {
            id: content

            width: reader.width
            spacing: Tokens.padMedium

            Text {
                visible: !page.form
                width: parent.width
                text: page.info.html ?? ""
                textFormat: Text.RichText
                wrapMode: Text.Wrap
                color: Tokens.text
                font.pointSize: Tokens.textBody
                Accessible.role: Accessible.StaticText
                Accessible.name: page.info.title ?? ""
                onLinkActivated: link => page.happened("link", link)

                HoverHandler {
                    enabled: parent.hoveredLink !== ""
                    cursorShape: Qt.PointingHandCursor
                }
            }
            Repeater {
                model: page.info.facts ?? []

                Item {
                    id: fact

                    required property var modelData

                    width: content.width
                    height: 26

                    Text {
                        id: factLabel

                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, parent.width / 2)
                        text: fact.modelData.label
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, parent.width - factLabel.width - Tokens.padMedium)
                        text: fact.modelData.value
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        color: Tokens.text
                        font.pointSize: Tokens.textHint
                    }
                }
            }
            FieldList {
                id: fields

                visible: page.form
                width: parent.width
                fields: page.info.fields ?? []
                onSubmitted: page.submit()
            }
            TextButton {
                visible: page.form
                primary: true
                text: page.info.submit ?? ""
                label: qsTr("%1 (Ctrl+Enter)").arg(text)
                onClicked: page.submit()
                Keys.onReturnPressed: event => {
                    page.submit();
                }
            }
        }
    }
}
