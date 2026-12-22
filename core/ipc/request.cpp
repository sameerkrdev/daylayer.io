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

bool areValidArguments(const QMap<QString, QString>& arguments) {
    constexpr qsizetype kMostArguments = 10;
    constexpr qsizetype kLongestName = 64;
    constexpr qsizetype kLongestValue = 1000;
    const auto isPlain = [](const QString& text) {
        return std::ranges::none_of(text, [](QChar c) {
            return c != u'\n' && c != u'\t' && c.category() == QChar::Other_Control;
        });
    };
    for (const auto& [name, value] : arguments.asKeyValueRange()) {
        if (name.trimmed().isEmpty() || name.size() > kLongestName || !isPlain(name) ||
            value.size() > kLongestValue || !isPlain(value)) {
            return false;
        }
    }
    return arguments.size() <= kMostArguments;
}

// "?goal=write%20it&time=50".
std::optional<QMap<QString, QString>> decoded(QByteArrayView word) {
    QMap<QString, QString> result;
    for (const QByteArray& pair : word.sliced(1).toByteArray().split('&')) {
        const qsizetype equals = pair.indexOf('=');
        if (equals < 1) {
            return std::nullopt;
        }
        const QString name = QString::fromUtf8(QByteArray::fromPercentEncoding(pair.first(equals)));
        if (result.contains(name)) {
            return std::nullopt;
        }
        result.insert(name,
                      QString::fromUtf8(QByteArray::fromPercentEncoding(pair.sliced(equals + 1))));
    }
    return areValidArguments(result) ? std::optional(result) : std::nullopt;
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

std::optional<QMap<QString, QString>> parseArguments(const QStringList& typed) {
    QMap<QString, QString> result;
    for (const QString& one : typed) {
        const qsizetype equals = one.indexOf(u'=');
        if (equals < 1 || result.contains(one.first(equals))) {
            return std::nullopt;
        }
        result.insert(one.first(equals), one.sliced(equals + 1));
    }
    return areValidArguments(result) ? std::optional(result) : std::nullopt;
}

std::optional<Request> parseRequest(QByteArrayView line) {
    if (line.size() > kMaxRequestLine || !line.endsWith('\n')) {
        return std::nullopt;
    }
    line.chop(1);
    QList<QByteArray> words = line.toByteArray().split(' ');
    const QByteArray name = words.takeFirst();
    for (const Action action : {Action::Toggle, Action::Open, Action::Run}) {
        if (name != nameOf(action)) {
            continue;
        }
        Request request{.action = action, .activationToken = {}, .command = {}};
        if (action == Action::Run) {
            if (words.isEmpty()) {
                return std::nullopt;
            }
            const QByteArray command = words.takeFirst();
            if (!isValidToken(command)) {
                return std::nullopt;
            }
            request.command = QString::fromLatin1(command);
            if (!words.isEmpty() && words.constFirst().startsWith('?')) {
                const auto arguments = decoded(words.takeFirst());
                if (!arguments) {
                    return std::nullopt;
                }
                request.arguments = *arguments;
            }
        }
        if (words.size() > 1 || (!words.isEmpty() && !isValidToken(words.constFirst()))) {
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
        char before = '?';
        for (const auto& [name, value] : request.arguments.asKeyValueRange()) {
            line += (before == '?' ? QByteArray(" ?") : QByteArray("&")) +
                    name.toUtf8().toPercentEncoding() + '=' + value.toUtf8().toPercentEncoding();
            before = '&';
        }
    }
    const QByteArray token = request.activationToken.toLatin1();
    if (isValidToken(token) && QString::fromLatin1(token) == request.activationToken) {
        line += ' ' + token;
    }
    line += '\n';
    return line;
}

} // namespace daylayer::core
