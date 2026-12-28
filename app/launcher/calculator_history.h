// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

namespace daylayer::app {

// One answer the user took from the calculator.
struct Calculation {
    QString question;
    QString answer; // For reading.
    QString copy;   // For the clipboard.
    QDateTime when;
    bool pinned = false;

    // The heading it is under: "Pinned", "Today" and so on, translated.
    [[nodiscard]] QString section(QDate today) const;
};

// The answers of three months, and pinned ones for as long as the user likes (CMD-118), in a file
// only the user can read. Nothing here goes into the log.
class CalculatorHistory {
public:
    static constexpr int kMonths = 3;

    explicit CalculatorHistory(QString file = defaultFile(),
                               const QDateTime& now = QDateTime::currentDateTime());

    // Pinned ones first, then the newest first.
    [[nodiscard]] QList<Calculation> entries() const;
    // An answer that is there already becomes the newest and stays pinned.
    void keep(const Calculation& entry);
    void setPinned(const Calculation& entry, bool pinned);
    void remove(const Calculation& entry);
    void clear();

    // For backups: "question = answer", as they were kept in the settings before this file.
    [[nodiscard]] QStringList pinnedLines() const;
    void pinLines(const QStringList& lines, const QDateTime& now);

    [[nodiscard]] static QString defaultFile();

private:
    [[nodiscard]] qsizetype indexOf(const Calculation& entry) const;
    bool save() const; // NOLINT(modernize-use-nodiscard): most callers go on without the file.

    QString m_file;
    QList<Calculation> m_entries; // The newest first.
};

} // namespace daylayer::app
