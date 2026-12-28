// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher/calculator_history.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <ranges>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMost = 2000;
// Where pinned lines were before this file.
const QString kOldPins = u"calculator/pinned"_s;

QString tr(const char* text) {
    return QCoreApplication::translate("CalculatorHistory", text);
}

} // namespace

QString Calculation::section(QDate today) const {
    const QDate day = when.toLocalTime().date();
    if (pinned) {
        return tr("Pinned");
    }
    if (day >= today) {
        return tr("Today");
    }
    if (day == today.addDays(-1)) {
        return tr("Yesterday");
    }
    if (day.year() == today.year() && day.month() == today.month()) {
        return tr("This month");
    }
    return day.year() == today.year() ? tr("This year") : tr("Last year");
}

QString CalculatorHistory::defaultFile() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           u"/daylayer/calculations.json"_s;
}

CalculatorHistory::CalculatorHistory(QString file, const QDateTime& now) : m_file(std::move(file)) {
    if (QFile stored(m_file); stored.open(QIODevice::ReadOnly)) {
        for (const QJsonValue value : QJsonDocument::fromJson(stored.readAll()).array()) {
            const QJsonObject entry = value.toObject();
            m_entries.append(
                {.question = entry.value(u"question"_s).toString(),
                 .answer = entry.value(u"answer"_s).toString(),
                 .copy = entry.value(u"copy"_s).toString(),
                 .when = QDateTime::fromString(entry.value(u"when"_s).toString(), Qt::ISODate),
                 .pinned = entry.value(u"pinned"_s).toBool()});
        }
    }
    const auto gone = m_entries.removeIf([oldest = now.addMonths(-kMonths)](const auto& entry) {
        return !entry.pinned && entry.when < oldest;
    });
    if (gone > 0) {
        save();
    }
    QSettings settings;
    if (const QStringList old = settings.value(kOldPins).toStringList(); !old.isEmpty()) {
        pinLines(old, now);
        if (save()) {
            settings.remove(kOldPins);
        }
    }
}

QList<Calculation> CalculatorHistory::entries() const {
    QList<Calculation> result = m_entries;
    std::ranges::stable_partition(result, &Calculation::pinned);
    return result;
}

qsizetype CalculatorHistory::indexOf(const Calculation& entry) const {
    const auto found = std::ranges::find_if(m_entries, [&entry](const Calculation& one) {
        return one.question == entry.question && one.answer == entry.answer;
    });
    return found == m_entries.end() ? -1 : std::distance(m_entries.begin(), found);
}

void CalculatorHistory::keep(const Calculation& entry) {
    Calculation kept = entry;
    if (const qsizetype at = indexOf(entry); at >= 0) {
        const Calculation before = m_entries.takeAt(at);
        kept.pinned = kept.pinned || before.pinned;
        if (kept.copy.isEmpty()) { // From a backup, which has only what is read.
            kept.copy = before.copy;
        }
    }
    if (kept.copy.isEmpty()) {
        kept.copy = kept.answer;
    }
    m_entries.prepend(kept);
    if (m_entries.size() > kMost) {
        // The oldest that is not pinned.
        const auto last =
            std::ranges::find(m_entries.rbegin(), m_entries.rend(), false, &Calculation::pinned);
        if (last != m_entries.rend()) {
            m_entries.erase(std::next(last).base());
        }
    }
    save();
}

void CalculatorHistory::setPinned(const Calculation& entry, bool pinned) {
    if (const qsizetype at = indexOf(entry); at >= 0) {
        m_entries[at].pinned = pinned;
        save();
    } else if (pinned) {
        Calculation kept = entry;
        kept.pinned = true;
        keep(kept);
    }
}

void CalculatorHistory::remove(const Calculation& entry) {
    if (const qsizetype at = indexOf(entry); at >= 0) {
        m_entries.removeAt(at);
        save();
    }
}

void CalculatorHistory::clear() {
    m_entries.clear();
    QFile::remove(m_file);
}

QStringList CalculatorHistory::pinnedLines() const {
    QStringList lines;
    for (const Calculation& entry : m_entries) {
        if (entry.pinned) {
            lines.append(entry.question + u" = "_s + entry.answer);
        }
    }
    return lines;
}

void CalculatorHistory::pinLines(const QStringList& lines, const QDateTime& now) {
    // From the last, so that the first ends up on top.
    for (const QString& line : std::views::reverse(lines)) {
        const QString answer = line.section(u" = "_s, -1);
        keep({.question = line.section(u" = "_s, 0, -2),
              .answer = answer,
              .copy = {},
              .when = now,
              .pinned = true});
    }
}

bool CalculatorHistory::save() const {
    QJsonArray list;
    for (const Calculation& entry : m_entries) {
        list.append(QJsonObject{{u"question"_s, entry.question},
                                {u"answer"_s, entry.answer},
                                {u"copy"_s, entry.copy},
                                {u"when"_s, entry.when.toUTC().toString(Qt::ISODate)},
                                {u"pinned"_s, entry.pinned}});
    }
    QDir().mkpath(QFileInfo(m_file).path());
    QSaveFile file(m_file);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    file.write(QJsonDocument(list).toJson(QJsonDocument::Compact));
    return file.commit();
}

} // namespace daylayer::app
