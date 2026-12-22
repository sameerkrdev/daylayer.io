// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/extension_texts.h"

#include <QCoreApplication>
#include <QVariantMap>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

QString tr(const char* text) {
    return QCoreApplication::translate("extensions", text);
}

QString typeName(core::FieldType type) {
    using Type = core::FieldType;
    switch (type) {
    case Type::Text:
        return u"text"_s;
    case Type::Lines:
        return u"lines"_s;
    case Type::Password:
        return u"password"_s;
    case Type::Choice:
        return u"choice"_s;
    case Type::Switch:
        return u"switch"_s;
    }
    return {};
}

} // namespace

QStringList permissionTexts(const core::ExtensionPermissions& permissions) {
    QStringList result;
    if (!permissions.hosts.isEmpty()) {
        result << tr("Uses the network, for %1. Daylayer cannot hold it to these: it can reach "
                     "any address, and programs on this computer that listen.")
                      .arg(permissions.hosts.join(u", "_s));
    }
    for (const core::FolderPermission& folder : permissions.folders) {
        result << (folder.write ? tr("Reads and changes the files in %1.")
                                : tr("Reads the files in %1."))
                      .arg(folder.path);
    }
    if (!permissions.programs.isEmpty()) {
        result << tr("Runs these programs: %1.").arg(permissions.programs.join(u", "_s));
    }
    if (permissions.links.contains(u"*"_s)) {
        result << tr("Opens any web page in your browser, when you choose it.");
    } else if (!permissions.links.isEmpty()) {
        result << tr("Opens pages of %1 in your browser, when you choose them.")
                      .arg(permissions.links.join(u", "_s));
    }
    if (permissions.clipboard) {
        result << tr("Copies text to the clipboard, when you choose it. It never reads it.");
    }
    if (permissions.notifications) {
        result << tr("Shows notifications.");
    }
    return result;
}

QVariantList fieldMaps(const QList<core::ExtensionField>& fields,
                       const QHash<QString, QString>& problems) {
    QVariantList result;
    for (const core::ExtensionField& field : fields) {
        QVariantList choices;
        for (const core::FieldChoice& choice : field.choices) {
            choices.append(QVariantMap{{u"value"_s, choice.value}, {u"label"_s, choice.title}});
        }
        result.append(QVariantMap{{u"name"_s, field.name},
                                  {u"title"_s, field.title},
                                  {u"description"_s, field.description},
                                  {u"type"_s, typeName(field.type)},
                                  {u"choices"_s, choices},
                                  {u"value"_s, field.value},
                                  {u"required"_s, field.required},
                                  {u"problem"_s, problems.value(field.name)}});
    }
    return result;
}

} // namespace daylayer::app
