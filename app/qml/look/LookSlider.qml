// SPDX-License-Identifier: GPL-3.0-or-later
// A setting of the desktop that is a number, on a slider. `factor` turns the slider's number into
// the setting's: 0.01 for a part shown in percent.
import QtQuick
import Daylayer

LookRow {
    id: row

    property alias from: slider.from
    property alias to: slider.to
    property alias stepSize: slider.stepSize
    property alias suffix: slider.suffix
    property real factor: 1

    Slider {
        id: slider

        label: row.title
        value: (row.value ?? 0) / row.factor
        onMoved: value => row.set(value * row.factor)
    }
}
