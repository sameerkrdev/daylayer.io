// SPDX-License-Identifier: GPL-3.0-or-later
// Everyday money sums said in words: tips, discounts, tax, splitting a bill, compound interest and
// percentage changes.
#include "core/answers/answers.h"
#include "core/answers/calculator.h"

#include <QRegularExpression>

#include <cmath>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr double kHundred = 100;
constexpr int kMostPeople = 10000;
constexpr double kMostYears = 1000;

// An amount, with or without a currency sign, and a percentage.
const QString kAmount = u"[$€£₹¥]?\\s*(\\d[\\d,]*(?:\\.\\d+)?)"_s;
const QString kPercent = u"(\\d+(?:\\.\\d+)?)\\s*%"_s;

double amountOf(const QString& text) {
    return QString(text).remove(u',').toDouble();
}

// Cents shown only when there are any.
Answer money(double value, const QString& detail) {
    const double cents = std::round(value * kHundred) / kHundred;
    return {.text = formatGrouped(cents), .detail = detail, .copy = formatNumber(cents)};
}

QRegularExpression pattern(const QString& text) {
    return QRegularExpression(u"^"_s + text + u"$"_s, QRegularExpression::CaseInsensitiveOption);
}

// The percentage and the amount of the first pattern that matches; each pattern says in which
// order it captures them.
struct Found {
    double percent = 0;
    double amount = 0;
    QString rest; // A third capture, if any.
};

std::optional<Found> firstOf(const QString& query,
                             const QList<std::pair<QRegularExpression, bool>>& patterns) {
    for (const auto& [regex, percentFirst] : patterns) {
        const auto match = regex.match(query);
        if (match.hasMatch()) {
            const int p = percentFirst ? 1 : 2;
            return Found{.percent = match.captured(p).toDouble() / kHundred,
                         .amount = amountOf(match.captured(3 - p)),
                         .rest = match.captured(3)};
        }
    }
    return std::nullopt;
}

QString peopleText(int people) {
    return u"Each of %1"_s.arg(people);
}

QList<Answer> tip(const QString& query) {
    static const QString split =
        u"(?:\\s+(?:split\\s+|for\\s+|between\\s+)(?:by\\s+|between\\s+)?(\\d{1,5})(?:\\s+(?:ways|people|persons))?)?"_s;
    static const QList<std::pair<QRegularExpression, bool>> patterns{
        {pattern(kPercent + u"\\s+tip\\s+(?:on|of|for)\\s+"_s + kAmount + split), true},
        {pattern(u"tip\\s+"_s + kPercent + u"\\s+(?:on|of|for)\\s+"_s + kAmount + split), true},
        {pattern(u"tip\\s+(?:on|for)\\s+"_s + kAmount + u"\\s+(?:at\\s+)?"_s + kPercent + split),
         false},
        {pattern(kAmount + u"\\s*(?:\\+|plus|with)\\s*"_s + kPercent + u"\\s+tip"_s + split),
         false},
    };
    const auto found = firstOf(query, patterns);
    if (!found) {
        return {};
    }
    const double amount = found->amount * found->percent;
    const double total = found->amount + amount;
    QList<Answer> result{money(total, u"Total with the tip"_s), money(amount, u"Tip"_s)};
    if (const int people = found->rest.toInt(); people > 1 && people <= kMostPeople) {
        result.prepend(money(total / people, peopleText(people)));
    }
    return result;
}

QList<Answer> discount(const QString& query) {
    static const QList<std::pair<QRegularExpression, bool>> patterns{
        {pattern(kPercent + u"\\s+(?:off|discount)\\s+(?:of\\s+|on\\s+)?"_s + kAmount), true},
        {pattern(u"discount\\s+(?:of\\s+)?"_s + kPercent + u"\\s+(?:on|of)\\s+"_s + kAmount), true},
        {pattern(kAmount + u"\\s*(?:-|minus|less|with)?\\s*"_s + kPercent +
                 u"\\s+(?:off|discount)"_s),
         false},
    };
    const auto found = firstOf(query, patterns);
    if (!found) {
        return {};
    }
    const double saved = found->amount * found->percent;
    return {money(found->amount - saved, u"Price after the discount"_s),
            money(saved, u"You save"_s)};
}

QList<Answer> tax(const QString& query) {
    static const QString name = u"(?:vat|tax|gst|sales\\s+tax)"_s;
    static const QList<std::pair<QRegularExpression, bool>> added{
        {pattern(kAmount + u"\\s*(?:\\+|plus|with|add|and)\\s*"_s + kPercent + u"\\s+"_s + name),
         false},
        {pattern(name + u"\\s+(?:of\\s+)?"_s + kPercent + u"\\s+(?:on|of|for)\\s+"_s + kAmount),
         true},
    };
    static const QList<std::pair<QRegularExpression, bool>> included{
        {pattern(kAmount +
                 u"\\s*(?:-|minus|incl\\.?|including|inc\\.?|without|excl\\.?|excluding|ex)\\s*"_s +
                 kPercent + u"\\s+"_s + name + u"(?:\\s+included)?"_s),
         false},
    };
    if (const auto found = firstOf(query, added)) {
        const double amount = found->amount * found->percent;
        return {money(found->amount + amount, u"Total with tax"_s), money(amount, u"Tax"_s)};
    }
    if (const auto found = firstOf(query, included)) {
        const double net = found->amount / (1 + found->percent);
        return {money(net, u"Before tax"_s), money(found->amount - net, u"Tax included"_s)};
    }
    return {};
}

QList<Answer> split(const QString& query) {
    static const QString people = u"(\\d{1,5})(?:\\s+(?:ways|people|persons|parts))?"_s;
    static const QRegularExpression first(
        pattern(u"split\\s+"_s + kAmount +
                u"\\s+(?:between|among|by|in|into|for|across|over)\\s+"_s + people));
    static const QRegularExpression second(pattern(
        kAmount + u"\\s+split\\s+(?:between\\s+|among\\s+|by\\s+|in\\s+|into\\s+)?"_s + people));
    QRegularExpressionMatch match = first.match(query);
    if (!match.hasMatch()) {
        match = second.match(query);
    }
    const int count = match.captured(2).toInt();
    if (!match.hasMatch() || count < 2 || count > kMostPeople) {
        return {};
    }
    return {money(amountOf(match.captured(1)) / count, peopleText(count))};
}

// "1000 at 5% for 10 years", "compound interest 1000 at 5% compounded monthly for 10 years".
QList<Answer> interest(const QString& query) {
    static const QRegularExpression regex(
        pattern(u"(?:compound\\s+interest\\s+(?:on\\s+|of\\s+)?)?"_s + kAmount + u"\\s+at\\s+"_s +
                kPercent +
                u"(?:\\s+(?:a\\s+year|per\\s+year|yearly|annually|annual|interest|p\\.?a\\.?))?"_s +
                u"(?:\\s+compounded\\s+(yearly|annually|monthly|quarterly|weekly|daily))?"_s +
                u"\\s+(?:for|over)\\s+(\\d+(?:\\.\\d+)?)\\s+years?"_s +
                u"(?:\\s+compounded\\s+(yearly|annually|monthly|quarterly|weekly|daily))?"_s));
    const auto match = regex.match(query);
    const double years = match.captured(4).toDouble();
    if (!match.hasMatch() || years <= 0 || years > kMostYears) {
        return {};
    }
    const QString often = (match.captured(3) + match.captured(5)).toLower();
    constexpr double kMonths = 12;
    constexpr double kQuarters = 4;
    constexpr double kWeeks = 52;
    constexpr double kDays = 365;
    double times = 1;
    if (often == u"monthly") {
        times = kMonths;
    } else if (often == u"quarterly") {
        times = kQuarters;
    } else if (often == u"weekly") {
        times = kWeeks;
    } else if (often == u"daily") {
        times = kDays;
    }
    const double start = amountOf(match.captured(1));
    const double rate = match.captured(2).toDouble() / kHundred;
    const double end = start * std::pow(1 + (rate / times), times * years);
    if (!std::isfinite(end)) {
        return {};
    }
    const QString how = often.isEmpty() ? u"yearly"_s : often;
    return {money(end, u"After %1 years, compounded %2"_s.arg(formatNumber(years), how)),
            money(end - start, u"Interest earned"_s)};
}

QString signedPercent(double value) {
    const double shown = std::round(value * kHundred) / kHundred;
    return (shown > 0 ? u"+"_s : QString()) + formatGrouped(shown) + u'%';
}

// "40 to 50 as %", "% change from 40 to 50", "20 is what % of 80", "what % of 80 is 20".
QList<Answer> percentages(const QString& query) {
    static const QString value = u"(-?\\d[\\d,]*(?:\\.\\d+)?)"_s;
    static const QString word = u"(?:%|percent|percentage)"_s;
    static const QRegularExpression change(pattern(
        word + u"\\s+(?:change|difference)\\s+(?:from\\s+)?"_s + value + u"\\s+to\\s+"_s + value));
    static const QRegularExpression changeAs(pattern(u"(?:from\\s+)?"_s + value + u"\\s+to\\s+"_s +
                                                     value + u"\\s+(?:as|in)\\s+"_s + word));
    static const QRegularExpression partOf(
        pattern(value + u"\\s+is\\s+what\\s+"_s + word + u"\\s+of\\s+"_s + value));
    static const QRegularExpression whatOf(
        pattern(u"what\\s+"_s + word + u"\\s+of\\s+"_s + value + u"\\s+is\\s+"_s + value));
    static const QRegularExpression ofAs(
        pattern(value + u"\\s+(?:of|out\\s+of)\\s+"_s + value + u"\\s+(?:as|in)\\s+"_s + word));
    for (const QRegularExpression* regex : {&change, &changeAs}) {
        if (const auto match = regex->match(query); match.hasMatch()) {
            const double from = amountOf(match.captured(1));
            const double to = amountOf(match.captured(2));
            if (from == 0) {
                return {};
            }
            return {
                {.text = signedPercent((to - from) / std::abs(from) * kHundred),
                 .detail = u"From %1 to %2"_s.arg(formatGrouped(from), formatGrouped(to)),
                 .copy = formatNumber(
                     std::round((to - from) / std::abs(from) * kHundred * kHundred) / kHundred)}};
        }
    }
    double part = 0;
    double whole = 0;
    if (const auto match = partOf.match(query); match.hasMatch()) {
        part = amountOf(match.captured(1));
        whole = amountOf(match.captured(2));
    } else if (const auto other = whatOf.match(query); other.hasMatch()) {
        whole = amountOf(other.captured(1));
        part = amountOf(other.captured(2));
    } else if (const auto third = ofAs.match(query); third.hasMatch()) {
        part = amountOf(third.captured(1));
        whole = amountOf(third.captured(2));
    } else {
        return {};
    }
    if (whole == 0) {
        return {};
    }
    const double share = std::round(part / whole * kHundred * kHundred) / kHundred;
    return {{.text = formatGrouped(share) + u'%',
             .detail = u"%1 of %2"_s.arg(formatGrouped(part), formatGrouped(whole)),
             .copy = formatNumber(share)}};
}

} // namespace

QList<Answer> moneyAnswers(const QString& query) {
    const QString text = query.simplified();
    for (QList<Answer> found :
         {tip(text), discount(text), tax(text), split(text), interest(text), percentages(text)}) {
        if (!found.isEmpty()) {
            return found;
        }
    }
    return {};
}

} // namespace daylayer::core
