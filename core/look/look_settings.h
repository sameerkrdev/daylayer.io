// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QLatin1StringView>
#include <QList>
#include <QString>
#include <QVariant>

#include <optional>

// The settings that the customisation window may change (ADR 0040), and how GNOME's `gsettings`
// writes them. Nothing outside this table is ever written.
namespace daylayer::core {

enum class LookKind : quint8 { Bool, Int, Double, Text };
// What a text may be.
enum class LookText : quint8 { Options, Color, Picture, Theme, Font, Buttons, Order };

struct LookSetting {
    // GSettings' "schema/key", or one of Daylayer's own, which starts with "daylayer.".
    QLatin1StringView id;
    LookKind kind = LookKind::Bool;
    double least = 0;
    double most = 0;
    LookText text = LookText::Options;
    QLatin1StringView options; // With spaces between them.
    bool inLook = true;        // Saved in a look. Times, places and habits are not.
    // For Daylayer's own: "true", "40", "center".
    QLatin1StringView fallback;

    [[nodiscard]] bool isOwn() const { return id.startsWith(QLatin1StringView("daylayer.")); }
};

using LookValues = QHash<QString, QVariant>;

[[nodiscard]] const QList<LookSetting>& lookSettings();
// None for an id that is not in the table.
[[nodiscard]] const LookSetting* lookSetting(const QString& id);
// The value as the setting's kind, or none if it is of another kind or not allowed.
[[nodiscard]] std::optional<QVariant> lookValue(const LookSetting& setting, const QVariant& value);
// Daylayer's own settings as they are at first.
[[nodiscard]] LookValues ownLookValues();

// As an argument of `gsettings set`, which reads it as GVariant text.
[[nodiscard]] QString writtenLookValue(const LookSetting& setting, const QVariant& value);
// What `gsettings list-recursively` wrote, only the settings of the table with the right kind.
[[nodiscard]] LookValues readLookValues(const QString& listed);

} // namespace daylayer::core
