// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/office_text.h"

#include <QList>
#include <QRegularExpression>
#include <QXmlStreamReader>

#include <algorithm>
#include <array>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

using Token = QXmlStreamReader::TokenType;

constexpr qsizetype kMostParts = 2000;
constexpr qsizetype kMostOfCell = 32'767; // As in Excel. The same text may be in many cells.
constexpr int kMostGap = 64;              // Empty cells in a row that are kept.

// Its parts: each begins with a declaration, which only a single one may lack.
QList<QByteArray> partsOf(const QByteArray& xml) {
    constexpr QByteArrayView kStart("<?xml");
    QList<QByteArray> parts;
    qsizetype start = 0;
    while (start >= 0 && parts.size() < kMostParts) {
        const qsizetype next = xml.indexOf(kStart, start + 1);
        parts.append(xml.mid(start, next < 0 ? -1 : next - start));
        start = next;
    }
    return parts;
}

// What is not the text that a reader of the document sees: settings of paragraphs, a second copy
// for old programs, text that was deleted, comments and how to pronounce something.
bool isLeftOut(QStringView name) {
    constexpr std::array kNames{"pPr"_L1, "Fallback"_L1, "tracked-changes"_L1, "annotation"_L1,
                                "rPh"_L1};
    return std::ranges::any_of(kNames, [name](QLatin1StringView one) { return name == one; });
}

bool isCell(QStringView name) {
    return name == u"tc" || name == u"table-cell";
}

// What an element without text of its own stands for.
QString markOf(QStringView name, bool openDocument) {
    if (name == u"tab") {
        return u"\t"_s;
    }
    if (name == u"br" || name == u"cr" || name == u"line-break") {
        return u"\n"_s;
    }
    return openDocument && name == u"s" ? u" "_s : QString();
}

// A text document or a slide.
class WordReader {
public:
    WordReader(QXmlStreamReader& xml, bool openDocument, QString& out)
        : m_xml(xml), m_out(out), m_openDocument(openDocument) {}

    void read() {
        while (!m_xml.atEnd() && m_out.size() < kMostOfficeText) {
            const Token token = m_xml.readNext();
            if (token == Token::StartElement) {
                start(m_xml.name());
            } else if (token == Token::EndElement) {
                end(m_xml.name());
            } else if (token == Token::Characters && m_writing > 0) {
                m_out += m_xml.text();
            } else if (token == Token::DTD) {
                return; // None of these files has one.
            }
        }
    }

private:
    [[nodiscard]] bool isParagraph(QStringView name) const {
        return name == u"p" || (m_openDocument && name == u"h");
    }
    // Whether the characters in this element are text.
    [[nodiscard]] bool holdsText(QStringView name) const {
        return m_openDocument ? isParagraph(name) : name == u"t";
    }
    void start(QStringView name) {
        if (isLeftOut(name)) {
            m_xml.skipCurrentElement();
        } else if (holdsText(name)) {
            ++m_writing;
        } else if (isCell(name)) {
            ++m_cells;
        } else {
            m_out += markOf(name, m_openDocument);
        }
    }
    void end(QStringView name) {
        if (holdsText(name)) {
            --m_writing;
        }
        if (isParagraph(name)) {
            m_out += m_cells > 0 ? u' ' : u'\n';
        } else if (isCell(name)) {
            --m_cells;
            m_out += u'\t';
        } else if (name == u"tr" || name == u"table-row" || name == u"page" || name == u"sld") {
            m_out += u'\n';
        }
    }

    // Both outlive this reader, which lives inside one function.
    // NOLINTBEGIN(cppcoreguidelines-avoid-const-or-ref-data-members)
    QXmlStreamReader& m_xml;
    QString& m_out;
    // NOLINTEND(cppcoreguidelines-avoid-const-or-ref-data-members)
    bool m_openDocument;
    int m_writing = 0;
    int m_cells = 0;
};

// The text up to the end of the element that was just begun.
QString textInside(QXmlStreamReader& xml) {
    QString text;
    int depth = 1;
    while (depth > 0 && !xml.atEnd()) {
        const Token token = xml.readNext();
        if (token == Token::EndElement) {
            --depth;
        } else if (token == Token::StartElement && isLeftOut(xml.name())) {
            xml.skipCurrentElement();
        } else if (token == Token::StartElement && (xml.name() == u"t" || xml.name() == u"v")) {
            text += xml.readElementText(QXmlStreamReader::SkipChildElements);
        } else if (token == Token::StartElement) {
            ++depth; // Such as a formula, which is not shown.
        }
    }
    return text.left(kMostOfCell);
}

// Excel keeps the texts of all cells in one list.
QStringList sharedTexts(QXmlStreamReader& xml) {
    QStringList texts;
    while (xml.readNextStartElement()) {
        if (xml.name() == u"si") {
            texts.append(textInside(xml));
        } else {
            xml.skipCurrentElement();
        }
    }
    return texts;
}

// The column of a cell called "C5": 3. 0 when it has no such name.
int columnOf(QStringView cell) {
    constexpr int kLetters = 26;
    constexpr int kMostColumns = 16'384;
    int column = 0;
    for (const QChar letter : cell) {
        if (letter < u'A' || letter > u'Z' || column > kMostColumns) {
            break;
        }
        column = (column * kLetters) + (letter.unicode() - u'A') + 1;
    }
    return column;
}

void readSheet(QXmlStreamReader& xml, const QStringList& shared, QString& out) {
    int column = 1; // Where the next text goes.
    bool first = true;
    while (!xml.atEnd() && out.size() < kMostOfficeText) {
        const Token token = xml.readNext();
        if (token == Token::DTD) {
            return;
        }
        if (token == Token::EndElement && (xml.name() == u"row" || xml.name() == u"worksheet")) {
            out += u'\n';
            column = 1;
            first = true;
        }
        if (token != Token::StartElement || xml.name() != u"c") {
            continue;
        }
        const QXmlStreamAttributes about = xml.attributes();
        const int next = first ? 1 : column + 1;
        const int named = columnOf(about.value(u"r"_s));
        const int at = named > 0 ? named : next;
        const bool isShared = about.value(u"t"_s) == u"s";
        QString text = textInside(xml);
        if (isShared) {
            bool ok = false;
            const int index = text.toInt(&ok);
            text = ok ? shared.value(index) : QString();
        }
        out += QString(std::clamp(at - column, 0, kMostGap), u'\t') + text.replace(u'\n', u' ');
        column = at;
        first = false;
    }
}

// Without spaces at the ends of lines and with at most one empty line in a row.
QString tidied(QString text) {
    static const QRegularExpression kEnds(u"[ \\t]+(?=\\n|$)"_s);
    static const QRegularExpression kGaps(u"\\n{3,}"_s);
    return text.remove(kEnds).replace(kGaps, u"\n\n"_s).trimmed();
}

} // namespace

QStringList officeParts(const QString& suffix) {
    const QString kind = suffix.toLower();
    if (kind == u"docx") {
        return {u"word/document.xml"_s};
    }
    if (kind == u"xlsx") {
        return {u"xl/sharedStrings.xml"_s, u"xl/worksheets/sheet*.xml"_s};
    }
    if (kind == u"pptx") {
        return {u"ppt/slides/slide*.xml"_s};
    }
    if (kind == u"odt" || kind == u"ods" || kind == u"odp") {
        return {u"content.xml"_s};
    }
    return {};
}

// shortcut: slides and sheets come in the order of the archive, which is that of the document for
// files that Office and LibreOffice wrote; sort them by the names in `unzip -Z1` if it is not.
OfficeText officeText(const QByteArray& xml) {
    const QList<QByteArray> parts = partsOf(xml);
    QStringList shared;
    // Excel writes the list after the sheets that need it.
    for (const QByteArray& part : parts) {
        QXmlStreamReader reader(part);
        if (reader.readNextStartElement() && reader.name() == u"sst") {
            shared = sharedTexts(reader);
        }
    }
    QString text;
    for (const QByteArray& part : parts) {
        QXmlStreamReader reader(part);
        if (!reader.readNextStartElement() || text.size() >= kMostOfficeText) {
            continue;
        }
        if (reader.name() == u"worksheet") {
            readSheet(reader, shared, text);
        } else if (reader.name() != u"sst") {
            WordReader(reader, reader.name() == u"document-content", text).read();
        }
    }
    const bool cut = text.size() >= kMostOfficeText;
    return {.text = tidied(std::move(text)).left(kMostOfficeText), .cut = cut};
}

} // namespace daylayer::core
