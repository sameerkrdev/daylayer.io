// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/backup/backup.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <QRegularExpression>

#include <algorithm>
#include <functional>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

const QString kFormat = u"daylayerBackup"_s;
const QString kStamp = u"yyyy-MM-dd HH-mm-ss"_s;

BackupFile wrong(const QString& error) {
    return {.parts = {}, .created = {}, .error = error};
}

// What a list's object is known by.
QString nameOf(const QJsonValue& entry) {
    if (entry.isString()) {
        return entry.toString();
    }
    const QJsonObject object = entry.toObject();
    for (const QString& key : {u"name"_s, u"id"_s, u"text"_s}) {
        if (const QString name = object.value(key).toString(); !name.isEmpty()) {
            return name;
        }
    }
    return {};
}

bool goodList(const QJsonValue& value) {
    const QJsonArray list = value.toArray();
    return value.isArray() && std::ranges::none_of(list, [](const QJsonValue& entry) {
               return nameOf(entry).isEmpty();
           });
}

QMap<QString, QJsonValue> entriesOf(const QJsonValue& section) {
    QMap<QString, QJsonValue> entries;
    if (section.isObject()) {
        const QJsonObject object = section.toObject();
        for (auto it = object.begin(); it != object.end(); ++it) {
            entries.insert(it.key(), it.value());
        }
    }
    const QJsonArray list = section.toArray();
    for (const QJsonValue entry : list) {
        entries.insert(nameOf(entry), entry);
    }
    return entries;
}

QString shown(const QJsonValue& value) {
    constexpr qsizetype kMost = 40;
    QString text;
    if (value.isBool()) {
        text = value.toBool() ? u"on"_s : u"off"_s;
    } else if (value.isDouble() || value.isString()) {
        text = value.toVariant().toString().simplified();
    } else {
        return {};
    }
    if (text.isEmpty()) {
        return u"–"_s;
    }
    return text.size() > kMost ? text.left(kMost) + u'…' : text;
}

QString clean(const QString& host) {
    static const QRegularExpression other(u"[^A-Za-z0-9-]+"_s);
    const QString name = QString(host).replace(other, u"-"_s);
    return name.isEmpty() ? u"computer"_s : name;
}

QDateTime timeIn(const QString& name, const QString& host) {
    const QString start = u"Daylayer backup "_s + clean(host) + u' ';
    if (!name.startsWith(start) || !name.endsWith(u".json")) {
        return {};
    }
    return QDateTime::fromString(name.sliced(start.size()).chopped(5), kStamp);
}

} // namespace

const QList<BackupPart>& backupParts() {
    static const QList<BackupPart> parts{
        {.id = u"settings"_s, .lists = {}, .objects = {u"preferences"_s}},
        {.id = u"names"_s, .lists = {}, .objects = {u"aliases"_s}},
        {.id = u"keys"_s, .lists = {u"shortcuts"_s}, .objects = {u"builtIn"_s}},
        {.id = u"favorites"_s,
         .lists = {u"favorites"_s, u"hidden"_s, u"fallbacks"_s, u"fallbackOrder"_s,
                   u"fallbacksOff"_s},
         .objects = {u"groups"_s}},
        {.id = u"snippets"_s, .lists = {u"snippets"_s}, .objects = {}},
        {.id = u"links"_s, .lists = {u"links"_s, u"sites"_s}, .objects = {}},
        {.id = u"themes"_s, .lists = {u"themes"_s}, .objects = {u"chosen"_s}},
        {.id = u"scripts"_s, .lists = {u"scripts"_s}, .objects = {}},
        {.id = u"clipboard"_s, .isPrivate = true, .lists = {u"clips"_s}, .objects = {}},
        {.id = u"personal"_s,
         .isPrivate = true,
         .lists = {u"reminders"_s, u"todos"_s, u"calculator"_s},
         .objects = {u"uses"_s, u"emoji"_s}}};
    return parts;
}

QByteArray writeBackup(const QJsonObject& parts, const QString& version, const QDateTime& now) {
    return QJsonDocument(QJsonObject{{kFormat, 1},
                                     {u"created"_s, now.toString(Qt::ISODate)},
                                     {u"version"_s, version},
                                     {u"parts"_s, parts}})
        .toJson();
}

BackupFile readBackup(const QByteArray& json) {
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const int format = root.value(kFormat).toInt();
    if (format > 1) {
        return wrong(u"This backup is from a newer Daylayer. Update Daylayer first."_s);
    }
    if (format != 1) {
        return wrong(u"This is not a Daylayer backup, or it is damaged."_s);
    }
    const QJsonObject given = root.value(u"parts"_s).toObject();
    QJsonObject parts;
    for (const BackupPart& part : backupParts()) {
        const QJsonObject from = given.value(part.id).toObject();
        QJsonObject sections;
        for (const QString& name : part.lists + part.objects) {
            if (!from.contains(name)) {
                continue;
            }
            const QJsonValue value = from.value(name);
            if (part.lists.contains(name) ? !goodList(value) : !value.isObject()) {
                return wrong(u"The backup is damaged: “%1” cannot be read."_s.arg(name));
            }
            sections.insert(name, value);
        }
        if (!sections.isEmpty()) {
            parts.insert(part.id, sections);
        }
    }
    if (parts.isEmpty()) {
        return wrong(u"There is nothing in this backup."_s);
    }
    return {.parts = parts,
            .created = QDateTime::fromString(root.value(u"created"_s).toString(), Qt::ISODate),
            .error = {}};
}

QList<BackupChange> backupChanges(const QJsonObject& now, const QJsonObject& then) {
    using Kind = BackupChange::Kind;
    QList<BackupChange> changes;
    QStringList sections = now.keys() + then.keys();
    sections.removeDuplicates();
    for (const QString& section : std::as_const(sections)) {
        const QMap<QString, QJsonValue> before = entriesOf(now.value(section));
        const QMap<QString, QJsonValue> after = entriesOf(then.value(section));
        const qsizetype count = changes.size();
        for (auto it = after.begin(); it != after.end(); ++it) {
            if (!before.contains(it.key())) {
                changes.append(
                    {.kind = Kind::Added, .section = section, .label = it.key(), .detail = {}});
            } else if (before.value(it.key()) != it.value()) {
                const QString from = shown(before.value(it.key()));
                const QString to = shown(it.value());
                changes.append(
                    {.kind = Kind::Changed,
                     .section = section,
                     .label = it.key(),
                     .detail = from.isEmpty() || to.isEmpty() ? QString() : from + u" → "_s + to});
            }
        }
        for (auto it = before.begin(); it != before.end(); ++it) {
            if (!after.contains(it.key())) {
                changes.append(
                    {.kind = Kind::Removed, .section = section, .label = it.key(), .detail = {}});
            }
        }
        if (changes.size() == count && now.value(section).isArray() &&
            now.value(section) != then.value(section)) {
            changes.append(
                {.kind = Kind::Changed, .section = section, .label = u"The order"_s, .detail = {}});
        }
    }
    return changes;
}

QString scheduledBackupName(const QString& host, const QDateTime& when) {
    return u"Daylayer backup %1 %2.json"_s.arg(clean(host), when.toString(kStamp));
}

QDateTime newestBackup(const QStringList& names, const QString& host) {
    QDateTime newest;
    for (const QString& name : names) {
        const QDateTime time = timeIn(name, host);
        if (time.isValid() && (!newest.isValid() || time > newest)) {
            newest = time;
        }
    }
    return newest;
}

QStringList backupsPast(const QStringList& names, const QString& host, qsizetype keep) {
    QStringList own;
    for (const QString& name : names) {
        if (timeIn(name, host).isValid()) {
            own.append(name);
        }
    }
    std::ranges::sort(own, std::ranges::greater()); // The name ends with the time.
    return own.mid(keep);
}

} // namespace daylayer::core
