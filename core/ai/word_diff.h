// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>

#include <cstdint>

namespace daylayer::core {

struct WordChange {
    enum class Kind : std::uint8_t { Same, Removed, Added };

    Kind kind = Kind::Same;
    QString text;

    bool operator==(const WordChange&) const = default;
};

// What turns `before` into `after`, word by word (AI-085). The Same and Added pieces make up
// `after`, the Same and Removed ones `before`. Texts that differ in thousands of words come back as
// one piece removed and one added.
[[nodiscard]] QList<WordChange> wordChanges(const QString& before, const QString& after);

} // namespace daylayer::core
