// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_pages.h"

#include "note_kind.h"
#include "note_text.h"

#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <tuple>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

bool sameName(const QString& one, const QString& other) {
    return one.compare(other, Qt::CaseInsensitive) == 0;
}

QString lastPart(const QString& path) {
    return path.sliced(path.lastIndexOf(u'/') + 1);
}

} // namespace

QString pageStem(const QString& file) {
    return file.endsWith(u".md", Qt::CaseInsensitive) ? file.chopped(3) : file;
}

QString fileBase(const QString& file) {
    return isNoteFile(file) ? file.first(file.lastIndexOf(u'.')) : file;
}

QString pageFolder(const QString& file) {
    return file.first(std::max<qsizetype>(file.lastIndexOf(u'/'), 0));
}

QString pageFileName(const QString& title) {
    // "[", "]" and "|" would end a link to the page, and "#" its name in one.
    static const QRegularExpression unsafe(u"[\\x00-\\x1f\\x7f/\\\\:*?\"<>|\\[\\]#]+"_s);
    constexpr qsizetype kLongest = 60; // 255 bytes at most, with a number and the ending.
    QString name = title.sliced(noteIcon(title).size());
    name = name.replace(unsafe, u" "_s).simplified().left(kLongest);
    if (!name.isEmpty() && name.back().isHighSurrogate()) {
        name.chop(1);
    }
    while (name.startsWith(u'.')) { // Not a hidden file.
        name.remove(0, 1);
    }
    return name.trimmed();
}

QList<NotePage> pageTree(const QList<Note>& notes, const QSet<QString>& open) {
    QMap<QString, NotePage> pages; // By stem.
    for (const Note& note : notes) {
        const QString stem = pageStem(note.file);
        const QString icon = noteIcon(note.title);
        const QString title = note.title.sliced(icon.size()).trimmed();
        NotePage page{.file = note.file,
                      .stem = stem,
                      .title = title.isEmpty() ? lastPart(stem) : title,
                      .icon = icon};
        page.hasInside = pages.value(stem).hasInside;
        pages.insert(stem, page);
        for (QString folder = pageFolder(stem); !folder.isEmpty(); folder = pageFolder(folder)) {
            NotePage& above = pages[folder];
            if (above.stem.isEmpty()) {
                above.stem = folder;
                above.title = lastPart(folder);
            }
            above.hasInside = true;
        }
    }
    QMap<QString, QList<NotePage>> inside; // By the stem of the page above.
    for (const NotePage& page : std::as_const(pages)) {
        inside[pageFolder(page.stem)].append(page);
    }
    for (QList<NotePage>& list : inside) { // The last one first: they are taken from the end.
        std::ranges::sort(list, [](const NotePage& one, const NotePage& other) {
            return std::tuple(one.title.toCaseFolded(), one.stem) >
                   std::tuple(other.title.toCaseFolded(), other.stem);
        });
    }
    QList<NotePage> result;
    QList<NotePage> waiting = inside.value({});
    while (!waiting.isEmpty()) {
        NotePage page = waiting.takeLast();
        page.isOpen = page.hasInside && open.contains(page.stem);
        if (page.isOpen) {
            for (NotePage below : inside.value(page.stem)) {
                below.depth = page.depth + 1;
                waiting.append(below);
            }
        }
        result.append(page);
    }
    return result;
}

QList<PageLink> pageLinks(const QString& text) {
    QList<PageLink> links;
    int state = 0;
    qsizetype at = 0;
    for (const QString& line : text.split(u'\n')) {
        const QList<NoteSpan> spans = noteSpans(line, state);
        for (const NoteSpan& span : spans) {
            if (span.kind != NoteSpan::Kind::Page) {
                continue;
            }
            // The name is right after "[[", also when the link shows other words.
            const qsizetype name = line.lastIndexOf(u"[["_s, span.start) + 2;
            links.append(
                {.start = at + name, .length = span.target.size(), .page = span.target.trimmed()});
        }
        at += line.size() + 1;
    }
    return links;
}

QString findPage(const QString& page, const QList<Note>& notes) {
    const QString wanted = pageStem(page.trimmed());
    if (wanted.isEmpty()) {
        return {};
    }
    // The first that fits best: 0 for the path, then file names, those higher up first.
    std::tuple<qsizetype, QString> best;
    for (const Note& note : notes) {
        const QString stem = pageStem(note.file);
        qsizetype place = -1;
        if (sameName(stem, wanted)) {
            place = 0;
        } else if (sameName(lastPart(stem), wanted)) {
            place = 1 + stem.count(u'/');
        } else if (sameName(note.title.sliced(noteIcon(note.title).size()).trimmed(), wanted)) {
            constexpr qsizetype kAfterNames = 1000;
            place = kAfterNames;
        }
        if (place >= 0) {
            const std::tuple found(place, note.file);
            best = std::get<1>(best).isEmpty() ? found : std::min(best, found);
        }
    }
    return std::get<1>(best);
}

QString pageName(const QString& file, const QList<Note>& notes) {
    const QString stem = pageStem(file);
    const QString name = lastPart(stem);
    return findPage(name, notes) == file ? name : stem;
}

QList<Note> linkedFrom(const QString& file, const QList<Note>& notes) {
    QList<Note> result;
    for (const Note& note : notes) {
        if (note.file == file || !isMarkdown(note.file) || !note.text.contains(u"[["_s)) {
            continue;
        }
        const QList<PageLink> links = pageLinks(note.text);
        if (std::ranges::any_of(
                links, [&](const PageLink& link) { return findPage(link.page, notes) == file; })) {
            result.append(note);
        }
    }
    return result;
}

QString relinked(const QString& text, const QMap<QString, QString>& moved,
                 const QList<Note>& before, const QList<Note>& after) {
    if (!text.contains(u"[["_s)) {
        return text;
    }
    QString result = text;
    const QList<PageLink> links = pageLinks(text);
    for (qsizetype at = links.size() - 1; at >= 0; --at) {
        const PageLink& link = links.at(at);
        const QString target = findPage(link.page, before);
        const QString now = moved.value(target, target);
        if (!target.isEmpty() && findPage(link.page, after) != now) {
            result.replace(link.start, link.length, pageName(now, after));
        }
    }
    return result;
}

} // namespace daylayer::core
