// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/commands/command_registry.h"

#include <QTest>

using daylayer::core::CommandDescriptor;
using daylayer::core::CommandRegistry;

namespace {

QStringList ids(const std::vector<CommandDescriptor>& commands) {
    QStringList result;
    for (const auto& c : commands) {
        result << c.id;
    }
    return result;
}

CommandRegistry sample() {
    CommandRegistry r;
    r.add({.id = "rec", .module = "REC", .title = "Record screen", .keywords = {"video"}});
    r.add({.id = "shot", .module = "CAP", .title = "Take screenshot", .keywords = {"capture"}});
    r.add({.id = "screen-ruler", .module = "INP", .title = "Screen ruler", .keywords = {}});
    r.add({.id = "notes", .module = "NOT", .title = "New sticky note", .keywords = {"memo"}});
    return r;
}

} // namespace

class TestCommandRegistry : public QObject {
    Q_OBJECT

private slots:
    void rejectsEmptyAndDuplicateIds() {
        CommandRegistry r;
        QVERIFY(r.add({.id = "a", .module = "M", .title = "A", .keywords = {}}));
        QVERIFY(!r.add({.id = "a", .module = "M", .title = "Other", .keywords = {}}));
        QVERIFY(!r.add({.id = "", .module = "M", .title = "Empty", .keywords = {}}));
        QCOMPARE(r.search({}).size(), std::size_t{1});
        QCOMPARE(r.find("a")->title, QString("A"));
        QVERIFY(r.find("missing") == nullptr);
    }

    void emptyQueryKeepsRegistrationOrder() {
        QCOMPARE(ids(sample().search("   ")),
                 QStringList({"rec", "shot", "screen-ruler", "notes"}));
    }

    void ranksPrefixThenWordStartThenSubstringThenKeyword() {
        // "screen" is a title prefix of "Screen ruler" and a word start in the other two.
        QCOMPARE(ids(sample().search("screen")), QStringList({"screen-ruler", "rec", "shot"}));
        // Mid-word substring everywhere: equal rank, registration order.
        QCOMPARE(ids(sample().search("creen")), QStringList({"rec", "shot", "screen-ruler"}));
        QCOMPARE(ids(sample().search("memo")), QStringList({"notes"}));
    }

    void everyTermMustMatchCaseInsensitive() {
        QCOMPARE(ids(sample().search("SCREEN video")), QStringList({"rec"}));
        QCOMPARE(ids(sample().search("screen missing")), QStringList());
    }
};

QTEST_GUILESS_MAIN(TestCommandRegistry)
#include "test_command_registry.moc"
