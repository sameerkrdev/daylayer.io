// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_find.h"

namespace daylayer::core {

namespace {

bool inWord(const QString& text, qsizetype at) {
    return at >= 0 && at < text.size() && (text.at(at).isLetterOrNumber() || text.at(at) == u'_');
}

} // namespace

QList<qsizetype> findInNote(const QString& text, const NoteSearch& search) {
    QList<qsizetype> found;
    if (search.words.isEmpty()) {
        return found;
    }
    const Qt::CaseSensitivity sensitivity =
        search.matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive;
    const qsizetype length = search.words.size();
    qsizetype at = text.indexOf(search.words, 0, sensitivity);
    while (at >= 0) {
        const bool inside = (inWord(text, at) && inWord(text, at - 1)) ||
                            (inWord(text, at + length - 1) && inWord(text, at + length));
        const bool fits = !search.wholeWord || !inside;
        if (fits) {
            found.append(at);
        }
        at = text.indexOf(search.words, at + (fits ? length : 1), sensitivity);
    }
    return found;
}

std::optional<NoteEdit> replaceInNote(const QString& text, const NoteSearch& search,
                                      const QString& with) {
    const QList<qsizetype> found = findInNote(text, search);
    if (found.isEmpty()) {
        return std::nullopt;
    }
    NoteEdit edit{.from = found.constFirst(), .length = 0, .text = {}};
    qsizetype last = edit.from;
    for (const qsizetype at : found) {
        edit.text += QStringView(text).sliced(last, at - last);
        edit.text += with;
        last = at + search.words.size();
    }
    edit.length = last - edit.from;
    edit.selectionEnd = edit.from + edit.text.size();
    edit.selectionStart = edit.selectionEnd;
    return edit;
}

} // namespace daylayer::core
