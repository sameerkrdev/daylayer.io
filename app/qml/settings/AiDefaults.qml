// SPDX-License-Identifier: GPL-3.0-or-later
// Tells the AI's backend when another model is chosen, on whichever page. One for the settings
// window, as a page may be left before the setting is written.
import QtQuick
import Daylayer

Timer {
    id: saved

    required property AiBackend backend
    readonly property string chosen: [Preferences.paletteAssistant, Preferences.aiQuickModel, Preferences.aiChatModel, Preferences.aiCommandModel].join("\n")

    interval: 700 // Settings are written after half a second.
    onChosenChanged: restart()
    onTriggered: backend.readDefault()
}
