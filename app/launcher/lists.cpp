// SPDX-License-Identifier: GPL-3.0-or-later
// Items read from files: SSH hosts, scripts, browser bookmarks, projects and recent files.
#include "launch.h"
#include "preferences.h"
#include "sources.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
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

struct Script {
    QString title;
    QString path;
    QString directory; // Where it runs; empty for the usual place.
    QList<core::ScriptArgument> arguments;
    core::ScriptMode mode = core::ScriptMode::Full;
};

QString runScript(const ScriptHost& host, const Script& script, const QStringList& arguments) {
    if (!script.directory.isEmpty() && !QFileInfo(script.directory).isDir()) {
        return tr("Its folder is not there: %1").arg(script.directory);
    }
    QStringList command{script.path};
    for (qsizetype i = 0; i < arguments.size(); ++i) {
        command.append(script.arguments.value(i).encoded
                           ? QString::fromLatin1(QUrl::toPercentEncoding(arguments.at(i)))
                           : arguments.at(i));
    }
    if (script.mode == core::ScriptMode::Silent) {
        return launch::start(command, script.directory);
    }
    if (script.mode == core::ScriptMode::Inline && arguments.isEmpty()) {
        host.runInline({.path = script.path, .directory = script.directory});
        return {};
    }
    if (script.mode != core::ScriptMode::Full) {
        host.tell(tr("Running..."));
        launch::run({.command = command, .input = {}, .directory = script.directory}, host.context,
                    [host](const QString& text, bool ok) {
                        const QString line = text.trimmed().section(u'\n', -1);
                        const QString none = ok ? tr("Done.") : tr("It failed.");
                        host.tell(line.isEmpty() ? none : line);
                    });
        return {};
    }
    host.show(script.title, tr("Running..."));
    launch::run({.command = command, .input = {}, .directory = script.directory}, host.context,
                [host, title = script.title](const QString& text, bool ok) {
                    const QString none = ok ? tr("Done.") : tr("It failed.");
                    host.show(title, text.isEmpty() ? none : text);
                });
    return {};
}

// Asks for the arguments one by one, then runs it.
// NOLINTNEXTLINE(misc-no-recursion): as many times as there are arguments, three at most.
QString askAndRun(const ScriptHost& host, const Script& script, const QStringList& arguments) {
    if (arguments.size() == script.arguments.size()) {
        return runScript(host, script, arguments);
    }
    const core::ScriptArgument& argument = script.arguments.at(arguments.size());
    ScriptHost::Choices offered = argument.choices;
    if (argument.optional) {
        offered.append({tr("Leave it empty"), {}});
    }
    host.ask(
        script.title,
        argument.prompt.isEmpty() ? tr("Type its argument, then press Enter") : argument.prompt,
        // NOLINTNEXTLINE(misc-no-recursion): see above.
        [host, script, arguments, choices = argument.choices](const QString& text) {
            if (text.isEmpty()) { // Only an optional one offers that.
                return askAndRun(host, script, arguments + QStringList{QString()});
            }
            const auto chosen = std::ranges::find_if(choices, [&text](const auto& choice) {
                return choice.first.compare(text, Qt::CaseInsensitive) == 0 ||
                       choice.second == text;
            });
            if (choices.isEmpty() || chosen != choices.end()) {
                return askAndRun(host, script,
                                 arguments +
                                     QStringList{choices.isEmpty() ? text : chosen->second});
            }
            const QString again = askAndRun(host, script, arguments);
            return again.isEmpty() ? tr("Choose one from the list.") : again;
        },
        offered, argument.secret);
    return {};
}

// What the icon line of a script means: an emoji, or a picture next to it. Addresses are not
// loaded.
QString scriptIcon(const QString& field, const QString& folder) {
    constexpr qsizetype kMaxEmoji = 8;
    constexpr qint64 kMaxPicture = qint64{1} << 20;
    static const QStringList kinds{u"png"_s, u"svg"_s, u"jpg"_s, u"jpeg"_s, u"ico"_s};
    const QFileInfo picture(core::scriptPath(field, folder, QDir::homePath()));
    if (kinds.contains(picture.suffix().toLower()) && picture.isFile() &&
        picture.size() <= kMaxPicture) {
        return u"app:"_s + picture.filePath();
    }
    return !field.isEmpty() && field.size() <= kMaxEmoji ? u"text:"_s + field : u"icon:keyboard"_s;
}

PaletteItem scriptItem(const QFileInfo& file, const ScriptHost& host) {
    using After = PaletteAction::After;
    using core::scriptField;
    constexpr qint64 kHeadSize = 4096;
    const QString head = QString::fromUtf8(contentsOf(file.filePath(), kHeadSize));
    const QString title = scriptField(head, u"title"_s);
    const QString path = file.filePath();
    Script script{.title = title.isEmpty() ? file.completeBaseName() : title,
                  .path = path,
                  .directory = core::scriptPath(scriptField(head, u"currentDirectoryPath"_s),
                                                file.path(), QDir::homePath()),
                  .arguments = {},
                  .mode = core::scriptMode(scriptField(head, u"mode"_s))};
    for (const QString& field : {u"argument1"_s, u"argument2"_s, u"argument3"_s}) {
        if (const QString argument = scriptField(head, field); !argument.isEmpty()) {
            script.arguments << core::scriptArgument(argument);
        }
    }
    const bool silent = script.mode == core::ScriptMode::Silent;
    const bool stays = !silent || !script.arguments.isEmpty();
    After after = stays ? After::Stay : After::Hide;
    if (scriptField(head, u"needsConfirmation"_s) == u"true") {
        after = After::Confirm;
    }
    QList<PaletteAction> actions;
    actions.append({.title = tr("Run"),
                    .icon = u"play"_s,
                    .run = [host, script] { return askAndRun(host, script, {}); },
                    .after = after});
    actions.append({.title = tr("Run in a terminal"),
                    .icon = u"keyboard"_s,
                    .run = [path, directory = script.directory] {
                        return launch::inTerminal({path}, true, directory);
                    }});
    actions.append({.title = tr("Edit"),
                    .icon = u"pen"_s,
                    .run = [path] { return launch::open(QUrl::fromLocalFile(path)); },
                    .keys = u"Ctrl+E"_s});
    PaletteItem result = item(u"script:"_s + file.fileName(), script.title,
                              scriptIcon(scriptField(head, u"icon"_s), file.path()), actions);
    if (!script.arguments.isEmpty()) {
        result.runWith = [host, script](const QString& typed) {
            return askAndRun(host, script, {typed});
        };
        for (const core::ScriptArgument& argument : std::as_const(script.arguments)) {
            result.fields.append(
                {.name = argument.prompt.isEmpty() ? tr("Argument") : argument.prompt,
                 .choices = argument.choices,
                 .secret = argument.secret,
                 .optional = argument.optional});
        }
        result.runFields = [host, script](const QStringList& values) {
            return askAndRun(host, script, values);
        };
        result.fieldsStay = !silent;
    }
    result.subtitle = scriptField(head, u"description"_s);
    if (script.mode == core::ScriptMode::Inline && script.arguments.isEmpty()) {
        const QString line =
            host.line({.path = path,
                       .directory = script.directory,
                       .every = core::refreshSeconds(scriptField(head, u"refreshTime"_s))});
        if (!line.isEmpty()) {
            result.subtitle = line;
        }
    }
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
            {}, name.isEmpty() ? url.host() : name, u"site:"_s + url.host(),
            {{.title = tr("Open"), .icon = u"play"_s, .run = [url] { return launch::open(url); }},
             copyAction(tr("Copy the link"), url.toString())});
        bookmark.subtitle = url.host();
        bookmark.kind = tr("Bookmark");
        bookmark.keywords = {folder};
        bookmark.text = url.toString();
        bookmark.link = bookmark.text;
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

QStringList scriptFolders() {
    QStringList folders =
        QStringList{scriptFolder()} + preferences::foldersIn(preferences::scriptsAlsoIn());
    folders.removeDuplicates();
    return folders;
}

QList<PaletteItem> scripts(const ScriptHost& host) {
    QList<PaletteItem> result;
    QSet<QString> seen; // Of two with the same file name, the first folder's counts.
    const QStringList folders = scriptFolders();
    for (const QString& folder : folders) {
        const QFileInfoList files =
            QDir(folder).entryInfoList(QDir::Files | QDir::Executable, QDir::Name);
        for (const QFileInfo& file : files) {
            if (!seen.contains(file.fileName())) {
                seen.insert(file.fileName());
                result.append(scriptItem(file, host));
            }
        }
    }
    return result;
}

QString newScript(const QString& title, core::ScriptLanguage language) {
    const QString folder = scriptFolder();
    const QString path = folder + u'/' + core::scriptFileName(title, language);
    QFile file(path);
    if (QFileInfo::exists(path)) {
        return tr("There is a script with this name already: %1").arg(path);
    }
    if (!QDir().mkpath(folder) || !file.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
        file.write(core::scriptTemplate(title, language)) < 0 ||
        !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        return tr("Could not write %1.").arg(path);
    }
    file.close();
    return launch::open(QUrl::fromLocalFile(path));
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

QString recentFilesList() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           u"/recently-used.xbel"_s;
}

QList<PaletteItem> recentFiles() {
    constexpr qsizetype kMaxRecent = 60;
    QFile list(recentFilesList());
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
