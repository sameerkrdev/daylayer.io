// SPDX-License-Identifier: GPL-3.0-or-later
// The command palette: a search field, the results (or a page, such as the emoji picker) and a
// footer that says what the keys do. The search field keeps the keyboard throughout.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property PaletteModel paletteModel
    property string statusText: ""
    property string lastQuery: ""
    // The action that waits for a second Enter, or -1.
    property int confirming: -1
    property string confirmTitle
    // Compact, as Raycast's: only the search bar until something is typed or Down is pressed.
    property bool expanded: false
    readonly property bool compact: Preferences.paletteCompact && !expanded && input.text === "" && !paletteModel.onPage && !preview.covers && statusText === "" && confirming < 0 && !panel.visible
    property bool previewing: false
    readonly property int current: paletteModel.grid ? grid.currentIndex : list.currentIndex
    readonly property var currentRow: paletteModel.grid ? grid.currentItem : list.currentItem
    readonly property int headerHeight: 64
    readonly property int footerHeight: 52
    readonly property int edge: 18 // Room around the panel for its soft edge.
    // Tips for the foot of the empty palette, each shown once (Preferences.paletteTip counts
    // them). One with an example types it in when clicked.
    readonly property var tips: [
        {
            text: qsTr("Type a sum, such as 12% of 80"),
            example: "12% of 80"
        },
        {
            text: qsTr("Ctrl+K shows everything the chosen row can do")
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
            text: qsTr("Give a command its own keys: choose it, then Ctrl+K")
        },
        {
            text: qsTr("Everything Daylayer can do is in Settings, Guide"),
            example: "Daylayer settings"
        }
    ]
    property var tip: null // The tip shown this time.
    // Whether Tab can turn the search into a question for the AI.
    readonly property bool canAsk: Preferences.aiEnabled && !paletteModel.onPage && input.text !== "" && !input.text.toLowerCase().startsWith("ask ")

    // A button in the foot, as in Raycast: what it does, then its keys as caps.

    // Types `query`, for C++.
    function search(query: string): void {
        input.text = query;
    }

    function select(index) {
        if (root.paletteModel.grid)
            grid.currentIndex = index;
        else
            list.currentIndex = index;
    }

    function run(action) {
        const all = root.paletteModel.actions(root.current);
        if (action >= all.length)
            return;
        if (all[action].confirm && root.confirming !== action) {
            panel.visible = false;
            root.confirmTitle = all[action].title;
            root.confirming = action;
            return;
        }
        root.forget();
        panel.visible = false;
        if (!root.paletteModel.onPage)
            root.lastQuery = input.text;
        const result = root.paletteModel.run(root.current, action);
        root.statusText = result.message || "";
        if (result.hide)
            root.hide();
    }

    function forget() {
        root.confirming = -1;
        root.statusText = "";
    }

    // The row's preview at the side, for as long as it is switched on.
    function updatePreview() {
        if (root.previewing && !preview.covers)
            preview.info = root.paletteModel.preview(root.current);
    }

    function openActions() {
        panel.open(root.paletteModel.actions(root.current), root.currentRow ? root.currentRow.title : "");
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
        } else if (key === Qt.Key_Up && list.currentIndex <= 0 && input.text === "" && !root.paletteModel.onPage && root.lastQuery !== "") {
            input.text = root.lastQuery;
        } else if (key === Qt.Key_Up) {
            list.decrementCurrentIndex();
        } else {
            list.incrementCurrentIndex();
        }
    }

    function handleControlKey(event) {
        switch (event.key) {
        case Qt.Key_K:
            root.openActions();
            return true;
        case Qt.Key_F:
            root.paletteModel.toggleFavorite(root.current);
            return true;
        case Qt.Key_Space:
            root.previewing = !root.previewing;
            return true;
        case Qt.Key_T:
            root.paletteModel.runCommand("page.text");
            return true;
        case Qt.Key_N:
            root.move(Qt.Key_Down);
            return true;
        case Qt.Key_P:
            root.move(Qt.Key_Up);
            return true;
        case Qt.Key_Return:
        case Qt.Key_Enter:
            root.run(1);
            return true;
        case Qt.Key_Up:
        case Qt.Key_Down:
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

    // Tab, as in Raycast: the search becomes a question for the AI; Enter asks it. Without AI it
    // opens the actions.
    function askAi() {
        if (!root.canAsk) {
            root.openActions();
            return;
        }
        input.text = "ask " + input.text;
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
        if (preview.covers)
            return root.handlePreviewKey(event);
        const keys = root.paletteModel.keysText(event.key, event.modifiers);
        if (root.paletteModel.takesKeys && keys !== "") {
            input.text = keys;
            return true;
        }
        if (panel.visible)
            return panel.handleKey(event);
        const result = keys === "" ? {} : root.paletteModel.runKeys(event.key, event.modifiers);
        if (result.found) {
            root.statusText = result.message || "";
            if (result.hide)
                root.hide();
            return true;
        }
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
        switch (event.key) {
        case Qt.Key_Up:
        case Qt.Key_Down:
            if (root.compact && event.key === Qt.Key_Down)
                root.expanded = true;
            else
                root.move(event.key);
            return true;
        case Qt.Key_Left:
        case Qt.Key_Right:
            if (!root.paletteModel.grid)
                return false;
            root.move(event.key);
            return true;
        case Qt.Key_PageUp:
            root.select(Math.max(0, root.current - Preferences.paletteRows));
            return true;
        case Qt.Key_PageDown:
            root.select(Math.min(list.count - 1, root.current + Preferences.paletteRows));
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
                else if (event.key === Qt.Key_Tab)
                    root.askAi();
                return true;
            }
        case Qt.Key_Escape:
            // The search first, then the page, then the palette.
            if (input.text !== "")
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
    height: compact ? headerHeight + 2 * edge : headerHeight + Tokens.paletteVisibleRows * Tokens.paletteRowHeight + 2 * Tokens.space + footerHeight + 2 * edge
    flags: Qt.FramelessWindowHint
    color: "transparent"
    visible: false

    onVisibleChanged: {
        if (!visible)
            return;
        panel.visible = false;
        previewing = false;
        expanded = false;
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

    onPreviewingChanged: updatePreview()
    onCurrentChanged: updatePreview()

    Connections {
        function onPresented(info) {
            preview.info = info;
        }

        function onModelReset() {
            Qt.callLater(root.updatePreview);
        }

        function onPageChanged() {
            if (root.visible) {
                input.clear();
                root.select(0);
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

        Rectangle {
            anchors.fill: parent
            radius: Tokens.paletteRadius
            color: Tokens.surface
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
                anchors.right: pageName.left
                anchors.rightMargin: Tokens.padMedium
                height: parent.height
                color: Tokens.text
                selectionColor: Tokens.focus
                selectedTextColor: Tokens.surface
                font.pointSize: Tokens.textBody * 1.3
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                Accessible.role: Accessible.EditableText
                Accessible.name: root.paletteModel.placeholder
                Accessible.description: qsTr("Up and Down choose a result, Enter runs it, Control K shows more actions, Tab asks the AI, Escape clears the search and then closes.")

                onTextChanged: {
                    root.forget();
                    root.paletteModel.setQuery(text);
                    root.select(0);
                    list.positionViewAtBeginning();
                }
                Keys.onPressed: event => {
                    event.accepted = root.handleKey(event);
                }

                Text {
                    anchors.fill: parent
                    verticalAlignment: Text.AlignVCenter
                    visible: input.text.length === 0
                    text: root.paletteModel.placeholder
                    color: Tokens.muted
                    elide: Text.ElideRight
                    font: input.font
                    Accessible.ignored: true
                }
            }
            // On the right: the page's name, or "Ask AI" with its key, as Raycast's "Quick AI ⇥".
            Row {
                id: pageName

                anchors.right: parent.right
                anchors.rightMargin: Tokens.padLarge
                anchors.verticalCenter: parent.verticalCenter
                spacing: Tokens.padSmall

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.canAsk ? qsTr("Ask AI") : root.paletteModel.pageTitle
                    color: Tokens.muted
                    font.pointSize: Tokens.textHint
                }
                KeyCombo {
                    visible: root.canAsk
                    anchors.verticalCenter: parent.verticalCenter
                    trigger: "Tab"
                    capHeight: 18
                }
            }
        }

        Item {
            id: results

            visible: !root.compact

            y: root.headerHeight
            width: root.previewing ? Math.round(parent.width * 0.38) : parent.width
            height: parent.height - root.headerHeight - root.footerHeight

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

                    readonly property bool chosen: ListView.isCurrentItem

                    width: ListView.view.width
                    height: Tokens.paletteRowHeight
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
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, right.x - x - Tokens.padMedium)
                        text: row.title
                        textFormat: Text.PlainText
                        color: Tokens.text
                        elide: Text.ElideRight
                        font.pointSize: Tokens.textBody
                        font.weight: Font.Medium
                    }
                    Text {
                        anchors.left: titleText.right
                        anchors.leftMargin: Tokens.padMedium
                        anchors.verticalCenter: parent.verticalCenter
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
                        onPositionChanged: list.currentIndex = row.index
                        onClicked: mouse => {
                            list.currentIndex = row.index;
                            if (mouse.button === Qt.RightButton)
                                root.openActions();
                            else
                                root.run(0);
                        }
                    }
                }
            }

            GridView {
                id: grid

                anchors.fill: parent
                anchors.margins: Tokens.padSmall
                visible: root.paletteModel.grid
                clip: true
                model: root.paletteModel.grid ? root.paletteModel : null
                cellWidth: Math.floor(width / 12)
                cellHeight: cellWidth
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
                        anchors.centerIn: parent
                        width: 34
                        height: 34
                        source: cell.icon
                    }
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onPositionChanged: grid.currentIndex = cell.index
                        onClicked: {
                            grid.currentIndex = cell.index;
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

            // A message: what a command wrote, or what went wrong.
            Rectangle {
                visible: root.statusText !== "" && !footer.shortStatus
                anchors.bottom: parent.bottom
                width: parent.width
                height: message.height + 2 * Tokens.padMedium
                color: Tokens.surface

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

            visible: covers || root.previewing
            x: covers ? 0 : results.width
            y: results.y
            width: parent.width - x
            height: results.height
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
                        text: footer.shortStatus ? root.statusText : (tipRow.visible ? root.tip.text : (root.paletteModel.grid && root.currentRow ? root.currentRow.title : (root.paletteModel.onPage ? root.paletteModel.pageTitle : qsTr("Daylayer"))))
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

                visible: root.tip !== null && input.text === "" && !root.paletteModel.onPage && !footer.shortStatus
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
                        visible: root.currentRow !== null && root.currentRow.enterText !== ""
                        text: visible ? root.currentRow.enterText : ""
                        keys: "↵"
                        onActivated: root.run(0)
                    }
                    FooterAction {
                        text: qsTr("Actions")
                        quiet: true
                        keys: "Ctrl+K"
                        onActivated: root.openActions()
                    }
                }
            }
        }

        PaletteActions {
            id: panel

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padSmall
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Tokens.padSmall
            onChosen: index => root.run(index)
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
                        text: root.currentRow ? root.currentRow.title : ""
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
