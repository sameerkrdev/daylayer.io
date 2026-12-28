// SPDX-License-Identifier: GPL-3.0-or-later
// Makes or changes a set of apps with their places: at the left a picture of the screen with the
// windows, at the right the apps, and for the chosen one what it opens and where it goes. `start`
// is TilingBackend.wanted.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Sheet {
    id: sheet

    required property TilingBackend tiling
    property var start: ({})
    readonly property string old: start.old ?? ""
    property string name: start.name ?? ""
    property string others: start.others ?? ""
    property var windows: start.windows ?? []
    property int chosen: 0
    property bool filling: false // Waits for the open windows.
    property string problem
    readonly property var apps: tiling.apps()
    readonly property var window: windows[chosen] ?? null
    readonly property string firstScreen: tiling.screens[0]?.key ?? ""
    readonly property string shownScreen: window?.screen || firstScreen
    readonly property var screen: tiling.screens.find(one => one.key === shownScreen) ?? tiling.screens[0] ?? null
    // The windows on the screen of the picture, by their place in `windows`.
    readonly property var shown: windows.map((window, at) => at).filter(at => (windows[at].screen || firstScreen) === shownScreen)

    function change(changes: var): void {
        windows = windows.map((window, at) => at === chosen ? Object.assign({}, window, changes) : window);
    }
    function add(id: string): void {
        const app = apps.find(one => one.value === id);
        // The next free half, then on top of the last.
        const half = windows.length % 2;
        windows = windows.concat([
            {
                app: id,
                name: app.label,
                icon: app.icon.slice(4),
                argument: "",
                screen: "",
                x: half / 2,
                y: 0,
                width: 0.5,
                height: 1,
                maximized: false,
                desktop: 0
            }
        ]);
        chosen = windows.length - 1;
    }
    // A part of the screen as it is typed, in percent.
    function set(key: string, text: string): void {
        const typed = Number(text);
        if (text === "" || isNaN(typed))
            return;
        const least = key === "width" || key === "height" ? 0.01 : 0;
        change({
            [key]: Math.max(least, Math.min(1, typed / 100)),
            maximized: false
        });
    }
    function put(anchor: string): void {
        const at = (low, high, size) => anchor.includes(low) ? 0 : anchor.includes(high) ? 1 - size : (1 - size) / 2;
        change({
            x: at("left", "right", window.width),
            y: at("top", "bottom", window.height),
            maximized: false
        });
    }
    // The grid's button for where the chosen window is; empty for a place of its own.
    function anchorOf(place: var): string {
        const side = (from, size, low, high) => Math.abs(from) < 0.005 ? low : Math.abs(from + size - 1) < 0.005 ? high : Math.abs(from + size / 2 - 0.5) < 0.005 ? "" : null;
        const across = side(place.x, place.width, "left", "right");
        const down = side(place.y, place.height, "top", "bottom");
        if (across === null || down === null || place.width > 0.995 && place.height > 0.995)
            return "";
        // Something as wide as the screen is at both sides.
        const words = [place.height > 0.995 ? "" : down, place.width > 0.995 ? "" : across].filter(word => word !== "");
        return words.join("-") || "center";
    }
    function save(): void {
        problem = tiling.saveWorkspace(old, name, windows, others);
        if (problem === "")
            closed();
    }

    title: old !== "" ? qsTr("Change %1").arg(old) : qsTr("New set of apps")
    icon: "layers"
    cardWidth: 920
    onSubmitted: save()

    Connections {
        target: sheet.tiling
        enabled: sheet.filling
        function onOpenWindowsRead(windows: var): void {
            sheet.filling = false;
            sheet.problem = windows.length === 0 ? qsTr("There are no app windows on this desktop.") : "";
            sheet.windows = sheet.windows.concat(windows);
        }
    }

    component Label: Text {
        color: Tokens.muted
        font.pointSize: Tokens.textHint
    }
    component Part: LengthField {
        required property string key

        width: (side.width - Tokens.padSmall) / 2
        units: false
        placeholder: ""
        length: ({
                value: String(Math.round((sheet.window?.[key] ?? 0) * 1000) / 10),
                percent: true
            })
        onChanged: length => sheet.set(key, length.value)
    }

    Column {
        width: parent.width
        spacing: Tokens.padMedium

        Row {
            width: parent.width
            spacing: Tokens.padLarge

            Column {
                width: parent.width - side.width - parent.spacing
                spacing: Tokens.padMedium

                ScreenPicture {
                    width: parent.width
                    screenWidth: sheet.screen?.width ?? 1920
                    screenHeight: sheet.screen?.height ?? 1080
                    name: sheet.screen?.name ?? ""
                    empty: qsTr("Add an app to get started")
                    windows: sheet.shown.map(at => sheet.windows[at].maximized ? Object.assign({}, sheet.windows[at], {
                            x: 0,
                            y: 0,
                            width: 1,
                            height: 1
                        }) : sheet.windows[at])
                    chosen: sheet.shown.indexOf(sheet.chosen)
                    onPicked: index => sheet.chosen = sheet.shown[index]
                }
                Flow {
                    width: parent.width
                    spacing: Tokens.padSmall

                    PickList {
                        title: qsTr("Add an app")
                        text: qsTr("Add an app")
                        label: title
                        options: sheet.apps
                        onChosen: value => sheet.add(value)
                    }
                    TextButton {
                        text: qsTr("Add open windows")
                        onClicked: {
                            sheet.filling = true;
                            sheet.tiling.readOpenWindows();
                        }
                    }
                }
                Repeater {
                    model: sheet.windows

                    Rectangle {
                        id: row

                        required property var modelData
                        required property int index

                        width: parent?.width ?? 0
                        height: 36
                        radius: Tokens.radiusControl
                        color: index === sheet.chosen ? Tokens.selected : "transparent"
                        border.width: activeFocus ? Tokens.focusWidth : 0
                        border.color: Tokens.focus
                        activeFocusOnTab: true
                        Accessible.role: Accessible.ListItem
                        Accessible.name: modelData.name
                        Accessible.selected: index === sheet.chosen
                        Accessible.onPressAction: sheet.chosen = index
                        Keys.onSpacePressed: sheet.chosen = index

                        TapHandler {
                            onTapped: sheet.chosen = row.index
                        }
                        PaletteIcon {
                            id: rowIcon

                            x: Tokens.padSmall
                            anchors.verticalCenter: parent.verticalCenter
                            width: 20
                            height: 20
                            source: row.modelData.icon !== "" ? "app:" + row.modelData.icon : ""
                        }
                        Text {
                            anchors.left: rowIcon.right
                            anchors.leftMargin: Tokens.padSmall
                            anchors.right: takeOut.left
                            anchors.verticalCenter: parent.verticalCenter
                            text: row.modelData.name + (row.modelData.argument !== "" ? " · " + row.modelData.argument : "")
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: Tokens.text
                            font.pointSize: Tokens.textBody
                        }
                        IconButton {
                            id: takeOut

                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            icon: "close"
                            label: qsTr("Take %1 out").arg(row.modelData.name)
                            onActivated: {
                                const at = row.index;
                                sheet.windows = sheet.windows.filter((window, other) => other !== at);
                                sheet.chosen = Math.max(0, Math.min(sheet.chosen, sheet.windows.length - 1));
                            }
                        }
                    }
                }
            }
            Column {
                id: side

                width: 290
                spacing: Tokens.padSmall

                Label {
                    text: qsTr("Name")
                }
                TextArea {
                    width: parent.width
                    singleLine: true
                    tabMoves: true
                    label: qsTr("Name, such as Work")
                    text: sheet.name
                    onEdited: text => sheet.name = text
                    onAccepted: sheet.save()
                    Component.onCompleted: Qt.callLater(edit)
                }
                Column {
                    visible: sheet.window !== null
                    width: parent.width
                    spacing: Tokens.padSmall

                    Label {
                        text: qsTr("App")
                    }
                    PickList {
                        title: qsTr("App")
                        options: sheet.apps
                        current: sheet.window?.app ?? ""
                        text: sheet.window?.name ?? ""
                        onChosen: value => {
                            const app = sheet.apps.find(one => one.value === value);
                            sheet.change({
                                app: value,
                                name: app.label,
                                icon: app.icon.slice(4)
                            });
                        }
                    }
                    Label {
                        text: qsTr("Opens")
                    }
                    TextArea {
                        width: parent.width
                        singleLine: true
                        tabMoves: true
                        label: qsTr("A link, a file, a folder or arguments")
                        text: sheet.window?.argument ?? ""
                        onEdited: text => sheet.change({
                                argument: text
                            })
                    }
                    Label {
                        text: qsTr("Size")
                    }
                    Row {
                        spacing: Tokens.padSmall

                        Part {
                            key: "width"
                            letter: qsTr("W")
                            label: qsTr("Width")
                        }
                        Part {
                            key: "height"
                            letter: qsTr("H")
                            label: qsTr("Height")
                        }
                    }
                    Label {
                        text: qsTr("Offset")
                    }
                    Row {
                        spacing: Tokens.padSmall

                        Part {
                            key: "x"
                            letter: "X"
                            label: qsTr("From the left")
                        }
                        Part {
                            key: "y"
                            letter: "Y"
                            label: qsTr("From the top")
                        }
                    }
                    Label {
                        text: qsTr("Position")
                    }
                    Row {
                        spacing: Tokens.padMedium

                        AnchorGrid {
                            current: sheet.window && !sheet.window.maximized ? sheet.anchorOf(sheet.window) : ""
                            onChosen: anchor => {
                                if (anchor !== "")
                                    sheet.put(anchor);
                            }
                        }
                        TextButton {
                            anchors.verticalCenter: parent.verticalCenter
                            primary: sheet.window?.maximized === true
                            text: qsTr("Maximised")
                            onClicked: sheet.change({
                                maximized: !sheet.window.maximized
                            })
                        }
                    }
                    Label {
                        visible: screenList.visible
                        text: qsTr("Screen")
                    }
                    PickList {
                        id: screenList

                        visible: sheet.tiling.screens.length > 1
                        title: qsTr("Screen")
                        options: sheet.tiling.screens.map(one => ({
                                    value: one.key,
                                    label: one.name
                                }))
                        current: sheet.shownScreen
                        onChosen: value => sheet.change({
                                screen: value
                            })
                    }
                    Label {
                        text: qsTr("GNOME desktop, 0 for the one you are on")
                    }
                    Stepper {
                        bordered: true
                        value: sheet.window?.desktop ?? 0
                        from: 0
                        to: 36
                        label: qsTr("GNOME desktop")
                        onMoved: value => sheet.change({
                                desktop: value
                            })
                    }
                }
                Label {
                    text: qsTr("Other windows")
                }
                PickList {
                    title: qsTr("Other windows")
                    options: [
                        {
                            value: "",
                            label: qsTr("Stay")
                        },
                        {
                            value: "minimize",
                            label: qsTr("Minimise")
                        },
                        {
                            value: "close",
                            label: qsTr("Close")
                        }
                    ]
                    current: sheet.others
                    onChosen: value => sheet.others = value
                }
            }
        }
        Text {
            width: parent.width
            text: sheet.problem !== "" ? sheet.problem : qsTr("What the apps open and where they go is saved on this computer only.")
            color: sheet.problem !== "" ? Tokens.error : Tokens.muted
            wrapMode: Text.Wrap
            font.pointSize: Tokens.textHint
        }
        Row {
            anchors.right: parent.right
            spacing: Tokens.padSmall

            TextButton {
                text: qsTr("Cancel")
                onClicked: sheet.closed()
            }
            TextButton {
                primary: true
                text: sheet.old !== "" ? qsTr("Save") : qsTr("Create")
                label: text + " (Ctrl+Enter)"
                onClicked: sheet.save()
            }
        }
    }
}
