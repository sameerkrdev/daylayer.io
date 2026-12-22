// SPDX-License-Identifier: GPL-3.0-or-later
// The translation window (see translate_window.h): the text on the left, its translation on the
// right, each with its language. Ctrl+Enter translates, and pastes the translation once it is
// there; Ctrl+Shift+C copies it, Ctrl+Shift+S swaps the languages, Escape closes.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property TranslateBackend backend
    property string from
    property string to
    property bool now: false // Translates as soon as it opens.
    property bool pairSaved: false
    readonly property bool offline: Preferences.translateWith === "offline"
    // While typing, after a pause: as it is on this computer, or with the user's consent.
    readonly property bool live: offline || Preferences.translateLive
    property string asked // The text that `backend.result` is a translation of.
    readonly property bool done: backend.result !== "" && !backend.busy && asked === source.text
    // The last translation; it stays, greyed, while its text is changed, until a language is.
    readonly property string shown: asked === "" ? "" : backend.result
    readonly property bool choosing: fromList.open || toList.open

    function count(text: string): string {
        const words = text.trim() === "" ? 0 : text.trim().split(/\s+/).length;
        return qsTr("%1 characters, %2 words").arg(text.length).arg(words);
    }
    function translate(): void {
        asked = source.text;
        backend.translate(source.text, from, to);
    }
    function act(): void {
        if (done)
            backend.use(backend.result);
        else
            translate();
    }
    function swap(): void {
        const now = from === "auto" ? backend.languageOf(source.text) : from;
        const text = done ? backend.result : source.text;
        from = to;
        to = now;
        source.text = text;
        asked = "";
    }

    title: qsTr("Translate")
    width: 760
    height: 420
    minimumWidth: 560
    minimumHeight: 320
    color: Tokens.canvas
    visible: false

    onFromChanged: asked = ""
    onToChanged: asked = ""
    Component.onCompleted: {
        from = backend.from;
        to = backend.to;
        source.text = backend.text;
        source.startEditing();
        source.selectAll();
        if (now)
            translate();
    }

    Connections {
        target: root.backend

        function onTextChanged(): void {
            if (source.text === "") {
                source.text = root.backend.text;
                source.selectAll();
            }
        }
    }
    Timer {
        id: pause

        interval: root.offline ? 900 : 1500
        // A long text would use up MyMemory's day: that one waits for Ctrl+Enter.
        onTriggered: if (root.live && source.text.trim().length > 1 && source.text !== root.asked && (root.offline || source.text.length <= 500))
            root.translate()
    }
    Shortcut {
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        onActivated: root.act()
    }
    Shortcut {
        sequence: "Ctrl+Shift+C"
        enabled: root.done
        onActivated: root.backend.copy(root.backend.result)
    }
    Shortcut {
        sequence: "Ctrl+Shift+S"
        onActivated: root.swap()
    }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (root.choosing)
                fromList.open = toList.open = false;
            else
                root.close();
        }
    }

    Item {
        id: head

        z: 1
        x: Tokens.padLarge
        y: Tokens.padLarge
        width: parent.width - 2 * x
        height: 30

        PickList {
            id: fromList

            title: qsTr("Translate from")
            options: root.backend.languages
            current: root.from
            onChosen: value => root.from = value
            onOpenChanged: if (open)
                toList.open = false
        }
        IconButton {
            anchors.right: right.left
            anchors.rightMargin: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            icon: "swap"
            label: qsTr("Swap the languages (Ctrl+Shift+S)")
            onActivated: root.swap()
        }
        Item {
            id: right

            x: parent.width / 2 + Tokens.padSmall / 2
            width: parent.width - x
            height: parent.height

            PickList {
                id: toList

                title: qsTr("Translate into")
                options: root.backend.languages.slice(1)
                current: root.to
                onChosen: value => root.to = value
                onOpenChanged: if (open)
                    fromList.open = false
            }
        }
    }

    TextArea {
        id: source

        anchors.top: head.bottom
        anchors.topMargin: Tokens.padSmall
        anchors.bottom: counts.top
        anchors.bottomMargin: Tokens.space
        x: Tokens.padLarge
        width: (parent.width - 2 * x - Tokens.padSmall) / 2
        wraps: true
        tabMoves: true
        label: qsTr("Text to translate")
        onEdited: pause.restart()
    }
    Rectangle {
        id: target

        anchors.top: source.top
        anchors.bottom: source.bottom
        x: source.x + source.width + Tokens.padSmall
        width: source.width
        radius: Tokens.radiusControl
        color: Tokens.surface
        border.color: Tokens.border

        Flickable {
            anchors.fill: parent
            anchors.margins: Tokens.padSmall
            contentHeight: translation.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            TextEdit {
                id: translation

                width: parent.width
                readOnly: true
                selectByMouse: true
                activeFocusOnTab: true
                text: {
                    if (root.backend.busy)
                        return qsTr("Translating…");
                    if (root.backend.problem !== "" && root.asked === source.text)
                        return root.backend.problem;
                    return root.shown;
                }
                textFormat: TextEdit.PlainText
                color: root.done ? Tokens.text : Tokens.muted
                selectionColor: Tokens.focus
                selectedTextColor: Tokens.surface
                font.pointSize: Tokens.textBody
                wrapMode: TextEdit.Wrap
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Translation")
                Accessible.description: text
            }
        }
        Text {
            visible: translation.text === ""
            anchors.fill: parent
            anchors.margins: Tokens.padSmall
            text: root.offline ? qsTr("Type, or press Ctrl+Enter. Argos Translate translates on this computer; the text goes nowhere.") : (root.live ? qsTr("What you type goes to MyMemory (mymemory.translated.net) whenever you pause. Settings, Web turns that off.") : qsTr("Press Ctrl+Enter to translate. The text then goes to MyMemory (mymemory.translated.net), and never while you type."))
            color: Tokens.muted
            font.pointSize: Tokens.textBody
            wrapMode: Text.Wrap
        }
    }

    Item {
        id: counts

        anchors.bottom: foot.top
        anchors.bottomMargin: Tokens.padSmall
        x: Tokens.padLarge
        width: parent.width - 2 * x
        height: sourceCount.implicitHeight

        Text {
            id: sourceCount

            text: root.count(source.text)
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        Text {
            visible: root.shown !== ""
            x: target.x - counts.x
            text: (root.backend.guessed !== "" ? qsTr("From %1, a guess.").arg(root.backend.guessed) + " " : "") + root.count(root.shown)
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }

    Item {
        id: foot

        anchors.bottom: parent.bottom
        anchors.bottomMargin: Tokens.padLarge
        x: Tokens.padLarge
        width: parent.width - 2 * x
        height: 30

        TextButton {
            readonly property bool kept: root.pairSaved >= 0 && root.backend.hasPair(root.from, root.to) // Read again after a click.

            enabled: root.from !== "auto" && root.from !== root.to && !kept
            text: kept ? qsTr("Saved as a command") : qsTr("Save this pair as a command")
            onClicked: {
                root.backend.savePair(root.from, root.to);
                root.pairSaved = !root.pairSaved;
            }
        }
        Row {
            anchors.right: parent.right
            spacing: Tokens.padSmall

            TextButton {
                visible: root.backend.install !== "" && root.asked === source.text
                text: qsTr("Copy the command")
                onClicked: root.backend.copy(root.backend.install)
            }
            TextButton {
                visible: root.done && root.backend.canType
                text: qsTr("Copy")
                onClicked: root.backend.copy(root.backend.result)
            }
            TextButton {
                primary: true
                enabled: !root.backend.busy
                text: root.done ? (root.backend.canType ? qsTr("Paste") : qsTr("Copy")) : qsTr("Translate")
                onClicked: root.act()
            }
        }
    }
}
