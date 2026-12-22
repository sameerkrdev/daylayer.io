// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/extension_cli.h"

#include "core/extensions/manifest.h"
#include "core/extensions/protocol.h"
#include "extensions/extension_process.h"
#include "extensions/extension_texts.h"
#include "extensions/sandbox.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QTemporaryDir>
#include <QTextStream>

#include <algorithm>
#include <optional>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr int kFine = 0;
constexpr int kWrong = 1;
constexpr int kUsage = 2;

QTextStream& out() {
    static QTextStream stream(stdout);
    return stream;
}

int fail(const QString& text, int code = kWrong) {
    QTextStream(stderr) << text << '\n';
    return code;
}

int usage() {
    return fail(u"Use one of:\n"
                "  daylayer extension new <folder> [python|node]    a new extension to start from\n"
                "  daylayer extension check <folder>                looks for mistakes\n"
                "  daylayer extension run <folder> [command] [arguments...]\n"
                "                                                   runs a command once and shows "
                "the answer"_s,
                kUsage);
}

std::optional<core::ExtensionManifest> read(const QString& folder) {
    QFile file(folder + u"/daylayer.json"_s);
    if (!file.open(QIODevice::ReadOnly)) {
        fail(u"There is no daylayer.json in %1."_s.arg(folder));
        return std::nullopt;
    }
    QString problem;
    auto manifest = core::parseManifest(file.read(core::kLargestManifest + 1), problem);
    if (!manifest) {
        fail(u"daylayer.json: "_s + problem);
    }
    return manifest;
}

int create(const QStringList& typed) {
    const QString language = typed.value(1, u"python"_s);
    const QDir templates(u":/daylayer/sdk/templates/"_s + language);
    const QFileInfo folder(typed.constFirst());
    const QString id = folder.fileName();
    if (!templates.exists()) {
        return fail(u"There are two to start from: python and node."_s, kUsage);
    }
    if (!core::isExtensionId(id)) {
        return fail(u"The folder's name becomes the extension's id: small letters, digits and "
                    "hyphens, such as my-notes."_s,
                    kUsage);
    }
    if (folder.exists() || !QDir().mkpath(folder.filePath())) {
        return fail(u"%1 is there already, or cannot be made."_s.arg(folder.filePath()));
    }
    QStringList files;
    for (const QString& name : templates.entryList(QDir::Files)) {
        files << templates.filePath(name);
    }
    files << (language == u"node" ? u":/daylayer/sdk/node/daylayer.js"_s
                                  : u":/daylayer/sdk/python/daylayer.py"_s);
    for (const QString& path : std::as_const(files)) {
        QFile source(path);
        QFile target(folder.filePath() + u'/' + QFileInfo(path).fileName());
        if (!source.open(QIODevice::ReadOnly) ||
            !target.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
            target.write(source.readAll().replace("my-extension", id.toUtf8())) < 0) {
            return fail(u"Could not write %1."_s.arg(target.fileName()));
        }
    }
    out() << "Made " << folder.filePath() << ".\n"
          << "Try it: daylayer extension run " << folder.filePath() << '\n'
          << "Use it: Settings, Extension store, Load a folder.\n";
    return kFine;
}

int check(const QString& folder) {
    const auto manifest = read(folder);
    if (!manifest) {
        return kWrong;
    }
    const sandbox::Start start = sandbox::prepare(*manifest, folder, folder, false);
    if (!start.problem.isEmpty()) {
        return fail(start.problem);
    }
    out() << manifest->name << ' ' << manifest->version << ", " << manifest->commands.size()
          << " command(s). daylayer.json is right.\n";
    const QStringList allowed = permissionTexts(manifest->permissions);
    out() << (allowed.isEmpty() ? u"It asks for no permissions."_s : u"Users will read:"_s) << '\n';
    for (const QString& line : allowed) {
        out() << "  - " << line << '\n';
    }
    for (const QString& needed : {u"README.md"_s, u"LICENSE"_s}) {
        if (!QFileInfo::exists(folder + u'/' + needed)) {
            out() << "The store also wants a " << needed << ".\n";
        }
    }
    return kFine;
}

void show(const core::ExtensionMessage& message) {
    using Kind = core::ExtensionMessage::Kind;
    switch (message.kind) {
    case Kind::Page:
        out() << "Page: " << message.page.title << '\n' << message.page.markdown;
        for (const core::ExtensionRow& row : message.page.rows) {
            out() << "  " << (row.section.isEmpty() ? QString() : u"["_s + row.section + u"] "_s)
                  << row.title << "  " << row.subtitle << "  " << row.accessories.join(u" · "_s)
                  << '\n';
        }
        for (const core::ExtensionField& field : message.page.fields) {
            out() << "  " << field.title << " (" << field.name << ")\n";
        }
        break;
    case Kind::Error:
        out() << "Error: " << message.text << '\n';
        break;
    case Kind::Toast:
        out() << "Toast: " << message.text << '\n';
        break;
    case Kind::Notify:
        out() << "Notification: " << message.title << "  " << message.text << '\n';
        break;
    case Kind::Card:
        out() << "Card: " << message.title << "  " << message.text << '\n';
        break;
    case Kind::Close:
        out() << "Closes the palette. " << message.text << '\n';
        break;
    }
}

int runOnce(const QString& folder, const QStringList& typed) {
    const auto manifest = read(folder);
    if (!manifest) {
        return kWrong;
    }
    const auto command = typed.isEmpty() ? manifest->commands.cbegin()
                                         : std::ranges::find(manifest->commands, typed.constFirst(),
                                                             &core::ExtensionCommand::id);
    if (command == manifest->commands.cend()) {
        return fail(u"It has no such command."_s, kUsage);
    }
    core::ExtensionOpening opening;
    opening.command = command->id;
    opening.language = QLocale().bcp47Name();
    for (qsizetype i = 0; i < command->arguments.size(); ++i) {
        const core::ExtensionField& argument = command->arguments.at(i);
        const QString value = typed.value(i + 1, argument.value);
        if (const QString wrong = core::fieldProblem(argument, value); !wrong.isEmpty()) {
            return fail(argument.title + u' ' + wrong, kUsage);
        }
        opening.arguments.insert(argument.name, value);
    }
    for (const core::ExtensionField& preference : manifest->preferences) {
        opening.preferences.insert(preference.name, preference.value);
    }
    const QString unboxed = sandbox::problem();
    if (!unboxed.isEmpty()) {
        fail(u"Runs without a sandbox, with your rights: "_s + unboxed);
    }
    const QTemporaryDir data; // So that trying it leaves its real data alone.
    ExtensionProcess program(
        {.manifest = *manifest, .folder = folder, .data = data.path(), .boxed = unboxed.isEmpty()});
    QEventLoop loop;
    const int number = program.nextNumber();
    QObject::connect(&program, &ExtensionProcess::said, &loop,
                     [&loop, number](const core::ExtensionMessage& message) {
                         show(message);
                         if (message.answers == number) {
                             loop.exit(message.kind == core::ExtensionMessage::Kind::Error ? kWrong
                                                                                           : kFine);
                         }
                     });
    QObject::connect(&program, &ExtensionProcess::ended, &loop, [&loop](const QString& problem) {
        fail(problem.isEmpty() ? u"It ended without an answer."_s : problem);
        loop.exit(kWrong);
    });
    program.ask(core::openMessage(number, opening));
    const int code = loop.exec();
    out() << "\nLog:\n" << program.log().join(u'\n') << '\n';
    return code;
}

} // namespace

int runExtensionTool(const QStringList& typed) {
    if (typed.size() < 2) {
        return usage();
    }
    const QString& what = typed.constFirst();
    if (what == u"new") {
        return create(typed.sliced(1));
    }
    const QString folder = QFileInfo(typed.at(1)).canonicalFilePath();
    if (folder.isEmpty()) {
        return fail(u"There is no such folder."_s, kUsage);
    }
    if (what == u"check") {
        return check(folder);
    }
    return what == u"run" ? runOnce(folder, typed.sliced(2)) : usage();
}

} // namespace daylayer::app
