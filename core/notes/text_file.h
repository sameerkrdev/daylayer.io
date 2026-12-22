// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>

#include <cstdint>
#include <optional>

// Text files as other programs wrote them (NOT-003, NOT-100): what was not edited is written again
// byte for byte, with its encoding and its line ends.
namespace daylayer::core {

enum class TextEncoding : std::uint8_t { Utf8, Utf8Bom, Utf16Le, Utf16Be, Latin1 };

struct TextFile {
    QString raw;  // Decoded, with the line ends it has, without a byte order mark.
    QString text; // As an editor has it: every line ends with "\n".
    TextEncoding encoding = TextEncoding::Utf8;
};

// Nothing for bytes that are no text, or that would not come out the same when written again.
[[nodiscard]] std::optional<TextFile> decodeText(const QByteArray& bytes);
// Nothing when the encoding has no sign for one of the characters.
[[nodiscard]] std::optional<QByteArray> encodeText(const QString& raw, TextEncoding encoding);

// The file's text, at most `largest` bytes of it; nothing when it is larger, or no text file.
[[nodiscard]] std::optional<TextFile> readTextFile(const QString& path, qint64 largest);
// Writes the file whole or not at all.
[[nodiscard]] bool writeWhole(const QString& path, const QByteArray& bytes);

// `text` with the line ends that `raw` has: lines that were there keep theirs, and new ones get
// the one that `raw` uses most.
[[nodiscard]] QString withLineEnds(const QString& raw, const QString& text);

// For the status bar: "LF", "CRLF", "CR" or "Mixed", and "UTF-8" and so on.
[[nodiscard]] QString lineEndName(const QString& raw);
[[nodiscard]] QString encodingName(TextEncoding encoding);

} // namespace daylayer::core
