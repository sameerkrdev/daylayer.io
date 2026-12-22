// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/ai_library.h"
#include "core/ai/chat_habits.h"
#include "core/ai/memory.h"
#include "core/ai/office_text.h"
#include "core/ai/tools/tool_settings.h"

#include <QTemporaryDir>
#include <QTest>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

const char* const kDocx =
    "<?xml version='1.0'?><w:document xmlns:w='w' xmlns:mc='mc'><w:body>"
    "<w:p><w:pPr><w:tabs><w:tab/></w:tabs></w:pPr><w:r><w:t>Hello</w:t></w:r>"
    "<w:r><w:tab/><w:t>there</w:t></w:r><w:del><w:r><w:delText>gone</w:delText></w:r></w:del></w:p>"
    "<mc:AlternateContent><mc:Choice><w:p><w:r><w:t>once</w:t></w:r></w:p></mc:Choice>"
    "<mc:Fallback><w:p><w:r><w:t>twice</w:t></w:r></w:p></mc:Fallback></mc:AlternateContent>"
    "<w:tbl><w:tr><w:tc><w:p><w:r><w:t>a</w:t></w:r></w:p></w:tc>"
    "<w:tc><w:p><w:r><w:t>b</w:t></w:r></w:p></w:tc></w:tr></w:tbl></w:body></w:document>";
const char* const kOdt =
    "<?xml version='1.0'?><o:document-content xmlns:o='o' xmlns:t='t'>\n <t:h>Title</t:h>\n"
    " <t:p>One<t:s/><t:span>two</t:span><t:line-break/>three"
    "<o:annotation><t:p>a comment</t:p></o:annotation></t:p></o:document-content>";
// The list of texts after the sheet, as Excel writes them.
const char* const kXlsx =
    "<?xml version='1.0'?><worksheet><sheetData><row>"
    "<c r='A1' t='s'><v>1</v></c><c r='C1'><f>1+1</f><v>2</v></c></row>"
    "<row><c r='B2' t='inlineStr'><is><t>in place</t></is></c></row></sheetData></worksheet>"
    "<?xml version='1.0'?><sst><si><t>zero</t></si><si><r><t>o</t></r><r><t>ne</t></r></si></sst>";
const char* const kPptx =
    "<?xml version='1.0'?><p:sld xmlns:p='p' xmlns:a='a'><a:p><a:r><a:t>First</a:t></a:r></a:p>"
    "</p:sld><?xml version='1.0'?><p:sld xmlns:p='p' xmlns:a='a'><a:p><a:r><a:t>Second</a:t>"
    "</a:r></a:p></p:sld>";

Chat chatOf(const QString& id, const QDateTime& updated) {
    Chat chat;
    chat.id = id;
    chat.updated = updated;
    chat.turns = {{.role = u"user"_s, .text = u"Hi"_s, .model = {}, .problem = {}}};
    return chat;
}

} // namespace

class TestAiChats : public QObject {
    Q_OBJECT

private slots:
    static void officeFiles_data() {
        QTest::addColumn<QByteArray>("xml");
        QTest::addColumn<QString>("text");
        QTest::newRow("docx") << QByteArray(kDocx) << u"Hello\tthere\nonce\na \tb"_s;
        QTest::newRow("odt") << QByteArray(kOdt) << u"Title\nOne two\nthree"_s;
        QTest::newRow("xlsx") << QByteArray(kXlsx) << u"one\t\t2\n\tin place"_s;
        QTest::newRow("pptx") << QByteArray(kPptx) << u"First\n\nSecond"_s;
        QTest::newRow("no declaration")
            << QByteArray("<document><p><t>Text</t></p></document>") << u"Text"_s;
        QTest::newRow("cut off") << QByteArray("<?xml version='1.0'?><document><p><t>Half</t>")
                                 << u"Half"_s;
        QTest::newRow("not XML") << QByteArray("PK\x03\x04") << QString();
        QTest::newRow("empty") << QByteArray() << QString();
    }
    static void officeFiles() {
        QFETCH(const QByteArray, xml);
        QFETCH(const QString, text);
        QCOMPARE(officeText(xml).text, text);
        QVERIFY(!officeText(xml).cut);
    }

    // One long text that ever so many cells show.
    static void officeTextHasALimit() {
        const QByteArray xml = "<?xml version='1.0'?><worksheet><row>" +
                               QByteArray("<c t='s'><v>0</v></c>").repeated(1000) +
                               "</row></worksheet><?xml version='1.0'?><sst><si><t>" +
                               QByteArray(100'000, 'x') + "</t></si></sst>";
        const OfficeText read = officeText(xml);
        QVERIFY(read.cut);
        QVERIFY(read.text.size() <= kMostOfficeText);
    }

    static void officeEndings() {
        QCOMPARE(officeParts(u"DOCX"_s), QStringList{u"word/document.xml"_s});
        QVERIFY(officeParts(u"doc"_s).isEmpty());
        QVERIFY(officeParts(u"zip"_s).isEmpty());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void whichChatOpens() {
        const QDateTime now = QDateTime::currentDateTime();
        Chat archived = chatOf(u"archived"_s, now);
        archived.archived = true;
        Chat empty = chatOf(u"empty"_s, now);
        empty.turns.clear();
        const QList<Chat> chats{chatOf(u"old"_s, now.addSecs(-3600)),
                                chatOf(u"new"_s, now.addSecs(-240)), archived, empty};
        QCOMPARE(chatToGoOnWith(chats, now, 5), u"new"_s);
        QCOMPARE(chatToGoOnWith(chats, now, 4), QString());
        QCOMPARE(chatToGoOnWith(chats, now, 0), QString());
        QCOMPARE(chatToGoOnWith(chats, now.addYears(1), -1), u"new"_s);
        QCOMPARE(chatToGoOnWith({}, now, -1), QString());

        QCOMPARE(chatBeside(chats, u"empty"_s, 1), u"new"_s);
        QCOMPARE(chatBeside(chats, u"empty"_s, -1), QString());
        QCOMPARE(chatBeside(chats, u"new"_s, 1), u"old"_s);
        QCOMPARE(chatBeside(chats, u"old"_s, 1), QString());
        QCOMPARE(chatBeside(chats, u"old"_s, -1), u"new"_s);
    }

    static void whichChatsAreArchived() {
        const QDateTime now = QDateTime::currentDateTime();
        Chat pinned = chatOf(u"pinned"_s, now.addDays(-90));
        pinned.pinned = true;
        Chat unread = chatOf(u"unread"_s, now.addDays(-90));
        unread.unread = true;
        const QList<Chat> chats{chatOf(u"old"_s, now.addDays(-8)),
                                chatOf(u"new"_s, now.addDays(-6)), pinned, unread};
        QCOMPARE(chatsToArchive(chats, now, 7), QStringList{u"old"_s});
        QVERIFY(chatsToArchive(chats, now, 0).isEmpty());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void commandAndPresetFields() {
        const QTemporaryDir folder;
        const QString path = folder.filePath(u"library.json"_s);
        {
            AiLibrary library(path);
            library.setCommand({.id = {},
                                .name = u"C"_s,
                                .prompt = u"P"_s,
                                .model = {},
                                .output = u"show"_s,
                                .effort = u"high"_s,
                                .creativity = u"wild"_s});
            library.setPreset({.id = {},
                               .name = u"P"_s,
                               .instructions = u"I"_s,
                               .model = u"ollama/x"_s,
                               .locked = true});
        }
        const AiLibrary library(path);
        QCOMPARE(library.commands().size(), 1);
        QCOMPARE(library.commands().constFirst().effort, u"high"_s);
        QCOMPARE(library.commands().constFirst().creativity, QString()); // No such level.
        QCOMPARE(library.presets().size(), 1);
        QVERIFY(library.presets().constFirst().locked);
    }

    static void projectNotes() {
        const QTemporaryDir folder;
        const QString path = folder.filePath(u"tools.json"_s);
        {
            ToolSettings settings(path);
            settings.setProject({.id = u"p"_s,
                                 .name = u"Bees"_s,
                                 .instructions = {},
                                 .files = {},
                                 .memory = {.model = u"ollama/x"_s, .facts = {u"Two hives"_s}}});
        }
        const ToolSettings settings(path);
        QCOMPARE(settings.projects().size(), 1);
        QCOMPARE(settings.projects().constFirst().memory.model, u"ollama/x"_s);
        QCOMPARE(settings.projects().constFirst().memory.facts, QStringList{u"Two hives"_s});

        const Chat chat = chatOf(u"a"_s, QDateTime::currentDateTime());
        QVERIFY(memoryRequest({chat}, {}, {}, u"Bees"_s).contains(u"the project \"Bees\""_s));
    }
};

QTEST_GUILESS_MAIN(TestAiChats)
#include "test_ai_chats.moc"
