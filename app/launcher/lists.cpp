// SPDX-License-Identifier: GPL-3.0-or-later
// Items read from files: SSH hosts, scripts, browser bookmarks, emoji, projects and recent files.
#include "launch.h"
#include "sources.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QXmlStreamReader>

#include <unistd.h>

#include <algorithm>
#include <csignal>
#include <utility>

namespace daylayer::app::sources {

using namespace Qt::StringLiterals;

namespace {

constexpr qint64 kMaxFile = qint64{32} << 20;

QByteArray contentsOf(const QString& path, qint64 limit = kMaxFile) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.read(limit) : QByteArray();
}

// A script may start with comments that say how to list it, as Raycast's script commands do:
// "# @daylayer.title Deploy" or "# @raycast.title Deploy", and the same for description and icon.
QString scriptField(const QString& head, const QString& field) {
    const QRegularExpression pattern(u"^\\W*@(?:daylayer|raycast)\\."_s + field + u"\\s+(.+)$"_s,
                                     QRegularExpression::MultilineOption);
    return pattern.match(head).captured(1).trimmed();
}

struct Script {
    QString title;
    QString path;
    QStringList prompts; // For its arguments.
    bool silent = false;
};

QString runScript(const ScriptHost& host, const Script& script, const QStringList& arguments) {
    const QStringList command = QStringList{script.path} + arguments;
    if (script.silent) {
        return launch::start(command);
    }
    host.show(script.title, tr("Running..."));
    launch::run({.command = command, .input = {}, .directory = {}}, host.context,
                [host, title = script.title](const QString& text, bool ok) {
                    const QString none = ok ? tr("Done.") : tr("It failed.");
                    host.show(title, text.isEmpty() ? none : text);
                });
    return {};
}

// Asks for the arguments one by one, then runs it.
// NOLINTNEXTLINE(misc-no-recursion): as many times as there are arguments, three at most.
QString askAndRun(const ScriptHost& host, const Script& script, const QStringList& arguments) {
    if (arguments.size() == script.prompts.size()) {
        return runScript(host, script, arguments);
    }
    host.ask(script.title, script.prompts.at(arguments.size()),
             // NOLINTNEXTLINE(misc-no-recursion): see above.
             [host, script, arguments](const QString& text) {
                 return askAndRun(host, script, arguments + QStringList{text});
             });
    return {};
}

PaletteItem scriptItem(const QFileInfo& file, const ScriptHost& host) {
    using After = PaletteAction::After;
    constexpr qint64 kHeadSize = 4096;
    const QString head = QString::fromUtf8(contentsOf(file.filePath(), kHeadSize));
    const QString title = scriptField(head, u"title"_s);
    const QString emoji = scriptField(head, u"icon"_s);
    const QString path = file.filePath();
    Script script{.title = title.isEmpty() ? file.completeBaseName() : title,
                  .path = path,
                  .prompts = {},
                  .silent = scriptField(head, u"mode"_s) == u"silent"};
    for (const QString& field : {u"argument1"_s, u"argument2"_s, u"argument3"_s}) {
        const QString argument = scriptField(head, field);
        if (!argument.isEmpty()) {
            const QString prompt = QJsonDocument::fromJson(argument.toUtf8())
                                       .object()
                                       .value(u"placeholder"_s)
                                       .toString();
            script.prompts << (prompt.isEmpty() ? tr("Type its argument, then press Enter")
                                                : prompt);
        }
    }
    const bool stays = !script.silent || !script.prompts.isEmpty();
    After after = stays ? After::Stay : After::Hide;
    if (scriptField(head, u"needsConfirmation"_s) == u"true") {
        after = After::Confirm;
    }
    QList<PaletteAction> actions;
    actions.append({.title = tr("Run"),
                    .icon = u"play"_s,
                    .run = [host, script] { return askAndRun(host, script, {}); },
                    .after = after});
    actions.append({.title = tr("Run in a terminal"), .icon = u"keyboard"_s, .run = [path] {
                        return launch::inTerminal({path}, true);
                    }});
    actions.append({.title = tr("Edit"), .icon = u"pen"_s, .run = [path] {
                        return launch::open(QUrl::fromLocalFile(path));
                    }});
    // Icons that are not a character or two are files or links, which are not read.
    constexpr qsizetype kMaxEmoji = 8;
    PaletteItem result = item(u"script:"_s + file.fileName(), script.title,
                              !emoji.isEmpty() && emoji.size() <= kMaxEmoji ? u"text:"_s + emoji
                                                                            : u"icon:keyboard"_s,
                              actions);
    result.subtitle = scriptField(head, u"description"_s);
    result.kind = scriptField(head, u"packageName"_s);
    if (result.kind.isEmpty()) {
        result.kind = tr("Script");
    }
    return result;
}

// NOLINTNEXTLINE(misc-no-recursion): bookmark folders nest; QJsonDocument limits how deep.
void addBookmarks(const QJsonObject& node, const QString& folder, QList<PaletteItem>& result) {
    const QString name = node.value(u"name"_s).toString();
    if (node.value(u"type"_s).toString() == u"url") {
        const QUrl url(node.value(u"url"_s).toString());
        if (url.scheme() != u"http" && url.scheme() != u"https") {
            return; // "javascript:" and the like.
        }
        PaletteItem bookmark = item(
            {}, name.isEmpty() ? url.host() : name, u"icon:link"_s,
            {{.title = tr("Open"), .icon = u"play"_s, .run = [url] { return launch::open(url); }},
             copyAction(tr("Copy the link"), url.toString())});
        bookmark.subtitle = url.host();
        bookmark.kind = tr("Bookmark");
        bookmark.keywords = {folder};
        result.append(bookmark);
        return;
    }
    const QJsonArray children = node.value(u"children"_s).toArray();
    for (const QJsonValue child : children) {
        addBookmarks(child.toObject(), name, result);
    }
}

} // namespace

QList<PaletteItem> sshHosts() {
    static const QRegularExpression line(u"^\\s*Host\\s+(.+)$"_s,
                                         QRegularExpression::MultilineOption |
                                             QRegularExpression::CaseInsensitiveOption);
    QList<PaletteItem> result;
    const QString config = QString::fromUtf8(contentsOf(QDir::homePath() + u"/.ssh/config"_s));
    for (auto matches = line.globalMatch(config); matches.hasNext();) {
        const QStringList hosts = matches.next().captured(1).simplified().split(u' ');
        for (const QString& host : hosts) {
            if (host.contains(u'*') || host.contains(u'?') || host.startsWith(u'!') ||
                host.startsWith(u'-')) {
                continue; // Patterns; and nothing that ssh would take for an option.
            }
            PaletteItem entry =
                item(u"ssh:"_s + host, host, u"icon:keyboard"_s,
                     {{.title = tr("Connect in a terminal"),
                       .icon = u"keyboard"_s,
                       .run = [host] { return launch::inTerminal({u"ssh"_s, host}, false); }},
                      copyAction(tr("Copy the host name"), host)});
            entry.kind = tr("SSH");
            entry.keywords = {u"ssh"_s, u"server"_s, u"remote"_s};
            result.append(entry);
        }
    }
    return result;
}

QString scriptFolder() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           u"/daylayer/scripts"_s;
}

QList<PaletteItem> scripts(const ScriptHost& host) {
    QList<PaletteItem> result;
    const QFileInfoList files =
        QDir(scriptFolder()).entryInfoList(QDir::Files | QDir::Executable, QDir::Name);
    for (const QFileInfo& file : files) {
        result.append(scriptItem(file, host));
    }
    return result;
}

QList<PaletteItem> bookmarks() {
    const QString config = QDir::homePath() + u"/.config/"_s;
    const QStringList browsers{config + u"google-chrome"_s,
                               config + u"chromium"_s,
                               config + u"BraveSoftware/Brave-Browser"_s,
                               config + u"microsoft-edge"_s,
                               config + u"vivaldi"_s,
                               QDir::homePath() + u"/snap/chromium/common/chromium"_s};
    QList<PaletteItem> result;
    for (const QString& browser : browsers) {
        // One folder per profile.
        const QStringList profiles =
            QDir(browser).entryList({u"Default"_s, u"Profile *"_s}, QDir::Dirs);
        for (const QString& profile : profiles) {
            const QByteArray json = contentsOf(browser + u'/' + profile + u"/Bookmarks"_s);
            const QJsonObject roots =
                QJsonDocument::fromJson(json).object().value(u"roots"_s).toObject();
            for (const QJsonValue root : roots) {
                addBookmarks(root.toObject(), {}, result);
            }
        }
    }
    return result;
}

QList<PaletteItem> emoji() {
    QList<PaletteItem> result;
    const QStringList lines =
        QString::fromUtf8(contentsOf(u":/daylayer/emoji.tsv"_s)).split(u'\n', Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        const QStringList fields = line.split(u'\t');
        if (fields.size() < 3) {
            continue;
        }
        const QString& character = fields.at(0);
        PaletteItem entry =
            item({}, fields.at(1), u"text:"_s + character, {copyAction(tr("Copy"), character)});
        entry.keywords = {fields.at(2)};
        result.append(entry);
    }
    return result;
}

QList<PaletteItem> projects() {
    constexpr int kDepth = 5;
    constexpr qsizetype kMaxFolders = 20'000;
    static const QStringList skipped{u"node_modules"_s, u"go"_s,   u"snap"_s,
                                     u"Android"_s,      u"venv"_s, u"target"_s};
    QString editor;
    for (const QString& name : {u"code"_s, u"cursor"_s, u"zed"_s, u"codium"_s, u"subl"_s}) {
        if (editor.isEmpty() && !QStandardPaths::findExecutable(name).isEmpty()) {
            editor = name;
        }
    }
    QList<PaletteItem> result;
    QList<std::pair<QString, int>> folders{{QDir::homePath(), 0}}; // Grows while it is read.
    for (qsizetype at = 0; at < folders.size() && at < kMaxFolders; ++at) {
        const auto [folder, depth] = folders.at(at);
        if (QFileInfo::exists(folder + u"/.git"_s)) {
            PaletteItem project = file(folder, true);
            project.icon = u"icon:folder"_s;
            project.kind = tr("Project");
            if (!editor.isEmpty()) {
                project.actions.prepend(
                    {.title = tr("Open in the code editor"),
                     .icon = u"pen"_s,
                     .run = [editor, folder] { return launch::start({editor, folder}, folder); }});
            }
            result.append(project);
        } else if (depth < kDepth) {
            const QStringList inside = QDir(folder).entryList(
                QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name);
            for (const QString& name : inside) {
                if (!skipped.contains(name)) {
                    folders.append({folder + u'/' + name, depth + 1});
                }
            }
        }
    }
    return result;
}

QList<PaletteItem> recentFiles() {
    constexpr qsizetype kMaxRecent = 60;
    QFile list(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
               u"/recently-used.xbel"_s);
    QList<std::pair<QString, QString>> found; // When, as ISO 8601, and which file.
    if (list.open(QIODevice::ReadOnly)) {
        QXmlStreamReader xml(&list);
        while (!xml.atEnd()) {
            if (xml.readNext() == QXmlStreamReader::StartElement && xml.name() == u"bookmark") {
                const QUrl url(xml.attributes().value(u"href"_s).toString());
                if (url.isLocalFile()) {
                    found.append(
                        {xml.attributes().value(u"modified"_s).toString(), url.toLocalFile()});
                }
            }
        }
    }
    std::ranges::sort(found, std::ranges::greater());
    QList<PaletteItem> result;
    for (const auto& entry : std::as_const(found)) {
        const QFileInfo info(entry.second);
        if (result.size() < kMaxRecent && info.exists()) {
            result.append(file(entry.second, info.isDir()));
        }
    }
    if (result.isEmpty()) {
        result.append(item({}, tr("No recent files."), u"icon:info"_s, {}));
    }
    return result;
}

} // namespace daylayer::app::sources
