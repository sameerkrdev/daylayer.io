// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/commands/command_registry.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace daylayer::core {

namespace {

// Lower is better; nullopt when a term matches nowhere.
std::optional<int> rank(const CommandDescriptor& command, const QStringList& terms) {
    int total = 0;
    for (const QString& term : terms) {
        const qsizetype pos = command.title.indexOf(term, 0, Qt::CaseInsensitive);
        if (pos == 0) {
            continue;
        }
        if (pos > 0) {
            total += command.title.at(pos - 1).isLetterOrNumber() ? 2 : 1;
            continue;
        }
        const bool inKeywords = std::ranges::any_of(command.keywords, [&term](const QString& k) {
            return k.contains(term, Qt::CaseInsensitive);
        });
        if (!inKeywords) {
            return std::nullopt;
        }
        total += 3;
    }
    return total;
}

} // namespace

bool CommandRegistry::add(CommandDescriptor command) {
    if (command.id.isEmpty() || find(command.id) != nullptr) {
        return false;
    }
    m_commands.push_back(std::move(command));
    return true;
}

const CommandDescriptor* CommandRegistry::find(const QString& id) const {
    const auto it = std::ranges::find(m_commands, id, &CommandDescriptor::id);
    return it == m_commands.end() ? nullptr : &*it;
}

std::vector<CommandDescriptor> CommandRegistry::search(const QString& query) const {
    const QStringList terms = query.simplified().split(u' ', Qt::SkipEmptyParts);
    std::vector<std::pair<int, const CommandDescriptor*>> ranked;
    for (const CommandDescriptor& command : m_commands) {
        if (const auto r = rank(command, terms)) {
            ranked.emplace_back(*r, &command);
        }
    }
    std::ranges::stable_sort(ranked, {}, &std::pair<int, const CommandDescriptor*>::first);

    std::vector<CommandDescriptor> result;
    result.reserve(ranked.size());
    for (const auto& entry : ranked) {
        result.push_back(*entry.second);
    }
    return result;
}

} // namespace daylayer::core
