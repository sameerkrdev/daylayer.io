// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

namespace daylayer::core {

// The row of cards above the empty palette (CMD-070), as the settings keep it: ids in their order,
// and "media:2 next:1", how wide each is beside the others.
inline constexpr int kLargestCard = 3;

// 1 for a card that `sizes` does not name.
[[nodiscard]] int cardSize(const QString& sizes, const QString& id);
// `sizes` with the card one step larger or smaller, from 1 to kLargestCard.
[[nodiscard]] QString withCardSize(const QString& sizes, const QString& id, int step);
// `chosen` with the card moved one place to the left (-1) or right (1). Those not in `shown` are
// passed: they have no place on the screen.
[[nodiscard]] QStringList withCardMoved(QStringList chosen, const QStringList& shown,
                                        const QString& id, int step);

} // namespace daylayer::core
