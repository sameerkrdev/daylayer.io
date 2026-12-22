// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/vision/picture_text.h"

#include <QLocale>
#include <QRegularExpression>
#include <QXmlStreamReader>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

QStringList textArguments(const QStringList& languages, PageLayout layout) {
    return {u"stdin"_s,           u"stdout"_s, u"-l"_s,
            languages.join(u'+'), u"--psm"_s,  layout == PageLayout::Automatic ? u"3"_s : u"6"_s};
}

QStringList installedLanguages(const QString& listed) {
    static const QRegularExpression code(u"^[a-z]{3}(_[A-Za-z]+)*$"_s);
    QStringList result;
    for (const QString& line : listed.split(u'\n')) {
        const QString name = line.trimmed();
        // "osd" finds how a page is turned, "equ" finds sums.
        if (code.match(name).hasMatch() && name != u"osd" && name != u"equ") {
            result.append(name);
        }
    }
    return result;
}

QStringList readingLanguages(const QString& chosen, const QStringList& installed,
                             const QString& system) {
    QStringList result;
    const auto add = [&](const QString& code) {
        if (installed.contains(code) && !result.contains(code)) {
            result.append(code);
        }
    };
    for (const QString& code : chosen.split(u'+', Qt::SkipEmptyParts)) {
        add(code);
    }
    if (result.isEmpty()) {
        add(system);
        add(u"eng"_s);
    }
    return result.isEmpty() ? installed.mid(0, 1) : result;
}

QString textLanguageName(const QString& code) {
    const QString base = code.section(u'_', 0, 0);
    // Tesseract's own codes for Chinese and Kurdish.
    QLocale::Language language = QLocale::codeToLanguage(base);
    if (base == u"chi") {
        language = QLocale::Chinese;
    } else if (base == u"kmr") {
        language = QLocale::Kurdish;
    }
    if (language == QLocale::AnyLanguage || language == QLocale::C) {
        return code;
    }
    QString name = QLocale::languageToString(language);
    const QString kind = code.section(u'_', 1);
    if (kind.isEmpty()) {
        return name;
    }
    QString script = kind;
    if (kind == u"sim") {
        script = u"simplified"_s;
    } else if (kind == u"tra") {
        script = u"traditional"_s;
    }
    return u"%1 (%2)"_s.arg(name, script);
}

QString cleanReading(const QString& text) {
    static const QRegularExpression lineEnds(u"[ \\t\\r]+\\n"_s);
    static const QRegularExpression emptyLines(u"\\n{3,}"_s);
    QString result = text;
    result.remove(u'\f');
    result.replace(lineEnds, u"\n"_s);
    result.replace(emptyLines, u"\n\n"_s);
    return result.trimmed();
}

int wordCount(const QString& text) {
    return static_cast<int>(text.simplified().split(u' ', Qt::SkipEmptyParts).size());
}

QStringList codeArguments() {
    // zbarimg reads through ImageMagick, for which "png:-" is a PNG on the standard input.
    return {u"--quiet"_s, u"--xml"_s, u"png:-"_s};
}

QList<PictureCode> readCodes(const QByteArray& xml) {
    QList<PictureCode> result;
    QXmlStreamReader reader(xml);
    QString kind;
    while (!reader.atEnd()) {
        if (reader.readNext() != QXmlStreamReader::StartElement) {
            continue;
        }
        if (reader.name() == u"symbol") {
            kind = reader.attributes().value(u"type"_s).toString();
        } else if (reader.name() == u"data") {
            const bool encoded = reader.attributes().value(u"format"_s) == u"base64";
            QString text = reader.readElementText();
            if (encoded) {
                text = QString::fromUtf8(QByteArray::fromBase64(text.toLatin1()));
            }
            const bool known = std::ranges::find(result, text, &PictureCode::text) != result.end();
            if (!text.isEmpty() && !known) {
                result.append({.kind = kind, .text = text});
            }
        }
    }
    return result;
}

QUrl codeLink(const QString& text) {
    const QUrl url(text.trimmed(), QUrl::StrictMode);
    const bool web = url.scheme() == u"http" || url.scheme() == u"https";
    return web && !url.host().isEmpty() ? url : QUrl();
}

} // namespace daylayer::core
