// SPDX-License-Identifier: GPL-3.0-or-later
// Things made on the spot: random values, filler text, Unix times, and the text tools by name.
#include "core/answers/answers.h"
#include "core/text/text_tools.h"

#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTimeZone>
#include <QUuid>

#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

Answer made(const QString& text, const QString& detail) {
    return {.text = text, .detail = detail, .copy = text, .keep = false};
}

int random(int low, int high) {
    return QRandomGenerator::system()->bounded(low, high + 1);
}

// Letters, digits and signs that are hard to mistake for one another, at least one of each.
QString password(int length) {
    static const QStringList kinds{u"abcdefghijkmnopqrstuvwxyz"_s, u"ABCDEFGHJKLMNPQRSTUVWXYZ"_s,
                                   u"23456789"_s, u"!#$%&*+-=?@_"_s};
    const QString all = kinds.join(QString());
    const auto from = [](const QString& set) {
        return set.at(random(0, static_cast<int>(set.size()) - 1));
    };
    QString result;
    for (const QString& kind : kinds) {
        result += from(kind);
    }
    while (result.size() < length) {
        result += from(all);
    }
    for (int i = length - 1; i > 0; --i) {
        const int other = random(0, i);
        const QChar kept = result.at(i);
        result[i] = result.at(other);
        result[other] = kept;
    }
    return result;
}

QString loremIpsum(int sentences) {
    static const QStringList text{
        u"Lorem ipsum dolor sit amet, consectetur adipiscing elit."_s,
        u"Sed do eiusmod tempor incididunt ut labore et dolore magna aliqua."_s,
        u"Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris."_s,
        u"Duis aute irure dolor in reprehenderit in voluptate velit esse cillum."_s,
        u"Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia."_s};
    QStringList result;
    for (int i = 0; i < sentences; ++i) {
        result.append(text.at(i % text.size()));
    }
    return result.join(u' ');
}

QList<Answer> unixTime(const QString& text, const QDateTime& now) {
    if (text == u"unix" || text == u"unix time" || text == u"epoch" || text == u"timestamp") {
        return {made(QString::number(now.toSecsSinceEpoch()), u"Unix time now"_s),
                made(now.toString(Qt::ISODate), u"ISO 8601"_s)};
    }
    static const QRegularExpression pattern(
        u"^(?:(?:unix|epoch|timestamp)\\s+(\\d{9,13})|(\\d{9,13})\\s+(?:to|in|as)\\s+date)$"_s);
    const auto match = pattern.match(text);
    if (!match.hasMatch()) {
        return {};
    }
    qint64 value = (match.captured(1) + match.captured(2)).toLongLong();
    constexpr qint64 kLooksLikeMilliseconds = 100'000'000'000;
    if (value < kLooksLikeMilliseconds) {
        value *= 1000;
    }
    const QDateTime time = QDateTime::fromMSecsSinceEpoch(value);
    return {made(QLocale().toString(time, QLocale::LongFormat), u"In your time zone"_s),
            made(time.toUTC().toString(Qt::ISODate), u"UTC"_s)};
}

QList<Answer> randomValue(const QString& text) {
    static const QRegularExpression passwordPattern(u"^(?:password|pwgen)(?:\\s+(\\d{1,3}))?$"_s);
    static const QRegularExpression range(
        u"^(?:random|roll)\\s+(\\d{1,8})\\s*(?:-|to)\\s*(\\d{1,8})$"_s);
    static const QRegularExpression dice(u"^(?:roll\\s+)?(\\d?)d(\\d{1,3})$"_s);
    static const QRegularExpression pick(u"^pick\\s+(.+,.+)$"_s);
    if (text == u"uuid" || text == u"guid") {
        return {made(QUuid::createUuid().toString(QUuid::WithoutBraces), u"New UUID"_s)};
    }
    if (const auto match = passwordPattern.match(text); match.hasMatch()) {
        constexpr int kUsual = 20;
        const int length = match.hasCaptured(1) ? match.captured(1).toInt() : kUsual;
        constexpr int kShortest = 8;
        constexpr int kLongest = 128;
        if (length >= kShortest && length <= kLongest) {
            return {made(password(length), u"New password, %1 characters"_s.arg(length))};
        }
    }
    if (const auto match = range.match(text); match.hasMatch()) {
        const int low = match.captured(1).toInt();
        const int high = match.captured(2).toInt();
        if (low < high) {
            return {made(QString::number(random(low, high)), u"Random number"_s)};
        }
    }
    if (const auto match = dice.match(text); match.hasMatch() && match.captured(2).toInt() > 1) {
        const int count = std::max(1, match.captured(1).toInt());
        int total = 0;
        for (int i = 0; i < count; ++i) {
            total += random(1, match.captured(2).toInt());
        }
        return {made(QString::number(total), u"Dice"_s)};
    }
    if (text == u"coin" || text == u"flip a coin") {
        return {made(random(0, 1) == 0 ? u"Heads"_s : u"Tails"_s, u"Coin"_s)};
    }
    if (const auto match = pick.match(text); match.hasMatch()) {
        const QStringList options = match.captured(1).split(u',', Qt::SkipEmptyParts);
        return {made(options.at(random(0, static_cast<int>(options.size()) - 1)).trimmed(),
                     u"Picked"_s)};
    }
    return {};
}

} // namespace

QList<Answer> generatorAnswers(const QString& query, const QDateTime& now) {
    const QString text = query.simplified();
    for (QList<Answer> found : {unixTime(text.toLower(), now), randomValue(text)}) {
        if (!found.isEmpty()) {
            return found;
        }
    }
    static const QRegularExpression lorem(u"^lorem(?:\\s+ipsum)?(?:\\s+(\\d{1,2}))?$"_s);
    if (const auto match = lorem.match(text); match.hasMatch()) {
        const int count = match.hasCaptured(1) ? match.captured(1).toInt() : 3;
        return {made(loremIpsum(std::max(1, count)), u"Filler text"_s)};
    }
    const qsizetype space = query.indexOf(u' ');
    if (space > 0) {
        const QString command = query.first(space).toLower();
        const QString rest = query.sliced(space + 1);
        for (const TextTool& tool : textTools()) {
            if (!tool.command.isEmpty() && tool.command == command) {
                const QString result = tool.apply(rest);
                return result.isEmpty() ? QList<Answer>() : QList<Answer>{made(result, tool.title)};
            }
        }
    }
    return {};
}

} // namespace daylayer::core
