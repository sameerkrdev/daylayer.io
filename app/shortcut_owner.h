// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/palette/palette_store.h"
#include "core/palette/trigger.h"
#include "preferences.h"

#include <QSettings>
#include <QString>
#include <QStringList>

#include <optional>

namespace daylayer::app {

// The built-in shortcut with this id, or that does what this command does.
[[nodiscard]] inline std::optional<preferences::BuiltInShortcut>
builtInShortcut(const QString& id) {
    for (const preferences::BuiltInShortcut& shortcut : preferences::builtInShortcuts()) {
        if (shortcut.id == id || (!id.isEmpty() && shortcut.command == id)) {
            return shortcut;
        }
    }
    return {};
}

// The keys of a command or a built-in shortcut, the same wherever they are shown. Before
// 2026-12-27 a command could have keys besides those of its built-in shortcut; they count while
// that one has none.
[[nodiscard]] inline QString keysOf(const core::PaletteStore& store, const QString& id) {
    const auto builtIn = builtInShortcut(id);
    if (!builtIn) {
        return store.keysOf(id);
    }
    const QString keys = preferences::shortcutKeys(*builtIn);
    return keys.isEmpty() ? store.keysOf(builtIn->command) : keys;
}

// Gives `id` these keys, or none, and takes them from whatever had them.
inline void setKeysOf(core::PaletteStore& store, const QString& id, const QString& title,
                      const QString& keys) {
    const auto set = [](const QString& builtIn, const QString& value) {
        QSettings().setValue(QStringLiteral("shortcuts/") + builtIn, value);
    };
    for (const preferences::BuiltInShortcut& other : preferences::builtInShortcuts()) {
        if (!keys.isEmpty() && preferences::shortcutKeys(other) == keys) {
            set(other.id, {});
        }
    }
    const auto builtIn = builtInShortcut(id);
    const QString command = builtIn ? builtIn->command : id;
    store.setShortcut({.id = command, .title = title, .keys = keys});
    if (builtIn) { // Its keys are kept in one place only.
        store.setShortcut({.id = command, .title = {}, .keys = {}});
        set(builtIn->id, keys);
    }
}

// Which of Daylayer's shortcuts, other than `id`, gets in the way of `keys` (INP-123).
struct ShortcutOwner {
    QString id;
    QString title;
    core::KeyClash clash = core::KeyClash::None;
};
[[nodiscard]] inline std::optional<ShortcutOwner>
shortcutOwner(const core::PaletteStore& store, const QString& keys, const QString& id) {
    const auto own = builtInShortcut(id);
    for (const core::PaletteStore::Shortcut& other : store.shortcuts()) {
        const core::KeyClash clash = core::keyClash(keys, other.keys);
        if (other.id != id && (!own || other.id != own->command) && clash != core::KeyClash::None) {
            return ShortcutOwner{.id = other.id, .title = other.title, .clash = clash};
        }
    }
    for (const preferences::BuiltInShortcut& other : preferences::builtInShortcuts()) {
        const core::KeyClash clash = core::keyClash(keys, preferences::shortcutKeys(other));
        if ((!own || other.id != own->id) && clash != core::KeyClash::None) {
            return ShortcutOwner{.id = other.id, .title = other.description, .clash = clash};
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
