// SPDX-License-Identifier: GPL-3.0-or-later
// What to translate, and into which language. The translating itself is done elsewhere, and only
// when the user asks for it.
#include "core/answers/answers.h"

#include <QRegularExpression>

#include <array>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

// ISO 639-1 codes (with a region where translators want one) and English names.
constexpr auto kLanguages = std::to_array<std::pair<const char16_t*, const char16_t*>>({
    {u"en", u"English"},  {u"de", u"German"},     {u"fr", u"French"},    {u"es", u"Spanish"},
    {u"it", u"Italian"},  {u"pt", u"Portuguese"}, {u"nl", u"Dutch"},     {u"pl", u"Polish"},
    {u"ru", u"Russian"},  {u"uk", u"Ukrainian"},  {u"ja", u"Japanese"},  {u"zh-CN", u"Chinese"},
    {u"ko", u"Korean"},   {u"hi", u"Hindi"},      {u"ar", u"Arabic"},    {u"tr", u"Turkish"},
    {u"sv", u"Swedish"},  {u"no", u"Norwegian"},  {u"da", u"Danish"},    {u"fi", u"Finnish"},
    {u"el", u"Greek"},    {u"cs", u"Czech"},      {u"hu", u"Hungarian"}, {u"ro", u"Romanian"},
    {u"he", u"Hebrew"},   {u"id", u"Indonesian"}, {u"th", u"Thai"},      {u"vi", u"Vietnamese"},
    {u"bn", u"Bengali"},  {u"ta", u"Tamil"},      {u"ur", u"Urdu"},      {u"fa", u"Persian"},
    {u"ms", u"Malay"},    {u"te", u"Telugu"},     {u"mr", u"Marathi"},   {u"bg", u"Bulgarian"},
    {u"hr", u"Croatian"}, {u"sk", u"Slovak"},     {u"ca", u"Catalan"},
});

// The code for a language's name, or (with `codes`) for its code: "german" and "de" give "de".
QString codeOf(const QString& word, bool codes) {
    for (const auto& [code, name] : kLanguages) {
        if (word.compare(QStringView(name), Qt::CaseInsensitive) == 0 ||
            (codes && word.compare(QStringView(code), Qt::CaseInsensitive) == 0)) {
            return QString::fromUtf16(code);
        }
    }
    if (word.compare(u"chinese"_s, Qt::CaseInsensitive) == 0 ||
        word.compare(u"mandarin"_s, Qt::CaseInsensitive) == 0 ||
        (codes && word.compare(u"zh"_s, Qt::CaseInsensitive) == 0)) {
        return u"zh-CN"_s;
    }
    return {};
}

} // namespace

QString languageName(const QString& code) {
    for (const auto& [known, name] : kLanguages) {
        if (code.compare(QStringView(known), Qt::CaseInsensitive) == 0) {
            return QString::fromUtf16(name);
        }
    }
    return {};
}

QStringList languageCodes() {
    QStringList result;
    for (const auto& language : kLanguages) {
        result.append(QString::fromUtf16(language.first));
    }
    return result;
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one case per phrase.
std::optional<Translation> translationAsked(const QString& query, const QString& from,
                                            const QString& to) {
    static const auto options = QRegularExpression::CaseInsensitiveOption;
    static const QRegularExpression command(u"^(?:translate|tr)\\s+(.+)$"_s, options);
    static const QRegularExpression fromTo(
        u"^(.+?)\\s+from\\s+([\\p{L}-]+)\\s+(?:to|into|in)\\s+([\\p{L}-]+)$"_s, options);
    static const QRegularExpression into(u"^(.+?)\\s+(?:to|into|in)\\s+([\\p{L}-]+)$"_s, options);
    static const QRegularExpression inName(u"^(.+?)\\s+in\\s+(\\p{L}+)$"_s, options);
    static const QRegularExpression fromOnly(u"^(.+?)\\s+from\\s+([\\p{L}-]+)$"_s, options);
    static const QRegularExpression letter(u"\\p{L}"_s);
    const QString text = query.simplified();
    Translation result;
    if (const auto match = command.match(text); match.hasMatch()) {
        result.text = match.captured(1);
        if (const auto both = fromTo.match(result.text);
            both.hasMatch() && !codeOf(both.captured(2), true).isEmpty() &&
            !codeOf(both.captured(3), true).isEmpty()) {
            result = {.text = both.captured(1),
                      .from = codeOf(both.captured(2), true),
                      .to = codeOf(both.captured(3), true)};
        } else if (const auto target = into.match(result.text);
                   target.hasMatch() && !codeOf(target.captured(2), true).isEmpty()) {
            result = {
                .text = target.captured(1), .from = {}, .to = codeOf(target.captured(2), true)};
        } else if (const auto source = fromOnly.match(result.text);
                   source.hasMatch() && !codeOf(source.captured(2), true).isEmpty()) {
            result = {
                .text = source.captured(1), .from = codeOf(source.captured(2), true), .to = {}};
        }
    } else if (const auto target = inName.match(text);
               target.hasMatch() && !codeOf(target.captured(2), false).isEmpty()) {
        // "hello in german": only with a language's name, never a code ("5 in in cm").
        result = {.text = target.captured(1), .from = {}, .to = codeOf(target.captured(2), false)};
    } else {
        return std::nullopt;
    }
    constexpr qsizetype kMostBytes = 500; // What MyMemory takes without a key.
    if (!letter.match(result.text).hasMatch() || result.text.toUtf8().size() > kMostBytes) {
        return std::nullopt;
    }
    if (result.from.isEmpty()) {
        result.from = from;
        if (result.from == result.to) {
            result.from = result.to == from ? to : from;
        }
    }
    if (result.to.isEmpty()) {
        result.to = to;
        if (result.to == result.from) {
            result.to = result.from == to ? from : to;
        }
    }
    if (result.from == result.to) {
        return std::nullopt;
    }
    return result;
}

} // namespace daylayer::core
