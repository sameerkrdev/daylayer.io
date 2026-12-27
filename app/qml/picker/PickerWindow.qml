// SPDX-License-Identifier: GPL-3.0-or-later
// The emoji, clipboard and snippet picker (see picker.h), as Windows' Win+. and Win+V, one at a time:
// a search field that keeps the keyboard, then an emoji grid with its groups and skin tones, the
// clipboard history as cards with a filter by kind, or the snippets. Arrows choose, Enter picks,
// Shift+Enter gathers several to paste together, Ctrl+Enter copies, Ctrl+1 to 9 pick one of the first nine, Ctrl+K shows what else can be done
// with the chosen emoji or clip, Tab goes to the next kind or group, Escape closes.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property PickerBackend backend
    property string tab: "emoji" // Or "clipboard", "snippets".
    property int group: 0
    property string clipKind: "" // "text", "link", "colour", "picture"; empty for all.
    property var asking: null // The snippet whose arguments are being typed.
    property int argumentIndex: 0
    property var argumentValues: ({})
    property string deleting: "" // The snippet whose delete button was pressed once.
    property bool choosingTone: false
    property var menu: [] // The actions menu (Ctrl+K): [{id, label, keys}]; empty when closed.
    property int menuIndex: 0
    property string confirming: "" // A delete in the menu that waits for Enter again.
    // While the search field takes a name or words: {id, label, key, query}, `query` being the
    // search to go back to.
    property var entering: null
    // Chosen with Shift+Enter, to be pasted together: emoji as {base, text}, or keys of clips.
    property var gathered: []
    property string editing: "" // The key of the clip whose text is edited before pasting.
    readonly property string query: entering ? entering.query : search.text
    readonly property int shownGroup: group < 0 && !backend.hasFrequent ? 0 : group
    readonly property var groupButtons: (backend.hasFrequent ? [
            {
                name: qsTr("Frequently used"),
                icon: "🕘",
                value: -1
            }
        ] : []).concat(backend.groups.map((item, index) => ({
                name: item.name,
                icon: item.icon,
                value: index
            })))
    readonly property var toneNames: [qsTr("No skin tone"), qsTr("Light skin tone"), qsTr("Medium-light skin tone"), qsTr("Medium skin tone"), qsTr("Medium-dark skin tone"), qsTr("Dark skin tone")]
    readonly property bool emojiTab: tab === "emoji"
    readonly property bool clipsTab: tab === "clipboard"
    readonly property bool snippetsTab: tab === "snippets"
    readonly property var kinds: [
        {
            value: "",
            label: qsTr("All"),
            icon: "grid"
        },
        {
            value: "text",
            label: qsTr("Text"),
            icon: "text"
        },
        {
            value: "link",
            label: qsTr("Links"),
            icon: "link"
        },
        {
            value: "picture",
            label: qsTr("Pictures"),
            icon: "image"
        },
        {
            value: "colour",
            label: qsTr("Colours"),
            icon: "picker"
        },
        {
            value: "files",
            label: qsTr("Files"),
            icon: "folder"
        }
    ]
    readonly property var tones: ["✋", "✋🏻", "✋🏼", "✋🏽", "✋🏾", "✋🏿"]
    // Read again with each revision. The compiler drops a property that is read but not used.
    readonly property var emoji: backend.revision >= 0 ? backend.findEmoji(query, shownGroup, Preferences.emojiTone) : []
    readonly property var clips: backend.revision >= 0 ? backend.findClips(query, clipKind) : []
    readonly property var snippets: backend.revision >= 0 && !asking ? backend.findSnippets(search.text) : []
    readonly property var currentEmoji: emoji[grid.currentIndex] ?? null
    readonly property var currentClip: clips[list.currentIndex] ?? null
    readonly property var currentSnippet: snippets[snippetList.currentIndex] ?? null
    readonly property var askingFor: asking ? asking.arguments[argumentIndex] : null
    // The options of what is asked for that have what was typed; none when it has no options.
    readonly property var options: askingFor ? askingFor.options.filter(option => option.toLowerCase().includes(search.text.trim().toLowerCase())) : []

    // `other`: copy an emoji, or do with a clip what Enter does not.
    function pickCurrent(other) {
        if (gathered.length > 0) {
            if (emojiTab)
                backend.pickAllEmoji(gathered.map(item => item.base), gathered.map(item => item.text).join(""), other);
            else
                backend.pickJoined(gathered, (Preferences.clipboardPrimary === "copy") !== other);
        } else if (emojiTab && currentEmoji) {
            backend.pickEmoji(currentEmoji.base, currentEmoji.text, other);
        } else if (clipsTab && currentClip) {
            backend.pickClip(currentClip.key, other);
        } else if (snippetsTab && asking) {
            argumentValues[askingFor.name] = options[optionList.currentIndex] ?? search.text;
            if (argumentIndex + 1 < asking.arguments.length) {
                argumentIndex += 1;
                search.clear();
            } else {
                useSnippet(asking.name, argumentValues, other);
            }
        } else if (snippetsTab && currentSnippet) {
            pickSnippet(currentSnippet, other);
        }
    }

    // Shift+Enter: takes the chosen emoji or clip in, or a clip out again.
    function gather() {
        if (emojiTab && currentEmoji) {
            gathered = gathered.concat([
                {
                    base: currentEmoji.base,
                    text: currentEmoji.text
                }
            ]);
        } else if (clipsTab && currentClip && !["picture", "files"].includes(currentClip.kind)) {
            const key = currentClip.key;
            gathered = gathered.includes(key) ? gathered.filter(other => other !== key) : gathered.concat([key]);
            list.incrementCurrentIndex();
        }
    }

    // `other`: what Enter does not.
    function useSnippet(name, values, other) {
        backend.pickSnippet(name, values, (Preferences.snippetPrimary === "copy") !== other);
    }

    // Asks for the arguments of a snippet whose keyword was typed in an app (Picker::expand()).
    function askSnippet(name) {
        const snippet = backend.findSnippets("").find(item => item.name === name);
        if (snippet)
            pickSnippet(snippet, Preferences.snippetPrimary === "copy");
    }

    // A snippet with arguments asks for each in the search field first.
    function pickSnippet(snippet, other) {
        if (snippet.arguments.length === 0) {
            useSnippet(snippet.name, {}, other);
            return;
        }
        asking = snippet;
        argumentIndex = 0;
        argumentValues = {};
        search.clear();
        search.forceActiveFocus();
    }

    // Ctrl+1 to 9.
    function pickAt(index) {
        if (emojiTab && index < emoji.length)
            backend.pickEmoji(emoji[index].base, emoji[index].text, false);
        else if (clipsTab && index < clips.length)
            backend.pickClip(clips[index].key, false);
        else if (snippetsTab && !asking && index < snippets.length)
            pickSnippet(snippets[index], false);
        else
            return false;
        return true;
    }

    function emojiActions(item) {
        const items = [
            {
                id: "pick",
                label: backend.canType ? qsTr("Paste") : qsTr("Copy"),
                keys: "Enter"
            }
        ];
        if (backend.canType)
            items.push({
                id: "copy",
                label: qsTr("Copy"),
                keys: "Ctrl+Enter"
            });
        if (item.tone)
            backend.tones(item.base).forEach((text, index) => items.push({
                    id: "tone",
                    value: text,
                    label: text + "  " + toneNames[index],
                    keys: ""
                }));
        items.push({
            id: "pin",
            label: item.pinned ? qsTr("Unpin") : qsTr("Pin to Frequently used"),
            keys: "Ctrl+P"
        }, {
            id: "words",
            label: qsTr("Your own search words…"),
            keys: ""
        }, {
            id: "name",
            label: qsTr("Copy the name"),
            keys: ""
        }, {
            id: "code",
            label: qsTr("Copy the code point, %1").arg(backend.codePoints(item.text)),
            keys: ""
        }, {
            id: "gather",
            label: qsTr("Gather several, then Enter"),
            keys: "Shift+Enter"
        }, {
            id: "larger",
            label: qsTr("Larger emoji"),
            keys: "Ctrl++"
        }, {
            id: "smaller",
            label: qsTr("Smaller emoji"),
            keys: "Ctrl+−"
        });
        return items;
    }

    function setColumns(count) {
        Preferences.emojiColumns = Math.max(6, Math.min(12, count));
    }

    function clipActions(item) {
        const text = item.kind !== "picture" && item.kind !== "files";
        const paste = qsTr("Paste");
        const copy = qsTr("Copy");
        const pasteFirst = Preferences.clipboardPrimary !== "copy";
        const items = [];
        if (text ? backend.canType : backend.canPaste)
            items.push({
                id: "primary",
                label: pasteFirst ? paste : copy,
                keys: "Enter"
            }, {
                id: "other",
                label: pasteFirst ? copy : paste,
                keys: "Ctrl+Enter"
            });
        else
            items.push({
                id: "primary",
                label: copy,
                keys: "Enter"
            });
        if (text)
            items.push({
                id: "plain",
                label: qsTr("Copy as plain text"),
                keys: ""
            }, {
                id: "gather",
                label: gathered.includes(item.key) ? qsTr("Leave out of what is pasted together") : qsTr("Gather several, then Enter"),
                keys: "Shift+Enter"
            });
        if (item.html)
            items.push({
                id: "html",
                label: qsTr("Copy its HTML"),
                keys: ""
            });
        if (text && sequence().length > 1)
            items.push({
                id: "sequence",
                label: qsTr("Paste one after another, from here to the newest"),
                keys: ""
            });
        items.push({
            id: "pin",
            label: item.pinned ? qsTr("Unpin") : qsTr("Pin, to keep it"),
            keys: "Ctrl+P"
        }, {
            id: "rename",
            label: item.title ? qsTr("Rename…") : qsTr("Give it a name…"),
            keys: "Ctrl+E"
        });
        if (item.kind === "picture" && Preferences.readerEnabled)
            items.push({
                id: "read",
                label: qsTr("Copy the text in it"),
                keys: ""
            });
        if (text)
            items.push({
                id: "edit",
                label: qsTr("Edit, then paste…"),
                keys: ""
            }, {
                id: "snippet",
                label: qsTr("Save as a snippet…"),
                keys: ""
            });
        items.push({
            id: "delete",
            label: qsTr("Delete"),
            keys: "Delete"
        }, {
            id: "recent",
            minutes: 5,
            label: qsTr("Delete the last 5 minutes"),
            keys: "",
            confirm: true
        }, {
            id: "recent",
            minutes: 60,
            label: qsTr("Delete the last hour"),
            keys: "",
            confirm: true
        }, {
            id: "recent",
            minutes: 24 * 60,
            label: qsTr("Delete the last 24 hours"),
            keys: "",
            confirm: true
        }, {
            id: "all",
            label: qsTr("Delete all, but the pinned clips"),
            keys: "",
            confirm: true
        });
        return items;
    }

    // The text clips from the chosen one up to the newest, in the order they were copied.
    function sequence() {
        return clips.slice(0, list.currentIndex + 1).filter(item => item.kind !== "picture" && item.kind !== "files").map(item => item.key).reverse();
    }

    function openMenu() {
        const items = emojiTab && currentEmoji ? emojiActions(currentEmoji) : (clipsTab && currentClip ? clipActions(currentClip) : []);
        menuIndex = 0;
        confirming = "";
        menu = items;
    }

    function runAction(index) {
        const action = menu[index];
        if (action.confirm && confirming !== action.label) {
            confirming = action.label;
            menuIndex = index;
            return;
        }
        menu = [];
        const item = emojiTab ? currentEmoji : currentClip;
        switch (action.id) {
        case "pick":
        case "primary":
            pickCurrent(false);
            break;
        case "copy":
        case "other":
            pickCurrent(true);
            break;
        case "gather":
            gather();
            break;
        case "larger":
            setColumns(Preferences.emojiColumns - 1);
            break;
        case "smaller":
            setColumns(Preferences.emojiColumns + 1);
            break;
        case "plain":
            backend.copy(item.text);
            break;
        case "html":
            backend.copyHtml(item.key);
            break;
        case "tone":
            backend.pickEmoji(item.base, action.value, false);
            break;
        case "pin":
            if (emojiTab)
                backend.pinEmoji(item.base, !item.pinned);
            else
                backend.pin(item.key, !item.pinned);
            break;
        case "words":
            startEntering("words", qsTr("Your words for %1, with spaces between").arg(item.text), item.base, item.words);
            break;
        case "name":
            backend.copy(item.name);
            break;
        case "code":
            backend.copy(backend.codePoints(item.text));
            break;
        case "sequence":
            backend.startSequence(sequence());
            break;
        case "rename":
            startEntering("rename", qsTr("A name for the clip; empty takes it away"), item.key, item.title);
            break;
        case "edit":
            editing = item.key;
            editor.text = item.text;
            editor.forceActiveFocus();
            break;
        case "snippet":
            startEntering("snippet", qsTr("A name for the snippet"), item.key, "");
            break;
        case "read":
            backend.readText(item.key);
            break;
        case "delete":
            backend.remove(item.key);
            break;
        case "recent":
            backend.removeRecent(action.minutes);
            break;
        case "all":
            backend.clear();
            break;
        }
    }

    // The search field takes a name or words for `key`, starting with `value`.
    function startEntering(id, label, key, value) {
        entering = {
            id: id,
            label: label,
            key: key,
            query: search.text
        };
        search.text = value;
        search.selectAll();
        search.forceActiveFocus();
    }

    // Runs `change`, which replaces the lists, and goes on where it was: at the same clip or snippet, or
    // at the one that took its place.
    function keepPlace(change: var): void {
        const clip = currentClip?.key;
        const snippet = currentSnippet?.name;
        const back = (view, at, entries, same) => {
            const now = entries.findIndex(same);
            view.currentIndex = now >= 0 ? now : Math.min(at, entries.length - 1);
        };
        const clipAt = list.currentIndex;
        const snippetAt = snippetList.currentIndex;
        change();
        back(list, clipAt, clips, entry => entry.key === clip);
        back(snippetList, snippetAt, snippets, entry => entry.name === snippet);
    }

    function finishEntering(save) {
        const done = entering;
        const value = search.text;
        const index = list.currentIndex;
        entering = null;
        search.text = done.query;
        list.currentIndex = index;
        if (!save)
            return;
        if (done.id === "words")
            backend.setEmojiWords(done.key, value);
        else if (done.id === "rename")
            keepPlace(() => backend.renameClip(done.key, value));
        else if (done.id === "snippet")
            backend.saveSnippet(done.key, value);
    }

    function finishEditing(paste) {
        const text = editor.text;
        editing = "";
        search.forceActiveFocus();
        if (!paste)
            return;
        if (Preferences.clipboardPrimary === "copy")
            backend.copy(text);
        else
            backend.pick(text);
    }

    function handleMenuKey(event) {
        switch (event.key) {
        case Qt.Key_Escape:
        case Qt.Key_K:
            menu = [];
            break;
        case Qt.Key_Up:
            menuIndex = Math.max(0, menuIndex - 1);
            confirming = "";
            break;
        case Qt.Key_Down:
            menuIndex = Math.min(menu.length - 1, menuIndex + 1);
            confirming = "";
            break;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            runAction(menuIndex);
            break;
        }
        return true; // The search text stays as it is while the menu is open.
    }

    function move(key) {
        if (emojiTab) {
            if (key === Qt.Key_Up)
                grid.moveCurrentIndexUp();
            else if (key === Qt.Key_Down)
                grid.moveCurrentIndexDown();
            else if (key === Qt.Key_Left)
                grid.moveCurrentIndexLeft();
            else
                grid.moveCurrentIndexRight();
            return true;
        }
        const view = clipsTab ? list : snippetList;
        if (key === Qt.Key_Up)
            view.decrementCurrentIndex();
        else if (key === Qt.Key_Down)
            view.incrementCurrentIndex();
        else
            return false; // Left and Right move in the search text.
        return true;
    }

    function handleKey(event) {
        const control = (event.modifiers & Qt.ControlModifier) !== 0;
        const shift = (event.modifiers & Qt.ShiftModifier) !== 0;
        if (root.menu.length > 0)
            return root.handleMenuKey(event);
        if (root.entering) {
            if (event.key === Qt.Key_Escape || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                root.finishEntering(event.key !== Qt.Key_Escape);
                return true;
            }
            return event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab;
        }
        if (control && event.key >= Qt.Key_1 && event.key <= Qt.Key_9)
            return root.pickAt(event.key - Qt.Key_1);
        switch (event.key) {
        case Qt.Key_Escape:
            if (root.gathered.length > 0)
                root.gathered = [];
            else if (root.asking)
                root.asking = null;
            else
                root.hide();
            return true;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            if (shift && !control && !root.snippetsTab)
                root.gather();
            else
                root.pickCurrent(control);
            return true;
        case Qt.Key_Backspace:
            // With nothing typed, it takes the last gathered one out.
            if (search.text !== "" || root.gathered.length === 0)
                return false;
            root.gathered = root.gathered.slice(0, -1);
            return true;
        case Qt.Key_Plus:
        case Qt.Key_Equal:
        case Qt.Key_Minus:
            if (!control || !root.emojiTab)
                return false;
            root.setColumns(Preferences.emojiColumns + (event.key === Qt.Key_Minus ? 1 : -1));
            return true;
        case Qt.Key_K:
            if (!control || root.snippetsTab)
                return false;
            root.openMenu();
            return true;
        case Qt.Key_E:
            if (!control || !root.clipsTab || !root.currentClip)
                return false;
            root.startEntering("rename", qsTr("A name for the clip; empty takes it away"), root.currentClip.key, root.currentClip.title);
            return true;
        case Qt.Key_Tab:
        case Qt.Key_Backtab:
            {
                const next = (all, now) => all[(all.indexOf(now) + (event.key === Qt.Key_Tab ? 1 : all.length - 1)) % all.length];
                if (root.clipsTab)
                    root.clipKind = next(root.kinds.map(kind => kind.value), root.clipKind);
                else if (root.emojiTab && groups.visible)
                    root.group = next(root.groupButtons.map(button => button.value), root.shownGroup);
                return true;
            }
        case Qt.Key_Up:
        case Qt.Key_Down:
        case Qt.Key_Left:
        case Qt.Key_Right:
            if (!root.asking)
                return root.move(event.key);
            if (event.key === Qt.Key_Up)
                optionList.decrementCurrentIndex();
            else if (event.key === Qt.Key_Down)
                optionList.incrementCurrentIndex();
            return event.key === Qt.Key_Up || event.key === Qt.Key_Down;
        case Qt.Key_Delete:
            // At the end of the search text, Delete removes the chosen clip.
            if (!root.clipsTab || !root.currentClip || search.cursorPosition < search.text.length)
                return false;
            root.keepPlace(() => root.backend.remove(root.currentClip.key));
            return true;
        case Qt.Key_P:
            if (!control)
                return false;
            if (root.clipsTab && root.currentClip)
                root.keepPlace(() => root.backend.pin(root.currentClip.key, !root.currentClip.pinned));
            else if (root.emojiTab && root.currentEmoji)
                root.backend.pinEmoji(root.currentEmoji.base, !root.currentEmoji.pinned);
            else if (root.snippetsTab && root.currentSnippet && !root.asking)
                root.keepPlace(() => root.backend.pinSnippet(root.currentSnippet.name, !root.currentSnippet.pinned));
            else
                return false;
            return true;
        }
        return false;
    }

    title: emojiTab ? qsTr("Emoji") : (clipsTab ? qsTr("Clipboard") : qsTr("Snippets"))
    width: 480
    height: 520
    flags: Qt.FramelessWindowHint
    color: "transparent"
    visible: false

    onVisibleChanged: {
        if (!visible)
            return;
        menu = [];
        gathered = [];
        entering = null;
        editing = "";
        search.clear();
        group = backend.hasFrequent ? -1 : 0;
        asking = null;
        deleting = "";
        choosingTone = false;
        grid.currentIndex = 0;
        snippetList.currentIndex = 0;
        grid.positionViewAtBeginning();
        list.positionViewAtBeginning();
        // Pasting one after another: the next clip is chosen.
        list.currentIndex = Math.max(0, clips.findIndex(item => item.key === backend.nextClip));
        search.forceActiveFocus();
    }
    onActiveChanged: {
        if (!active && visible)
            root.hide();
    }
    onTabChanged: {
        menu = [];
        gathered = [];
        entering = null;
        editing = "";
        asking = null;
        choosingTone = false;
        search.clear();
        search.forceActiveFocus();
    }
    onEmojiChanged: grid.currentIndex = 0
    onShownGroupChanged: grid.positionViewAtBeginning()
    onClipKindChanged: list.currentIndex = 0

    Rectangle {
        anchors.fill: parent
        radius: Tokens.radiusTransient
        color: Tokens.surface
        border.color: Tokens.border
    }

    // Skin tone: the current one, and the six to choose from when it is pressed.
    IconButton {
        id: toneButton

        visible: root.emojiTab
        anchors.verticalCenter: searchBox.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padMedium
        text: root.tones[Preferences.emojiTone] ?? root.tones[0]
        label: qsTr("Skin tone")
        checked: root.choosingTone
        activeFocusOnTab: false
        onActivated: {
            root.choosingTone = !root.choosingTone;
            search.forceActiveFocus();
        }
    }
    Rectangle {
        visible: root.emojiTab && root.choosingTone
        z: 1
        anchors.top: toneButton.bottom
        anchors.topMargin: 2
        anchors.right: toneButton.right
        width: toneRow.width + 2 * Tokens.padSmall
        height: toneRow.height + 2 * Tokens.padSmall
        radius: Tokens.radiusCard
        color: Tokens.surface
        border.color: Tokens.border

        Row {
            id: toneRow

            anchors.centerIn: parent
            spacing: 2

            Repeater {
                model: root.tones

                IconButton {
                    required property string modelData
                    required property int index

                    text: modelData
                    label: root.toneNames[index]
                    checked: Preferences.emojiTone === index
                    activeFocusOnTab: false
                    onActivated: {
                        Preferences.emojiTone = index;
                        root.choosingTone = false;
                        search.forceActiveFocus();
                    }
                }
            }
        }
    }

    // Search field; it keeps the keyboard throughout. It also takes a snippet's argument.
    Rectangle {
        id: searchBox

        width: parent.width
        height: 52
        color: "transparent"

        TextInput {
            id: search

            anchors.fill: parent
            anchors.leftMargin: Tokens.padLarge + 4
            anchors.rightMargin: root.width - (toneButton.visible ? toneButton.x : pauseButton.visible ? pauseButton.x : root.width - Tokens.padLarge) + Tokens.padSmall
            color: Tokens.text
            selectionColor: Tokens.focus
            selectedTextColor: Tokens.surface
            font.pointSize: Tokens.textBody + 1.5
            verticalAlignment: TextInput.AlignVCenter
            clip: true
            Accessible.role: Accessible.EditableText
            Accessible.name: root.entering ? root.entering.label : root.askingFor ? qsTr("What goes into “%1”").arg(root.askingFor.name) + (root.askingFor.options.length > 0 ? " (" + root.askingFor.options.join(", ") + ")" : "") + (root.askingFor.fallback !== "" ? qsTr(", empty for “%1”").arg(root.askingFor.fallback) : "") : (root.emojiTab ? qsTr("Search emoji") : (root.clipsTab ? qsTr("Search the clipboard history") : qsTr("Search snippets")))
            Accessible.description: qsTr("Arrows choose, Enter picks, Shift+Enter gathers several, Ctrl+Enter copies, Ctrl+1 to 9 pick one of the first nine, Ctrl+K shows more actions, Tab goes to the next kind of clip or group of emoji, Escape closes.")
            onTextChanged: {
                if (root.entering)
                    return;
                list.currentIndex = 0;
                snippetList.currentIndex = 0;
                optionList.currentIndex = 0;
            }
            Keys.onPressed: event => {
                event.accepted = root.handleKey(event);
            }

            Text {
                anchors.fill: parent
                verticalAlignment: Text.AlignVCenter
                visible: search.text.length === 0
                text: search.Accessible.name
                color: Tokens.muted
                font: search.font
                elide: Text.ElideRight
                Accessible.ignored: true
            }
        }
    }

    // Emoji: the groups, then the grid.
    Row {
        id: groups

        visible: root.emojiTab && search.text === ""
        anchors.top: searchBox.bottom
        anchors.topMargin: Tokens.padSmall
        x: Tokens.padMedium
        spacing: 2

        Repeater {
            model: root.groupButtons

            IconButton {
                required property var modelData

                width: (root.width - 2 * Tokens.padMedium) / root.groupButtons.length - 2
                text: modelData.icon
                label: modelData.name
                checked: root.shownGroup === modelData.value
                activeFocusOnTab: false
                onActivated: {
                    root.group = modelData.value;
                    search.forceActiveFocus();
                }
            }
        }
    }
    GridView {
        id: grid

        visible: root.emojiTab
        anchors.top: groups.visible ? groups.bottom : searchBox.bottom
        anchors.topMargin: Tokens.padSmall
        anchors.bottom: footer.top
        x: Tokens.padSmall
        width: parent.width - 2 * Tokens.padSmall
        clip: true
        model: root.emoji
        cellWidth: Math.floor(width / Math.max(6, Math.min(12, Preferences.emojiColumns)))
        cellHeight: cellWidth
        highlightMoveDuration: 0
        boundsBehavior: Flickable.StopAtBounds
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Emoji")

        delegate: Item {
            id: cell

            required property var modelData
            required property int index

            width: GridView.view.cellWidth
            height: GridView.view.cellHeight
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.name
            Accessible.selected: GridView.isCurrentItem

            Rectangle {
                anchors.fill: parent
                anchors.margins: 3
                radius: Tokens.radiusControl
                color: cell.GridView.isCurrentItem ? Tokens.selected : Tokens.elevated
                border.color: Tokens.muted
                border.width: cell.GridView.isCurrentItem ? 2 : 0
            }
            Text {
                anchors.centerIn: parent
                text: cell.modelData.text
                font.pixelSize: cell.height * 0.5
                Accessible.ignored: true
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onPositionChanged: grid.currentIndex = cell.index
                onClicked: root.backend.pickEmoji(cell.modelData.base, cell.modelData.text, false)
            }
        }
    }

    IconButton {
        id: pauseButton

        visible: root.clipsTab && root.backend.historyOn
        anchors.verticalCenter: searchBox.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padMedium
        icon: root.backend.paused ? "play" : "pause"
        checked: root.backend.paused
        label: root.backend.paused ? qsTr("Paused: nothing new is kept. Go on with the history") : qsTr("Pause the history")
        activeFocusOnTab: false
        onActivated: root.backend.setPaused(!root.backend.paused)
    }

    // Clipboard: the kinds to show, then the clips.
    Row {
        id: clipTools

        visible: pauseButton.visible
        anchors.top: searchBox.bottom
        x: Tokens.padMedium
        spacing: 2

        Repeater {
            model: root.kinds

            Rectangle {
                id: kind

                required property var modelData
                readonly property bool checked: root.clipKind === modelData.value

                width: kindRow.implicitWidth + 2 * Tokens.padSmall
                height: 28
                radius: height / 2
                color: checked ? Tokens.fill : (kindMouse.containsMouse ? Tokens.elevated : "transparent")
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.label
                Accessible.checked: checked
                Accessible.onPressAction: root.clipKind = modelData.value

                Row {
                    id: kindRow

                    anchors.centerIn: parent
                    spacing: 5

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 14
                        height: 14
                        name: kind.modelData.icon
                        color: kind.checked ? Tokens.focus : Tokens.muted
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: kind.modelData.label
                        color: kind.checked ? Tokens.text : Tokens.muted
                        font.pointSize: Tokens.textHint
                        font.weight: Font.Medium // The same when chosen, so that nothing moves.
                    }
                }
                MouseArea {
                    id: kindMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.clipKind = kind.modelData.value;
                        search.forceActiveFocus();
                    }
                }
            }
        }
    }
    ListView {
        id: list

        visible: root.clipsTab && root.backend.historyOn
        anchors.top: clipTools.bottom
        anchors.topMargin: Tokens.padSmall
        anchors.bottom: footer.top
        x: Tokens.padMedium
        width: parent.width - 2 * Tokens.padMedium
        clip: true
        spacing: 2
        model: root.clips
        highlightMoveDuration: 0
        boundsBehavior: Flickable.StopAtBounds
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Clipboard history")

        delegate: Item {
            id: entry

            required property var modelData
            required property int index
            // "Pinned" over the first pinned clip and "Recent" over the first other one, when
            // some are pinned.
            readonly property bool header: root.clips.length > 0 && root.clips[0].pinned && (index === 0 || root.clips[index - 1].pinned !== modelData.pinned)

            width: ListView.view.width
            height: card.y + card.height

            Text {
                id: headerText

                visible: entry.header
                height: visible ? implicitHeight + Tokens.padSmall : 0
                text: entry.modelData.pinned ? qsTr("Pinned") : qsTr("Recent")
                color: Tokens.muted
                font.pointSize: Tokens.textHint
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Rectangle {
                id: card

                readonly property var modelData: entry.modelData
                readonly property bool picture: modelData.kind === "picture"
                readonly property bool colour: modelData.kind === "colour"
                readonly property bool link: modelData.kind === "link" || modelData.kind === "email"
                readonly property bool files: modelData.kind === "files"
                // The title and picture of the page, once they are there and if the user wants that.
                readonly property var page: modelData.kind === "link" && Preferences.webPreviews && WebPictures.revision >= 0 ? WebPictures.page(modelData.text) : ({})

                y: headerText.height
                width: parent.width
                height: Math.max(content.height, buttons.height) + 2 * Tokens.padSmall
                radius: Tokens.radiusControl
                color: entry.ListView.isCurrentItem ? Tokens.selected : "transparent"
                border.color: Tokens.focus
                border.width: root.gathered.includes(modelData.key) ? Tokens.focusWidth : 0
                Accessible.role: Accessible.ListItem
                Accessible.checkable: root.gathered.length > 0
                Accessible.checked: root.gathered.includes(modelData.key)
                Accessible.name: modelData.title || (picture ? qsTr("Picture") : modelData.text)
                Accessible.description: modelData.details
                Accessible.selected: entry.ListView.isCurrentItem

                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onPositionChanged: list.currentIndex = entry.index
                    onClicked: root.backend.pickClip(card.modelData.key, false)
                }
                // For the link that stays chosen only.
                Timer {
                    running: entry.ListView.isCurrentItem && card.modelData.kind === "link" && Preferences.webPreviews
                    interval: 600
                    onTriggered: WebPictures.wantPage(card.modelData.text)
                }
                Column {
                    id: content

                    x: Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter
                    width: buttons.x - x - Tokens.padSmall
                    spacing: 2

                    // Its name, or the title of a link's page.
                    Text {
                        visible: text !== ""
                        width: parent.width
                        text: card.modelData.title || card.modelData.page || card.page.title || ""
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                    }
                    Item {
                        width: parent.width
                        height: card.picture ? 96 : Math.max(clipText.height, mark.height)

                        // A colour's swatch, or a link's or files' icon.
                        Rectangle {
                            id: mark

                            visible: card.colour || card.link || card.files
                            width: visible ? 24 : 0
                            height: width
                            radius: Tokens.radiusControl
                            color: card.colour ? card.modelData.colour : "transparent"
                            border.color: Tokens.border
                            border.width: card.colour ? 1 : 0

                            Icon {
                                visible: card.link || card.files
                                anchors.fill: parent
                                name: card.files ? "folder" : "link"
                                color: Tokens.muted
                            }
                        }
                        Text {
                            id: clipText

                            visible: !card.picture
                            x: mark.visible ? mark.width + Tokens.padSmall : 0
                            y: mark.visible && lineCount === 1 ? (mark.height - height) / 2 : 0
                            width: parent.width - x
                            text: card.modelData.text
                            color: Tokens.text
                            font.pointSize: Tokens.textBody
                            wrapMode: card.link || card.files ? Text.WrapAnywhere : Text.Wrap
                            maximumLineCount: 3
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            Component.onCompleted: if (card.colour)
                                font.family = "monospace"
                        }
                        Image {
                            visible: card.picture
                            anchors.fill: parent
                            source: card.modelData.image
                            sourceSize: Qt.size(width * 2, height * 2)
                            fillMode: Image.PreserveAspectFit
                            horizontalAlignment: Image.AlignLeft
                            asynchronous: true
                            Accessible.ignored: true
                        }
                    }
                    Image {
                        visible: source.toString() !== ""
                        width: parent.width
                        height: visible ? 96 : 0
                        source: card.page.image || ""
                        sourceSize: Qt.size(width * 2, height * 2)
                        fillMode: Image.PreserveAspectFit
                        horizontalAlignment: Image.AlignLeft
                        asynchronous: true
                        Accessible.ignored: true
                    }
                    // When, how big and where from; and the Ctrl+number that picks it.
                    Item {
                        width: parent.width
                        height: details.implicitHeight

                        Text {
                            id: details

                            width: parent.width - quickKey.width - Tokens.padSmall
                            text: card.modelData.details
                            color: Tokens.muted
                            font.pointSize: Tokens.textHint
                            elide: Text.ElideRight
                            textFormat: Text.PlainText
                            Accessible.ignored: true
                        }
                        Text {
                            id: quickKey

                            anchors.right: parent.right
                            text: entry.index < 9 ? "Ctrl+" + (entry.index + 1) : ""
                            color: Tokens.muted
                            font.pointSize: Tokens.textHint
                            Accessible.ignored: true
                        }
                    }
                }
                // On the chosen clip only, besides the star of a pinned one.
                Row {
                    id: buttons

                    x: card.width - width - Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2

                    IconButton {
                        opacity: entry.ListView.isCurrentItem || card.modelData.pinned ? 1 : 0
                        icon: "star"
                        filledIcon: card.modelData.pinned
                        checked: card.modelData.pinned
                        label: card.modelData.pinned ? qsTr("Unpin (Ctrl+P)") : qsTr("Pin, to keep it (Ctrl+P)")
                        activeFocusOnTab: false
                        onActivated: root.keepPlace(() => root.backend.pin(card.modelData.key, !card.modelData.pinned))
                    }
                    IconButton {
                        opacity: entry.ListView.isCurrentItem ? 1 : 0
                        icon: "trash"
                        label: qsTr("Remove (Delete)")
                        activeFocusOnTab: false
                        onActivated: root.keepPlace(() => root.backend.remove(card.modelData.key))
                    }
                }
            }
        }
    }
    Column {
        visible: root.clipsTab && (!root.backend.historyOn || list.count === 0)
        anchors.centerIn: parent
        width: parent.width - 4 * Tokens.padLarge
        spacing: Tokens.padMedium

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: !root.backend.historyOn ? qsTr("The clipboard history is off.") : (search.text === "" && root.clipKind === "" ? qsTr("Nothing copied yet. Copy some text or a picture, and it shows up here.") : qsTr("Nothing found"))
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
        TextButton {
            visible: !root.backend.historyOn
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Turn it on")
            onClicked: root.backend.runCommand("app.settings")
        }
    }

    // Snippets: name and text, as cards.
    ListView {
        id: snippetList

        visible: root.snippetsTab && !root.asking
        anchors.top: searchBox.bottom
        anchors.topMargin: Tokens.padSmall
        anchors.bottom: footer.top
        x: Tokens.padMedium
        width: parent.width - 2 * Tokens.padMedium
        clip: true
        spacing: 2
        model: root.snippets
        highlightMoveDuration: 0
        boundsBehavior: Flickable.StopAtBounds
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Snippets")

        delegate: Rectangle {
            id: snippetCard

            required property var modelData
            required property int index

            width: ListView.view.width
            height: Math.max(snippetText.height, snippetButtons.height) + 2 * Tokens.padSmall
            radius: Tokens.radiusControl
            color: ListView.isCurrentItem ? Tokens.selected : "transparent"
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.name
            Accessible.description: modelData.text
            Accessible.selected: ListView.isCurrentItem

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onPositionChanged: snippetList.currentIndex = snippetCard.index
                onClicked: root.pickSnippet(snippetCard.modelData, false)
            }
            Column {
                id: snippetText

                x: Tokens.padMedium
                anchors.verticalCenter: parent.verticalCenter
                width: snippetButtons.x - x - Tokens.padSmall
                spacing: 2

                Text {
                    width: parent.width
                    // The name, its keyword and tags.
                    text: [snippetCard.modelData.name, snippetCard.modelData.keyword].concat(snippetCard.modelData.tags.map(tag => "#" + tag)).filter(part => part !== "").join("  ·  ")
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                Text {
                    width: parent.width
                    text: snippetCard.modelData.text
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
            }
            Row {
                id: snippetButtons

                opacity: snippetCard.ListView.isCurrentItem ? 1 : 0

                x: snippetCard.width - width - Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                IconButton {
                    icon: "star"
                    filledIcon: snippetCard.modelData.pinned
                    checked: snippetCard.modelData.pinned
                    label: snippetCard.modelData.pinned ? qsTr("Unpin (Ctrl+P)") : qsTr("Pin to the top (Ctrl+P)")
                    activeFocusOnTab: false
                    onActivated: root.backend.pinSnippet(snippetCard.modelData.name, !snippetCard.modelData.pinned)
                }
                IconButton {
                    icon: "pen"
                    label: qsTr("Edit")
                    activeFocusOnTab: false
                    onActivated: root.backend.editSnippet(snippetCard.modelData.name)
                }
                IconButton {
                    icon: "duplicate"
                    label: qsTr("Duplicate")
                    activeFocusOnTab: false
                    onActivated: root.keepPlace(() => root.backend.duplicateSnippet(snippetCard.modelData.name))
                }
                IconButton {
                    icon: "trash"
                    checked: root.deleting === snippetCard.modelData.name
                    label: checked ? qsTr("Press again to delete") : qsTr("Delete the snippet")
                    activeFocusOnTab: false
                    onActivated: {
                        if (!checked) {
                            root.deleting = snippetCard.modelData.name;
                            return;
                        }
                        root.deleting = "";
                        root.keepPlace(() => root.backend.removeSnippet(snippetCard.modelData.name));
                    }
                }
            }
        }
    }
    Column {
        visible: root.snippetsTab && !root.asking && snippetList.count === 0
        anchors.centerIn: parent
        width: parent.width - 4 * Tokens.padLarge
        spacing: Tokens.padMedium

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: search.text === "" ? qsTr("No snippets yet. A snippet is a text you type often, such as an address or a reply.") : qsTr("Nothing found")
            color: Tokens.muted
            font.pointSize: Tokens.textBody
        }
        TextButton {
            visible: search.text === ""
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("New snippet")
            onClicked: root.backend.runCommand("page.new-snippet")
        }
    }
    // The snippet whose argument is being typed.
    Text {
        id: askedText

        visible: root.snippetsTab && root.asking !== null
        anchors.top: searchBox.bottom
        anchors.topMargin: Tokens.padMedium
        x: Tokens.padMedium
        width: parent.width - 2 * Tokens.padMedium
        text: root.asking ? root.asking.text : ""
        color: Tokens.muted
        font.pointSize: Tokens.textHint
        wrapMode: Text.Wrap
        maximumLineCount: 8
        elide: Text.ElideRight
        textFormat: Text.PlainText
    }
    // What to choose from, when the argument has options.
    ListView {
        id: optionList

        visible: askedText.visible && count > 0
        anchors.top: askedText.bottom
        anchors.topMargin: Tokens.padMedium
        anchors.bottom: footer.top
        x: Tokens.padMedium
        width: parent.width - 2 * Tokens.padMedium
        clip: true
        model: root.options
        // The default first, until something is typed.
        onModelChanged: currentIndex = Math.max(0, search.text === "" && root.askingFor ? root.options.indexOf(root.askingFor.fallback) : 0)
        highlightMoveDuration: 0
        boundsBehavior: Flickable.StopAtBounds
        Accessible.role: Accessible.List
        Accessible.name: root.askingFor ? root.askingFor.name : ""

        delegate: Rectangle {
            id: option

            required property string modelData
            required property int index

            width: ListView.view.width
            height: 34
            radius: Tokens.radiusControl
            color: ListView.isCurrentItem ? Tokens.selected : "transparent"
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData
            Accessible.selected: ListView.isCurrentItem

            Text {
                x: Tokens.padMedium
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                text: option.modelData
                color: Tokens.text
                font.pointSize: Tokens.textBody
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onPositionChanged: optionList.currentIndex = option.index
                onClicked: {
                    optionList.currentIndex = option.index;
                    root.pickCurrent(false);
                }
            }
        }
    }

    Text {
        visible: root.emojiTab && grid.count === 0
        anchors.centerIn: grid
        text: qsTr("Nothing found")
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }

    // As the palette's foot: what is chosen or going on, then the main action and the others.
    Item {
        id: footer

        readonly property bool busy: root.menu.length > 0 || root.entering !== null || root.editing !== ""
        readonly property bool copies: !root.backend.canType || (root.clipsTab && (Preferences.clipboardPrimary === "copy" || (!root.backend.canPaste && root.gathered.length === 0 && ["picture", "files"].includes(root.currentClip?.kind)))) || (root.snippetsTab && Preferences.snippetPrimary === "copy")

        anchors.bottom: parent.bottom
        width: parent.width
        height: 52

        Pill {
            visible: footText.text !== ""
            x: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(footText.implicitWidth + 2 * Tokens.padMedium, keys.x - 2 * Tokens.padSmall)

            Text {
                id: footText

                x: Tokens.padMedium
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                text: {
                    if (root.entering)
                        return root.entering.label;
                    if (root.editing !== "")
                        return qsTr("Edit the text, then paste it");
                    if (root.askingFor)
                        return root.askingFor.name;
                    if (root.backend.reading)
                        return qsTr("Reading the picture…");
                    if (root.emojiTab && root.gathered.length > 0)
                        return root.gathered.map(item => item.text).join("");
                    if (root.gathered.length > 0)
                        return qsTr("%1 chosen, one per line").arg(root.gathered.length);
                    if (root.clipsTab && root.backend.sequenceLeft > 0)
                        return qsTr("One after another: %n left", "", root.backend.sequenceLeft);
                    if (root.emojiTab)
                        return root.currentEmoji ? root.currentEmoji.name : "";
                    const count = root.clipsTab ? root.clips.length : root.snippets.length;
                    if (root.clipsTab)
                        return count === 1 ? qsTr("1 clip") : qsTr("%1 clips").arg(count);
                    return count === 1 ? qsTr("1 snippet") : qsTr("%1 snippets").arg(count);
                }
                color: Tokens.muted
                font.pointSize: Tokens.textHint
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
        }
        Pill {
            id: keys

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            width: keysRow.implicitWidth + 2 * Tokens.space

            Row {
                id: keysRow

                anchors.centerIn: parent
                spacing: Tokens.space

                FooterAction {
                    text: root.entering ? qsTr("Save") : (root.menu.length > 0 ? qsTr("Run") : (footer.copies ? qsTr("Copy") : qsTr("Paste")))
                    keys: root.editing !== "" ? "Ctrl+↵" : "↵"
                    onActivated: {
                        if (root.menu.length > 0)
                            root.runAction(root.menuIndex);
                        else if (root.entering)
                            root.finishEntering(true);
                        else if (root.editing !== "")
                            root.finishEditing(true);
                        else
                            root.pickCurrent(false);
                    }
                }
                FooterAction {
                    visible: footer.busy || root.asking !== null
                    quiet: true
                    text: qsTr("Back")
                    keys: "Esc"
                    onActivated: {
                        if (root.menu.length > 0)
                            root.menu = [];
                        else if (root.entering)
                            root.finishEntering(false);
                        else if (root.editing !== "")
                            root.finishEditing(false);
                        else
                            root.asking = null;
                        search.forceActiveFocus();
                    }
                }
                FooterAction {
                    visible: !footer.busy && !root.asking && !root.snippetsTab
                    quiet: true
                    text: qsTr("Actions")
                    keys: "Ctrl+K"
                    onActivated: root.openMenu()
                }
                FooterAction {
                    visible: root.snippetsTab && !root.asking && root.backend.canType
                    quiet: true
                    text: Preferences.snippetPrimary === "copy" ? qsTr("Paste") : qsTr("Copy")
                    keys: "Ctrl+↵"
                    onActivated: root.pickCurrent(true)
                }
            }
        }
    }

    // Edit a clip's text before pasting it.
    Rectangle {
        visible: root.clipsTab && root.editing !== ""
        anchors.top: searchBox.bottom
        anchors.topMargin: Tokens.padSmall
        anchors.bottom: footer.top
        x: 1
        width: parent.width - 2
        color: Tokens.surface

        TextArea {
            id: editor

            x: Tokens.padMedium
            y: 0
            width: parent.width - 2 * Tokens.padMedium
            height: parent.height - Tokens.padSmall
            label: qsTr("The clip's text. Ctrl+Enter pastes it, Escape goes back.")
        }
    }
    Shortcut {
        enabled: root.editing !== ""
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        onActivated: root.finishEditing(true)
    }
    Shortcut {
        enabled: root.editing !== ""
        sequence: "Escape"
        onActivated: root.finishEditing(false)
    }

    // The actions menu (Ctrl+K), over the foot, at the right.
    Rectangle {
        visible: root.menu.length > 0
        z: 2
        anchors.right: parent.right
        anchors.rightMargin: Tokens.padMedium
        anchors.bottom: footer.top
        anchors.bottomMargin: Tokens.padSmall
        width: Math.min(parent.width - 2 * Tokens.padMedium, 320)
        height: Math.min(menuList.contentHeight, parent.height - 120) + 2 * Tokens.padSmall
        radius: Tokens.radiusTransient
        color: Tokens.surface
        border.color: Tokens.border
        Accessible.role: Accessible.PopupMenu
        Accessible.name: qsTr("Actions")

        ListView {
            id: menuList

            anchors.fill: parent
            anchors.margins: Tokens.padSmall
            clip: true
            model: root.menu
            currentIndex: root.menuIndex
            highlightMoveDuration: 0
            boundsBehavior: Flickable.StopAtBounds

            delegate: Rectangle {
                id: action

                required property var modelData
                required property int index
                readonly property bool confirming: root.confirming === modelData.label

                width: ListView.view.width
                height: 30
                radius: Tokens.radiusControl
                color: ListView.isCurrentItem ? Tokens.selected : "transparent"
                Accessible.role: Accessible.MenuItem
                Accessible.name: actionText.text
                Accessible.selected: ListView.isCurrentItem

                Text {
                    id: actionText

                    x: Tokens.padSmall
                    width: parent.width - actionKeys.width - 3 * Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    text: action.confirming ? qsTr("Sure? Press Enter again") : action.modelData.label
                    color: action.confirming ? Tokens.error : Tokens.text
                    font.pointSize: Tokens.textBody
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                Text {
                    id: actionKeys

                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    text: action.modelData.keys
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                    Accessible.ignored: true
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onPositionChanged: root.menuIndex = action.index
                    onClicked: {
                        root.runAction(action.index);
                        search.forceActiveFocus();
                    }
                }
            }
        }
    }
}
