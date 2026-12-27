// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <cstdint>

namespace daylayer::core {

// Whether every word of `query` starts a word of `name`: "timer" fits "Emoji, timers and snippets".
// Not for less than three letters, or for "and" and "from".
[[nodiscard]] bool startsWords(const QString& query, const QString& name);

enum class Match : std::uint8_t {
    Strict, // Every term is in the text.
    Fuzzy,  // Also initials ("vsc") and letters in order ("frfx").
    Loose,  // Also letters in order that start later ("rfx"), and two of them ("fx").
};

// How well `query` fits `text`, from 0 (not at all) to 100 (the same), ignoring case. Every
// space-separated term must fit. The start of the text beats the start of a word, which beats the
// middle of one.
[[nodiscard]] int matchScore(const QString& query, const QString& text, Match match);

} // namespace daylayer::core
