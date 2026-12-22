// SPDX-License-Identifier: GPL-3.0-or-later
// What to translate, and into which language. The translating itself is done elsewhere, and only
// when the user asks for it.
#include "core/answers/answers.h"

#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>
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

constexpr qsizetype kMostBytes = 500; // What MyMemory takes at once without a key.

// Languages that a script gives away. Cyrillic and Arabic are shared; the first is the likeliest.
QString languageOfScript(QChar::Script script) {
    // NOLINTBEGIN(modernize-use-designated-initializers): a table.
    static constexpr auto kScripts = std::to_array<std::pair<QChar::Script, const char16_t*>>({
        {QChar::Script_Hiragana, u"ja"},
        {QChar::Script_Katakana, u"ja"},
        {QChar::Script_Hangul, u"ko"},
        {QChar::Script_Han, u"zh-CN"},
        {QChar::Script_Devanagari, u"hi"},
        {QChar::Script_Bengali, u"bn"},
        {QChar::Script_Tamil, u"ta"},
        {QChar::Script_Telugu, u"te"},
        {QChar::Script_Arabic, u"ar"},
        {QChar::Script_Hebrew, u"he"},
        {QChar::Script_Greek, u"el"},
        {QChar::Script_Thai, u"th"},
        {QChar::Script_Cyrillic, u"ru"},
    });
    // NOLINTEND(modernize-use-designated-initializers)
    for (const auto& [known, code] : kScripts) {
        if (known == script) {
            return QString::fromUtf16(code);
        }
    }
    return {};
}

} // namespace

QString guessLanguage(const QString& text) {
    QHash<QString, int> letters;
    int latin = 0;
    for (const QChar c : text) {
        if (c.isLetter()) {
            const QString code = languageOfScript(c.script());
            ++(code.isEmpty() ? latin : letters[code]);
        }
    }
    // Kana among the characters means Japanese, whatever else there is.
    if (letters.contains(u"ja"_s)) {
        return u"ja"_s;
    }
    QString best;
    int most = latin;
    for (auto it = letters.cbegin(); it != letters.cend(); ++it) {
        if (it.value() > most) {
            most = it.value();
            best = it.key();
        }
    }
    if (best == u"ru" && text.contains(QRegularExpression(u"[іїєґІЇЄҐ]"_s))) {
        return u"uk"_s;
    }
    if (!best.isEmpty()) {
        return best;
    }
    // Words that are common in one of these languages and rare in the others.
    static constexpr auto kWords = std::to_array<std::pair<const char16_t*, const char16_t*>>({
        {u"en", u" the and is are you of to with this that have for what how not it was "},
        {u"de", u" der die das und ist nicht ich ein eine mit für auf wie sie wir zu "},
        {u"fr", u" le les des et est pas je une vous nous pour dans avec que qui du "},
        {u"es", u" el los las y es está no una por con para que del cómo qué muy "},
        {u"it", u" il gli di che non è una per con sono come della questo ciao "},
        {u"pt", u" o os as e não uma por com para que do da você está são muito "},
        {u"nl", u" de het een en is niet ik van dat met voor je zijn wat hoe "},
        {u"pl", u" i nie jest się na do to że w z jak co dla tak "},
        {u"sv", u" och att det är inte jag en ett som på för med har vad "},
        {u"tr", u" ve bir bu için değil ne ile çok ben nasıl var "},
    });
    static const QRegularExpression notWord(u"[^\\p{L}]+"_s);
    const QStringList words = text.toLower().split(notWord, Qt::SkipEmptyParts);
    qsizetype score = 0;
    for (const auto& [code, common] : kWords) {
        const QStringView all(common);
        const qsizetype found = std::ranges::count_if(
            words, [&all](const QString& word) { return all.contains(u' ' + word + u' '); });
        if (found > score) {
            score = found;
            best = QString::fromUtf16(code);
        }
    }
    return best;
}

QStringList translationParts(const QString& text) {
    constexpr qsizetype kMostParts = 10; // MyMemory takes 5000 characters a day without a key.
    QStringList result;
    // The latest of these in reach is where a piece ends.
    static const QList<QRegularExpression> ends{QRegularExpression(u"\\n+"_s),
                                                QRegularExpression(u"[.!?。！？]+\\s*"_s),
                                                QRegularExpression(u"\\s+"_s)};
    qsizetype start = 0;
    while (start < text.size()) {
        if (result.size() == kMostParts) {
            return {};
        }
        qsizetype length = text.size() - start;
        while (QStringView(text).sliced(start, length).toUtf8().size() > kMostBytes) {
            length -= std::max<qsizetype>(1, length / 20);
        }
        if (start + length < text.size()) {
            const QString reach = text.sliced(start, length);
            for (const QRegularExpression& end : ends) {
                QRegularExpressionMatch match;
                if (reach.lastIndexOf(end, -1, &match) > 0) {
                    length = match.capturedEnd();
                    break;
                }
            }
            if (text.at(start + length - 1).isHighSurrogate()) {
                --length;
            }
        }
        result.append(text.sliced(start, length));
        start += length;
    }
    return result;
}

QUrl translationUrl(const QString& text, const QString& from, const QString& to) {
    QUrl url(u"https://api.mymemory.translated.net/get"_s);
    // Encoded by hand: QUrlQuery leaves "+" as it is, which servers read as a space.
    url.setQuery(u"q="_s + QString::fromLatin1(QUrl::toPercentEncoding(text)) + u"&langpair="_s +
                     QString::fromLatin1(QUrl::toPercentEncoding(from + u'|' + to)),
                 QUrl::StrictMode);
    return url;
}

Translated translationIn(const QByteArray& reply) {
    constexpr int kOk = 200;
    const QJsonObject all = QJsonDocument::fromJson(reply).object();
    // shortcut: MyMemory may send HTML entities such as &#39; as they are; decode them if users
    // see them.
    const QString text =
        all.value(u"responseData"_s).toObject().value(u"translatedText"_s).toString();
    // A number, or, for some problems, a text.
    if (all.value(u"responseStatus"_s).toVariant().toInt() != kOk || text.isEmpty()) {
        return {.text = {}, .problem = all.value(u"responseDetails"_s).toString()};
    }
    return {.text = text, .problem = {}};
}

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
