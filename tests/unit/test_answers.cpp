// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/answers.h"
#include "core/answers/calculator.h"

#include <QTest>
#include <QTimeZone>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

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
        // Colours in other formats, and colour maths.
        row("hsl(120, 100%, 25%)", "#008000");
        row("hsv(0, 100%, 100%)", "#FF0000");
        row("hwb(0 0% 0%)", "#FF0000");
        row("cmyk(0%, 100%, 100%, 0%)", "#FF0000");
        row("lab(54.29 80.82 69.91)", "#FF0000");
        row("oklch(0.628 0.2577 29.23)", "#FF0000");
        row("oklch(62.8% 0.2577 29.23)", "#FF0000");
        row("rgb(255 0 0 / 50%)", "#FF000080");
        row("contrast #fff on #000", "21");
        row("contrast #777 on #fff", "4.47");
        row("#000 vs #fff", "21");
        row("mix #ff0000 and #0000ff", "#800080");
        row("lighten #000 by 50%", "#808080");
        row("invert #ffffff", "#000000");
        row("complement #ff0000", "#00FFFF");
        row("#ff0000 at 50%", "#FF000080");
        // Money.
        row("15% tip on 80", "92");
        row("tip 20% on 50 split 2", "30");
        row("20% off 80", "64");
        row("80 + 20% vat", "96");
        row("120 incl 20% vat", "100");
        row("split 100 between 3", "33.33");
        row("1000 at 5% for 10 years", "1628.89");
        row("1000 at 12% compounded monthly for 1 year", "1126.83");
        row("40 to 50 as %", "25");
        row("% change from 50 to 40", "-20");
        row("20 is what % of 80", "25");
        // More of the calculator.
        row("max(3, 8, 2)", "8");
        row("min(4,2)", "2");
        row("sum(1, 2, 3) * 2", "12");
        row("average(2, 4)", "3");
        row("gcd(12, 18)", "6");
        row("lcm(4, 6)", "12");
        row("square root of 16", "4");
        row("cot(45 deg)", "1");
        row("sinh(0)", "0");
        // Times, data, fractions and bases.
        row("55h in workdays", "6.875 workdays");
        row("145 mins to timespan", "2 h 25 min");
        row("90 seconds to mixed", "1 min 30 s");
        row("1 TB at 100 Mbps", "22 h 13 min 20 s");
        row("1.75 as fraction", "7/4");
        row("0.5 to fraction", "1/2");
        row("255 to base 7", "513");
        row("255 in base 16", "FF");
        row("2 in in px at 72 ppi", "144 px");
        // Weeks, workdays, hours between times, time differences.
        row("what week is it", "50");
        row("week of 25 dec", "52");
        row("week 1 2027", "2027-01-04");
        row("week 53 2026", "2026-12-28");
        row("workdays until 25 dec", "10");
        row("9:00 to 17:30", "8 h 30 min");
        row("from 10pm to 6am", "8 h");
        row("diff tokyo", "+3:30");
        row("time difference london tokyo", "+9");
        row("diff between new york and paris", "+6");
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
        for (const char* text : {"firefox",
                                 "7-zip",
                                 "c++",
                                 "1password",
                                 "42",
                                 "pi",
                                 "2026-12-25",
                                 "a/b",
                                 "()",
                                 "2+",
                                 "1/0",
                                 "10 km in kg",
                                 "time in nowhere",
                                 "#12",
                                 "sqrt",
                                 "system(1)",
                                 "e",
                                 "99in",
                                 "week 60",
                                 "diff nowhere",
                                 "255 to base 40",
                                 "max()",
                                 "rgb(1, 2)"}) {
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
        QCOMPARE(text("time in 4 hours in tokyo"), shown(18, 0));
        QCOMPARE(text("now"), shown(10, 30));
    }

    static void usesTheSettings() {
        QCOMPARE(unitAnswers(QStringLiteral("2 rem in px"), {.remPixels = 10}).value(0).copy,
                 QStringLiteral("20 px"));
        QCOMPARE(unitAnswers(QStringLiteral("10 km in mi")).value(0).swap,
                 QStringLiteral("10 mi in km"));
        QCOMPARE(colorAnswers(QStringLiteral("#ff0000")).value(8).copy,
                 QStringLiteral("oklch(0.628 0.258 29.2)"));
        QCOMPARE(colorAnswers(QStringLiteral("#ff0000")).value(5).copy,
                 QStringLiteral("cmyk(0%, 100%, 100%, 0%)"));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void findsTranslations() {
        const auto asked = [](const char* query) {
            const auto found = translationAsked(QString::fromUtf8(query), QStringLiteral("en"),
                                                QStringLiteral("de"));
            return found ? found->text + u'|' + found->from + u'|' + found->to : QString();
        };
        QCOMPARE(asked("hello in german"), QStringLiteral("hello|en|de"));
        QCOMPARE(asked("translate hallo from german to english"), QStringLiteral("hallo|de|en"));
        QCOMPARE(asked("translate good morning"), QStringLiteral("good morning|en|de"));
        QCOMPARE(asked("hallo in english"), QStringLiteral("hallo|de|en"));
        QCOMPARE(asked("translate go to bed"), QStringLiteral("go to bed|en|de"));
        QCOMPARE(asked("tr gracias to fr"), QStringLiteral("gracias|en|fr"));
        for (const char* text : {"10 km in miles", "5 in in cm", "time in tokyo", "translate 42"}) {
            QVERIFY2(asked(text).isEmpty(), text);
        }
        QCOMPARE(languageName(QStringLiteral("zh-CN")), QStringLiteral("Chinese"));
    }

    static void guessesLanguages() {
        QCOMPARE(guessLanguage(u"Wie geht es dir und was machst du?"_s), u"de"_s);
        QCOMPARE(guessLanguage(u"where is the station"_s), u"en"_s);
        QCOMPARE(guessLanguage(u"おはよう日本"_s), u"ja"_s);
        QCOMPARE(guessLanguage(u"Привіт, як справи"_s), u"uk"_s);
        QCOMPARE(guessLanguage(u"xyzzy 42"_s), QString());
    }

    static void cutsTextToTranslate() {
        const QString sentence = u"Größe zählt nicht. "_s;
        const QString text = sentence.repeated(60) + u"\n\nEnde"_s;
        const QStringList parts = translationParts(text);
        QVERIFY(parts.size() > 1);
        QCOMPARE(parts.join(QString()), text);
        for (const QString& part : parts) {
            QVERIFY(part.toUtf8().size() <= 500);
        }
        QVERIFY(translationParts(QString(9000, u'x')).isEmpty()); // More than ten.
        const QString emoji = u"😀"_s.repeated(300);
        QCOMPARE(translationParts(emoji).join(QString()), emoji);
        QVERIFY(translationUrl(u"1 + 1 & 2"_s, u"en"_s, u"de"_s)
                    .toString(QUrl::FullyEncoded)
                    .endsWith(u"q=1%20%2B%201%20%26%202&langpair=en%7Cde"));
    }

    static void readsTranslations() {
        QCOMPARE(
            translationIn(R"({"responseStatus":200,"responseData":{"translatedText":"hallo"}})")
                .text,
            u"hallo"_s);
        const Translated wrong =
            translationIn(R"({"responseStatus":"403","responseDetails":"NO QUERY"})");
        QVERIFY(wrong.text.isEmpty());
        QCOMPARE(wrong.problem, u"NO QUERY"_s);
        QVERIFY(translationIn("not json").text.isEmpty());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void readsDecimalCommas() {
        QCOMPARE(withDecimalPoint(u"1,5 + 2,25"_s), u"1.5 + 2.25"_s);
        QCOMPARE(withDecimalPoint(u"1.234,5"_s), u"1234.5"_s);
        QCOMPARE(withDecimalPoint(u"1,234"_s), u"1,234"_s); // Thousands, everywhere.
        QCOMPARE(withDecimalPoint(u"1.234"_s), u"1.234"_s);
        QCOMPARE(withDecimalPoint(u"min(1,5)"_s), u"min(1,5)"_s);
        QCOMPARE(withDecimalPoint(u"min(1,5;2)"_s), u"min(1.5,2)"_s);
        const AnswerSettings comma{.decimalComma = true};
        const Answer answer =
            answersTo(u"1000,5 * 2"_s, QDateTime::currentDateTime(), comma).value(0);
        QCOMPARE(answer.text, u"2.001"_s);
        QCOMPARE(answer.copy, u"2001"_s);
        const Answer half =
            answersTo(u"1234,5 / 1"_s, QDateTime::currentDateTime(), comma).value(0);
        QCOMPARE(half.text, u"1.234,5"_s);
        QCOMPARE(half.copy, u"1234,5"_s);
        QCOMPARE(ungrouped(half.text, true), half.copy);
        QCOMPARE(answersTo(u"1,234 + 1"_s, QDateTime::currentDateTime()).value(0).copy, u"1235"_s);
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
