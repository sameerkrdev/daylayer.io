// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ai/tools/built_in_tools.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <functional>
#include <utility>

// What Daylayer's own tools are put together from; only for app/ai/tools/.
namespace daylayer::app::parts {

using namespace Qt::StringLiterals;

// {name: description} as a JSON schema of texts; a "?" at the end of a name makes it optional.
inline QJsonObject texts(const QList<std::pair<QString, QString>>& fields) {
    QJsonObject properties;
    QJsonArray required;
    for (const auto& [field, description] : fields) {
        const bool optional = field.endsWith(u'?');
        const QString name = optional ? field.chopped(1) : field;
        properties.insert(name,
                          QJsonObject{{u"type"_s, u"string"_s}, {u"description"_s, description}});
        if (!optional) {
            required.append(name);
        }
    }
    return {{u"type"_s, u"object"_s}, {u"properties"_s, properties}, {u"required"_s, required}};
}

// The same with one text that has to be one of `choices`.
inline QJsonObject oneOf(QJsonObject schema, const QString& field, const QStringList& choices) {
    QJsonObject properties = schema.value(u"properties"_s).toObject();
    QJsonObject entry = properties.value(field).toObject();
    entry.insert(u"enum"_s, QJsonArray::fromStringList(choices));
    properties.insert(field, entry);
    schema.insert(u"properties"_s, properties);
    return schema;
}

inline QString textOf(const QJsonObject& arguments, const QString& name) {
    const QJsonValue value = arguments.value(name);
    return (value.isString() ? value.toString() : value.toVariant().toString()).trimmed();
}

inline PreparedCall problem(const QString& text) {
    return {.problem = text, .effect = {}, .run = {}};
}

// A call whose answer is there at once.
inline PreparedCall now(const QString& effect, const std::function<QString()>& answer) {
    return {.problem = {}, .effect = effect, .run = [answer](const PreparedCall::Done& done) {
                const QString text = answer();
                done(text.isEmpty() ? u"Nothing was found."_s : text, true);
            }};
}

// A change that gives a problem, or nothing when it worked.
inline PreparedCall change(const QString& effect, const std::function<QString()>& run) {
    return {.problem = {}, .effect = effect, .run = [run](const PreparedCall::Done& done) {
                const QString failed = run();
                done(failed.isEmpty() ? u"Done."_s : failed, failed.isEmpty());
            }};
}

inline bool fits(const QString& text, const QString& words) {
    const QStringList all = words.split(u' ', Qt::SkipEmptyParts);
    return std::ranges::all_of(
        all, [&text](const QString& word) { return text.contains(word, Qt::CaseInsensitive); });
}

inline QString timeText(const QDateTime& time) {
    return time.toString(u"ddd yyyy-MM-dd HH:mm"_s);
}

} // namespace daylayer::app::parts
