// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"
#include "palette_item.h"

#include <QList>
#include <QString>
#include <QVariant>

#include <functional>
#include <utility>

namespace daylayer::app {

class Companion;
class PaletteModel;

// What the palette's tools with a class of their own need from the launcher.
struct ToolHost {
    using Next = std::function<QString(const QString&)>;
    using Suggestions = QList<std::pair<QString, QString>>;

    Companion* companion = nullptr;
    PaletteModel* model = nullptr;
    core::PaletteStore* store = nullptr;
    // As Launcher::ask() and pageCommand().
    std::function<void(const QString& title, const QString& prompt, const Next& next,
                       const Suggestions& suggestions)>
        ask;
    std::function<PaletteItem(const QString& id, const QString& icon, const QStringList& keywords,
                              const PalettePage& page)>
        pageCommand;
    std::function<void(const QString& name, const QVariant& value)> setPreference;
    std::function<void()> hide; // The palette, after a form.
};

} // namespace daylayer::app
