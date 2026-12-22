// SPDX-License-Identifier: GPL-3.0-or-later
// The files behind the notes window: text files written again as they were, tabs that come back,
// types, and pages inside pages with their links.
#include "core/notes/note_kind.h"
#include "core/notes/note_pages.h"
#include "core/notes/note_store.h"
#include "core/notes/note_tabs.h"
#include "core/notes/text_file.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QTemporaryDir>
#include <QTest>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

void write(const QString& path, const QByteArray& bytes) {
    QVERIFY(QDir().mkpath(QFileInfo(path).path()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(bytes), bytes.size());
}

QByteArray contents(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("(gone)");
}

NoteTab tabOf(const QString& file, const QString& path = {}) {
    NoteTab tab;
    tab.file = file;
    tab.path = path;
    return tab;
}

Note noteOf(const QString& file, const QString& title, const QString& text = {}) {
    return {.file = file, .title = title, .text = text, .modified = {}};
}

} // namespace

class TestNoteFiles : public QObject {
    Q_OBJECT

private slots:
    static void keepsEveryByte_data() {
        QTest::addColumn<QByteArray>("bytes");
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("ends");
        QTest::addColumn<QString>("encoding");
        const auto row = [](const char* name, const QByteArray& bytes, const QString& text,
                            const QString& ends, const QString& encoding) {
            QTest::newRow(name) << bytes << text << ends << encoding;
        };
        row("empty", "", {}, u"LF"_s, u"UTF-8"_s);
        row("linux", "a\nb\n", u"a\nb\n"_s, u"LF"_s, u"UTF-8"_s);
        row("windows", "a\r\nb\r\n", u"a\nb\n"_s, u"CRLF"_s, u"UTF-8"_s);
        row("old mac", "a\rb", u"a\nb"_s, u"CR"_s, u"UTF-8"_s);
        row("mixed", "a\r\nb\nc\r", u"a\nb\nc\n"_s, u"Mixed"_s, u"UTF-8"_s);
        row("mark",
            "\xEF\xBB\xBF"
            "a\n",
            u"a\n"_s, u"LF"_s, u"UTF-8 BOM"_s);
        row("utf-16 le", QByteArray::fromHex("fffe61000d000a006200"), u"a\nb"_s, u"CRLF"_s,
            u"UTF-16 LE"_s);
        row("utf-16 be", QByteArray::fromHex("feff0061000a"), u"a\n"_s, u"LF"_s, u"UTF-16 BE"_s);
        row("latin", "caf\xE9\r\n", u"café\n"_s, u"CRLF"_s, u"Latin-1"_s);
        // Unicode's own line separator: the editor breaks the line there.
        row("separator",
            "a\xE2\x80\xA8"
            "b\n",
            u"a\nb\n"_s, u"Mixed"_s, u"UTF-8"_s);
    }
    static void keepsEveryByte() {
        QFETCH(const QByteArray, bytes);
        QFETCH(const QString, text);
        QFETCH(const QString, ends);
        QFETCH(const QString, encoding);
        const auto file = decodeText(bytes);
        QVERIFY(file.has_value());
        const TextFile read = file.value_or(TextFile());
        QCOMPARE(read.text, text);
        QCOMPARE(lineEndName(read.raw), ends);
        QCOMPARE(encodingName(read.encoding), encoding);
        QCOMPARE(encodeText(withLineEnds(read.raw, read.text), read.encoding), bytes);
    }

    static void refusesWhatIsNoText() {
        QVERIFY(!decodeText(QByteArray("a\0b", 3)));
        QVERIFY(!decodeText(QByteArray("\x89PNG\r\n\x1a\n", 8)));
        QVERIFY(!decodeText(QByteArray::fromHex("fffe610000"))); // Half a character.
        QVERIFY(!encodeText(u"5 €"_s, TextEncoding::Latin1));    // Latin-1 has no such sign.
        const QTemporaryDir dir;
        write(dir.filePath(u"a.txt"_s), "12345");
        QVERIFY(readTextFile(dir.filePath(u"a.txt"_s), 5).has_value());
        QVERIFY(!readTextFile(dir.filePath(u"a.txt"_s), 4));
        QVERIFY(!readTextFile(dir.path(), 100));
        QVERIFY(!readTextFile(u"/dev/zero"_s, 100));
    }

    static void newLinesGetTheUsualEnd() {
        QCOMPARE(withLineEnds(u"a\r\nb\r\nc\r\n"_s, u"a\nx\nb\nc\n"_s), u"a\r\nx\r\nb\r\nc\r\n"_s);
        QCOMPARE(withLineEnds(u"a\r\nb\nc"_s, u"a\nb\nc\nd"_s), u"a\r\nb\nc\r\nd"_s);
        QCOMPARE(withLineEnds(u"a\r\nb\nc"_s, u"c"_s), u"c"_s);
        QCOMPARE(withLineEnds({}, u"a\nb"_s), u"a\nb"_s);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void tabsComeBack() {
        NoteTabs tabs;
        QCOMPARE(tabs.all().size(), 1);
        tabs.current() = tabOf(u"a.md"_s);
        NoteTab other = tabOf({}, u"/tmp/b.txt"_s);
        other.draft = newDraftName();
        other.cursor = 7;
        other.folds = {1, 4};
        tabs.add(other);
        tabs.add(tabOf(u"c.md"_s));
        QCOMPARE(tabs.at(), 2);
        tabs.choose(1);
        const NoteTabs back = NoteTabs::fromJson(tabs.toJson());
        QCOMPARE(back.all(), tabs.all());
        QCOMPARE(back.at(), 1);
        tabs.move(1, 0);
        QCOMPARE(tabs.current(), other);
        QCOMPARE(tabs.at(), 0);
        tabs.close(2); // c.md
        QCOMPARE(tabs.current(), other);
        tabs.renamed(u"c.md"_s, u"d.md"_s); // Also one that was closed.
        QVERIFY(tabs.reopen());
        QCOMPARE(tabs.current().file, u"d.md"_s);
        QVERIFY(!tabs.reopen());
        tabs.close(0);
        tabs.close(0);
        tabs.close(0);
        QCOMPARE(tabs.all().size(), 1);
        QVERIFY(tabs.current().isNew());
    }

    // Settings are a file that anything can write.
    static void draftsStayInTheirFolder() {
        QVERIFY(isDraftName(newDraftName()));
        QVERIFY(!isDraftName(u"../../.bashrc"_s));
        QByteArray json("{'tabs':[{'path':'/a','draft':'../b.txt','cursor':-3,'ending':'exe'}]}");
        const NoteTabs tabs = NoteTabs::fromJson(json.replace('\'', '"'));
        QCOMPARE(tabs.current().path, u"/a"_s);
        QCOMPARE(tabs.current().draft, QString());
        QCOMPARE(tabs.current().cursor, 0);
        QCOMPARE(tabs.current().ending, u"md"_s);
        QCOMPARE(NoteTabs::fromJson("no JSON").all().size(), 1);
    }

    static void knowsTheTypes() {
        const QString list = u"# Shopping\n\n- [ ] milk\n- [x] tea"_s;
        QCOMPARE(noteKind(u"a.md"_s, list, {}), NoteKind::Tasks);
        QCOMPARE(noteKind(u"a.md"_s, list, u"page"_s), NoteKind::Page);
        QCOMPARE(noteKind(u"a.md"_s, list, u"markdown"_s), NoteKind::Markdown);
        QCOMPARE(noteKind(u"a.md"_s, u"text"_s, {}), NoteKind::Page);
        QCOMPARE(noteKind(u"a.txt"_s, list, {}), NoteKind::Plain);
        QCOMPARE(noteKind(u"a.json"_s, {}, {}), NoteKind::Json);
        QCOMPARE(noteKind(u"a.py"_s, {}, {}), NoteKind::Code);
        QVERIFY(isNoteFile(u"Trip/a.PY"_s));
        QVERIFY(!isNoteFile(u"a.png"_s));
        QVERIFY(!isNoteFile(u".md"_s));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void movesPagesWithThoseInside() {
        const QTemporaryDir dir;
        NoteStore store;
        store.setFolder(dir.path());
        write(dir.filePath(u"Trip.md"_s), "# Trip");
        write(dir.filePath(u"Trip/Packing.md"_s), "# Packing");
        write(dir.filePath(u"Trip/data.json"_s), "{}");
        write(dir.filePath(u"a.bin"_s), "x");
        QCOMPARE(store.notes().size(), 3);
        QCOMPARE(store.rename(u"Trip.md"_s, u"A/B: Journey"_s), u"A B Journey.md"_s);
        QCOMPARE(contents(dir.filePath(u"A B Journey/Packing.md"_s)), "# Packing");
        QCOMPARE(store.move(u"A B Journey.md"_s, u"A B Journey"_s), QString()); // Into itself.
        QCOMPARE(store.move(u"A B Journey/Packing.md"_s, {}), u"Packing.md"_s);
        // A name that is taken gets a number; nothing is written over.
        write(dir.filePath(u"Other.md"_s), "other");
        QCOMPARE(store.rename(u"Packing.md"_s, u"Other"_s), u"Other 2.md"_s);
        QCOMPARE(contents(dir.filePath(u"Other.md"_s)), "other");
        QCOMPARE(store.retype(u"Other 2.md"_s, u"txt"_s), u"Other 2.txt"_s);
        QCOMPARE(contents(dir.filePath(u"Other 2.txt"_s)), "# Packing");
        write(dir.filePath(u"Other 2.md"_s), "new");
        QCOMPARE(store.retype(u"Other 2.txt"_s, u"md"_s), u"Other 2 2.md"_s);
        QCOMPARE(contents(dir.filePath(u"Other 2.md"_s)), "new");
        const NoteStore::Saved inside = store.save({}, u"[]"_s, {}, u"New/Deep"_s, u"json"_s);
        QVERIFY(inside.ok && inside.file.startsWith(u"New/Deep/Note ") &&
                inside.file.endsWith(u".json"));
    }

    // The folder with everyone's pictures stays when a page of that name moves.
    static void picturesStay() {
        const QTemporaryDir dir;
        NoteStore store;
        store.setFolder(dir.path());
        write(dir.filePath(u"pictures.md"_s), "a");
        write(dir.filePath(u"pictures/b.png"_s), "b");
        QCOMPARE(store.rename(u"pictures.md"_s, u"Photos"_s), u"Photos.md"_s);
        QCOMPARE(contents(dir.filePath(u"pictures/b.png"_s)), "b");
    }

    static void staysInTheFolder() {
        const QTemporaryDir dir;
        const QTemporaryDir other;
        write(other.filePath(u"secret.md"_s), "secret");
        QVERIFY(QFile::link(other.path(), dir.filePath(u"out"_s)));
        QVERIFY(QFile::link(other.filePath(u"secret.md"_s), dir.filePath(u"link.md"_s)));
        NoteStore store;
        store.setFolder(dir.path());
        for (const QString& file : {u"../x.md"_s, u"a/../../x.md"_s, u"/etc/passwd"_s, u".."_s,
                                    u"out/secret.md"_s, u"link.md"_s, QString()}) {
            QCOMPARE(store.path(file), QString());
            QVERIFY(!store.read(file));
        }
        QVERIFY(store.notes().isEmpty());
        QVERIFY(!store.save(u"out/secret.md"_s, u"x"_s, u"secret"_s).ok);
        QCOMPARE(contents(other.filePath(u"secret.md"_s)), "secret");
    }

    static void savesAsTheFileWas() {
        const QTemporaryDir dir;
        NoteStore store;
        store.setFolder(dir.path());
        write(dir.filePath(u"a.txt"_s), "caf\xE9\r\nb\r\n");
        QCOMPARE(store.read(u"a.txt"_s), u"café\nb\n"_s);
        QVERIFY(store.save(u"a.txt"_s, u"café\nb\nc"_s, u"café\nb\n"_s).ok);
        QCOMPARE(contents(dir.filePath(u"a.txt"_s)), "caf\xE9\r\nb\r\nc");
        // With a sign that Latin-1 lacks it becomes UTF-8.
        QVERIFY(store.save(u"a.txt"_s, u"5 €"_s, u"café\nb\nc"_s).ok);
        QCOMPARE(contents(dir.filePath(u"a.txt"_s)), u"5 €"_s.toUtf8());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void linksFollowPages() {
        const QString text = u"see [[Trip/Packing]] and [[packing|my list]]\n`[[Packing]]`"_s;
        const QList<PageLink> links = pageLinks(text);
        QCOMPARE(links.size(), 2);
        QCOMPARE(links.at(1).page, u"packing"_s);
        QCOMPARE(text.sliced(links.at(1).start, links.at(1).length), u"packing"_s);
        const QList<Note> before{noteOf(u"Trip.md"_s, u"A"_s), noteOf(u"Trip/Packing.md"_s, u"B"_s),
                                 noteOf(u"Home.md"_s, u"C"_s, text)};
        QList<Note> after = before;
        after[1].file = u"Trip/Bags.md"_s;
        QCOMPARE(findPage(u"b"_s, before), u"Trip/Packing.md"_s); // By its title.
        QCOMPARE(findPage(u"Nowhere"_s, before), QString());
        QCOMPARE(linkedFrom(u"Trip/Packing.md"_s, before).size(), 1);
        const QMap<QString, QString> moved{{u"Trip/Packing.md"_s, u"Trip/Bags.md"_s}};
        QCOMPARE(relinked(text, moved, before, after),
                 u"see [[Bags]] and [[Bags|my list]]\n`[[Packing]]`"_s);
        // Two pages of one name: the link says which.
        after.append(noteOf(u"Bags.md"_s, u"D"_s));
        QCOMPARE(pageName(u"Trip/Bags.md"_s, after), u"Trip/Bags"_s);
        QCOMPARE(pageName(u"Bags.md"_s, after), u"Bags"_s);
    }

    static void showsPagesAsATree() {
        const QList<Note> notes{noteOf(u"b.md"_s, u"b"_s), noteOf(u"Trip/x.md"_s, u"x"_s),
                                noteOf(u"Trip/y.txt"_s, u"y.txt"_s),
                                noteOf(u"Trip.md"_s, u"🧳 Journey"_s)};
        const QList<NotePage> shut = pageTree(notes, {});
        QCOMPARE(shut.size(), 2);
        QCOMPARE(shut.at(1).title, u"Journey"_s);
        QCOMPARE(shut.at(1).icon, u"🧳"_s);
        QVERIFY(shut.at(1).hasInside && !shut.at(1).isOpen);
        const QList<NotePage> open = pageTree(notes, {u"Trip"_s});
        QCOMPARE(open.size(), 4);
        QCOMPARE(open.at(2).file, u"Trip/x.md"_s);
        QCOMPARE(open.at(2).depth, 1);
        QCOMPARE(open.at(3).file, u"Trip/y.txt"_s);
    }

    static void bringsPagesInsideBack() {
        const QTemporaryDir dir;
        qputenv("XDG_DATA_HOME", dir.path().toUtf8());
        const QString notes = dir.filePath(u"Notes"_s);
        const QString trash = dir.filePath(u"Trash"_s);
        QVERIFY(QDir().mkpath(notes));
        const auto info = [&notes](const QString& file) {
            return "[Trash Info]\nPath=" + (notes + u'/' + file).toUtf8() +
                   "\nDeletionDate=2026-12-22T10:00:00\n";
        };
        write(trash + u"/files/Trip.md"_s, "# Trip");
        write(trash + u"/info/Trip.md.trashinfo"_s, info(u"Trip.md"_s));
        write(trash + u"/files/Trip/Packing.md"_s, "# Packing");
        write(trash + u"/info/Trip.trashinfo"_s, info(u"Trip"_s));
        NoteStore store;
        store.setFolder(notes);
        const QList<NoteStore::Deleted> deleted = store.deleted();
        QCOMPARE(deleted.size(), 1);
        QCOMPARE(deleted.first().inside, u"Trip"_s);
        QCOMPARE(store.restore(deleted.first()), u"Trip.md"_s);
        QCOMPARE(store.read(u"Trip/Packing.md"_s), u"# Packing"_s);
        QVERIFY(store.deleted().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestNoteFiles)
#include "test_note_files.moc"
