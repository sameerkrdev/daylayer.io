// SPDX-License-Identifier: GPL-3.0-or-later
#include "idle_apps.h"

namespace daylayer::core {

using namespace Qt::StringLiterals;

void IdleApps::front(const QString& app, qint64 now) {
    if (app == m_front) {
        return;
    }
    if (!m_front.isEmpty()) {
        m_since.insert(m_front, now);
    }
    m_front = app;
    m_since.remove(app);
    m_asked.remove(app);
}

QStringList IdleApps::due(const QHash<QString, int>& minutes, const QStringList& running,
                          qint64 now) {
    constexpr qint64 kMinute = 60'000;
    m_since.removeIf([&running](const auto& it) { return !running.contains(it.key()); });
    m_asked.removeIf([&running](const QString& app) { return !running.contains(app); });
    QStringList result;
    for (const QString& app : running) {
        const int limit = minutes.value(app);
        if (limit <= 0 || app == m_front || m_asked.contains(app) || result.contains(app)) {
            continue;
        }
        if (!m_since.contains(app)) {
            m_since.insert(app, now); // It counts from the first time it is seen.
        }
        if (now - m_since.value(app) >= limit * kMinute) {
            result.append(app);
        }
    }
    return result;
}

QHash<QString, int> quitRules(const QString& lines, int usual) {
    QHash<QString, int> rules;
    for (const QString& line : lines.toLower().split(u'\n')) {
        const QString name = line.section(u'=', 0, 0).trimmed();
        const int minutes = line.section(u'=', 1).trimmed().section(u' ', 0, 0).toInt();
        if (!name.isEmpty()) {
            rules.insert(name, minutes > 0 ? minutes : usual);
        }
    }
    return rules;
}

bool looksUnsaved(const QString& title) {
    return title.startsWith(u'*') || title.startsWith(u'●') || title.startsWith(u'•');
}

} // namespace daylayer::core
