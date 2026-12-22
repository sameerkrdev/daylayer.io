// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notes/note_store.h"
#include "core/notes/note_text.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

// `marked` has "|" at the cursor or at both ends of the selection. The same for the result.
QString formatted(QString marked, const QString& what) {
    const qsizetype start = marked.indexOf(u'|');
    marked.remove(start, 1);
    const qsizetype second = marked.indexOf(u'|');
    const qsizetype end = second < 0 ? start : second;
    if (second >= 0) {
        marked.remove(second, 1);
    }
    const auto edit =
        what == u"enter" ? continueNote(marked, start) : formatNote(marked, start, end, what);
    if (!edit) {
        return u"none"_s;
    }
    marked.replace(edit->from, edit->length, edit->text);
    marked.insert(edit->selectionEnd, u'|');
    if (edit->selectionStart != edit->selectionEnd) {
        marked.insert(edit->selectionStart, u'|');
    }
    return marked;
}

void write(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(bytes), bytes.size());
}

QByteArray contents(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("(gone)");
}

} // namespace

class TestNotes : public QObject {
    Q_OBJECT

private slots:
    static void formats_data() {
        QTest::addColumn<QString>("before");
        QTest::addColumn<QString>("what");
        QTest::addColumn<QString>("after");
        const auto row = [](const char* before, const char* what, const char* after) {
            QTest::newRow(qPrintable(QString::fromUtf8(what) + u": " + QString::fromUtf8(before)))
                << QString::fromUtf8(before) << QString::fromUtf8(what) << QString::fromUtf8(after);
        };
        row("a |word| b", "bold", "a **|word|** b");
        row("a **|word|** b", "bold", "a |word| b");
        row("a |**word**| b", "bold", "a |word| b");
        row("a wo|rd b", "bold", "a **wo|rd** b");
        row("a **wo|rd** b", "bold", "a wo|rd b");
        row("a |", "bold", "a **|**");
        row("a **|**", "bold", "a |");
        row("**|word|**", "italic", "***|word|***");
        row("***|word|***", "bold", "*|word|*");
        row("***|word|***", "italic", "**|word|**");
        row("a |word |b", "code", "a `|word|` b");
        row("|gone|", "strike", "~~|gone|~~");
        row("see |this| now", "link", "see [this](|) now");
        row("|https://a.example|", "link", "[|](https://a.example)");
        row("ti|tle", "heading1", "# ti|tle");
        row("# ti|tle", "heading2", "## ti|tle");
        row("## ti|tle", "heading2", "ti|tle");
        row("|", "tasks", "- [ ] |");
        row("|a\n\nb|", "numbers", "|1. a\n\n2. b|");
        row("|1. a\n2. b|", "bullets", "|- a\n- b|");
        row("|- a\n- b|", "bullets", "|a\nb|");
        row("x\n|a\nb\n|c", "quote", "x\n|> a\n> b|\nc");
        row("|> a\n> b|", "quote", "|a\nb|");
        row("a|b", "codeBlock", "```\na|b\n```");
        row("```\na|b\n```", "codeBlock", "a|b");
        row("- [ ] mi|lk", "toggleTask", "- [x] mi|lk");
        row("- [x] mi|lk", "toggleTask", "- [ ] mi|lk");
        row("|- [x] a\n- [ ] b|", "toggleTask", "|- [x] a\n- [x] b|");
        row("mi|lk", "toggleTask", "- [ ] mi|lk");
        row("a\nb|\nc", "lineUp", "b|\na\nc");
        row("a\nb|\nc", "lineDown", "a\nc\nb|");
        row("a|\nb", "lineUp", "none");
        row("a\nb|", "lineDown", "none");
        row("- a|", "indent", "    - a|");
        row("    - a|", "outdent", "- a|");
        row("plain|", "indent", "none");
        row("- a|", "enter", "- a\n- |");
        row("9. a|", "enter", "9. a\n10. |");
        row("- [x] a|b", "enter", "- [x] a\n- [ ] |b");
        row("- a\n- |", "enter", "- a\n|");
        row("> a|", "enter", "> a\n> |");
        row("|- a", "enter", "none");
        row("```\n- a|", "enter", "none");
        row("plain|", "enter", "none");
    }
    static void formats() {
        QFETCH(const QString, before);
        QFETCH(const QString, what);
        QFETCH(const QString, after);
        QCOMPARE(formatted(before, what), after);
    }

    static void stylesNothingInsideCode() {
        int fence = 0;
        QCOMPARE(noteSpans(u"```cpp"_s, fence).size(), 1);
        QVERIFY(fence != 0);
        const QList<NoteSpan> inside = noteSpans(u"# **x**"_s, fence);
        QCOMPARE(inside.size(), 1);
        QCOMPARE(inside.first().kind, NoteSpan::Kind::CodeBlock);
        (void)noteSpans(u"~~~"_s, fence); // Not the sign it began with.
        QVERIFY(fence != 0);
        (void)noteSpans(u"```"_s, fence);
        QCOMPARE(fence, 0);
        QCOMPARE(plainNote(u"`**x**` https://a.example/x_y_z"_s),
                 u"**x** https://a.example/x_y_z"_s);
    }

    static void plainTextAndTitle() {
        QCOMPARE(plainNote(u"## A **bold** ***both*** [link](https://a.example)\n- [ ] ~~x~~\n"
                           "```\n# code\n```\n2 * 3 * 4 snake_case_name"_s),
                 u"A bold both link\n- [ ] x\n# code\n2 * 3 * 4 snake_case_name"_s);
        QCOMPARE(noteTitle(u"\n\n# Shopping **list**\n- milk"_s), u"Shopping list"_s);
        QCOMPARE(noteTitle(u"- [ ] milk"_s), u"milk"_s);
        QCOMPARE(noteTitle(u" \n"_s), QString());
    }

    static void counts() {
        QCOMPARE(countWords(u"Don't stop, 2 of us — ok?"_s), 6);
        QCOMPARE(countWords({}), 0);
        QCOMPARE(countCharacters(u"añ😀"_s), 3);
    }

    static void linksOpenOnlyWebAndMail() {
        QCOMPARE(noteLink(u"a [b](https://a.example/c) d"_s, 3), u"https://a.example/c"_s);
        QCOMPARE(noteLink(u"a [b](https://a.example/c) d"_s, 1), QString());
        QCOMPARE(noteLink(u"go to http://a.example."_s, 10), u"http://a.example"_s);
        QCOMPARE(noteLink(u"[b](file:///etc/passwd)"_s, 1), QString());
        QCOMPARE(noteLink(u"[b](javascript:alert)"_s, 1), QString());
    }

    static void showsLocalPicturesOnly() {
        const QTemporaryDir dir;
        write(dir.filePath(u"a b.png"_s), "x");
        write(dir.filePath(u"c.png"_s), "x");
        write(dir.filePath(u"c.txt"_s), "x");
        const QString text = u"![](<a b.png>) ![](a%20b.png)\n![x](file://"_s + dir.path() +
                             u"/c.png)\n![](https://a.example/c.png) ![](file://host/c.png)\n"
                             "![](c.txt) ![](gone.png)\n```\n![](c.png)\n```"_s;
        QCOMPARE(noteImages(text, dir.path()),
                 QStringList({dir.filePath(u"a b.png"_s), dir.filePath(u"c.png"_s)}));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only comparisons.
    static void savesAndNames() {
        const QTemporaryDir dir;
        NoteStore store;
        QVERIFY(!store.save({}, u"x"_s, {}).ok); // No folder.
        store.setFolder(dir.filePath(u"Notes"_s));
        QVERIFY(store.notes().isEmpty());
        const NoteStore::Saved first = store.save({}, u"# A/B: c\ntext"_s, {});
        QVERIFY(first.ok);
        QVERIFY(first.file.startsWith(u"Note "));
        QCOMPARE(store.read(first.file), u"# A/B: c\ntext"_s);
        const QString name = store.settleName(first.file, u"A/B: c"_s);
        QCOMPARE(name, u"A B c.md"_s);
        QCOMPARE(store.settleName(name, u"Other"_s), name); // Named already.
        const NoteStore::Saved second = store.save({}, u"A B c"_s, {});
        QCOMPARE(store.settleName(second.file, u"A B c"_s), u"A B c 2.md"_s);
        QCOMPARE(store.notes().size(), 2);
        QVERIFY(!store.read(u"../"_s + name + u"x"_s));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only comparisons.
    static void keepsWhatOthersWrote() {
        const QTemporaryDir dir;
        NoteStore store;
        store.setFolder(dir.path());
        write(store.path(u"a.md"_s), "one");
        const NoteStore::Saved mine = store.save(u"a.md"_s, u"one mine"_s, u"one"_s);
        QVERIFY(mine.ok);
        QVERIFY(mine.conflict.isEmpty());
        write(store.path(u"a.md"_s), "one theirs");
        const NoteStore::Saved both = store.save(u"a.md"_s, u"one mine too"_s, u"one mine"_s);
        QVERIFY(both.ok);
        QCOMPARE(contents(store.path(u"a.md"_s)), "one mine too");
        QCOMPARE(contents(store.path(both.conflict)), "one theirs");
        // A file that is not text any more is kept as it is, byte for byte.
        write(store.path(u"a.md"_s), "\xff\xfe\x01");
        QVERIFY(!store.read(u"a.md"_s));
        const NoteStore::Saved bytes = store.save(u"a.md"_s, u"x"_s, u"one mine too"_s);
        QCOMPARE(contents(store.path(bytes.conflict)), "\xff\xfe\x01");
        // Deleted elsewhere: written again.
        QVERIFY(QFile::remove(store.path(u"a.md"_s)));
        QVERIFY(store.save(u"a.md"_s, u"y"_s, u"x"_s).ok);
        QCOMPARE(contents(store.path(u"a.md"_s)), "y");
    }

    static void seesChangedFiles() {
        const QTemporaryDir dir;
        NoteStore store;
        store.setFolder(dir.path());
        write(store.path(u"a.md"_s), "one");
        QCOMPARE(store.notes().first().title, u"one"_s);
        write(store.path(u"a.md"_s), "longer");
        QCOMPARE(store.notes().first().title, u"longer"_s);
        write(store.path(u"b.txt"_s), "not a note");
        QCOMPARE(store.notes().size(), 1);
    }
};

QTEST_GUILESS_MAIN(TestNotes)
#include "test_notes.moc"
