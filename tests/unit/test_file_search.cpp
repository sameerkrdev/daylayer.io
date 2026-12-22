// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/files/file_search.h"

#include <QLocale>
#include <QTest>
#include <QVariantMap>

#include <tuple>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

class TestFileSearch : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates)); }

    void typesByEnding() {
        struct Case {
            FileType type;
            QString name;
            bool folder;
            bool fits;
        };
        const QList<Case> cases{
            {.type = FileType::Documents, .name = u"Report.PDF"_s, .folder = false, .fits = true},
            {.type = FileType::Images, .name = u"shot.png"_s, .folder = false, .fits = true},
            {.type = FileType::Videos, .name = u"clip.mkv"_s, .folder = false, .fits = true},
            {.type = FileType::Audio, .name = u"song.flac"_s, .folder = false, .fits = true},
            {.type = FileType::Archives, .name = u"backup.tar.gz"_s, .folder = false, .fits = true},
            {.type = FileType::Code, .name = u"main.cpp"_s, .folder = false, .fits = true},
            {.type = FileType::Images, .name = u"main.cpp"_s, .folder = false, .fits = false},
            {.type = FileType::Documents, .name = u"README"_s, .folder = false, .fits = false},
            {.type = FileType::Documents,
             .name = u".pdf"_s,
             .folder = false,
             .fits = false}, // A hidden name, no ending.
            {.type = FileType::Files, .name = u"README"_s, .folder = false, .fits = true},
            {.type = FileType::Folders, .name = u"photos.png"_s, .folder = true, .fits = true},
            {.type = FileType::Images, .name = u"photos.png"_s, .folder = true, .fits = false},
            {.type = FileType::Files, .name = u"Documents"_s, .folder = true, .fits = false},
            {.type = FileType::All, .name = u"Documents"_s, .folder = true, .fits = true},
        };
        for (const Case& test : cases) {
            QVERIFY2(hasType(test.type, test.name, test.folder) == test.fits,
                     qPrintable(test.name));
        }
        QCOMPARE(typeOfEnding(u"xyz"_s), FileType::Files);
    }

    void endingsInTheQuery() {
        FileQuery query = parseFileQuery(u"tax .pdf 2026"_s);
        QCOMPARE(query.words, u"tax 2026"_s);
        QCOMPARE(query.ending, u"pdf"_s);
        query = parseFileQuery(u"ext:.XCF logo"_s);
        QCOMPARE(query.words, u"logo"_s);
        QCOMPARE(query.ending, u"xcf"_s);
        query = parseFileQuery(u".config"_s); // Not a known ending: a hidden folder's name.
        QCOMPARE(query.words, u".config"_s);
        QVERIFY(query.ending.isEmpty());
    }

    void ignoreLikeGit() {
        IgnoreRules rules;
        rules.add(u"# notes\n*.log\n!keep.log\nbuild/\n/top.txt\ndocs/**/draft.md\n  \n"_s,
                  u"/p"_s);
        const QList<std::tuple<QString, bool, bool>> cases{
            {u"/p/a/run.log"_s, false, true},
            {u"/p/a/keep.log"_s, false, false},
            {u"/p/x/build"_s, true, true},
            {u"/p/x/build"_s, false, false}, // A file named build stays.
            {u"/p/top.txt"_s, false, true},
            {u"/p/sub/top.txt"_s, false, false}, // Anchored to its folder.
            {u"/p/docs/draft.md"_s, false, true},
            {u"/p/docs/a/b/draft.md"_s, false, true},
            {u"/q/run.log"_s, false, false}, // Outside its folder.
            {u"/p/notes"_s, false, false},
        };
        for (const auto& [path, folder, out] : cases) {
            QVERIFY2(rules.leavesOut(path, folder) == out, qPrintable(path));
        }
    }

    void ignoreWildcardsAndClasses() {
        IgnoreRules rules;
        rules.add(u"photo-?.jpg\nfile[0-9].txt\nv[!a].md\n/a/*/c\n"_s, {});
        QVERIFY(rules.leavesOut(u"/x/photo-1.jpg"_s, false));
        QVERIFY(!rules.leavesOut(u"/x/photo-12.jpg"_s, false));
        QVERIFY(rules.leavesOut(u"/x/file7.txt"_s, false));
        QVERIFY(!rules.leavesOut(u"/x/filex.txt"_s, false));
        QVERIFY(rules.leavesOut(u"/x/vb.md"_s, false));
        QVERIFY(!rules.leavesOut(u"/x/va.md"_s, false));
        QVERIFY(rules.leavesOut(u"/a/b/c"_s, true));
        QVERIFY(!rules.leavesOut(u"/a/b/d/c"_s, true)); // * stays inside one folder.
    }

    void leaveOutLineMatchesOnlyThatPath() {
        const QString home = u"/home/u"_s;
        const QString path = u"/home/u/Odd [1]*.txt"_s;
        const QString line = ignoreLine(path, home);
        QCOMPARE(line, u"~/Odd \\[1]\\*.txt"_s);
        IgnoreRules rules;
        rules.add(expandHome(line, home), {});
        QVERIFY(rules.leavesOut(path, false));
        QVERIFY(!rules.leavesOut(u"/home/u/Odd 1x.txt"_s, false));
        QVERIFY(!rules.leavesOut(u"/home/u/sub/Odd [1]*.txt"_s, false));
        QCOMPARE(ignoreLine(u"/media/disk/a"_s, home), u"/media/disk/a"_s);
        QCOMPARE(expandHome(u"a\n!~/b\n~/c"_s, home), u"a\n!/home/u/b\n/home/u/c"_s);
    }

    void folderUpFromTypedPath() {
        const QString home = u"/home/u"_s;
        QCOMPARE(folderUp(u"~/Documents/work/"_s, home), u"~/Documents/"_s);
        QCOMPARE(folderUp(u"~/Documents/wo"_s, home), u"~/Documents/"_s);
        QCOMPARE(folderUp(u"~/"_s, home), u"/home/"_s);
        QCOMPARE(folderUp(u"/etc/"_s, home), u"/"_s);
        QCOMPARE(folderUp(u"/"_s, home), QString());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    void captureFilters() {
        const QDate today(2026, 12, 22);
        QVERIFY(fitsCaptureQuery({}, u"Screenshot.png"_s, today, today));
        QVERIFY(fitsCaptureQuery(u"date:today shot"_s, u"Screenshot.png"_s, today, today));
        QVERIFY(!fitsCaptureQuery(u"date:today"_s, u"a.png"_s, today.addDays(-1), today));
        QVERIFY(fitsCaptureQuery(u"date:yesterday"_s, u"a.png"_s, today.addDays(-1), today));
        QVERIFY(fitsCaptureQuery(u"date:week"_s, u"a.png"_s, today.addDays(-6), today));
        QVERIFY(!fitsCaptureQuery(u"date:week"_s, u"a.png"_s, today.addDays(-7), today));
        QVERIFY(fitsCaptureQuery(u"name:Shot"_s, u"Screenshot.png"_s, today, today));
        QVERIFY(!fitsCaptureQuery(u"recording"_s, u"Screenshot.png"_s, today, today));
        QVERIFY(fitsCaptureQuery(u"text:invoice"_s, u"a.png"_s, today, today, u"Invoice 12"_s));
        QVERIFY(fitsCaptureQuery(u"invoice a.png"_s, u"a.png"_s, today, today, u"Invoice 12"_s));
        QVERIFY(!fitsCaptureQuery(u"text:a.png"_s, u"a.png"_s, today, today, u"Invoice 12"_s));
        QVERIFY(!fitsCaptureQuery(u"name:invoice"_s, u"a.png"_s, today, today, u"Invoice 12"_s));
    }

    void metadataRows() {
        const QDateTime when(QDate(2026, 12, 22), QTime(9, 5));
        FileFacts facts;
        facts.name = u"shot.png"_s;
        facts.where = u"~/Pictures"_s;
        facts.kind = u"PNG image"_s;
        facts.size = 2'400'000;
        facts.dimensions = QSize(1920, 1080);
        facts.created = when;
        facts.modified = when;
        const QVariantList file = fileMetadata(facts);
        QStringList labels;
        for (const QVariant& row : file) {
            labels << row.toMap().value(u"label"_s).toString();
        }
        QCOMPARE(labels, (QStringList{u"Name"_s, u"Where"_s, u"Kind"_s, u"Size"_s, u"Dimensions"_s,
                                      u"Created"_s, u"Modified"_s}));
        QCOMPARE(file.at(3).toMap().value(u"value"_s).toString(), u"2.4 MB"_s);
        QCOMPARE(file.at(4).toMap().value(u"value"_s).toString(), u"1920 × 1080"_s);
        QVERIFY(file.at(6).toMap().value(u"value"_s).toString().contains(u"9:05"_s));

        // A folder: how many items, no size; a date that is not known is left out.
        FileFacts folderFacts;
        folderFacts.name = u"Pictures"_s;
        folderFacts.kind = u"Folder"_s;
        folderFacts.items = 1;
        folderFacts.modified = when;
        const QVariantList folder = fileMetadata(folderFacts);
        QCOMPARE(folder.size(), 4);
        QCOMPARE(folder.at(2).toMap().value(u"label"_s).toString(), u"Contains"_s);
        QCOMPARE(folder.at(2).toMap().value(u"value"_s).toString(), u"1 item"_s);
    }
};

QTEST_GUILESS_MAIN(TestFileSearch)
#include "test_file_search.moc"
