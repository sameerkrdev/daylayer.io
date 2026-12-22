// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/calculator.h"

#include <QHash>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <numeric>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr int kMaxDepth = 64;
constexpr qsizetype kMaxLength = 256;
constexpr double kMaxFactorial = 170;
constexpr double kDegree = std::numbers::pi / 180.0;
constexpr double kNoValue = std::numeric_limits<double>::quiet_NaN();

using Function = double (*)(double);

const QHash<QString, Function>& functions() {
    static const QHash<QString, Function> table{
        {u"sqrt"_s, [](double x) { return std::sqrt(x); }},
        {u"cbrt"_s, [](double x) { return std::cbrt(x); }},
        {u"sin"_s, [](double x) { return std::sin(x); }},
        {u"cos"_s, [](double x) { return std::cos(x); }},
        {u"tan"_s, [](double x) { return std::tan(x); }},
        {u"asin"_s, [](double x) { return std::asin(x); }},
        {u"acos"_s, [](double x) { return std::acos(x); }},
        {u"atan"_s, [](double x) { return std::atan(x); }},
        {u"ln"_s, [](double x) { return std::log(x); }},
        {u"log"_s, [](double x) { return std::log10(x); }},
        {u"log2"_s, [](double x) { return std::log2(x); }},
        {u"exp"_s, [](double x) { return std::exp(x); }},
        {u"abs"_s, [](double x) { return std::abs(x); }},
        {u"round"_s, [](double x) { return std::round(x); }},
        {u"floor"_s, [](double x) { return std::floor(x); }},
        {u"ceil"_s, [](double x) { return std::ceil(x); }},
        {u"cot"_s, [](double x) { return 1 / std::tan(x); }},
        {u"sec"_s, [](double x) { return 1 / std::cos(x); }},
        {u"csc"_s, [](double x) { return 1 / std::sin(x); }},
        {u"sinh"_s, [](double x) { return std::sinh(x); }},
        {u"cosh"_s, [](double x) { return std::cosh(x); }},
        {u"tanh"_s, [](double x) { return std::tanh(x); }},
        {u"asinh"_s, [](double x) { return std::asinh(x); }},
        {u"acosh"_s, [](double x) { return std::acosh(x); }},
        {u"atanh"_s, [](double x) { return std::atanh(x); }},
    };
    return table;
}

// Functions of a list: "max(3, 8, 2)".
using ListFunction = double (*)(const QList<double>&);

double gcdOf(double a, double b) {
    a = std::abs(a);
    b = std::abs(b);
    while (b > 0) {
        a = std::fmod(a, b);
        std::swap(a, b);
    }
    return a;
}

const QHash<QString, ListFunction>& listFunctions() {
    static const QHash<QString, ListFunction> table{
        {u"min"_s, [](const QList<double>& v) { return *std::ranges::min_element(v); }},
        {u"max"_s, [](const QList<double>& v) { return *std::ranges::max_element(v); }},
        {u"sum"_s,
         [](const QList<double>& v) { return std::accumulate(v.cbegin(), v.cend(), 0.0); }},
        {u"avg"_s,
         [](const QList<double>& v) {
             return std::accumulate(v.cbegin(), v.cend(), 0.0) / static_cast<double>(v.size());
         }},
        {u"gcd"_s,
         [](const QList<double>& v) {
             double result = 0;
             for (const double x : v) {
                 if (x != std::floor(x)) {
                     return kNoValue;
                 }
                 result = gcdOf(result, x);
             }
             return result;
         }},
        {u"lcm"_s,
         [](const QList<double>& v) {
             double result = 1;
             for (const double x : v) {
                 if (x != std::floor(x) || x == 0) {
                     return kNoValue;
                 }
                 result = std::abs(result * x) / gcdOf(result, x);
             }
             return result;
         }},
    };
    return table;
}

const QHash<QString, double>& constants() {
    static const QHash<QString, double> table{{u"pi"_s, std::numbers::pi},
                                              {u"tau"_s, 2 * std::numbers::pi},
                                              {u"phi"_s, std::numbers::phi},
                                              {u"e"_s, std::numbers::e}};
    return table;
}

double factorial(double value) {
    if (value < 0 || value > kMaxFactorial || value != std::floor(value)) {
        return kNoValue;
    }
    return std::round(std::tgamma(value + 1));
}

// A value; `percent` when it was written as a lone percentage, which + and - read as a share of
// their left side.
struct Value {
    double number = 0;
    bool percent = false;
};

// Recursive descent: sum, product, unary, power, postfix, primary.
// NOLINTBEGIN(misc-no-recursion): expressions nest; kMaxDepth bounds it.
class Parser {
public:
    explicit Parser(QString text) : m_text(std::move(text)) {}

    std::optional<double> run() {
        const double value = sum();
        skipSpaces();
        if (m_failed || m_pos != m_text.size() || !std::isfinite(value)) {
            return std::nullopt;
        }
        return value;
    }

private:
    double sum() {
        double left = product().number;
        while (!m_failed) {
            const bool plus = accept(u'+');
            if (!plus && !accept(u'-')) {
                break;
            }
            const Value right = product();
            const double amount = right.percent ? left * right.number : right.number;
            left = plus ? left + amount : left - amount;
        }
        return left;
    }

    Value product() {
        Value left = unary();
        while (!m_failed) {
            if (accept(u'/')) {
                left = {.number = left.number / unary().number};
            } else if (acceptWord(u"mod"_s)) {
                left = {.number = std::fmod(left.number, unary().number)};
            } else if (accept(u'*') || acceptWord(u"of"_s) || peek() == u'(' || peek().isLetter()) {
                left = {.number =
                            left.number * unary().number}; // Also "20% of 80", "2 pi", "2(3)".
            } else {
                break;
            }
        }
        return left;
    }

    Value unary() {
        if (++m_depth > kMaxDepth) {
            m_failed = true;
            return {};
        }
        Value value;
        if (accept(u'-')) {
            value = unary();
            value.number = -value.number;
        } else if (accept(u'+')) {
            value = unary();
        } else {
            value = power();
        }
        --m_depth;
        return value;
    }

    Value power() {
        const Value base = postfix();
        if (!m_failed && accept(u'^')) {
            return {.number = std::pow(base.number, unary().number)};
        }
        return base;
    }

    Value postfix() {
        Value value{.number = primary()};
        while (!m_failed) {
            if (accept(u'!')) {
                value = {.number = factorial(value.number)};
            } else if (accept(u'%')) {
                // "10 % 3" is a remainder; "10%", "10% of 3" and "10% + 3" are percentages.
                if (peek().isDigit() || peek() == u'(') {
                    value = {.number = std::fmod(value.number, unary().number)};
                } else {
                    value = {.number = value.number / 100, .percent = true};
                }
            } else if (accept(u'°') || acceptWord(u"deg"_s)) {
                value = {.number = value.number * kDegree};
            } else {
                break;
            }
        }
        return value;
    }

    double primary() {
        if (accept(u'(')) {
            const double value = sum();
            m_failed = m_failed || !accept(u')');
            return value;
        }
        if (accept(u'√')) {
            return std::sqrt(unary().number);
        }
        const QChar next = peek();
        if (next.isDigit() || next == u'.') {
            return number();
        }
        return named();
    }

    double named() {
        const QString word = peekWord();
        if (const auto it = constants().constFind(word); it != constants().cend()) {
            m_pos += word.size();
            return *it;
        }
        if (const auto list = listFunctions().constFind(word); list != listFunctions().cend()) {
            m_pos += word.size();
            return listValue(*list);
        }
        const auto it = functions().constFind(word);
        if (it == functions().cend()) {
            m_failed = true;
            return 0;
        }
        m_pos += word.size();
        if (accept(u'(')) {
            const double argument = sum();
            m_failed = m_failed || !accept(u')');
            return (*it)(argument);
        }
        return (*it)(unary().number);
    }

    // "(3, 8, 2)" after a list function's name; inside, a comma parts the numbers.
    double listValue(ListFunction function) {
        if (!accept(u'(')) {
            m_failed = true;
            return 0;
        }
        ++m_inList;
        QList<double> values{sum()};
        while (!m_failed && accept(u',')) {
            values.append(sum());
        }
        --m_inList;
        m_failed = m_failed || !accept(u')');
        return m_failed ? 0 : function(values);
    }

    double number() {
        static const QRegularExpression pattern(
            u"0x[0-9a-f]+|0b[01]+|[0-9][0-9,]*(?:\\.[0-9]+)?(?:e[+-]?[0-9]+)?|\\.[0-9]+"_s);
        static const QRegularExpression inList(
            u"0x[0-9a-f]+|0b[01]+|[0-9]+(?:\\.[0-9]+)?(?:e[+-]?[0-9]+)?|\\.[0-9]+"_s);
        const auto match = (m_inList > 0 ? inList : pattern)
                               .match(m_text, m_pos, QRegularExpression::NormalMatch,
                                      QRegularExpression::AnchorAtOffsetMatchOption);
        bool ok = match.hasMatch();
        QString digits = match.captured();
        m_pos += digits.size();
        double value = 0;
        if (digits.startsWith(u"0x") || digits.startsWith(u"0b")) {
            value = static_cast<double>(
                digits.sliced(2).toULongLong(&ok, digits.at(1) == u'x' ? 16 : 2));
        } else {
            value = digits.remove(u',').toDouble(&ok);
        }
        m_failed = m_failed || !ok;
        return value;
    }

    void skipSpaces() {
        while (m_pos < m_text.size() && m_text.at(m_pos).isSpace()) {
            ++m_pos;
        }
    }

    QChar peek() {
        skipSpaces();
        return m_pos < m_text.size() ? m_text.at(m_pos) : QChar();
    }

    bool accept(QChar c) {
        if (peek() != c) {
            return false;
        }
        ++m_pos;
        return true;
    }

    QString peekWord() {
        skipSpaces();
        qsizetype end = m_pos;
        while (end < m_text.size() && m_text.at(end).isLetter()) {
            ++end;
        }
        // "log2" is the one name with a digit.
        if (m_text.sliced(m_pos, end - m_pos) == u"log" && end < m_text.size() &&
            m_text.at(end) == u'2') {
            ++end;
        }
        return m_text.sliced(m_pos, end - m_pos);
    }

    bool acceptWord(const QString& word) {
        if (peekWord() != word) {
            return false;
        }
        m_pos += word.size();
        return true;
    }

    QString m_text;
    qsizetype m_pos = 0;
    int m_depth = 0;
    int m_inList = 0; // Inside a list function's parentheses.
    bool m_failed = false;
};
// NOLINTEND(misc-no-recursion)

} // namespace

std::optional<double> calculate(const QString& expression) {
    if (expression.size() > kMaxLength) {
        return std::nullopt;
    }
    static const QRegularExpression roots(u"\\b(square|cube)\\s+root\\s+of\\b"_s);
    static const QRegularExpression average(u"\\b(?:average|mean)\\b"_s);
    QString text = expression.toLower();
    text.replace(roots, u"\\1root"_s).replace(u"squareroot"_s, u"sqrt"_s);
    text.replace(u"cuberoot"_s, u"cbrt"_s).replace(average, u"avg"_s);
    text.replace(u'×', u'*').replace(u'÷', u'/').replace(u'−', u'-').replace(u"**"_s, u"^"_s);
    return Parser(text).run();
}

bool looksLikeCalculation(const QString& text) {
    static const QRegularExpression date(u"^\\s*\\d{4}-\\d{1,2}-\\d{1,2}\\s*$"_s);
    static const QRegularExpression operation(u"[-+*/^%!(√×÷−°]|[a-z]"_s,
                                              QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression operand(u"[0-9]|\\bpi\\b"_s,
                                            QRegularExpression::CaseInsensitiveOption);
    return text.trimmed().compare(u"pi"_s, Qt::CaseInsensitive) != 0 &&
           operation.match(text).hasMatch() && operand.match(text).hasMatch() &&
           !date.match(text).hasMatch();
}

QString formatNumber(double value) {
    const double size = std::abs(value);
    if (size != 0 && (size >= 1e15 || size < 1e-9)) {
        return QString::number(value, 'g', 10);
    }
    QString text = QString::number(value, 'f', 10);
    while (text.endsWith(u'0')) {
        text.chop(1);
    }
    if (text.endsWith(u'.')) {
        text.chop(1);
    }
    return text == u"-0" ? u"0"_s : text;
}

QString formatGrouped(double value) {
    QString text = formatNumber(value);
    if (text.contains(u'e')) {
        return text;
    }
    const qsizetype point = text.indexOf(u'.');
    const qsizetype first = text.startsWith(u'-') ? 1 : 0;
    for (qsizetype at = (point < 0 ? text.size() : point) - 3; at > first; at -= 3) {
        text.insert(at, u',');
    }
    return text;
}

} // namespace daylayer::core
