// SPDX-License-Identifier: GPL-3.0-or-later
#include "text_file.h"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSaveFile>
#include <QStringDecoder>
#include <QStringEncoder>
#include <QStringList>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr QByteArrayView kUtf8Mark("\xEF\xBB\xBF", 3);
constexpr QByteArrayView kUtf16LeMark("\xFF\xFE", 2);
constexpr QByteArrayView kUtf16BeMark("\xFE\xFF", 2);

struct Lines {
    QStringList lines;
    QStringList ends; // After each line but the last.
};

// Every sign that the editor takes for a new line.
bool endsLine(QChar character) {
    return character == u'\n' || character == u'\r' || character == QChar::LineSeparator ||
           character == QChar::ParagraphSeparator;
}

Lines linesOf(const QString& raw) {
    Lines result;
    qsizetype from = 0;
    for (qsizetype at = 0; at < raw.size(); ++at) {
        if (!endsLine(raw.at(at))) {
            continue;
        }
        const bool both = raw.at(at) == u'\r' && at + 1 < raw.size() && raw.at(at + 1) == u'\n';
        const qsizetype length = both ? 2 : 1;
        result.lines.append(raw.sliced(from, at - from));
        result.ends.append(raw.sliced(at, length));
        from = at + length;
        at = from - 1;
    }
    result.lines.append(raw.sliced(from));
    return result;
}

// Signs that text files do not have. Escape is left out: logs have colours.
bool isControl(char byte) {
    const auto code = static_cast<unsigned char>(byte);
    return code < 9 || (code > 13 && code < 32 && code != 27);
}

QByteArrayView markOf(TextEncoding encoding) {
    switch (encoding) {
    case TextEncoding::Utf8Bom:
        return kUtf8Mark;
    case TextEncoding::Utf16Le:
        return kUtf16LeMark;
    case TextEncoding::Utf16Be:
        return kUtf16BeMark;
    case TextEncoding::Utf8:
    case TextEncoding::Latin1:
        break;
    }
    return {};
}

QStringConverter::Encoding converterOf(TextEncoding encoding) {
    switch (encoding) {
    case TextEncoding::Utf16Le:
        return QStringConverter::Utf16LE;
    case TextEncoding::Utf16Be:
        return QStringConverter::Utf16BE;
    case TextEncoding::Latin1:
        return QStringConverter::Latin1;
    case TextEncoding::Utf8:
    case TextEncoding::Utf8Bom:
        break;
    }
    return QStringConverter::Utf8;
}

std::optional<QString> decoded(QByteArrayView bytes, TextEncoding encoding) {
    // A second mark is a character of the text; it stays.
    QStringDecoder decoder(converterOf(encoding), QStringConverter::Flag::ConvertInitialBom);
    QString text = decoder.decode(bytes);
    // The last check also finds bytes that are missing at the end.
    if (decoder.hasError() || text.contains(QChar::Null) ||
        encodeText(text, encoding) != markOf(encoding).toByteArray() + bytes.toByteArray()) {
        return std::nullopt;
    }
    return text;
}

} // namespace

std::optional<TextFile> decodeText(const QByteArray& bytes) {
    TextFile file;
    for (const TextEncoding marked :
         {TextEncoding::Utf8Bom, TextEncoding::Utf16Le, TextEncoding::Utf16Be}) {
        if (bytes.startsWith(markOf(marked))) {
            file.encoding = marked;
        }
    }
    std::optional<QString> raw =
        decoded(QByteArrayView(bytes).sliced(markOf(file.encoding).size()), file.encoding);
    if (!raw && file.encoding == TextEncoding::Utf8 && std::ranges::none_of(bytes, isControl)) {
        file.encoding = TextEncoding::Latin1;
        raw = decoded(bytes, file.encoding);
    }
    if (!raw) {
        return std::nullopt;
    }
    file.raw = *raw;
    file.text = linesOf(file.raw).lines.join(u'\n');
    return file;
}

std::optional<QByteArray> encodeText(const QString& raw, TextEncoding encoding) {
    if (encoding == TextEncoding::Latin1) {
        const QByteArray bytes = raw.toLatin1();
        return QString::fromLatin1(bytes) == raw ? std::optional(bytes) : std::nullopt;
    }
    QStringEncoder encoder(converterOf(encoding));
    const QByteArray bytes = encoder.encode(raw);
    if (encoder.hasError()) {
        return std::nullopt;
    }
    return markOf(encoding).toByteArray() + bytes;
}

std::optional<TextFile> readTextFile(const QString& path, qint64 largest) {
    const QFileInfo info(path);
    // isFile() keeps out devices and pipes, which would never end.
    if (path.isEmpty() || !info.isFile() || info.size() > largest) {
        return std::nullopt;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    const QByteArray bytes = file.read(largest + 1);
    if (file.error() != QFile::NoError || bytes.size() > largest) {
        return std::nullopt;
    }
    return decodeText(bytes);
}

bool writeWhole(const QString& path, const QByteArray& bytes) {
    QSaveFile file(path);
    return !path.isEmpty() && file.open(QIODevice::WriteOnly) &&
           file.write(bytes) == bytes.size() && file.commit();
}

QString withLineEnds(const QString& raw, const QString& text) {
    const Lines before = linesOf(raw);
    const QStringList now = text.split(u'\n');
    if (now == before.lines) {
        return raw;
    }
    QHash<QString, int> uses;
    QString usual = u"\n"_s;
    for (const QString& end : before.ends) {
        const int count = ++uses[end];
        if (count > uses.value(usual)) {
            usual = end;
        }
    }
    const qsizetype most = std::min(now.size(), before.lines.size());
    qsizetype head = 0; // Lines at the start that are as they were.
    while (head < most && now.at(head) == before.lines.at(head)) {
        ++head;
    }
    qsizetype tail = 0; // The same at the end.
    while (tail < most - head &&
           now.at(now.size() - 1 - tail) == before.lines.at(before.lines.size() - 1 - tail)) {
        ++tail;
    }
    QString result = now.constFirst();
    for (qsizetype line = 1; line < now.size(); ++line) {
        const qsizetype was = before.lines.size() - (now.size() - line);
        if (now.size() - line <= tail && was >= 1) {
            result += before.ends.at(was - 1);
        } else if (line - 1 < head && line - 1 < before.ends.size()) {
            result += before.ends.at(line - 1);
        } else {
            result += usual;
        }
        result += now.at(line);
    }
    return result;
}

QString lineEndName(const QString& raw) {
    const QStringList ends = linesOf(raw).ends;
    if (ends.isEmpty()) {
        return u"LF"_s;
    }
    const QString& first = ends.constFirst();
    if (std::ranges::any_of(ends, [&first](const QString& end) { return end != first; })) {
        return u"Mixed"_s;
    }
    if (first == u"\r\n") {
        return u"CRLF"_s;
    }
    return first == u"\r" ? u"CR"_s : u"LF"_s;
}

QString encodingName(TextEncoding encoding) {
    switch (encoding) {
    case TextEncoding::Utf8Bom:
        return u"UTF-8 BOM"_s;
    case TextEncoding::Utf16Le:
        return u"UTF-16 LE"_s;
    case TextEncoding::Utf16Be:
        return u"UTF-16 BE"_s;
    case TextEncoding::Latin1:
        return u"Latin-1"_s;
    case TextEncoding::Utf8:
        break;
    }
    return u"UTF-8"_s;
}

} // namespace daylayer::core
