// SPDX-License-Identifier: GPL-3.0-or-later
// Says that another GNOME extension does the same as one of Daylayer's, and turns that one off when
// the user presses the button; never by itself. `numbers`: the monitor's in the top bar.
import QtQuick
import Daylayer

Card {
    id: card

    required property DesktopWidgetsBackend widgets
    property bool numbers: false
    readonly property string other: numbers ? widgets.otherNumbers : widgets.other
    property string said

    visible: other !== "" || said !== ""
    Component.onCompleted: widgets.look()

    SettingRow {
        icon: "info"
        title: card.other !== "" ? qsTr("%1 is on too").arg(card.other) : card.said
        description: card.other === "" ? "" : (card.said !== "" ? card.said : qsTr("It is another extension that does the same. You can keep both. If you turn it off, you can turn it on again in the Extensions app."))

        TextButton {
            visible: card.other !== ""
            text: qsTr("Turn it off")
            label: qsTr("Turn off %1").arg(card.other)
            onClicked: card.said = card.widgets.turnOffOther(card.numbers)
        }
    }
}
