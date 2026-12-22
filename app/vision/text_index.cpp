// SPDX-License-Identifier: GPL-3.0-or-later
#include "vision/text_index.h"

#include "preferences.h"
#include "vision/picture_reader.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kMaxText = 20'000; // Characters of one picture.

QString indexFile() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           u"/daylayer/picture-text.json"_s;
}

qint64 modifiedAt(const QString& path) {
    return QFileInfo(path).lastModified().toMSecsSinceEpoch();
}

} // namespace

TextIndex::TextIndex(QObject* parent) : QObject(parent) {
    load();
}

void TextIndex::setPictures(const QStringList& paths) {
    if (!preferences::readerIndex()) {
        clear();
        return;
    }
    const QSet<QString> wanted(paths.cbegin(), paths.cend());
    const qsizetype gone =
        m_entries.removeIf([&wanted](const auto& entry) { return !wanted.contains(entry.key()); });
    m_waiting.clear();
    if (!missingReaders().contains(u"tesseract"_s)) {
        for (const QString& path : paths) {
            const auto known = m_entries.constFind(path);
            if (known == m_entries.cend() || known->modified != modifiedAt(path)) {
                m_waiting.append(path);
            }
        }
    }
    if (gone > 0) {
        save();
        emit changed();
    }
    readNext();
}

QString TextIndex::textOf(const QString& path) const {
    return m_entries.value(path).text;
}

void TextIndex::clear() {
    m_waiting.clear();
    const bool had = !m_entries.isEmpty();
    m_entries.clear();
    QFile::remove(indexFile());
    if (had) {
        emit changed();
    }
}

void TextIndex::readNext() {
    if (m_reading || m_waiting.isEmpty()) {
        return;
    }
    m_reading = true;
    const QString path = m_waiting.constFirst();
    const qint64 modified = modifiedAt(path);
    indexPictureFile(path, this, [this, path, modified](const Reading& reading) {
        m_reading = false;
        // Not wanted any more, when it was deleted or the index was cleared meanwhile.
        if (m_waiting.removeOne(path) && QFileInfo::exists(path)) {
            // One that cannot be read is kept too, without text, and not tried again.
            m_entries.insert(path, {.text = reading.text.left(kMaxText), .modified = modified});
            save();
            emit changed();
        }
        readNext();
    });
}

void TextIndex::load() {
    if (!preferences::readerIndex()) {
        QFile::remove(indexFile());
        return;
    }
    QFile file(indexFile());
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonObject saved = QJsonDocument::fromJson(file.readAll()).object();
    for (auto it = saved.begin(); it != saved.end(); ++it) {
        const QJsonObject entry = it.value().toObject();
        m_entries.insert(it.key(), {.text = entry.value(u"text"_s).toString(),
                                    .modified = entry.value(u"modified"_s).toInteger()});
    }
}

// shortcut: writes the whole file after each picture; write less often if thousands are read.
void TextIndex::save() const {
    const QString temporary = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    QJsonObject saved;
    for (auto it = m_entries.cbegin(); it != m_entries.cend(); ++it) {
        if (temporary.isEmpty() || !it.key().startsWith(temporary + u'/')) {
            saved.insert(it.key(),
                         QJsonObject{{u"text"_s, it->text}, {u"modified"_s, it->modified}});
        }
    }
    QDir().mkpath(QFileInfo(indexFile()).path());
    QSaveFile file(indexFile());
    if (file.open(QIODevice::WriteOnly)) {
        file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        file.write(QJsonDocument(saved).toJson(QJsonDocument::Compact));
        if (!file.commit()) {
            qWarning("Could not write the text index.");
        }
    }
}

} // namespace daylayer::app
