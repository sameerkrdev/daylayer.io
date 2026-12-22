// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/extensions/field_reader.h"

#include "core/ai/tools/tool.h"

#include <QJsonDocument>
#include <QJsonParseError>

#include <algorithm>
#include <cmath>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

QString typeName(QJsonValue::Type type) {
    switch (type) {
    case QJsonValue::Bool:
        return u"true or false"_s;
    case QJsonValue::Double:
        return u"a number"_s;
    case QJsonValue::String:
        return u"a text"_s;
    case QJsonValue::Array:
        return u"a list"_s;
    case QJsonValue::Object:
        return u"an object"_s;
    default:
        return u"something else"_s;
    }
}

// As visibleText(), but the two joiners stay: many scripts and emoji are written with them.
QString shown(const QString& text) {
    const auto isJoiner = [](QChar c) { return c == QChar(0x200C) || c == QChar(0x200D); };
    QString result;
    qsizetype start = 0;
    for (qsizetype i = 0; i <= text.size(); ++i) {
        if (i == text.size() || isJoiner(text.at(i))) {
            result += visibleText(text.sliced(start, i - start));
            if (i < text.size()) {
                result += text.at(i);
            }
            start = i + 1;
        }
    }
    return result;
}

} // namespace

FieldReader::FieldReader(QJsonObject object, QString where, QString& problem)
    : m_object(std::move(object)), m_where(std::move(where)), m_problem(problem) {}

QString FieldReader::placeOf(QLatin1StringView name, qsizetype index) const {
    QString place = m_where.isEmpty() ? QString(name) : m_where + u'.' + name;
    if (index >= 0) {
        place += u'[' + QString::number(index) + u']';
    }
    return place;
}

void FieldReader::fail(const QString& what) {
    if (m_problem.isEmpty()) {
        m_problem = m_where.isEmpty() ? what : m_where + u' ' + what;
    }
}

void FieldReader::failField(QLatin1StringView name, const QString& what) {
    if (m_problem.isEmpty()) {
        m_problem = placeOf(name) + u' ' + what;
    }
}

QJsonValue FieldReader::take(QLatin1StringView name, QJsonValue::Type type, Need need) {
    m_known.append(name);
    QJsonValue value = m_object.value(name);
    if (value.isUndefined()) {
        if (need == Need::Required) {
            failField(name, u"is missing"_s);
        }
        return {};
    }
    if (value.type() != type) {
        failField(name, u"must be "_s + typeName(type));
        return {};
    }
    return value;
}

QString FieldReader::raw(QLatin1StringView name, qsizetype longest, Need need) {
    QString text = take(name, QJsonValue::String, need).toString();
    if (text.size() > longest) {
        failField(name, u"is longer than %1 characters"_s.arg(longest));
        return {};
    }
    if (text.contains(QChar::Null)) {
        failField(name, u"holds a character that no text has"_s);
        return {};
    }
    if (need == Need::Required && text.isEmpty()) {
        failField(name, u"is empty"_s);
    }
    return text;
}

QString FieldReader::line(QLatin1StringView name, qsizetype longest, Need need) {
    QString line = shown(raw(name, longest, need).simplified());
    if (need == Need::Required && line.isEmpty()) {
        failField(name, u"is empty"_s);
    }
    return line;
}

QString FieldReader::text(QLatin1StringView name, qsizetype longest, Need need) {
    return shown(raw(name, longest, need).remove(u'\r'));
}

bool FieldReader::flag(QLatin1StringView name) {
    return take(name, QJsonValue::Bool, Need::Optional).toBool();
}

int FieldReader::number(QLatin1StringView name, int least, int most) {
    const double value = take(name, QJsonValue::Double, Need::Required).toDouble(least);
    if (value < least || value > most || std::floor(value) != value) {
        failField(name, u"must be a whole number from %1 to %2"_s.arg(least).arg(most));
        return least;
    }
    return static_cast<int>(value);
}

qsizetype FieldReader::oneOf(QLatin1StringView name, std::span<const QLatin1StringView> words) {
    if (!has(name)) {
        m_known.append(name);
        return 0;
    }
    const QString word = take(name, QJsonValue::String, Need::Optional).toString();
    const auto found =
        std::ranges::find_if(words, [&word](QLatin1StringView one) { return word == one; });
    if (found == words.end()) {
        QStringList all;
        for (const QLatin1StringView one : words) {
            if (!one.isEmpty()) { // It stands for "not given".
                all.append(one);
            }
        }
        failField(name, u"must be one of: "_s + all.join(u", "_s));
        return 0;
    }
    return found - words.begin();
}

QJsonObject FieldReader::object(QLatin1StringView name) {
    return take(name, QJsonValue::Object, Need::Optional).toObject();
}

QJsonArray FieldReader::array(QLatin1StringView name, qsizetype most) {
    QJsonArray list = take(name, QJsonValue::Array, Need::Optional).toArray();
    if (list.size() > most) {
        failField(name, u"has more than %1 entries"_s.arg(most));
        return {};
    }
    return list;
}

QStringList FieldReader::texts(QLatin1StringView name, qsizetype most, qsizetype longest) {
    QStringList result;
    const QJsonArray list = array(name, most);
    for (const QJsonValueConstRef value : list) {
        const QString text = value.toString();
        if (!value.isString() || text.isEmpty() || text.size() > longest ||
            text.contains(QChar::Null)) {
            failField(name, u"must hold texts of 1 to %1 characters"_s.arg(longest));
            return {};
        }
        result.append(text);
    }
    return result;
}

void FieldReader::finish() {
    const QStringList names = m_object.keys();
    for (const QString& name : names) {
        if (!m_known.contains(name)) {
            constexpr qsizetype kShown = 40;
            fail(u"has a field that is not known: "_s + visibleText(name.left(kShown)));
            return;
        }
    }
}

int jsonDepth(QByteArrayView json) {
    int depth = 0;
    int deepest = 0;
    bool inText = false;
    bool escaped = false;
    for (const char c : json) {
        if (inText) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                inText = false;
            }
        } else if (c == '"') {
            inText = true;
        } else if (c == '{' || c == '[') {
            deepest = std::max(deepest, ++depth);
        } else if (c == '}' || c == ']') {
            --depth;
        }
    }
    return deepest;
}

std::optional<QJsonObject> readObject(const QByteArray& json, qsizetype most, QString& problem) {
    if (json.size() > most) {
        problem = u"larger than %1 bytes"_s.arg(most);
        return std::nullopt;
    }
    if (jsonDepth(json) > kDeepestJson) {
        problem = u"lists and objects nested too deeply"_s;
        return std::nullopt;
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError) {
        problem = u"not JSON: %1 at byte %2"_s.arg(error.errorString()).arg(error.offset);
        return std::nullopt;
    }
    if (!document.isObject()) {
        problem = u"not a JSON object"_s;
        return std::nullopt;
    }
    return document.object();
}

} // namespace daylayer::core
