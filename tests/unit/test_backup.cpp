// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/backup/backup.h"

#include <QJsonArray>
#include <QTest>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

class TestBackup : public QObject {
    Q_OBJECT

private slots:
    void goesThroughAFile() {
        const QJsonObject parts{
            {u"names"_s, QJsonObject{{u"aliases"_s, QJsonObject{{u"app.quit"_s, u"q"_s}}}}}};
        const QDateTime now(QDate(2026, 12, 22), QTime(9, 0));
        const BackupFile file = readBackup(writeBackup(parts, u"0.1"_s, now));
        QCOMPARE(file.error, QString());
        QCOMPARE(file.parts, parts);
        QCOMPARE(file.created, now);
    }

    void refusesOtherFiles_data() {
        QTest::addColumn<QByteArray>("json");
        QTest::newRow("not JSON") << QByteArray("hello");
        QTest::newRow("another file") << QByteArray(R"({"snippets": []})");
        QTest::newRow("newer") << QByteArray(
            R"({"daylayerBackup": 2, "parts": {"names": {"aliases": {}}}})");
        QTest::newRow("empty") << QByteArray(R"({"daylayerBackup": 1, "parts": {}})");
        QTest::newRow("list for an object")
            << QByteArray(R"({"daylayerBackup": 1, "parts": {"names": {"aliases": []}}})");
        QTest::newRow("nameless entry") << QByteArray(
            R"({"daylayerBackup": 1, "parts": {"snippets": {"snippets": [{"value": "x"}]}}})");
    }
    void refusesOtherFiles() {
        QFETCH(const QByteArray, json);
        const BackupFile file = readBackup(json);
        QVERIFY(!file.error.isEmpty());
        QVERIFY(file.parts.isEmpty());
    }

    void leavesOutUnknownParts() {
        const BackupFile file = readBackup(
            R"({"daylayerBackup": 1, "parts": {"names": {"aliases": {}, "x": 1}, "y": {"z": []}}})");
        QCOMPARE(file.error, QString());
        QCOMPARE(file.parts.keys(), QStringList{u"names"_s});
        QCOMPARE(file.parts.value(u"names"_s).toObject().keys(), QStringList{u"aliases"_s});
    }

    void saysWhatChanges() {
        using Kind = BackupChange::Kind;
        const QJsonObject now{{u"preferences"_s, QJsonObject{{u"rows"_s, 9}, {u"tips"_s, true}}}};
        const QJsonObject then{{u"preferences"_s, QJsonObject{{u"rows"_s, 12}, {u"new"_s, 1}}}};
        const QList<BackupChange> changes = backupChanges(now, then);
        QCOMPARE(changes.size(), 3);
        QCOMPARE(changes.at(0).kind, Kind::Added);
        QCOMPARE(changes.at(0).label, u"new"_s);
        QCOMPARE(changes.at(1).kind, Kind::Changed);
        QCOMPARE(changes.at(1).detail, u"9 → 12"_s);
        QCOMPARE(changes.at(2).kind, Kind::Removed);
        QCOMPARE(changes.at(2).label, u"tips"_s);
        QVERIFY(backupChanges(now, now).isEmpty());
    }

    void noticesANewOrder() {
        const QJsonObject now{{u"favorites"_s, QJsonArray{u"a"_s, u"b"_s}}};
        const QJsonObject then{{u"favorites"_s, QJsonArray{u"b"_s, u"a"_s}}};
        QCOMPARE(backupChanges(now, then).size(), 1);
    }

    void keepsTheNewestOfThisComputer() {
        const auto at = [](int day) {
            return scheduledBackupName(u"my pc"_s, QDateTime(QDate(2026, 12, day), QTime(8, 0)));
        };
        QCOMPARE(at(1), u"Daylayer backup my-pc 2026-12-01 08-00-00.json"_s);
        const QStringList names{at(2),
                                at(1),
                                at(3),
                                u"notes.json"_s,
                                scheduledBackupName(u"other"_s, QDateTime::currentDateTime()),
                                u"Daylayer backup my-pc holiday.json"_s};
        QCOMPARE(newestBackup(names, u"my pc"_s).date().day(), 3);
        QCOMPARE(backupsPast(names, u"my pc"_s, 2), QStringList{at(1)});
        QVERIFY(backupsPast(names, u"my pc"_s, 3).isEmpty());
        QVERIFY(!newestBackup(names, u"new"_s).isValid());
    }
};

QTEST_APPLESS_MAIN(TestBackup)
#include "test_backup.moc"
