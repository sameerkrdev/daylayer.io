// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/answers.h"
#include "core/answers/calculator.h"

#include <QTest>
#include <QTimeZone>

using namespace daylayer::core;

namespace {

// Friday.
QDateTime now() {
    return {QDate(2026, 12, 11), QTime(10, 30), QTimeZone("Asia/Kolkata")};
}

QString answer(const QString& query) {
    const QList<Answer> found = answersTo(query, now());
    return found.isEmpty() ? QString() : found.constFirst().copy;
}

} // namespace

class TestAnswers : public QObject {
    Q_OBJECT

private slots:
    void calculates_data() {
        QTest::addColumn<QString>("query");
        QTest::addColumn<QString>("expected");
        const auto row = [](const char* query, const char* expected) {
            QTest::newRow(query) << QString::fromUtf8(query) << QString::fromUtf8(expected);
        };
        row("2+3*4", "14");
        row("(2 + 3) * 4", "20");
        row("-2^2", "-4");
        row("2^3^2", "512");
        row("2^-1", "0.5");
        row("0.1+0.2", "0.3");
        row("10 % 3", "1");
        row("10 mod 4", "2");
        row("20% of 80", "16");
        row("100 + 15%", "115");
        row("200 - 10%", "180");
        row("50%", "0.5");
        row("5!", "120");
        row("1,234 * 2", "2468");
        row("1.5e3 + 1", "1501");
        row("0xff + 1", "256");
        row("2pi", "6.2831853072");
        row("2(3+1)", "8");
        row("sqrt(144)", "12");
        row("√144", "12");
        row("sqrt 16 + 1", "5");
        row("log2(8)", "3");
        row("sin(30 deg)", "0.5");
        row("6 × 7 ÷ 2", "21");
        // Units, bases.
        row("10 km in mi", "6.2137119 mi");
        row("5 ft to cm", "152.4 cm");
        row("10 in in cm", "25.4 cm");
        row("100 c to f", "212 °F");
        row("-40 f in c", "-40 °C");
        row("1 GB in MB", "1000 MB");
        row("8 Mb to MB", "1 MB");
        row("100 km/h in mph", "62.137119 mph");
        row("2*3 hours in min", "360 min");
        row("255 in hex", "0xFF");
        row("0xff to dec", "255");
        row("10 to binary", "0b1010");
        // Dates and times.
        row("days until 25 dec", "14");
        row("until christmas", "14");
        row("days until 2027-01-01", "21");
        row("days since 1 dec", "10");
        row("today + 30 days", "2027-01-10");
        row("in 2 weeks", "2026-12-25");
        row("3 months ago", "2026-09-11");
        row("10 days from now", "2026-12-21");
        row("friday", ""); // A name, not a question.
        row("friday - 1 week", "2026-12-11");
        row("tomorrow", "2026-12-12");
        row("week number", "50");
        row("next friday", "2026-12-18");
        row("last friday", "2026-12-04");
        row("monday next week", "2026-12-14");
        row("end of month", "2026-12-31");
        row("start of next year", "2027-01-01");
        row("end of last week", "2026-12-06");
        row("2027-03-01 - 2026-12-21", "70");
        row("days between 1 jan 2027 and 1 mar 2027", "59");
        row("days in february 2028", "29");
        row("1 hour 20 min in min", "80 min");
        row("1h 30m 15s to s", "5415 s");
        row("16 px in rem", "1 rem");
        row("1 in in px", "96 px");
        row("what is 20% of 80", "16");
        row("2 + 2 =", "4");
        row("#f00", "#FF0000");
        row("rgb(53, 106, 195)", "#356AC3");
    }

    void calculates() {
        QFETCH(const QString, query);
        QFETCH(const QString, expected);
        QCOMPARE(answer(query), expected);
    }

    static void readsUnixTimes() {
        for (const char* text : {"1766300000 to date", "unix 1766300000000"}) {
            QCOMPARE(answersTo(QString::fromUtf8(text), now()).value(1).copy,
                     QStringLiteral("2025-12-21T06:53:20Z")); // The second answer is in UTC.
        }
    }

    void leavesOtherTextAlone() {
        for (const char* text :
             {"firefox", "7-zip", "c++", "1password", "42", "pi", "2026-12-25", "a/b", "()", "2+",
              "1/0", "10 km in kg", "time in nowhere", "#12", "sqrt", "system(1)", "e", "99in"}) {
            QVERIFY2(answersTo(QString::fromUtf8(text), now()).isEmpty(), text);
        }
    }

    void survivesHostileInput() {
        QVERIFY(!calculate(QString(250, u'(')));
        QVERIFY(!calculate(QString(250, u'-')));
        QVERIFY(!calculate(QString(5000, u'1')));
        QVERIFY(!calculate(QStringLiteral("9999999999!")));
    }

    void tellsTheTimeElsewhere() {
        const auto text = [](const char* query) {
            const QList<Answer> found = answersTo(QString::fromUtf8(query), now());
            return found.isEmpty() ? QString() : found.constFirst().text;
        };
        const auto shown = [](int h, int m) {
            return QLocale::system().toString(QTime(h, m), QLocale::ShortFormat);
        };
        QCOMPARE(text("time in tokyo"), shown(14, 0));
        QCOMPARE(text("time in new york"), shown(0, 0));
        QCOMPARE(text("5pm in london"), shown(11, 30));
        QCOMPARE(text("17:30 berlin to tokyo"), shown(1, 30));
    }

    void formatsNumbers() {
        QCOMPARE(formatGrouped(1234567.5), QString("1,234,567.5"));
        QCOMPARE(formatGrouped(-123456), QString("-123,456"));
        QCOMPARE(formatGrouped(-123), QString("-123"));
        QCOMPARE(formatNumber(-0.0), QString("0"));
        QCOMPARE(colorAnswers("#356AC3").at(2).copy, QString("hsl(218, 57%, 49%)"));
    }
};

QTEST_GUILESS_MAIN(TestAnswers)
#include "test_answers.moc"
