// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ipc/request.h"

#include <QList>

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
    switch (action) {
    case Action::Open:
        return "open";
    case Action::Run:
        return "run";
    case Action::Toggle:
        break;
    }
    return "toggle";
}

} // namespace

bool isValidCommand(const QString& command) {
    return isValidToken(command.toLatin1()) && QString::fromLatin1(command.toLatin1()) == command;
}

std::optional<Request> parseRequest(QByteArrayView line) {
    if (line.size() > kMaxRequestLine || !line.endsWith('\n')) {
        return std::nullopt;
    }
    line.chop(1);
    QList<QByteArray> words = line.toByteArray().split(' ');
    const QByteArray name = words.takeFirst();
    if (!std::ranges::all_of(words, [](const QByteArray& word) { return isValidToken(word); })) {
        return std::nullopt;
    }
    for (const Action action : {Action::Toggle, Action::Open, Action::Run}) {
        if (name != nameOf(action)) {
            continue;
        }
        Request request{.action = action, .activationToken = {}, .command = {}};
        if (action == Action::Run) {
            if (words.isEmpty()) {
                return std::nullopt;
            }
            request.command = QString::fromLatin1(words.takeFirst());
        }
        if (words.size() > 1) {
            return std::nullopt;
        }
        request.activationToken = QString::fromLatin1(words.value(0));
        return request;
    }
    return std::nullopt;
}

QByteArray formatRequest(const Request& request) {
    QByteArray line = nameOf(request.action).toByteArray();
    if (request.action == Action::Run) {
        line += ' ' + request.command.toLatin1();
    }
    const QByteArray token = request.activationToken.toLatin1();
    if (isValidToken(token) && QString::fromLatin1(token) == request.activationToken) {
        line += ' ' + token;
    }
    line += '\n';
    return line;
}

} // namespace daylayer::core
