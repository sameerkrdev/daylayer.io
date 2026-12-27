// SPDX-License-Identifier: GPL-3.0-or-later
// The command palette: a search field, the results (or a page, such as the emoji picker) and a
// footer that says what the keys do. The search field keeps the keyboard throughout.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property PaletteModel paletteModel
    property var ai: null // The AiBackend, where there is one.
    property string statusText: ""
    // Past searches of this session, newest first; Up on the empty field goes back through them.
    property var searches: []
    property int searchAt: -1 // The one in the field, or -1.
    // The action that waits for a second Enter, or -1.
    property int confirming: -1
    property string confirmTitle
    property int subOf: -1 // The action whose own actions are listed (CMD-151), or -1.
    // Compact, as Raycast's: only the search bar until something is typed or Down is pressed.
    property bool expanded: false
    readonly property bool answering: !paletteModel.onPage && input.text !== ""
    readonly property bool compact: Preferences.paletteCompact && !expanded && input.text === "" && !paletteModel.onPage && !preview.covers && !answer.shown && statusText === "" && confirming < 0 && !panel.visible
    property bool previewing: false
    readonly property int current: paletteModel.grid ? grid.currentIndex : list.currentIndex
    readonly property var currentRow: paletteModel.grid ? grid.currentItem : list.currentItem
    // What the actions belong to: a card of the widget row while one is chosen, or the row.
    readonly property bool onWidget: widgetRow.current >= 0
    readonly property string chosenTitle: onWidget ? (widgetRow.chosen?.title ?? "") : (currentRow?.title ?? "")
    readonly property string enterText: onWidget ? (widgetRow.chosen?.enterText ?? "") : (currentRow?.enterText ?? "")
    readonly property int headerHeight: 64
    readonly property int footerHeight: 52
    readonly property int edge: 18 // Room around the panel for its soft edge.
    // What stays see-through under the compact bar. The window keeps its full height, so that the
    // desktop centres the bar and its results together, not the bar alone. Palette lets clicks through.
    readonly property int unused: compact ? height - headerHeight - 2 * edge : 0
    // Where the palette was when it closed, to be there again when it opens soon (CMD-134).
    property bool resumes: false // Set by Palette::toggle() just before it shows the window.
    property real closedAt: 0
    // Tips for the foot of the empty palette, each shown once (Preferences.paletteTip counts
    // them). One with an example types it in when clicked.
    readonly property var tips: [
        {
            text: qsTr("Type a sum, such as 12% of 80"),
            example: "12% of 80"
        },
        {
            text: qsTr("%1 shows everything the chosen row can do").arg(root.actionKeys)
        },
        {
            text: qsTr("Convert units and money, such as 10 km in miles"),
            example: "10 km in miles"
        },
        {
            text: qsTr("Ctrl+Space shows a preview of the chosen file or clip")
        },
        {
            text: qsTr("Type ~/ to go through your folders"),
            example: "~/"
        },
        {
            text: qsTr("Select text in another app, then Ctrl+T to change it")
        },
        {
            text: qsTr("The time elsewhere: time in tokyo"),
            example: "time in tokyo"
        },
        {
            text: qsTr("Give a command its own keys: choose it, then %1").arg(root.actionKeys)
        },
        {
            text: qsTr("One set of keys for your own commands is easy to remember, such as Ctrl+Alt+Shift and a letter")
        },
        {
            text: qsTr("Everything Daylayer can do is in Settings, Guide"),
            example: "Daylayer settings"
        }
    ]
    property var tip: null // The tip shown this time.
    // Keys that go through the list next to the arrows, as the user chose: Emacs or Vim style.
    readonly property var listKeys: ({
            emacs: {
                [Qt.Key_N]: Qt.Key_Down,
                [Qt.Key_P]: Qt.Key_Up
            },
            vim: {
                [Qt.Key_J]: Qt.Key_Down,
                [Qt.Key_K]: Qt.Key_Up,
                [Qt.Key_L]: paletteModel.grid ? Qt.Key_Right : 0,
                [Qt.Key_H]: paletteModel.grid ? Qt.Key_Left : 0
            }
        })[Preferences.paletteListKeys] ?? ({})
    // Vim's keys take Ctrl+K.
    readonly property string actionKeys: Preferences.paletteListKeys === "vim" ? "Ctrl+Shift+K" : "Ctrl+K"
    // Whether Tab asks the AI: what is typed, or an empty question.
    readonly property bool canAsk: Preferences.aiEnabled && ai !== null && !argumentFields.visible && !answer.shown && !paletteModel.onPage && !input.text.toLowerCase().startsWith("ask ")

    // A button in the foot, as in Raycast: what it does, then its keys as caps.

    // Types `query`, for C++.
    function search(query: string): void {
        input.text = query;
    }

    // Shows the answer in an AI chat, for C++. `output` is what becomes of it.
    function showAnswer(chat: string, output: string): void {
        answer.open(chat, output);
        input.clear();
    }

    function closeAnswer() {
        answer.close();
        input.clear();
        root.paletteModel.setQuery("");
    }

    function select(index) {
        if (root.paletteModel.grid)
            grid.currentIndex = index;
        else
            list.currentIndex = index;
    }

    function chosenActions() {
        if (root.subOf >= 0)
            return root.paletteModel.subActions(root.current, root.subOf);
        return root.onWidget ? root.paletteModel.widgetActions(widgetRow.current) : root.paletteModel.actions(root.current);
    }

    function run(action) {
        argumentFields.update();
        const all = root.chosenActions();
        const sub = root.subOf;
        if (action < 0 || action >= all.length)
            return;
        if (all[action].more) {
            root.openSub(action, all[action].title);
            return;
        }
        if (sub < 0 && action === 0 && argumentFields.visible && argumentFields.focusMissing()) {
            panel.visible = false;
            return; // The row needs what goes in there.
        }
        const asks = all[action].confirm && (Preferences.confirmDeleting || !all[action].deletes);
        if (asks && root.confirming !== action) {
            root.confirmTitle = all[action].title;
            root.confirming = action;
            panel.visible = false;
            return;
        }
        root.forget();
        panel.visible = false;
        if (!root.paletteModel.onPage && input.text.trim() !== "")
            root.searches = [input.text].concat(root.searches.filter(text => text !== input.text)).slice(0, 20);
        const filled = sub < 0 && action === 0 && argumentFields.visible;
        const result = sub >= 0 ? root.paletteModel.runSub(root.current, sub, action) : root.onWidget ? root.paletteModel.runWidget(widgetRow.current, action) : (filled ? root.paletteModel.runFields(root.current, argumentFields.values()) : root.paletteModel.run(root.current, action));
        argumentFields.clear();
        input.forceActiveFocus();
        root.statusText = result.message || "";
        if (result.hide)
            root.hide();
    }

    function forget() {
        root.confirming = -1;
        if (!panel.visible)
            root.subOf = -1;
        root.statusText = "";
    }

    // The row's preview at the side, for as long as it is switched on.
    function updatePreview() {
        if (root.previewing && !preview.covers)
            preview.info = root.paletteModel.preview(root.current);
    }

    // Runs the action of the chosen row that has these keys. False when there is none.
    function runByKeys(keys) {
        root.subOf = -1;
        const index = keys === "" ? -1 : root.paletteModel.actions(root.current).findIndex(action => action.keys === keys);
        if (index >= 0)
            root.run(index);
        return index >= 0;
    }

    function page(step) {
        const count = root.paletteModel.grid ? grid.count : list.count;
        const rows = root.paletteModel.grid ? grid.columns * Math.max(1, Math.floor(grid.height / grid.cellHeight)) : Preferences.paletteRows;
        root.select(Math.max(0, Math.min(count - 1, root.current + step * rows)));
    }

    // A space after a short name goes on to what its command asks for.
    function goToFields() {
        argumentFields.update();
        const alias = root.currentRow?.alias ?? "";
        if (argumentFields.visible && alias !== "" && alias.toLowerCase() === input.text.trim().toLowerCase())
            argumentFields.focusAt(0);
    }

    function openActions() {
        root.subOf = -1;
        panel.open(root.chosenActions(), root.chosenTitle);
    }

    // The actions under one of the chosen row's, in place of the list of actions.
    function openSub(action, title) {
        root.forget();
        root.subOf = action;
        const under = root.chosenActions();
        if (under.length > 0) {
            panel.open(under, title.replace(/[.…]+$/, ""), true);
            return;
        }
        root.subOf = -1;
        panel.visible = false;
        root.statusText = qsTr("There is nothing to choose.");
    }

    // Back from there, to the action they belong to.
    function closeSub() {
        const parent = root.subOf;
        root.openActions();
        panel.current = Math.max(0, panel.shown.findIndex(action => action.index === parent));
    }

    function move(key) {
        if (root.paletteModel.grid) {
            if (key === Qt.Key_Up)
                grid.moveCurrentIndexUp();
            else if (key === Qt.Key_Down)
                grid.moveCurrentIndexDown();
            else if (key === Qt.Key_Left)
                grid.moveCurrentIndexLeft();
            else
                grid.moveCurrentIndexRight();
        } else if (key === Qt.Key_Up && list.currentIndex <= 0 && widgetRow.visible && !root.onWidget) {
            widgetRow.current = 0;
        } else if (key === Qt.Key_Up && list.currentIndex <= 0 && !root.paletteModel.onPage && input.text === (root.searches[root.searchAt] ?? "") && root.searchAt + 1 < root.searches.length) {
            const older = root.searchAt + 1;
            input.text = root.searches[older];
            root.searchAt = older;
        } else if (key === Qt.Key_Up) {
            list.decrementCurrentIndex();
        } else {
            list.incrementCurrentIndex();
        }
    }

    function moveOrExpand(key) {
        if (root.compact && key === Qt.Key_Down)
            root.expanded = true;
        else
            root.move(key);
    }

    // The keys as an action has them: with Shift some keyboards give "<" for the comma.
    function actionKeysOf(event, keys) {
        const shifted = event.modifiers === (Qt.ControlModifier | Qt.ShiftModifier);
        return shifted && [Qt.Key_Comma, Qt.Key_Less, Qt.Key_Semicolon].includes(event.key) ? "Ctrl+Shift+," : keys;
    }

    function handleControlKey(event) {
        const shift = event.modifiers & Qt.ShiftModifier;
        const step = shift ? 0 : root.listKeys[event.key];
        if (step) {
            root.moveOrExpand(step);
            return true;
        }
        // Ctrl+? is Ctrl+Shift+/ on some keyboards.
        if (event.key === Qt.Key_Question || (shift && event.key === Qt.Key_Slash)) {
            root.paletteModel.runCommand("app.guide");
            return true;
        }
        if (root.paletteModel.grid && [Qt.Key_Plus, Qt.Key_Equal, Qt.Key_Minus].includes(event.key)) {
            const step = event.key === Qt.Key_Minus ? 1 : -1; // Fewer columns are larger pictures.
            Preferences.paletteGridColumns = Math.max(3, Math.min(6, grid.columns + step));
            return true;
        }
        if (Preferences.palettePageKeys === "brackets" && !shift && (event.key === Qt.Key_BracketLeft || event.key === Qt.Key_BracketRight)) {
            root.page(event.key === Qt.Key_BracketLeft ? -1 : 1);
            return true;
        }
        switch (event.key) {
        case Qt.Key_K:
            root.openActions();
            return true;
        case Qt.Key_F:
            if (!root.onWidget)
                root.paletteModel.toggleFavorite(root.current);
            return true;
        case Qt.Key_Space:
            root.previewing = !root.previewing;
            return true;
        case Qt.Key_T:
            root.paletteModel.runCommand("page.text");
            return true;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            root.run(1);
            return true;
        case Qt.Key_Up:
        case Qt.Key_Down:
            if (root.onWidget)
                return widgetRow.handleKey(event);
            root.select(root.paletteModel.sectionStart(root.current, event.key === Qt.Key_Down ? 1 : -1));
            return true;
        case Qt.Key_Comma:
            root.paletteModel.runCommand("app.settings");
            return true;
        case Qt.Key_W:
            root.hide();
            return true;
        case Qt.Key_Escape:
            input.clear();
            root.paletteModel.reset();
            root.select(0);
            return true;
        }
        return false;
    }

    // Tab, as in Raycast: the search becomes a question for the AI; Enter asks it. An empty search
    // opens an empty question, and a setting has both go to the chat window. Without AI it opens
    // the actions.
    function askAi() {
        const empty = input.text.trim() === "";
        const inWindow = Preferences.aiTab === "chat";
        if (!root.canAsk || ((empty || inWindow) && !root.ai.available())) {
            root.openActions();
        } else if (inWindow) {
            root.ai.writeInWindow(input.text.trim());
            root.hide();
        } else if (empty) {
            root.showAnswer(root.ai.openQuick(), "show");
        } else {
            input.text = "ask " + input.text;
        }
    }

    // While a text or picture covers the palette.
    function handlePreviewKey(event) {
        const scrolls = {
            [Qt.Key_Up]: -0.2,
            [Qt.Key_Down]: 0.2,
            [Qt.Key_PageUp]: -0.9,
            [Qt.Key_PageDown]: 0.9
        };
        if (preview.full) {
            if (event.key in scrolls) {
                preview.scroll(scrolls[event.key]);
                return true;
            }
            if ([Qt.Key_Control, Qt.Key_Shift, Qt.Key_Alt, Qt.Key_Meta].includes(event.key))
                return true;
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || (event.key === Qt.Key_C && event.modifiers & Qt.ControlModifier)) {
                root.paletteModel.copy(preview.info.text);
                root.hide();
                return true;
            }
        }
        // Any other key closes it.
        preview.info = {};
        root.updatePreview();
        return true;
    }

    // Sends a question or a follow-up to the chat that shows.
    function askMore() {
        if (root.ai.send(answer.chatId, input.text))
            input.clear();
    }

    // While an AI's answer covers the results. The rest goes into the search field: a follow-up.
    function handleAnswerKey(event) {
        const control = (event.modifiers & Qt.ControlModifier) !== 0;
        const scrolls = {
            [Qt.Key_Up]: -0.2,
            [Qt.Key_Down]: 0.2,
            [Qt.Key_PageUp]: -0.9,
            [Qt.Key_PageDown]: 0.9
        };
        if (event.key in scrolls) {
            answer.scroll(scrolls[event.key]);
        } else if (event.key === Qt.Key_Escape) {
            if (answer.busy)
                root.ai.stop(answer.chatId);
            else
                root.closeAnswer();
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            if (input.text.trim() !== "" && control && event.modifiers & Qt.ShiftModifier) {
                if (root.ai.steer(answer.chatId, input.text))
                    input.clear();
            } else if (input.text.trim() !== "") {
                root.askMore();
            } else if (input.text.trim() === "" && answer.take()) {
                root.hide();
            }
        } else if (control && event.key === Qt.Key_V) {
            return root.ai.attachCopiedPicture(answer.chatId); // Text goes into the field.
        } else if (control && event.key === Qt.Key_U) {
            answer.attach();
        } else if (control && event.key === Qt.Key_J) {
            answer.goOn();
            root.hide();
        } else if (control && event.modifiers & Qt.ShiftModifier && (event.key === Qt.Key_M || event.key === Qt.Key_R)) {
            if (event.key === Qt.Key_M || !answer.busy)
                answer.chooseModel(event.key === Qt.Key_R);
        } else if (control && event.key === Qt.Key_M) {
            if (Preferences.dictationEnabled)
                root.ai.dictate(answer.chatId);
        } else if (control && (event.key === Qt.Key_BracketLeft || event.key === Qt.Key_BracketRight)) {
            answer.step(event.key === Qt.Key_BracketLeft ? 1 : -1);
        } else if (control && event.key === Qt.Key_R) {
            root.ai.regenerate(answer.chatId);
        } else if (control && event.key === Qt.Key_N) {
            root.closeAnswer();
            input.text = "ask ";
        } else if (control && event.key === Qt.Key_C && input.selectedText === "") {
            root.ai.copy(answer.lastAnswer());
            root.statusText = qsTr("Copied");
        } else {
            return event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab;
        }
        return true;
    }

    function handleKey(event) {
        if (root.confirming >= 0) {
            if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                root.run(root.confirming);
            else if (event.key === Qt.Key_Escape)
                root.forget();
            return true; // Nothing else until it is answered.
        }
        if (event.key !== Qt.Key_Return && event.key !== Qt.Key_Enter)
            root.forget();
        if (answer.shown)
            return root.handleAnswerKey(event);
        if (preview.covers)
            return root.handlePreviewKey(event);
        const keys = root.paletteModel.keysText(event.key, event.modifiers);
        if (root.paletteModel.takesKeys && keys !== "") {
            input.text = keys;
            saveKeys.restart();
            return true;
        }
        if (panel.visible)
            return panel.handleKey(event, root.actionKeysOf(event, keys));
        if (cover.shown && cover.handleKey(event))
            return true;
        const result = keys === "" ? {} : root.paletteModel.runKeys(event.key, event.modifiers);
        if (result.found) {
            root.statusText = result.message || "";
            if (result.hide)
                root.hide();
            return true;
        }
        // After the user's own keys, which come first.
        if (root.runByKeys(root.actionKeysOf(event, keys)))
            return true;
        if (event.modifiers & Qt.ControlModifier)
            return root.handleControlKey(event);
        if (event.modifiers & Qt.AltModifier && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)) {
            root.run(2);
            return true;
        }
        if (event.modifiers & Qt.AltModifier && event.key >= Qt.Key_1 && event.key <= Qt.Key_9) {
            root.select(event.key - Qt.Key_1);
            root.run(0);
            return true;
        }
        if (root.onWidget && widgetRow.handleKey(event))
            return true;
        if (event.modifiers & Qt.AltModifier && Preferences.palettePageKeys === "arrows" && (event.key === Qt.Key_Up || event.key === Qt.Key_Down)) {
            root.page(event.key === Qt.Key_Up ? -1 : 1);
            return true;
        }
        switch (event.key) {
        case Qt.Key_Up:
        case Qt.Key_Down:
            root.moveOrExpand(event.key);
            return true;
        case Qt.Key_Left:
        case Qt.Key_Right:
            if (!root.paletteModel.grid)
                return false;
            root.move(event.key);
            return true;
        case Qt.Key_PageUp:
            root.page(-1);
            return true;
        case Qt.Key_PageDown:
            root.page(1);
            return true;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            root.run(0);
            return true;
        case Qt.Key_Tab:
        case Qt.Key_Backtab:
            {
                // In a typed path, Tab goes into the chosen folder and Shift+Tab up.
                const path = root.paletteModel.pathStep(list.currentIndex, event.key === Qt.Key_Backtab);
                if (path !== "")
                    input.text = path;
                else if (event.key === Qt.Key_Tab && argumentFields.visible)
                    argumentFields.focusAt(0);
                else if (event.key === Qt.Key_Tab)
                    root.askAi();
                return true;
            }
        case Qt.Key_Escape:
            // The search first, then the page, then the palette.
            if (Preferences.paletteEscape === "close")
                root.hide();
            else if (input.text !== "")
                input.clear();
            else if (root.paletteModel.onPage)
                root.paletteModel.popPage();
            else
                root.hide();
            return true;
        case Qt.Key_Backspace:
            if (input.text !== "" || !root.paletteModel.onPage)
                return false;
            root.paletteModel.popPage();
            return true;
        }
        return false;
    }

    title: qsTr("Daylayer")
    width: Tokens.paletteWidth + 2 * edge
    height: headerHeight + Tokens.paletteVisibleRows * Tokens.paletteRowHeight + 2 * Tokens.space + footerHeight + 2 * edge
    flags: Qt.FramelessWindowHint
    color: "transparent"
    visible: false

    onVisibleChanged: {
        const stays = resumes && Date.now() - closedAt < Preferences.paletteKeepSeconds * 1000;
        resumes = false;
        answer.close();
        if (!visible) {
            closedAt = Date.now();
            return;
        }
        if (stays) {
            panel.visible = false;
            forget();
            paletteModel.refresh();
            input.forceActiveFocus();
            return;
        }
        panel.visible = false;
        previewing = false;
        expanded = false;
        widgetRow.current = -1;
        searchAt = -1;
        preview.info = {};
        forget();
        paletteModel.reset();
        if (Preferences.paletteClearQuery) {
            input.clear();
        } else {
            paletteModel.setQuery(input.text);
            input.selectAll();
        }
        list.currentIndex = 0;
        list.positionViewAtBeginning();
        input.forceActiveFocus();
        tip = Preferences.paletteTips && Preferences.paletteTip < tips.length ? tips[Preferences.paletteTip] : null;
        if (tip)
            Preferences.paletteTip++;
    }
    onActiveChanged: {
        if (!active && visible) {
            root.hide();
        }
    }

    // Keys pressed for a command are saved after a short pause, as with Enter (CMD-138).
    Timer {
        id: saveKeys

        interval: 1500
        onTriggered: if (root.visible && root.paletteModel.takesKeys && input.text !== "" && !panel.visible)
            root.run(0)
    }

    onPreviewingChanged: updatePreview()
    onCurrentChanged: updatePreview()

    Connections {
        function onPresented(info) {
            preview.info = info;
        }

        function onModelReset() {
            Qt.callLater(root.updatePreview);
        }

        function onRowWanted(row) {
            root.select(row);
        }

        function onPageOpened() {
            widgetRow.current = -1;
            if (root.visible) {
                input.clear();
                root.select(0);
                if (!cover.form)
                    input.forceActiveFocus();
            }
        }

        target: root.paletteModel
    }

    // A soft edge around the panel, drawn as rings that fade out, since GNOME draws no shadow
    // for a frameless window and rendering is in software (ADR 0006).
    Repeater {
        model: root.edge

        Rectangle {
            required property int index

            anchors.fill: parent
            anchors.margins: index
            anchors.bottomMargin: index + root.unused
            radius: Tokens.paletteRadius + root.edge - index
            color: "transparent"
            border.width: 1
            border.color: Qt.rgba(0, 0, 0, (Tokens.dark ? 0.16 : 0.07) * Math.pow((index + 1) / root.edge, 2.2))
        }
    }

    Item {
        id: body

        anchors.fill: parent
        anchors.margins: root.edge
        anchors.bottomMargin: root.edge + root.unused

        Rectangle {
            anchors.fill: parent
            radius: Tokens.paletteRadius
            color: Tokens.surface
            gradient: Qt.colorEqual(Tokens.surface, Tokens.surfaceEnd) ? null : themeGradient

            Gradient {
                id: themeGradient

                GradientStop {
                    position: 0
                    color: Tokens.surface
                }
                GradientStop {
                    position: 1
                    color: Tokens.surfaceEnd
                }
            }
        }

        // Search field.
        Item {
            id: header

            width: parent.width
            height: root.headerHeight

            // Its middle is over the rows' icons, and the text over their titles.
            Item {
                id: back

                x: Tokens.padLarge
                width: 22
                height: parent.height

                IconButton {
                    visible: root.paletteModel.onPage
                    anchors.centerIn: parent
                    icon: "back"
                    label: qsTr("Back (Esc)")
                    onActivated: {
                        root.paletteModel.popPage();
                        input.forceActiveFocus();
                    }
                }
                Logo {
                    visible: !root.paletteModel.onPage
                    anchors.centerIn: parent
                    width: 22
                    height: 22
                    mono: true
                }
            }
            TextInput {
                id: input

                anchors.left: back.right
                anchors.leftMargin: Tokens.padMedium
                anchors.right: argumentFields.visible ? argumentFields.left : pageName.left
                anchors.rightMargin: Tokens.padMedium
                height: parent.height
                echoMode: root.paletteModel.takesSecret ? TextInput.Password : TextInput.Normal
                color: Tokens.text
                selectionColor: Tokens.focus
                selectedTextColor: Tokens.surface
                font.pointSize: Tokens.textBody * 1.3
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                Accessible.role: Accessible.EditableText
                Accessible.name: answer.shown ? (answer.empty ? qsTr("Ask about it") : qsTr("Ask a follow-up")) : root.paletteModel.placeholder
                Accessible.description: qsTr("Up and Down choose a result, Enter runs it, %1 shows more actions, Tab goes to what the result asks for or asks the AI, Escape clears the search and then closes.").arg(root.actionKeys)

                onTextChanged: {
                    root.forget();
                    root.searchAt = -1;
                    widgetRow.current = -1;
                    if (answer.shown)
                        return;
                    root.paletteModel.setQuery(text);
                    root.select(0);
                    list.positionViewAtBeginning();
                    if (text.endsWith(" "))
                        Qt.callLater(root.goToFields);
                }
                Keys.onPressed: event => {
                    event.accepted = root.handleKey(event);
                }

                Text {
                    anchors.fill: parent
                    verticalAlignment: Text.AlignVCenter
                    visible: input.text.length === 0
                    text: input.Accessible.name
                    textFormat: Text.PlainText
                    color: Tokens.muted
                    elide: Text.ElideRight
                    font: input.font
                    Accessible.ignored: true
                }
            }
            ArgumentFields {
                id: argumentFields

                anchors.right: pageName.left
                anchors.rightMargin: Tokens.padMedium
                anchors.verticalCenter: parent.verticalCenter
                visible: fields.length > 0 && input.text !== "" && !root.onWidget && !answer.shown && !preview.covers
                row: root.paletteModel.grid ? null : root.currentRow
                onSubmitted: root.run(0)
                onLeaving: {
                    root.forget();
                    input.forceActiveFocus();
                }
                onMoved: key => {
                    input.forceActiveFocus();
                    root.move(key);
                }
            }
            // In the compact bar: the favourites, in the order that Alt+1 to 9 run them.
            Row {
                visible: root.compact && Preferences.paletteCompactFavorites
                anchors.right: parent.right
                anchors.rightMargin: Tokens.padLarge
                anchors.verticalCenter: parent.verticalCenter
                spacing: Tokens.space

                Repeater {
                    model: root.compact && root.visible && list.count > 0 ? root.paletteModel.favorites().slice(0, 9) : []

                    Rectangle {
                        id: favorite

                        required property int index
                        required property var modelData

                        width: 34
                        height: 34
                        radius: Tokens.radiusControl
                        color: favoriteMouse.containsMouse ? Tokens.elevated : "transparent"
                        Accessible.role: Accessible.Button
                        Accessible.name: qsTr("%1 (Alt+%2)").arg(modelData.title).arg(index + 1)
                        Accessible.onPressAction: runFavorite()

                        function runFavorite() {
                            root.select(index);
                            root.run(0);
                        }

                        PaletteIcon {
                            anchors.centerIn: parent
                            width: 22
                            height: 22
                            source: favorite.modelData.icon
                            iconColor: Tokens.text
                        }
                        MouseArea {
                            id: favoriteMouse

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: favorite.runFavorite()
                        }
                    }
                }
            }
            // On the right: the page's name, or "Ask AI" with its key, as Raycast's "Quick AI ⇥".
            Row {
                id: pageName

                readonly property bool asks: root.canAsk && !root.compact && Preferences.aiTabHint

                anchors.right: parent.right
                anchors.rightMargin: Tokens.padLarge
                anchors.verticalCenter: parent.verticalCenter
                spacing: Tokens.padSmall

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: pageName.asks ? qsTr("Ask AI") : root.paletteModel.pageTitle
                    textFormat: Text.PlainText
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                KeyCombo {
                    visible: pageName.asks
                    anchors.verticalCenter: parent.verticalCenter
                    trigger: "Tab"
                    capHeight: 18
                }
            }
        }

        WidgetRow {
            id: widgetRow

            visible: cards.length > 0 && !root.compact && input.text === "" && !root.paletteModel.onPage && !preview.covers && !answer.shown
            x: Tokens.padSmall
            y: root.headerHeight
            width: parent.width - 2 * x
            cards: root.paletteModel.widgets
            onActivated: root.run(0)
            onMenuWanted: root.openActions()
        }

        Item {
            id: results

            visible: !root.compact

            y: root.headerHeight + (widgetRow.visible ? widgetRow.height + Tokens.space : 0)
            width: root.previewing && !cover.shown ? Math.round(parent.width * 0.38) : parent.width
            height: parent.height - y - root.footerHeight

            ListView {
                id: list

                anchors.fill: parent
                anchors.leftMargin: Tokens.padSmall
                anchors.rightMargin: Tokens.padSmall
                anchors.topMargin: Tokens.space
                anchors.bottomMargin: Tokens.space
                visible: !root.paletteModel.grid
                clip: true
                model: root.paletteModel
                keyNavigationWraps: true
                highlightMoveDuration: 0
                boundsBehavior: Flickable.StopAtBounds
                Accessible.role: Accessible.List
                Accessible.name: qsTr("Results")

                section.property: "section"
                section.delegate: Text {
                    required property string section

                    leftPadding: Tokens.padSmall
                    height: section === "" ? 0 : 28
                    verticalAlignment: Text.AlignBottom
                    bottomPadding: 3
                    text: section
                    textFormat: Text.PlainText
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                    font.weight: Font.Medium
                    Accessible.role: Accessible.Heading
                    Accessible.name: section
                }

                delegate: Rectangle {
                    id: row

                    required property int index
                    required property string title
                    required property string subtitle
                    required property string kind
                    required property string icon
                    required property string alias
                    required property string enterText
                    required property string keys
                    required property var fields

                    readonly property bool chosen: ListView.isCurrentItem && !root.onWidget
                    // The calculator's first answer is large, with the question below.
                    readonly property bool large: index === 0 && icon === "icon:calculator" && enterText !== "" && root.answering

                    width: ListView.view.width
                    height: large ? 2 * Tokens.paletteRowHeight : Tokens.paletteRowHeight
                    radius: Tokens.radiusControl
                    color: chosen ? Tokens.selected : "transparent"
                    Accessible.role: Accessible.ListItem
                    Accessible.name: row.title
                    Accessible.description: row.subtitle
                    Accessible.selected: row.chosen

                    PaletteIcon {
                        id: rowIcon

                        x: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        source: row.icon
                        width: 22
                        height: 22
                        iconColor: row.chosen ? Tokens.text : Tokens.muted
                    }
                    Text {
                        id: titleText

                        anchors.left: rowIcon.right
                        anchors.leftMargin: Tokens.padMedium
                        y: row.large ? parent.height / 2 - height + 8 : (parent.height - height) / 2
                        width: Math.min(implicitWidth, right.x - x - Tokens.padMedium)
                        text: row.title
                        textFormat: Text.PlainText
                        color: Tokens.text
                        elide: Text.ElideRight
                        font.pointSize: row.large ? Tokens.textBody * 1.9 : Tokens.textBody
                        font.weight: Font.Medium
                    }
                    Text {
                        x: row.large ? titleText.x : titleText.x + titleText.width + Tokens.padMedium
                        y: row.large ? titleText.y + titleText.height : (parent.height - height) / 2
                        width: Math.max(0, right.x - x - Tokens.padMedium)
                        text: row.subtitle
                        textFormat: Text.PlainText
                        color: Tokens.muted
                        elide: Text.ElideMiddle
                        font.pointSize: Tokens.textBody
                    }
                    Row {
                        id: right

                        anchors.right: parent.right
                        anchors.rightMargin: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Tokens.padSmall

                        Rectangle {
                            visible: row.alias !== "" && !root.previewing
                            anchors.verticalCenter: parent.verticalCenter
                            width: aliasText.implicitWidth + Tokens.padSmall
                            height: aliasText.implicitHeight + 2
                            radius: 4
                            color: "transparent"
                            border.color: Tokens.border

                            Text {
                                id: aliasText

                                anchors.centerIn: parent
                                text: row.alias
                                textFormat: Text.PlainText
                                color: Tokens.muted
                                font.pointSize: Tokens.textHint
                            }
                        }
                        KeyCombo {
                            visible: row.keys !== "" && !root.previewing
                            anchors.verticalCenter: parent.verticalCenter
                            trigger: row.keys
                            capHeight: 18
                        }
                        Text {
                            visible: !root.previewing
                            anchors.verticalCenter: parent.verticalCenter
                            text: row.kind
                            textFormat: Text.PlainText
                            color: Tokens.muted
                            font.pointSize: Tokens.textBody
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        cursorShape: Qt.PointingHandCursor
                        // Only when the mouse moves: results that change under it stay unchosen.
                        // Nor while something is typed for the chosen one.
                        onPositionChanged: {
                            if (argumentFields.typing)
                                return;
                            widgetRow.current = -1;
                            list.currentIndex = row.index;
                        }
                        onClicked: mouse => {
                            widgetRow.current = -1;
                            list.currentIndex = row.index;
                            if (mouse.button === Qt.RightButton)
                                root.openActions();
                            else
                                root.run(0);
                        }
                    }
                }
            }

            // Pictures with their names (CMD-150). Ctrl and + or - change how many are in a row.
            GridView {
                id: grid

                readonly property int columns: Math.max(3, Math.min(6, Preferences.paletteGridColumns))
                readonly property int caption: 24

                anchors.fill: parent
                anchors.margins: Tokens.padSmall
                visible: root.paletteModel.grid
                clip: true
                model: root.paletteModel.grid ? root.paletteModel : null
                cellWidth: Math.floor(width / columns)
                cellHeight: Math.round(cellWidth * 0.66) + caption
                highlightMoveDuration: 0
                boundsBehavior: Flickable.StopAtBounds
                Accessible.role: Accessible.List
                Accessible.name: root.paletteModel.pageTitle

                delegate: Rectangle {
                    id: cell

                    required property int index
                    required property string title
                    required property string icon
                    required property string enterText

                    readonly property bool chosen: GridView.isCurrentItem

                    width: GridView.view.cellWidth
                    height: GridView.view.cellHeight
                    radius: Tokens.radiusControl
                    color: chosen ? Tokens.selected : "transparent"
                    Accessible.role: Accessible.ListItem
                    Accessible.name: cell.title
                    Accessible.selected: cell.chosen

                    PaletteIcon {
                        x: Tokens.padSmall
                        y: Tokens.padSmall
                        width: parent.width - 2 * x
                        height: parent.height - y - grid.caption
                        source: cell.icon
                    }
                    Text {
                        anchors.bottom: parent.bottom
                        x: Tokens.padSmall
                        width: parent.width - 2 * x
                        height: grid.caption
                        text: cell.title
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        color: cell.chosen ? Tokens.text : Tokens.muted
                        font.pointSize: Tokens.textHint
                        Accessible.ignored: true
                    }
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        cursorShape: Qt.PointingHandCursor
                        onPositionChanged: grid.currentIndex = cell.index
                        onClicked: mouse => {
                            grid.currentIndex = cell.index;
                            if (mouse.button === Qt.RightButton)
                                root.openActions();
                            else
                                root.run(0);
                        }
                    }
                }
            }

            // Nothing to list: what was searched, and what to try instead.
            Column {
                anchors.centerIn: parent
                width: Math.min(parent.width - 4 * Tokens.padLarge, 420)
                visible: list.count === 0
                spacing: Tokens.padSmall
                Accessible.role: Accessible.StaticText
                Accessible.name: emptyTitle.text + ". " + emptyHint.text

                Icon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 28
                    height: 28
                    name: "search"
                    color: Tokens.muted
                }
                Text {
                    id: emptyTitle

                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.paletteModel.onPage && input.text === "" ? root.paletteModel.placeholder : qsTr("No results for “%1”").arg(input.text)
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: Font.Medium
                }
                Text {
                    id: emptyHint

                    visible: !root.paletteModel.onPage
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: Preferences.webEnabled ? qsTr("Check the spelling, type ?? and your words to search the web, or find what Daylayer can do in Settings, Guide.") : qsTr("Check the spelling, or find what Daylayer can do in Settings, Guide.")
                    wrapMode: Text.WordWrap
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
            }

            // A text or a form of an extension, over the rows (ADR 0033).
            ExtensionPage {
                id: cover

                anchors.fill: parent
                visible: shown
                info: root.paletteModel.cover
                onHappened: (event, value) => {
                    root.statusText = root.paletteModel.coverEvent(event, value);
                }
                onClosed: {
                    root.paletteModel.popPage();
                    input.forceActiveFocus();
                }
            }

            // A message: what a command wrote, or what went wrong.
            Rectangle {
                visible: root.statusText !== "" && !footer.shortStatus
                anchors.bottom: parent.bottom
                width: parent.width
                height: message.height + 2 * Tokens.padMedium
                color: Tokens.surfaceEnd

                Divider {
                    width: parent.width
                }
                Text {
                    id: message

                    x: Tokens.padLarge
                    y: Tokens.padMedium
                    width: parent.width - 2 * x
                    text: root.statusText
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 10
                    elide: Text.ElideRight
                    color: Tokens.text
                    font.pointSize: Tokens.textHint
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }
            }
        }

        PalettePreview {
            id: preview

            visible: covers || (root.previewing && !cover.shown)
            x: covers ? 0 : results.width
            y: results.y
            width: parent.width - x
            height: results.height
        }

        PaletteAnswer {
            id: answer

            visible: shown
            y: root.headerHeight
            width: parent.width
            height: results.height
            backend: root.ai
            onCopied: root.statusText = qsTr("Copied")
            onSaid: text => root.statusText = text
            onAttached: input.forceActiveFocus()
        }
        Connections {
            // Into the search when the question was closed meanwhile.
            function onDictated(id, text, window) {
                if (!window)
                    input.insert(input.length, (/\S$/.test(input.text) ? " " : "") + text.replace(/\s+/g, " "));
            }

            target: root.ai
        }

        // Footer, as Raycast's two floating pills: on the left where you are, a short message or
        // a tip; on the right what Enter does and the actions, with their keys.
        Item {
            id: footer

            visible: !root.compact

            anchors.bottom: parent.bottom
            width: parent.width
            height: root.footerHeight

            Pill {
                id: leftPill

                x: Tokens.padSmall
                anchors.verticalCenter: parent.verticalCenter
                width: leftRow.implicitWidth + 2 * Tokens.padMedium
                Accessible.role: root.tip?.example && tipRow.visible ? Accessible.Button : Accessible.StaticText
                Accessible.name: leftText.text
                Accessible.onPressAction: if (tipRow.visible && root.tip?.example)
                    root.search(root.tip.example)

                Row {
                    id: leftRow

                    x: Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Tokens.padSmall

                    // A dot before a message, the info sign before a tip, the logo otherwise.
                    Rectangle {
                        visible: footer.shortStatus
                        anchors.verticalCenter: parent.verticalCenter
                        width: 8
                        height: 8
                        radius: 4
                        color: Tokens.accentFill
                    }
                    Icon {
                        visible: !footer.shortStatus && tipRow.visible
                        anchors.verticalCenter: parent.verticalCenter
                        width: 16
                        height: 16
                        name: "info"
                        color: Tokens.focus
                    }
                    Logo {
                        visible: !footer.shortStatus && !tipRow.visible
                        anchors.verticalCenter: parent.verticalCenter
                        width: 16
                        height: 16
                        mono: true
                    }
                    Text {
                        id: leftText

                        // Up to the right pill: both margins, both pads, the icon and its gap.
                        width: Math.min(implicitWidth, keys.x - 3 * Tokens.padSmall - 2 * Tokens.padMedium - 16)
                        anchors.verticalCenter: parent.verticalCenter
                        text: footer.shortStatus ? root.statusText : answer.shown ? answer.where : (tipRow.visible ? root.tip.text : (root.paletteModel.grid && root.currentRow ? root.currentRow.title : (root.paletteModel.onPage ? root.paletteModel.pageTitle : qsTr("Daylayer"))))
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: footer.shortStatus || tipMouse.containsMouse ? Tokens.text : Tokens.muted
                        font.pointSize: Tokens.textHint
                        font.weight: Font.Medium
                        font.underline: tipRow.visible && tipMouse.containsMouse
                    }
                }
                MouseArea {
                    id: tipMouse

                    anchors.fill: parent
                    enabled: tipRow.visible && root.tip?.example !== undefined
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.search(root.tip.example);
                        input.forceActiveFocus();
                    }
                }
            }
            // A one-line message shows in the left pill; a longer one above the footer.
            readonly property bool shortStatus: root.statusText !== "" && !root.statusText.includes("\n") && root.statusText.length <= 70
            // Whether the tip shows: while the search is empty.
            Item {
                id: tipRow

                visible: root.tip !== null && input.text === "" && !answer.shown && !root.paletteModel.onPage && !footer.shortStatus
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
                        visible: answer.shown && !answer.empty && (answer.busy || input.text === "")
                        text: answer.busy ? qsTr("Stop") : (answer.enter === "chat" ? qsTr("Continue in chat") : (answer.types ? qsTr("Paste") : qsTr("Copy")))
                        keys: answer.busy ? "Esc" : "↵"
                        onActivated: {
                            if (answer.busy)
                                root.ai.stop(answer.chatId);
                            else if (answer.take())
                                root.hide();
                        }
                    }
                    FooterAction {
                        visible: answer.shown && input.text !== ""
                        text: qsTr("Ask")
                        keys: "↵"
                        onActivated: root.askMore()
                    }
                    FooterAction {
                        visible: answer.shown
                        text: qsTr("Attach")
                        quiet: true
                        keys: "Ctrl+U"
                        onActivated: answer.attach()
                    }
                    FooterAction {
                        visible: answer.shown && !answer.busy && !answer.empty
                        text: qsTr("Again")
                        quiet: true
                        keys: "Ctrl+R"
                        onActivated: root.ai.regenerate(answer.chatId)
                    }
                    FooterAction {
                        visible: answer.empty
                        text: qsTr("Model")
                        quiet: true
                        keys: "Ctrl+Shift+M"
                        onActivated: answer.chooseModel(false)
                    }
                    FooterAction {
                        visible: answer.shown && !(answer.enter === "chat" && !answer.busy && input.text === "")
                        text: qsTr("Continue in chat")
                        quiet: true
                        keys: "Ctrl+J"
                        onActivated: {
                            answer.goOn();
                            root.hide();
                        }
                    }
                    FooterAction {
                        visible: !answer.shown && root.enterText !== ""
                        text: root.enterText
                        keys: "↵"
                        onActivated: root.run(0)
                    }
                    FooterAction {
                        visible: !answer.shown
                        text: qsTr("Actions")
                        quiet: true
                        keys: root.actionKeys
                        onActivated: root.openActions()
                    }
                }
            }
        }

        PaletteActions {
            id: panel

            listKeys: root.listKeys
            mostHeight: body.height - Tokens.padSmall
            anchors.right: parent.right
            anchors.rightMargin: Tokens.padSmall
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Tokens.padSmall
            onChosen: index => root.run(index)
            onKeysPressed: keys => root.run(root.chosenActions().findIndex(action => action.keys === keys))
            onWentBack: root.closeSub()
            onVisibleChanged: if (!visible && root.confirming < 0)
                root.subOf = -1
        }

        // Asks before what cannot be undone. The keyboard stays with the search box.
        Rectangle {
            visible: root.confirming >= 0
            opacity: visible ? 1 : 0
            anchors.fill: parent
            radius: Tokens.paletteRadius

            Behavior on opacity {
                NumberAnimation {
                    duration: 140
                }
            }
            color: Qt.rgba(0, 0, 0, Tokens.dark ? 0.5 : 0.25)

            MouseArea {
                anchors.fill: parent
                onClicked: root.forget()
            }
            Panel {
                anchors.centerIn: parent
                Accessible.role: Accessible.AlertMessage
                Accessible.name: question.text

                Column {
                    width: 300
                    padding: Tokens.padSmall
                    spacing: Tokens.padMedium

                    Text {
                        id: question

                        width: parent.width - 2 * parent.padding
                        text: qsTr("%1?").arg(root.confirmTitle.replace(/[.…]+$/, ""))
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        horizontalAlignment: Text.AlignHCenter
                        color: Tokens.text
                        font.pointSize: Tokens.textBody
                        font.weight: Font.DemiBold
                    }
                    Text {
                        width: question.width
                        visible: text !== ""
                        text: root.chosenTitle
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        horizontalAlignment: Text.AlignHCenter
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
                    }
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: Tokens.padSmall

                        FooterAction {
                            text: qsTr("Cancel")
                            keys: "Esc"
                            onActivated: root.forget()
                        }
                        FooterAction {
                            text: qsTr("Confirm")
                            danger: true
                            keys: "↵"
                            onActivated: root.run(root.confirming)
                        }
                    }
                }
            }
        }

        Rectangle {
            anchors.fill: parent
            radius: Tokens.paletteRadius
            color: "transparent"
            border.color: Tokens.border
        }
    }
}
