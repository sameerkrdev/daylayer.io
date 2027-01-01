// SPDX-License-Identifier: GPL-3.0-or-later
// Home's search: notes, projects, downloads, screenshots, copied text, events and files in one
// list.
#include "core/files/file_search.h"
#include "launcher.h"
#include "media/media.h"
#include "preferences.h"
#include "recent_things.h"

#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QSet>
#include <QUrl>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

bool hasAll(const QString& text, const QStringList& words) {
    return std::ranges::all_of(
        words, [&text](const QString& word) { return text.contains(word, Qt::CaseInsensitive); });
}

// The part of `text` around `word`, in one line.
QString partWith(const QString& text, const QString& word) {
    constexpr qsizetype kBefore = 24;
    constexpr qsizetype kMost = 70;
    const QString line = text.simplified();
    const qsizetype at = line.indexOf(word, 0, Qt::CaseInsensitive);
    const qsizetype from = at <= kBefore ? 0 : line.lastIndexOf(u' ', at - kBefore) + 1;
    return (from > 0 ? u"…"_s : QString()) + line.mid(from, kMost).trimmed() +
           (from + kMost < line.size() ? u"…"_s : QString());
}

constexpr qsizetype kMostOfAKind = 4;

} // namespace

// What was found until now, and for what.
struct Launcher::Finds {
    QStringList words;
    QDateTime now = QDateTime::currentDateTime();
    QVariantList result{};
    QSet<QString> shown{}; // Files that are in the list as something else already.

    void add(const QString& icon, const QString& tint, const QString& title, const QString& detail,
             const QString& label, const QString& place, const QString& what, const QString& use) {
        shown.insert(what);
        result << QVariantMap{{u"icon"_s, icon},     {u"tint"_s, tint},   {u"title"_s, title},
                              {u"detail"_s, detail}, {u"label"_s, label}, {u"place"_s, place},
                              {u"what"_s, what},     {u"use"_s, use}};
    }
    [[nodiscard]] QString withPart(const QString& about, const QString& text) const {
        const auto word = std::ranges::find_if(
            words, [&text](const QString& one) { return text.contains(one, Qt::CaseInsensitive); });
        return word == words.end() ? about
                                   : tr("%1  ·  Says “%2”").arg(about, partWith(text, *word));
    }
};

QVariantList Launcher::findEverywhere(const QString& query) {
    Finds found{.words = query.simplified().split(u' ', Qt::SkipEmptyParts)};
    if (found.words.isEmpty()) {
        return {};
    }
    if (preferences::extensionOn(u"notes"_s)) {
        findNotes(query, found);
    }
    if (preferences::extensionOn(u"media"_s)) {
        findThings(found);
    }
    findCaptures(found);
    if (preferences::extensionOn(u"clipboard"_s)) {
        findClips(query, found);
    }
    if (preferences::extensionOn(u"calendar"_s)) {
        findEvents(found);
    }
    if (preferences::extensionOn(u"files"_s)) {
        findFiles(query, found);
    }
    return found.result;
}

void Launcher::findNotes(const QString& query, Finds& found) {
    const QList<Notes::Found> notes = m_notes.search(query);
    for (const Notes::Found& note : notes.first(std::min(notes.size(), kMostOfAKind))) {
        const QString about = tr("Note  ·  %1").arg(agoText(note.note.modified, found.now));
        found.add(u"note"_s, u"#FF9F0A"_s, note.note.title,
                  hasAll(note.note.title, found.words) ? about
                                                       : found.withPart(about, note.note.text),
                  tr("Open"), u"open-note"_s, note.note.file, {});
        found.shown.insert(m_notes.path(note.note.file));
    }
}

void Launcher::findThings(Finds& found) {
    for (const RecentThing& thing :
         RecentThings::instance().named(found.words, {u"project"_s, u"download"_s}, kMostOfAKind)) {
        const bool project = thing.kind == u"project";
        const QString kind = Media::kindOf(thing.path);
        const QString size = QLocale().formattedDataSize(QFileInfo(thing.path).size());
        found.add(project ? u"film"_s : u"download"_s, project ? u"#5E5CE6"_s : u"#FF375F"_s,
                  thing.title,
                  project ? tr("Video project  ·  %1").arg(agoText(thing.when, found.now))
                          : tr("Download  ·  %1  ·  %2").arg(agoText(thing.when, found.now), size),
                  kind == u"video" || kind == u"sound" ? tr("Play") : tr("Open"), thing.place,
                  thing.path, project ? u"project"_s : kind);
    }
}

void Launcher::findCaptures(Finds& found) {
    qsizetype count = 0;
    for (const QFileInfo& info : captures(true)) {
        if (count == kMostOfAKind) {
            break;
        }
        const QString path = info.filePath();
        const QString text = m_textIndex.textOf(path);
        if (found.shown.contains(path) || !hasAll(info.fileName() + u' ' + text, found.words)) {
            continue;
        }
        ++count;
        const bool picture = isPicture(info);
        const QString about = (picture ? tr("Screenshot  ·  %1") : tr("Recording  ·  %1"))
                                  .arg(agoText(info.lastModified(), found.now));
        found.add(picture ? u"camera"_s : u"record"_s, picture ? u"#D6336C"_s : u"#D70015"_s,
                  info.completeBaseName(), found.withPart(about, text),
                  picture ? tr("Open") : tr("Play"), picture ? u"open-picture"_s : u"open-file"_s,
                  path, picture ? u"image"_s : u"video"_s);
    }
}

void Launcher::findClips(const QString& query, Finds& found) {
    const QList<Picker::FoundClip> clips = m_picker.findClips(query, {});
    qsizetype count = 0;
    for (const Picker::FoundClip& one : clips) {
        // A picture is found by the words in it, but only its text can be copied from here.
        if (count == kMostOfAKind || one.clip.files || !one.clip.image.isEmpty()) {
            continue;
        }
        ++count;
        const QString line = partWith(one.clip.text, found.words.constFirst());
        found.add(u"clipboard"_s, u"#0A84FF"_s, one.clip.title.isEmpty() ? line : one.clip.title,
                  tr("Copied text  ·  %1").arg(agoText(one.clip.copied, found.now)), tr("Copy"),
                  u"copy-text"_s, one.clip.text, u"text"_s);
    }
}

void Launcher::findEvents(Finds& found) {
    m_calendar.refreshIfOld();
    qsizetype count = 0;
    for (const core::CalendarEvent& event : m_calendar.events()) {
        if (count == kMostOfAKind) {
            break;
        }
        if (!hasAll(event.summary + u' ' + event.location, found.words)) {
            continue;
        }
        ++count;
        found.add(u"calendar"_s, u"#FF453A"_s, event.summary.simplified(),
                  tr("Calendar  ·  %1").arg(dayAndTime(event)), tr("Open"), u"open-day"_s,
                  event.start.date().toString(Qt::ISODate), {});
    }
}

void Launcher::findFiles(const QString& query, Finds& found) {
    constexpr qsizetype kMostFiles = 8;
    qsizetype count = 0;
    for (const FileHit& hit : m_fileIndex.search(query)) {
        if (count == kMostFiles) {
            break;
        }
        if (found.shown.contains(hit.path)) {
            continue;
        }
        ++count;
        const QFileInfo file(hit.path);
        QString folder = file.path();
        if (folder == QDir::homePath() || folder.startsWith(QDir::homePath() + u'/')) {
            folder.replace(0, QDir::homePath().size(), u"~"_s);
        }
        const QString kind = Media::kindOf(hit.path);
        found.add(hit.folder ? u"folder"_s : u"layers"_s, u"#30B158"_s, file.fileName(),
                  (hit.folder ? tr("Folder in %1") : tr("File in %1")).arg(folder),
                  kind == u"video" || kind == u"sound" ? tr("Play") : tr("Open"), u"open-file"_s,
                  hit.path, kind);
    }
}

} // namespace daylayer::app
