// SPDX-License-Identifier: GPL-3.0-or-later
// The image editor: the markup toolbar on top, the framed picture in the middle with a
// MarkupCanvas over it, and frame and export settings on the right (CAP-003, CAP-013 to CAP-018).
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

    property string side: "frame" // What the sidebar shows: "frame", "adjust" or "edit".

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

    // Saves the picture and takes it to another part of the media app.
    function send(page: string): void {
        markup.commitText();
        const path = root.backend.save(FrameStyle.style, markup.marks, Preferences.studioFormat);
        if (path !== "")
            root.backend.mediaWanted(page, path);
    }

    function save() {
        markup.commitText();
        const path = root.backend.save(FrameStyle.style, markup.marks, Preferences.studioFormat);
        if (path !== "")
            root.message = qsTr("Saved %1").arg(path);
    }

    title: qsTr("Daylayer image editor")
    width: 1200
    height: 780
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
            if (root.backend.codeMode)
                root.side = "frame";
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

    // Tools.
    Rectangle {
        id: topBar

        width: parent.width
        height: tools.y + tools.implicitHeight + Tokens.padSmall
        color: Tokens.surface

        MediaSwitch {
            id: tabs

            visible: Preferences.mediaEnabled
            x: Tokens.padMedium
            y: Tokens.padSmall
            current: "image"
            onChosen: value => {
                if (value !== "image")
                    root.backend.mediaWanted(value, "");
            }
        }

        MarkupToolbar {
            id: tools

            x: Tokens.padMedium
            y: tabs.visible ? tabs.y + tabs.height + Tokens.padSmall : Tokens.padSmall
            canvas: markup
            canAddImage: true
            onImageRequested: root.backend.chooseImage()

            IconButton {
                icon: "folder"
                label: qsTr("Open another image")
                onActivated: root.backend.openFile()
            }
            IconButton {
                visible: Preferences.readerEnabled && !root.backend.codeMode
                icon: "text"
                text: qsTr("Copy text")
                label: qsTr("Copy the text and codes in the picture")
                onActivated: root.backend.readText()
            }
        }
        Divider {
            anchors.bottom: parent.bottom
        }
    }

    // The framed picture.
    Item {
        id: stage

        readonly property real fit: frameLayout.width > 0 ? Math.max(0.01, Math.min(1, (width - 2 * Tokens.padLarge) / frameLayout.width, (height - 2 * Tokens.padLarge) / frameLayout.height)) : 1
        readonly property var frameLayout: root.frameLayout

        y: topBar.height
        width: parent.width - side.width
        height: parent.height - topBar.height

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
            tool: Preferences.screenshotTool
            pixelatedSource: root.backend.pictureSize.width > 0 ? "image://studio/pixel/" + root.backend.serial : ""
            canPickColor: true
            onColorWanted: (x, y) => markup.applyPickedColor(root.backend.colorAt(x, y))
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

    // Frame and export settings.
    Rectangle {
        id: side

        x: parent.width - width
        y: topBar.height
        width: 320
        height: parent.height - topBar.height
        color: Tokens.surface

        Rectangle {
            width: 1
            height: parent.height
            color: Tokens.border
        }

        Flickable {
            id: sideFlick

            anchors.fill: parent
            anchors.leftMargin: 1
            contentHeight: settings.implicitHeight + 2 * Tokens.padLarge
            clip: true
            boundsBehavior: Flickable.StopAtBounds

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
                    options: [["frame", qsTr("Frame")], ["adjust", qsTr("Adjust")], ["edit", qsTr("Crop and fix")]].map(entry => ({
                                value: entry[0],
                                label: entry[1]
                            }))
                    current: root.side
                    onChosen: value => {
                        root.side = value;
                        if (value !== "edit")
                            fixes.tool = "";
                    }
                }
                AdjustSettings {
                    visible: root.side === "adjust"
                    width: parent.width
                    values: root.backend.adjustments
                    onChanged: values => root.adjust(values)
                }
                EditSettings {
                    visible: root.side === "edit"
                    width: parent.width
                    retouch: fixes
                    pictureSize: root.backend.pictureSize
                    onEdited: (change, options) => root.edit(change, options)
                    onStarted: markup.restoreFocus()
                }
                FrameSettings {
                    visible: root.side === "frame"
                    width: parent.width
                    onPictureWanted: root.backend.chooseBackground()
                }

                SectionHeader {
                    text: qsTr("Export")
                }
                Segmented {
                    options: root.backend.formats.map(f => ({
                                value: f,
                                label: f === "jpg" ? "JPEG" : f.toUpperCase()
                            }))
                    current: Preferences.studioFormat
                    onChosen: value => Preferences.studioFormat = value
                }
                Row {
                    spacing: Tokens.padSmall

                    IconButton {
                        primary: true
                        icon: "clipboard"
                        iconColor: Tokens.surface
                        text: qsTr("Copy")
                        label: qsTr("Copy (Ctrl+C)")
                        onActivated: root.copy()
                    }
                    TextButton {
                        icon: "folder"
                        text: qsTr("Save")
                        label: qsTr("Save to the screenshot folder (Ctrl+S)")
                        onClicked: root.save()
                    }
                }
                Row {
                    visible: Preferences.mediaEnabled
                    spacing: Tokens.padSmall

                    TextButton {
                        icon: "film"
                        text: qsTr("Add to the video")
                        label: qsTr("Save it and add it to the video editor")
                        onClicked: root.send("editor")
                    }
                    TextButton {
                        icon: "sliders"
                        text: qsTr("Use in a tool")
                        label: qsTr("Save it and open it in the media tools")
                        onClicked: root.send("tools")
                    }
                }
                Text {
                    visible: root.message !== ""
                    width: parent.width
                    text: root.message
                    color: Tokens.muted
                    wrapMode: Text.Wrap
                    font.pointSize: Tokens.textHint
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }
            }
        }
    }
}
