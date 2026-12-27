// SPDX-License-Identifier: GPL-3.0-or-later
// Which part of the screen is recorded, if any.
import QtQuick
import Daylayer

Segmented {
    options: {
        const all = [
            {
                value: "area",
                label: qsTr("Area")
            },
            {
                value: "screen",
                label: qsTr("Screen")
            },
            {
                value: "window",
                label: qsTr("Window or app")
            }
        ];
        // These are also offered while chosen, so that they can be seen and changed.
        if (RecordingDevices.hasWorkspaces || Preferences.recordSource === "workspace")
            all.splice(2, 0, {
                value: "workspace",
                label: qsTr("This desktop")
            });
        if (Application.screens.length > 1 || Preferences.recordSource === "desktop")
            all.push({
                value: "desktop",
                label: qsTr("All screens")
            });
        all.push({
            value: "none",
            label: qsTr("Only sound and webcam")
        });
        return all;
    }
    current: Preferences.recordSource
    onChosen: value => Preferences.recordSource = value
}
