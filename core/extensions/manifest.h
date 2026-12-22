// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <cstdint>
#include <optional>

// daylayer.json, the file that describes an extension (ADR 0033). It is untrusted: from the store,
// or from a folder that the user loads.
namespace daylayer::core {

inline constexpr int kExtensionProtocol = 1;

enum class FieldType : std::uint8_t { Text, Lines, Password, Choice, Switch };

struct FieldChoice {
    QString title;
    QString value;

    bool operator==(const FieldChoice&) const = default;
};

// Something to fill in: a command's argument, a preference, or a field of a form.
struct ExtensionField {
    QString name;  // For the extension.
    QString title; // For the user.
    QString description;
    FieldType type = FieldType::Text;
    QList<FieldChoice> choices;
    QString value; // To start with. A switch has "true" or nothing.
    bool required = false;

    bool operator==(const ExtensionField&) const = default;
};

struct ExtensionCommand {
    QString id;
    QString title;
    QString description;
    QString icon; // As iconSource() gives it.
    QStringList keywords;
    QList<ExtensionField> arguments;
    bool card = false; // It can fill a card of the empty palette.

    bool operator==(const ExtensionCommand&) const = default;
};

struct FolderPermission {
    QString path; // "~/Notes".
    bool write = false;

    bool operator==(const FolderPermission&) const = default;
};

struct ExtensionPermissions {
    QStringList hosts; // It connects to these. Any of them means the whole network (ADR 0034).
    QStringList
        links; // Sites that it may open in the browser: "example.org", "*.example.org", "*".
    QList<FolderPermission> folders;
    QStringList programs;
    bool clipboard = false; // Puts text on it. It never reads it.
    bool notifications = false;

    bool operator==(const ExtensionPermissions&) const = default;
    [[nodiscard]] bool isEmpty() const { return *this == ExtensionPermissions(); }
};

struct ExtensionManifest {
    QString id;
    QString name;
    QString description;
    QString version; // "1.2.3".
    QString author;
    QString license;
    QStringList owners; // Names on GitHub.
    QStringList run;    // The program and its arguments.
    QList<ExtensionCommand> commands;
    QList<ExtensionField> preferences;
    ExtensionPermissions permissions;

    bool operator==(const ExtensionManifest&) const = default;
};

inline constexpr qsizetype kLargestManifest = 64 * qsizetype(1024);

// Nothing, with the first problem, unless every field is right and known.
[[nodiscard]] std::optional<ExtensionManifest> parseManifest(const QByteArray& json,
                                                             QString& problem);
[[nodiscard]] std::optional<ExtensionManifest> parseManifest(const QJsonObject& object,
                                                             QString& problem);

// "npm-search": small letters, digits and single hyphens. Such an id is safe as a folder's name.
[[nodiscard]] bool isExtensionId(const QString& id);
// Whether version `a` comes after `b`; both are "1.2.3".
[[nodiscard]] bool isNewer(const QString& a, const QString& b);
// What `now` may do and `before` could not.
[[nodiscard]] ExtensionPermissions addedPermissions(const ExtensionPermissions& before,
                                                    const ExtensionPermissions& now);
// Whether the browser may open `address`: http or https, no name or password in it, and one of
// `links`.
[[nodiscard]] bool mayOpen(const QStringList& links, const QUrl& address);
// "folder" is an icon of Daylayer, "#356ac3" a colour, and a short text an emoji: as
// PaletteItem::icon has it. Empty for anything else, never a file or an address.
[[nodiscard]] QString iconSource(const QString& icon);
// Whether `path`, with links followed, is a folder that an extension may get: not the home folder
// or one above it, not a hidden one, and not the system's own running state.
[[nodiscard]] bool isGrantable(const QString& path, const QString& home);

// The fields of `array`, for the manifest and for forms.
[[nodiscard]] QList<ExtensionField> parseFields(const QJsonArray& array, const QString& where,
                                                QString& problem);
// Whether `value` fits the field: a known choice, no line breaks where there are none, not empty
// when it is required. Gives what is wrong, or nothing.
[[nodiscard]] QString fieldProblem(const ExtensionField& field, const QString& value);
inline constexpr qsizetype kLongestValue = 20'000;

} // namespace daylayer::core
