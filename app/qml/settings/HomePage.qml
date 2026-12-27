// SPDX-License-Identifier: GPL-3.0-or-later
// Home: a welcome with the palette's keys, the tour and the guide, then every feature (each one an
// extension, ADR 0012) with a search, which ones to show and in what order, and a card for each. A
// card opens the feature's page. Only the system ones start on; C++ reads the switches through
// preferences::extensionOn().
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    property string query: ""
    property string showing: "all" // all, on or off
    property string order: "relevance" // relevance or name
    readonly property int onCount: ExtensionCatalog.all.filter(e => Preferences[e.setting]).length
    // How well an extension matches the search: its name first, then what it does. 0: not at all.
    readonly property var shown: {
        const words = query.toLowerCase().split(/\s+/).filter(w => w !== "");
        const score = entry => {
            const name = entry.name.toLowerCase();
            const text = [entry.description].concat(entry.uses.map(u => u.join(" "))).join(" ").toLowerCase();
            let total = 1;
            for (const word of words) {
                if (name.startsWith(word))
                    total += 3;
                else if (name.includes(word))
                    total += 2;
                else if (text.includes(word))
                    total += 1;
                else
                    return 0;
            }
            return total;
        };
        const list = ExtensionCatalog.all.map((entry, index) => ({
                    entry: entry,
                    index: index,
                    score: score(entry)
                })).filter(m => m.score > 0 && (showing === "all" || Preferences[m.entry.setting] === (showing === "on")));
        if (order === "name")
            list.sort((a, b) => a.entry.name.localeCompare(b.entry.name));
        else
            list.sort((a, b) => b.score - a.score || a.index - b.index); // Ties: the catalog's order.
        return list.map(m => m.entry);
    }
    signal opened(string id)
    signal tourWanted

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Item {
            width: parent.width
            height: Math.max(logo.height, welcome.implicitHeight)

            Logo {
                id: logo

                width: 56
                height: 56
            }
            Column {
                id: welcome

                x: logo.width + Tokens.padLarge
                width: parent.width - x
                spacing: Tokens.padSmall

                Text {
                    width: parent.width
                    text: qsTr("Open the palette from anywhere with %1").arg(page.backend.builtInKeys("toggle-palette") || qsTr("its shortcut"))
                    color: Tokens.text
                    wrapMode: Text.WordWrap
                    font.pointSize: 15
                    font.weight: Font.DemiBold
                }
                Text {
                    width: parent.width
                    text: qsTr("Type an app, a file, a sum or a command. Ctrl+K shows what else the chosen row can do.")
                    color: Tokens.muted
                    wrapMode: Text.WordWrap
                    font.pointSize: Tokens.textBody
                }
                Flow {
                    width: parent.width
                    spacing: Tokens.padSmall

                    TextButton {
                        primary: true
                        icon: "search"
                        text: qsTr("Open the palette")
                        onClicked: page.backend.tryInPalette("")
                    }
                    TextButton {
                        icon: "star"
                        text: qsTr("Take the tour")
                        onClicked: page.tourWanted()
                    }
                    TextButton {
                        icon: "info"
                        text: qsTr("Guide")
                        onClicked: page.opened("guide")
                    }
                }
            }
        }
    }
    Notice {
        visible: page.backend.shortcutProblem !== ""
        text: qsTr("Daylayer's shortcuts are not set up, so its keys do nothing yet.")

        TextButton {
            primary: true
            text: qsTr("Set them up")
            onClicked: page.backend.retryShortcuts()
        }
    }
    Card {
        visible: !page.backend.runAtLogin
        width: parent.width

        SettingRow {
            icon: "power"
            title: qsTr("Daylayer does not start when you log in")
            description: qsTr("Its shortcuts work only while it runs.")

            TextButton {
                text: qsTr("Start at login")
                onClicked: page.backend.runAtLogin = true
            }
        }
    }
    SectionHeader {
        text: qsTr("Features")
    }
    Text {
        width: parent.width
        text: qsTr("Turn on what you need. Click a feature to see how it works and change its settings.")
        color: Tokens.muted
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textBody
    }
    TextArea {
        width: parent.width
        singleLine: true
        label: qsTr("Search features")
        onEdited: text => page.query = text
    }
    Flow {
        width: parent.width
        spacing: Tokens.padMedium

        Segmented {
            current: page.showing
            options: [
                {
                    value: "all",
                    label: qsTr("All")
                },
                {
                    value: "on",
                    label: qsTr("On")
                },
                {
                    value: "off",
                    label: qsTr("Off")
                }
            ]
            onChosen: value => page.showing = value
        }
        Segmented {
            current: page.order
            options: [
                {
                    value: "relevance",
                    label: qsTr("Best match")
                },
                {
                    value: "name",
                    label: qsTr("Name")
                }
            ]
            onChosen: value => page.order = value
        }
    }
    SectionHeader {
        text: qsTr("%1 features, %2 on").arg(ExtensionCatalog.all.length).arg(page.onCount)
    }
    Text {
        visible: page.shown.length === 0
        text: qsTr("No feature matches.")
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }
    // One compact row per feature, as the Modules list on PowerToys' Home: icon, name and what it
    // does, its switch, and a chevron to its page.
    Card {
        visible: page.shown.length > 0
        width: parent.width

        Column {
            width: parent.width

            Repeater {
                model: page.shown

                Rectangle {
                    id: row

                    required property var modelData
                    required property int index

                    width: parent.width
                    height: 56
                    radius: Tokens.radiusControl
                    color: rowMouse.containsMouse ? Tokens.elevated : "transparent"
                    border.color: activeFocus ? Tokens.focus : "transparent"
                    border.width: activeFocus ? Tokens.focusWidth : 0
                    activeFocusOnTab: true
                    Keys.onSpacePressed: page.opened(modelData.id)
                    Keys.onReturnPressed: page.opened(modelData.id)
                    Keys.onEnterPressed: page.opened(modelData.id)
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.name
                    Accessible.description: modelData.description
                    Accessible.onPressAction: page.opened(modelData.id)

                    Rectangle {
                        visible: row.index > 0
                        x: 48
                        width: parent.width - x
                        height: 1
                        color: Tokens.border
                    }
                    MouseArea {
                        id: rowMouse

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.opened(row.modelData.id)
                    }
                    IconTile {
                        x: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        size: 26
                        icon: row.modelData.icon
                        tint: row.modelData.tint
                    }
                    Column {
                        x: 48
                        width: toggle.x - x - Tokens.padMedium
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 2

                        Text {
                            width: parent.width
                            text: row.modelData.name
                            elide: Text.ElideRight
                            color: Tokens.text
                            font.pointSize: Tokens.textBody
                            font.weight: Font.Medium
                        }
                        Text {
                            width: parent.width
                            text: row.modelData.description
                            elide: Text.ElideRight
                            color: Tokens.muted
                            font.pointSize: Tokens.textHint
                        }
                    }
                    Toggle {
                        id: toggle

                        anchors.right: chevron.left
                        anchors.rightMargin: Tokens.padMedium
                        anchors.verticalCenter: parent.verticalCenter
                        checked: Preferences[row.modelData.setting]
                        label: qsTr("Turn on %1").arg(row.modelData.name)
                        onToggled: value => Preferences[row.modelData.setting] = value
                    }
                    Icon {
                        id: chevron

                        anchors.right: parent.right
                        anchors.rightMargin: Tokens.padSmall
                        anchors.verticalCenter: parent.verticalCenter
                        width: 16
                        height: 16
                        name: "chevron"
                        color: Tokens.muted
                    }
                }
            }
        }
    }
}
