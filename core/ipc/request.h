// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QMap>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>

namespace daylayer::core {

// What a local client asks of the running instance.
enum class Action : std::uint8_t {
    Toggle, // Show or hide the palette.
    Open,   // Show the app's window.
    Run,    // Run the palette item `command`.
};

// Wire format, one line per connection: "toggle", "open" or "run <command>", for run then,
// optionally, " ?" and its arguments as a percent-encoded query, then, optionally, a space and an
// xdg-activation token, and "\n".
// shortcut: no protocol version, as client and server are the same binary; add one when another
// program talks to the socket.
struct Request {
    Action action = Action::Toggle;
    QString activationToken;
    QString command;                       // For Run.
    QMap<QString, QString> arguments = {}; // For Run (CMD-145): {"goal", "write the report"}.
};

inline constexpr qsizetype kMaxRequestLine = 8192;

// Validates one request line from a local client. Anything unknown, oversized or with
// unexpected characters is rejected.
[[nodiscard]] std::optional<Request> parseRequest(QByteArrayView line);

// The client checks its command with this: printable ASCII without spaces, not too long.
[[nodiscard]] bool isValidCommand(const QString& command);

// What was typed after the command, each as "name=value". Nothing when one has no name or no "=",
// comes twice, is too long or holds control characters other than line breaks and tabs.
[[nodiscard]] std::optional<QMap<QString, QString>> parseArguments(const QStringList& typed);

// A token that would not pass parseRequest is left out; the window then opens without it.
[[nodiscard]] QByteArray formatRequest(const Request& request);

} // namespace daylayer::core
