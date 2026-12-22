// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "note_text.h"

#include <QList>
#include <QString>

#include <optional>

// Find and replace in a text (NOT-007).
namespace daylayer::core {

struct NoteSearch {
    QString words;
    bool matchCase = false;
    bool wholeWord = false;
};

// Where the words start; finds do not overlap.
[[nodiscard]] QList<qsizetype> findInNote(const QString& text, const NoteSearch& search);
// Every find replaced, as one change; nothing when there is none.
[[nodiscard]] std::optional<NoteEdit> replaceInNote(const QString& text, const NoteSearch& search,
                                                    const QString& with);

} // namespace daylayer::core
