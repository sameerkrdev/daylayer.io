// SPDX-License-Identifier: GPL-3.0-or-later
// Themes: which one is used while the desktop is light and dark, and making, importing and
// sharing them.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    property var editing: null // {theme, original}
    property string message
    property bool failed: false
    property string writtenTo // The file made last.
    property bool pasting: false
    signal galleryWanted

    function say(text, problem) {
        message = text;
        failed = problem === true;
        writtenTo = "";
    }
    function edit(theme, original) {
        say("");
        editing = {
            theme: {
                name: theme.name,
                dark: theme.dark,
                colors: Object.assign({}, theme.colors)
            },
            original
        };
    }
    function take(theme) {
        if (theme.error !== undefined) {
            say(theme.error, true);
            return;
        }
        const name = ThemeCatalog.save(theme, "");
        ThemeCatalog.use(name, theme.dark);
        pasting = false;
        say(theme.dark ? qsTr("Added “%1”. It is used while the desktop is dark.").arg(name) : qsTr("Added “%1”. It is used while the desktop is light.").arg(name));
    }

    spacing: Tokens.padMedium

    Connections {
        function onChosen(theme) {
            page.take(theme);
        }

        target: ThemeFiles
    }

    // Editing covers the rest.
    Loader {
        active: page.editing !== null
        visible: active
        width: parent.width
        sourceComponent: ThemeEditor {
            theme: page.editing.theme
            original: page.editing.original
            onSaved: name => {
                const dark = theme.dark;
                page.editing = null;
                ThemeCatalog.use(name, dark);
                page.say(qsTr("Saved “%1”.").arg(name));
            }
            onCancelled: page.editing = null
        }
    }
    Column {
        visible: page.editing === null
        width: parent.width
        spacing: Tokens.padMedium

        Text {
            width: parent.width
            text: qsTr("Choose one theme for the light look and one for the dark look. General decides which look is on.")
            color: Tokens.muted
            wrapMode: Text.WordWrap
            font.pointSize: Tokens.textBody
        }
        Rectangle {
            visible: page.message !== ""
            width: parent.width
            height: said.implicitHeight + 2 * Tokens.padMedium
            radius: Tokens.radiusControl
            color: "transparent"
            border.color: page.failed ? Tokens.error : Tokens.border

            Text {
                id: said

                x: Tokens.padMedium
                y: Tokens.padMedium
                width: parent.width - 2 * x - (show.visible ? show.width + Tokens.padMedium : 0)
                text: page.message
                textFormat: Text.PlainText
                color: page.failed ? Tokens.error : Tokens.text
                wrapMode: Text.Wrap
                font.pointSize: Tokens.textBody
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
            TextButton {
                id: show

                visible: page.writtenTo !== ""
                anchors.right: parent.right
                anchors.rightMargin: Tokens.space
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Show in folder")
                onClicked: page.backend.backup.showInFolder(page.writtenTo)
            }
        }
        Repeater {
            model: [false, true]

            Column {
                id: look

                required property bool modelData // Whether it is the dark one.
                readonly property string used: modelData ? Preferences.themeDark : Preferences.themeLight

                width: parent.width
                spacing: Tokens.padMedium

                SectionHeader {
                    text: look.modelData ? qsTr("Dark") : qsTr("Light")
                }
                Flow {
                    width: parent.width
                    spacing: Tokens.padMedium

                    Repeater {
                        model: [
                            {
                                name: "",
                                dark: look.modelData,
                                colors: {}
                            }
                        ].concat(ThemeCatalog.chosenOnes.filter(theme => theme.dark === look.modelData))

                        Column {
                            id: choice

                            required property var modelData
                            readonly property string title: modelData.name || qsTr("Daylayer")
                            readonly property bool used: look.used === modelData.name
                            readonly property bool own: ThemeCatalog.own.some(theme => theme.name === modelData.name)

                            function pick() {
                                ThemeCatalog.use(modelData.name, look.modelData);
                            }

                            width: Math.floor((look.width - 2 * Tokens.padMedium) / 3)
                            spacing: Tokens.space

                            Rectangle {
                                width: parent.width
                                height: 140
                                radius: Tokens.radiusCard
                                color: "transparent"
                                border.width: Tokens.focusWidth
                                border.color: activeFocus ? Tokens.text : (choice.used ? Tokens.focus : "transparent")
                                activeFocusOnTab: true
                                Accessible.role: Accessible.RadioButton
                                Accessible.name: choice.title
                                Accessible.checked: choice.used
                                Accessible.onPressAction: choice.pick()
                                Keys.onSpacePressed: choice.pick()
                                Keys.onReturnPressed: choice.pick()

                                ThemePreview {
                                    anchors.fill: parent
                                    anchors.margins: 5
                                    colors: Tokens.withDefaults(choice.modelData.colors, look.modelData)
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: choice.pick()
                                }
                            }
                            Item {
                                width: parent.width
                                height: 30

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    leftPadding: Tokens.space
                                    width: parent.width - tools.width - Tokens.space
                                    text: choice.title
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    color: Tokens.text
                                    font.pointSize: Tokens.textBody
                                    font.weight: choice.used ? Font.DemiBold : Font.Normal
                                }
                                Row {
                                    id: tools

                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter

                                    IconButton {
                                        icon: choice.own ? "pen" : "duplicate"
                                        label: choice.own ? qsTr("Edit %1").arg(choice.title) : qsTr("Copy %1 and edit it").arg(choice.title)
                                        onActivated: page.edit(choice.own ? choice.modelData : {
                                            name: qsTr("My %1").arg(choice.title),
                                            dark: look.modelData,
                                            colors: Tokens.withDefaults(choice.modelData.colors, look.modelData)
                                        }, choice.own ? choice.modelData.name : "")
                                    }
                                    IconButton {
                                        id: share

                                        visible: choice.modelData.name !== ""
                                        icon: "clipboard"
                                        label: qsTr("Copy %1 as JSON").arg(choice.title)
                                        onActivated: {
                                            page.backend.palette.copy(ThemeFiles.write(choice.modelData));
                                            page.say(qsTr("Copied “%1” as JSON.").arg(choice.title));
                                        }
                                    }
                                    IconButton {
                                        visible: share.visible
                                        icon: "folder"
                                        label: qsTr("Export %1 to Downloads").arg(choice.title)
                                        onActivated: {
                                            const result = ThemeFiles.save(choice.modelData);
                                            page.say(result.error ?? qsTr("Exported to %1").arg(result.path), result.error !== undefined);
                                            page.writtenTo = result.path ?? "";
                                        }
                                    }
                                    IconButton {
                                        visible: choice.own
                                        icon: "trash"
                                        label: qsTr("Delete %1").arg(choice.title)
                                        onActivated: {
                                            const theme = choice.modelData;
                                            if (Preferences.confirmDeleting && page.message !== question) {
                                                page.say(question);
                                                return;
                                            }
                                            ThemeCatalog.remove(theme.name);
                                            page.say("");
                                        }

                                        readonly property string question: qsTr("Press Delete again to remove “%1”.").arg(choice.title)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        SectionHeader {
            text: qsTr("Add a theme")
        }
        Card {
            width: parent.width

            Column {
                width: parent.width
                spacing: Tokens.padMedium

                SettingRow {
                    icon: "grid"
                    title: qsTr("Theme gallery")
                    description: qsTr("%1 ready themes that came with Daylayer. The one you use then shows here, to copy and change.").arg(ThemeCatalog.builtIn.length)

                    TextButton {
                        text: qsTr("Open the gallery")
                        onClicked: page.galleryWanted()
                    }
                }

                SettingRow {
                    icon: "accent"
                    title: qsTr("Import a theme")
                    description: qsTr("From a file, or from JSON that someone sent you. Only names and values of colours are taken from it.")

                    Row {
                        spacing: Tokens.padSmall

                        TextButton {
                            text: qsTr("Paste…")
                            onClicked: page.pasting = !page.pasting
                        }
                        TextButton {
                            icon: "folder"
                            text: qsTr("Choose a file…")
                            onClicked: ThemeFiles.choose()
                        }
                    }
                }
                TextArea {
                    id: pasted

                    visible: page.pasting
                    width: parent.width
                    implicitHeight: 120
                    monospace: true
                    label: qsTr("The theme as JSON")
                }
                TextButton {
                    visible: page.pasting
                    text: qsTr("Add")
                    primary: true
                    onClicked: page.take(ThemeFiles.read(pasted.text))
                }
            }
        }
    }
}
