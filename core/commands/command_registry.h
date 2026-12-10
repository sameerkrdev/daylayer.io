// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

#include <vector>

namespace daylayer::core {

// Subset of the CommandDescriptor contract in doc/06-architecture.md; the remaining fields
// arrive with the features that need them.
struct CommandDescriptor {
    QString id;
    QString module;
    QString title;
    QStringList keywords;
};

class CommandRegistry {
public:
    // Returns false and keeps the registry unchanged for an empty or duplicate id.
    bool add(CommandDescriptor command);

    [[nodiscard]] const CommandDescriptor* find(const QString& id) const;

    // Commands matching every whitespace-separated term of the query, best match first.
    // A term matches a title prefix, a word start in the title, any title substring, or a
    // keyword substring, in that order of rank. Equal ranks keep registration order.
    // An empty query returns every command in registration order.
    [[nodiscard]] std::vector<CommandDescriptor> search(const QString& query) const;

private:
    std::vector<CommandDescriptor> m_commands;
};

} // namespace daylayer::core
