// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/palette/desktop_entry.h"

#include <QHash>

#include <algorithm>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

using Group = QHash<QString, QString>;

QHash<QString, Group> groupsOf(const QByteArray& contents) {
    QHash<QString, Group> groups;
    QString current;
    const QStringList lines = QString::fromUtf8(contents).split(u'\n');
    for (const QString& raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(u'[') && line.endsWith(u']')) {
            current = line.sliced(1, line.size() - 2);
        } else if (const qsizetype at = line.indexOf(u'='); at > 0 && !line.startsWith(u'#')) {
            groups[current].insert(line.first(at).trimmed(), line.sliced(at + 1).trimmed());
        }
    }
    return groups;
}

// The escapes of string values: \s \n \t \r \\.
QString unescape(const QString& value) {
    QString result;
    for (qsizetype i = 0; i < value.size(); ++i) {
        if (value.at(i) != u'\\' || i + 1 == value.size()) {
            result += value.at(i);
            continue;
        }
        ++i;
        switch (value.at(i).unicode()) {
        case u's':
            result += u' ';
            break;
        case u'n':
            result += u'\n';
            break;
        case u't':
            result += u'\t';
            break;
        case u'r':
            result += u'\r';
            break;
        case u'\\':
            result += u'\\';
            break;
        default:
            result += u'\\';
            result += value.at(i);
        }
    }
    return result;
}

QString localized(const Group& group, const QString& key, const QStringList& languages) {
    for (const QString& language : languages) {
        const auto it = group.constFind(key + u'[' + language + u']');
        if (it != group.cend()) {
            return unescape(*it);
        }
    }
    return unescape(group.value(key));
}

QStringList listOf(const QString& value) {
    return value.split(u';', Qt::SkipEmptyParts);
}

bool shownOn(const Group& group, const QStringList& desktops) {
    const auto named = [&](const QString& key) {
        const QStringList list = listOf(group.value(key));
        return std::ranges::any_of(desktops,
                                   [&list](const QString& name) { return list.contains(name); });
    };
    return (!group.contains(u"OnlyShowIn"_s) || named(u"OnlyShowIn"_s)) && !named(u"NotShowIn"_s);
}

// Splits an Exec line into arguments; double quotes group, a backslash escapes inside them.
// Empty when a quote is not closed.
QStringList splitExec(const QString& exec) {
    QStringList arguments;
    QString argument;
    bool quoted = false;
    bool started = false;
    for (qsizetype i = 0; i < exec.size(); ++i) {
        const QChar c = exec.at(i);
        if (c == u'"') {
            quoted = !quoted;
            started = true;
        } else if (quoted && c == u'\\' && i + 1 < exec.size()) {
            argument += exec.at(++i);
        } else if (c == u' ' && !quoted) {
            if (started) {
                arguments.append(argument);
            }
            argument.clear();
            started = false;
        } else {
            argument += c;
            started = true;
        }
    }
    if (started) {
        arguments.append(argument);
    }
    return quoted ? QStringList() : arguments;
}

} // namespace

std::optional<DesktopEntry> parseDesktopEntry(const QString& path, const QByteArray& contents,
                                              const QStringList& languages,
                                              const QStringList& desktops) {
    const QHash<QString, Group> groups = groupsOf(contents);
    const Group main = groups.value(u"Desktop Entry"_s);
    const auto isTrue = [&main](const QString& key) { return main.value(key) == u"true"; };
    if (main.value(u"Type"_s) != u"Application" || isTrue(u"Hidden"_s) ||
        !shownOn(main, desktops)) {
        return std::nullopt;
    }
    DesktopEntry entry{.path = path,
                       .name = localized(main, u"Name"_s, languages),
                       .genericName = localized(main, u"GenericName"_s, languages),
                       .keywords = listOf(localized(main, u"Keywords"_s, languages)),
                       .icon = unescape(main.value(u"Icon"_s)),
                       .categories = listOf(main.value(u"Categories"_s)),
                       .mimeTypes = listOf(main.value(u"MimeType"_s)),
                       .exec = unescape(main.value(u"Exec"_s)),
                       .workingDirectory = unescape(main.value(u"Path"_s)),
                       .tryExec = unescape(main.value(u"TryExec"_s)),
                       .terminal = isTrue(u"Terminal"_s),
                       .noDisplay = isTrue(u"NoDisplay"_s),
                       .actions = {}};
    if (entry.name.isEmpty() || entry.exec.isEmpty()) {
        return std::nullopt;
    }
    const QStringList ids = listOf(main.value(u"Actions"_s));
    for (const QString& id : ids) {
        const Group group = groups.value(u"Desktop Action "_s + id);
        const QString name = localized(group, u"Name"_s, languages);
        const QString exec = unescape(group.value(u"Exec"_s));
        if (!name.isEmpty() && !exec.isEmpty()) {
            entry.actions.append({.name = name, .exec = exec});
        }
    }
    return entry;
}

QStringList execArguments(const DesktopEntry& entry, const QString& exec, const QUrl& target) {
    const QString path = target.isLocalFile() ? target.toLocalFile() : target.toString();
    const QString url = target.toString(QUrl::FullyEncoded);
    QStringList result;
    const QStringList arguments = splitExec(exec);
    for (const QString& argument : arguments) {
        // Field codes: the file or URL to open, the icon, the name and the file's own path.
        if (argument == u"%i") {
            if (!entry.icon.isEmpty()) {
                result << u"--icon"_s << entry.icon;
            }
            continue;
        }
        QString text;
        bool dropped = false;
        for (qsizetype i = 0; i < argument.size(); ++i) {
            if (argument.at(i) != u'%' || i + 1 == argument.size()) {
                text += argument.at(i);
                continue;
            }
            ++i;
            switch (argument.at(i).unicode()) {
            case u'%':
                text += u'%';
                break;
            case u'c':
                text += entry.name;
                break;
            case u'k':
                text += entry.path;
                break;
            case u'f':
            case u'F':
                text += path;
                dropped = true;
                break;
            case u'u':
            case u'U':
                text += url;
                dropped = true;
                break;
            default:
                dropped = true;
            }
        }
        if (!text.isEmpty() || !dropped) {
            result.append(text);
        }
    }
    return result;
}

} // namespace daylayer::core
