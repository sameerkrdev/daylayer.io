// SPDX-License-Identifier: GPL-3.0-or-later
#include "dictation/dictation_history.h"

#include "core/vision/picture_text.h"
#include "preferences.h"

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

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMost = 200;
const QString kWords = u"dictation/words"_s;
const QString kSeconds = u"dictation/seconds"_s;

QString historyFile() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           u"/daylayer/dictations.json"_s;
}

} // namespace

DictationHistory::DictationHistory() {
    if (!preferences::dictationHistory()) {
        QFile::remove(historyFile());
        return;
    }
    QFile file(historyFile());
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    for (const QJsonValue value : QJsonDocument::fromJson(file.readAll()).array()) {
        const QJsonObject entry = value.toObject();
        m_entries.append(
            {.text = entry.value(u"text"_s).toString(),
             .when = QDateTime::fromString(entry.value(u"when"_s).toString(), Qt::ISODateWithMs),
             .seconds = entry.value(u"seconds"_s).toInt()});
    }
}

QString DictationHistory::statistics() {
    const QSettings settings;
    const int words = settings.value(kWords).toInt();
    const int seconds = settings.value(kSeconds).toInt();
    constexpr double kMinute = 60;
    if (words == 0 || seconds == 0) {
        return {};
    }
    return QCoreApplication::translate("DictationHistory", "%1 words in %2 minutes, %3 a minute")
        .arg(words)
        .arg(std::max(1, qRound(seconds / kMinute)))
        .arg(qRound(words * kMinute / seconds));
}

void DictationHistory::add(const QString& text, int seconds) {
    const bool keep = preferences::dictationHistory();
    if (!keep) {
        m_entries.clear();
    }
    m_entries.prepend({.text = text, .when = QDateTime::currentDateTime(), .seconds = seconds});
    m_entries = m_entries.first(std::min(m_entries.size(), kMost));
    if (keep) {
        save();
        QSettings settings;
        settings.setValue(kWords, settings.value(kWords).toInt() + core::wordCount(text));
        settings.setValue(kSeconds, settings.value(kSeconds).toInt() + seconds);
    }
}

void DictationHistory::remove(const Entry& entry) {
    m_entries.removeIf([&entry](const Entry& candidate) {
        return candidate.when == entry.when && candidate.text == entry.text;
    });
    if (preferences::dictationHistory()) {
        save();
    }
}

void DictationHistory::clear() {
    m_entries.clear();
    QFile::remove(historyFile());
    QSettings settings;
    settings.remove(kWords);
    settings.remove(kSeconds);
}

void DictationHistory::save() const {
    QJsonArray saved;
    for (const Entry& entry : m_entries) {
        saved.append(QJsonObject{{u"text"_s, entry.text},
                                 {u"when"_s, entry.when.toString(Qt::ISODateWithMs)},
                                 {u"seconds"_s, entry.seconds}});
    }
    QDir().mkpath(QFileInfo(historyFile()).path());
    QSaveFile file(historyFile());
    if (file.open(QIODevice::WriteOnly)) {
        file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        file.write(QJsonDocument(saved).toJson(QJsonDocument::Compact));
        if (!file.commit()) {
            qWarning("Could not write the dictation history.");
        }
    }
}

} // namespace daylayer::app
