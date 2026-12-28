// SPDX-License-Identifier: GPL-3.0-or-later
// Whether the title and picture of a link are fetched. Off at first: it asks the website.
import QtQuick
import Daylayer

SettingRow {
    title: qsTr("Title and picture of links")
    description: qsTr("For the marked link in the clipboard history, also the first one when it opens, and in the palette's preview. Daylayer then opens that page on its own, so the website sees your address (IP), the link and the time. Links that look private, such as those with a token or to reset a password, are left alone, but that is a guess.")

    Toggle {
        checked: Preferences.webPreviews
        label: qsTr("Title and picture of links")
        onToggled: value => Preferences.webPreviews = value
    }
}
