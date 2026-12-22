// SPDX-License-Identifier: GPL-3.0-or-later
// The manifest, the protocol, packages and the store's list, mostly with hostile input.
#include "core/extensions/field_reader.h"
#include "core/extensions/manifest.h"
#include "core/extensions/package.h"
#include "core/extensions/protocol.h"
#include "core/extensions/store_index.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

#include <openssl/evp.h>

#include <array>
#include <memory>

using namespace Qt::StringLiterals;
using namespace daylayer::core;

namespace {

QJsonObject manifestObject() {
    return {{u"id"_s, u"branch-name"_s},
            {u"name"_s, u"Branch name"_s},
            {u"description"_s, u"Turns a title into a branch name."_s},
            {u"version"_s, u"1.0.0"_s},
            {u"protocol"_s, 1},
            {u"author"_s, u"A Person"_s},
            {u"license"_s, u"MIT"_s},
            {u"run"_s, QJsonArray{u"python3"_s, u"main.py"_s}},
            {u"commands"_s,
             QJsonArray{QJsonObject{{u"id"_s, u"make"_s}, {u"title"_s, u"Make a name"_s}}}}};
}

QByteArray json(const QJsonObject& object) {
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

// What is wrong with the manifest when `field` is `value`; nothing when it is right.
QString problemWith(const QString& field, const QJsonValue& value) {
    QJsonObject object = manifestObject();
    object.insert(field, value);
    QString problem;
    const auto manifest = parseManifest(json(object), problem);
    return manifest ? QString() : problem;
}

QString problemOf(const QByteArray& line) {
    QString problem;
    const auto message = parseExtensionMessage(line, problem);
    return message ? QString() : problem;
}

struct TarFile {
    QByteArray name;
    QByteArray data;
    char type = '0';
    QByteArray mode = "0000644";
};

QByteArray tarOf(const QList<TarFile>& files) {
    constexpr qsizetype kBlock = 512;
    QByteArray tar;
    for (const TarFile& file : files) {
        QByteArray header(kBlock, '\0');
        const auto put = [&header](qsizetype at, const QByteArray& text) {
            header.replace(at, text.size(), text);
        };
        put(0, file.name);
        put(100, file.mode);
        put(124, QByteArray::number(file.data.size(), 8).rightJustified(11, '0'));
        put(148, QByteArray(8, ' '));
        header[156] = file.type;
        put(257, QByteArray("ustar\00000", 8));
        qint64 sum = 0;
        for (const char c : header) {
            sum += static_cast<unsigned char>(c);
        }
        put(148, QByteArray::number(sum, 8).rightJustified(6, '0') + '\0');
        tar += header + file.data;
        tar += QByteArray((kBlock - file.data.size() % kBlock) % kBlock, '\0');
    }
    return tar + QByteArray(2 * kBlock, '\0');
}

QString tarProblem(const QByteArray& tar) {
    QString problem;
    const auto files = readPackage(tar, problem);
    return files ? QString() : problem;
}

// A key that lives as long as this test.
struct ThrowawayKey {
    ThrowawayKey() {
        size_t size = open.size();
        ok = pair != nullptr && EVP_PKEY_get_raw_public_key(pair.get(), open.data(), &size) == 1;
    }
    [[nodiscard]] QByteArray publicKey() const {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): as OpenSSL has bytes.
        return {reinterpret_cast<const char*>(open.data()), qsizetype(open.size())};
    }
    [[nodiscard]] QByteArray sign(const QByteArray& data) const {
        const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(),
                                                                              &EVP_MD_CTX_free);
        std::array<unsigned char, 64> signature{};
        size_t size = signature.size();
        EVP_DigestSignInit(context.get(), nullptr, nullptr, nullptr, pair.get());
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): as OpenSSL wants bytes.
        const auto* bytes = reinterpret_cast<const unsigned char*>(data.constData());
        EVP_DigestSign(context.get(), signature.data(), &size, bytes, size_t(data.size()));
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): as OpenSSL has bytes.
        return {reinterpret_cast<const char*>(signature.data()), qsizetype(size)};
    }

    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> pair{
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): OpenSSL has no other short way.
        EVP_PKEY_Q_keygen(nullptr, nullptr, "ED25519"), &EVP_PKEY_free};
    std::array<unsigned char, 32> open{};
    bool ok = false;
};

QJsonObject entryObject(const QByteArray& package) {
    const QByteArray sum = QCryptographicHash::hash(package, QCryptographicHash::Sha256).toHex();
    return {{u"manifest"_s, manifestObject()},
            {u"package"_s, QJsonObject{{u"name"_s, u"branch-name-1.0.0.tar"_s},
                                       {u"size"_s, package.size()},
                                       {u"sha256"_s, QString::fromLatin1(sum)}}},
            {u"source"_s, u"https://example.org/branch-name"_s},
            {u"published"_s, u"2026-12-22"_s}};
}

QByteArray indexOf(const QJsonArray& entries) {
    return json({{u"format"_s, 1},
                 {u"serial"_s, 7},
                 {u"made"_s, u"2026-12-22"_s},
                 {u"extensions"_s, entries}});
}

} // namespace

class TestExtensions : public QObject {
    Q_OBJECT

private slots:
    static void manifestIsRead();
    static void manifestMistakes_data();
    static void manifestMistakes();
    static void largeAndDeepJson();
    static void addedPermissionsOnly();
    static void linksToOpen();
    static void foldersToGrant();
    static void icons();
    static void listMessage();
    static void detailAndForm();
    static void badMessages_data();
    static void badMessages();
    static void hiddenCharactersShow();
    static void fieldValues();
    static void flood();
    static void packageRoundTrip();
    static void badPackages();
    static void swappingFolders();
    static void signatures();
    static void index();
    static void pictures();
};

// NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
void TestExtensions::manifestIsRead() {
    QJsonObject object = manifestObject();
    object.insert(
        u"preferences"_s,
        QJsonArray{QJsonObject{{u"name"_s, u"token"_s},
                               {u"title"_s, u"Token"_s},
                               {u"type"_s, u"password"_s},
                               {u"required"_s, true}},
                   QJsonObject{{u"name"_s, u"style"_s},
                               {u"title"_s, u"Style"_s},
                               {u"type"_s, u"choice"_s},
                               {u"value"_s, u"a"_s},
                               {u"choices"_s, QJsonArray{QJsonObject{{u"title"_s, u"A"_s},
                                                                     {u"value"_s, u"a"_s}}}}}});
    object.insert(u"permissions"_s,
                  QJsonObject{{u"hosts"_s, QJsonArray{u"api.example.org"_s}},
                              {u"folders"_s, QJsonArray{QJsonObject{{u"path"_s, u"~/Notes"_s},
                                                                    {u"write"_s, true}}}},
                              {u"clipboard"_s, true}});
    QString problem;
    const auto manifest = parseManifest(json(object), problem);
    QCOMPARE(problem, QString());
    QVERIFY(manifest.has_value());
    QCOMPARE(manifest->id, u"branch-name"_s);
    QCOMPARE(manifest->run, (QStringList{u"python3"_s, u"main.py"_s}));
    QCOMPARE(manifest->preferences.size(), 2);
    QCOMPARE(manifest->preferences.at(0).type, FieldType::Password);
    QCOMPARE(manifest->preferences.at(1).value, u"a"_s);
    QVERIFY(manifest->permissions.folders.at(0).write);
    QVERIFY(manifest->permissions.clipboard);
    QVERIFY(!manifest->permissions.notifications);
    QVERIFY(isNewer(u"1.10.0"_s, u"1.9.9"_s));
    QVERIFY(!isNewer(u"1.0.0"_s, u"1.0.0"_s));
}

void TestExtensions::manifestMistakes_data() {
    QTest::addColumn<QString>("field");
    QTest::addColumn<QJsonValue>("value");

    const auto permission = [](const QString& name, const QJsonValue& value) {
        return QJsonValue(QJsonObject{{name, value}});
    };
    const auto folder = [permission](const QString& path) {
        return permission(u"folders"_s, QJsonArray{QJsonObject{{u"path"_s, path}}});
    };
    QTest::newRow("unknown field") << u"titel"_s << QJsonValue(u"x"_s);
    QTest::newRow("path as id") << u"id"_s << QJsonValue(u"../etc"_s);
    QTest::newRow("capital id") << u"id"_s << QJsonValue(u"Branch"_s);
    QTest::newRow("number as name") << u"name"_s << QJsonValue(3);
    QTest::newRow("long name") << u"name"_s << QJsonValue(QString(41, u'x'));
    QTest::newRow("version") << u"version"_s << QJsonValue(u"1.0"_s);
    QTest::newRow("newer protocol") << u"protocol"_s << QJsonValue(2);
    QTest::newRow("no commands") << u"commands"_s << QJsonValue(QJsonArray());
    QTest::newRow("command that is no object")
        << u"commands"_s << QJsonValue(QJsonArray{u"make"_s});
    QTest::newRow("absolute program") << u"run"_s << QJsonValue(QJsonArray{u"/bin/sh"_s});
    QTest::newRow("program above") << u"run"_s << QJsonValue(QJsonArray{u"../../bin/sh"_s});
    QTest::newRow("program as option") << u"run"_s << QJsonValue(QJsonArray{u"--bind"_s});
    QTest::newRow("no program") << u"run"_s << QJsonValue(QJsonArray());
    QTest::newRow("home folder") << u"permissions"_s << folder(u"~"_s);
    QTest::newRow("home folder with a slash") << u"permissions"_s << folder(u"~/"_s);
    QTest::newRow("hidden folder") << u"permissions"_s << folder(u"~/.ssh"_s);
    QTest::newRow("hidden folder below") << u"permissions"_s << folder(u"~/a/.git"_s);
    QTest::newRow("folder above") << u"permissions"_s << folder(u"~/a/../../b"_s);
    QTest::newRow("system folder") << u"permissions"_s << folder(u"/etc"_s);
    QTest::newRow("host as address")
        << u"permissions"_s << permission(u"hosts"_s, QJsonArray{u"https://example.org/"_s});
    QTest::newRow("host as number")
        << u"permissions"_s << permission(u"hosts"_s, QJsonArray{u"127.0.0.1"_s});
    QTest::newRow("program with a path")
        << u"permissions"_s << permission(u"programs"_s, QJsonArray{u"/usr/bin/git"_s});
    QTest::newRow("unknown permission") << u"permissions"_s << permission(u"everything"_s, true);
    QTest::newRow("password with a value")
        << u"preferences"_s
        << QJsonValue(QJsonArray{QJsonObject{{u"name"_s, u"a"_s},
                                             {u"title"_s, u"A"_s},
                                             {u"type"_s, u"password"_s},
                                             {u"value"_s, u"secret"_s}}});
}

void TestExtensions::manifestMistakes() {
    QFETCH(const QString, field);
    QFETCH(const QJsonValue, value);
    QVERIFY(!problemWith(field, value).isEmpty());
}

void TestExtensions::largeAndDeepJson() {
    QString problem;
    QVERIFY(!readObject("{}" + QByteArray(100, ' '), 50, problem));
    QCOMPARE(jsonDepth("{\"a\": \"[[[{{{\", \"b\": [1, \"\\\"[[\"]}"), 2);
    const QByteArray deep = R"({"a":)" + QByteArray(100'000, '[') + QByteArray(100'000, ']') + '}';
    QVERIFY(!readObject(deep, 1'000'000, problem));
    QCOMPARE(problem, u"lists and objects nested too deeply"_s);
    QVERIFY(!readObject("[]", 50, problem));
    QVERIFY(!readObject("{", 50, problem));
}

void TestExtensions::addedPermissionsOnly() {
    ExtensionPermissions before;
    before.hosts = {u"a.org"_s};
    before.folders = {{.path = u"~/Notes"_s, .write = false}};
    ExtensionPermissions now = before;
    QVERIFY(addedPermissions(before, now).isEmpty());
    now.hosts << u"b.org"_s;
    now.folders = {{.path = u"~/Notes"_s, .write = true}};
    const ExtensionPermissions added = addedPermissions(before, now);
    QCOMPARE(added.hosts, QStringList{u"b.org"_s});
    QCOMPARE(added.folders.size(), 1); // Writing is new.
    // NOLINTNEXTLINE(readability-suspicious-call-argument): the other way round on purpose.
    QVERIFY(addedPermissions(now, before).isEmpty());
}

void TestExtensions::linksToOpen() {
    const QStringList links{u"example.org"_s, u"*.github.com"_s};
    QVERIFY(mayOpen(links, QUrl(u"https://example.org/a?b"_s)));
    QVERIFY(mayOpen(links, QUrl(u"https://gist.github.com/"_s)));
    QVERIFY(!mayOpen(links, QUrl(u"https://github.com/"_s)));
    QVERIFY(!mayOpen(links, QUrl(u"https://evilgithub.com/"_s)));
    QVERIFY(!mayOpen(links, QUrl(u"https://example.org.evil.org/"_s)));
    QVERIFY(!mayOpen(links, QUrl(u"https://example.org@evil.org/"_s)));
    QVERIFY(!mayOpen({u"*"_s}, QUrl(u"https://user:word@example.org/"_s)));
    QVERIFY(!mayOpen({u"*"_s}, QUrl(u"file:///etc/passwd"_s)));
    QVERIFY(!mayOpen({u"*"_s}, QUrl(u"javascript:alert(1)"_s)));
    QVERIFY(!mayOpen({}, QUrl(u"https://example.org/"_s)));
}

void TestExtensions::foldersToGrant() {
    const QString home = u"/home/me"_s;
    QVERIFY(isGrantable(u"/home/me/Notes"_s, home));
    QVERIFY(isGrantable(u"/mnt/disk/Notes"_s, home));
    QVERIFY(!isGrantable(u"/home/me"_s, home));
    QVERIFY(!isGrantable(u"/home"_s, home));
    QVERIFY(!isGrantable(u"/"_s, home));
    QVERIFY(!isGrantable(u"/home/me/.ssh"_s, home));
    QVERIFY(!isGrantable(u"/home/me/a/.git/b"_s, home));
    QVERIFY(!isGrantable(u"/home/you/Notes"_s, home));
    QVERIFY(!isGrantable(u"/run/user/1000"_s, home));
    QVERIFY(!isGrantable({}, home));
}

void TestExtensions::icons() {
    QCOMPARE(iconSource(u"folder"_s), u"icon:folder"_s);
    QCOMPARE(iconSource(u"#356ac3"_s), u"color:#356ac3"_s);
    QCOMPARE(iconSource(u"🌳"_s), u"text:🌳"_s);
    QCOMPARE(iconSource(u"file:///etc/passwd"_s), QString());
    QCOMPARE(iconSource(u"app:x"_s), QString());
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
void TestExtensions::listMessage() {
    QString problem;
    const auto message = parseExtensionMessage(
        R"({"type":"list","for":3,"title":"Trees","items":[{"title":"Oak","id":"1",
            "accessories":["20 m"],"actions":[{"title":"Copy","copy":"oak"},
            {"title":"Fell","run":"fell","confirm":true,"keys":"Ctrl+Shift+F"}]}],
            "sections":[{"title":"Small","items":[{"title":"Hazel"}]}]})",
        problem);
    QCOMPARE(problem, QString());
    QVERIFY(message.has_value());
    QCOMPARE(message->answers, 3);
    const ExtensionPage& page = message->page;
    QCOMPARE(page.kind, ExtensionPage::Kind::List);
    QCOMPARE(page.rows.size(), 2);
    QCOMPARE(page.rows.at(1).section, u"Small"_s);
    QCOMPARE(page.rows.at(0).actions.at(0).kind, ExtensionAction::Kind::Copy);
    QVERIFY(page.rows.at(0).actions.at(1).confirm);
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
void TestExtensions::detailAndForm() {
    QString problem;
    const auto detail = parseExtensionMessage(
        R"({"type":"detail","for":1,"markdown":"# Oak\nA tree","facts":[{"label":"a","value":"b"}]})",
        problem);
    QVERIFY2(detail.has_value(), qPrintable(problem));
    QCOMPARE(detail->page.markdown, u"# Oak\nA tree"_s);
    const auto form = parseExtensionMessage(
        R"({"type":"form","for":1,"fields":[{"name":"a","title":"A","required":true}],
            "problems":{"a":"Too short"}})",
        problem);
    QVERIFY2(form.has_value(), qPrintable(problem));
    QCOMPARE(form->page.problems.value(u"a"_s), u"Too short"_s);
    const auto sent = QJsonDocument::fromJson(submitMessage(4, {}, {{u"a"_s, u"x\ny"_s}}));
    QCOMPARE(sent[u"values"_s][u"a"_s].toString(), u"x\ny"_s);
    QCOMPARE(submitMessage(4, {}, {{u"a"_s, u"x\ny"_s}}).count('\n'), 1);
}

void TestExtensions::badMessages_data() {
    QTest::addColumn<QByteArray>("line");

    QTest::newRow("no JSON") << QByteArray("hello");
    QTest::newRow("no type") << QByteArray("{}");
    QTest::newRow("unknown type") << QByteArray(R"({"type":"exec","for":1})");
    QTest::newRow("page for nothing") << QByteArray(R"({"type":"list","items":[]})");
    QTest::newRow("negative number") << QByteArray(R"({"type":"list","for":-1})");
    QTest::newRow("half a number") << QByteArray(R"({"type":"list","for":1.5})");
    QTest::newRow("huge number") << QByteArray(R"({"type":"list","for":1e300})");
    QTest::newRow("row without a title")
        << QByteArray(R"({"type":"list","for":1,"items":[{"id":"a"}]})");
    QTest::newRow("two kinds of action") << QByteArray(
        R"({"type":"detail","for":1,"markdown":"x","actions":[{"title":"a","run":"b","copy":"c"}]})");
    QTest::newRow("file to open") << QByteArray(
        R"({"type":"detail","for":1,"markdown":"x","actions":[{"title":"a","open":"file:///x"}]})");
    QTest::newRow("keys of the system") << QByteArray(
        R"({"type":"detail","for":1,"markdown":"x","actions":[{"title":"a","run":"b","keys":"Enter"}]})");
    QTest::newRow("choice without choices") << QByteArray(
        R"({"type":"form","for":1,"fields":[{"name":"a","title":"A","type":"choice"}]})");
    QTest::newRow("problem of no field") << QByteArray(
        R"({"type":"form","for":1,"fields":[{"name":"a","title":"A"}],"problems":{"b":"x"}})");
    QByteArray many = R"({"type":"list","for":1,"items":[)";
    for (int i = 0; i < 501; ++i) {
        many += (i > 0 ? "," : "") + QByteArray(R"({"title":"x"})");
    }
    QTest::newRow("too many rows") << many + "]}";
    QTest::newRow("long title") << QByteArray(R"({"type":"toast","text":")") +
                                       QByteArray(2'001, 'x') + "\"}";
}

void TestExtensions::badMessages() {
    QFETCH(const QByteArray, line);
    QVERIFY(!problemOf(line).isEmpty());
}

void TestExtensions::hiddenCharactersShow() {
    QString problem;
    const QJsonObject said{{u"type"_s, u"toast"_s}, {u"text"_s, u"a\u202Eb\nc"_s}};
    const auto message = parseExtensionMessage(json(said), problem);
    QVERIFY(message.has_value());
    QCOMPARE(message->text, u"a‹U+202E›b c"_s);
    // A long line is cut.
    const QJsonObject wordy{{u"type"_s, u"toast"_s}, {u"text"_s, QString(300, u'x')}};
    QCOMPARE(parseExtensionMessage(json(wordy), problem)->text.size(), 200);
    // The joiners that Hindi and emoji need stay.
    const QJsonObject joined{{u"type"_s, u"toast"_s}, {u"text"_s, u"क्\u200Dष"_s}};
    QCOMPARE(parseExtensionMessage(json(joined), problem)->text, u"क्\u200Dष"_s);
}

void TestExtensions::fieldValues() {
    ExtensionField field;
    field.name = u"a"_s;
    field.title = u"A"_s;
    QCOMPARE(fieldProblem(field, {}), QString());
    field.required = true;
    QVERIFY(!fieldProblem(field, {}).isEmpty());
    QVERIFY(!fieldProblem(field, u"x\ny"_s).isEmpty());
    field.type = FieldType::Lines;
    QVERIFY(fieldProblem(field, u"x\ny"_s).isEmpty());
    field.type = FieldType::Choice;
    field.choices = {{.title = u"One"_s, .value = u"1"_s}};
    QVERIFY(fieldProblem(field, u"1"_s).isEmpty());
    QVERIFY(!fieldProblem(field, u"One"_s).isEmpty());
}

void TestExtensions::flood() {
    FloodGuard guard;
    QVERIFY(guard.take(0, FloodGuard::kMostMessages, 0));
    QVERIFY(!guard.take(1, 1, 0));
    QVERIFY(guard.take(FloodGuard::kWindowMs + 2, 1, 0));
    QVERIFY(!guard.take(FloodGuard::kWindowMs + 3, 0, FloodGuard::kMostBytes + 1));
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
void TestExtensions::packageRoundTrip() {
    const QByteArray tar = tarOf({{.name = "daylayer.json", .data = "{}"},
                                  {.name = "src/", .data = {}, .type = '5'},
                                  {.name = "src/main.py", .data = "print()", .mode = "0000755"}});
    QString problem;
    const auto files = readPackage(tar, problem);
    QVERIFY2(files.has_value(), qPrintable(problem));
    QCOMPARE(files->size(), 2);
    QVERIFY(files->at(1).runs);

    const QTemporaryDir folder;
    const QString target = folder.filePath(u"one"_s);
    QCOMPARE(writePackage(*files, target), QString());
    QFile written(target + u"/src/main.py"_s);
    QVERIFY(written.open(QIODevice::ReadOnly));
    QCOMPARE(written.readAll(), QByteArray("print()"));
    QVERIFY(written.permissions().testFlag(QFile::ExeOwner));
    QVERIFY(!written.permissions().testFlag(QFile::ReadOther));
    QVERIFY(!writePackage(*files, target).isEmpty()); // It is there already.
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
void TestExtensions::badPackages() {
    for (const QByteArray& name :
         {QByteArray("../a"), QByteArray("/etc/a"), QByteArray("a/../../b"), QByteArray("a//b"),
          QByteArray(".hidden"), QByteArray("a\\b"), QByteArray("a\nb"), QByteArray("./a")}) {
        QVERIFY2(!tarProblem(tarOf({{.name = name, .data = "x"}})).isEmpty(), name.constData());
    }
    for (const char type : {'1', '2', '3', '4', '6', '7', 'x', 'g', 'L', 'K'}) {
        QVERIFY(!tarProblem(tarOf({{.name = "a", .data = {}, .type = type}})).isEmpty());
    }
    QVERIFY(!tarProblem(tarOf({{.name = "a", .data = "x"}, {.name = "A", .data = "y"}})).isEmpty());
    QVERIFY(!tarProblem({}).isEmpty());
    QVERIFY(!tarProblem(QByteArray(1024, '\0')).isEmpty());
    const QByteArray good = tarOf({{.name = "a", .data = "x"}});
    QVERIFY(tarProblem(good).isEmpty());
    QVERIFY(!tarProblem(good.first(512)).isEmpty());
    QVERIFY(!tarProblem(good.first(1024)).isEmpty()); // Without its end.
    QByteArray changed = good;
    changed[0] = 'b';
    QVERIFY(!tarProblem(changed).isEmpty()); // The header's checksum.
    QList<TarFile> many;
    for (int i = 0; i <= kMostPackageFiles; ++i) {
        many.append({.name = QByteArray::number(i), .data = {}});
    }
    QVERIFY(!tarProblem(tarOf(many)).isEmpty());
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
void TestExtensions::swappingFolders() {
    const QTemporaryDir folder;
    const QString target = folder.filePath(u"one"_s);
    const QString fresh = folder.filePath(u".new-one"_s);
    QCOMPARE(writePackage({{.path = u"old"_s, .data = "1"}}, target), QString());
    QCOMPARE(writePackage({{.path = u"new"_s, .data = "2"}}, fresh), QString());
    QCOMPARE(swapFolder(fresh, target), QString());
    QVERIFY(QFile::exists(target + u"/new"_s));
    QVERIFY(!QFile::exists(target + u"/old"_s));
    // Cut off after the first of the two steps, the old one comes back.
    QVERIFY(QDir().rename(target, folder.filePath(u".old-one"_s)));
    QVERIFY(QDir().mkpath(fresh));
    mendFolders(folder.path());
    QVERIFY(QFile::exists(target + u"/new"_s));
    QVERIFY(!QFile::exists(fresh));
}

void TestExtensions::signatures() {
    const ThrowawayKey key;
    QVERIFY(key.ok);
    const QByteArray data = "a list";
    const QByteArray signature = key.sign(data);
    QVERIFY(isSigned(data, signature, key.publicKey()));
    QVERIFY(!isSigned(data + ' ', signature, key.publicKey()));
    QByteArray changed = signature;
    changed[5] = static_cast<char>(changed.at(5) ^ 1);
    QVERIFY(!isSigned(data, changed, key.publicKey()));
    QVERIFY(!isSigned(data, signature, ThrowawayKey().publicKey()));
    QVERIFY(!isSigned(data, signature, {})); // The store that is not open.
    QVERIFY(!isSigned(data, {}, key.publicKey()));
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): QCOMPARE's own branches.
void TestExtensions::index() {
    const QByteArray package = "a package";
    QJsonObject withdrawn = entryObject(package);
    QJsonObject other = manifestObject();
    other.insert(u"id"_s, u"other"_s);
    withdrawn.insert(u"manifest"_s, other);
    withdrawn.insert(u"withdrawn"_s, u"It read too much."_s);
    QJsonObject newer = entryObject(package);
    QJsonObject later = manifestObject();
    later.insert(u"protocol"_s, 2);
    later.insert(u"id"_s, u"later"_s);
    newer.insert(u"manifest"_s, later);
    newer.insert(u"withdrawn"_s, u"A hole in it."_s);
    QString problem;
    const auto index =
        parseIndex(indexOf({entryObject(package), withdrawn, newer, u"nonsense"_s}), problem);
    QVERIFY2(index.has_value(), qPrintable(problem));
    QCOMPARE(index->serial, 7);
    QCOMPARE(index->entries.size(), 2);
    QCOMPARE(index->skipped, 2);
    QVERIFY(index->entries.at(0).package.isRight(package));
    QVERIFY(!index->entries.at(0).package.isRight(package + ' '));
    QCOMPARE(index->entries.at(1).withdrawn, u"It read too much."_s);
    // Turned off although this Daylayer cannot read the rest of its entry.
    QCOMPARE(index->withdrawn.value(u"later"_s), u"A hole in it."_s);
    QCOMPARE(index->withdrawn.size(), 2);

    QJsonObject elsewhere = entryObject(package);
    elsewhere.insert(
        u"package"_s,
        QJsonObject{{u"name"_s, u"../x"_s}, {u"size"_s, 1}, {u"sha256"_s, QString(64, u'0')}});
    QJsonObject unsafe = entryObject(package);
    unsafe.insert(u"source"_s, u"http://example.org/"_s);
    const auto bad = parseIndex(indexOf({elsewhere, unsafe}), problem);
    QVERIFY(bad.has_value());
    QCOMPARE(bad->skipped, 2);
    QVERIFY(!parseIndex("{}", problem));
}

void TestExtensions::pictures() {
    const auto png = [](quint8 width) {
        return QByteArray("\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\0", 19) + static_cast<char>(width) +
               QByteArray("\0\0\0\x10", 4);
    };
    QVERIFY(isSmallPng(png(16), 100));
    QVERIFY(!isSmallPng(png(101), 100));
    QVERIFY(!isSmallPng(png(0), 100));
    QVERIFY(!isSmallPng("<svg/>", 100));
}

QTEST_GUILESS_MAIN(TestExtensions)
#include "test_extensions.moc"
