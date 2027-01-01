// SPDX-License-Identifier: GPL-3.0-or-later
// What the search in the sidebar finds, in place of the list of pages: each page with its settings
// under it. `entries` is a list of {page, title, description, icon, tint, own}, where `own` is the
// page itself, and pages come before their settings.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

ListView {
    id: finder

    property var entries: []
    property string typed
    readonly property var words: typed.trim().toLowerCase().split(/\s+/).filter(word => word !== "")
    // Every word has to be there. A page shows when it fits or when something on it does.
    readonly property var found: {
        if (words.length === 0)
            return [];
        const has = text => words.every(word => text.toLowerCase().includes(word));
        const result = [];
        for (const page of entries.filter(entry => entry.own)) {
            const on = entries.filter(entry => !entry.own && entry.page === page.page);
            const named = on.filter(entry => has(entry.title));
            const about = on.filter(entry => !has(entry.title) && has([page.title, entry.title, entry.description].join(" ")));
            if (has(page.title + " " + page.description) || named.length + about.length > 0)
                result.push({
                    page: page,
                    rank: has(page.title) ? 0 : (named.length > 0 ? 1 : 2),
                    rows: [page, ...named, ...(named.length > 0 ? [] : about)].slice(0, 8)
                });
        }
        return [0, 1, 2].reduce((all, rank) => all.concat(...result.filter(group => group.rank === rank).map(group => group.rows)), []).slice(0, 60);
    }
    signal chosen(var entry, var words)

    function take(): void {
        const entry = found[currentIndex];
        if (entry)
            chosen(entry, words);
    }

    clip: true
    spacing: 2
    model: found
    highlightMoveDuration: 0
    boundsBehavior: Flickable.StopAtBounds

    ScrollThumb {}

    onFoundChanged: currentIndex = 0
    Accessible.role: Accessible.List
    Accessible.name: qsTr("Settings that match")

    Text {
        visible: finder.words.length > 0 && finder.count === 0
        x: Tokens.padSmall
        y: Tokens.padSmall
        text: qsTr("Nothing matches")
        color: Tokens.muted
        font.pointSize: Tokens.textBody
    }

    delegate: Rectangle {
        id: result

        required property var modelData
        required property int index

        width: ListView.view.width
        height: 32
        radius: Tokens.radiusControl
        color: ListView.isCurrentItem ? Tokens.selected : (resultMouse.containsMouse ? Tokens.elevated : "transparent")
        Accessible.role: Accessible.ListItem
        Accessible.name: name.plain
        Accessible.selected: ListView.isCurrentItem
        Accessible.onPressAction: finder.chosen(modelData, finder.words)

        IconTile {
            visible: result.modelData.own === true
            x: 6
            anchors.verticalCenter: parent.verticalCenter
            icon: result.modelData.icon ?? ""
            tint: result.modelData.tint ?? "#8E8E93"
        }
        MarkedText {
            id: name

            x: 6 + 22 + Tokens.padSmall
            width: parent.width - x - Tokens.padSmall
            anchors.verticalCenter: parent.verticalCenter
            elide: Text.ElideRight
            maximumLineCount: 1
            plain: result.modelData.title.replace(/%\d/g, "…")
            marks: finder.words
            color: result.modelData.own ? Tokens.text : Tokens.muted
            font.pointSize: Tokens.textBody
            font.weight: result.modelData.own ? Font.Medium : Font.Normal
        }
        MouseArea {
            id: resultMouse

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                finder.currentIndex = result.index;
                finder.take();
            }
        }
    }
}
