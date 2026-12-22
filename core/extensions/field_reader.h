// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>
#include <span>

namespace daylayer::core {

// Reads JSON that an extension or the store's list wrote (ADR 0033). Everything that is missing, of
// another type, too long or not known at all is a problem; the first one is kept.
class FieldReader {
public:
    enum class Need : std::uint8_t { Optional, Required };

    // `where` names the object in a problem, such as "commands[0]".
    FieldReader(QJsonObject object, QString where, QString& problem);

    [[nodiscard]] bool has(QLatin1StringView name) const { return m_object.contains(name); }
    // One line to show: blanks are joined, and hidden characters are made visible.
    [[nodiscard]] QString line(QLatin1StringView name, qsizetype longest,
                               Need need = Need::Optional);
    // The same with its line breaks.
    [[nodiscard]] QString text(QLatin1StringView name, qsizetype longest,
                               Need need = Need::Optional);
    // As it is, for what is not shown: an id, a text to copy, a value.
    [[nodiscard]] QString raw(QLatin1StringView name, qsizetype longest,
                              Need need = Need::Optional);
    [[nodiscard]] bool flag(QLatin1StringView name);
    [[nodiscard]] int number(QLatin1StringView name, int least, int most);
    // One of `words`, by its place; the first one when it is missing.
    [[nodiscard]] qsizetype oneOf(QLatin1StringView name, std::span<const QLatin1StringView> words);
    [[nodiscard]] QJsonObject object(QLatin1StringView name);
    [[nodiscard]] QJsonArray array(QLatin1StringView name, qsizetype most);
    // An array of texts as they are.
    [[nodiscard]] QStringList texts(QLatin1StringView name, qsizetype most, qsizetype longest);

    // Every field that was not asked for is a problem. Call it last.
    void finish();
    void fail(const QString& what);
    void failField(QLatin1StringView name, const QString& what);
    // "commands[0]", for a reader of its parts.
    [[nodiscard]] QString placeOf(QLatin1StringView name, qsizetype index = -1) const;

private:
    [[nodiscard]] QJsonValue take(QLatin1StringView name, QJsonValue::Type type, Need need);

    QJsonObject m_object;
    QString m_where;
    // The caller's, who reads it after this reader is gone.
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-const-or-ref-data-members)
    QString& m_problem;
    QStringList m_known;
};

// The JSON object in `json`, or nothing with a problem: not JSON, not an object, larger than `most`
// or nested deeper than `kDeepestJson`.
inline constexpr int kDeepestJson = 12;
[[nodiscard]] std::optional<QJsonObject> readObject(const QByteArray& json, qsizetype most,
                                                    QString& problem);
// How deep lists and objects are nested, without parsing.
[[nodiscard]] int jsonDepth(QByteArrayView json);

} // namespace daylayer::core
