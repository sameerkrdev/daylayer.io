// SPDX-License-Identifier: GPL-3.0-or-later
// The program of an extension, with shell scripts in its place: what it says, and what happens
// when it misbehaves.
#include "core/extensions/protocol.h"
#include "extensions/extension_process.h"
#include "extensions/sandbox.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace daylayer;
using app::ExtensionProcess;

namespace {

// Answers the first message with a page.
constexpr auto kAnswer =
    "read line\necho '{\"type\":\"toast\",\"text\":\"Hello\",\"for\":1}'\nread rest\n";

core::ExtensionManifest manifest() {
    core::ExtensionManifest result;
    result.id = u"a-test"_s;
    result.run = QStringList{u"main.sh"_s};
    return result;
}

} // namespace

class TestExtensionProcess : public QObject {
    Q_OBJECT

private slots:
    static void answers();
    static void stopsWhenAsked();
    static void refusesNonsense();
    static void stopsAFlood();
    static void saysThatItEnded();
    static void missingProgram();
    static void theBox();

    // NOLINTNEXTLINE(readability-redundant-access-specifiers): the ones above are slots.
private:
    [[nodiscard]] static ExtensionProcess::Setup setup(const QTemporaryDir& folder,
                                                       const QByteArray& script);
    // What the user reads when it ends after one message.
    [[nodiscard]] static QString problemOf(const QByteArray& script);
};

ExtensionProcess::Setup TestExtensionProcess::setup(const QTemporaryDir& folder,
                                                    const QByteArray& script) {
    QFile file(folder.filePath(u"main.sh"_s));
    if (file.open(QIODevice::WriteOnly)) {
        file.write("#!/bin/sh\n" + script);
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    return {.manifest = manifest(),
            .folder = folder.path(),
            .data = folder.filePath(u"own"_s),
            .boxed = false};
}

QString TestExtensionProcess::problemOf(const QByteArray& script) {
    const QTemporaryDir folder;
    ExtensionProcess program(setup(folder, script));
    QSignalSpy ended(&program, &ExtensionProcess::ended);
    program.ask(core::openMessage(program.nextNumber(), {}));
    constexpr int kPatienceMs = 10'000;
    return ended.wait(kPatienceMs) ? ended.at(0).at(0).toString() : u"It still runs."_s;
}

void TestExtensionProcess::answers() {
    const QTemporaryDir folder;
    ExtensionProcess program(setup(
        folder, "echo \"$DAYLAYER_DATA$DBUS_SESSION_BUS_ADDRESS\" >&2\n" + QByteArray(kAnswer)));
    QString said;
    connect(&program, &ExtensionProcess::said, &program,
            [&said](const core::ExtensionMessage& message) { said = message.text; });
    qputenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/of/the/session");
    program.ask(core::openMessage(program.nextNumber(), {}));
    QTRY_COMPARE(said, u"Hello"_s);
    QVERIFY(program.isRunning());
    QTRY_VERIFY(program.log().contains(folder.filePath(u"own"_s))); // Without the bus.
}

void TestExtensionProcess::stopsWhenAsked() {
    const QTemporaryDir folder;
    ExtensionProcess program(setup(folder, kAnswer));
    const QSignalSpy ended(&program, &ExtensionProcess::ended);
    program.ask(core::openMessage(program.nextNumber(), {}));
    program.stop();
    QCOMPARE(ended.size(), 1);
    QCOMPARE(ended.at(0).at(0).toString(), QString());
    QVERIFY(!program.isRunning());
}

void TestExtensionProcess::refusesNonsense() {
    QVERIFY(problemOf("read line\necho 'Hello, world'\nread rest\n")
                .startsWith(u"It said something that Daylayer does not understand"_s));
}

void TestExtensionProcess::stopsAFlood() {
    const QString tooMuch = u"It sent far too much, so it was stopped."_s;
    // Many messages, a line without an end, and complaints without an end.
    QCOMPARE(problemOf("while :; do echo '{\"type\":\"toast\",\"text\":\"x\"}'; done\n"), tooMuch);
    QCOMPARE(problemOf("cat /dev/zero | tr '\\0' x\n"), tooMuch);
    QCOMPARE(problemOf("cat /dev/zero | tr '\\0' x >&2\n"), tooMuch);
}

void TestExtensionProcess::saysThatItEnded() {
    QCOMPARE(problemOf("exit 3\n"), u"It ended by itself (3)."_s);
}

void TestExtensionProcess::missingProgram() {
    core::ExtensionManifest one = manifest();
    one.run = QStringList{u"no-such-program"_s};
    const QTemporaryDir folder;
    QVERIFY(!app::sandbox::prepare(one, folder.path(), folder.path(), false).problem.isEmpty());
    // A link out of its folder is not its own program.
    QVERIFY(QFile::link(u"/bin/sh"_s, folder.filePath(u"main.sh"_s)));
    QVERIFY(
        !app::sandbox::prepare(manifest(), folder.path(), folder.path(), false).problem.isEmpty());
}

void TestExtensionProcess::theBox() {
    if (!app::sandbox::problem().isEmpty()) {
        QSKIP("bubblewrap does not work here");
    }
    const QTemporaryDir folder;
    QDir().mkpath(folder.filePath(u"own"_s));
    // It sees neither the home folder nor the system's running state, has no network but its own
    // loopback, and cannot write to its own folder.
    ExtensionProcess::Setup boxed = setup(
        folder, "read line\n"
                "found=$(ls -A \"$HOME\" 2>/dev/null | grep -v '^\\.cache$'; ls /run 2>/dev/null; "
                "ls /sys 2>/dev/null; tail -n +3 /proc/net/dev | grep -v 'lo:'; "
                "touch main.sh 2>/dev/null && echo wrote; "
                "touch \"$DAYLAYER_DATA/x\" || echo cannot)\n"
                "echo \"{\\\"type\\\":\\\"toast\\\",\\\"text\\\":\\\"<$(echo $found)>\\\","
                "\\\"for\\\":1}\"\nread rest\n");
    boxed.boxed = true;
    ExtensionProcess program(boxed);
    QString said;
    connect(&program, &ExtensionProcess::said, &program,
            [&said](const core::ExtensionMessage& message) { said = message.text; });
    program.ask(core::openMessage(program.nextNumber(), {}));
    QTRY_VERIFY2(!said.isEmpty(), qPrintable(program.log().join(u'\n')));
    QCOMPARE(said, u"<>"_s);
}

QTEST_GUILESS_MAIN(TestExtensionProcess)
#include "test_extension_process.moc"
