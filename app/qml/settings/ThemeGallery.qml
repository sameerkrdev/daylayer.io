// SPDX-License-Identifier: GPL-3.0-or-later
// The themes that come with Daylayer, each as a small palette: one press uses it for its look,
// light or dark. Nothing is downloaded. The Themes page then has the tools to copy and edit it.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: gallery

    property string look: "all" // all, light or dark
    property string message
    readonly property var themes: ThemeCatalog.builtIn.filter(theme => look === "all" || theme.dark === (look === "dark"))

    function isUsed(theme: var): bool {
        return (theme.dark ? Preferences.themeDark : Preferences.themeLight) === theme.name;
    }
    function pick(theme: var): void {
        // Another press goes back to Daylayer's own.
        const name = isUsed(theme) ? "" : theme.name;
        ThemeCatalog.use(name, theme.dark);
        if (name === "")
            message = theme.dark ? qsTr("Daylayer's own colours again while the desktop is dark.") : qsTr("Daylayer's own colours again while the desktop is light.");
        else
            message = theme.dark ? qsTr("“%1” is used while the desktop is dark.").arg(name) : qsTr("“%1” is used while the desktop is light.").arg(name);
    }

    spacing: Tokens.padMedium

    Text {
        width: parent.width
        text: qsTr("Made for Daylayer, with every text easy to read. Press one to use it, and again to go back. One is for the light look and one for the dark look.")
        color: Tokens.muted
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textBody
    }
    Segmented {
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
        current: gallery.look
        onChosen: value => gallery.look = value
    }
    Text {
        visible: text !== ""
        width: parent.width
        text: gallery.message
        textFormat: Text.PlainText
        color: Tokens.text
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textBody
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }
    Flow {
        width: parent.width
        spacing: Tokens.padMedium

        Repeater {
            model: gallery.themes

            Column {
                id: choice

                required property var modelData
                readonly property bool used: gallery.isUsed(modelData)

                width: Math.floor((gallery.width - Tokens.padMedium) / 2)
                spacing: Tokens.space

                Rectangle {
                    width: parent.width
                    height: 200
                    radius: Tokens.radiusCard
                    color: "transparent"
                    border.width: Tokens.focusWidth
                    border.color: activeFocus ? Tokens.text : (choice.used ? Tokens.focus : "transparent")
                    activeFocusOnTab: true
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: choice.modelData.name
                    Accessible.checked: choice.used
                    Accessible.onPressAction: gallery.pick(choice.modelData)
                    Keys.onSpacePressed: gallery.pick(choice.modelData)
                    Keys.onReturnPressed: gallery.pick(choice.modelData)

                    ThemePreview {
                        anchors.fill: parent
                        anchors.margins: 5
                        colors: Tokens.withDefaults(choice.modelData.colors, choice.modelData.dark)
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: gallery.pick(choice.modelData)
                    }
                }
                Text {
                    leftPadding: Tokens.space
                    width: parent.width
                    text: choice.used ? qsTr("%1, in use").arg(choice.modelData.name) : choice.modelData.name
                    elide: Text.ElideRight
                    color: Tokens.text
                    font.pointSize: Tokens.textBody
                    font.weight: choice.used ? Font.DemiBold : Font.Normal
                }
            }
        }
    }
}
