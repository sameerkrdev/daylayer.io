// SPDX-License-Identifier: GPL-3.0-or-later
#include "look_settings.h"

#include "bar_order.h"

#include <QRegularExpression>
#include <QStringList>
#include <QUrl>

#include <algorithm>
#include <cmath>

namespace daylayer::core {

using namespace Qt::StringLiterals;

namespace {

constexpr qsizetype kLongestText = 200;
constexpr qsizetype kLongestPicture = 4000;

LookSetting flag(QLatin1StringView id, bool inLook = true, QLatin1StringView fallback = {}) {
    return {
        .id = id, .kind = LookKind::Bool, .options = {}, .inLook = inLook, .fallback = fallback};
}

LookSetting number(QLatin1StringView id, double least, double most, bool inLook = true,
                   QLatin1StringView fallback = {}) {
    return {.id = id,
            .kind = LookKind::Int,
            .least = least,
            .most = most,
            .options = {},
            .inLook = inLook,
            .fallback = fallback};
}

LookSetting part(QLatin1StringView id, double least, double most, bool inLook = true) {
    return {.id = id,
            .kind = LookKind::Double,
            .least = least,
            .most = most,
            .options = {},
            .inLook = inLook,
            .fallback = {}};
}

LookSetting choice(QLatin1StringView id, QLatin1StringView options, bool inLook = true,
                   QLatin1StringView fallback = {}) {
    return {.id = id,
            .kind = LookKind::Text,
            .options = options,
            .inLook = inLook,
            .fallback = fallback};
}

LookSetting words(QLatin1StringView id, LookText text) {
    return {.id = id, .kind = LookKind::Text, .text = text, .options = {}, .fallback = {}};
}

QList<LookSetting> gnomeSettings() {
    return {
        choice("org.gnome.desktop.interface/color-scheme"_L1,
               "default prefer-dark prefer-light"_L1),
        choice("org.gnome.desktop.interface/accent-color"_L1,
               "blue teal green yellow orange red pink purple slate brown"_L1),
        words("org.gnome.desktop.interface/gtk-theme"_L1, LookText::Theme),
        words("org.gnome.desktop.interface/icon-theme"_L1, LookText::Theme),
        words("org.gnome.desktop.interface/cursor-theme"_L1, LookText::Theme),
        number("org.gnome.desktop.interface/cursor-size"_L1, 16, 128),
        words("org.gnome.desktop.interface/font-name"_L1, LookText::Font),
        words("org.gnome.desktop.interface/document-font-name"_L1, LookText::Font),
        words("org.gnome.desktop.interface/monospace-font-name"_L1, LookText::Font),
        part("org.gnome.desktop.interface/text-scaling-factor"_L1, 0.5, 3),
        choice("org.gnome.desktop.interface/font-hinting"_L1, "none slight medium full"_L1),
        choice("org.gnome.desktop.interface/font-antialiasing"_L1, "none grayscale rgba"_L1),
        flag("org.gnome.desktop.interface/enable-animations"_L1),
        choice("org.gnome.desktop.interface/clock-format"_L1, "24h 12h"_L1),
        flag("org.gnome.desktop.interface/clock-show-date"_L1),
        flag("org.gnome.desktop.interface/clock-show-seconds"_L1),
        flag("org.gnome.desktop.interface/clock-show-weekday"_L1),
        flag("org.gnome.desktop.interface/show-battery-percentage"_L1),
        flag("org.gnome.desktop.a11y.interface/high-contrast"_L1),
        words("org.gnome.desktop.background/picture-uri"_L1, LookText::Picture),
        words("org.gnome.desktop.background/picture-uri-dark"_L1, LookText::Picture),
        choice("org.gnome.desktop.background/picture-options"_L1,
               "none wallpaper centered scaled stretched zoom spanned"_L1),
        words("org.gnome.desktop.background/primary-color"_L1, LookText::Color),
        words("org.gnome.desktop.background/secondary-color"_L1, LookText::Color),
        choice("org.gnome.desktop.background/color-shading-type"_L1,
               "solid vertical horizontal"_L1),
        flag("org.gnome.settings-daemon.plugins.color/night-light-enabled"_L1, false),
        number("org.gnome.settings-daemon.plugins.color/night-light-temperature"_L1, 1000, 10000,
               false),
        flag("org.gnome.settings-daemon.plugins.color/night-light-schedule-automatic"_L1, false),
        part("org.gnome.settings-daemon.plugins.color/night-light-schedule-from"_L1, 0, 24, false),
        part("org.gnome.settings-daemon.plugins.color/night-light-schedule-to"_L1, 0, 24, false),
        words("org.gnome.desktop.wm.preferences/button-layout"_L1, LookText::Buttons),
        choice("org.gnome.desktop.wm.preferences/action-double-click-titlebar"_L1,
               "toggle-shade toggle-maximize toggle-maximize-horizontally "
               "toggle-maximize-vertically minimize none lower menu"_L1,
               false),
        choice("org.gnome.desktop.wm.preferences/focus-mode"_L1, "click sloppy mouse"_L1, false),
        words("org.gnome.desktop.wm.preferences/titlebar-font"_L1, LookText::Font),
        flag("org.gnome.mutter/center-new-windows"_L1, false),
        words("org.gnome.desktop.sound/theme-name"_L1, LookText::Theme),
        flag("org.gnome.desktop.sound/event-sounds"_L1, false),
    };
}

QList<LookSetting> dockSettings() {
    return {
        choice("org.gnome.shell.extensions.dash-to-dock/dock-position"_L1,
               "TOP RIGHT BOTTOM LEFT"_L1),
        number("org.gnome.shell.extensions.dash-to-dock/dash-max-icon-size"_L1, 16, 128),
        flag("org.gnome.shell.extensions.dash-to-dock/extend-height"_L1),
        flag("org.gnome.shell.extensions.dash-to-dock/dock-fixed"_L1),
        flag("org.gnome.shell.extensions.dash-to-dock/autohide"_L1),
        flag("org.gnome.shell.extensions.dash-to-dock/intellihide"_L1),
        choice("org.gnome.shell.extensions.dash-to-dock/running-indicator-style"_L1,
               "DEFAULT DOTS SQUARES DASHES SEGMENTED SOLID CILIORA METRO BINARY DOT"_L1),
        choice("org.gnome.shell.extensions.dash-to-dock/click-action"_L1,
               "skip minimize launch cycle-windows minimize-or-overview previews "
               "minimize-or-previews focus-or-previews focus-or-appspread "
               "focus-minimize-or-previews focus-minimize-or-appspread quit"_L1,
               false),
        choice("org.gnome.shell.extensions.dash-to-dock/transparency-mode"_L1,
               "DEFAULT FIXED DYNAMIC"_L1),
        part("org.gnome.shell.extensions.dash-to-dock/background-opacity"_L1, 0, 1),
        flag("org.gnome.shell.extensions.dash-to-dock/multi-monitor"_L1, false),
        flag("org.gnome.shell.extensions.dash-to-dock/show-trash"_L1),
        flag("org.gnome.shell.extensions.dash-to-dock/show-mounts"_L1),
        flag("org.gnome.shell.extensions.dash-to-dock/show-show-apps-button"_L1),
        flag("org.gnome.shell.extensions.dash-to-dock/show-apps-at-top"_L1),
    };
}

// Desktop Icons NG and its GTK 4 version have the same keys.
QList<LookSetting> iconSettings() {
    constexpr auto kSizes = "tiny small standard large"_L1;
    constexpr auto kCorners = "top-left top-right bottom-left bottom-right"_L1;
    return {
        choice("org.gnome.shell.extensions.ding/icon-size"_L1, kSizes, false),
        flag("org.gnome.shell.extensions.ding/show-home"_L1, false),
        flag("org.gnome.shell.extensions.ding/show-trash"_L1, false),
        flag("org.gnome.shell.extensions.ding/show-volumes"_L1, false),
        choice("org.gnome.shell.extensions.ding/start-corner"_L1, kCorners, false),
        choice("org.gnome.shell.extensions.gtk4-ding/icon-size"_L1, kSizes, false),
        flag("org.gnome.shell.extensions.gtk4-ding/show-home"_L1, false),
        flag("org.gnome.shell.extensions.gtk4-ding/show-trash"_L1, false),
        flag("org.gnome.shell.extensions.gtk4-ding/show-volumes"_L1, false),
        choice("org.gnome.shell.extensions.gtk4-ding/start-corner"_L1, kCorners, false),
    };
}

// What the companion does, and two of Daylayer's own preferences ("daylayer.app/").
QList<LookSetting> ownSettings() {
    LookSetting shell = words("daylayer.shell/theme"_L1, LookText::Theme);
    shell.fallback = ""_L1;
    LookSetting order = words("daylayer.bar/order"_L1, LookText::Order);
    order.fallback = ""_L1;
    order.inLook = false; // Another computer has other items.
    return {
        order,
        number("daylayer.bar/opacity"_L1, 0, 100, true, "100"_L1),
        flag("daylayer.bar/blur"_L1, true, "false"_L1),
        flag("daylayer.bar/floating"_L1, true, "false"_L1),
        number("daylayer.bar/height"_L1, 0, 64, true, "0"_L1),
        choice("daylayer.bar/clock"_L1, "center left right"_L1, true, "center"_L1),
        flag("daylayer.bar/hideActivities"_L1, true, "false"_L1),
        flag("daylayer.bar/autohide"_L1, true, "false"_L1),
        number("daylayer.dock/radius"_L1, -1, 40, true, "-1"_L1),
        number("daylayer.dock/margin"_L1, 0, 40, true, "0"_L1),
        flag("daylayer.dock/blur"_L1, true, "false"_L1),
        number("daylayer.dock/magnify"_L1, 0, 100, true, "0"_L1),
        flag("daylayer.blur/overview"_L1, true, "false"_L1),
        flag("daylayer.blur/folders"_L1, true, "false"_L1),
        flag("daylayer.blur/menus"_L1, true, "false"_L1),
        flag("daylayer.blur/notifications"_L1, true, "false"_L1),
        number("daylayer.blur/strength"_L1, 5, 100, true, "40"_L1),
        number("daylayer.blur/tint"_L1, 0, 100, true, "30"_L1),
        flag("daylayer.blur/batteryOff"_L1, false, "true"_L1),
        number("daylayer.windows/speed"_L1, 25, 200, true, "100"_L1),
        shell,
        choice("daylayer.app/theme"_L1, "system light dark"_L1, false, "system"_L1),
        choice("daylayer.app/accentColor"_L1, "orange blue green teal purple pink"_L1, false,
               "orange"_L1),
    };
}

bool isPrintable(const QString& text) {
    return std::ranges::all_of(text, [](QChar c) { return c.isPrint(); });
}

bool isPicture(const QString& text) {
    if (text.isEmpty()) {
        return true; // No picture.
    }
    const QUrl url(text, QUrl::StrictMode);
    return text.size() <= kLongestPicture && isPrintable(text) && url.isValid() &&
           url.scheme() == u"file" && url.host().isEmpty() && url.path().startsWith(u'/') &&
           !url.hasQuery() && !url.hasFragment();
}

bool isButtons(const QString& text) {
    static const QStringList known{u"close"_s, u"minimize"_s, u"maximize"_s, u"appmenu"_s,
                                   u"menu"_s,  u"icon"_s,     u"spacer"_s};
    const QStringList sides = text.split(u':');
    return sides.size() <= 2 && std::ranges::all_of(sides, [](const QString& side) {
               const QStringList names = side.split(u',', Qt::SkipEmptyParts);
               return std::ranges::all_of(names,
                                          [](const QString& name) { return known.contains(name); });
           });
}

bool isAllowed(const LookSetting& setting, const QString& text) {
    static const QRegularExpression color(u"\\A#([0-9A-Fa-f]{6}|[0-9A-Fa-f]{12})\\z"_s);
    static const QRegularExpression font(u"\\A\\S.* \\d{1,3}(\\.\\d{1,3})?\\z"_s);
    switch (setting.text) {
    case LookText::Options:
        return QString(setting.options).split(u' ').contains(text);
    case LookText::Color:
        return color.match(text).hasMatch();
    case LookText::Picture:
        return isPicture(text);
    case LookText::Theme:
        // Empty is GNOME's own shell theme; no theme of another kind has an empty name.
        return (setting.isOwn() || !text.isEmpty()) && text.size() <= kLongestText &&
               isPrintable(text) && !text.contains(u'/') && !text.startsWith(u'.');
    case LookText::Font:
        return text.size() <= kLongestText && isPrintable(text) && font.match(text).hasMatch();
    case LookText::Buttons:
        return isButtons(text);
    case LookText::Order:
        return readBarOrder(text).has_value();
    }
    return false;
}

// One GVariant text: 'it\'s' or "it's".
std::optional<QString> unquoted(const QString& written) {
    if (written.size() < 2 || (written.front() != u'\'' && written.front() != u'"') ||
        written.back() != written.front()) {
        return std::nullopt;
    }
    QString result;
    for (qsizetype i = 1; i < written.size() - 1; ++i) {
        QChar c = written.at(i);
        if (c == u'\\' && i + 1 < written.size() - 1) {
            c = written.at(++i);
            if (c == u'n') {
                c = u'\n';
            } else if (c == u't') {
                c = u'\t';
            }
        }
        result += c;
    }
    return result;
}

std::optional<QVariant> readValue(LookKind kind, QString written) {
    if (kind == LookKind::Bool) {
        return written == u"true" || written == u"false"
                   ? std::optional(QVariant(written == u"true"))
                   : std::nullopt;
    }
    if (kind == LookKind::Text) {
        const std::optional<QString> text = unquoted(written);
        return text ? std::optional(QVariant(*text)) : std::nullopt;
    }
    if (written.startsWith(u"uint32 ")) {
        written = written.sliced(7);
    }
    bool ok = false;
    const QVariant number =
        kind == LookKind::Int ? QVariant(written.toInt(&ok)) : QVariant(written.toDouble(&ok));
    return ok ? std::optional(number) : std::nullopt;
}

} // namespace

const QList<LookSetting>& lookSettings() {
    static const QList<LookSetting> all =
        gnomeSettings() + dockSettings() + iconSettings() + ownSettings();
    return all;
}

const LookSetting* lookSetting(const QString& id) {
    static const QHash<QString, const LookSetting*> byId = [] {
        QHash<QString, const LookSetting*> result;
        for (const LookSetting& setting : lookSettings()) {
            result.insert(QString(setting.id), &setting);
        }
        return result;
    }();
    return byId.value(id, nullptr);
}

std::optional<QVariant> lookValue(const LookSetting& setting, const QVariant& value) {
    const int type = value.typeId();
    if (setting.kind == LookKind::Bool) {
        return type == QMetaType::Bool ? std::optional(value) : std::nullopt;
    }
    if (setting.kind == LookKind::Text) {
        return type == QMetaType::QString && isAllowed(setting, value.toString())
                   ? std::optional(value)
                   : std::nullopt;
    }
    const bool isNumber =
        type == QMetaType::Int || type == QMetaType::Double || type == QMetaType::LongLong;
    const double number = value.toDouble();
    if (!isNumber || !std::isfinite(number) || number < setting.least || number > setting.most) {
        return std::nullopt;
    }
    if (setting.kind == LookKind::Double) {
        return QVariant(number);
    }
    // JSON and QML have no whole numbers of their own.
    return number == std::floor(number) ? std::optional(QVariant(static_cast<int>(number)))
                                        : std::nullopt;
}

LookValues ownLookValues() {
    LookValues result;
    for (const LookSetting& setting : lookSettings()) {
        if (setting.isOwn()) {
            const QString text = setting.fallback;
            const std::optional<QVariant> value = setting.kind == LookKind::Text
                                                      ? std::optional(QVariant(text))
                                                      : readValue(setting.kind, text);
            result.insert(setting.id, value.value_or(QVariant()));
        }
    }
    return result;
}

QString writtenLookValue(const LookSetting& setting, const QVariant& value) {
    if (setting.kind == LookKind::Bool) {
        return value.toBool() ? u"true"_s : u"false"_s;
    }
    if (setting.kind == LookKind::Int) {
        return QString::number(value.toInt());
    }
    if (setting.kind == LookKind::Double) {
        const QString text = QString::number(value.toDouble(), 'g', 12);
        return text.contains(u'.') || text.contains(u'e') ? text : text + u".0"_s;
    }
    QString text = value.toString();
    text.replace(u'\\', u"\\\\"_s).replace(u'\'', u"\\'"_s).replace(u'\n', u"\\n"_s);
    return u'\'' + text + u'\'';
}

LookValues readLookValues(const QString& listed) {
    LookValues result;
    const QStringList lines = listed.split(u'\n', Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        const qsizetype key = line.indexOf(u' ');
        const qsizetype value = line.indexOf(u' ', key + 1);
        if (key < 0 || value < 0) {
            continue;
        }
        const QString id = line.first(key) + u'/' + line.sliced(key + 1, value - key - 1);
        const LookSetting* setting = lookSetting(id);
        if (setting == nullptr || setting->isOwn()) {
            continue;
        }
        if (const auto read = readValue(setting->kind, line.sliced(value + 1).trimmed())) {
            result.insert(id, *read);
        }
    }
    return result;
}

} // namespace daylayer::core
