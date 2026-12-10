// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QString>

#include <optional>

namespace daylayer::core {

// Wire format, one line per connection: "toggle\n" or "toggle <xdg-activation-token>\n".
// shortcut: no protocol version yet; add one when a second request type arrives.
struct ToggleRequest {
    QString activationToken;
};

inline constexpr qsizetype kMaxRequestLine = 512;

// Validates one request line from a local client. Anything unknown, oversized or with
// unexpected characters is rejected.
[[nodiscard]] std::optional<ToggleRequest> parseRequest(QByteArrayView line);

// A token that would not pass parseRequest is left out; the palette then opens without it.
[[nodiscard]] QByteArray formatToggleRequest(const QString& activationToken);

} // namespace daylayer::core
