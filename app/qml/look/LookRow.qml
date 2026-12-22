// SPDX-License-Identifier: GPL-3.0-or-later
// A setting of the desktop by its id (core/look/look_settings.h), with its control as the child.
// It is not there when this desktop does not have the setting.
import QtQuick
import Daylayer

SettingRow {
    required property LookBackend backend
    required property string key
    readonly property var value: backend.values[key]

    function set(value: var): void {
        backend.change(key, value);
    }

    visible: value !== undefined
}
