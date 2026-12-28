// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

namespace daylayer::app {

// What was dictated, newest first. Only the text, never the sound. Off until the user turns it on
// (preferences::dictationHistory()); without it the last text alone is known, until Daylayer ends,
// so that one that did not reach its app is not lost. Kept in one file only the user can read.
class DictationHistory {
public:
    struct Entry {
        QString text;
        QDateTime when;
        int seconds = 0; // How long it took to say; 0 for one from before 2026-12-28.
    };

    DictationHistory();
    void add(const QString& text, int seconds);
    void remove(const Entry& entry);
    void clear();
    [[nodiscard]] const QList<Entry>& entries() const { return m_entries; }
    // "1200 words in 11 minutes, 109 a minute" (AI-153), counted while the history is on and gone
    // with it; empty before the first one.
    [[nodiscard]] static QString statistics();

private:
    void save() const;

    QList<Entry> m_entries;
};

} // namespace daylayer::app
