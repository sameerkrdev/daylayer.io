// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"
#include "core/palette/trigger.h"
#include "preferences.h"

#include <QString>
#include <QStringList>

#include <optional>

namespace daylayer::app {

// Which of Daylayer's shortcuts, other than `id`, gets in the way of `keys` (INP-123).
struct ShortcutOwner {
    QString id;
    QString title;
    bool builtIn = false; // One of preferences::builtInShortcuts().
    core::KeyClash clash = core::KeyClash::None;
};
[[nodiscard]] inline std::optional<ShortcutOwner>
shortcutOwner(const core::PaletteStore& store, const QString& keys, const QString& id) {
    for (const core::PaletteStore::Shortcut& other : store.shortcuts()) {
        const core::KeyClash clash = core::keyClash(keys, other.keys);
        if (other.id != id && clash != core::KeyClash::None) {
            return ShortcutOwner{
                .id = other.id, .title = other.title, .builtIn = false, .clash = clash};
        }
    }
    for (const preferences::BuiltInShortcut& other : preferences::builtInShortcuts()) {
        const core::KeyClash clash = core::keyClash(keys, preferences::shortcutKeys(other));
        if (other.id != id && clash != core::KeyClash::None) {
            return ShortcutOwner{
                .id = other.id, .title = other.description, .builtIn = true, .clash = clash};
        }
    }
    return {};
}

// The first steps of all of them, which nothing else can have.
[[nodiscard]] inline QStringList usedKeys(const core::PaletteStore& store) {
    QStringList used;
    for (const preferences::BuiltInShortcut& shortcut : preferences::builtInShortcuts()) {
        used << core::keySteps(preferences::shortcutKeys(shortcut)).first;
    }
    for (const core::PaletteStore::Shortcut& shortcut : store.shortcuts()) {
        used << core::keySteps(shortcut.keys).first;
    }
    return used;
}

} // namespace daylayer::app
