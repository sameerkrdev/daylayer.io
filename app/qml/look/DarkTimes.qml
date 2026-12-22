// SPDX-License-Identifier: GPL-3.0-or-later
// When the desktop turns dark by itself (SYS-061, SYS-113): never, by the clock, or with the sun.
// On the System commands' page and in the customisation window.
import QtQuick
import Daylayer

Column {
    id: times

    function keep(name: string, value: var): void {
        Preferences[name] = value;
        DesktopExtras.changed();
    }

    spacing: Tokens.padMedium

    SettingRow {
        icon: "theme"
        title: qsTr("Dark mode by itself")
        description: qsTr("Changes the desktop's style at these times, while Daylayer runs. What you choose yourself in between stays until the next change.")

        Segmented {
            options: [
                {
                    value: "off",
                    label: qsTr("Off")
                },
                {
                    value: "clock",
                    label: qsTr("By the clock")
                },
                {
                    value: "sun",
                    label: qsTr("With the sun")
                }
            ]
            current: !Preferences.darkSchedule ? "off" : Preferences.darkBySun ? "sun" : "clock"
            onChosen: value => {
                Preferences.darkBySun = value === "sun";
                times.keep("darkSchedule", value !== "off");
            }
        }
    }
    SettingRow {
        visible: Preferences.darkSchedule && !Preferences.darkBySun
        icon: "timer"
        title: qsTr("Dark from and until")
        description: qsTr("In 24 hours, such as 20:00 and 07:00.")

        Row {
            spacing: Tokens.padSmall

            TimeField {
                label: qsTr("Dark from")
                time: Preferences.darkFrom
                onChanged: time => times.keep("darkFrom", time)
            }
            TimeField {
                label: qsTr("Dark until")
                time: Preferences.darkUntil
                onChanged: time => times.keep("darkUntil", time)
            }
        }
    }
    SettingRow {
        visible: Preferences.darkSchedule && Preferences.darkBySun
        icon: "weather"
        title: qsTr("Your place")
        description: DesktopExtras.sunText(Preferences.darkPlace) + " " + qsTr("Worked out on this computer. Empty takes the city of your time zone.")

        TextArea {
            implicitWidth: 180
            singleLine: true
            label: qsTr("City, or 52.5, 13.4")
            text: Preferences.darkPlace
            onEdited: text => times.keep("darkPlace", text)
        }
    }
}
