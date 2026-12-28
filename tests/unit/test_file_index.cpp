// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher/file_index.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QTest>

#include <tuple>

using daylayer::app::FileHit;
using daylayer::app::FileIndex;

namespace {

void touch(const QString& path) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
}

// The hits for `query`, once the index has read the names and searched.
QList<FileHit> hitsFor(FileIndex& index, const QString& query,
                       daylayer::core::FileType type = daylayer::core::FileType::All) {
    QList<FileHit> hits;
    std::ignore = QTest::qWaitFor(
        [&] {
            hits = index.search(query, type);
            return !hits.isEmpty();
        },
        5000);
    return hits;
}

// Nothing for `query`, also once the search has had time to run.
bool neverFound(FileIndex& index, const QString& query,
                daylayer::core::FileType type = daylayer::core::FileType::All) {
    const bool before = index.search(query, type).isEmpty();
    QTest::qWait(200);
    return before && index.search(query, type).isEmpty();
}

void write(const QString& path, const QByteArray& text) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(text);
}

} // namespace

class TestFileIndex : public QObject {
    Q_OBJECT

    QTemporaryDir m_home;

private slots:
    void cleanupTestCase() { QSettings().clear(); }

    void initTestCase() {
        QCoreApplication::setOrganizationName(QStringLiteral("daylayer-test"));
        QVERIFY(m_home.isValid());
        qputenv("HOME", m_home.path().toUtf8()); // QDir::homePath() reads it each time.
        qputenv("XDG_CONFIG_HOME", m_home.filePath(".config").toUtf8());
        // The user's own, and this computer's drives, which would only make the test slow.
        QStringList leftOut{QStringLiteral("~/Documents/private"), QStringLiteral("*.log")};
        for (const QStorageInfo& volume : QStorageInfo::mountedVolumes()) {
            leftOut.append(volume.rootPath());
        }
        QSettings().setValue(QStringLiteral("preferences/filesAlsoLeftOut"), leftOut.join(u'\n'));
        touch(m_home.filePath("work/deep/down/zqx-report.txt"));
        touch(m_home.filePath(".config/zqx-app/settings.conf"));
        // Left out from the start.
        touch(m_home.filePath("project/node_modules/zqx-module.js"));
        touch(m_home.filePath(".local/share/Trash/files/zqx-thrown.txt"));
        touch(m_home.filePath("project/zqx-compiled.pyc"));
        // Left out by the user.
        touch(m_home.filePath("Documents/private/zqx-diary.txt"));
        touch(m_home.filePath("work/zqx-run.log"));
        // Kinds of files.
        touch(m_home.filePath("work/zqx-paper.pdf"));
        touch(m_home.filePath("work/zqx-paper.txt"));
        // Left out by ignore files: one in a folder, and the global one.
        write(m_home.filePath("work/secret/.daylayerignore"), "*.md\n");
        touch(m_home.filePath("work/secret/zqx-note.md"));
        touch(m_home.filePath("work/secret/zqx-kept.txt"));
        write(FileIndex::ignoreFile(), "~/work/zqx-global.txt\n");
        touch(m_home.filePath("work/zqx-global.txt"));
    }

    void findsByNameAtAnyDepth() {
        FileIndex index;
        const QList<FileHit> hits = hitsFor(index, QStringLiteral("zqx-report"));
        QCOMPARE(hits.size(), 1);
        QCOMPARE(hits.first().path, m_home.filePath("work/deep/down/zqx-report.txt"));
    }

    void findsHiddenFolders() {
        QSettings().setValue(QStringLiteral("preferences/filesHidden"), true);
        FileIndex index;
        const QList<FileHit> hits = hitsFor(index, QStringLiteral("zqx-app"));
        QCOMPARE(hits.size(), 1);
        QVERIFY(hits.first().folder);
        QSettings().remove(QStringLiteral("preferences/filesHidden"));
    }

    void leavesOutByNamePathAndEnding() {
        FileIndex index;
        QVERIFY(!hitsFor(index, QStringLiteral("zqx-report")).isEmpty()); // The names are read.
        for (const char* name :
             {"zqx-module", "node_modules", "zqx-thrown", "zqx-compiled", "zqx-diary", "zqx-run"}) {
            QVERIFY2(neverFound(index, QString::fromLatin1(name)), name);
        }
    }

    void keepsOneEndingOrType() {
        QSettings().setValue(QStringLiteral("preferences/filesHidden"), true);
        FileIndex index;
        const QList<FileHit> hits = hitsFor(index, QStringLiteral("zqx-paper .pdf"));
        QCOMPARE(hits.size(), 1);
        QVERIFY(hits.first().path.endsWith(QStringLiteral(".pdf")));
        QCOMPARE(
            hitsFor(index, QStringLiteral("zqx-paper"), daylayer::core::FileType::Documents).size(),
            2);
        QVERIFY(neverFound(index, QStringLiteral("zqx-paper"), daylayer::core::FileType::Images));
        QCOMPARE(
            hitsFor(index, QStringLiteral("zqx-app"), daylayer::core::FileType::Folders).size(), 1);
        QSettings().remove(QStringLiteral("preferences/filesHidden"));
    }

    void followsIgnoreFiles() {
        FileIndex index;
        QCOMPARE(hitsFor(index, QStringLiteral("zqx-kept")).size(), 1);
        QVERIFY(neverFound(index, QStringLiteral("zqx-note")));
        QVERIFY(neverFound(index, QStringLiteral("zqx-global")));
    }

    void leavesOutHiddenFilesAtFirst() {
        FileIndex index;
        QVERIFY(!hitsFor(index, QStringLiteral("zqx-report")).isEmpty());
        QVERIFY(neverFound(index, QStringLiteral("zqx-app")));
    }

    void leavingOutCanBeTurnedOff() {
        QSettings().setValue(QStringLiteral("preferences/filesLeaveOutUsual"), false);
        FileIndex index;
        QCOMPARE(hitsFor(index, QStringLiteral("zqx-module")).size(), 1);
        QSettings().remove(QStringLiteral("preferences/filesLeaveOutUsual"));
    }
};

QTEST_GUILESS_MAIN(TestFileIndex)
#include "test_file_index.moc"
