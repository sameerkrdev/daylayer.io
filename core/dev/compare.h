// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>

namespace daylayer::core {

struct ComparedLine {
    enum class Kind : quint8 { Same, Gone, New };
    Kind kind = Kind::Same;
    QString text;
};

// The lines of both texts in order, with what is gone before what is new.
// shortcut: where more than 3000 lines in the middle differ, all of them count as changed.
[[nodiscard]] QList<ComparedLine> compareLines(const QString& before, const QString& after);

} // namespace daylayer::core
