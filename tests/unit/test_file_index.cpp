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
        // The defaults, and this computer's own drives, which would only make the test slow.
        QStringList leftOut{QStringLiteral("node_modules"), QStringLiteral("~/.local/share/Trash")};
        for (const QStorageInfo& volume : QStorageInfo::mountedVolumes()) {
            leftOut.append(volume.rootPath());
        }
        QSettings().setValue(QStringLiteral("preferences/filesLeftOut"), leftOut.join(u'\n'));
        touch(m_home.filePath("work/deep/down/zqx-report.txt"));
        touch(m_home.filePath(".config/zqx-app/settings.conf"));
        touch(m_home.filePath("project/node_modules/zqx-module.js"));
        touch(m_home.filePath(".local/share/Trash/files/zqx-thrown.txt"));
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

    void leavesOutFoldersByNameAndPath() {
        FileIndex index;
        QVERIFY(!hitsFor(index, QStringLiteral("zqx-report")).isEmpty()); // The names are read.
        QVERIFY(index.search(QStringLiteral("zqx-module")).isEmpty());
        QTest::qWait(200);
        QVERIFY(index.search(QStringLiteral("zqx-module")).isEmpty());
        QVERIFY(index.search(QStringLiteral("zqx-thrown")).isEmpty());
        QTest::qWait(200);
        QVERIFY(index.search(QStringLiteral("zqx-thrown")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestFileIndex)
#include "test_file_index.moc"
