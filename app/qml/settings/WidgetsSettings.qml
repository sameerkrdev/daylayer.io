// SPDX-License-Identifier: GPL-3.0-or-later
// The settings of the palette's cards: which ones, in what order, and the places they are about.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    property Extensions extensions: null
    readonly property int most: 4
    readonly property var chosen: Preferences.widgets.split(" ").filter(id => id in kinds)
    // [icon, name, what it shows, the feature it belongs to]
    readonly property var kinds: (extensions?.cards ?? []).reduce((all, card) => Object.assign(all, {
            [card.id]: ["grid", card.title, qsTr("From the extension %1. Its program runs when the palette opens, at most every five minutes.").arg(card.name), "extensions"]
        }), Object.assign({}, own))
    readonly property var own: ({
            next: ["calendar", qsTr("Next event"), qsTr("Your next meeting today; Enter joins its call when it is near."), "calendar"],
            schedule: ["calendar", qsTr("Today"), qsTr("How many events are left today and until when; Enter shows your schedule."), "calendar"],
            notes: ["pen", qsTr("Notes"), qsTr("The note you changed last; Enter opens it."), "notes"],
            media: ["sound", qsTr("Now playing"), qsTr("The song or video; Enter plays or pauses it."), "systemCommands"],
            focus: ["timer", qsTr("Focus time"), qsTr("The minutes left, or a way to start."), "everyday"],
            reminders: ["bell", qsTr("Reminders"), qsTr("The next timer or reminder."), "everyday"],
            weather: ["weather", qsTr("Weather"), qsTr("Now and today, for the place below. Sends its name to open-meteo.com when the palette opens, at most every half hour."), "web"],
            clock: ["timer", qsTr("Clock"), qsTr("The time in another city."), "calculator"]
        })
    // Chosen ones in their order, then the rest.
    readonly property var order: chosen.concat(Object.keys(kinds).filter(id => !chosen.includes(id)))

    function set(id, on) {
        const others = chosen.filter(other => other !== id);
        Preferences.widgets = (on ? others.concat(id) : others).join(" ");
    }
    function move(id, step) {
        const list = chosen.slice();
        const at = list.indexOf(id);
        list.splice(at, 1);
        list.splice(at + step, 0, id);
        Preferences.widgets = list.join(" ");
    }

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            Repeater {
                model: page.order

                SettingRow {
                    id: row

                    required property string modelData
                    readonly property var kind: page.kinds[modelData]
                    readonly property var feature: ExtensionCatalog.find(kind[3])
                    readonly property int at: page.chosen.indexOf(modelData)

                    icon: kind[0]
                    title: kind[1]
                    description: Preferences[feature.setting] ? kind[2] : qsTr("%1 Turn on %2 first; the card is hidden until then.").arg(kind[2]).arg(feature.name)

                    Row {
                        spacing: Tokens.space

                        IconButton {
                            visible: row.at >= 0
                            enabled: row.at > 0
                            icon: "forward"
                            label: qsTr("Move %1 to the left").arg(row.title)
                            onActivated: page.move(row.modelData, -1)
                        }
                        IconButton {
                            visible: row.at >= 0
                            enabled: row.at < page.chosen.length - 1
                            icon: "backward"
                            label: qsTr("Move %1 to the right").arg(row.title)
                            onActivated: page.move(row.modelData, 1)
                        }
                        Toggle {
                            anchors.verticalCenter: parent.verticalCenter
                            enabled: row.at >= 0 || page.chosen.length < page.most
                            checked: row.at >= 0
                            label: qsTr("Show %1").arg(row.title)
                            onToggled: value => page.set(row.modelData, value)
                        }
                    }
                }
            }
            Text {
                visible: page.chosen.length >= page.most
                width: parent.width
                text: qsTr("Four cards fit. Turn one off to choose another.")
                color: Tokens.muted
                wrapMode: Text.WordWrap
                font.pointSize: Tokens.textHint
            }
        }
    }
    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                icon: "weather"
                title: qsTr("Weather for")
                description: qsTr("A town, such as Delhi. Nothing is asked while this is empty.")

                TextArea {
                    singleLine: true
                    label: qsTr("Town")
                    text: Preferences.widgetWeatherPlace
                    onEdited: text => Preferences.widgetWeatherPlace = text
                }
            }
            SettingRow {
                icon: "timer"
                title: qsTr("Clock for")
                description: qsTr("A city or time zone, such as Tokyo or UTC.")

                TextArea {
                    singleLine: true
                    label: qsTr("City")
                    text: Preferences.widgetClockPlace
                    onEdited: text => Preferences.widgetClockPlace = text
                }
            }
        }
    }
}
