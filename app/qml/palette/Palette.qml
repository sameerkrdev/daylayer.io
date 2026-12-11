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
    property bool previewing: false
    readonly property int current: paletteModel.grid ? grid.currentIndex : list.currentIndex
    readonly property var currentRow: paletteModel.grid ? grid.currentItem : list.currentItem
    readonly property int headerHeight: 68
    readonly property int footerHeight: 48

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
            root.statusText = qsTr("Press Enter again: %1").arg(all[action].title);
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
        panel.open(root.paletteModel.actions(root.current));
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
        }
        return false;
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
        if (event.modifiers & Qt.AltModifier && event.key >= Qt.Key_1 && event.key <= Qt.Key_9) {
            root.select(event.key - Qt.Key_1);
            root.run(0);
            return true;
        }
        switch (event.key) {
        case Qt.Key_Up:
        case Qt.Key_Down:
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
            root.openActions();
            return true;
        case Qt.Key_Escape:
            if (root.paletteModel.onPage)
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
    width: Tokens.paletteWidth
    height: headerHeight + Tokens.paletteVisibleRows * Tokens.paletteRowHeight + 2 * Tokens.space + footerHeight
    flags: Qt.FramelessWindowHint
    color: "transparent"
    visible: false

    onVisibleChanged: {
        if (!visible)
            return;
        panel.visible = false;
        previewing = false;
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

    Rectangle {
        anchors.fill: parent
        radius: Tokens.radiusTransient
        color: Tokens.surface
    }

    // Search field.
    Item {
        id: header

        width: parent.width
        height: root.headerHeight

        Row {
            id: back

            x: Tokens.padLarge + Tokens.space
            anchors.verticalCenter: parent.verticalCenter
            spacing: Tokens.padSmall

            IconButton {
                visible: root.paletteModel.onPage
                icon: "back"
                label: qsTr("Back (Esc)")
                bordered: true
                onActivated: {
                    root.paletteModel.popPage();
                    input.forceActiveFocus();
                }
            }
            Logo {
                visible: !root.paletteModel.onPage
                anchors.verticalCenter: parent.verticalCenter
                width: 28
                height: 28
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
            font.pointSize: Tokens.textTitle * 0.8
            verticalAlignment: TextInput.AlignVCenter
            clip: true
            Accessible.role: Accessible.EditableText
            Accessible.name: root.paletteModel.placeholder
            Accessible.description: qsTr("Up and Down choose a result, Enter runs it, Tab shows more actions, Escape closes.")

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
        Text {
            id: pageName

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padLarge
            anchors.verticalCenter: parent.verticalCenter
            text: root.paletteModel.pageTitle
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
    }
    Divider {
        y: root.headerHeight - 1
        width: parent.width
    }

    Item {
        id: results

        y: root.headerHeight
        width: root.previewing ? parent.width / 2 : parent.width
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

                leftPadding: Tokens.padMedium
                height: section === "" ? 0 : 28
                verticalAlignment: Text.AlignBottom
                bottomPadding: 3
                text: section
                color: Tokens.muted
                font.pointSize: Tokens.textHint * 0.9
                font.weight: Font.DemiBold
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

                readonly property bool chosen: ListView.isCurrentItem

                width: ListView.view.width
                height: Tokens.paletteRowHeight
                radius: Tokens.radiusCard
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
                    iconColor: row.chosen ? Tokens.focus : Tokens.muted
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
                    font.weight: row.chosen ? Font.DemiBold : Font.Normal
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
                    font.pointSize: Tokens.textHint
                }
                Row {
                    id: right

                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padMedium
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Tokens.padSmall

                    Rectangle {
                        visible: row.alias !== ""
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
                            font.pointSize: Tokens.textHint * 0.9
                        }
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: row.kind
                        color: Tokens.muted
                        font.pointSize: Tokens.textHint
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
                radius: Tokens.radiusCard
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

        Text {
            anchors.centerIn: parent
            visible: list.count === 0
            text: root.paletteModel.onPage && input.text === "" ? root.paletteModel.placeholder : qsTr("Nothing found")
            color: Tokens.muted
            font.pointSize: Tokens.textBody
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }

        // A message: what a command wrote, or what went wrong.
        Rectangle {
            visible: root.statusText !== ""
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
                color: root.confirming >= 0 ? Tokens.error : Tokens.text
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

    // Footer: what Enter does, and the list of actions.
    Item {
        anchors.bottom: parent.bottom
        width: parent.width
        height: root.footerHeight

        Divider {
            width: parent.width
        }
        Text {
            x: Tokens.padLarge
            anchors.verticalCenter: parent.verticalCenter
            width: keys.x - 2 * x
            text: root.paletteModel.grid && root.currentRow ? root.currentRow.title : (root.paletteModel.onPage ? qsTr("Esc goes back") : qsTr("Ctrl+Space preview   Ctrl+T selected text"))
            elide: Text.ElideRight
            color: Tokens.muted
            font.pointSize: Tokens.textHint
        }
        Row {
            id: keys

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            spacing: Tokens.space

            IconButton {
                visible: root.currentRow !== null && root.currentRow.enterText !== ""
                text: visible ? root.currentRow.enterText + "  ↵" : ""
                label: text
                onActivated: root.run(0)
            }
            IconButton {
                text: qsTr("Actions  Ctrl+K")
                label: text
                onActivated: root.openActions()
            }
        }
    }

    PaletteActions {
        id: panel

        anchors.right: parent.right
        anchors.rightMargin: Tokens.padSmall
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.footerHeight + Tokens.padSmall
        onChosen: index => root.run(index)
    }

    Rectangle {
        anchors.fill: parent
        radius: Tokens.radiusTransient
        color: "transparent"
        border.color: Tokens.border
    }
}
