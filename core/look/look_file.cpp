// SPDX-License-Identifier: GPL-3.0-or-later
#include "look_file.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QXmlStreamWriter>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <optional>
#include <utility>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr auto kFormat = "daylayerLook"_L1;
constexpr qsizetype kLongestName = 40;

QString text(const char* source) {
    return QCoreApplication::translate("Look", source);
}

ReadLook wrong(const QString& error) {
    return {.look = {}, .error = error};
}

struct Accent {
    QLatin1StringView name;
    quint32 color;
};
// GNOME's accents, as libadwaita draws them.
constexpr std::array kAccents{
    Accent{.name = "blue"_L1, .color = 0x3584E4},   Accent{.name = "teal"_L1, .color = 0x2190A4},
    Accent{.name = "green"_L1, .color = 0x3A944A},  Accent{.name = "yellow"_L1, .color = 0xC88800},
    Accent{.name = "orange"_L1, .color = 0xED5B00}, Accent{.name = "red"_L1, .color = 0xE62D42},
    Accent{.name = "pink"_L1, .color = 0xD56199},   Accent{.name = "purple"_L1, .color = 0x9141AC},
    Accent{.name = "slate"_L1, .color = 0x6F8396}};

struct Shade {
    double hue = 0; // 0 to 360.
    double saturation = 0;
    double value = 0;
};

Shade shadeOf(quint32 color) {
    const double red = ((color >> 16) & 0xFF) / 255.0;
    const double green = ((color >> 8) & 0xFF) / 255.0;
    const double blue = (color & 0xFF) / 255.0;
    const double most = std::max({red, green, blue});
    const double range = most - std::min({red, green, blue});
    if (range <= 0) {
        return {.hue = 0, .saturation = 0, .value = most};
    }
    double sixth = 0;
    if (most == red) {
        sixth = std::fmod(((green - blue) / range) + 6, 6);
    } else if (most == green) {
        sixth = ((blue - red) / range) + 2;
    } else {
        sixth = ((red - green) / range) + 4;
    }
    return {.hue = sixth * 60, .saturation = range / most, .value = most};
}

LookValues with(LookValues values, const LookValues& more) {
    values.insert(more);
    return values;
}

// What all of Daylayer's looks start from, so that one leaves nothing of the one before.
LookValues common(bool dark, const QString& accent) {
    LookValues values = ownLookValues();
    values.removeIf([](const LookValues::iterator& value) {
        const LookSetting* setting = lookSetting(value.key());
        return setting == nullptr || !setting->inLook;
    });
    return with(
        values,
        {{u"org.gnome.desktop.interface/color-scheme"_s, dark ? u"prefer-dark"_s : u"default"_s},
         {u"org.gnome.desktop.interface/accent-color"_s, accent},
         {u"org.gnome.desktop.wm.preferences/button-layout"_s, u":minimize,maximize,close"_s},
         {u"org.gnome.shell.extensions.dash-to-dock/dock-position"_s, u"BOTTOM"_s},
         {u"org.gnome.shell.extensions.dash-to-dock/extend-height"_s, false},
         {u"org.gnome.shell.extensions.dash-to-dock/dash-max-icon-size"_s, 48},
         {u"org.gnome.shell.extensions.dash-to-dock/transparency-mode"_s, u"DEFAULT"_s},
         {u"org.gnome.shell.extensions.dash-to-dock/show-apps-at-top"_s, false}});
}

} // namespace

QByteArray lookToJson(const Look& look) {
    QJsonObject settings;
    for (auto it = look.values.begin(); it != look.values.end(); ++it) {
        settings.insert(it.key(), QJsonValue::fromVariant(it.value()));
    }
    return QJsonDocument(
               QJsonObject{{kFormat, 1}, {u"name"_s, look.name}, {u"settings"_s, settings}})
        .toJson();
}

ReadLook lookFromJson(const QByteArray& json) {
    if (json.size() > kLargestLook) {
        return wrong(text("The file is too large for a look."));
    }
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    if (root.value(kFormat).toInt() != 1) {
        return wrong(text("This is not a Daylayer look."));
    }
    for (auto it = root.begin(); it != root.end(); ++it) {
        if (it.key() != kFormat && it.key() != u"name" && it.key() != u"settings") {
            return wrong(text("Unknown field “%1”.").arg(it.key().left(kLongestName)));
        }
    }
    Look look;
    look.name = root.value(u"name"_s).toString().trimmed();
    if (look.name.isEmpty() || look.name.size() > kLongestName ||
        !std::ranges::all_of(look.name, [](QChar c) { return c.isPrint(); })) {
        return wrong(text("The look needs a name of up to 40 characters."));
    }
    const QJsonObject settings = root.value(u"settings"_s).toObject();
    if (settings.isEmpty()) {
        return wrong(text("The look has no settings."));
    }
    for (auto it = settings.begin(); it != settings.end(); ++it) {
        const LookSetting* setting = lookSetting(it.key());
        if (setting == nullptr || !setting->inLook) {
            return wrong(text("A look cannot change “%1”.").arg(it.key().left(kLongestName * 2)));
        }
        const std::optional<QVariant> value = lookValue(*setting, it.value().toVariant());
        if (!value) {
            return wrong(text("The value of “%1” is not allowed.").arg(it.key()));
        }
        look.values.insert(it.key(), *value);
    }
    return {.look = look, .error = {}};
}

const QList<Look>& builtInLooks() {
    static const QList<Look> looks{
        {.name = text("Morning"),
         .about = text("Calm and light, with a clear top bar."),
         .values = with(common(false, u"blue"_s), {{u"daylayer.bar/opacity"_s, 40},
                                                   {u"daylayer.bar/blur"_s, true},
                                                   {u"daylayer.blur/tint"_s, 15},
                                                   {u"daylayer.dock/radius"_s, 24}})},
        {.name = text("Midnight"),
         .about = text("Deep and dark, with blur in the bar, dock and overview."),
         .values = with(common(true, u"purple"_s), {{u"daylayer.bar/opacity"_s, 30},
                                                    {u"daylayer.bar/blur"_s, true},
                                                    {u"daylayer.dock/blur"_s, true},
                                                    {u"daylayer.blur/overview"_s, true},
                                                    {u"daylayer.blur/tint"_s, 45}})},
        {.name = text("Orchard"),
         .about = text("Like macOS: window buttons on the left, a floating dock that grows, the "
                       "clock on the right."),
         .values = with(
             common(false, u"blue"_s),
             {{u"org.gnome.desktop.wm.preferences/button-layout"_s, u"close,minimize,maximize:"_s},
              {u"daylayer.bar/opacity"_s, 40},
              {u"daylayer.bar/blur"_s, true},
              {u"daylayer.bar/clock"_s, u"right"_s},
              {u"daylayer.bar/height"_s, 26},
              {u"daylayer.dock/blur"_s, true},
              {u"daylayer.dock/radius"_s, 24},
              {u"daylayer.dock/margin"_s, 6},
              {u"daylayer.dock/magnify"_s, 50}})},
        {.name = text("Taskbar"),
         .about = text("Like Windows: a full-width dock at the bottom, apps button first."),
         .values = with(common(false, u"blue"_s),
                        {{u"org.gnome.shell.extensions.dash-to-dock/extend-height"_s, true},
                         {u"org.gnome.shell.extensions.dash-to-dock/dash-max-icon-size"_s, 36},
                         {u"org.gnome.shell.extensions.dash-to-dock/show-apps-at-top"_s, true},
                         {u"daylayer.bar/hideActivities"_s, true},
                         {u"daylayer.bar/clock"_s, u"right"_s},
                         {u"daylayer.dock/radius"_s, 0}})},
        {.name = text("Compact"),
         .about = text("Small bar, small dock on the left and fast animations."),
         .values = with(common(true, u"teal"_s),
                        {{u"org.gnome.shell.extensions.dash-to-dock/dock-position"_s, u"LEFT"_s},
                         {u"org.gnome.shell.extensions.dash-to-dock/dash-max-icon-size"_s, 28},
                         {u"daylayer.bar/height"_s, 26},
                         {u"daylayer.windows/speed"_s, 50}})},
        {.name = text("Clear"),
         .about = text("GNOME's high contrast, nothing see-through. Turn high contrast off under "
                       "Colours."),
         .values = with(common(false, u"blue"_s),
                        {{u"org.gnome.desktop.a11y.interface/high-contrast"_s, true}})},
    };
    return looks;
}

QString accentOf(const QList<quint32>& pixels) {
    constexpr double kEnoughColor = 0.05; // Of the picture.
    std::array<double, kAccents.size()> weights{};
    double all = 0;
    for (const quint32 pixel : pixels) {
        const Shade shade = shadeOf(pixel);
        if (shade.saturation < 0.25 || shade.value < 0.2) {
            continue;
        }
        std::size_t nearest = 0;
        double least = 360;
        for (std::size_t i = 0; i + 1 < kAccents.size(); ++i) { // Slate, the last, is no hue.
            const double apart = std::abs(shadeOf(kAccents.at(i).color).hue - shade.hue);
            const double around = std::min(apart, 360 - apart);
            if (around < least) {
                least = around;
                nearest = i;
            }
        }
        weights.at(nearest) += shade.saturation * shade.value;
        all += shade.saturation * shade.value;
    }
    if (pixels.isEmpty() || all < kEnoughColor * static_cast<double>(pixels.size())) {
        return kAccents.back().name;
    }
    auto* const most = std::ranges::max_element(weights);
    return kAccents.at(static_cast<std::size_t>(std::distance(weights.begin(), most))).name;
}

QString accentHex(const QString& name) {
    const auto* const found = std::ranges::find_if(
        kAccents, [&name](const Accent& accent) { return name == accent.name; });
    return found == kAccents.end() ? QString()
                                   : u"#%1"_s.arg(found->color, 6, 16, QLatin1Char('0')).toUpper();
}

FontChoice fontFrom(const QString& written) {
    const qsizetype space = written.lastIndexOf(u' ');
    bool ok = false;
    const double size = written.sliced(space + 1).toDouble(&ok);
    if (space < 0 || !ok || size <= 0) {
        return {.family = written.trimmed()};
    }
    QString family = written.first(space).trimmed();
    while (family.endsWith(u',')) { // Pango's way to end a family that ends in a number.
        family.chop(1);
    }
    return {.family = family, .size = size};
}

QString writtenFont(const FontChoice& font) {
    return font.family + u' ' + QString::number(font.size);
}

QByteArray slideshowXml(const QStringList& pictures, int seconds) {
    constexpr int kChange = 2; // Seconds from one picture to the next.
    if (pictures.isEmpty()) {
        return {};
    }
    QByteArray result;
    QXmlStreamWriter xml(&result);
    xml.setAutoFormatting(true);
    xml.writeStartDocument();
    xml.writeStartElement(u"background"_s);
    // A start in the past, from which GNOME counts the pictures.
    xml.writeStartElement(u"starttime"_s);
    for (const auto& [name, value] :
         {std::pair{"year"_L1, 2020}, std::pair{"month"_L1, 1}, std::pair{"day"_L1, 1},
          std::pair{"hour"_L1, 0}, std::pair{"minute"_L1, 0}, std::pair{"second"_L1, 0}}) {
        xml.writeTextElement(name, QString::number(value));
    }
    xml.writeEndElement();
    for (qsizetype i = 0; i < pictures.size(); ++i) {
        const QString& next = pictures.at((i + 1) % pictures.size());
        xml.writeStartElement(u"static"_s);
        xml.writeTextElement(u"duration"_s, QString::number(std::max(1, seconds - kChange)));
        xml.writeTextElement(u"file"_s, pictures.at(i));
        xml.writeEndElement();
        xml.writeStartElement(u"transition"_s);
        xml.writeAttribute(u"type"_s, u"overlay"_s);
        xml.writeTextElement(u"duration"_s, QString::number(kChange));
        xml.writeTextElement(u"from"_s, pictures.at(i));
        xml.writeTextElement(u"to"_s, next);
        xml.writeEndElement();
    }
    xml.writeEndElement();
    xml.writeEndDocument();
    return result;
}

} // namespace daylayer::core
