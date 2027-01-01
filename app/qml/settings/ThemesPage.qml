// SPDX-License-Identifier: GPL-3.0-or-later
// The theme studio: all themes at the left, a palette in the colours of the chosen one in the
// middle, and its colours at the right. Choosing a theme uses it for its look, light or dark.
// Changes are a draft until they are saved; one that came with Daylayer is saved as a copy.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Item {
    id: page

    required property SettingsBackend backend
    property real pageHeight: 600
    property string look: "all" // all, light or dark
    property var picked: ({
            name: Tokens.dark ? Preferences.themeDark : Preferences.themeLight,
            dark: Tokens.dark
        })
    property var draft: null // {name, dark, colors} with changes; null for none.
    property var steps: [] // What the draft was, for undo.
    property string changing // What the last change was of.
    property var next: null // What to go on with once the draft is saved or thrown away.
    property bool deleting: false
    property bool pasting: false
    property string message
    property bool failed: false
    property string writtenTo // The file made last.
    readonly property var saved: picked.name === "" ? {
        name: "",
        dark: picked.dark,
        colors: {}
    } : ThemeCatalog.find(picked.name) ?? {
        name: "",
        dark: picked.dark,
        colors: {}
    }
    readonly property bool own: ThemeCatalog.own.some(theme => theme.name === saved.name)
    readonly property var shown: draft ?? {
        name: titleOf(saved),
        dark: saved.dark,
        colors: saved.colors
    }
    readonly property var themes: [
        {
            name: "",
            dark: false,
            colors: {}
        },
        {
            name: "",
            dark: true,
            colors: {}
        }
    ].concat(ThemeCatalog.all).filter(theme => look === "all" || theme.dark === (look === "dark"))

    function titleOf(theme: var): string {
        return theme.name || (theme.dark ? qsTr("Daylayer dark") : qsTr("Daylayer light"));
    }
    function isUsed(theme: var): bool {
        return (theme.dark ? Preferences.themeDark : Preferences.themeLight) === theme.name;
    }
    function say(text: string, problem = false): void {
        message = text;
        failed = problem;
        writtenTo = "";
    }
    // Does it now, or once the user has said what to do with the draft.
    function leave(action: var): void {
        deleting = false;
        if (draft !== null) {
            next = action;
            return;
        }
        say("");
        action();
    }
    function drop(): void {
        draft = null;
        steps = [];
        changing = "";
        const go = next;
        next = null;
        go?.();
    }
    function pick(theme: var): void {
        picked = {
            name: theme.name,
            dark: theme.dark
        };
        ThemeCatalog.use(theme.name, theme.dark);
    }
    function change(theme: var, what: string): void {
        if (draft === null && !own && theme.name === shown.name)
            theme.name = qsTr("My %1").arg(shown.name);
        if (what !== changing)
            steps = [...steps, draft].slice(-100);
        changing = what;
        draft = theme;
    }
    function undo(): void {
        if (steps.length === 0)
            return;
        draft = steps[steps.length - 1];
        steps = steps.slice(0, -1);
        changing = "";
    }
    function take(theme: var, old: string): bool {
        if (theme.error !== undefined) {
            say(theme.error, true);
            return false;
        }
        const name = ThemeCatalog.save(theme, old);
        pick({
            name: name,
            dark: theme.dark
        });
        say(theme.dark ? qsTr("Saved “%1”. It is used while the desktop is dark.").arg(name) : qsTr("Saved “%1”. It is used while the desktop is light.").arg(name));
        return true;
    }
    function save(): void {
        if (draft === null)
            return;
        // The same check as for an imported file. A theme keeps its own full set, so that a change
        // of the default does not change it; the accent may follow the user's.
        const all = Tokens.withDefaults(draft.colors, draft.dark);
        const colors = {};
        for (const name of ThemeFiles.colorNames)
            if (draft.colors[name] !== undefined || !(name === "surfaceEnd" || name.toLowerCase().includes("accent")))
                colors[name] = all[name];
        const checked = ThemeFiles.read(ThemeFiles.write(Object.assign({}, draft, {
            colors: colors
        })));
        if (take(checked, own ? saved.name : ""))
            drop();
        else
            next = null;
    }

    width: parent?.width ?? 0
    height: Math.max(520, pageHeight)
    focus: true

    Shortcut {
        sequences: [StandardKey.Undo]
        onActivated: page.undo()
    }
    Shortcut {
        sequences: [StandardKey.Save]
        onActivated: page.save()
    }
    Connections {
        function onChosen(theme) {
            page.leave(() => page.take(theme, ""));
        }

        target: ThemeFiles
    }
    Loader {
        visible: false // The sheet is in the window; a column would keep its place.
        active: page.pasting
        sourceComponent: Sheet {
            title: qsTr("Paste a theme")
            icon: "accent"
            cardWidth: 560
            onClosed: page.pasting = false

            Column {
                width: parent.width
                spacing: Tokens.padMedium

                TextArea {
                    id: pasted

                    width: parent.width
                    implicitHeight: 200
                    monospace: true
                    label: qsTr("The theme as JSON")
                    Component.onCompleted: Qt.callLater(edit)
                }
                Text {
                    width: parent.width
                    text: page.failed ? page.message : qsTr("Only the names and values of colours are taken from it.")
                    color: page.failed ? Tokens.error : Tokens.muted
                    wrapMode: Text.WordWrap
                    font.pointSize: Tokens.textHint
                }
                TextButton {
                    anchors.right: parent.right
                    primary: true
                    text: qsTr("Add")
                    onClicked: {
                        if (page.take(ThemeFiles.read(pasted.text), ""))
                            page.pasting = false;
                    }
                }
            }
        }
    }

    // What to do with changes, and what was done.
    Rectangle {
        id: bar

        visible: page.next !== null || page.deleting || page.message !== ""
        width: parent.width
        height: visible ? 44 : 0
        radius: Tokens.radiusControl
        color: "transparent"
        border.color: page.failed ? Tokens.error : Tokens.border

        Text {
            x: Tokens.padMedium
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 2 * x - answers.width
            text: page.next !== null ? qsTr("Save the changes to “%1”?").arg(page.shown.name) : page.deleting ? qsTr("Delete “%1”?").arg(page.saved.name) : page.message
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: page.failed ? Tokens.error : Tokens.text
            font.pointSize: Tokens.textBody
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
        Row {
            id: answers

            anchors.right: parent.right
            anchors.rightMargin: Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            spacing: Tokens.padSmall

            TextButton {
                visible: page.next !== null || page.deleting
                text: qsTr("Cancel")
                onClicked: {
                    page.next = null;
                    page.deleting = false;
                }
            }
            TextButton {
                visible: page.next !== null
                text: qsTr("Throw away")
                onClicked: page.drop()
            }
            TextButton {
                visible: page.next !== null
                primary: true
                text: qsTr("Save")
                onClicked: page.save()
            }
            TextButton {
                visible: page.deleting
                text: qsTr("Delete")
                onClicked: {
                    const dark = page.saved.dark;
                    ThemeCatalog.remove(page.saved.name);
                    page.deleting = false;
                    page.draft = null;
                    page.steps = [];
                    page.picked = {
                        name: "",
                        dark: dark
                    };
                }
            }
            TextButton {
                visible: page.writtenTo !== "" && page.next === null && !page.deleting
                text: qsTr("Show in folder")
                onClicked: page.backend.backup.showInFolder(page.writtenTo)
            }
        }
    }

    Item {
        id: left

        y: bar.visible ? bar.height + Tokens.padMedium : 0
        width: Math.max(170, Math.min(250, page.width * 0.22))
        height: parent.height - y

        Segmented {
            id: looks

            options: [
                {
                    value: "all",
                    label: qsTr("All")
                },
                {
                    value: "light",
                    label: qsTr("Light")
                },
                {
                    value: "dark",
                    label: qsTr("Dark")
                }
            ]
            current: page.look
            onChosen: value => page.look = value
        }
        ListView {
            id: list

            y: looks.height + Tokens.padSmall
            width: parent.width
            height: parent.height - y - under.height - Tokens.padSmall
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            spacing: 2
            model: page.themes

            delegate: Rectangle {
                id: entry

                required property var modelData
                readonly property bool chosen: page.picked.name === modelData.name && page.picked.dark === modelData.dark
                readonly property var colors: Tokens.withDefaults(modelData.colors, modelData.dark)

                width: ListView.view.width
                height: 34
                radius: Tokens.radiusControl
                color: chosen ? Tokens.selected : entryMouse.containsMouse ? Tokens.elevated : "transparent"
                border.width: activeFocus ? Tokens.focusWidth : 0
                border.color: Tokens.focus
                activeFocusOnTab: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: page.titleOf(modelData)
                Accessible.checked: page.isUsed(modelData)
                Accessible.onPressAction: page.leave(() => page.pick(modelData))
                Keys.onSpacePressed: page.leave(() => page.pick(modelData))
                Keys.onReturnPressed: page.leave(() => page.pick(modelData))

                Rectangle {
                    id: round

                    x: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    width: 18
                    height: 18
                    radius: 9
                    color: entry.colors.surface
                    border.color: Tokens.muted

                    Rectangle {
                        anchors.centerIn: parent
                        width: 8
                        height: 8
                        radius: 4
                        color: entry.colors.accentFill
                    }
                }
                Text {
                    anchors.left: round.right
                    anchors.leftMargin: Tokens.padSmall
                    anchors.right: marks.left
                    anchors.verticalCenter: parent.verticalCenter
                    text: page.titleOf(entry.modelData)
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                }
                Row {
                    id: marks

                    anchors.right: parent.right
                    anchors.rightMargin: Tokens.padSmall
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Tokens.space

                    Icon {
                        visible: !ThemeCatalog.own.some(theme => theme.name === entry.modelData.name)
                        width: 14
                        height: 14
                        name: "lock"
                        color: Tokens.muted
                    }
                    Icon {
                        visible: page.isUsed(entry.modelData)
                        width: 14
                        height: 14
                        name: "check"
                        color: Tokens.focus
                    }
                }
                MouseArea {
                    id: entryMouse

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: page.leave(() => page.pick(entry.modelData))
                }
            }
        }
        Row {
            id: under

            anchors.bottom: parent.bottom
            spacing: Tokens.space

            IconButton {
                icon: "plus"
                label: qsTr("New theme from this one")
                onActivated: page.leave(() => page.take({
                        name: qsTr("My %1").arg(page.shown.name),
                        dark: page.shown.dark,
                        colors: Tokens.withDefaults(page.shown.colors, page.shown.dark)
                    }, ""))
            }
            IconButton {
                icon: "folder"
                label: qsTr("Import a theme from a file")
                onActivated: ThemeFiles.choose()
            }
            IconButton {
                icon: "clipboard"
                label: qsTr("Paste a theme as JSON")
                onActivated: {
                    page.say("");
                    page.pasting = true;
                }
            }
        }
    }
    ThemePreview {
        anchors.left: left.right
        anchors.right: right.left
        anchors.margins: Tokens.padLarge
        y: left.y
        height: Math.min(left.height, width * 1.25)
        colors: Tokens.withDefaults(page.shown.colors, page.shown.dark)
    }
    Item {
        id: right

        anchors.right: parent.right
        y: left.y
        width: Math.max(210, Math.min(290, page.width * 0.26))
        height: left.height

        Row {
            id: tools

            width: parent.width
            spacing: Tokens.space

            IconButton {
                icon: "undo"
                enabled: page.steps.length > 0
                label: qsTr("Undo (Ctrl+Z)")
                onActivated: page.undo()
            }
            IconButton {
                icon: "duplicate"
                label: qsTr("Copy this theme as JSON")
                onActivated: {
                    page.backend.palette.copy(ThemeFiles.write(Object.assign({}, page.shown, {
                        colors: Tokens.withDefaults(page.shown.colors, page.shown.dark)
                    })));
                    page.say(qsTr("Copied “%1” as JSON.").arg(page.shown.name));
                }
            }
            IconButton {
                icon: "download"
                label: qsTr("Export this theme to Downloads")
                onActivated: {
                    const result = ThemeFiles.save(Object.assign({}, page.shown, {
                        colors: Tokens.withDefaults(page.shown.colors, page.shown.dark)
                    }));
                    page.say(result.error ?? qsTr("Exported to %1").arg(result.path), result.error !== undefined);
                    page.writtenTo = result.path ?? "";
                }
            }
            IconButton {
                visible: page.own
                icon: "trash"
                label: qsTr("Delete this theme")
                onActivated: page.deleting = true
            }
            TextButton {
                enabled: page.draft !== null
                primary: true
                text: qsTr("Save")
                label: qsTr("Save (Ctrl+S)")
                onClicked: page.save()
            }
        }
        Flickable {
            y: tools.height + Tokens.padMedium
            width: parent.width
            height: parent.height - y
            contentHeight: editor.implicitHeight + Tokens.padLarge
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            ThemeEditor {
                id: editor

                width: parent.width - Tokens.padSmall
                theme: page.shown
                onChanged: (theme, what) => page.change(theme, what)
                onSettled: page.changing = ""
            }
        }
    }
}
