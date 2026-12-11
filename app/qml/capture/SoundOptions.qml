// SPDX-License-Identifier: GPL-3.0-or-later
// Which microphone is recorded, and how sounds are kept.
import QtQuick
import Daylayer

Column {
    id: options

    spacing: Tokens.padSmall

    SettingRow {
        icon: "microphone"
        title: qsTr("Microphone")
        description: RecordingDevices.microphones.length === 0 ? qsTr("No microphone found.") : ""
    }
    Segmented {
        x: 34
        wrapWidth: options.width - x
        options: [
            {
                value: "",
                label: qsTr("The desktop's choice")
            }
        ].concat(RecordingDevices.microphones)
        current: Preferences.microphoneDevice
        onChosen: value => Preferences.microphoneDevice = value
    }
    SettingRow {
        icon: "layers"
        title: qsTr("Separate sound tracks")
        description: qsTr("For video editors: the microphone and the computer's sound also get a track each.")

        Toggle {
            checked: Preferences.recordingSeparateTracks
            label: qsTr("Separate sound tracks")
            onToggled: value => Preferences.recordingSeparateTracks = value
        }
    }
}
