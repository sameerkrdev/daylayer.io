// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QMap>
#include <QString>
#include <QStringList>

#include <optional>

// The order of the top bar's items (SYS-128, ADR 0049), as it is kept and sent to the companion:
// {"left": [...], "center": [...], "right": [...]}, each a list of the items' keys.
namespace daylayer::core {

using BarOrder = QMap<QString, QStringList>; // By box.

// None for a text that is not such an order. An empty text is an empty one.
[[nodiscard]] std::optional<BarOrder> readBarOrder(const QString& text);
// Empty for an order without items.
[[nodiscard]] QString writtenBarOrder(const BarOrder& order);

// `shown` as the user ordered what is in the bar now. Items of `before` that are not there now,
// such as those of an app that does not run, stay after the item that they followed.
[[nodiscard]] BarOrder withAbsent(const BarOrder& shown, const BarOrder& before);
// The same with the clock at the end of `box`.
[[nodiscard]] BarOrder withClockIn(BarOrder order, const QString& box);
// Where it has the clock; empty when it does not say.
[[nodiscard]] QString clockBox(const BarOrder& order);

} // namespace daylayer::core
