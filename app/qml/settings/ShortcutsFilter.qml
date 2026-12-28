// SPDX-License-Identifier: GPL-3.0-or-later
// The search and the filter of the shortcuts page, in the window's top bar.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Row {
    id: filter

    readonly property string query: words.text
    property string show: "all" // all, keys, alias, on or off
    property string feature // An ExtensionCatalog id; empty for all.

    spacing: Tokens.padSmall

    TextArea {
        id: words

        implicitWidth: 190
        singleLine: true
        label: qsTr("Search by name or alias")
    }
    PickList {
        anchors.verticalCenter: parent.verticalCenter
        title: qsTr("Show")
        options: [
            {
                value: "all",
                label: qsTr("All categories")
            },
            {
                value: "keys",
                label: qsTr("Hotkey set")
            },
            {
                value: "alias",
                label: qsTr("Alias set")
            },
            {
                value: "on",
                label: qsTr("Enabled")
            },
            {
                value: "off",
                label: qsTr("Disabled")
            }
        ].concat([...ExtensionCatalog.all].sort((a, b) => a.name.localeCompare(b.name)).map(entry => ({
                    value: "feature:" + entry.id,
                    label: entry.name
                })))
        current: filter.feature !== "" ? "feature:" + filter.feature : filter.show
        onChosen: value => {
            filter.feature = value.startsWith("feature:") ? value.slice(8) : "";
            filter.show = filter.feature !== "" ? "all" : value;
        }
    }
}
