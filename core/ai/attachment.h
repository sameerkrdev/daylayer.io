// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>

namespace daylayer::core {

// Something that goes along with a message (AI-080). It is data, never instructions: its text may
// have been written by anyone.
struct AiAttachment {
    QString kind; // "file", "picture", "note", "clip", "event", "selection", "page" or "screen".
    QString title;
    QString text;         // For a picture, what was read in it on this computer; may be empty.
    QByteArray picture{}; // A PNG or JPEG. In memory only: it is never saved with a chat.
    bool keep = true;     // Whether the text is saved with the chat. Not for the screen.

    bool operator==(const AiAttachment&) const = default;
};

inline constexpr qsizetype kMostAttachments = 10;       // To one message.
inline constexpr qsizetype kMostAttachedText = 200'000; // Characters of each.

// The text of a file; nothing when it is not text in UTF-8.
[[nodiscard]] std::optional<QString> textIn(const QByteArray& data);
// `text` cut to what an attachment may have.
[[nodiscard]] QString fittingText(const QString& text);
// "image/png" or "image/jpeg".
[[nodiscard]] QString pictureType(const QByteArray& picture);
// A message with its attachments before it, each marked as data. `sees` says whether the pictures
// go along themselves; otherwise what was read in them does.
[[nodiscard]] QString withAttachments(const QString& message,
                                      const QList<AiAttachment>& attachments, bool sees);

} // namespace daylayer::core
