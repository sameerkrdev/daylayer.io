// SPDX-License-Identifier: GPL-3.0-or-later
// The translation window (see translate_window.h): the languages on top, the text, and its
// translation below. Ctrl+Enter translates, and pastes or copies the translation once it is there;
// Ctrl+S swaps the languages, Ctrl+P and Ctrl+Shift+P choose them, Ctrl+K lists what can be done.
// Escape empties the text, then closes.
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
    readonly property bool pastes: backend.canType && Preferences.translatePrimary !== "copy"
    readonly property var actions: {
        const list = [
            {
                id: "act",
                title: done ? (pastes ? qsTr("Paste the translation") : qsTr("Copy the translation")) : qsTr("Translate"),
                icon: done ? "clipboard" : "text",
                keys: "Ctrl+Enter"
            }
        ];
        const add = (id, title, icon, keys) => list.push({
                id,
                title,
                icon,
                keys
            });
        if (done && backend.canType)
            add(pastes ? "copy" : "paste", pastes ? qsTr("Copy the translation") : qsTr("Paste the translation"), "clipboard", "Ctrl+Shift+C");
        add("swap", qsTr("Swap the languages"), "swap", "Ctrl+S");
        add("from", qsTr("Translate from…"), "text", "Ctrl+P");
        add("to", qsTr("Translate into…"), "text", "Ctrl+Shift+P");
        if (from !== "auto" && from !== to && !(pairSaved >= 0 && backend.hasPair(from, to))) // Read again after a click.
            add("pair", qsTr("Save this pair as a command"), "plus", "");
        return list;
    }

    function count(text: string): string {
        const words = text.trim() === "" ? 0 : text.trim().split(/\s+/).length;
        return qsTr("%1 characters, %2 words").arg(text.length).arg(words);
    }
    function translate(): void {
        asked = source.text;
        backend.translate(source.text, from, to);
    }
    function run(id: string): void {
        if (id === "act" && !done) {
            if (!backend.busy)
                translate();
        } else if (id === "paste" || (id === "act" && pastes)) {
            backend.use(backend.result);
        } else if (id === "copy" || id === "act") {
            backend.copy(backend.result);
            close();
        } else if (id === "swap") {
            swap();
        } else if (id === "from") {
            fromList.open = true;
        } else if (id === "to") {
            toList.open = true;
        } else if (id === "pair") {
            backend.savePair(from, to);
            pairSaved = !pairSaved;
        }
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
    width: 750
    height: 480
    minimumWidth: 480
    minimumHeight: 360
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
        onActivated: root.run("act")
    }
    Shortcut {
        sequence: "Ctrl+Shift+C"
        enabled: root.done
        onActivated: root.run(root.pastes || !root.backend.canType ? "copy" : "paste")
    }
    Shortcut {
        sequences: ["Ctrl+S", "Ctrl+Shift+S"]
        onActivated: root.swap()
    }
    Shortcut {
        sequence: "Ctrl+P"
        onActivated: root.run("from")
    }
    Shortcut {
        sequence: "Ctrl+Shift+P"
        onActivated: root.run("to")
    }
    Shortcut {
        sequence: "Ctrl+K"
        enabled: !menu.visible
        onActivated: menu.start()
    }
    Shortcut {
        sequence: "Escape"
        enabled: !menu.visible
        onActivated: {
            if (root.choosing)
                fromList.open = toList.open = false;
            else if (source.text !== "")
                source.text = "";
            else
                root.close();
        }
    }

    Row {
        id: head

        z: 1
        y: Tokens.padMedium
        height: 30
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: Tokens.padSmall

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
            anchors.verticalCenter: parent.verticalCenter
            icon: "swap"
            label: qsTr("Swap the languages (Ctrl+S)")
            onActivated: root.swap()
        }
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

    TextArea {
        id: source

        anchors.top: head.bottom
        anchors.topMargin: Tokens.padMedium
        x: Tokens.padLarge
        width: parent.width - 2 * x
        height: (foot.y - y - Tokens.padMedium) / 2 - sourceCount.height - Tokens.padSmall
        wraps: true
        tabMoves: true
        label: qsTr("Text to translate")
        onEdited: pause.restart()
    }
    Rectangle {
        id: target

        anchors.top: sourceCount.bottom
        anchors.topMargin: Tokens.padSmall
        height: source.height
        x: source.x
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

            ScrollThumb {}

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
            text: root.offline ? qsTr("Type, or press Ctrl+Enter. Argos Translate translates on this computer; the text goes nowhere.") : (root.live ? qsTr("What you type goes to MyMemory (mymemory.translated.net) whenever you pause. Settings, Translator turns that off.") : qsTr("Press Ctrl+Enter to translate. The text then goes to MyMemory (mymemory.translated.net), and never while you type."))
            color: Tokens.muted
            font.pointSize: Tokens.textBody
            wrapMode: Text.Wrap
        }
    }

    Text {
        id: sourceCount

        anchors.top: source.bottom
        anchors.topMargin: Tokens.space
        x: source.x
        text: root.count(source.text) + (root.backend.guessed !== "" && root.shown !== "" ? ". " + qsTr("From %1, a guess.").arg(root.backend.guessed) : "")
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }
    Text {
        visible: root.shown !== ""
        anchors.top: target.bottom
        anchors.topMargin: Tokens.space
        x: source.x
        text: root.count(root.shown)
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }

    Item {
        id: foot

        anchors.bottom: parent.bottom
        anchors.bottomMargin: Tokens.padLarge
        x: Tokens.padLarge
        width: parent.width - 2 * x
        height: 30

        Row {
            anchors.right: parent.right
            spacing: Tokens.padSmall

            TextButton {
                visible: root.backend.install !== "" && root.asked === source.text
                text: qsTr("Copy the command")
                onClicked: root.backend.copy(root.backend.install)
            }
            UseInButton {
                path: root.backend.result
                kind: root.done ? "text" : ""
                without: "translate"
            }
            TextButton {
                quiet: true
                text: qsTr("Actions") + "  Ctrl K"
                label: qsTr("Actions (Ctrl+K)")
                onClicked: menu.start()
            }
            TextButton {
                primary: true
                enabled: !root.backend.busy
                text: root.done ? (root.pastes ? qsTr("Paste") : qsTr("Copy")) : qsTr("Translate")
                onClicked: root.run("act")
            }
        }
    }
    PaletteActions {
        id: menu

        function start(): void {
            open(root.actions, qsTr("Translate"));
            forceActiveFocus();
        }

        z: 3
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padSmall
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Tokens.padSmall
        ownKeys: true
        mostHeight: root.height - 2 * Tokens.padMedium
        Keys.onShortcutOverride: event => event.accepted = true
        Keys.onPressed: event => event.accepted = handleKey(event, "")
        onVisibleChanged: if (!visible)
            source.startEditing()
        onChosen: index => {
            const id = actions[index].id;
            visible = false;
            root.run(id);
        }
    }
}
