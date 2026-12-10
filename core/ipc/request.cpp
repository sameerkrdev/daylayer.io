// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ipc/request.h"

#include <algorithm>

namespace daylayer::core {

namespace {

constexpr QByteArrayView kToggle = "toggle";
constexpr qsizetype kMaxTokenLength = 256;

bool isValidToken(QByteArrayView token) {
    // Printable ASCII without spaces; xdg-activation tokens are opaque strings.
    return !token.isEmpty() && token.size() <= kMaxTokenLength &&
           std::ranges::all_of(token, [](char c) { return c > ' ' && c < 0x7f; });
}

} // namespace

std::optional<ToggleRequest> parseRequest(QByteArrayView line) {
    if (line.size() > kMaxRequestLine || !line.endsWith('\n')) {
        return std::nullopt;
    }
    line.chop(1);
    if (line == kToggle) {
        return ToggleRequest{};
    }
    if (!line.startsWith(kToggle) || line.size() <= kToggle.size() || line[kToggle.size()] != ' ') {
        return std::nullopt;
    }
    const QByteArrayView token = line.sliced(kToggle.size() + 1);
    if (!isValidToken(token)) {
        return std::nullopt;
    }
    return ToggleRequest{QString::fromLatin1(token)};
}

QByteArray formatToggleRequest(const QString& activationToken) {
    QByteArray line = kToggle.toByteArray();
    const QByteArray token = activationToken.toLatin1();
    if (isValidToken(token) && QString::fromLatin1(token) == activationToken) {
        line += ' ' + token;
    }
    line += '\n';
    return line;
}

} // namespace daylayer::core
