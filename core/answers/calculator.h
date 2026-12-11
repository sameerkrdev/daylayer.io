// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <optional>

namespace daylayer::core {

// The value of an arithmetic expression: + - * / ^ ! mod, percentages ("20% of 80", "100 + 15%"),
// parentheses, functions (sqrt, sin, ln ...), pi, e, hexadecimal and binary numbers. Nothing in it
// can run code. Empty when it is not an expression or has no finite value.
[[nodiscard]] std::optional<double> calculate(const QString& expression);

// True when `text` is meant as a calculation rather than a name or a plain number.
[[nodiscard]] bool looksLikeCalculation(const QString& text);

// A number without needless digits: 0.30000000000000004 gives "0.3".
[[nodiscard]] QString formatNumber(double value);
// The same for reading, with commas: "1,234,567.5".
[[nodiscard]] QString formatGrouped(double value);

} // namespace daylayer::core
