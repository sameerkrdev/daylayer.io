// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ipc/request.h"

#include <algorithm>

namespace daylayer::core {

namespace {

constexpr qsizetype kMaxTokenLength = 256;

bool isValidToken(QByteArrayView token) {
    // Printable ASCII without spaces; xdg-activation tokens are opaque strings.
    return !token.isEmpty() && token.size() <= kMaxTokenLength &&
           std::ranges::all_of(token, [](char c) { return c > ' ' && c < 0x7f; });
}

QByteArrayView nameOf(Action action) {
    return action == Action::Open ? QByteArrayView("open") : QByteArrayView("toggle");
}

} // namespace

std::optional<Request> parseRequest(QByteArrayView line) {
    if (line.size() > kMaxRequestLine || !line.endsWith('\n')) {
        return std::nullopt;
    }
    line.chop(1);
    for (const Action action : {Action::Toggle, Action::Open}) {
        const QByteArrayView name = nameOf(action);
        if (line == name) {
            return Request{.action = action, .activationToken = {}};
        }
        if (line.startsWith(name) && line.sliced(name.size()).startsWith(' ')) {
            const QByteArrayView token = line.sliced(name.size() + 1);
            if (isValidToken(token)) {
                return Request{.action = action, .activationToken = QString::fromLatin1(token)};
            }
        }
    }
    return std::nullopt;
}

QByteArray formatRequest(const Request& request) {
    QByteArray line = nameOf(request.action).toByteArray();
    const QByteArray token = request.activationToken.toLatin1();
    if (isValidToken(token) && QString::fromLatin1(token) == request.activationToken) {
        line += ' ' + token;
    }
    line += '\n';
    return line;
}

} // namespace daylayer::core
