// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QString>

#include <cstdint>
#include <optional>

namespace daylayer::core {

// What a local client asks of the running instance.
enum class Action : std::uint8_t {
    Toggle, // Show or hide the palette.
    Open,   // Show the app's window.
};

// Wire format, one line per connection: "<action>\n" or "<action> <xdg-activation-token>\n",
// where action is "toggle" or "open".
// shortcut: no protocol version, as client and server are the same binary; add one when another
// program talks to the socket.
struct Request {
    Action action = Action::Toggle;
    QString activationToken;
};

inline constexpr qsizetype kMaxRequestLine = 512;

// Validates one request line from a local client. Anything unknown, oversized or with
// unexpected characters is rejected.
[[nodiscard]] std::optional<Request> parseRequest(QByteArrayView line);

// A token that would not pass parseRequest is left out; the window then opens without it.
[[nodiscard]] QByteArray formatRequest(const Request& request);

} // namespace daylayer::core
