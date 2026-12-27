// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_store.h"

#include "note_kind.h"
#include "note_pages.h"
#include "note_text.h"
#include "text_file.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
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

// The .md files in a folder and those below it, without following links to folders.
// shortcut: 10000 files in 2000 folders, 8 deep, as a home folder chosen for the notes has far
// more; ask the user to choose another one when someone has that many.
QFileInfoList noteFiles(const QString& top) {
    constexpr int kMostFiles = 10'000;
    constexpr int kMostFolders = 2000;
    constexpr int kDeepest = 8;
    QFileInfoList files;
    QList<std::pair<QString, int>> folders{{top, 0}};
    for (qsizetype at = 0; at < folders.size(); ++at) {
        const auto [folder, depth] = folders.at(at);
        const QDir dir(folder);
        const QFileInfoList here = dir.entryInfoList(QDir::Files | QDir::Readable);
        for (const QFileInfo& file : here) {
            if (files.size() < kMostFiles && isNoteFile(file.fileName())) {
                files.append(file);
            }
        }
        const QStringList below =
            depth < kDeepest ? dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)
                             : QStringList();
        for (const QString& name : below) {
            if (folders.size() < kMostFolders) {
                folders.append({folder + u'/' + name, depth + 1});
            }
        }
    }
    return files;
}

QString inFolder(const QString& folder, const QString& name) {
    return folder.isEmpty() ? name : folder + u'/' + name;
}

// Only Markdown has a title in its text.
QString titleOf(const QString& file, const QString& text) {
    return isMarkdown(file) ? noteTitle(text) : file.sliced(file.lastIndexOf(u'/') + 1);
}

} // namespace

void NoteStore::setFolder(const QString& folder) {
    if (folder != m_folder) {
        m_folder = folder;
        m_read.clear();
    }
}

QString NoteStore::path(const QString& file) const {
    const QString clean = QDir::cleanPath(file);
    if (m_folder.isEmpty() || file.isEmpty() || QDir::isAbsolutePath(clean) || clean == u"." ||
        clean == u".." || clean.startsWith(u"../")) {
        return {};
    }
    QString whole = m_folder + u'/' + clean;
    const QString root = QFileInfo(m_folder).canonicalFilePath();
    if (root.isEmpty()) {
        return whole; // The folder is not made yet.
    }
    // Where the nearest part that is there really is.
    QFileInfo part(whole);
    while (!part.exists() && !part.isSymLink()) {
        part = QFileInfo(part.path());
    }
    const QString real = part.canonicalFilePath();
    const bool inside = real == root || real.startsWith(root.endsWith(u'/') ? root : root + u'/');
    return inside ? whole : QString();
}

QList<Note> NoteStore::notes() {
    QHash<QString, Cached> now;
    QList<Note> result;
    if (m_folder.isEmpty()) {
        return result;
    }
    const QFileInfoList files = noteFiles(m_folder);
    for (const QFileInfo& info : files) {
        const QString file = QDir(m_folder).relativeFilePath(info.filePath());
        if (info.size() > kLargest || (info.isSymLink() && path(file).isEmpty())) {
            continue;
        }
        Cached entry = m_read.value(file);
        if (entry.note.modified != info.lastModified() || entry.size != info.size()) {
            const std::optional<TextFile> read = readTextFile(info.filePath(), kLargest);
            if (!read) {
                continue;
            }
            entry = {.note = {.file = file,
                              .title = titleOf(file, read->text),
                              .text = read->text,
                              .modified = info.lastModified()},
                     .size = info.size()};
        }
        now.insert(file, entry);
        result.append(entry.note);
    }
    m_read = now;
    std::ranges::stable_sort(result, std::ranges::greater(), &Note::modified);
    return result;
}

std::optional<QString> NoteStore::read(const QString& file) const {
    const std::optional<TextFile> read = readTextFile(path(file), kLargest);
    return read ? std::optional(read->text) : std::nullopt;
}

NoteStore::Saved NoteStore::save(const QString& file, const QString& text, const QString& base,
                                 const QString& folder, const QString& ending) const {
    if (m_folder.isEmpty() || !QDir().mkpath(m_folder)) {
        return {};
    }
    Saved saved{.file = file, .conflict = {}, .ok = false};
    const QString stamp = QDateTime::currentDateTime().toString(kStamp);
    const std::optional<TextFile> disk =
        file.isEmpty() ? std::nullopt : readTextFile(path(file), kLargest);
    const TextFile before = disk.value_or(TextFile());
    // With signs that the file's encoding lacks, a note becomes UTF-8, as new ones are.
    const QString raw = withLineEnds(before.raw, text);
    const QByteArray bytes = encodeText(raw, before.encoding).value_or(raw.toUtf8());
    if (bytes.size() > kLargest) {
        saved.tooLarge = true;
        return saved;
    }
    if (file.isEmpty()) {
        saved.file = freeName(inFolder(folder, u"Note "_s + stamp), ending);
    } else if (QFileInfo::exists(path(file))) {
        if (disk && disk->text == text) {
            saved.ok = true;
            return saved;
        }
        if (!disk || disk->text != base) {
            saved.conflict =
                freeName(fileBase(file) + u" (conflict "_s + stamp + u')', noteEnding(file));
            if (!QFile::copy(path(file), path(saved.conflict))) {
                return {};
            }
        }
    }
    const QString target = path(saved.file);
    if (target.isEmpty() || !QDir().mkpath(QFileInfo(target).path())) {
        return {};
    }
    saved.ok = writeWhole(target, bytes);
    return saved;
}

QString NoteStore::settleName(const QString& file, const QString& title) const {
    static const QRegularExpression given(
        u"(?:^|/)(?:Note \\d{4}-\\d\\d-\\d\\d \\d\\d-\\d\\d-\\d\\d|New page)(?: \\d+)?$"_s);
    const QString name = pageFileName(title);
    if (name.isEmpty() || !given.match(fileBase(file)).hasMatch() || given.match(name).hasMatch()) {
        return file;
    }
    const QString now = rename(file, title);
    return now.isEmpty() ? file : now;
}

QString NoteStore::rename(const QString& page, const QString& title) const {
    const QString name = pageFileName(title);
    return name.isEmpty() ? QString() : relocate(page, inFolder(pageFolder(page), name));
}

QString NoteStore::move(const QString& page, const QString& folder) const {
    const QString base = isFile(page) ? fileBase(page) : page;
    return relocate(page, inFolder(folder, base.sliced(base.lastIndexOf(u'/') + 1)));
}

QString NoteStore::retype(const QString& file, const QString& ending) const {
    if (noteEnding(file) == ending) {
        return file;
    }
    const QString now = freeName(fileBase(file), ending);
    return !path(file).isEmpty() && isNoteFile(now) && QFile::rename(path(file), path(now))
               ? now
               : QString();
}

bool NoteStore::isFile(const QString& page) const {
    return QFileInfo(path(page)).isFile();
}

// Gives a page, or a folder without one, the path `to`, and the folder of the pages inside too.
// `to` has no ending: a page keeps its own.
QString NoteStore::relocate(const QString& page, const QString& to) const {
    const bool isPage = isFile(page);
    const QString from = isPage ? fileBase(page) : page;
    const QString inside = pageStem(page); // The file itself when it is no Markdown.
    const bool hasInside = hasPagesInside(inside);
    if (to == from) {
        return page;
    }
    if (path(page).isEmpty() || (!isPage && !hasInside) || to.startsWith(from + u'/')) {
        return {}; // Not into itself.
    }
    QString target = isPage ? freeName(to, page.sliced(from.size() + 1), hasInside)
                            : fileBase(freeName(to, u"md"_s, true));
    const QString whole = path(target);
    if (whole.isEmpty() || !QDir().mkpath(QFileInfo(whole).path()) ||
        (isPage && !QFile::rename(path(page), whole))) {
        return {};
    }
    if (hasInside && !QDir().rename(path(inside), path(pageStem(target)))) {
        if (isPage) {
            (void)QFile::rename(whole, path(page));
        }
        return {};
    }
    return target;
}

QString NoteStore::add(const QString& title, const QString& text, const QString& folder,
                       const QString& ending) const {
    const QString name = pageFileName(title);
    if (name.isEmpty()) {
        return {};
    }
    const QString file = freeName(inFolder(folder, name), ending);
    return save(file, text, {}).ok ? file : QString();
}

// Whether the folder `stem` is there and goes along with its page. The one with the pictures of all
// notes never does, also when a page has that name.
bool NoteStore::hasPagesInside(const QString& stem) const {
    return stem != u"pictures" && QFileInfo(path(stem)).isDir();
}

bool NoteStore::moveToTrash(const QString& page) const {
    const QString stem = pageStem(page);
    const bool isPage = isFile(page);
    const bool hasInside = hasPagesInside(stem);
    if (path(page).isEmpty() || (!isPage && !hasInside) ||
        (hasInside && !QFile::moveToTrash(path(stem)))) {
        return false;
    }
    return !isPage || QFile::moveToTrash(path(page));
}

// The path in the notes folder of what the trash says was at `original`, or empty.
QString NoteStore::trashedPath(const QString& original) const {
    const QString top = QDir::cleanPath(m_folder) + u'/';
    const QString file = QDir::cleanPath(original);
    return file.startsWith(top) ? file.sliced(top.size()) : QString();
}

QList<NoteStore::Deleted> NoteStore::deleted() const {
    constexpr qint64 kLargestInfo = qint64{64} << 10;
    constexpr qint64 kTogether = 10; // Seconds between a page and its folder.
    QList<Deleted> result;
    QList<Deleted> folders;
    const QString trash = trashFolder();
    const QFileInfoList infos =
        QDir(trash + u"/info"_s).entryInfoList({u"*.trashinfo"_s}, QDir::Files);
    for (const QFileInfo& info : infos) {
        const std::optional<TextFile> about = readTextFile(info.filePath(), kLargestInfo);
        const QStringList lines =
            about ? about->text.split(u'\n', Qt::SkipEmptyParts) : QStringList();
        const auto valueOf = [&lines](const QString& key) {
            const auto line = std::ranges::find_if(
                lines, [&key](const QString& one) { return one.startsWith(key); });
            return line == lines.end() ? QString() : line->sliced(key.size()).trimmed();
        };
        Deleted note;
        note.file = trashedPath(QUrl::fromPercentEncoding(valueOf(u"Path="_s).toUtf8()));
        note.when = QDateTime::fromString(valueOf(u"DeletionDate="_s), Qt::ISODate);
        const QString trashed = info.completeBaseName();
        const QFileInfo file(trash + u"/files/"_s + trashed);
        if (note.file.isEmpty() || file.isSymLink()) {
            continue;
        }
        if (file.isDir()) {
            note.inside = trashed;
            note.title = note.file.sliced(note.file.lastIndexOf(u'/') + 1);
            folders.append(note);
        } else if (const auto text = readTextFile(file.filePath(), kLargest);
                   text && isNoteFile(note.file)) {
            note.trashed = trashed;
            note.title = titleOf(note.file, text->text);
            note.text = text->text;
            result.append(note);
        }
    }
    for (const Deleted& folder : std::as_const(folders)) {
        const auto page = std::ranges::find_if(result, [&folder](const Deleted& note) {
            return note.inside.isEmpty() && note.file == folder.file + u".md" &&
                   qAbs(note.when.secsTo(folder.when)) <= kTogether;
        });
        if (page != result.end()) {
            page->inside = folder.inside;
        } else if (!noteFiles(trash + u"/files/"_s + folder.inside).isEmpty()) {
            result.append(folder);
        }
    }
    std::ranges::sort(result, std::ranges::greater(), &Deleted::when);
    return result;
}

QString NoteStore::restore(const Deleted& note) const {
    const bool isPage = !note.trashed.isEmpty();
    const QString base = isPage ? fileBase(note.file) : note.file;
    const bool hasInside = !note.inside.isEmpty();
    const bool taken = QFileInfo::exists(path(note.file)) ||
                       (hasInside && QFileInfo::exists(path(pageStem(note.file))));
    QString file = note.file;
    if (taken) {
        const QString ending = isPage ? note.file.sliced(base.size() + 1) : u"md"_s;
        file = freeName(base, ending, hasInside);
        file = isPage ? file : fileBase(file);
    }
    const QString target = path(file);
    if (target.isEmpty() || !QDir().mkpath(QFileInfo(target).path())) {
        return {};
    }
    const auto putBack = [](const QString& name, const QString& to) {
        const QString trashed = QFileInfo(name).fileName();
        const QString from = trashFolder() + u"/files/"_s + trashed;
        if (to.isEmpty() ||
            !(QFileInfo(from).isDir() ? QDir().rename(from, to) : QFile::rename(from, to))) {
            return false;
        }
        QFile::remove(trashFolder() + u"/info/"_s + trashed + u".trashinfo"_s);
        return true;
    };
    const bool page = !note.trashed.isEmpty() && putBack(note.trashed, target);
    if (!note.trashed.isEmpty() && !page) {
        return {};
    }
    // Pages inside that cannot be put back stay in the trash, where they are listed.
    const bool inside = hasInside && putBack(note.inside, path(pageStem(file)));
    if (page) {
        return file;
    }
    return inside ? pageStem(file) : QString();
}

// "base.ending", or with a number when that is there already, or the folder `base` is.
QString NoteStore::freeName(const QString& base, const QString& ending, bool alsoFolder) const {
    const auto taken = [&](const QString& name) {
        return QFileInfo::exists(path(name + u'.' + ending)) ||
               (alsoFolder && QFileInfo::exists(path(name)));
    };
    QString name = base;
    for (int number = 2; taken(name); ++number) {
        name = base + u' ' + QString::number(number);
    }
    return name + u'.' + ending;
}

} // namespace daylayer::core
