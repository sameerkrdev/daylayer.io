// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// What the palette remembers, in one JSON file on this computer: how often and when each command
// was used, favourites, aliases, groups, quick links, snippets and reminders. It holds no file
// names or results, and of what was searched for only a count per short word that led to a command
// (CMD-130). Every change is saved at once.
class PaletteStore {
public:
    struct Entry {
        QString name{};
        QString value{};
        QString keyword{};   // Snippets: a short word that finds it first (CLP-049).
        QStringList tags{};  // Snippets and quick links (CLP-051, CMD-031).
        bool pinned = false; // Listed first (CLP-050, CMD-111).
        QString app{};       // Quick links: the .desktop file that opens it; empty for the default.
        QString icon{};      // Quick links: a character, such as an emoji (CMD-110).
        bool hidden = false; // Quick links: only on the Quick links page, not in the search.

        bool operator==(const Entry&) const = default;
    };

    explicit PaletteStore(QString path);

    void recordUse(const QString& id, const QDateTime& now);
    void forgetUse(const QString& id);
    // Extra ranking points, 0 to 30: many and recent uses give more.
    [[nodiscard]] int useScore(const QString& id, const QDateTime& now) const;
    // How often it was used.
    [[nodiscard]] int useCount(const QString& id) const { return m_uses.value(id).count; }
    // The last used commands, newest first.
    [[nodiscard]] QStringList recent() const;
    // Learns which command a typed word means (CMD-130): only that `query` led to `id` once more.
    // Long texts are not kept.
    void learn(const QString& query, const QString& id);
    // Extra ranking points, 0 to 60, for a command that `query` led to before.
    [[nodiscard]] int learnedScore(const QString& query, const QString& id) const;
    [[nodiscard]] bool hasLearned() const { return !m_learned.isEmpty(); }
    void forgetLearned();

    [[nodiscard]] const QStringList& favorites() const { return m_favorites; }
    void setFavorite(const QString& id, bool favorite);
    // Puts the favourite `id` where the favourite `place` is.
    void moveFavorite(const QString& id, const QString& place);
    // Scripts offered for any text that is typed (CMD-102).
    [[nodiscard]] const QStringList& fallbacks() const { return m_fallbacks; }
    void setFallback(const QString& id, bool fallback);
    // The order of what is offered for any typed text, and what the user took out of it, by
    // Launcher's keys such as "web" or "link:GitHub" (CMD-131).
    [[nodiscard]] const QStringList& fallbackOrder() const { return m_fallbackOrder; }
    void setFallbackOrder(const QStringList& order);
    [[nodiscard]] const QStringList& fallbacksOff() const { return m_fallbacksOff; }
    void setFallbackOff(const QString& key, bool off);
    // Key combinations for commands, such as "Ctrl+Alt+E". One combination belongs to one command;
    // an empty one removes it.
    struct Shortcut {
        QString id;
        QString title;
        QString keys;
    };
    [[nodiscard]] const QList<Shortcut>& shortcuts() const { return m_shortcuts; }
    [[nodiscard]] QString keysOf(const QString& id) const;
    void setShortcut(const Shortcut& shortcut);
    [[nodiscard]] QString alias(const QString& id) const;
    [[nodiscard]] bool hasOwnAlias(const QString& id) const {
        return !m_aliases.value(id).isEmpty();
    }
    // Aliases by command that hold until the user changes them, or gives one to another command.
    void setReadyAliases(const QHash<QString, QString>& aliases) { m_readyAliases = aliases; }
    // An alias belongs to one command; an empty one removes it. It may have several words, with one
    // space between them (CMD-137).
    void setAlias(const QString& id, const QString& typed);

    // Commands the user switched off: they are neither listed nor found.
    [[nodiscard]] bool isHidden(const QString& id) const { return m_hidden.contains(id); }
    void setHidden(const QString& id, bool hidden);

    // Named texts: quick links (value: a URL, with {query} for what is typed) and snippets. A
    // new entry replaces one with the same name.
    [[nodiscard]] const QList<Entry>& links() const { return m_links; }
    [[nodiscard]] const QList<Entry>& snippets() const { return m_snippets; }
    void addLink(const Entry& entry);
    void addSnippet(const Entry& entry);
    // Puts `entry` where the one named `old` is, as an edit does; any other entry with the new
    // name goes. Without one named `old`, it is added.
    void replaceLink(const QString& old, const Entry& entry);
    void replaceSnippet(const QString& old, const Entry& entry);
    // Adds those whose name is not taken yet, and says how many.
    qsizetype importLinks(const QList<Entry>& entries);
    qsizetype importSnippets(const QList<Entry>& entries);
    void removeLink(const QString& name);
    void removeSnippet(const QString& name);

    // The user's own sites to search: name is what is typed after "!", value the address.
    [[nodiscard]] const QList<Entry>& sites() const { return m_sites; }
    void addSite(const Entry& entry);
    void removeSite(const QString& name);

    // Things to do: only the name is used.
    [[nodiscard]] const QList<Entry>& todos() const { return m_todos; }
    void addTodo(const Entry& entry);
    void removeTodo(const QString& name);

    // Reminders that are still to come: name is the text, value the time (ISO 8601).
    [[nodiscard]] const QList<Entry>& reminders() const { return m_reminders; }
    void addReminder(const Entry& entry);
    void removeReminder(const Entry& entry);

    // Commands to start together, by the group's name. A group without any is removed.
    [[nodiscard]] const QMap<QString, QStringList>& groups() const { return m_groups; }
    void setGroup(const QString& name, const QStringList& ids);

    // Everything above but what was learned, as the file has it, for backups; and all of it
    // replaced at once.
    [[nodiscard]] QJsonObject data() const;
    void restore(const QJsonObject& data);

private:
    struct Use {
        int count = 0;
        QDateTime last;
    };

    void read(const QJsonObject& root);
    void save() const;

    QString m_path;
    QHash<QString, Use> m_uses;
    QStringList m_favorites;
    QStringList m_hidden;
    QStringList m_fallbacks;
    QStringList m_fallbackOrder;
    QStringList m_fallbacksOff;
    QHash<QString, QHash<QString, int>> m_learned; // Counts by word, then by command.
    QHash<QString, QString> m_aliases; // An empty one: the user took the ready one away.
    QHash<QString, QString> m_readyAliases;
    QList<Entry> m_links;
    QList<Entry> m_snippets;
    QList<Entry> m_reminders;
    QList<Entry> m_sites;
    QList<Entry> m_todos;
    QList<Shortcut> m_shortcuts;
    QMap<QString, QStringList> m_groups;
};

} // namespace daylayer::core
