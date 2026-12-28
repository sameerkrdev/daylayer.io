// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/card_row.h"

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

// An id may have colons of its own: "ext:weather:now:2".
int cardSize(const QString& sizes, const QString& id) {
    const QStringList all = sizes.split(u' ', Qt::SkipEmptyParts);
    for (const QString& one : all) {
        if (const qsizetype at = one.lastIndexOf(u':'); at > 0 && one.first(at) == id) {
            return std::clamp(one.sliced(at + 1).toInt(), 1, kLargestCard);
        }
    }
    return 1;
}

QString withCardSize(const QString& sizes, const QString& id, int step) {
    const int size = std::clamp(cardSize(sizes, id) + step, 1, kLargestCard);
    QStringList all = sizes.split(u' ', Qt::SkipEmptyParts);
    all.removeIf(
        [&id](const QString& one) { return one.first(one.lastIndexOf(u':') + 1) == id + u':'; });
    if (size > 1) {
        all.append(u"%1:%2"_s.arg(id).arg(size));
    }
    return all.join(u' ');
}

QStringList withCardMoved(QStringList chosen, const QStringList& shown, const QString& id,
                          int step) {
    const qsizetype from = chosen.indexOf(id);
    const QString other = shown.value(shown.indexOf(id) + step);
    if (from < 0 || !shown.contains(id) || !chosen.contains(other)) {
        return chosen;
    }
    chosen.move(from, chosen.indexOf(other));
    return chosen;
}

} // namespace daylayer::core
