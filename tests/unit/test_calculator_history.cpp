// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher/calculator_history.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using daylayer::app::Calculation;
using daylayer::app::CalculatorHistory;
using namespace Qt::StringLiterals;

class TestCalculatorHistory : public QObject {
    Q_OBJECT

    QTemporaryDir m_root;
    const QDateTime m_now{QDate(2026, 12, 22), QTime(12, 0)};

    [[nodiscard]] QString file() const { return m_root.filePath(u"calculations.json"_s); }
    static Calculation one(const QString& question, const QDateTime& when, bool pinned = false) {
        return {
            .question = question, .answer = u"4"_s, .copy = u"4"_s, .when = when, .pinned = pinned};
    }
    static QStringList questions(const CalculatorHistory& history) {
        QStringList result;
        for (const Calculation& entry : history.entries()) {
            result.append(entry.question);
        }
        return result;
    }

private slots:
    void initTestCase() {
        QVERIFY(m_root.isValid());
        qputenv("XDG_CONFIG_HOME", m_root.path().toUtf8()); // Not the real user's settings.
        QCoreApplication::setOrganizationName(u"daylayer-test"_s);
        QCoreApplication::setApplicationName(u"daylayer-test"_s);
    }
    void init() {
        QSettings().clear();
        QFile::remove(file());
    }

    void keepsThreeMonthsAndPins() {
        {
            CalculatorHistory history(file(), m_now);
            history.keep(one(u"old pin"_s, m_now.addMonths(-9), true));
            history.keep(one(u"old"_s, m_now.addMonths(-4)));
            history.keep(one(u"1+3"_s, m_now.addDays(-1)));
            history.keep(one(u"2+2"_s, m_now));
            history.keep(one(u"1+3"_s, m_now)); // Again: once, on top.
        }
        const CalculatorHistory history(file(), m_now);
        QCOMPARE(questions(history), QStringList({u"old pin"_s, u"1+3"_s, u"2+2"_s}));
        QCOMPARE(QFileInfo(file()).permissions() & (QFile::ReadGroup | QFile::ReadOther),
                 QFile::Permissions());
    }

    void takesOverPinsOfTheSettingsOnce() {
        QSettings().setValue(u"calculator/pinned"_s, QStringList{u"a = b = 4"_s, u"2+2 = 4"_s});
        QCOMPARE(questions(CalculatorHistory(file(), m_now)), QStringList({u"a = b"_s, u"2+2"_s}));
        QVERIFY(!QSettings().contains(u"calculator/pinned"_s));
        CalculatorHistory history(file(), m_now);
        QCOMPARE(history.pinnedLines(), QStringList({u"a = b = 4"_s, u"2+2 = 4"_s}));
        QCOMPARE(history.entries().constFirst().copy, u"4"_s);
        history.clear();
        QVERIFY(!QFileInfo::exists(file()));
        QVERIFY(CalculatorHistory(file(), m_now).entries().isEmpty());
    }

    void restoredPinsKeepTheirNumber() {
        CalculatorHistory history(file(), m_now);
        history.keep({.question = u"q"_s,
                      .answer = u"1,234"_s,
                      .copy = u"1234"_s,
                      .when = m_now,
                      .pinned = true});
        history.pinLines(history.pinnedLines(), m_now);
        QCOMPARE(history.entries().size(), 1);
        QCOMPARE(history.entries().constFirst().copy, u"1234"_s);
    }

    void namesSections() {
        const QDate today = m_now.date();
        QCOMPARE(one({}, m_now.addDays(-9), true).section(today), u"Pinned"_s);
        QCOMPARE(one({}, m_now).section(today), u"Today"_s);
        QCOMPARE(one({}, m_now.addDays(-1)).section(today), u"Yesterday"_s);
        QCOMPARE(one({}, m_now.addDays(-9)).section(today), u"This month"_s);
        QCOMPARE(one({}, m_now.addMonths(-2)).section(today), u"This year"_s);
        QCOMPARE(one({}, m_now.addYears(-1)).section(today), u"Last year"_s);
    }
};

QTEST_GUILESS_MAIN(TestCalculatorHistory)
#include "test_calculator_history.moc"
