// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "look_settings.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

namespace daylayer::core {

// A whole look (SYS-110): values for some of the settings in look_settings.h.
struct Look {
    QString name;
    QString about; // One line; only Daylayer's own have it.
    LookValues values;
};

struct ReadLook {
    Look look;
    QString error; // For the user; empty when it went well.
};

// {"daylayerLook": 1, "name": "Mine", "settings": {"daylayer.bar/opacity": 60}}. Reading is
// strict: any unknown field, setting or value refuses the whole file. A look can only name
// themes and pictures of this computer; it cannot start anything.
[[nodiscard]] QByteArray lookToJson(const Look& look);
[[nodiscard]] ReadLook lookFromJson(const QByteArray& json);
// The largest file that is read.
constexpr qsizetype kLargestLook = qsizetype{64} * 1024;

// Daylayer's own looks.
[[nodiscard]] const QList<Look>& builtInLooks();

// GNOME's accent that is nearest to a picture, from its pixels as 0xAARRGGBB; "slate" for one
// without much colour.
[[nodiscard]] QString accentOf(const QList<quint32>& pixels);
// The colour of GNOME's accent, as "#3584E4"; empty for an unknown one.
[[nodiscard]] QString accentHex(const QString& name);

// A font as GNOME writes it, "Cantarell Bold 11": the name and the size.
struct FontChoice {
    QString family;
    double size = 11;
};
[[nodiscard]] FontChoice fontFrom(const QString& written);
[[nodiscard]] QString writtenFont(const FontChoice& font);

// A slideshow in the format GNOME's backgrounds have: each picture for `seconds`, then a slow
// change to the next one. Empty without pictures.
[[nodiscard]] QByteArray slideshowXml(const QStringList& pictures, int seconds);

} // namespace daylayer::core
