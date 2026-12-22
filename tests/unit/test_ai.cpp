// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/ai/ai_library.h"
#include "core/ai/answer_blocks.h"
#include "core/ai/chat_store.h"
#include "core/ai/provider.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

using namespace daylayer::core;
using namespace Qt::StringLiterals;

namespace {

// The whole answer, fed in pieces of `size` bytes.
QString readAll(AiStream& stream, const QByteArray& bytes, qsizetype size) {
    QString text;
    for (qsizetype at = 0; at < bytes.size(); at += size) {
        text += stream.feed(bytes.mid(at, size));
    }
    return text + stream.finish();
}

} // namespace

class TestAi : public QObject {
    Q_OBJECT

private slots:
    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void plainHttpStaysOnThisComputer() {
        QVERIFY(isAllowedAddress(u"https://example.com/v1"_s));
        QVERIFY(isAllowedAddress(u"http://127.0.0.1:1234/v1"_s));
        QVERIFY(isAllowedAddress(u"http://localhost:8080"_s));
        QVERIFY(isAllowedAddress(u"http://[::1]:8080"_s));
        QVERIFY(!isAllowedAddress(u"http://example.com/v1"_s));
        QVERIFY(!isAllowedAddress(u"http://192.168.1.4:11434"_s));
        QVERIFY(!isAllowedAddress(u"http://127.0.0.1.example.com"_s));
        QVERIFY(!isAllowedAddress(u"http://localhost.example.com"_s));
        QVERIFY(!isAllowedAddress(u"http://127.0.0.1@example.com"_s));
        QVERIFY(!isAllowedAddress(u"https://user:pass@example.com"_s));
        QVERIFY(!isAllowedAddress(u"file:///etc/passwd"_s));
        QVERIFY(!isAllowedAddress(u"example.com/v1"_s));
        QVERIFY(!isAllowedAddress({}));
    }

    static void keysBelongToAServer() {
        QCOMPARE(serverOf(u"https://a.example/v1"_s), serverOf(u"https://a.example/v2/x"_s));
        QVERIFY(serverOf(u"https://a.example/v1"_s) != serverOf(u"https://b.example/v1"_s));
        QVERIFY(serverOf(u"http://127.0.0.1:1/v1"_s) != serverOf(u"http://127.0.0.1:2/v1"_s));
        const AiProvider provider{.id = {},
                                  .name = {},
                                  .api = AiApi::OpenAi,
                                  .address = u"https://a.example/v1/"_s,
                                  .keyVariable = {},
                                  .models = {}};
        QCOMPARE(aiUrl(provider, u"models"_s), QUrl(u"https://a.example/v1/models"_s));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void namesForCommandLines() {
        QVERIFY(isModelName(u"hf.co/some/Model-GGUF:Q4_K_M"_s));
        QVERIFY(!isModelName(u"--dangerously-skip-permissions"_s));
        QVERIFY(!isModelName(u"a b"_s));
        QVERIFY(!isModelName({}));
        QVERIFY(isVariableName(u"GROQ_API_KEY"_s));
        QVERIFY(!isVariableName(u"sk-123"_s));
        QVERIFY(isOllamaCloud(u"gpt-oss:120b-cloud"_s));
        QVERIFY(isOllamaCloud(u"glm:cloud"_s));
        QVERIFY(!isOllamaCloud(u"llama3.2:latest"_s));
    }

    static void requests() {
        const QList<AiMessage> messages{{.role = u"system"_s, .text = u"Be brief."_s},
                                        {.role = u"user"_s, .text = u"Hi \"there\""_s}};
        const QJsonObject openAi =
            QJsonDocument::fromJson(aiRequest(AiApi::OpenAi, u"m"_s, messages)).object();
        QCOMPARE(openAi.value(u"model"_s).toString(), u"m"_s);
        QVERIFY(openAi.value(u"stream"_s).toBool());
        QCOMPARE(openAi.value(u"messages"_s)[1][u"content"_s].toString(), u"Hi \"there\""_s);
        QVERIFY(!openAi.contains(u"options"_s));
        const QJsonObject ollama =
            QJsonDocument::fromJson(aiRequest(AiApi::Ollama, u"m"_s, messages)).object();
        QCOMPARE(ollama.value(u"options"_s)[u"num_ctx"_s].toInt(), 8192);
        const QByteArray claude = aiRequest(AiApi::Claude, {}, messages);
        QVERIFY(claude.contains("Be brief.") && claude.contains("Hi \"there\""));
        QCOMPARE(aiRequest(AiApi::Claude, {}, {messages.at(1)}), "Hi \"there\"");
    }

    static void readsOllama_data() { sizes(); }
    static void readsOllama() {
        QFETCH(const int, size);
        AiStream stream(AiApi::Ollama);
        QCOMPARE(readAll(stream,
                         R"({"message":{"role":"assistant","content":"Grüß"},"done":false}
{"message":{"content":" Gott"},"done":false}
{"message":{"content":""},"done":true,"done_reason":"stop"})"_ba,
                         size),
                 u"Grüß Gott"_s);
        QVERIFY(stream.done());
        QVERIFY(!stream.tooLong());
        QVERIFY(stream.error().isEmpty());
    }

    static void readsOpenAi_data() { sizes(); }
    static void readsOpenAi() {
        QFETCH(const int, size);
        AiStream stream(AiApi::OpenAi);
        QCOMPARE(readAll(stream,
                         ": keep-alive\r\n\r\ndata: {\"choices\":[{\"delta\":{\"role\":"
                         "\"assistant\"}}]}\r\n\r\ndata: {\"choices\":[{\"delta\":{\"content\":"
                         "\"One\\n\"}}]}\n\ndata:{\"choices\":[{\"delta\":{\"content\":\"two\"},"
                         "\"finish_reason\":\"length\"}]}\n\ndata: {\"choices\":[],\"usage\":{}}"
                         "\n\ndata: [DONE]\n\n",
                         size),
                 u"One\ntwo"_s);
        QVERIFY(stream.done());
        QVERIFY(stream.tooLong());
    }

    static void readsClaude() {
        AiStream stream(AiApi::Claude);
        QCOMPARE(readAll(stream,
                         R"({"type":"system","subtype":"init","tools":[]}
{"type":"stream_event","event":{"type":"content_block_delta","delta":{"type":"thinking_delta","thinking":"hm"}}}
{"type":"stream_event","event":{"type":"content_block_delta","delta":{"type":"text_delta","text":"hel"}}}
{"type":"stream_event","event":{"type":"content_block_delta","delta":{"type":"text_delta","text":"lo"}}}
{"type":"assistant","message":{"content":[{"type":"text","text":"hello"}]}}
{"type":"result","subtype":"success","is_error":false,"result":"hello"})",
                         7),
                 u"hello"_s);
        QVERIFY(stream.done());
        AiStream refused(AiApi::Claude);
        QVERIFY(refused
                    .feed("{\"type\":\"result\",\"is_error\":true,\"result\":\"Not logged "
                          "in\"}\n")
                    .isEmpty());
        QCOMPARE(refused.error(), u"Not logged in"_s);
    }

    static void anAnswerThatBreaksOffIsNotDone() {
        AiStream stream(AiApi::OpenAi);
        QCOMPARE(readAll(stream, "data: {\"choices\":[{\"delta\":{\"content\":\"Half\"}}]}\n", 9),
                 u"Half"_s);
        QVERIFY(!stream.done());
    }

    static void errors() {
        QCOMPARE(aiErrorText(R"({"error":{"message":"No such model"}})"), u"No such model"_s);
        QCOMPARE(aiErrorText(R"({"error":"model not found"})"), u"model not found"_s);
        QCOMPARE(aiErrorText(R"([{"error":{"message":"Bad key"}}])"), u"Bad key"_s);
        QCOMPARE(aiErrorText(R"({"detail":"Not authenticated"})"), u"Not authenticated"_s);
        QVERIFY(aiErrorText("<html>").isEmpty());
        AiStream stream(AiApi::OpenAi);
        QVERIFY(stream.feed("data: {\"error\":{\"message\":\"Overloaded\"}}\n").isEmpty());
        QCOMPARE(stream.error(), u"Overloaded"_s);
    }

    static void models() {
        QCOMPARE(aiModels(AiApi::Ollama, R"({"models":[{"name":"z:1"},{"name":"a:1"}]})"),
                 (QStringList{u"z:1"_s, u"a:1"_s}));
        QCOMPARE(aiModels(AiApi::OpenAi, R"({"data":[{"id":"b"},{"id":"A"},{"id":"--x"}]})"),
                 (QStringList{u"A"_s, u"b"_s}));
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void blocks() {
        const QList<AnswerBlock> found =
            answerBlocks(u"Text\n\n```cpp\nint a;\n\n~~~\n```\nMore\n````\n```\n````\n"_s);
        QCOMPARE(found.size(), 4);
        QCOMPARE(found.at(0), (AnswerBlock{.code = false, .language = {}, .text = u"Text"_s}));
        QCOMPARE(found.at(1),
                 (AnswerBlock{.code = true, .language = u"cpp"_s, .text = u"int a;\n\n~~~"_s}));
        QCOMPARE(found.at(2).text, u"More"_s);
        QCOMPARE(found.at(3).text, u"```"_s);
        // While it arrives.
        const QList<AnswerBlock> open = answerBlocks(u"```\nhalf"_s);
        QCOMPARE(open.size(), 1);
        QVERIFY(open.at(0).code);
        QCOMPARE(open.at(0).text, u"half"_s);
        QVERIFY(answerBlocks({}).isEmpty());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void chatsArePrivateFiles() {
        const QTemporaryDir root;
        const QString folder = root.path() + u"/chats"_s;
        const ChatStore store(folder);
        const Chat chat{
            .id = QUuid::createUuid().toString(QUuid::WithoutBraces),
            .title = u"Trees"_s,
            .pinned = true,
            .updated = QDateTime::fromMSecsSinceEpoch(1'700'000'000'123),
            .model = u"ollama/x"_s,
            .preset = u"p"_s,
            .turns = {{.role = u"user"_s, .text = u"Why?"_s, .model = {}, .problem = {}},
                      {.role = u"assistant"_s,
                       .text = u"Because"_s,
                       .model = u"x"_s,
                       .problem = u"Stopped."_s}}};
        QVERIFY(store.save(chat));
        QCOMPARE(store.load(), QList<Chat>{chat});
        const QString file = folder + u'/' + chat.id + u".json"_s;
        const auto others = QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup |
                            QFile::ReadOther | QFile::WriteOther | QFile::ExeOther;
        QVERIFY(!(QFileInfo(file).permissions() & others));
        QVERIFY(!(QFileInfo(folder).permissions() & others));
        QVERIFY(chatMatches(chat, u"tree because"_s));
        QVERIFY(!chatMatches(chat, u"tree stone"_s));
        // An id cannot lead out of the folder.
        QVERIFY(!store.remove(u"../library"_s));
        Chat bad = chat;
        bad.id = u"../bad"_s;
        QVERIFY(!store.save(bad));
        QVERIFY(store.remove(chat.id));
        QVERIFY(store.load().isEmpty());
    }

    // NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
    static void libraryComesBack() {
        const QTemporaryDir root;
        const QString path = root.path() + u"/ai/library.json"_s;
        QString id;
        {
            AiLibrary library(path);
            id = library.setCommand({.id = {},
                                     .name = u"Shout"_s,
                                     .prompt = u"{selection}!"_s,
                                     .model = u"claude"_s,
                                     .output = u"type"_s});
            library.setProfile(u"A nurse"_s);
            library.setRemembered({u"Metric units"_s});
            library.setProvider({.id = {},
                                 .name = u"Mine"_s,
                                 .api = AiApi::OpenAi,
                                 .address = u"https://a.example/v1"_s,
                                 .keyVariable = u"KEY"_s,
                                 .models = {u"m"_s}});
        }
        AiLibrary library(path);
        QCOMPARE(library.commands().size(), 1);
        QCOMPARE(library.commands().at(0).id, id);
        QCOMPARE(library.commands().at(0).output, u"type"_s);
        QCOMPARE(library.providers().at(0).models, QStringList{u"m"_s});
        QCOMPARE(library.profile(), u"A nurse"_s);
        QCOMPARE(library.remembered(), QStringList{u"Metric units"_s});
        QVERIFY(!(QFileInfo(path).permissions() & (QFile::ReadGroup | QFile::ReadOther)));

        // What is exported says nothing about the user or where texts go.
        const QByteArray exported = library.exported();
        QVERIFY(!exported.contains("claude") && !exported.contains("nurse") &&
                !exported.contains("example"));
        library.remove(id);
        QVERIFY(library.commands().isEmpty());
        QCOMPARE(library.import(exported), 1);
        QCOMPARE(library.commands().at(0).name, u"Shout"_s);
        QVERIFY(library.commands().at(0).id != id);
    }

    static void importsOtherFiles() {
        const QTemporaryDir root;
        AiLibrary library(root.path() + u"/library.json"_s);
        QCOMPARE(library.import(R"([{"title":"A","prompt":"x","model":"claude","output":"run"},
            {"name":"B","instructions":"y"},{"name":"","prompt":"z"},{"name":"C"},7])"),
                 2);
        QVERIFY(library.commands().at(0).model.isEmpty());
        QCOMPARE(library.commands().at(0).output, u"show"_s);
        QCOMPARE(library.presets().at(0).instructions, u"y"_s);
        QCOMPARE(library.import("not json"), 0);
    }

    static void aBrokenLibraryIsKeptAside() {
        const QTemporaryDir root;
        const QString path = root.path() + u"/library.json"_s;
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{half");
        file.close();
        AiLibrary library(path);
        library.setProfile(u"x"_s);
        QVERIFY(QFile::exists(path + u".broken"_s));
    }

private: // NOLINT(readability-redundant-access-specifiers)
    static void sizes() {
        QTest::addColumn<int>("size");
        QTest::newRow("byte by byte") << 1;
        QTest::newRow("in pieces") << 11;
        QTest::newRow("at once") << 10'000;
    }
};

QTEST_GUILESS_MAIN(TestAi)
#include "test_ai.moc"
