// SPDX-License-Identifier: GPL-3.0-or-later
// The settings of the palette's cards: whether they show, and a dialog with the row as it is now
// above all the cards there are. Cards are sized and moved in the row, as in the palette itself.
pragma ComponentBehavior: Bound

import QtQuick
import Daylayer

Column {
    id: page

    required property SettingsBackend backend
    readonly property Extensions extensions: backend.extensions
    property bool managing: false // Kept by the window, as a command can open it too.
    signal manageWanted(bool on)
    readonly property int most: 4
    readonly property var chosen: Preferences.widgets.split(" ").filter(id => id in kinds)
    // [icon, name, what it shows, the feature it belongs to]
    readonly property var kinds: (extensions?.cards ?? []).reduce((all, card) => Object.assign(all, {
            [card.id]: ["grid", card.title, qsTr("From the extension %1. Its program runs when the palette opens, at most every five minutes.").arg(card.name), "extensions"]
        }), Object.assign({}, own))
    readonly property var own: ({
            next: ["calendar", qsTr("Next event"), qsTr("Your next meeting today; Enter joins its call when it is near."), "calendar"],
            schedule: ["calendar", qsTr("Today"), qsTr("How many events are left today and until when; Enter shows your schedule."), "calendar"],
            notes: ["note", qsTr("Notes"), qsTr("The note you changed last; Enter opens it."), "notes"],
            media: ["sound", qsTr("Now playing"), qsTr("The song or video; Enter plays or pauses it."), "systemCommands"],
            focus: ["timer", qsTr("Focus time"), qsTr("The minutes left, or a way to start."), "focus"],
            reminders: ["bell", qsTr("Reminders"), qsTr("The next timer or reminder."), "everyday"],
            weather: ["weather", qsTr("Weather"), qsTr("Now and today, for the place below. Sends its name to open-meteo.com when the palette opens, at most every half hour."), "web"],
            clock: ["timer", qsTr("Clock"), qsTr("The time in another city."), "calculator"]
        })

    function set(id: string, on: bool): void {
        const others = chosen.filter(other => other !== id);
        Preferences.widgets = (on ? others.concat(id) : others).join(" ");
        backend.palette.refreshWidgets();
    }

    spacing: Tokens.padMedium

    Card {
        width: parent.width

        Column {
            width: parent.width
            spacing: Tokens.padMedium

            SettingRow {
                title: qsTr("Show the cards")
                description: qsTr("Above the empty palette. Off hides them and keeps your choice.")

                Toggle {
                    checked: Preferences.widgetsShown
                    label: qsTr("Show the cards")
                    onToggled: value => {
                        Preferences.widgetsShown = value;
                        page.backend.palette.refreshWidgets();
                    }
                }
            }
            SettingRow {
                title: qsTr("Manage the cards")
                description: page.chosen.length === 0 ? qsTr("None are chosen.") : page.chosen.map(id => page.kinds[id][1]).join(", ")

                TextButton {
                    text: qsTr("Manage")
                    label: qsTr("Manage the cards")
                    onClicked: page.manageWanted(true)
                }
            }
        }
    }

    component Place: SettingRow {
        id: place

        property string text
        property string hint
        signal edited(string text)

        TextArea {
            singleLine: true
            label: place.hint
            text: place.text
            onEdited: text => {
                place.edited(text);
                page.backend.palette.refreshWidgets();
            }
        }
    }

    Loader {
        visible: false // The sheet is in the window; a column would keep its place.
        active: page.managing
        sourceComponent: Sheet {
            title: qsTr("Manage the cards")
            icon: "layers"
            tint: "#64D2FF"
            cardWidth: 820
            onClosed: page.manageWanted(false)
            Component.onCompleted: page.backend.palette.refreshWidgets()

            Column {
                width: parent.width
                spacing: Tokens.padMedium

                Rectangle {
                    width: parent.width
                    height: row.height + 2 * Tokens.padSmall
                    radius: Tokens.radiusCard
                    color: Tokens.surface
                    border.color: row.activeFocus ? Tokens.focus : Tokens.border
                    border.width: row.activeFocus ? Tokens.focusWidth : 1

                    WidgetRow {
                        id: row

                        function runKeys(keys: string): bool {
                            const actions = page.backend.palette.widgetActions(current);
                            const at = actions.findIndex(action => action.keys === keys);
                            if (at >= 0)
                                page.backend.palette.runWidget(current, at);
                            return at >= 0;
                        }

                        x: Tokens.padSmall
                        y: Tokens.padSmall
                        width: parent.width - 2 * x
                        cards: page.backend.palette.widgets
                        activeFocusOnTab: true
                        onActiveFocusChanged: current = activeFocus ? Math.max(0, current) : -1
                        onKeysWanted: keys => runKeys(keys)
                        // Left and Right choose; the rest is as in the palette. Enter is not: here
                        // it would play music or leave the settings.
                        Keys.onPressed: event => {
                            const plus = event.key === Qt.Key_Plus && event.modifiers & Qt.ControlModifier;
                            const keys = plus ? "Ctrl+=" : page.backend.palette.keysText(event.key, event.modifiers);
                            const ours = ["Ctrl+=", "Ctrl+-", "Ctrl+Alt+Left", "Ctrl+Alt+Right", "Ctrl+D"].includes(keys) && runKeys(keys);
                            event.accepted = ours || ((event.key === Qt.Key_Left || event.key === Qt.Key_Right) && handleKey(event));
                        }
                    }
                    Text {
                        visible: row.cards.length === 0
                        anchors.centerIn: parent
                        text: Preferences.widgetsShown ? qsTr("Choose a card below") : qsTr("The cards are hidden now")
                        color: Tokens.muted
                        font.pointSize: Tokens.textBody
                    }
                }
                Text {
                    width: parent.width
                    text: qsTr("Drag a card to move it, or the gap between two to size them. With the keyboard: Ctrl+Alt+← →, Ctrl + and −, and Ctrl+D takes one out.")
                    color: Tokens.muted
                    wrapMode: Text.WordWrap
                    font.pointSize: Tokens.textHint
                }
                Flow {
                    id: all

                    width: parent.width
                    spacing: Tokens.padSmall

                    Repeater {
                        model: Object.keys(page.kinds)

                        Rectangle {
                            id: kind

                            required property string modelData
                            readonly property var about: page.kinds[modelData]
                            readonly property var feature: ExtensionCatalog.find(about[3])
                            readonly property bool chosen: page.chosen.includes(modelData)
                            readonly property bool ready: Preferences[feature.setting]
                            readonly property bool fits: chosen || page.chosen.length < page.most

                            function toggle(): void {
                                if (fits)
                                    page.set(modelData, !chosen);
                            }

                            width: Math.floor((all.width - all.spacing) / 2)
                            height: 86
                            radius: Tokens.radiusCard
                            color: Tokens.surface
                            opacity: fits ? 1 : 0.5
                            border.width: chosen || activeFocus ? 2 : 1
                            border.color: activeFocus ? Tokens.focus : chosen ? "#34C759" : Tokens.border
                            activeFocusOnTab: true
                            Accessible.role: Accessible.CheckBox
                            Accessible.name: about[1]
                            Accessible.description: details.text
                            Accessible.checked: chosen
                            Accessible.onPressAction: toggle()
                            Keys.onSpacePressed: toggle()

                            Icon {
                                id: kindIcon

                                x: Tokens.padMedium
                                y: Tokens.padMedium
                                width: 20
                                height: 20
                                name: kind.about[0]
                                color: Tokens.muted
                            }
                            Column {
                                anchors.left: kindIcon.right
                                anchors.leftMargin: Tokens.padSmall
                                anchors.right: parent.right
                                anchors.rightMargin: Tokens.padLarge + Tokens.padSmall
                                y: Tokens.padMedium
                                spacing: 2

                                Text {
                                    width: parent.width
                                    text: kind.about[1]
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    color: Tokens.text
                                    font.pointSize: Tokens.textBody
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    id: details

                                    width: parent.width
                                    text: kind.ready ? kind.about[2] : qsTr("Turn on %1 first; the card is hidden until then.").arg(kind.feature.name)
                                    textFormat: Text.PlainText
                                    wrapMode: Text.WordWrap
                                    maximumLineCount: 3
                                    elide: Text.ElideRight
                                    color: Tokens.muted
                                    font.pointSize: Tokens.textHint
                                }
                            }
                            Icon {
                                visible: kind.chosen
                                anchors.right: parent.right
                                anchors.rightMargin: Tokens.padSmall
                                y: Tokens.padSmall
                                width: 16
                                height: 16
                                name: "check"
                                color: "#34C759"
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: kind.toggle()
                            }
                        }
                    }
                }
                Text {
                    visible: page.chosen.length >= page.most
                    width: parent.width
                    text: qsTr("Four cards fit. Take one out to choose another.")
                    color: Tokens.muted
                    wrapMode: Text.WordWrap
                    font.pointSize: Tokens.textHint
                }
                Place {
                    visible: page.chosen.includes("weather")
                    title: qsTr("Weather for")
                    description: qsTr("A town, such as Delhi. Nothing is asked while this is empty. Its name goes to open-meteo.com.")
                    hint: qsTr("Town")
                    text: Preferences.widgetWeatherPlace
                    onEdited: text => Preferences.widgetWeatherPlace = text
                }
                Place {
                    visible: page.chosen.includes("clock")
                    title: qsTr("Clock for")
                    description: qsTr("A city or time zone, such as Tokyo or UTC.")
                    hint: qsTr("City")
                    text: Preferences.widgetClockPlace
                    onEdited: text => Preferences.widgetClockPlace = text
                }
                TextButton {
                    anchors.right: parent.right
                    primary: true
                    text: qsTr("Done")
                    onClicked: page.manageWanted(false)
                }
            }
        }
    }
}
