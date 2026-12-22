// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <cstdint>
#include <optional>

// JSON pages (NOT-102). Every value is kept exactly as it was typed: QJsonDocument would turn long
// numbers into doubles and sort the keys.
namespace daylayer::core {

struct JsonMistake {
    enum class Kind : std::uint8_t {
        Value,   // A value was expected here.
        Key,     // A name in quotes was expected.
        Colon,   // ":" was expected.
        Comma,   // "," or the closing bracket was expected.
        Text,    // This text has no end, or a character that has to be escaped.
        TooMuch, // The text goes on after its value.
        TooDeep, // More than 200 brackets are open.
        End,     // The text ends too early.
    };
    Kind kind = Kind::Value;
    qsizetype at = 0;
};
// The first mistake, or nothing for correct JSON.
[[nodiscard]] std::optional<JsonMistake> checkJson(const QString& text);

// Written again with one value in each line, and "two spaces" or any other `indent`; without any
// space; and with the names of every object in order. Nothing when there is a mistake.
[[nodiscard]] std::optional<QString> formatJson(const QString& text, const QString& indent);
[[nodiscard]] std::optional<QString> minifyJson(const QString& text);
[[nodiscard]] std::optional<QString> sortJson(const QString& text, const QString& indent);

} // namespace daylayer::core
