// SPDX-License-Identifier: GPL-3.0-or-later
// What the notes window's keys and menus change in a text: find and replace, tables, JSON, code,
// blocks, tasks, icons and titles.
#include "core/notes/note_code.h"
#include "core/notes/note_find.h"
#include "core/notes/note_json.h"
#include "core/notes/note_table.h"
#include "core/notes/note_text.h"

#include <QTest>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

QString changed(QString text, const std::optional<NoteEdit>& edit) {
    return edit ? text.replace(edit->from, edit->length, edit->text) : u"none"_s;
}

QString chosen(const QString& text, const std::optional<NoteEdit>& edit) {
    return edit ? changed(text, edit)
                      .sliced(edit->selectionStart, edit->selectionEnd - edit->selectionStart)
                : u"none"_s;
}

// "'" for each quotation mark.
QString quoted(QString text) {
    return text.replace(u'\'', u'"');
}

} // namespace

class TestNoteEditing : public QObject {
    Q_OBJECT

private slots:
    static void findsAndReplaces() {
        const QString text = u"Cat cat concat"_s;
        QCOMPARE(findInNote(text, {.words = u"cat"_s}), QList<qsizetype>({0, 4, 11}));
        QCOMPARE(findInNote(text, {.words = u"cat"_s, .matchCase = true}),
                 QList<qsizetype>({4, 11}));
        QCOMPARE(findInNote(text, {.words = u"cat"_s, .wholeWord = true}),
                 QList<qsizetype>({0, 4}));
        QCOMPARE(findInNote(u"aaa"_s, {.words = u"aa"_s}), QList<qsizetype>({0}));
        QVERIFY(findInNote(text, {.words = {}}).isEmpty());
        QCOMPARE(changed(text, replaceInNote(text, {.words = u"cat"_s}, u"big cat"_s)),
                 u"big cat big cat conbig cat"_s);
        QVERIFY(!replaceInNote(text, {.words = u"dog"_s}, {}));
    }

    static void tables() {
        const QString text = u"x\n|a|b|\n|-|-:|\n|cc|d|\ny"_s;
        const QString lined = u"x\n| a   | b   |\n| --- | --: |\n| cc  | d   |\ny"_s;
        const qsizetype a = text.indexOf(u'a');
        const qsizetype d = lined.indexOf(u'd');
        QCOMPARE(changed(text, alignNoteTable(text, a)), lined);
        QVERIFY(!alignNoteTable(lined, d));
        QVERIFY(!alignNoteTable(u"|a|\n|b|"_s, 1)); // Lines with a "|", but no table.
        QCOMPARE(chosen(text, nextNoteCell(text, a, 1)), u"b"_s);
        QCOMPARE(chosen(lined, nextNoteCell(lined, d, -1)), u"cc"_s);
        QCOMPARE(changed(lined, nextNoteCell(lined, d, 1)),
                 u"x\n| a   | b   |\n| --- | --: |\n| cc  | d   |\n|     |     |\ny"_s);
        QCOMPARE(changed(lined, addNoteRow(lined, a)),
                 u"x\n| a   | b   |\n| --- | --: |\n|     |     |\n| cc  | d   |\ny"_s);
        QCOMPARE(changed(text, addNoteColumn(text, a)),
                 u"x\n| a   |     | b   |\n| --- | --- | --: |\n| cc  |     | d   |\ny"_s);
        QCOMPARE(changed(lined, dropNoteRow(lined, d)), u"x\n| a   | b   |\n| --- | --: |\ny"_s);
        QVERIFY(!dropNoteRow(lined, lined.indexOf(u'a')));
        QCOMPARE(changed(lined, dropNoteColumn(lined, d)), u"x\n| a   |\n| --- |\n| cc  |\ny"_s);
        const QString row = u"|  | *b* |x\\|y|"_s;
        QStringList cells;
        for (const NoteCell& cell : noteCells(row)) {
            cells << u"%1:"_s.arg(cell.from) + row.sliced(cell.from, cell.to - cell.from);
        }
        QCOMPARE(cells, QStringList({u"2:"_s, u"5:*b*"_s, u"10:x\\|y"_s}));
        QVERIFY(isNoteTableRule(u"| --- | :-: |"_s));
        QVERIFY(!isNoteTableRule(u"| --- | a |"_s));
        QVERIFY(inOneTable(text, a, text.indexOf(u'd')));
        QVERIFY(!inOneTable(text, a, 0));
        const QString bars = u"| a \\| b |\n| --- |"_s; // One cell.
        QCOMPARE(changed(bars, alignNoteTable(bars, 2)), u"| a \\| b |\n| ------ |"_s);
    }

    static void jsonMistakes_data() {
        QTest::addColumn<QString>("text");
        QTest::addColumn<int>("kind");
        QTest::addColumn<int>("at");
        using Kind = JsonMistake::Kind;
        const auto row = [](const char* text, Kind kind, int at) {
            QTest::newRow(text) << quoted(QString::fromUtf8(text)) << static_cast<int>(kind) << at;
        };
        row("{'a':1,}", Kind::Key, 7);
        row("[1,]", Kind::Value, 3);
        row("[1 2]", Kind::Comma, 3);
        row("{'a' 1}", Kind::Colon, 5);
        row("{a:1}", Kind::Key, 1);
        row("'abc", Kind::Text, 0);
        row("['a\nb']", Kind::Text, 1);
        row("[01]", Kind::Value, 1);
        row("[1}", Kind::Comma, 2);
        row("1 2", Kind::TooMuch, 2);
        row("[", Kind::End, 1);
        row("", Kind::End, 0);
    }
    static void jsonMistakes() {
        QFETCH(const QString, text);
        QFETCH(const int, kind);
        QFETCH(const int, at);
        const JsonMistake found = checkJson(text).value_or(JsonMistake{.at = -1});
        QCOMPARE(static_cast<int>(found.at), at);
        QCOMPARE(static_cast<int>(found.kind), kind);
        QVERIFY(!formatJson(text, u"  "_s));
        QVERIFY(!sortJson(text, u"  "_s));
    }

    // Numbers, signs and names that are there twice stay as they were typed.
    static void jsonStaysExact() {
        const QString text =
            quoted(u"{'b':12345678901234567890.10,'a':[1e5,{}],'b':'\\u00e9\\'', 'c':[]}"_s);
        const QString lines = quoted(u"{\n  'b': 12345678901234567890.10,\n  'a': [\n    1e5,\n"
                                     "    {}\n  ],\n  'b': '\\u00e9\\'',\n  'c': []\n}\n"_s);
        QVERIFY(!checkJson(text));
        QCOMPARE(formatJson(text, u"  "_s), lines);
        QCOMPARE(formatJson(lines, u"  "_s), lines);
        QCOMPARE(minifyJson(lines), QString(text).remove(u' '));
        QCOMPARE(minifyJson(sortJson(text, u"  "_s).value_or(QString())),
                 quoted(u"{'a':[1e5,{}],'b':12345678901234567890.10,'b':'\\u00e9\\'','c':[]}"_s));
        QCOMPARE(formatJson(u" true "_s, {}), u"true\n"_s);
        const auto deep = checkJson(QString(100'000, u'['));
        QCOMPARE(deep.value_or(JsonMistake()).kind, JsonMistake::Kind::TooDeep);
    }

    static void code() {
        const QString call = u"if x {}"_s;
        const NoteEdit line = newCodeLine(call, 6, 6, u"    "_s);
        QCOMPARE(changed(call, line), u"if x {\n    \n}"_s);
        QCOMPARE(line.selectionEnd, 11);
        QCOMPARE(changed(u"  a"_s, newCodeLine(u"  a"_s, 3, 3, u"  "_s)), u"  a\n  "_s);
        QCOMPARE(changed(u"ab"_s, indentCode(u"ab"_s, 1, 1, u"    "_s, true)), u"a   b"_s);
        QCOMPARE(changed(u"a\nb"_s, indentCode(u"a\nb"_s, 0, 3, u"  "_s, true)), u"  a\n  b"_s);
        QCOMPARE(changed(u"  a\n b"_s, indentCode(u"  a\n b"_s, 0, 6, u"  "_s, false)), u"a\nb"_s);
        QCOMPARE(codeIndent(u"a\n\tb"_s, 4), u"\t"_s);
        QCOMPARE(codeIndent(u"a"_s, 2), u"  "_s);
        QCOMPARE(matchingBrackets(u"a(b[c])"_s, 1), (std::pair<qsizetype, qsizetype>(1, 6)));
        QCOMPARE(matchingBrackets(u"a(b"_s, 1), (std::pair<qsizetype, qsizetype>(-1, -1)));
    }

    static void comments() {
        const CodeLanguage* python = languageOf(u"a.py"_s);
        const CodeLanguage* html = languageOf(u"a.html"_s);
        QVERIFY(python != nullptr && html != nullptr);
        const QString text = u"  a\n\n    b"_s;
        const QString off = u"  # a\n\n  #   b"_s;
        QCOMPARE(changed(text, commentCode(text, 0, text.size(), *python)), off);
        QCOMPARE(changed(off, commentCode(off, 0, off.size(), *python)), text);
        QCOMPARE(changed(u"a"_s, commentCode(u"a"_s, 0, 0, *html)), u"<!-- a -->"_s);
        QCOMPARE(changed(u"<!-- a -->"_s, commentCode(u"<!-- a -->"_s, 0, 0, *html)), u"a"_s);
    }

    static void blocks() {
        const QString text = u"> [!note]\n> b\n\n```py\nx\n\ny\n```\nend"_s;
        const qsizetype quote = text.indexOf(u'b');
        const qsizetype code = text.indexOf(u'x');
        const auto wordsAt = [&text](qsizetype at) {
            const NoteBlock block = noteBlockAt(text, at);
            return text.sliced(block.from, block.to - block.from);
        };
        QCOMPARE(wordsAt(quote), u"> [!note]\n> b"_s);
        QCOMPARE(wordsAt(code), u"```py\nx\n\ny\n```"_s);
        QCOMPARE(wordsAt(text.size()), u"end"_s);
        QCOMPARE(changed(text, moveNoteBlock(text, code, 0)),
                 u"```py\nx\n\ny\n```\n> [!note]\n> b\n\nend"_s);
        QCOMPARE(changed(text, moveNoteBlock(text, 0, text.size())),
                 u"\n```py\nx\n\ny\n```\nend\n> [!note]\n> b"_s);
        QCOMPARE(changed(text, moveNoteBlock(text, code, code)), u"none"_s);
        QCOMPARE(changed(u"a\nb"_s, changeNoteBlock(u"a\nb"_s, 0, u"duplicate"_s)), u"a\na\nb"_s);
        QCOMPARE(changed(u"a\nb"_s, changeNoteBlock(u"a\nb"_s, 0, u"delete"_s)), u"b"_s);
        QCOMPARE(changed(u"a\nb"_s, changeNoteBlock(u"a\nb"_s, 3, u"delete"_s)), u"a"_s);
        QCOMPARE(changed(u"a"_s, formatNote(u"a"_s, 0, 0, u"callout-tip"_s)), u"> [!tip]\n> a"_s);
        QCOMPARE(changed(u"> [!tip]\n> a"_s,
                         formatNote(u"> [!tip]\n> a"_s, 0, 12, u"callout-warning"_s)),
                 u"> [!warning]\n> a"_s);
        QCOMPARE(changed(u"## a"_s, formatNote(u"## a"_s, 4, 4, u"plain"_s)), u"a"_s);
    }

    static void tasks() {
        const QString text = u"- [x] a\n    - n\n- [ ] b\n\nz"_s;
        const QString sunk = u"- [ ] b\n- [x] a\n    - n\n\nz"_s;
        QCOMPARE(changed(text, sinkDoneTasks(text, 0)), sunk);
        QVERIFY(!sinkDoneTasks(sunk, 0));
        QVERIFY(!sinkDoneTasks(text, text.size()));
        const NoteTasks count = countTasks(text + u"\n```\n- [x] c\n```"_s);
        QCOMPARE(count.all, 2);
        QCOMPARE(count.done, 1);
        QVERIFY(isTaskList(u"# T\n\n- [ ] a"_s));
        QVERIFY(!isTaskList(text));
        QVERIFY(!isTaskList({}));
    }

    static void typesBlocks() {
        QCOMPARE(changed(u"[]"_s, noteShortcut(u"[]"_s, 2, false)), u"- [ ] "_s);
        QCOMPARE(changed(u"```js"_s, noteShortcut(u"```js"_s, 5, true)), u"```js\n\n```"_s);
        QVERIFY(!noteShortcut(u"```\n[]"_s, 6, false));    // In code.
        QVERIFY(!noteShortcut(u"```\nx\n```"_s, 3, true)); // It has its end.
        const QString text = u"see this"_s;
        QCOMPARE(changed(text, linkTo(text, 4, 8, u"https://a.example/x\n"_s)),
                 u"see [this](https://a.example/x)"_s);
        QVERIFY(!linkTo(text, 4, 8, u"javascript:alert(1)"_s));
        QVERIFY(!linkTo(text, 4, 4, u"https://a.example"_s));
    }

    static void folds() {
        const QStringList lines{u"# A"_s, u"b"_s, u"## C"_s, u"d"_s, u"# E"_s};
        QCOMPARE(noteFoldEnd(lines, 0), 3);
        QCOMPARE(noteFoldEnd(lines, 2), 3);
        QCOMPARE(noteFoldEnd(lines, 1), 1);
        QCOMPARE(noteFoldEnd(lines, 4), 4);
        QCOMPARE(noteFoldEnd({u"- a"_s, u"    - b"_s, u"- c"_s}, 0), 1);
        // "#" in code is no heading.
        QCOMPARE(noteFoldEnd({u"# A"_s, u"```"_s, u"# b"_s, u"```"_s, u"c"_s}, 0), 4);
    }

    static void iconsAndTitles() {
        QCOMPARE(noteIcon(u"🧳 Trip"_s), u"🧳"_s);
        QCOMPARE(noteIcon(u"Trip"_s), QString());
        QCOMPARE(changed(u"# Trip"_s, withNoteIcon(u"# Trip"_s, u"🧳"_s)), u"# 🧳 Trip"_s);
        QCOMPARE(changed(u"# 🧳 Trip"_s, withNoteIcon(u"# 🧳 Trip"_s, {})), u"# Trip"_s);
        QCOMPARE(changed(u"- a"_s, withNoteIcon(u"- a"_s, u"🧳"_s)), u"# 🧳 \n- a"_s);
        QCOMPARE(withNoteTitle(u"# 🧳 Trip\nx"_s, u"Journey"_s), u"# 🧳 Journey\nx"_s);
        QCOMPARE(withNoteTitle(u"plain"_s, u"T"_s), u"# T\n\nplain"_s);
    }
};

QTEST_GUILESS_MAIN(TestNoteEditing)
#include "test_note_editing.moc"
