// SPDX-License-Identifier: GPL-3.0-or-later
#include "dictation/dictation_history.h"

#include "preferences.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMost = 200;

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
             .when = QDateTime::fromString(entry.value(u"when"_s).toString(), Qt::ISODateWithMs)});
    }
}

void DictationHistory::add(const QString& text) {
    const bool keep = preferences::dictationHistory();
    if (!keep) {
        m_entries.clear();
    }
    m_entries.prepend({.text = text, .when = QDateTime::currentDateTime()});
    m_entries = m_entries.first(std::min(m_entries.size(), kMost));
    if (keep) {
        save();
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
}

void DictationHistory::save() const {
    QJsonArray saved;
    for (const Entry& entry : m_entries) {
        saved.append(QJsonObject{{u"text"_s, entry.text},
                                 {u"when"_s, entry.when.toString(Qt::ISODateWithMs)}});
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
