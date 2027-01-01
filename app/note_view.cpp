// SPDX-License-Identifier: GPL-3.0-or-later
#include "note_view.h"

#include "core/notes/note_code.h"
#include "core/notes/note_json.h"
#include "core/notes/note_table.h"
#include "preferences.h"

#include <QAbstractTextDocumentLayout>
#include <QClipboard>
#include <QGuiApplication>
#include <QImageReader>
#include <QMimeData>
#include <QStyleHints>
#include <QTextBlock>
#include <QTextLayout>
#include <QUrl>

#include <algorithm>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using core::NoteKind;
using Kind = core::NoteSpan::Kind;

constexpr auto kDescribe = 250ms;
constexpr QPoint kNothing(-1, -1);

int widthOfTab() {
    return preferences::value("notesTabWidth", 4).toInt();
}

int stateBefore(const QTextBlock& block) {
    constexpr int kNoteStates = 1 << 20; // As in note_highlighter.cpp.
    const QTextBlock above = block.previous();
    return above.isValid() ? std::max(above.userState(), 0) % kNoteStates : 0;
}

QVariantMap markOf(const QString& kind, const QRectF& place, int at) {
    return {{u"kind"_s, kind},
            {u"x"_s, place.x()},
            {u"y"_s, place.y()},
            {u"width"_s, place.width()},
            {u"height"_s, place.height()},
            {u"at"_s, at},
            {u"on"_s, false},
            {u"text"_s, QString()}};
}

// One mark for the lines that belong together, such as those of a quote.
void addOrGrow(QVariantList& marks, const QVariantMap& mark) {
    constexpr qreal kGap = 1; // Of rounding.
    if (!marks.isEmpty()) {
        const QVariantMap last = marks.constLast().toMap();
        const qreal bottom = last.value(u"y"_s).toReal() + last.value(u"height"_s).toReal();
        const qreal top = mark.value(u"y"_s).toReal();
        if (last.value(u"kind"_s) == mark.value(u"kind"_s) && qAbs(bottom - top) <= kGap &&
            !mark.value(u"on"_s).toBool()) {
            QVariantMap grown = last;
            if (mark.contains(u"rows"_s)) {
                grown[u"rows"_s] = last.value(u"rows"_s).toList() + mark.value(u"rows"_s).toList();
            }
            grown[u"height"_s] =
                top + mark.value(u"height"_s).toReal() - last.value(u"y"_s).toReal();
            marks.last() = grown;
            return;
        }
    }
    marks.append(mark);
}

QString mistakeText(core::JsonMistake::Kind kind) {
    using Mistake = core::JsonMistake::Kind;
    switch (kind) {
    case Mistake::Value:
        return NoteView::tr("a value is missing or wrong here");
    case Mistake::Key:
        return NoteView::tr("a name in double quotes is missing here");
    case Mistake::Colon:
        return NoteView::tr("a “:” is missing here");
    case Mistake::Comma:
        return NoteView::tr("a “,” or the closing bracket is missing here");
    case Mistake::Text:
        return NoteView::tr("this text has no end, or a character that needs a “\\”");
    case Mistake::TooMuch:
        return NoteView::tr("there is more after the end");
    case Mistake::TooDeep:
        return NoteView::tr("too many brackets inside each other");
    case Mistake::End:
        break;
    }
    return NoteView::tr("the text ends too early");
}

} // namespace

NoteView::NoteView(QObject* parent) : QObject(parent) {
    m_refresh.setSingleShot(true);
    m_refresh.setInterval(0);
    connect(&m_refresh, &QTimer::timeout, this, &NoteView::refresh);
    m_reveal.setSingleShot(true);
    connect(&m_reveal, &QTimer::timeout, this, [this] {
        if (!m_highlighter.isNull() && !m_pressed) {
            m_highlighter->setCursor(m_focused ? m_line - 1 : -1, m_column - 1);
            m_refresh.start(); // The columns of a table may be wider or narrower.
        }
    });
    m_describe.setSingleShot(true);
    m_describe.setInterval(kDescribe);
    connect(&m_describe, &QTimer::timeout, this, &NoteView::describe);
}

// toPlainText() would turn no-break spaces into spaces. A zero, which can be pasted, would make a
// file that is no text any more.
QString NoteView::text() const {
    return m_document.isNull() ? QString()
                               : m_document->toRawText()
                                     .replace(QChar::ParagraphSeparator, u'\n')
                                     .replace(QChar::LineSeparator, u'\n')
                                     .replace(QChar::Null, QChar::ReplacementCharacter);
}

QStringList NoteView::blockTexts() const {
    QStringList lines;
    for (QTextBlock block = m_document->begin(); block.isValid(); block = block.next()) {
        lines.append(block.text());
    }
    return lines;
}

bool NoteView::isMarkdown() const {
    return m_kind == NoteKind::Page || m_kind == NoteKind::Tasks || m_kind == NoteKind::Markdown;
}

bool NoteView::isCode() const {
    return m_kind == NoteKind::Code || m_kind == NoteKind::Json;
}

void NoteView::attach(QQuickTextDocument* document) {
    m_document = document->textDocument();
    m_highlighter = new NoteHighlighter(
        m_document, [this](const QString& target) { return pictureSize(target); });
    connect(m_document, &QTextDocument::contentsChanged, this, &NoteView::contentsChanged);
    connect(m_document->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged,
            &m_refresh, qOverload<>(&QTimer::start));
    connect(m_highlighter, &NoteHighlighter::tablesChanged, &m_refresh,
            qOverload<>(&QTimer::start));
}

void NoteView::setStyle(const QColor& faint, const QColor& accent, const QColor& fill,
                        const QColor& found, qreal size, bool signs, bool dark) {
    if (!m_highlighter.isNull()) {
        QColor mark(0xffd43b); // As a marker pen, and as sticky notes show it.
        mark.setAlphaF(dark ? 0.35F : 0.6F);
        m_highlighter->setStyle({.faint = faint,
                                 .accent = accent,
                                 .fill = fill,
                                 .found = found,
                                 .mark = mark,
                                 .size = size,
                                 .signs = signs,
                                 .dark = dark});
        m_refresh.start();
    }
}

void NoteView::setKind(core::NoteKind kind, const QString& file, const QString& folder,
                       const QString& root) {
    m_tableAt = -1;
    m_kind = kind;
    m_file = file;
    const bool moved = folder != m_folder;
    m_folder = folder;
    m_root = root;
    if (!m_highlighter.isNull()) {
        const core::CodeLanguage* language = core::languageOf(file);
        QString name = language != nullptr ? QString(language->name) : QString();
        name = kind == NoteKind::Json ? u"JSON"_s : name;
        m_highlighter->setContent(isMarkdown(), name);
        if (moved && m_hasPictures) {
            m_highlighter->rehighlight(); // They were looked for elsewhere.
        }
    }
    if (kind != NoteKind::Tasks) {
        setFilter(u"all"_s);
    }
    m_refresh.start();
    describe();
}

void NoteView::setRange(qreal top, qreal bottom, qreal width) {
    const bool wider = !qFuzzyCompare(width, m_width);
    m_top = top;
    m_bottom = bottom;
    m_width = width;
    if (wider && !m_highlighter.isNull()) {
        m_highlighter->setRoom(width);
        if (m_hasPictures || m_hasTables) {
            m_highlighter->rehighlight(); // Both fit the width.
        }
    }
    m_refresh.start();
}

void NoteView::contentsChanged() {
    m_refresh.start();
    m_describe.start();
}

void NoteView::typed() {
    const QTextBlock block = m_document.isNull() ? QTextBlock() : m_document->findBlock(m_position);
    if (isMarkdown() && block.text().trimmed().startsWith(u'|')) {
        m_tableAt = m_position;
    }
}

// After any change: what is folded, what is found and what is drawn.
void NoteView::refresh() {
    if (m_document.isNull()) {
        return;
    }
    hideLines();
    if (!m_search.words.isEmpty()) {
        if (const QList<qsizetype> finds = core::findInNote(text(), m_search); finds != m_finds) {
            m_finds = finds;
            emit findsChanged();
        }
    }
    markLines();
}

// Hidden lines stay in the text: they are saved, copied and found as all others.
void NoteView::hideLines() {
    if (m_folds.isEmpty() && m_filter == u"all" && !m_hidesLines) {
        return;
    }
    const QStringList texts = blockTexts();
    QList<bool> hidden(texts.size(), false);
    const auto foldCount = m_folds.size();
    m_folds.removeIf([&](const QTextCursor& fold) {
        const int line = fold.blockNumber();
        const qsizetype end = core::noteFoldEnd(texts, line);
        for (qsizetype at = line + 1; at <= end; ++at) {
            hidden[at] = true;
        }
        return end == line; // Nothing is under it any more.
    });
    if (m_filter != u"all") {
        int state = 0;
        for (qsizetype at = 0; at < texts.size(); ++at) {
            const core::NoteTasks tasks = core::countTasks(texts.at(at));
            const bool other = m_filter == u"open" ? tasks.done > 0 : tasks.all > tasks.done;
            hidden[at] = hidden.at(at) || (tasks.all > 0 && other && !core::inNoteCode(state));
            (void)core::noteSpans(texts.at(at), state);
        }
    }
    int from = -1;
    int to = -1;
    for (QTextBlock block = m_document->begin(); block.isValid(); block = block.next()) {
        if (block.isVisible() == hidden.at(block.blockNumber())) {
            from = from < 0 ? block.position() : from;
            to = block.position() + block.length();
        }
    }
    if (from >= 0) {
        QTextCursor cursor(m_document);
        cursor.beginEditBlock();
        for (QTextBlock block = m_document->findBlock(from);
             block.isValid() && block.position() < to; block = block.next()) {
            block.setVisible(!hidden.at(block.blockNumber()));
        }
        m_document->markContentsDirty(from, to - from);
        cursor.endEditBlock();
    }
    m_hidesLines = hidden.contains(true);
    if (foldCount != m_folds.size()) {
        emit foldsChanged();
    }
}

void NoteView::markLines() {
    QVariantList marks;
    m_hasPictures = false;
    m_hasTables = false;
    const QAbstractTextDocumentLayout* layout = m_document->documentLayout();
    const int at = layout->hitTest(QPointF(0, m_top), Qt::FuzzyHit);
    const QTextBlock first = at > 0 ? m_document->findBlock(at).previous() : QTextBlock();
    for (QTextBlock block = first.isValid() ? first : m_document->begin(); block.isValid();
         block = block.next()) {
        if (!block.isVisible()) {
            continue;
        }
        const QRectF place = layout->blockBoundingRect(block);
        if (place.top() > m_bottom) {
            break;
        }
        if (place.bottom() >= m_top) {
            markBlock(block, marks);
        }
    }
    if (marks != m_marks) {
        m_marks = marks;
        emit marksChanged();
    }
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one kind of mark after the other.
void NoteView::markBlock(const QTextBlock& block, QVariantList& marks) {
    const QRectF place = m_document->documentLayout()->blockBoundingRect(block);
    const QTextLine first = block.layout()->lineAt(0);
    if (!first.isValid() || m_highlighter.isNull()) {
        return;
    }
    const QRectF line(place.x(), place.y() + first.y(), place.width(), first.height());
    const int at = block.position();
    if (isCode()) {
        QVariantMap number = markOf(u"number"_s, line, at);
        number[u"text"_s] = QString::number(block.blockNumber() + 1);
        marks.append(number);
        return;
    }
    if (!isMarkdown()) {
        return;
    }
    const QString text = block.text();
    int state = stateBefore(block);
    const bool inCode = core::inNoteCode(state);
    const QList<core::NoteSpan> spans = core::noteSpans(text, state);
    const bool signs = m_highlighter->style().signs;
    if (inCode || core::inNoteCode(state)) {
        QVariantMap code = markOf(u"code"_s, place, at);
        code[u"on"_s] = !inCode; // The first line, which starts a mark of its own.
        code[u"text"_s] = inCode ? QString() : text.trimmed().remove(u'`').remove(u'~').trimmed();
        addOrGrow(marks, code);
        return;
    }
    const auto xOf = [&](qsizetype column) {
        return place.x() + first.cursorToX(static_cast<int>(column));
    };
    const QTextBlock next = block.next();
    if (core::canFoldNote(text, next.isValid() ? next.text() : QString()) && next.isValid()) {
        QVariantMap fold = markOf(u"fold"_s, line, at);
        fold[u"on"_s] = std::ranges::any_of(
            m_folds, [&block](const QTextCursor& one) { return one.block() == block; });
        marks.append(fold);
    }
    if (signs) {
        return; // The signs themselves show.
    }
    for (const core::NoteSpan& span : spans) {
        if (span.kind == Kind::Rule && m_highlighter->line() != block.blockNumber()) {
            marks.append(markOf(u"rule"_s, line, at));
        } else if (span.kind == Kind::QuoteMark) {
            const core::NoteCallout callout = core::noteCallout(state);
            static const QStringList names{u"quote"_s, u"note"_s, u"tip"_s, u"warning"_s};
            QVariantMap quote = markOf(names.at(static_cast<int>(callout)), place, at);
            quote[u"on"_s] = std::ranges::any_of(
                spans, [](const core::NoteSpan& one) { return one.kind == Kind::Callout; });
            addOrGrow(marks, quote);
        } else if (span.kind == Kind::Table) {
            m_hasTables = true;
            QVariantMap table = markOf(u"table"_s, place, at);
            QVariantList columns;
            for (const qreal edge : NoteHighlighter::columnsOf(block)) {
                columns.append(edge);
            }
            table[u"on"_s] = !block.previous().text().trimmed().startsWith(u'|');
            table[u"columns"_s] = columns;
            // Not below the thin line with "---", which belongs to the first row.
            table[u"rows"_s] =
                core::isNoteTableRule(text) ? QVariantList() : QVariantList{place.top()};
            addOrGrow(marks, table);
        } else if (span.kind == Kind::ListMark &&
                   span.level != static_cast<int>(core::NoteListMark::Number)) {
            qsizetype sign = 0;
            while (text.at(sign).isSpace()) {
                ++sign;
            }
            const bool bullet = span.level == static_cast<int>(core::NoteListMark::Bullet);
            const QRectF spot(xOf(sign), line.y(), xOf(span.length) - xOf(sign), line.height());
            QVariantMap mark = markOf(bullet ? u"bullet"_s : u"box"_s, spot, at);
            mark[u"on"_s] = span.level == static_cast<int>(core::NoteListMark::Done);
            marks.append(mark);
        }
    }
    const QString target = core::notePicture(text);
    if (!target.isEmpty()) {
        m_hasPictures = true;
        const QSize size = pictureSize(target);
        if (!size.isEmpty() && m_highlighter->line() != block.blockNumber()) {
            QVariantMap picture = markOf(
                u"picture"_s, QRectF(place.topLeft(), QSizeF(size.width(), place.height())), at);
            picture[u"text"_s] = QUrl::fromLocalFile(picturePath(target)).toString();
            marks.append(picture);
        }
    }
}

QString NoteView::picturePath(const QString& target) const {
    return m_folder.isEmpty() ? QString() : core::noteImage(target, m_folder, m_root);
}

QSize NoteView::pictureSize(const QString& target) {
    constexpr int kHighest = 360;
    const QString path = picturePath(target);
    if (path.isEmpty() || m_width <= 0) {
        return {};
    }
    auto known = m_pictures.constFind(path);
    if (known == m_pictures.constEnd()) {
        known = m_pictures.insert(path, QImageReader(path).size());
    }
    const QSize size = known.value();
    const QSize room(static_cast<int>(m_width), kHighest);
    const bool fits = size.width() <= room.width() && size.height() <= room.height();
    return size.isEmpty() || fits ? size : size.scaled(room, Qt::KeepAspectRatio);
}

void NoteView::describe() {
    const QString all = text();
    m_words = core::countWords(all);
    m_characters = core::countCharacters(all);
    m_lines = m_document.isNull() ? 1 : m_document->blockCount();
    m_tasks = isMarkdown() ? core::countTasks(all) : core::NoteTasks();
    m_mistake.clear();
    m_mistakeAt = -1;
    if (m_kind == NoteKind::Json && !all.trimmed().isEmpty()) {
        if (const std::optional<core::JsonMistake> mistake = core::checkJson(all)) {
            const QStringView before = QStringView(all).first(mistake->at);
            m_mistakeAt = static_cast<int>(mistake->at);
            m_mistake = tr("Line %1, column %2: %3")
                            .arg(before.count(u'\n') + 1)
                            .arg(mistake->at - before.lastIndexOf(u'\n'))
                            .arg(mistakeText(mistake->kind));
        }
    }
    emit described();
}

void NoteView::cursorMoved(int position, int start, int end) {
    if (m_document.isNull()) {
        return;
    }
    if (start == end && m_document->characterCount() == m_length) {
        if (const int stop = stopAt(position, m_position); stop != position) {
            // Not now: the editor is in the middle of moving its cursor.
            QTimer::singleShot(0, this, [this, stop] { emit cursorWanted(stop); });
        }
    }
    m_length = m_document->characterCount(); // The revision grows with each new colour.
    m_position = position;
    const QTextBlock block = m_document->findBlock(position);
    m_line = block.blockNumber() + 1;
    m_column = position - block.position() + 1;
    m_chosen = qAbs(end - start);
    if (!block.isVisible() && m_filter == u"all") { // Found, gone to or undone in a fold.
        m_folds.removeIf([&](const QTextCursor& fold) {
            return core::noteFoldEnd(blockTexts(), fold.blockNumber()) >= block.blockNumber() &&
                   fold.blockNumber() < block.blockNumber();
        });
        m_refresh.start();
        emit foldsChanged();
    }
    if (m_tableAt >= 0 && start == end) {
        const QString all = text();
        if (!core::inOneTable(all, m_tableAt, position)) {
            const int table = std::exchange(m_tableAt, -1);
            // Not now: the editor is in the middle of moving its cursor.
            QTimer::singleShot(0, this, [this, table, revision = m_document->revision()] {
                if (m_document.isNull() || m_document->revision() != revision) {
                    return; // Perhaps another page by now.
                }
                (void)apply(core::alignNoteTable(text(), table));
                m_tableAt = -1;
            });
        }
    }
    if (isCode() && !m_highlighter.isNull()) {
        const auto [one, other] = start == end ? core::matchingBrackets(text(), position)
                                               : std::pair<qsizetype, qsizetype>(-1, -1);
        QTimer::singleShot(0, this,
                           [this, from = static_cast<int>(one), to = static_cast<int>(other)] {
                               if (!m_highlighter.isNull()) {
                                   m_highlighter->setBrackets(from, to);
                               }
                           });
    }
    if (!m_pressed && (!m_reveal.isActive() || m_reveal.interval() <= 0)) {
        m_reveal.start(0);
    }
    emit moved();
}

// Where the cursor goes, which was at `before`: never among hidden signs at the start of a line.
int NoteView::stopAt(int position, int before) const {
    const QTextBlock block = m_document->findBlock(position);
    if (!showsPictures() || !isMarkdown() || core::inNoteCode(stateBefore(block))) {
        return position;
    }
    const int signs = static_cast<int>(core::noteSignsLength(block.text()));
    if (position - block.position() >= signs) {
        return tableStop(position, before);
    }
    const bool back = position == before - 1 && block.previous().isValid();
    return block.position() + (back ? -1 : signs);
}

// The same in a table: only among the words of its cells.
int NoteView::tableStop(int position, int before) const {
    const QTextBlock block = m_document->findBlock(position);
    if (NoteHighlighter::columnsOf(block).isEmpty()) {
        return position;
    }
    const bool back = position == before - 1;
    const bool on = position == before + 1;
    const auto ends = [](const QTextBlock& row) { return core::noteCells(row.text()); };
    if (core::isNoteTableRule(block.text())) { // On from there, to the cell above or below.
        const QTextBlock other = position < before ? block.previous() : block.next();
        const QList<core::NoteCell> cells = ends(other);
        if (cells.isEmpty()) {
            return other.isValid() ? other.position() : position;
        }
        const core::NoteCell& cell = back ? cells.constLast() : cells.constFirst();
        return other.position() + static_cast<int>(back ? cell.to : cell.from);
    }
    const QList<core::NoteCell> cells = ends(block);
    const qsizetype column = position - block.position();
    const QString text = block.text();
    for (qsizetype at = 0; at < cells.size(); ++at) {
        const core::NoteCell& cell = cells.at(at);
        if (column < cell.from) {
            if (!back) {
                return block.position() + static_cast<int>(cell.from);
            }
            if (at > 0) {
                return block.position() + static_cast<int>(cells.at(at - 1).to);
            }
            return block.previous().isValid() ? block.position() - 1 : position;
        }
        const qsizetype bar = text.indexOf(u'|', cell.to);
        if (column <= cell.to || (!on && bar >= 0 && column <= bar)) {
            return block.position() + static_cast<int>(std::min(column, cell.to));
        }
    }
    if (on && block.next().isValid()) {
        return block.next().position();
    }
    return cells.isEmpty() ? position : block.position() + static_cast<int>(cells.constLast().to);
}

bool NoteView::inTable(int position) const {
    return !m_document.isNull() &&
           !NoteHighlighter::columnsOf(m_document->findBlock(position)).isEmpty();
}

bool NoteView::atCellEdge(int position, bool back) const {
    const QTextBlock block = m_document.isNull() ? QTextBlock() : m_document->findBlock(position);
    if (NoteHighlighter::columnsOf(block).isEmpty()) {
        return false;
    }
    const qsizetype column = position - block.position();
    const QList<core::NoteCell> cells = core::noteCells(block.text());
    return std::ranges::any_of(
        cells, [&](const core::NoteCell& cell) { return column == (back ? cell.from : cell.to); });
}

void NoteView::setPressed(bool pressed) {
    m_pressed = pressed;
    if (!pressed) { // A second click may follow.
        m_reveal.start(QGuiApplication::styleHints()->mouseDoubleClickInterval());
    }
}

void NoteView::setFocused(bool focused) {
    m_focused = focused;
    m_reveal.start(0);
}

QPoint NoteView::apply(const std::optional<core::NoteEdit>& edit) {
    if (!edit || m_document.isNull() || m_locked) {
        return kNothing;
    }
    if (edit->text != QStringView(text()).sliced(edit->from, edit->length)) {
        QTextCursor cursor(m_document);
        cursor.setPosition(static_cast<int>(edit->from));
        cursor.setPosition(static_cast<int>(edit->from + edit->length), QTextCursor::KeepAnchor);
        cursor.insertText(edit->text);
    }
    return {static_cast<int>(edit->selectionStart), static_cast<int>(edit->selectionEnd)};
}

std::optional<core::NoteEdit> NoteView::codeEdit(const QString& what, const QString& text,
                                                 qsizetype start, qsizetype end) const {
    const QString indent = core::codeIndent(text, widthOfTab());
    if (what == u"enter") {
        return core::newCodeLine(text, start, end, indent);
    }
    if (what == u"indent" || what == u"outdent") {
        return core::indentCode(text, start, end, indent, what == u"indent");
    }
    const core::CodeLanguage* language = core::languageOf(m_file);
    if (what == u"comment" && language != nullptr) {
        return core::commentCode(text, start, end, *language);
    }
    return std::nullopt;
}

std::optional<core::NoteEdit> NoteView::jsonEdit(const QString& what, const QString& text) {
    const QString indent = core::codeIndent(text, widthOfTab());
    std::optional<QString> changed;
    if (what == u"json-format") {
        changed = core::formatJson(text, indent);
    } else if (what == u"json-minify") {
        changed = core::minifyJson(text);
    } else if (what == u"json-sort") {
        changed = core::sortJson(text, indent);
    }
    if (!changed) {
        return std::nullopt; // The status bar says where the mistake is.
    }
    return core::NoteEdit{.from = 0, .length = text.size(), .text = *changed};
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one key after the other.
std::optional<core::NoteEdit> NoteView::editFor(const QString& what, qsizetype start,
                                                qsizetype end) {
    const QString all = text();
    if (what == u"lineUp" || what == u"lineDown") {
        return core::formatNote(all, start, end, what);
    }
    if (what.startsWith(u"json-")) {
        return m_kind == NoteKind::Json ? jsonEdit(what, all) : std::nullopt;
    }
    if (isCode()) {
        return codeEdit(what, all, start, end);
    }
    if (!isMarkdown()) {
        return std::nullopt;
    }
    const bool table = core::inOneTable(all, start, end);
    std::optional<core::NoteEdit> edit;
    if (what == u"enter") {
        edit = table ? core::addNoteRow(all, start) : core::noteShortcut(all, start, true);
        edit = edit ? edit : core::continueNote(all, start);
    } else if (what == u"space") {
        edit = core::noteShortcut(all, start, false);
    } else if (table && (what == u"indent" || what == u"outdent")) {
        edit = core::nextNoteCell(all, start, what == u"indent" ? 1 : -1);
    } else if (what == u"row") {
        edit = core::addNoteRow(all, start);
    } else if (what == u"column") {
        edit = core::addNoteColumn(all, start);
    } else if (what == u"row-gone") {
        edit = core::dropNoteRow(all, start);
    } else if (what == u"column-gone") {
        edit = core::dropNoteColumn(all, start);
    } else if (what == u"backspace") {
        return showsPictures() ? core::eraseNoteSigns(all, start) : std::nullopt;
    } else if (what.startsWith(u"block-")) {
        edit = core::changeNoteBlock(all, start, what.sliced(6));
    } else {
        return core::formatNote(all, start, end, what);
    }
    if (edit && table) {
        m_tableAt = static_cast<int>(edit->selectionStart);
    }
    return edit;
}

QPoint NoteView::format(const QString& what, int start, int end) {
    if (m_document.isNull() || m_locked) {
        return kNothing;
    }
    const qsizetype size = m_document->characterCount() - 1;
    const auto from = std::clamp<qsizetype>(std::min(start, end), 0, size);
    const auto to = std::clamp<qsizetype>(std::max(start, end), 0, size);
    const QPoint chosen = apply(editFor(what, from, to));
    if (what == u"toggleTask" && chosen != kNothing && m_kind == NoteKind::Tasks &&
        preferences::value("notesSinkDone", false).toBool()) {
        const QPoint sunk = apply(core::sinkDoneTasks(text(), from));
        return sunk == kNothing ? chosen : sunk;
    }
    return chosen;
}

QPoint NoteView::pasteLink(int start, int end) {
    const QMimeData* data = QGuiApplication::clipboard()->mimeData();
    if (!isMarkdown() || m_document.isNull() || start == end || data == nullptr ||
        !data->hasText()) {
        return kNothing;
    }
    return apply(core::linkTo(text(), std::min(start, end), std::max(start, end), data->text()));
}

QPoint NoteView::blockAt(int position) const {
    const core::NoteBlock block = core::noteBlockAt(text(), position);
    return {static_cast<int>(block.from), static_cast<int>(block.to)};
}

QPoint NoteView::moveBlock(int position, int to) {
    return apply(core::moveNoteBlock(text(), position, to));
}

void NoteView::copyBlock(int position) const {
    const QString all = text();
    const core::NoteBlock block = core::noteBlockAt(all, position);
    QGuiApplication::clipboard()->setText(all.sliced(block.from, block.to - block.from));
}

void NoteView::copyCode(int position) const {
    const QString all = text();
    const core::NoteBlock block = core::noteBlockAt(all, position);
    QStringList lines = all.sliced(block.from, block.to - block.from).split(u'\n');
    lines.removeFirst(); // The "```" with the language.
    if (!lines.isEmpty() && lines.constLast().trimmed().startsWith(all.at(block.from))) {
        lines.removeLast();
    }
    QGuiApplication::clipboard()->setText(lines.join(u'\n'));
}

QPoint NoteView::setCodeLanguage(int position, const QString& language) {
    const QTextBlock block = m_document.isNull() ? QTextBlock() : m_document->findBlock(position);
    const QString line = block.text();
    qsizetype signs = 0;
    while (signs < line.size() && (line.at(signs) == u'`' || line.at(signs) == u'~')) {
        ++signs;
    }
    if (signs < 3) {
        return kNothing;
    }
    const qsizetype from = block.position() + signs;
    return apply(core::NoteEdit{.from = from,
                                .length = line.size() - signs,
                                .text = language,
                                .selectionStart = from + language.size(),
                                .selectionEnd = from + language.size()});
}

bool NoteView::showsPictures() const {
    return !m_highlighter.isNull() && !m_highlighter->style().signs;
}

QList<int> NoteView::folds() const {
    QList<int> lines;
    for (const QTextCursor& fold : m_folds) {
        lines.append(fold.blockNumber());
    }
    return lines;
}

void NoteView::setFolds(const QList<int>& lines) {
    m_folds.clear();
    if (m_document.isNull()) {
        return;
    }
    for (const int line : lines) {
        if (const QTextBlock block = m_document->findBlockByNumber(line); block.isValid()) {
            m_folds.append(QTextCursor(block));
        }
    }
    m_refresh.start();
}

void NoteView::toggleFold(int position) {
    if (m_document.isNull()) {
        return;
    }
    const QTextBlock block = m_document->findBlock(position);
    const bool was =
        m_folds.removeIf([&block](const QTextCursor& fold) { return fold.block() == block; }) > 0;
    if (!was) {
        m_folds.append(QTextCursor(block));
    }
    m_refresh.start();
    emit foldsChanged();
}

void NoteView::foldAll(bool fold) {
    m_folds.clear();
    if (fold && !m_document.isNull() && isMarkdown()) {
        const QList<core::NoteHeading> headings = core::noteHeadings(text());
        for (const core::NoteHeading& heading : headings) {
            if (heading.line > 0) { // The page's title stays open.
                m_folds.append(QTextCursor(m_document->findBlockByNumber(heading.line)));
            }
        }
    }
    m_refresh.start();
    emit foldsChanged();
}

void NoteView::setFilter(const QString& filter) {
    if (filter != m_filter) {
        m_filter = filter;
        m_refresh.start();
        emit filterChanged();
    }
}

int NoteView::lineStart(int line) const {
    if (m_document.isNull()) {
        return 0;
    }
    return m_document->findBlockByNumber(std::clamp(line - 1, 0, m_document->blockCount() - 1))
        .position();
}

int NoteView::startOf(int position) const {
    return m_document.isNull() ? 0 : m_document->findBlock(position).position();
}

QVariantList NoteView::headings() const {
    QVariantList result;
    if (!isMarkdown()) {
        return result;
    }
    const QList<core::NoteHeading> headings = core::noteHeadings(text());
    for (const core::NoteHeading& heading : headings) {
        result.append(QVariantMap{{u"title"_s, heading.title},
                                  {u"level"_s, heading.level},
                                  {u"at"_s, lineStart(heading.line + 1)}});
    }
    return result;
}

int NoteView::linkStart(int position) const {
    if (m_document.isNull() || !isMarkdown()) {
        return -1;
    }
    const QTextBlock block = m_document->findBlock(position);
    const QString before = block.text().first(position - block.position());
    const qsizetype open = before.lastIndexOf(u"[["_s);
    return open < 0 || before.indexOf(u']', open) >= 0 || before.indexOf(u'|', open) >= 0
               ? -1
               : block.position() + static_cast<int>(open);
}

QString NoteView::pageAt(int position) const {
    if (m_document.isNull() || !isMarkdown()) {
        return {};
    }
    const QTextBlock block = m_document->findBlock(position);
    int state = stateBefore(block);
    const QList<core::NoteSpan> spans = core::noteSpans(block.text(), state);
    const int column = position - block.position();
    const auto page = std::ranges::find_if(spans, [column](const core::NoteSpan& span) {
        return span.kind == Kind::Page && column >= span.start &&
               column <= span.start + span.length;
    });
    return page == spans.end() ? QString() : page->target.trimmed();
}

QString NoteView::linkAt(int position) const {
    if (m_document.isNull()) {
        return {};
    }
    const QTextBlock block = m_document->findBlock(position);
    return core::noteLink(block.text(), position - block.position());
}

void NoteView::search(const QString& words, bool matchCase, bool wholeWord) {
    m_search = {.words = words, .matchCase = matchCase, .wholeWord = wholeWord};
    m_finds = core::findInNote(text(), m_search);
    if (!m_highlighter.isNull()) {
        m_highlighter->setSearch(m_search);
    }
    emit findsChanged();
}

QPoint NoteView::next(int from, bool back) {
    if (m_refresh.isActive()) { // The text changed just now.
        m_finds = core::findInNote(text(), m_search);
        emit findsChanged();
    }
    if (m_finds.isEmpty()) {
        return kNothing;
    }
    const auto after = std::ranges::find_if(m_finds, [from](qsizetype at) { return at >= from; });
    qsizetype index = after - m_finds.begin();
    index = back ? index - 1 : index;
    index = (index + m_finds.size()) % m_finds.size(); // Round the end.
    const auto start = static_cast<int>(m_finds.at(index));
    return {start, start + static_cast<int>(m_search.words.size())};
}

int NoteView::findNumber(int position) const {
    return static_cast<int>(m_finds.indexOf(position)) + 1;
}

QPoint NoteView::replaceAll(const QString& with) {
    return apply(core::replaceInNote(text(), m_search, with));
}

} // namespace daylayer::app
