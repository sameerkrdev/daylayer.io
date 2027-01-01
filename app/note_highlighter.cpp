// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_highlighter.h"

#include "core/notes/note_table.h"

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QtMath>

#include <KSyntaxHighlighting/AbstractHighlighter>
#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/Format>
#include <KSyntaxHighlighting/State>
#include <KSyntaxHighlighting/Theme>
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using Kind = core::NoteSpan::Kind;

constexpr std::array kHeadingSizes{1.6, 1.35, 1.2, 1.1, 1.05, 1.0};
constexpr double kTitleSize = 2.0; // Of the page's title, a heading in the first line.

QTextCharFormat formatOf(const core::NoteSpan& span, const NoteHighlighter::Style& style,
                         bool first) {
    QTextCharFormat format;
    switch (span.kind) {
    case Kind::Marker:
    case Kind::Quote:
    case Kind::QuoteMark:
    case Kind::Callout:
    case Kind::Fence:
    case Kind::Rule:
    case Kind::Bar:
        format.setForeground(style.faint);
        break;
    case Kind::Heading:
        format.setFontWeight(QFont::Bold);
        if (style.size > 0) {
            const double scale = first && span.level == 1
                                     ? kTitleSize
                                     : kHeadingSizes.at(static_cast<std::size_t>(span.level - 1));
            format.setFontPointSize(style.size * scale);
        }
        break;
    case Kind::Bold:
        format.setFontWeight(QFont::Bold);
        break;
    case Kind::Italic:
        format.setFontItalic(true);
        break;
    case Kind::Strike:
        format.setFontStrikeOut(true);
        break;
    case Kind::Underline:
        format.setFontUnderline(true);
        break;
    case Kind::Mark:
        format.setBackground(style.mark);
        break;
    case Kind::Code:
        format.setBackground(style.fill);
        [[fallthrough]];
    case Kind::CodeBlock: // The view draws what is behind these.
    case Kind::Table:
        format.setFontFamilies(QFontDatabase::systemFont(QFontDatabase::FixedFont).families());
        break;
    case Kind::ListMark:
        format.setForeground(style.accent);
        format.setFontWeight(QFont::DemiBold);
        break;
    case Kind::Done:
        format.setForeground(style.faint);
        format.setFontStrikeOut(true);
        break;
    case Kind::Link:
    case Kind::Image:
    case Kind::Page:
    case Kind::Date:
        format.setForeground(style.accent);
        format.setFontUnderline(span.kind != Kind::Date);
        break;
    }
    return format;
}

QTextCharFormat transparent() {
    QTextCharFormat format;
    format.setForeground(QColor(Qt::transparent));
    return format;
}

// Qt cannot leave characters out of a line. These are drawn with nothing, and each moves the next
// one by a hundredth of its width.
QTextCharFormat withoutWidth() {
    QTextCharFormat format = transparent();
    format.setFontLetterSpacingType(QFont::PercentageSpacing);
    format.setFontLetterSpacing(1);
    return format;
}

// A link or picture without words in between, whose signs have to stay.
bool isBare(const QList<core::NoteSpan>& spans, qsizetype at) {
    return at >= 0 && at < spans.size() && spans.at(at).length == 0 &&
           (spans.at(at).kind == Kind::Link || spans.at(at).kind == Kind::Image);
}

// Where the code of a block ends in its language's rules. `version` goes up when that changes, and
// is part of the block's state, so that Qt goes on to the next block.
struct CodeState : QTextBlockUserData {
    KSyntaxHighlighting::Definition definition;
    KSyntaxHighlighting::State state;
    int version = 0;
    QList<qreal> cells;   // How wide the words in each cell of a table's line are.
    QList<qreal> columns; // Where the columns were put by it.
};

const CodeState* dataOf(const QTextBlock& block) {
    // Our blocks have no other data.
    return dynamic_cast<const CodeState*>(block.isValid() ? block.userData() : nullptr);
}

constexpr qreal kCellEdge = 10;     // Pixels beside the words of a cell.
constexpr qreal kNarrowest = 48;    // Of a column.
constexpr int kMostRows = 500;      // Longer tables show as they are written.
constexpr double kRowHeight = 1.55; // Of a table, by the size of its text.

bool isRow(const QTextBlock& block) {
    return block.isValid() && block.text().trimmed().startsWith(u'|');
}

// The first line of the table that `block` is in; an invalid one when it is in none.
QTextBlock tableAt(QTextBlock block) {
    if (!isRow(block)) {
        return {};
    }
    for (int rows = 0; isRow(block.previous()); ++rows) {
        if (rows > kMostRows) {
            return {};
        }
        block = block.previous();
    }
    return isRow(block.next()) && core::isNoteTableRule(block.next().text()) ? block : QTextBlock();
}

constexpr int kNoteStates = 1 << 20; // core::noteSpans() uses less.
constexpr int kVersions = 1 << 10;

QString nameOfLanguage(const QString& fence) {
    QString name = fence.trimmed();
    while (name.startsWith(u'`') || name.startsWith(u'~')) {
        name.remove(0, 1);
    }
    return name.trimmed().section(u' ', 0, 0);
}

} // namespace

// Hands the colours of a line of code on.
class CodePainter : public KSyntaxHighlighting::AbstractHighlighter {
public:
    using Paint = std::function<void(int, int, const QTextCharFormat&)>;

    KSyntaxHighlighting::State paint(const QString& line, const CodeState& before,
                                     const Paint& paint) {
        m_paint = &paint;
        setDefinition(before.definition);
        return highlightLine(line, before.state);
    }

protected:
    void applyFormat(int offset, int length, const KSyntaxHighlighting::Format& format) override {
        QTextCharFormat text;
        if (format.hasTextColor(theme())) {
            text.setForeground(format.textColor(theme()));
        }
        if (format.isBold(theme())) {
            text.setFontWeight(QFont::Bold);
        }
        if (format.isItalic(theme())) {
            text.setFontItalic(true);
        }
        (*m_paint)(offset, length, text);
    }

private:
    const Paint* m_paint = nullptr;
};

NoteHighlighter::NoteHighlighter(QTextDocument* document,
                                 std::function<QSize(const QString&)> pictureSize)
    : QSyntaxHighlighter(document), m_pictureSize(std::move(pictureSize)),
      m_painter(std::make_unique<CodePainter>()) {
    m_align.setSingleShot(true);
    connect(&m_align, &QTimer::timeout, this, &NoteHighlighter::alignTables);
}

NoteHighlighter::~NoteHighlighter() = default;

void NoteHighlighter::setStyle(const Style& style) {
    m_style = style;
    if (m_languages) {
        m_painter->setTheme(
            m_languages->defaultTheme(style.dark ? KSyntaxHighlighting::Repository::DarkTheme
                                                 : KSyntaxHighlighting::Repository::LightTheme));
    }
    rehighlight();
}

void NoteHighlighter::setContent(bool markdown, const QString& language) {
    if (markdown != m_markdown || language != m_language) {
        m_markdown = markdown;
        m_language = language;
        rehighlight();
    }
}

void NoteHighlighter::setBrackets(int one, int other) {
    const std::array<int, 2> now{one, other};
    if (now == m_brackets) {
        return;
    }
    const std::array<int, 2> before = std::exchange(m_brackets, now);
    for (const int at : {before[0], before[1], one, other}) {
        if (const QTextBlock block = document()->findBlock(at); at >= 0 && block.isValid()) {
            rehighlightBlock(block);
        }
    }
}

void NoteHighlighter::setCursor(int line, int column) {
    if (line == m_line && column == m_column) {
        return;
    }
    const int before = std::exchange(m_line, line);
    m_column = column;
    if (m_style.signs || !m_markdown) {
        return; // Every line looks the same.
    }
    for (const int changed : {before == line ? -1 : before, line}) {
        if (const QTextBlock block = document()->findBlockByNumber(changed); block.isValid()) {
            rehighlightBlock(block);
        }
    }
}

void NoteHighlighter::setSearch(const core::NoteSearch& search) {
    if (search.words.isEmpty() && m_search.words.isEmpty()) {
        return;
    }
    m_search = search;
    rehighlight();
}

void NoteHighlighter::add(qsizetype start, qsizetype length, const QTextCharFormat& format) {
    for (auto at = static_cast<int>(start); at < static_cast<int>(start + length); ++at) {
        QTextCharFormat merged = this->format(at); // Bold in a heading, a link in bold and so on.
        merged.merge(format);
        setFormat(at, 1, merged);
    }
}

// Gives the line of a picture the picture's height; false when it is no such line.
bool NoteHighlighter::makeRoom(const QString& text, const QList<core::NoteSpan>& spans) {
    const bool inCode = std::ranges::any_of(
        spans, [](const core::NoteSpan& span) { return span.kind == Kind::CodeBlock; });
    const QString target = inCode ? QString() : core::notePicture(text);
    const QSize size = target.isEmpty() ? QSize() : m_pictureSize(target);
    if (size.isEmpty()) {
        return false;
    }
    constexpr int kMeasured = 100;
    QFont font = document()->defaultFont();
    font.setPixelSize(kMeasured);
    const qreal height = QFontMetricsF(font).height() / kMeasured;
    QTextCharFormat tall = withoutWidth();
    tall.setProperty(QTextFormat::FontPixelSize, qMax(1, qCeil(size.height() / height)));
    QTextCharFormat low = withoutWidth();
    low.setFontPointSize(1);
    add(0, text.size(), low);
    setFormat(0, 1, tall);
    return true;
}

bool NoteHighlighter::touches(const core::NoteSpan& span) const {
    return currentBlock().blockNumber() == m_line && m_column >= span.start &&
           m_column <= span.start + span.length;
}

void NoteHighlighter::hideSigns(const QString& text, const QList<core::NoteSpan>& spans) {
    const bool here = currentBlock().blockNumber() == m_line;
    if (!here && makeRoom(text, spans)) {
        return;
    }
    qsizetype hidden = 0;
    for (const core::NoteSpan& span : spans) {
        hidden += span.kind == Kind::Marker || span.kind == Kind::Callout ? span.length : 0;
    }
    QTextCharFormat gone = withoutWidth();
    if (hidden < text.trimmed().size()) { // Else the line would lose its height.
        gone.setFontPointSize(1);
    }
    for (qsizetype at = 0; at < spans.size(); ++at) {
        const core::NoteSpan& span = spans.at(at);
        // Backspace takes the signs of a heading away.
        if (touches(span) && (span.start > 0 || spans.constFirst().kind != Kind::Heading)) {
            continue;
        }
        if (span.kind == Kind::Callout ||
            (span.kind == Kind::Marker && !isBare(spans, at - 1) && !isBare(spans, at + 1))) {
            add(span.start, span.length, gone);
        } else if (!here && (span.kind == Kind::Fence || span.kind == Kind::Rule)) {
            add(span.start, span.length, transparent());
        }
    }
}

// The colours of a line of code, and what the next line has to know.
// NOLINTNEXTLINE(readability-function-cognitive-complexity): one case after the other.
void NoteHighlighter::colourCode(const QString& text, const QList<core::NoteSpan>& spans) {
    const bool fence = !spans.isEmpty() && spans.constFirst().kind == Kind::Fence;
    const bool code = !spans.isEmpty() && spans.constFirst().kind == Kind::CodeBlock;
    const bool opens = fence && core::inNoteCode(currentBlockState());
    const bool empty = text.isEmpty() && core::inNoteCode(currentBlockState());
    const QTextBlock above = currentBlock().previous();
    const CodeState* const last = dataOf(above);
    const auto* const old = dynamic_cast<const CodeState*>(currentBlockUserData());
    auto now = std::make_unique<CodeState>();
    const bool first = m_markdown ? opens : last == nullptr;
    if (first) {
        const QString language = m_markdown ? nameOfLanguage(text) : m_language;
        if (!language.isEmpty() && !m_languages) {
            m_languages = std::make_unique<KSyntaxHighlighting::Repository>();
            m_painter->setTheme(m_languages->defaultTheme(
                m_style.dark ? KSyntaxHighlighting::Repository::DarkTheme
                             : KSyntaxHighlighting::Repository::LightTheme));
        }
        if (!language.isEmpty()) {
            now->definition = m_languages->definitionForName(language);
            if (!now->definition.isValid()) { // "py", as many write it.
                now->definition = m_languages->definitionForFileName(u"a."_s + language);
            }
        }
    } else if (last != nullptr && (code || empty || !m_markdown)) {
        now->definition = last->definition;
        now->state = last->state;
    }
    if (now->definition.isValid() && !opens) {
        now->state = m_painter->paint(text, *now,
                                      [this](int start, int length, const QTextCharFormat& format) {
                                          add(start, length, format);
                                      });
    }
    if (old != nullptr) {
        const bool same = old->state == now->state && old->definition == now->definition;
        now->version = same ? old->version : (old->version + 1) % kVersions;
    }
    setCurrentBlockState(currentBlockState() + (now->version * kNoteStates));
    setCurrentBlockUserData(now.release()); // The block owns it.
}

void NoteHighlighter::highlightMarkdown(const QString& text) {
    int state = std::max(previousBlockState(), 0) % kNoteStates; // -1 for the first line.
    const QList<core::NoteSpan> spans = core::noteSpans(text, state);
    setCurrentBlockState(state);
    const int line = currentBlock().blockNumber();
    const bool hidden = !m_style.signs;
    for (const core::NoteSpan& span : spans) {
        add(span.start, span.length, formatOf(span, m_style, line == 0));
        // Bullets, boxes and the bar of a quote are drawn in the place of these, also in the line
        // with the cursor.
        const bool isNumber = span.level == static_cast<int>(core::NoteListMark::Number);
        if (hidden &&
            (span.kind == Kind::QuoteMark || (span.kind == Kind::ListMark && !isNumber))) {
            add(span.start, span.length, transparent());
        }
        if (hidden && span.kind == Kind::ListMark && !isNumber && m_style.size > 0) {
            // The same room for every bullet, and for every box.
            const bool bullet = span.level == static_cast<int>(core::NoteListMark::Bullet);
            qsizetype at = span.start;
            while (at < span.length && text.at(at).isSpace()) {
                ++at;
            }
            for (; at < span.length; ++at) {
                spread(at, at + 1 < span.length ? 0 : m_style.size * (bullet ? 1.5 : 2.2));
            }
        }
    }
    colourCode(text, spans);
    const bool isTable = !spans.isEmpty() && spans.constFirst().kind == Kind::Table;
    if (hidden && !isTable) {
        hideSigns(text, spans);
    } else if (hidden && !layTable(text, spans)) {
        setFormat(0, static_cast<int>(text.size()), QTextCharFormat());
        for (const core::NoteSpan& span : spans) {
            add(span.start, span.length, formatOf(span, m_style, false));
        }
    }
}

QList<qreal> NoteHighlighter::columnsOf(const QTextBlock& block) {
    const CodeState* const data = dataOf(block);
    return data == nullptr ? QList<qreal>() : data->columns;
}

// As the line is drawn, with the formats it has so far.
qreal NoteHighlighter::widthOf(const QString& text, qsizetype from, qsizetype to) const {
    qreal width = 0;
    for (qsizetype at = from; at < to;) {
        const QTextCharFormat format = this->format(static_cast<int>(at));
        qsizetype end = at + 1;
        while (end < to && this->format(static_cast<int>(end)) == format) {
            ++end;
        }
        const QFont font = format.font().resolve(document()->defaultFont());
        width += QFontMetricsF(font).horizontalAdvance(text.sliced(at, end - at));
        at = end;
    }
    return width;
}

// Draws nothing for the character at `at`, which takes up this much room.
void NoteHighlighter::spread(qsizetype at, qreal width) {
    QTextCharFormat format = transparent();
    add(at, 1, format);
    const QFont font = this->format(static_cast<int>(at)).font().resolve(document()->defaultFont());
    format.setFontLetterSpacingType(QFont::AbsoluteSpacing);
    format.setFontLetterSpacing(
        width - QFontMetricsF(font).horizontalAdvance(
                    document()->characterAt(currentBlock().position() + static_cast<int>(at))));
    add(at, 1, format);
}

// Moves the cells of a table's line under those of the others: the spaces and the "|" between them
// are as wide as it takes, and the view draws the lines. False when it does not fit.
// NOLINTNEXTLINE(readability-function-cognitive-complexity): one part of the line after the other.
bool NoteHighlighter::layTable(const QString& text, const QList<core::NoteSpan>& spans) {
    const QTextBlock first = tableAt(currentBlock());
    auto* const data = dynamic_cast<CodeState*>(currentBlockUserData());
    if (!first.isValid() || data == nullptr) {
        return false;
    }
    const bool isHead = currentBlock() == first;
    const bool isRule = currentBlock().previous() == first;
    QList<core::NoteCell> cells = core::noteCells(text);
    if (m_line == currentBlock().blockNumber()) { // With spaces that were just typed.
        for (core::NoteCell& cell : cells) {
            if (m_column > cell.to && m_column <= text.indexOf(u'|', cell.to)) {
                cell.to = m_column;
            }
        }
    }
    setFormat(0, static_cast<int>(text.size()), QTextCharFormat());
    if (!isRule) {
        for (const core::NoteSpan& span : spans) {
            if (span.kind != Kind::Table) {
                add(span.start, span.length, formatOf(span, m_style, false));
            }
        }
        QTextCharFormat bold;
        bold.setFontWeight(QFont::Bold);
        add(0, isHead ? text.size() : 0, bold);
        hideSigns(text, spans);
        data->cells.clear();
        for (const core::NoteCell& cell : cells) {
            data->cells.append(widthOf(text, cell.from, cell.to));
        }
    }
    // The widest cell of each column, as far as the lines have been measured.
    QList<qreal> widths;
    bool even = true;
    for (QTextBlock row = first; isRow(row); row = row.next()) {
        const CodeState* const other = row == currentBlock() ? data : dataOf(row);
        for (qsizetype at = 0; other != nullptr && at < other->cells.size(); ++at) {
            if (at == widths.size()) {
                widths.append(kNarrowest);
            }
            widths[at] = std::max(widths.at(at), std::ceil(other->cells.at(at)));
        }
    }
    QList<qreal> columns{0};
    for (const qreal width : widths) {
        columns.append(columns.constLast() + width + (2 * kCellEdge));
    }
    if (columns.constLast() > m_room) {
        columns.clear();
    }
    data->columns = columns;
    for (QTextBlock row = first; isRow(row); row = row.next()) {
        const CodeState* const other = row == currentBlock() ? data : dataOf(row);
        even = even && (other == nullptr || other->columns == columns);
    }
    if (!even && !m_aligning && (m_uneven.isEmpty() || m_uneven.constLast().block() != first)) {
        m_uneven.append(QTextCursor(first));
    }
    if (!m_uneven.isEmpty()) {
        m_align.start(0);
    }
    if (columns.isEmpty()) {
        return false;
    }
    if (isRule) { // A thin line below the first row.
        QTextCharFormat low = withoutWidth();
        low.setFontPointSize(1);
        add(0, text.size(), low);
        return true;
    }
    const QString rule = first.next().text();
    const QList<core::NoteCell> rules = core::noteCells(rule);
    QTextCharFormat tall;
    if (m_style.size > 0) {
        tall.setFontPointSize(m_style.size * kRowHeight);
    }
    QList<qreal> wide(text.size(), -1); // Of the characters between the cells; -1 is not one.
    qsizetype from = 0;
    for (qsizetype at = 0; at <= cells.size(); ++at) {
        const qsizetype to = at < cells.size() ? cells.at(at).from : text.size();
        for (qsizetype gap = from; gap < to; ++gap) {
            wide[gap] = 0;
        }
        from = at < cells.size() ? cells.at(at).to : to;
    }
    const auto widen = [&wide](qsizetype at, qreal by) {
        if (at >= 0 && at < wide.size()) {
            wide[at] = std::max<qreal>(wide.at(at), 0) + by;
        }
    };
    for (qsizetype at = 0; at < cells.size(); ++at) {
        const core::NoteCell& cell = cells.at(at);
        const QString sign =
            at < rules.size() ? rule.sliced(rules.at(at).from, rules.at(at).to - rules.at(at).from)
                              : QString();
        const qreal free = widths.at(at) - widthOf(text, cell.from, cell.to);
        const bool right = sign.endsWith(u':');
        const qreal before = !right ? 0 : free / (sign.startsWith(u':') ? 2 : 1);
        widen(cell.from - 1, kCellEdge + before);
        if (cell.to < text.size()) {
            widen(text.at(cell.to) == u'|' ? cell.to : text.indexOf(u'|', cell.to) - 1,
                  free - before);
            widen(text.indexOf(u'|', cell.to), kCellEdge);
        }
    }
    for (qsizetype at = 0; at < text.size(); ++at) {
        if (wide.at(at) < 0) {
            continue;
        }
        if (text.at(at) == u'|') {
            add(at, 1, tall);
        }
        spread(at, wide.at(at));
    }
    return true;
}

// Lays the lines of a table out again once all of them are measured.
void NoteHighlighter::alignTables() {
    m_aligning = true;
    for (const QTextCursor& table : std::exchange(m_uneven, {})) {
        for (QTextBlock row = tableAt(table.block()); isRow(row); row = row.next()) {
            rehighlightBlock(row);
        }
    }
    m_aligning = false;
    emit tablesChanged();
}

void NoteHighlighter::highlightBlock(const QString& text) {
    if (m_markdown) {
        highlightMarkdown(text);
    } else {
        setCurrentBlockState(0);
        colourCode(text, {});
    }
    QTextCharFormat found;
    found.setBackground(m_style.found);
    const QList<qsizetype> places = core::findInNote(text, m_search);
    for (const qsizetype at : places) {
        add(at, m_search.words.size(), found);
    }
    for (const int bracket : m_brackets) {
        const int at = bracket - currentBlock().position();
        if (bracket >= 0 && at >= 0 && at < text.size()) {
            QTextCharFormat beside;
            beside.setBackground(m_style.fill);
            beside.setFontWeight(QFont::Bold);
            add(at, 1, beside);
        }
    }
}

} // namespace daylayer::app
