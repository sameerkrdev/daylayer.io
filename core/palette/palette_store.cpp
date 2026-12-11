// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/palette_store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>
#include <cmath>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr double kMaxUseScore = 30;
constexpr double kPointsPerDoubling = 8;
constexpr double kFadeDays = 30;

QJsonArray toJson(const QList<PaletteStore::Entry>& entries) {
    QJsonArray array;
    for (const auto& entry : entries) {
        array.append(QJsonObject{{u"name"_s, entry.name}, {u"value"_s, entry.value}});
    }
    return array;
}

QList<PaletteStore::Entry> toEntries(const QJsonValue& value) {
    QList<PaletteStore::Entry> entries;
    const QJsonArray array = value.toArray();
    for (const QJsonValue item : array) {
        const QJsonObject object = item.toObject();
        entries.append({.name = object.value(u"name"_s).toString(),
                        .value = object.value(u"value"_s).toString()});
    }
    return entries;
}

void removeByName(QList<PaletteStore::Entry>& entries, const QString& name) {
    entries.removeIf([&name](const PaletteStore::Entry& entry) { return entry.name == name; });
}

} // namespace

PaletteStore::PaletteStore(QString path) : m_path(std::move(path)) {
    load();
}

void PaletteStore::recordUse(const QString& id, const QDateTime& now) {
    Use& use = m_uses[id];
    ++use.count;
    use.last = now;
    save();
}

void PaletteStore::forgetUse(const QString& id) {
    m_uses.remove(id);
    save();
}

int PaletteStore::useScore(const QString& id, const QDateTime& now) const {
    const Use use = m_uses.value(id);
    if (use.count == 0) {
        return 0;
    }
    const auto days = static_cast<double>(std::max<qint64>(0, use.last.daysTo(now)));
    const double points = kPointsPerDoubling * std::log2(1.0 + use.count);
    return static_cast<int>(std::min(kMaxUseScore, points) * std::exp(-days / kFadeDays));
}

QStringList PaletteStore::recent() const {
    QStringList ids = m_uses.keys();
    std::ranges::sort(ids, [this](const QString& a, const QString& b) {
        return m_uses.value(a).last > m_uses.value(b).last;
    });
    return ids;
}

void PaletteStore::setFavorite(const QString& id, bool favorite) {
    m_favorites.removeAll(id);
    if (favorite) {
        m_favorites.append(id);
    }
    save();
}

void PaletteStore::setAlias(const QString& id, const QString& alias) {
    m_aliases.removeIf([&](const auto& it) {
        return it.key() == id || it.value().compare(alias, Qt::CaseInsensitive) == 0;
    });
    if (!alias.isEmpty()) {
        m_aliases.insert(id, alias);
    }
    save();
}

void PaletteStore::addLink(const Entry& entry) {
    removeByName(m_links, entry.name);
    m_links.append(entry);
    save();
}

void PaletteStore::addSnippet(const Entry& entry) {
    removeByName(m_snippets, entry.name);
    m_snippets.append(entry);
    save();
}

void PaletteStore::removeLink(const QString& name) {
    removeByName(m_links, name);
    save();
}

void PaletteStore::removeSnippet(const QString& name) {
    removeByName(m_snippets, name);
    save();
}

void PaletteStore::addSite(const Entry& entry) {
    removeByName(m_sites, entry.name);
    m_sites.append(entry);
    save();
}

void PaletteStore::removeSite(const QString& name) {
    removeByName(m_sites, name);
    save();
}

void PaletteStore::addTodo(const Entry& entry) {
    removeByName(m_todos, entry.name);
    m_todos.append(entry);
    save();
}

void PaletteStore::removeTodo(const QString& name) {
    removeByName(m_todos, name);
    save();
}

QString PaletteStore::keysOf(const QString& id) const {
    const auto it = std::ranges::find(m_shortcuts, id, &Shortcut::id);
    return it == m_shortcuts.end() ? QString() : it->keys;
}

void PaletteStore::setShortcut(const Shortcut& shortcut) {
    m_shortcuts.removeIf([&](const Shortcut& other) {
        return other.id == shortcut.id || other.keys == shortcut.keys;
    });
    if (!shortcut.keys.isEmpty()) {
        m_shortcuts.append(shortcut);
    }
    save();
}

void PaletteStore::addReminder(const Entry& entry) {
    m_reminders.append(entry);
    save();
}

void PaletteStore::removeReminder(const Entry& entry) {
    m_reminders.removeOne(entry);
    save();
}

void PaletteStore::setGroup(const QString& name, const QStringList& ids) {
    if (ids.isEmpty()) {
        m_groups.remove(name);
    } else {
        m_groups.insert(name, ids);
    }
    save();
}

void PaletteStore::load() {
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    const QJsonObject uses = root.value(u"uses"_s).toObject();
    for (auto it = uses.begin(); it != uses.end(); ++it) {
        const QJsonObject use = it.value().toObject();
        m_uses.insert(it.key(), {.count = use.value(u"count"_s).toInt(),
                                 .last = QDateTime::fromString(use.value(u"last"_s).toString(),
                                                               Qt::ISODateWithMs)});
    }
    m_favorites = root.value(u"favorites"_s).toVariant().toStringList();
    const QJsonObject aliases = root.value(u"aliases"_s).toObject();
    for (auto it = aliases.begin(); it != aliases.end(); ++it) {
        m_aliases.insert(it.key(), it.value().toString());
    }
    m_links = toEntries(root.value(u"links"_s));
    m_snippets = toEntries(root.value(u"snippets"_s));
    m_reminders = toEntries(root.value(u"reminders"_s));
    m_sites = toEntries(root.value(u"sites"_s));
    m_todos = toEntries(root.value(u"todos"_s));
    const QJsonArray shortcuts = root.value(u"shortcuts"_s).toArray();
    for (const QJsonValue value : shortcuts) {
        const QJsonObject shortcut = value.toObject();
        m_shortcuts.append({.id = shortcut.value(u"id"_s).toString(),
                            .title = shortcut.value(u"title"_s).toString(),
                            .keys = shortcut.value(u"keys"_s).toString()});
    }
    const QJsonObject groups = root.value(u"groups"_s).toObject();
    for (auto it = groups.begin(); it != groups.end(); ++it) {
        m_groups.insert(it.key(), it.value().toVariant().toStringList());
    }
}

void PaletteStore::save() const {
    QJsonObject uses;
    for (auto it = m_uses.cbegin(); it != m_uses.cend(); ++it) {
        uses.insert(it.key(), QJsonObject{{u"count"_s, it->count},
                                          {u"last"_s, it->last.toString(Qt::ISODateWithMs)}});
    }
    QJsonObject aliases;
    for (auto it = m_aliases.cbegin(); it != m_aliases.cend(); ++it) {
        aliases.insert(it.key(), it.value());
    }
    QJsonObject groups;
    for (auto it = m_groups.cbegin(); it != m_groups.cend(); ++it) {
        groups.insert(it.key(), QJsonArray::fromStringList(it.value()));
    }
    QJsonArray shortcuts;
    for (const Shortcut& shortcut : m_shortcuts) {
        shortcuts.append(QJsonObject{
            {u"id"_s, shortcut.id}, {u"title"_s, shortcut.title}, {u"keys"_s, shortcut.keys}});
    }
    const QJsonObject root{{u"uses"_s, uses},
                           {u"favorites"_s, QJsonArray::fromStringList(m_favorites)},
                           {u"aliases"_s, aliases},
                           {u"links"_s, toJson(m_links)},
                           {u"snippets"_s, toJson(m_snippets)},
                           {u"reminders"_s, toJson(m_reminders)},
                           {u"sites"_s, toJson(m_sites)},
                           {u"todos"_s, toJson(m_todos)},
                           {u"shortcuts"_s, shortcuts},
                           {u"groups"_s, groups}};
    QSaveFile file(m_path);
    if (!QDir().mkpath(QFileInfo(m_path).path()) || !file.open(QIODevice::WriteOnly)) {
        qWarning("Could not save the palette's data.");
        return;
    }
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner); // Snippets may be private.
    file.write(QJsonDocument(root).toJson());
    if (!file.commit()) {
        qWarning("Could not save the palette's data.");
    }
}

} // namespace daylayer::core
