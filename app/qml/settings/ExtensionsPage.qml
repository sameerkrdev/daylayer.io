// SPDX-License-Identifier: GPL-3.0-or-later
// Extensions (ADR 0012) as a store: a search, which ones to show and in what order, and a card
// for each. A card opens the extension's detail page. Only the system ones start on; C++ reads
// the switches through preferences::extensionOn(). Community extensions come with the store of
// ADR 0010.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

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

    spacing: Tokens.padMedium

    FontMetrics {
        id: lines

        font.pointSize: Tokens.textHint
    }
    Text {
        width: parent.width
        text: qsTr("Every feature of Daylayer is an extension. Turn on what you need. Click one to see how it works and what its settings do.")
        color: Tokens.muted
        wrapMode: Text.WordWrap
        font.pointSize: Tokens.textBody
    }
    TextArea {
        width: parent.width
        singleLine: true
        label: qsTr("Search extensions")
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
        text: qsTr("Installed: %1, %2 on").arg(ExtensionCatalog.all.length).arg(page.onCount)
    }
    Text {
        visible: page.shown.length === 0
        text: qsTr("No extension matches.")
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }
    Grid {
        id: grid

        width: parent.width
        columns: width > 620 ? 2 : 1
        spacing: Tokens.padMedium

        Repeater {
            model: page.shown

            Card {
                id: card

                required property var modelData

                width: (grid.width - (grid.columns - 1) * grid.spacing) / grid.columns
                clickable: true
                Accessible.name: modelData.name
                onClicked: page.opened(modelData.id)

                Column {
                    width: parent.width
                    spacing: Tokens.padSmall

                    Item {
                        width: parent.width
                        height: 28

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: card.modelData.icon
                            color: Tokens.focus
                        }
                        Text {
                            x: 30
                            width: parent.width - x - toggle.width - Tokens.padSmall
                            anchors.verticalCenter: parent.verticalCenter
                            text: card.modelData.name
                            elide: Text.ElideRight
                            color: Tokens.text
                            font.pointSize: Tokens.textBody
                            font.weight: Font.DemiBold
                        }
                        Toggle {
                            id: toggle

                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            checked: Preferences[card.modelData.setting]
                            label: qsTr("Turn on %1").arg(card.modelData.name)
                            onToggled: value => Preferences[card.modelData.setting] = value
                        }
                    }
                    Text {
                        width: parent.width
                        height: Math.max(implicitHeight, 2 * lines.lineSpacing) // Cards in a row are equally tall.
                        text: card.modelData.description
                        color: Tokens.muted
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        font.pointSize: Tokens.textHint
                    }
                    Text {
                        width: parent.width
                        text: [qsTr("Built in")].concat(card.modelData.system ? [qsTr("On at first")] : []).concat(card.modelData.needs !== "" ? [qsTr("Needs: %1").arg(card.modelData.needs)] : []).join("  ·  ")
                        color: Tokens.muted
                        elide: Text.ElideRight
                        font.pointSize: Tokens.textHint
                    }
                }
            }
        }
    }
    SectionHeader {
        text: qsTr("Community extensions")
    }
    Card {
        width: parent.width

        SettingRow {
            icon: "star"
            title: qsTr("The store is not open yet")
            description: qsTr("Extensions made by other people will be listed here once the store opens: reviewed, open source, and installed only when you ask. Until then, your own scripts show up in the palette.")
        }
    }
}
