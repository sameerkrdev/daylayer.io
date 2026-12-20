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
QList<FileHit> hitsFor(FileIndex& index, const QString& query) {
    QList<FileHit> hits;
    std::ignore = QTest::qWaitFor(
        [&] {
            hits = index.search(query);
            return !hits.isEmpty();
        },
        5000);
    return hits;
}

// Nothing for `query`, also once the search has had time to run.
bool neverFound(FileIndex& index, const QString& query) {
    const bool before = index.search(query).isEmpty();
    QTest::qWait(200);
    return before && index.search(query).isEmpty();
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
    }

    void findsByNameAtAnyDepth() {
        FileIndex index;
        const QList<FileHit> hits = hitsFor(index, QStringLiteral("zqx-report"));
        QCOMPARE(hits.size(), 1);
        QCOMPARE(hits.first().path, m_home.filePath("work/deep/down/zqx-report.txt"));
    }

    void findsHiddenFolders() {
        FileIndex index;
        const QList<FileHit> hits = hitsFor(index, QStringLiteral("zqx-app"));
        QCOMPARE(hits.size(), 1);
        QVERIFY(hits.first().folder);
    }

    void leavesOutByNamePathAndEnding() {
        FileIndex index;
        QVERIFY(!hitsFor(index, QStringLiteral("zqx-report")).isEmpty()); // The names are read.
        for (const char* name :
             {"zqx-module", "node_modules", "zqx-thrown", "zqx-compiled", "zqx-diary", "zqx-run"}) {
            QVERIFY2(neverFound(index, QString::fromLatin1(name)), name);
        }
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
