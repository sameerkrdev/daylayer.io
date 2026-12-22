// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// For Auto Quit (SYS-058): how long each app has been behind the others. Times are milliseconds
// of a clock that stands still while the computer sleeps.
class IdleApps {
public:
    // `app` has the keyboard now; empty for none.
    void front(const QString& app, qint64 now);
    // The `running` apps that have a limit in `minutes` and were behind for that long. An app that
    // was asked() is left alone until it is used again, as it may ask about unsaved work.
    [[nodiscard]] QStringList due(const QHash<QString, int>& minutes, const QStringList& running,
                                  qint64 now);
    void asked(const QString& app) { m_asked.insert(app); }

private:
    QString m_front;
    QHash<QString, qint64> m_since;
    QSet<QString> m_asked;
};

// The setting's lines, an app's name or .desktop file name and "= 10" for other minutes than
// `usual`, as {the lower case name: minutes}.
[[nodiscard]] QHash<QString, int> quitRules(const QString& lines, int usual);
// Whether a window's title has the mark that apps put there for unsaved work: "*notes.txt" and
// "● main.cpp".
[[nodiscard]] bool looksUnsaved(const QString& title);

} // namespace daylayer::core
