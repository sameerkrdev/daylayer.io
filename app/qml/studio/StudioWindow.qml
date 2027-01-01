// SPDX-License-Identifier: GPL-3.0-or-later
// The image editor (CAP-003, CAP-013 to CAP-018): the tools at the left, the framed picture in the
// middle with a MarkupCanvas over it and the tool's options below, and at the right the picture's
// colours, frame and size, and what lies on it.
// In code mode (CAP-027) the sidebar also edits the code, its title, language and theme, and C++
// renders them as the picture.
// C++ (StudioBackend) renders the frame preview and the finished image, so both come from the
// same code; the canvas works in picture pixels and is shown scaled to fit.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Window {
    id: root

    required property StudioBackend backend
    property string message: ""

    readonly property var frameLayout: backend.layout(FrameStyle.style, backend.pictureSize)

    property string side: "adjust" // What the sidebar shows: "adjust", "frame" or "size".
    // The left column: the markup tools, with those that change the picture itself among them.
    readonly property var tools: {
        const list = markup.tools.filter(tool => tool.tool !== "eraser").map(tool => ({
                    id: tool.tool,
                    icon: tool.icon,
                    text: tool.short,
                    label: MarkupTools.labelWithKey(tool)
                }));
        list.splice(1, 0, {
            id: "crop",
            icon: "frame",
            text: qsTr("Crop"),
            label: qsTr("Crop")
        });
        return list.concat([
            {
                id: "remove",
                icon: "eraser",
                text: qsTr("Remove"),
                label: qsTr("Remove a thing, a colour or a drawing")
            },
            {
                id: "picture",
                icon: "image",
                text: qsTr("Picture"),
                label: qsTr("Add a picture")
            }
        ]);
    }
    readonly property bool removing: ["cover", "clear"].includes(fixes.tool) || (fixes.tool === "" && markup.tool === "eraser")
    readonly property string current: fixes.tool === "crop" ? "crop" : (removing ? "remove" : markup.tool)

    function choose(id: string): void {
        if (id === "picture") {
            backend.chooseImage();
        } else if (id === "crop" || id === "remove") {
            markup.chooseTool("");
            fixes.tool = current === id ? "" : (id === "crop" ? "crop" : "cover");
        } else {
            fixes.tool = "";
            markup.chooseTool(id);
        }
        markup.restoreFocus();
    }

    // What the markup has to come back to when a change of the picture is undone.
    function markupNow(): var {
        markup.commitText();
        return {
            marks: markup.marks,
            history: markup.history
        };
    }
    function adjust(values: var): void {
        const now = markupNow();
        markup.history = [];
        markup.future = [];
        backend.adjust(values, now);
    }
    function edit(change: string, options: var): bool {
        message = "";
        const now = markupNow();
        if (!backend.edit(change, options, now))
            return false;
        markup.reset();
        return true;
    }

    function renderCode() {
        root.backend.setCode(codeInput.text, Preferences.codeLanguage, Preferences.codeTheme, titleInput.text);
    }

    function copy() {
        markup.commitText();
        root.message = root.backend.copy(FrameStyle.style, markup.marks) ? qsTr("Copied to the clipboard.") : qsTr("Could not copy the image.");
    }

    function save() {
        markup.commitText();
        const path = root.backend.save(FrameStyle.style, markup.marks, Preferences.studioFormat);
        if (path !== "")
            root.message = qsTr("Saved %1").arg(path);
    }

    title: qsTr("Image editor")
    width: 1280
    height: 800
    minimumWidth: 900
    minimumHeight: 560
    color: Tokens.canvas

    // Typing re-renders the code at most every 150 ms.
    Timer {
        id: codeTimer

        interval: 150
        onTriggered: root.renderCode()
    }

    Connections {
        function onRestored(kept: var) {
            markup.reset();
            markup.marks = kept.marks;
            markup.history = kept.history;
        }
        function onOpened() {
            markup.reset();
            fixes.tool = "";
            root.side = root.backend.codeMode ? "frame" : "adjust";
            root.message = "";
            if (root.backend.codeMode)
                root.renderCode();
        }
        function onImageChosen(url: url) {
            markup.addImage(url);
        }
        function onBackgroundChosen(path: string) {
            Preferences.studioImage = path;
            Preferences.studioBackground = "image";
        }
        function onFailed(text: string) {
            root.message = text;
        }

        target: root.backend
    }

    // Words such as "Saved" go after a while.
    onMessageChanged: if (message !== "")
        messageGone.restart()
    Timer {
        id: messageGone

        interval: 8000
        onTriggered: root.message = ""
    }

    AppBar {
        id: topBar

        note: root.message || [root.backend.name, root.backend.pictureSize.width > 0 ? qsTr("%1 × %2").arg(root.backend.pictureSize.width).arg(root.backend.pictureSize.height) : ""].filter(part => part !== "").join(", ")
        alert: root.message !== ""
        trailing: [
            UseInButton {
                function pathToUse(): string {
                    markup.commitText();
                    return root.backend.save(FrameStyle.style, markup.marks, Preferences.studioFormat);
                }
                // Reading needs no file.
                function send(id: string): void {
                    if (id === "read-text")
                        root.backend.readText();
                    else
                        UseIn.send(id, pathToUse());
                }

                kind: "image"
                without: "image-editor"
            },
            TextButton {
                icon: "clipboard"
                text: qsTr("Copy")
                label: qsTr("Copy (Ctrl+C)")
                onClicked: root.copy()
            },
            TextButton {
                primary: true
                text: qsTr("Save")
                label: qsTr("Save to the screenshot folder (Ctrl+S)")
                onClicked: root.save()
            }
        ]

        TextButton {
            icon: "folder"
            text: qsTr("Open")
            label: qsTr("Open another image")
            onClicked: root.backend.openFile()
        }
        IconButton {
            icon: "undo"
            label: qsTr("Undo (Ctrl+Z)")
            enabled: markup.history.length > 0 || markup.moreToUndo
            onActivated: markup.undo()
        }
        IconButton {
            icon: "redo"
            label: qsTr("Redo (Ctrl+Shift+Z)")
            enabled: markup.future.length > 0 || (markup.moreToRedo && markup.history.length === 0)
            onActivated: markup.redo()
        }
    }

    // Tools.
    Rectangle {
        id: rail

        y: topBar.height
        width: 76
        height: parent.height - y
        color: Tokens.side

        Flickable {
            anchors.fill: parent
            contentHeight: toolColumn.implicitHeight + 2 * Tokens.padSmall
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            Column {
                id: toolColumn

                x: Tokens.padSmall
                y: Tokens.padSmall
                width: parent.width - 2 * x
                spacing: 1
                Accessible.role: Accessible.PageTabList
                Accessible.name: qsTr("Tools")

                Repeater {
                    model: root.tools

                    ToolTab {
                        required property var modelData

                        icon: modelData.icon
                        text: modelData.text
                        label: modelData.label
                        current: root.current === modelData.id && markup.pickFor === ""
                        onChosen: root.choose(modelData.id)
                    }
                }
            }
        }
        Rectangle {
            anchors.right: parent.right
            width: 1
            height: parent.height
            color: Tokens.border
        }
    }

    // The framed picture.
    Item {
        id: stage

        readonly property real fit: frameLayout.width > 0 ? Math.max(0.01, Math.min(1, (width - 2 * Tokens.padLarge) / frameLayout.width, (height - 2 * Tokens.padLarge) / frameLayout.height)) : 1
        readonly property var frameLayout: root.frameLayout

        x: rail.width
        y: topBar.height
        width: parent.width - x - side.width
        height: options.y - y

        // A checkerboard shows where the frame is see-through.
        Canvas {
            anchors.fill: frame
            visible: Preferences.studioBackground === "none"
            onPaint: {
                const ctx = getContext("2d");
                ctx.fillStyle = "#FFFFFF";
                ctx.fillRect(0, 0, width, height);
                ctx.fillStyle = "#E3E5E8";
                for (let y = 0; y < height; y += 10)
                    for (let x = (y / 10) % 2 * 10; x < width; x += 20)
                        ctx.fillRect(x, y, 10, 10);
            }
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
        }
        Image {
            id: frame

            anchors.centerIn: parent
            width: stage.frameLayout.width * stage.fit
            height: stage.frameLayout.height * stage.fit
            cache: false
            source: root.backend.pictureSize.width > 0 ? "image://studio/frame/" + root.backend.serial + "/" + (stage.fit * Screen.devicePixelRatio).toFixed(4) + "/" + encodeURIComponent(JSON.stringify(FrameStyle.style)) : ""
            Accessible.role: Accessible.Graphic
            Accessible.name: qsTr("Preview of the framed image")
        }
        MarkupCanvas {
            id: markup

            x: frame.x + stage.frameLayout.x * stage.fit
            y: frame.y + stage.frameLayout.y * stage.fit
            width: root.backend.pictureSize.width
            height: root.backend.pictureSize.height
            scale: stage.fit
            transformOrigin: Item.TopLeft
            uiScale: 1 / stage.fit
            handlesPointer: true
            styleOutside: true
            tool: Preferences.screenshotTool
            pixelatedSource: root.backend.pictureSize.width > 0 ? "image://studio/pixel/" + root.backend.serial : ""
            canPickColor: true
            onColorWanted: (x, y) => markup.applyPickedColor(root.backend.colorAt(x, y))
            // Its keys choose a tool too, which ends cropping and removing.
            onToolChanged: if (tool !== "")
                fixes.tool = ""
            moreToUndo: root.backend.canUndo
            moreToRedo: root.backend.canRedo
            onUndoMore: root.backend.undoEdit(root.markupNow())
            onRedoMore: root.backend.redoEdit(root.markupNow())
            onKeyPressed: event => {
                if (fixes.tool !== "" && event.key === Qt.Key_Escape)
                    fixes.tool = "";
                else if (fixes.tool === "crop" && [Qt.Key_Return, Qt.Key_Enter].includes(event.key))
                    fixes.crop();
                else if (event.matches(StandardKey.Copy))
                    root.copy();
                else if (event.matches(StandardKey.Save))
                    root.save();
                else
                    return;
                event.accepted = true;
            }
        }
        RetouchLayer {
            id: fixes

            x: markup.x
            y: markup.y
            width: markup.width * stage.fit
            height: markup.height * stage.fit
            fit: stage.fit
            onEdited: (change, options) => {
                if (root.edit(change, options) && change === "crop")
                    tool = "";
                markup.restoreFocus();
            }
        }
    }

    // The options of the tool.
    Rectangle {
        id: options

        x: rail.width
        y: parent.height - height
        width: stage.width
        height: 48
        color: Tokens.surface

        Divider {}
        Flickable {
            anchors.fill: parent
            contentWidth: Math.max(width, optionRow.width + 2 * Tokens.padMedium)
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Row {
                id: optionRow

                x: Math.max(Tokens.padMedium, (parent.width - width) / 2)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Tokens.padMedium

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.current === "" && markup.selectedMark ? MarkupTools.all.find(tool => tool.tool === markup.selectedMark.kind)?.short ?? qsTr("Picture") : (root.current === "" ? qsTr("Click something on the picture to change it") : root.tools.find(tool => tool.id === root.current)?.text ?? "")
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                }
                FixBar {
                    visible: root.current === "crop" || root.current === "remove"
                    retouch: fixes
                    canvas: markup
                }
                ToolOptions {
                    visible: any && root.current !== "crop" && root.current !== "remove"
                    canvas: markup
                    allColors: true
                }
            }
        }
    }

    // The picture's own settings.
    Rectangle {
        id: side

        x: parent.width - width
        y: topBar.height
        width: 288
        height: parent.height - topBar.height
        color: Tokens.surface

        Rectangle {
            width: 1
            height: parent.height
            color: Tokens.border
        }
        MarkList {
            id: layers

            canvas: markup
            x: Tokens.padLarge
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Tokens.padMedium
            width: parent.width - 2 * x
        }
        Divider {
            y: layers.y - Tokens.padSmall
        }

        Flickable {
            id: sideFlick

            anchors.fill: parent
            anchors.leftMargin: 1
            anchors.bottomMargin: parent.height - layers.y + Tokens.padSmall
            contentHeight: settings.implicitHeight + 2 * Tokens.padLarge
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollThumb {}

            Column {
                id: settings

                x: Tokens.padLarge
                y: Tokens.padLarge
                width: sideFlick.width - 2 * Tokens.padLarge
                spacing: Tokens.padMedium

                Column {
                    visible: root.backend.codeMode
                    width: parent.width
                    spacing: Tokens.padMedium

                    SectionHeader {
                        text: qsTr("Code")
                    }
                    TextArea {
                        id: codeInput

                        width: parent.width
                        monospace: true
                        label: qsTr("Paste or type code")
                        text: "def greet(name):\n    \"\"\"Say hello.\"\"\"\n    return f\"Hello, {name}!\"\n\nprint(greet(\"world\"))\n"
                        onEdited: codeTimer.restart()
                    }
                    TextArea {
                        id: titleInput

                        width: parent.width
                        singleLine: true
                        label: qsTr("Title, such as a file name")
                        onEdited: codeTimer.restart()
                    }
                    SectionHeader {
                        text: qsTr("Language")
                    }
                    Flow {
                        width: parent.width
                        spacing: Tokens.space

                        Repeater {
                            model: root.backend.codeLanguages

                            IconButton {
                                required property string modelData

                                text: modelData
                                label: modelData
                                bordered: true
                                checked: Preferences.codeLanguage === modelData
                                onActivated: {
                                    Preferences.codeLanguage = modelData;
                                    root.renderCode();
                                }
                            }
                        }
                    }
                    SectionHeader {
                        text: qsTr("Theme")
                    }
                    Flow {
                        width: parent.width
                        spacing: Tokens.space

                        Repeater {
                            model: root.backend.codeThemes

                            IconButton {
                                required property var modelData

                                text: modelData.name
                                label: qsTr("%1 theme").arg(modelData.name)
                                swatch: modelData.background
                                bordered: true
                                checked: Preferences.codeTheme === modelData.name
                                onActivated: {
                                    Preferences.codeTheme = modelData.name;
                                    root.renderCode();
                                }
                            }
                        }
                    }
                }

                Segmented {
                    visible: !root.backend.codeMode
                    options: [["adjust", qsTr("Adjust")], ["frame", qsTr("Frame")], ["size", qsTr("Size")]].map(entry => ({
                                value: entry[0],
                                label: entry[1]
                            }))
                    current: root.side
                    onChosen: value => root.side = value
                }
                AdjustSettings {
                    visible: root.side === "adjust"
                    width: parent.width
                    values: root.backend.adjustments
                    onChanged: values => root.adjust(values)
                }
                FrameSettings {
                    visible: root.side === "frame"
                    width: parent.width
                    onPictureWanted: root.backend.chooseBackground()
                }
                EditSettings {
                    visible: root.side === "size"
                    width: parent.width
                    pictureSize: root.backend.pictureSize
                    formats: root.backend.formats
                    onEdited: (change, options) => root.edit(change, options)
                }
            }
        }
    }
}
