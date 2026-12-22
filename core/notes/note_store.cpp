// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_store.h"

#include "note_text.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QUrl>

#include <algorithm>
#include <functional>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kLargest = qint64{4} << 20; // Bytes; a larger file is not a note.
const QString kStamp = u"yyyy-MM-dd HH-mm-ss"_s;

QString trashFolder() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/Trash"_s;
}

std::optional<QString> textOf(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    QStringDecoder decoder(QStringDecoder::Utf8);
    QString text = decoder.decode(file.readAll());
    if (decoder.hasError() || file.error() != QFile::NoError) {
        return std::nullopt; // Saving it again would lose what is not text.
    }
    return text;
}

} // namespace

void NoteStore::setFolder(const QString& folder) {
    if (folder != m_folder) {
        m_folder = folder;
        m_read.clear();
    }
}

QString NoteStore::path(const QString& file) const {
    return m_folder + u'/' + QFileInfo(file).fileName();
}

QList<Note> NoteStore::notes() {
    QHash<QString, Cached> now;
    QList<Note> result;
    const QFileInfoList files =
        QDir(m_folder).entryInfoList({u"*.md"_s}, QDir::Files | QDir::Readable, QDir::Time);
    for (const QFileInfo& info : files) {
        if (info.size() > kLargest) {
            continue;
        }
        Cached entry = m_read.value(info.fileName());
        if (entry.note.modified != info.lastModified() || entry.size != info.size()) {
            const std::optional<QString> text = textOf(info.filePath());
            if (!text) {
                continue;
            }
            entry = {.note = {.file = info.fileName(),
                              .title = noteTitle(*text),
                              .text = *text,
                              .modified = info.lastModified()},
                     .size = info.size()};
        }
        now.insert(info.fileName(), entry);
        result.append(entry.note);
    }
    m_read = now;
    return result;
}

std::optional<QString> NoteStore::read(const QString& file) const {
    const QString from = path(file);
    const QFileInfo info(from);
    return info.isFile() && info.size() <= kLargest ? textOf(from) : std::nullopt;
}

NoteStore::Saved NoteStore::save(const QString& file, const QString& text,
                                 const QString& base) const {
    if (m_folder.isEmpty() || !QDir().mkpath(m_folder)) {
        return {};
    }
    Saved saved{.file = file, .conflict = {}, .ok = false};
    const QString stamp = QDateTime::currentDateTime().toString(kStamp);
    if (file.isEmpty()) {
        saved.file = freeName(u"Note "_s + stamp);
    } else if (QFileInfo::exists(path(file))) {
        const std::optional<QString> disk = textOf(path(file));
        if (disk == text) {
            saved.ok = true;
            return saved;
        }
        if (disk != base) {
            saved.conflict =
                freeName(QFileInfo(file).completeBaseName() + u" (conflict "_s + stamp + u')');
            if (!QFile::copy(path(file), path(saved.conflict))) {
                return {};
            }
        }
    }
    const QByteArray bytes = text.toUtf8();
    QSaveFile out(path(saved.file));
    saved.ok = out.open(QIODevice::WriteOnly) && out.write(bytes) == bytes.size() && out.commit();
    return saved;
}

QString NoteStore::settleName(const QString& file, const QString& title) const {
    static const QRegularExpression dated(
        u"^Note \\d{4}-\\d\\d-\\d\\d \\d\\d-\\d\\d-\\d\\d(?: \\d+)?\\.md$"_s);
    static const QRegularExpression unsafe(u"[\\x00-\\x1f\\x7f/\\\\:*?\"<>|]+"_s);
    constexpr qsizetype kLongest = 60; // 255 bytes at most, with a number and the ending.
    QString name = title;
    name = name.replace(unsafe, u" "_s).simplified().left(kLongest);
    if (!name.isEmpty() && name.back().isHighSurrogate()) {
        name.chop(1);
    }
    while (name.startsWith(u'.')) { // Not a hidden file.
        name.remove(0, 1);
    }
    name = name.trimmed();
    if (name.isEmpty() || !dated.match(file).hasMatch()) {
        return file;
    }
    const QString wanted = freeName(name);
    return QFile::rename(path(file), path(wanted)) ? wanted : file;
}

bool NoteStore::moveToTrash(const QString& file) const {
    return QFile::moveToTrash(path(file));
}

QList<NoteStore::Deleted> NoteStore::deleted() const {
    QList<Deleted> result;
    const QString trash = trashFolder();
    const QFileInfoList infos =
        QDir(trash + u"/info"_s).entryInfoList({u"*.trashinfo"_s}, QDir::Files);
    for (const QFileInfo& info : infos) {
        const QStringList lines =
            textOf(info.filePath()).value_or(QString()).split(u'\n', Qt::SkipEmptyParts);
        const auto valueOf = [&lines](const QString& key) {
            const auto line = std::ranges::find_if(
                lines, [&key](const QString& one) { return one.startsWith(key); });
            return line == lines.end() ? QString() : line->sliced(key.size()).trimmed();
        };
        const QFileInfo was(QUrl::fromPercentEncoding(valueOf(u"Path="_s).toUtf8()));
        const QString trashed = info.completeBaseName();
        const QFileInfo file(trash + u"/files/"_s + trashed);
        if (was.path() != QDir::cleanPath(m_folder) || was.suffix() != u"md" || !file.isFile() ||
            file.size() > kLargest) {
            continue;
        }
        if (const std::optional<QString> text = textOf(file.filePath())) {
            result.append(
                {.trashed = trashed,
                 .file = was.fileName(),
                 .title = noteTitle(*text),
                 .text = *text,
                 .when = QDateTime::fromString(valueOf(u"DeletionDate="_s), Qt::ISODate)});
        }
    }
    std::ranges::sort(result, std::ranges::greater(), &Deleted::when);
    return result;
}

QString NoteStore::restore(const Deleted& note) const {
    QString name = QFileInfo::exists(path(note.file))
                       ? freeName(QFileInfo(note.file).completeBaseName())
                       : note.file;
    const QString trashed = QFileInfo(note.trashed).fileName();
    if (!QDir().mkpath(m_folder) ||
        !QFile::rename(trashFolder() + u"/files/"_s + trashed, path(name))) {
        return {};
    }
    QFile::remove(trashFolder() + u"/info/"_s + trashed + u".trashinfo"_s);
    return name;
}

QString NoteStore::freeName(const QString& base) const {
    QString name = base + u".md"_s;
    for (int number = 2; QFileInfo::exists(path(name)); ++number) {
        name = base + u' ' + QString::number(number) + u".md"_s;
    }
    return name;
}

} // namespace daylayer::core
