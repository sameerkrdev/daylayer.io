// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>

namespace daylayer::app {

struct Visit {
    QString url;
    QString title;
    QDateTime when;
};

// The pages visited in Chromium-based browsers and Firefox (CMD-119), read from a copy of the
// browsers' own files by the sqlite3 program, only when load() is called and only while the user
// has turned it on. The copy goes at once; the pages stay in memory until clear().
class BrowserHistory : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    // Whether sqlite3 is installed.
    [[nodiscard]] static bool isAvailable();
    // Reads the history anew; loaded() follows.
    void load();
    void clear() { m_visits.clear(); }
    [[nodiscard]] bool isLoading() const { return m_running > 0; }
    // Newest first, each address once.
    [[nodiscard]] const QList<Visit>& visits() const { return m_visits; }

signals:
    void loaded();

private:
    void add(const QByteArray& json);

    QList<Visit> m_visits;
    int m_running = 0; // Files still being read.
};

// What sqlite3 printed as JSON: [{url, title, seconds}], web pages only.
[[nodiscard]] QList<Visit> visitsIn(const QByteArray& json);

} // namespace daylayer::app
