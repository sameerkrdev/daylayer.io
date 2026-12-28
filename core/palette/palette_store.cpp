// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/palette_store.h"

#include "core/ai/private_file.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr double kMaxUseScore = 30;
constexpr double kPointsPerDoubling = 8;
constexpr double kFadeDays = 30;
constexpr qsizetype kLongestWord = 20; // Of what is learned from; a longer text is no shorthand.
constexpr qsizetype kMostWords = 500;
constexpr int kMostLearned = 60;
constexpr int kPointsPerChoice = 20;

QJsonArray toJson(const QList<PaletteStore::Entry>& entries) {
    QJsonArray array;
    for (const auto& entry : entries) {
        QJsonObject object{{u"name"_s, entry.name}, {u"value"_s, entry.value}};
        // Only what is set, so the file stays as it was for entries without them.
        if (!entry.keyword.isEmpty()) {
            object.insert(u"keyword"_s, entry.keyword);
        }
        if (!entry.tags.isEmpty()) {
            object.insert(u"tags"_s, QJsonArray::fromStringList(entry.tags));
        }
        if (entry.pinned) {
            object.insert(u"pinned"_s, true);
        }
        if (!entry.app.isEmpty()) {
            object.insert(u"app"_s, entry.app);
        }
        if (!entry.icon.isEmpty()) {
            object.insert(u"icon"_s, entry.icon);
        }
        if (entry.hidden) {
            object.insert(u"hidden"_s, true);
        }
        array.append(object);
    }
    return array;
}

QList<PaletteStore::Entry> toEntries(const QJsonValue& value) {
    QList<PaletteStore::Entry> entries;
    const QJsonArray array = value.toArray();
    for (const QJsonValue item : array) {
        const QJsonObject object = item.toObject();
        entries.append({.name = object.value(u"name"_s).toString(),
                        .value = object.value(u"value"_s).toString(),
                        .keyword = object.value(u"keyword"_s).toString(),
                        .tags = object.value(u"tags"_s).toVariant().toStringList(),
                        .pinned = object.value(u"pinned"_s).toBool(),
                        .app = object.value(u"app"_s).toString(),
                        .icon = object.value(u"icon"_s).toString(),
                        .hidden = object.value(u"hidden"_s).toBool()});
    }
    return entries;
}

void removeByName(QList<PaletteStore::Entry>& entries, const QString& name) {
    entries.removeIf([&name](const PaletteStore::Entry& entry) { return entry.name == name; });
}

void replace(QList<PaletteStore::Entry>& entries, const QString& old,
             const PaletteStore::Entry& entry) {
    const qsizetype at =
        std::ranges::find(entries, old, &PaletteStore::Entry::name) - entries.begin();
    if (at == entries.size()) {
        removeByName(entries, entry.name);
        entries.append(entry);
        return;
    }
    entries[at] = entry;
    for (qsizetype i = entries.size() - 1; i >= 0; --i) {
        if (i != at && entries.at(i).name == entry.name) {
            entries.removeAt(i);
        }
    }
}

qsizetype addNew(QList<PaletteStore::Entry>& entries, const QList<PaletteStore::Entry>& added) {
    qsizetype count = 0;
    for (const PaletteStore::Entry& entry : added) {
        if (!entry.name.isEmpty() &&
            std::ranges::find(entries, entry.name, &PaletteStore::Entry::name) == entries.end()) {
            entries.append(entry);
            ++count;
        }
    }
    return count;
}

QString wordOf(const QString& query) {
    return query.simplified().toLower();
}

} // namespace

PaletteStore::PaletteStore(QString path) : m_path(std::move(path)) {
    const QJsonObject root = readKeptFile(m_path).object();
    if (!root.isEmpty()) {
        read(root);
        const QJsonObject learned = root.value(u"learned"_s).toObject();
        for (auto word = learned.begin(); word != learned.end(); ++word) {
            const QJsonObject counts = word.value().toObject();
            for (auto it = counts.begin(); it != counts.end(); ++it) {
                m_learned[word.key()].insert(it.key(), it.value().toInt());
            }
        }
    }
}

void PaletteStore::learn(const QString& query, const QString& id) {
    const QString word = wordOf(query);
    if (word.isEmpty() || word.size() > kLongestWord || id.isEmpty()) {
        return;
    }
    if (!m_learned.contains(word) && m_learned.size() >= kMostWords) {
        // The word that was used least makes room.
        QString least;
        int fewest = std::numeric_limits<int>::max();
        for (auto it = m_learned.cbegin(); it != m_learned.cend(); ++it) {
            const int uses = std::accumulate(it->cbegin(), it->cend(), 0);
            if (uses < fewest) {
                fewest = uses;
                least = it.key();
            }
        }
        m_learned.remove(least);
    }
    ++m_learned[word][id];
    save();
}

int PaletteStore::learnedScore(const QString& query, const QString& id) const {
    return std::min(kMostLearned, kPointsPerChoice * m_learned.value(wordOf(query)).value(id));
}

void PaletteStore::forgetLearned() {
    m_learned.clear();
    save();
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

void PaletteStore::moveFavorite(const QString& id, const QString& place) {
    const qsizetype from = m_favorites.indexOf(id);
    const qsizetype to = m_favorites.indexOf(place);
    if (from >= 0 && to >= 0 && from != to) {
        m_favorites.move(from, to);
        save();
    }
}

void PaletteStore::setFallback(const QString& id, bool fallback) {
    m_fallbacks.removeAll(id);
    if (fallback) {
        m_fallbacks.append(id);
    }
    save();
}

void PaletteStore::setFallbackOrder(const QStringList& order) {
    m_fallbackOrder = order;
    save();
}

void PaletteStore::setFallbackOff(const QString& key, bool off) {
    m_fallbacksOff.removeAll(key);
    if (off) {
        m_fallbacksOff.append(key);
    }
    save();
}

void PaletteStore::setHidden(const QString& id, bool hidden) {
    m_hidden.removeAll(id);
    if (hidden) {
        m_hidden.append(id);
    }
    save();
}

QString PaletteStore::alias(const QString& id) const {
    if (const auto own = m_aliases.constFind(id); own != m_aliases.cend()) {
        return *own;
    }
    const QString ready = m_readyAliases.value(id);
    const bool taken = !ready.isEmpty() && std::ranges::any_of(m_aliases, [&](const QString& own) {
        return own.compare(ready, Qt::CaseInsensitive) == 0;
    });
    return taken ? QString() : ready;
}

void PaletteStore::setAlias(const QString& id, const QString& typed) {
    // Compared with a search that is simplified too, so "git  Hub" is found as "git hub".
    const QString alias = typed.simplified();
    m_aliases.removeIf([&](const auto& it) {
        return it.key() == id ||
               (!alias.isEmpty() && it.value().compare(alias, Qt::CaseInsensitive) == 0);
    });
    if (!alias.isEmpty() || m_readyAliases.contains(id)) {
        m_aliases.insert(id, alias);
    }
    save();
}

void PaletteStore::addLink(const Entry& entry) {
    replaceLink({}, entry);
}

void PaletteStore::addSnippet(const Entry& entry) {
    replaceSnippet({}, entry);
}

void PaletteStore::replaceLink(const QString& old, const Entry& entry) {
    replace(m_links, old, entry);
    save();
}

void PaletteStore::replaceSnippet(const QString& old, const Entry& entry) {
    replace(m_snippets, old, entry);
    save();
}

qsizetype PaletteStore::importLinks(const QList<Entry>& entries) {
    const qsizetype count = addNew(m_links, entries);
    save();
    return count;
}

qsizetype PaletteStore::importSnippets(const QList<Entry>& entries) {
    const qsizetype count = addNew(m_snippets, entries);
    save();
    return count;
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

void PaletteStore::restore(const QJsonObject& data) {
    read(data);
    save();
}

void PaletteStore::read(const QJsonObject& root) {
    m_uses.clear();
    m_aliases.clear();
    m_shortcuts.clear();
    m_groups.clear();
    const QJsonObject uses = root.value(u"uses"_s).toObject();
    for (auto it = uses.begin(); it != uses.end(); ++it) {
        const QJsonObject use = it.value().toObject();
        m_uses.insert(it.key(), {.count = use.value(u"count"_s).toInt(),
                                 .last = QDateTime::fromString(use.value(u"last"_s).toString(),
                                                               Qt::ISODateWithMs)});
    }
    m_favorites = root.value(u"favorites"_s).toVariant().toStringList();
    m_hidden = root.value(u"hidden"_s).toVariant().toStringList();
    m_fallbacks = root.value(u"fallbacks"_s).toVariant().toStringList();
    m_fallbackOrder = root.value(u"fallbackOrder"_s).toVariant().toStringList();
    m_fallbacksOff = root.value(u"fallbacksOff"_s).toVariant().toStringList();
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

QJsonObject PaletteStore::data() const {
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
    return {{u"uses"_s, uses},
            {u"favorites"_s, QJsonArray::fromStringList(m_favorites)},
            {u"hidden"_s, QJsonArray::fromStringList(m_hidden)},
            {u"fallbacks"_s, QJsonArray::fromStringList(m_fallbacks)},
            {u"fallbackOrder"_s, QJsonArray::fromStringList(m_fallbackOrder)},
            {u"fallbacksOff"_s, QJsonArray::fromStringList(m_fallbacksOff)},
            {u"aliases"_s, aliases},
            {u"links"_s, toJson(m_links)},
            {u"snippets"_s, toJson(m_snippets)},
            {u"reminders"_s, toJson(m_reminders)},
            {u"sites"_s, toJson(m_sites)},
            {u"todos"_s, toJson(m_todos)},
            {u"shortcuts"_s, shortcuts},
            {u"groups"_s, groups}};
}

void PaletteStore::save() const {
    QSaveFile file(m_path);
    if (!QDir().mkpath(QFileInfo(m_path).path()) || !file.open(QIODevice::WriteOnly)) {
        qWarning("Could not save the palette's data.");
        return;
    }
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner); // Snippets may be private.
    QJsonObject root = data();
    QJsonObject learned;
    for (auto word = m_learned.cbegin(); word != m_learned.cend(); ++word) {
        QJsonObject counts;
        for (auto it = word->cbegin(); it != word->cend(); ++it) {
            counts.insert(it.key(), it.value());
        }
        learned.insert(word.key(), counts);
    }
    root.insert(u"learned"_s, learned);
    file.write(QJsonDocument(root).toJson());
    if (!file.commit()) {
        qWarning("Could not save the palette's data.");
    }
}

} // namespace daylayer::core
