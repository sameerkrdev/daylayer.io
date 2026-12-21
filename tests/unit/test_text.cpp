// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/answers.h"
#include "core/palette/quick_link.h"
#include "core/palette/reminder.h"
#include "core/palette/snippet.h"
#include "core/text/qr_code.h"
#include "core/text/text_tools.h"

#include <QTest>

using daylayer::core::expandSnippet;
using daylayer::core::fillLink;
using daylayer::core::generatorAnswers;
using daylayer::core::linkFields;
using daylayer::core::parseReminder;
using daylayer::core::qrCode;
using daylayer::core::TextTool;
using daylayer::core::textTools;

using namespace Qt::StringLiterals;

class TestText : public QObject {
    Q_OBJECT

    static QDateTime now() { return {QDate(2026, 12, 11), QTime(10, 0)}; }

private slots:
    void changesText_data() {
        QTest::addColumn<QString>("tool");
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected");
        const auto row = [](const char* tool, const char* text, const char* expected) {
            QTest::newRow(QByteArray(QByteArray(tool) + ": " + text).constData())
                << QString::fromUtf8(tool) << QString::fromUtf8(text)
                << QString::fromUtf8(expected);
        };
        row("camelCase", "Hello big_world", "helloBigWorld");
        row("snake_case", "helloBigWorld", "hello_big_world");
        row("kebab-case", "Hello, World!", "hello-world");
        row("CONSTANT_CASE", "max size", "MAX_SIZE");
        row("Title Case", "hello big world", "Hello Big World");
        row("Sentence case", "HELLO. YOU THERE", "Hello. You there");
        row("Sort lines", "b\nc\na", "a\nb\nc");
        row("Sort lines", "only one", "");
        row("Remove repeated lines", "a\nb\na", "a\nb");
        row("Lines to a quoted list", "a\nb", R"("a", "b")");
        row("Count words and characters", "two words", "2 words, 9 characters, 1 lines");
        row("Sum of the numbers", "tea 1,200.50 and 3", "1203.5");
        row("Sum of the numbers", "just 3", "");
        row("Format JSON", R"({"b":[1,{}],"a":"x: {y}"})",
            "{\n  \"b\": [\n    1,\n    {}\n  ],\n  \"a\": \"x: {y}\"\n}");
        row("Compact JSON", R"({ "a" : 1 })", R"({"a":1})");
        row("Format JSON", R"({"a":)", "");
        row("Encode as Base64", "héllo", "aMOpbGxv");
        row("Decode Base64", "aMOpbGxv", "héllo");
        row("Decode Base64", "not base64!", "");
        row("Decode a JWT (its signature is not checked)", "eyJhIjoxfQ.eyJiIjoyfQ.sig",
            "{\n    \"a\": 1\n}\n{\n    \"b\": 2\n}");
        row("Unescape HTML", "&lt;b&gt; &amp;amp; &#233;", "<b> &amp; é");
        row("Links in the text", "see https://a.io/x, and (https://b.io)",
            "https://a.io/x\nhttps://b.io");
        row("Email addresses in the text", "to a.b@c.io or x@y", "a.b@c.io");
        row("Table to Markdown", "name\tage\nA|B\t3", "| name | age |\n|---|---|\n| A\\|B | 3 |");
        row("Table to JSON", "n,m\n\"a, b\",2",
            "[\n    {\n        \"m\": \"2\",\n        \"n\": \"a, b\"\n    }\n]");
        row("SHA-256", "", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        row("Link without trackers", "https://a.io/p?id=1&utm_source=x&fbclid=2",
            "https://a.io/p?id=1");
        row("Link without trackers", "https://a.io/p?utm_source=x#top", "https://a.io/p#top");
    }
    void changesText() {
        QFETCH(const QString, tool);
        QFETCH(const QString, text);
        QFETCH(const QString, expected);
        for (const TextTool& candidate : textTools()) {
            if (candidate.title == tool) {
                QCOMPARE(candidate.apply(text), expected);
                return;
            }
        }
        QFAIL("no such tool");
    }

    void noToolFailsOnOddText() {
        const QStringList odd{QString(),
                              u"\n"_s,
                              u"\\"_s,
                              u"\""_s,
                              u"a..b"_s,
                              u"&#999999;"_s,
                              QString(5000, u'x'),
                              QString::fromUtf8("👋🏽")};
        for (const TextTool& tool : textTools()) {
            for (const QString& text : odd) {
                static_cast<void>(tool.apply(text));
            }
        }
    }

    void readsReminders_data() {
        QTest::addColumn<QString>("query");
        QTest::addColumn<QString>("expected"); // Time and text, or nothing.
        const auto row = [](const char* query, const char* expected) {
            QTest::newRow(query) << QString::fromLatin1(query) << QString::fromLatin1(expected);
        };
        row("timer 10m tea", "12-11 10:10:00 tea");
        row("timer 10", "12-11 10:10:00 ");
        row("Timer 1h 30 min", "12-11 11:30:00 ");
        row("timer 45s", "12-11 10:00:45 ");
        row("remind me in 2 hours to call mum", "12-11 12:00:00 call mum");
        row("remind me to call mum in 2 hours", "12-11 12:00:00 call mum");
        row("remind me at 17:30 to leave", "12-11 17:30:00 leave");
        row("remind me to leave at 5pm", "12-11 17:00:00 leave");
        row("remind me to leave tomorrow at 9", "12-12 09:00:00 leave");
        row("remind me at 9 stand-up", "12-12 09:00:00 stand-up");
        row("alarm 7:15", "12-12 07:15:00 ");
        row("alarm 12am", "12-12 00:00:00 ");
        row("remind me at 25:00 to x", "");
        row("timer", "");
        row("timer 0m", "");
        row("timer 900 days", "");
        row("reminders", "");
    }
    void readsReminders() {
        QFETCH(const QString, query);
        QFETCH(const QString, expected);
        const auto reminder = parseReminder(query, now());
        QCOMPARE(reminder ? reminder->at.toString("MM-dd HH:mm:ss ") + reminder->text : QString(),
                 expected);
    }

    void fillsSnippets() {
        QCOMPARE(expandSnippet("Hi {clipboard}, {name} {clipboard}", "{uuid}", now()),
                 QString("Hi {uuid}, {name} {uuid}"));
        QCOMPARE(expandSnippet("{date+20}", {}, now()),
                 QLocale().toString(QDate(2026, 12, 31), QLocale::ShortFormat));
        QVERIFY(!expandSnippet("{date} {time} {uuid}", {}, now()).contains(u'{'));
    }

    static void fillsQuickLinks() {
        QCOMPARE(linkFields(u"https://github.com/{owner}/{repo}?q={clipboard}&r={owner}"_s),
                 QStringList({u"owner"_s, u"repo"_s}));
        QCOMPARE(fillLink(u"https://github.com/{owner}/{repo}"_s, u"qt  qt base"_s),
                 u"https://github.com/qt/qt%20base"_s); // The last field takes the rest.
        QCOMPARE(fillLink(u"https://x.org/{a}/{b}/{c}"_s, u"one"_s), u"https://x.org/one//"_s);
        QCOMPARE(fillLink(u"https://x.org/?q={query}"_s, u"a&b c"_s),
                 u"https://x.org/?q=a%26b%20c"_s);
        QCOMPARE(fillLink(u"https://x.org/{clipboard}"_s, u"a"_s), u"https://x.org/{clipboard}"_s);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only comparisons.
    void makesValues() {
        const auto text = [](const char* query) {
            const auto found = generatorAnswers(QString::fromLatin1(query), now());
            return found.isEmpty() ? QString() : found.constFirst().text;
        };
        QCOMPARE(text("uuid").size(), 36);
        QCOMPARE(text("password").size(), 20);
        QCOMPARE(text("password 8").size(), 8);
        QCOMPARE(text("password 4"), QString());
        QVERIFY(text("password") != text("password"));
        QCOMPARE(text("upper hi there"), QString("HI THERE"));
        QCOMPARE(text("uppercut"), QString());
        QVERIFY(QStringList({"a", "b c"}).contains(text("pick a, b c")));
        const int roll = text("roll 3-5").toInt();
        QVERIFY(roll >= 3 && roll <= 5);
        QVERIFY(!text("epoch 1700000000").isEmpty());
        QVERIFY(!generatorAnswers("password", now()).constFirst().keep);
    }

    void drawsQrCodes() {
        QCOMPARE(qrCode({}).size(), 0);
        QCOMPARE(qrCode("hello").size(), 21);              // Version 1.
        QCOMPARE(qrCode(QByteArray(15, 'a')).size(), 25);  // Version 2.
        QCOMPARE(qrCode(QByteArray(666, 'a')).size(), 97); // Version 20.
        QCOMPARE(qrCode(QByteArray(667, 'a')).size(), 0);
    }
};

QTEST_APPLESS_MAIN(TestText)
#include "test_text.moc"
