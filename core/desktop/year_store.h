// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDate>
#include <QList>
#include <QString>

namespace daylayer::core {

// Counts for the yearly summary (SYS-063), in one JSON file on this computer: how often the
// palette opened and each command ran, and how long the user focused. Read and written anew each
// time, so that clear() is all it takes to forget.
class YearStore {
public:
    struct Used {
        QString id;
        QString title;
        int count = 0;
    };
    struct Year {
        int opened = 0;
        int days = 0; // On which it was opened.
        int focusSessions = 0;
        int focusMinutes = 0;
        QList<Used> used; // The most used first.
    };

    explicit YearStore(QString path) : m_path(std::move(path)) {}

    void opened(QDate day) const;
    void used(const QString& id, const QString& title, QDate day) const;
    void focused(int minutes, QDate day) const;
    [[nodiscard]] Year year(int number) const;
    // False when the file is still there.
    [[nodiscard]] bool clear() const;

private:
    template <typename Change> void change(QDate day, const Change& apply) const;

    QString m_path;
};

} // namespace daylayer::core
