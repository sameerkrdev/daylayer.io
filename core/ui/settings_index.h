// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QList>
#include <QString>

namespace daylayer::core {

// One setting, as the search of the settings window finds it.
struct SettingPlace {
    QString page;  // As SettingsWindow.qml calls it, such as "windows".
    QString file;  // The QML type that has it: the context of its translation.
    QString title; // May have "%1" in it.
    QString description;
};

// The settings that are in the QML files themselves, so that no list of them has to be kept.
// `sources` has the text of each QML type; the pages are those of "SettingsWindow". Reads the
// layout that qmlformat gives.
[[nodiscard]] QList<SettingPlace> settingsIndex(const QHash<QString, QString>& sources);

} // namespace daylayer::core
