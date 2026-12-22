// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/extensions/manifest.h"

#include "core/ai/tools/tool.h"
#include "core/extensions/field_reader.h"

#include <QRegularExpression>
#include <QVersionNumber>

#include <algorithm>
#include <array>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

using Need = FieldReader::Need;

constexpr qsizetype kLongestName = 40;
constexpr qsizetype kLongestDescription = 200;
constexpr qsizetype kMostCommands = 20;
constexpr qsizetype kMostArguments = 3; // As scripts have.
constexpr qsizetype kMostFields = 20;
constexpr qsizetype kMostChoices = 50;
constexpr qsizetype kMostNamed = 20; // Hosts, folders, programs, keywords.
constexpr qsizetype kLongestHost = 253;

bool fits(const QString& text, const QString& form) {
    return QRegularExpression(QRegularExpression::anchoredPattern(form)).match(text).hasMatch();
}

bool isHost(const QString& host) {
    // An address in numbers is not a name that a reviewer can judge.
    return host.size() <= kLongestHost &&
           fits(host, uR"(([a-z0-9]([a-z0-9-]*[a-z0-9])?\.)+[a-z][a-z0-9-]*[a-z0-9])"_s);
}

bool isLinkRule(const QString& rule) {
    return rule == u"*" || isHost(rule.startsWith(u"*.") ? rule.sliced(2) : rule);
}

bool isFolderRule(const QString& path) {
    // Under the home folder, no part hidden: keys, settings and other apps' data are in such ones.
    const QStringList parts = path.split(u'/');
    return parts.size() >= 2 && parts.constFirst() == u"~" &&
           std::ranges::all_of(parts.sliced(1), [](const QString& part) {
               return !part.isEmpty() && !part.startsWith(u'.') && part == visibleText(part) &&
                      !part.contains(u'\n');
           });
}

QStringList checked(FieldReader& reader, QLatin1StringView name, bool (*isRight)(const QString&),
                    const QString& what) {
    QStringList names = reader.texts(name, kMostNamed, kLongestHost);
    if (!std::ranges::all_of(names, isRight)) {
        reader.failField(name, what);
    }
    names.removeDuplicates();
    return names;
}

ExtensionPermissions parsePermissions(const QJsonObject& object, QString& problem) {
    FieldReader reader(object, u"permissions"_s, problem);
    ExtensionPermissions result;
    result.hosts =
        checked(reader, "hosts"_L1, isHost, u"must hold names such as api.example.org"_s);
    result.links = checked(reader, "links"_L1, isLinkRule,
                           u"must hold names such as example.org, *.example.org or *"_s);
    result.programs = checked(
        reader, "programs"_L1,
        [](const QString& name) { return fits(name, u"[A-Za-z0-9][A-Za-z0-9._+-]*"_s); },
        u"must hold names of programs, without a path"_s);
    const QJsonArray folders = reader.array("folders"_L1, kMostNamed);
    for (qsizetype i = 0; i < folders.size(); ++i) {
        FieldReader folder(folders.at(i).toObject(), reader.placeOf("folders"_L1, i), problem);
        const FolderPermission one{.path =
                                       folder.raw("path"_L1, kLongestDescription, Need::Required),
                                   .write = folder.flag("write"_L1)};
        if (!isFolderRule(one.path)) {
            folder.failField("path"_L1, u"must be a folder such as ~/Notes, not a hidden one"_s);
        }
        folder.finish();
        result.folders.append(one);
    }
    result.clipboard = reader.flag("clipboard"_L1);
    result.notifications = reader.flag("notifications"_L1);
    reader.finish();
    return result;
}

QList<FieldChoice> parseChoices(FieldReader& reader, QString& problem) {
    QList<FieldChoice> result;
    const QJsonArray choices = reader.array("choices"_L1, kMostChoices);
    for (qsizetype i = 0; i < choices.size(); ++i) {
        FieldReader choice(choices.at(i).toObject(), reader.placeOf("choices"_L1, i), problem);
        result.append({.title = choice.line("title"_L1, kLongestDescription, Need::Required),
                       .value = choice.raw("value"_L1, kLongestDescription, Need::Required)});
        choice.finish();
    }
    return result;
}

ExtensionCommand parseCommand(const QJsonObject& object, const QString& where, QString& problem) {
    FieldReader reader(object, where, problem);
    ExtensionCommand command;
    command.id = reader.raw("id"_L1, kLongestName, Need::Required);
    if (!isExtensionId(command.id)) {
        reader.failField("id"_L1, u"must be small letters, digits and hyphens"_s);
    }
    command.title = reader.line("title"_L1, kLongestName * 2, Need::Required);
    command.description = reader.line("description"_L1, kLongestDescription);
    command.icon = iconSource(reader.line("icon"_L1, kLongestName));
    command.keywords = reader.texts("keywords"_L1, kMostNamed, kLongestName);
    const QJsonArray arguments = reader.array("arguments"_L1, kMostArguments);
    command.arguments = parseFields(arguments, reader.placeOf("arguments"_L1), problem);
    for (const ExtensionField& argument : std::as_const(command.arguments)) {
        if (argument.type == FieldType::Lines || argument.type == FieldType::Switch) {
            reader.failField("arguments"_L1, u"can be of type text, password or choice"_s);
        }
    }
    command.card = reader.flag("card"_L1);
    reader.finish();
    return command;
}

template <typename T, typename Member> bool hasTwice(const QList<T>& list, Member member) {
    QStringList seen;
    for (const T& one : list) {
        if (seen.contains(one.*member)) {
            return true;
        }
        seen.append(one.*member);
    }
    return false;
}

} // namespace

bool isExtensionId(const QString& id) {
    return id.size() <= kLongestName && fits(id, u"[a-z0-9]+(-[a-z0-9]+)*"_s);
}

bool isNewer(const QString& a, const QString& b) {
    return QVersionNumber::fromString(a) > QVersionNumber::fromString(b);
}

QList<ExtensionField> parseFields(const QJsonArray& array, const QString& where, QString& problem) {
    static constexpr std::array<QLatin1StringView, 5> kTypes{"text"_L1, "lines"_L1, "password"_L1,
                                                             "choice"_L1, "switch"_L1};
    QList<ExtensionField> result;
    for (qsizetype i = 0; i < array.size(); ++i) {
        FieldReader reader(array.at(i).toObject(), u"%1[%2]"_s.arg(where).arg(i), problem);
        ExtensionField field;
        field.name = reader.raw("name"_L1, kLongestName, Need::Required);
        if (!fits(field.name, u"[A-Za-z][A-Za-z0-9_-]*"_s)) {
            reader.failField("name"_L1, u"must be letters, digits, _ and -"_s);
        }
        field.title = reader.line("title"_L1, kLongestName * 2, Need::Required);
        field.description = reader.line("description"_L1, kLongestDescription);
        field.type = static_cast<FieldType>(reader.oneOf("type"_L1, kTypes));
        field.choices = parseChoices(reader, problem);
        if ((field.type == FieldType::Choice) == field.choices.isEmpty()) {
            reader.failField("choices"_L1, u"belongs to the type choice, and only to it"_s);
        }
        field.required = reader.flag("required"_L1);
        if (field.type == FieldType::Switch) {
            field.value = reader.flag("value"_L1) ? u"true"_s : QString();
        } else {
            field.value = reader.raw("value"_L1, kLongestValue);
        }
        if (!field.value.isEmpty()) {
            if (field.type == FieldType::Password) {
                reader.failField("value"_L1, u"cannot be given for a password"_s);
            } else if (const QString wrong = fieldProblem(field, field.value); !wrong.isEmpty()) {
                reader.failField("value"_L1, wrong);
            }
        }
        reader.finish();
        result.append(field);
    }
    if (problem.isEmpty() && hasTwice(result, &ExtensionField::name)) {
        problem = where + u" has a name twice"_s;
    }
    return result;
}

QString fieldProblem(const ExtensionField& field, const QString& value) {
    if (value.isEmpty()) {
        return field.required && field.type != FieldType::Switch ? u"must be filled in"_s
                                                                 : QString();
    }
    if (value.size() > kLongestValue || value.contains(QChar::Null)) {
        return u"is too long"_s;
    }
    if (field.type == FieldType::Switch && value != u"true") {
        return u"must be true or nothing"_s;
    }
    if (field.type == FieldType::Choice &&
        std::ranges::none_of(
            field.choices, [&value](const FieldChoice& choice) { return choice.value == value; })) {
        return u"is not one of the choices"_s;
    }
    if (field.type != FieldType::Lines && value.contains(u'\n')) {
        return u"must be one line"_s;
    }
    return {};
}

std::optional<ExtensionManifest> parseManifest(const QByteArray& json, QString& problem) {
    const std::optional<QJsonObject> object = readObject(json, kLargestManifest, problem);
    return object ? parseManifest(*object, problem) : std::nullopt;
}

std::optional<ExtensionManifest> parseManifest(const QJsonObject& object, QString& problem) {
    problem.clear();
    FieldReader reader(object, {}, problem);
    ExtensionManifest manifest;
    // First, so that a manifest for a later Daylayer says so and not that a field is unknown.
    if (const int protocol = reader.number("protocol"_L1, 1, 1'000);
        problem.isEmpty() && protocol > kExtensionProtocol) {
        problem = u"protocol %1 needs a newer Daylayer"_s.arg(protocol);
        return std::nullopt;
    }
    manifest.id = reader.raw("id"_L1, kLongestName, Need::Required);
    if (!isExtensionId(manifest.id)) {
        reader.failField("id"_L1, u"must be small letters, digits and hyphens"_s);
    }
    manifest.name = reader.line("name"_L1, kLongestName, Need::Required);
    manifest.description = reader.line("description"_L1, kLongestDescription, Need::Required);
    manifest.version = reader.raw("version"_L1, kLongestName, Need::Required);
    if (!fits(manifest.version, uR"((0|[1-9]\d{0,5})(\.(0|[1-9]\d{0,5})){2})"_s)) {
        reader.failField("version"_L1, u"must be like 1.2.3"_s);
    }
    manifest.author = reader.line("author"_L1, kLongestName * 2, Need::Required);
    manifest.license = reader.raw("license"_L1, kLongestName, Need::Required);
    if (!fits(manifest.license, u"[A-Za-z0-9.+-]+"_s)) {
        reader.failField("license"_L1, u"must be an SPDX name such as MIT"_s);
    }
    manifest.owners = checked(
        reader, "owners"_L1,
        [](const QString& name) { return fits(name, u"[A-Za-z0-9][A-Za-z0-9-]{0,38}"_s); },
        u"must hold names on GitHub"_s);
    constexpr qsizetype kMostParts = 10;
    manifest.run = reader.texts("run"_L1, kMostParts, kLongestDescription);
    const QString program = manifest.run.value(0);
    // A name to look up among the system's programs, or a file of the extension itself.
    if (!fits(program, u"[A-Za-z0-9_][A-Za-z0-9._+-]*(/[A-Za-z0-9_][A-Za-z0-9._+-]*)*"_s)) {
        reader.failField("run"_L1, u"must start with a program, or a file in the folder"_s);
    }
    const QJsonArray commands = reader.array("commands"_L1, kMostCommands);
    for (qsizetype i = 0; i < commands.size(); ++i) {
        manifest.commands.append(
            parseCommand(commands.at(i).toObject(), reader.placeOf("commands"_L1, i), problem));
    }
    if (commands.isEmpty() || hasTwice(manifest.commands, &ExtensionCommand::id)) {
        reader.failField("commands"_L1, u"must have a command, and each id once"_s);
    }
    manifest.preferences =
        parseFields(reader.array("preferences"_L1, kMostFields), u"preferences"_s, problem);
    manifest.permissions = parsePermissions(reader.object("permissions"_L1), problem);
    reader.finish();
    return problem.isEmpty() ? std::optional(manifest) : std::nullopt;
}

ExtensionPermissions addedPermissions(const ExtensionPermissions& before,
                                      const ExtensionPermissions& now) {
    const auto added = [](const QStringList& old, QStringList all) {
        all.removeIf([&old](const QString& one) { return old.contains(one); });
        return all;
    };
    ExtensionPermissions result{.hosts = added(before.hosts, now.hosts),
                                .links = added(before.links, now.links),
                                .folders = now.folders,
                                .programs = added(before.programs, now.programs),
                                .clipboard = now.clipboard && !before.clipboard,
                                .notifications = now.notifications && !before.notifications};
    result.folders.removeIf([&before](const FolderPermission& folder) {
        return before.folders.contains(folder) ||
               before.folders.contains(FolderPermission{.path = folder.path, .write = true});
    });
    return result;
}

bool mayOpen(const QStringList& links, const QUrl& address) {
    const QString host = address.host().toLower();
    if (!address.isValid() || (address.scheme() != u"https" && address.scheme() != u"http") ||
        host.isEmpty() || !address.userInfo().isEmpty()) {
        return false;
    }
    return std::ranges::any_of(links, [&host](const QString& rule) {
        return rule == u"*" || rule == host ||
               (rule.startsWith(u"*.") && host.endsWith(QStringView(rule).sliced(1)));
    });
}

QString iconSource(const QString& icon) {
    constexpr qsizetype kLongestEmoji = 8;
    if (icon.isEmpty()) {
        return {};
    }
    if (fits(icon, u"#[0-9a-fA-F]{6}"_s)) {
        return u"color:"_s + icon;
    }
    if (fits(icon, u"[a-z][A-Za-z]{2,19}"_s)) {
        return u"icon:"_s + icon;
    }
    return icon.size() <= kLongestEmoji && !icon.contains(u':') ? u"text:"_s + icon : QString();
}

bool isGrantable(const QString& path, const QString& home) {
    if (path.isEmpty() || !path.startsWith(u'/') || home.isEmpty()) {
        return false;
    }
    const QString folder = path.endsWith(u'/') ? path : path + u'/';
    const QString own = home.endsWith(u'/') ? home : home + u'/';
    if (own.startsWith(folder)) {
        return false; // The home folder, or one that holds it.
    }
    if (folder.startsWith(own)) {
        return !folder.sliced(own.size() - 1).contains(u"/."_s);
    }
    // A link to a drive is fine; sockets, devices and other users' files are not.
    return std::ranges::any_of(
        std::array{u"/mnt/"_s, u"/media/"_s, u"/run/media/"_s},
        [&folder](const QString& place) { return folder.startsWith(place) && folder != place; });
}

} // namespace daylayer::core
