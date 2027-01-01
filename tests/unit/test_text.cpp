// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/answers/answers.h"
#include "core/palette/quick_link.h"
#include "core/palette/reminder.h"
#include "core/palette/snippet.h"
#include "core/palette/snippet_files.h"
#include "core/palette/snippet_imports.h"
#include "core/palette/snippet_library.h"
#include "core/text/qr_code.h"
#include "core/text/text_tools.h"

#include <QTest>

using daylayer::core::chooseArgument;
using daylayer::core::expandSnippet;
using daylayer::core::fillLink;
using daylayer::core::generatorAnswers;
using daylayer::core::linkFields;
using daylayer::core::linksFromJson;
using daylayer::core::linksToJson;
using daylayer::core::PaletteStore;
using daylayer::core::parseReminder;
using daylayer::core::placeholderMarks;
using daylayer::core::qrCode;
using daylayer::core::SnippetArgument;
using daylayer::core::snippetArguments;
using daylayer::core::SnippetContext;
using daylayer::core::snippetLibrary;
using daylayer::core::snippetsFromFile;
using daylayer::core::snippetsToJson;
using daylayer::core::TextTool;
using daylayer::core::textTools;
using daylayer::core::withoutTextExpanderCodes;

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
        row("remind me on Monday at 9 to call", "12-14 09:00:00 call");
        row("remind me friday at 9 to call", "12-18 09:00:00 call"); // It is Friday, 10:00.
        row("remind me to call friday at 17:00", "12-11 17:00:00 call");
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

    static void findsTimes() {
        const auto in = [](const char* text) {
            return daylayer::core::timeIn(QString::fromLatin1(text), now());
        };
        QCOMPARE(in("We leave on Saturday at eight. Back tomorrow at 9"), u"Saturday at 8:00"_s);
        QCOMPARE(in("Lunch at 1:30 pm"), u"at 1:30pm"_s);
        QCOMPARE(in("Look at 5 pictures, saturday at home"), QString());
        QCOMPARE(in("today at 9:00 or today at 11"), u"Today at 11:00"_s); // 9:00 is over.
    }

    static QString fill(const char* text, const SnippetContext& context) {
        return expandSnippet(QString::fromUtf8(text), context);
    }
    static QString fill(const char* text) {
        return fill(text, {.now = now(), .clipboard = {u"{uuid}"_s}});
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only comparisons.
    void fillsSnippets() {
        QCOMPARE(fill("Hi {clipboard}, {name} {clipboard}"), u"Hi {uuid}, {name} {uuid}"_s);
        QCOMPARE(fill("{date+20}"), QLocale().toString(QDate(2026, 12, 31), QLocale::ShortFormat));
        QVERIFY(!fill("{date} {time} {datetime} {day} {uuid}").contains(u'{'));
        QCOMPARE(fill("{date format=\"yyyy-MM-dd\" offset=\"+1y -2M +3d\"}"), u"2027-10-14"_s);
        QCOMPARE(fill("{datetime format=\"EEEE d MMM, HH:mm\" offset=\"+90m\" locale=\"en_GB\"}"),
                 u"Friday 11 Dec, 11:30"_s);
        QCOMPARE(fill("{day locale=\"fr-FR\"}"), u"vendredi"_s);
        QCOMPARE(fill("{date offset=\"soon\"}"), u"{date offset=\"soon\"}"_s);
        QCOMPARE(fill("a{cursor}b"), u"ab"_s);
        QCOMPARE(fill("{calculator 6*7} {calculator nope}"), u"42 {calculator nope}"_s);
        QCOMPARE(fill("{clipboard | uppercase} {clipboard | trim | percent-encode}"),
                 u"{UUID} %7Buuid%7D"_s);
        QCOMPARE(fill("{clipboard | wobble}"), u"{clipboard | wobble}"_s);
        QCOMPARE(fill("Unclosed {date"), u"Unclosed {date"_s);
        QCOMPARE(fill("int f() { return {x}; }"), u"int f() { return {x}; }"_s);

        SnippetContext context{.now = now(),
                               .clipboard = {u"now"_s, u"older"_s},
                               .selection = u"  Picked\n"_s,
                               .arguments = {{u"argument"_s, u"Ann"_s}, {u"tone"_s, u"sa"_s}}};
        context.snippet = [](const QString& name) {
            if (name == u"sig") {
                return u"-- {argument}"_s;
            }
            return name == u"loop" ? u"{snippet name=loop}"_s : QString();
        };
        QCOMPARE(fill("{clipboard offset=1} {clipboard offset=5}|", context), u"older |"_s);
        QCOMPARE(fill("{selection | trim | lowercase}", context), u"picked"_s);
        QCOMPARE(fill("{selection | json-stringify}", context), u"\"  Picked\\n\""_s);
        QCOMPARE(fill("{argument} {argument name=\"tone\" options=\"happy|sad\"} "
                      "{argument name=\"x\" default=\"y\"}",
                      context),
                 u"Ann sad y"_s);
        QCOMPARE(fill("Hi{snippet name=\"sig\"} {snippet name=gone}", context),
                 u"Hi-- Ann {snippet name=gone}"_s);
        QVERIFY(fill("{snippet name=loop}", context).contains(u"loop"_s)); // Ends.
        QCOMPARE(fill("{calculator {clipboard offset=1}}", {.clipboard = {u""_s, u"2+3"_s}}),
                 u"5"_s);
    }

    static void findsArguments() {
        const QString text =
            u"{argument} {argument name=\"tone\" default=\"kind\" options=\"kind, firm\"} "
            u"{argument | uppercase} {owner} {date}"_s;
        QCOMPARE(
            snippetArguments(text),
            QList<SnippetArgument>(
                {{.name = u"argument"_s},
                 {.name = u"tone"_s, .fallback = u"kind"_s, .options = {u"kind"_s, u"firm"_s}}}));
        QCOMPARE(snippetArguments(text, true).size(), 3);
        const SnippetArgument options{.name = u"a"_s, .options = {u"Red"_s, u"Blue"_s}};
        QCOMPARE(chooseArgument({}, options), u"Red"_s);
        QCOMPARE(chooseArgument(u"bl"_s, options), u"Blue"_s);
        QCOMPARE(chooseArgument(u"green"_s, options), u"green"_s);
    }

    static void marksPlaceholders() {
        const auto marked = [](const QString& text, bool link) {
            QStringList result;
            for (const auto& mark : daylayer::core::placeholderMarks(text, link)) {
                result.append((mark.valid ? u"+"_s : u"-"_s) +
                              text.sliced(mark.start, mark.length));
            }
            return result;
        };
        QCOMPARE(marked(u"Hi {argument name=\"a\"}, {date} {clipbord}"_s, false),
                 QStringList({u"+{argument name=\"a\"}"_s, u"+{date}"_s, u"-{clipbord}"_s}));
        QCOMPARE(marked(u"https://x.org/{repo}"_s, true), QStringList{u"+{repo}"_s});
        QCOMPARE(marked(u"{date | uppercse}"_s, false), QStringList{u"-{date | uppercse}"_s});
        QCOMPARE(marked(u"{\"a\": 1} if (x) { return; }"_s, false), QStringList());
    }

    static void fillsFieldsByName() {
        const QString link = u"https://x.org/{b}/{argument name=\"a\" options=\"one, two\"}"_s;
        QCOMPARE(daylayer::core::fillLinkFields(link, {{u"a"_s, u"two"_s}, {u"b"_s, u"c d"_s}}),
                 u"https://x.org/c%20d/two"_s);
    }

    static void fillsQuickLinks() {
        QCOMPARE(
            linkFields(u"https://github.com/{owner}/{repo}?q={clipboard}&r={owner}&d={date}"_s),
            QStringList({u"owner"_s, u"repo"_s}));
        QCOMPARE(fillLink(u"https://github.com/{owner}/{repo}"_s, u"qt  qt base"_s),
                 u"https://github.com/qt/qt%20base"_s); // The last field takes the rest.
        QCOMPARE(fillLink(u"https://x.org/{a}/{b}/{c}"_s, u"one"_s), u"https://x.org/one//"_s);
        QCOMPARE(fillLink(u"https://x.org/?q={query}"_s, u"a&b c"_s),
                 u"https://x.org/?q=a%26b%20c"_s);
        QCOMPARE(fillLink(u"https://x.org/{clipboard}"_s, u"a"_s, u"a b"_s),
                 u"https://x.org/a%20b"_s);
        QCOMPARE(
            fillLink(u"https://x.org/{argument name=\"lang\" default=\"en\"}/{query | raw}"_s, {}),
            u"https://x.org/en/"_s);
        QCOMPARE(fillLink(u"https://x.org/{argument name=\"lang\" default=\"en\"}/{q | raw}"_s,
                          u"de a/b"_s),
                 u"https://x.org/de/a/b"_s);
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only comparisons.
    static void importsSnippets() {
        const QList<PaletteStore::Entry> snippets{{.name = u"sig"_s,
                                                   .value = u"Best,\nAnn"_s,
                                                   .keyword = u";sig"_s,
                                                   .tags = {u"mail"_s},
                                                   .pinned = true}};
        QCOMPARE(snippetsFromFile(snippetsToJson(snippets)), snippets);
        const QList<PaletteStore::Entry> links{{.name = u"gh"_s,
                                                .value = u"https://github.com/{query}"_s,
                                                .app = u"firefox.desktop"_s,
                                                .icon = u"🐙"_s,
                                                .hidden = true}};
        QCOMPARE(linksFromJson(linksToJson(links)), links);
        // Raycast's own export.
        QCOMPARE(snippetsFromFile(R"([{"name":"Hi","text":"Hello","keyword":"!hi"},{"name":"x"}])")
                     .size(),
                 1);
        // Alfred, one file of an .alfredsnippets archive.
        const auto alfred = snippetsFromFile(
            R"({"alfredsnippet":{"snippet":"Was {clipboard:1}","uid":"1","name":"Old","keyword":"ol"}})");
        QCOMPARE(alfred.size(), 1);
        QCOMPARE(alfred.constFirst().value, u"Was {clipboard offset=1}"_s);
        QCOMPARE(alfred.constFirst().keyword, u"ol"_s);
        // Espanso.
        const auto espanso = snippetsFromFile("# mine\n"
                                              "matches:\n"
                                              "  - trigger: \":sig\"\n"
                                              "    replace: \"Best,\\nAnn $|$\"\n"
                                              "  - trigger: ':addr' # home\n"
                                              "    label: Address\n"
                                              "    replace: |\n"
                                              "      1 Road\n"
                                              "\n"
                                              "      Town\n"
                                              "    vars:\n"
                                              "      - name: x\n"
                                              "        type: clipboard\n"
                                              "  - triggers: [\":a\", \":b\"]\n"
                                              "    replace: >-\n"
                                              "      one\n"
                                              "      two\n"
                                              "  - trigger: \":img\"\n"
                                              "    image_path: /x.png\n");
        QCOMPARE(espanso.size(), 3);
        QCOMPARE(espanso.at(0).value, u"Best,\nAnn {cursor}"_s);
        QCOMPARE(espanso.at(0).keyword, u":sig"_s);
        QCOMPARE(espanso.at(1).name, u"Address"_s);
        QCOMPARE(espanso.at(1).keyword, u":addr"_s);
        QCOMPARE(espanso.at(1).value, u"1 Road\n\nTown\n"_s);
        QCOMPARE(espanso.at(2).keyword, u":a"_s);
        QCOMPARE(espanso.at(2).value, u"one two"_s);
        QVERIFY(snippetsFromFile("not: [snippets").isEmpty());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): only comparisons.
    static void importsTextExpander() {
        const auto file = snippetsFromFile(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<plist version=\"1.0\"><dict><key>groupInfo</key><dict><key>groupName</key>"
            "<string>Mine</string></dict><key>snippetsTE2</key><array>"
            "<dict><key>abbreviation</key><string>;sig</string><key>label</key><string>Sign</"
            "string>"
            "<key>plainText</key><string>Best,%|&#10;Ann</string><key>snippetType</key>"
            "<integer>1</integer></dict>"
            "<dict><key>abbreviation</key><string>;all</string><key>label</key><string/>"
            "<key>plainText</key><string>On %Y-%m-%d: %snippet:;sig% %clipboard</string></dict>"
            "<dict><key>abbreviation</key><string>;run</string><key>plainText</key>"
            "<string>rm x</string><key>snippetType</key><integer>3</integer></dict>"
            "</array></dict></plist>");
        QCOMPARE(file.size(), 2);
        QCOMPARE(file.at(0).name, u"Sign"_s);
        QCOMPARE(file.at(0).value, u"Best,{cursor}\nAnn"_s);
        QCOMPARE(file.at(1).name, u";all"_s);
        QCOMPARE(file.at(1).value,
                 u"On {date format=\"yyyy-MM-dd\"}: {snippet name=\"Sign\"} {clipboard}"_s);
        QVERIFY(snippetsFromFile("<?xml version=\"1.0\"?><plist><dict><key>snippetsTE2</key>")
                    .isEmpty());
        QCOMPARE(
            withoutTextExpanderCodes(u"%fillpopup:name=To:default=Ann:Bo% 50%% off, 5% more"_s),
            u"{argument name=\"To\" default=\"Ann\" options=\"Ann|Bo\"} 50% off, 5% more"_s);

        const auto table = snippetsFromFile("snippet,abbreviation,label\r\n"
                                            "\"Hi, \"\"you\"\"\nthere\",;hi,Greeting\r\n"
                                            "Bye,;bye,\r\n");
        QCOMPARE(table.size(), 2);
        QCOMPARE(table.at(0).value, u"Hi, \"you\"\nthere"_s);
        QCOMPARE(table.at(0).name, u"Greeting"_s);
        QCOMPARE(table.at(1).name, u";bye"_s);
        QCOMPARE(snippetsFromFile("addr;1 Road, Town\nbrb;Be right back\n").size(), 2);
        QVERIFY(snippetsFromFile("just a text\nof two lines, not a table\n").isEmpty());
    }

    static void hasReadySnippets() {
        QStringList names;
        QStringList keywords;
        for (const PaletteStore::Entry& ready : snippetLibrary()) {
            names << ready.name;
            keywords << ready.keyword;
            for (const auto& mark : placeholderMarks(ready.value)) {
                QVERIFY2(mark.valid, qPrintable(ready.name));
            }
        }
        QVERIFY(!names.isEmpty());
        QCOMPARE(names.removeDuplicates(), 0);
        QCOMPARE(keywords.removeDuplicates(), 0);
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
