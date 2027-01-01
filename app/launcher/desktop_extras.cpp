// SPDX-License-Identifier: GPL-3.0-or-later
#include "desktop_extras.h"

#include "bar_icons.h"
#include "core/desktop/desktop_settings.h"
#include "core/desktop/games.h"
#include "core/desktop/streams.h"
#include "core/desktop/year_store.h"
#include "core/look/sun.h"
#include "emoji_uses.h"
#include "launch.h"
#include "output_files.h"
#include "palette_model.h"
#include "platform/linux/portal.h"
#include "preferences.h"
#include "sources.h"
#include "tray_icon.h"
#include "year_picture.h"

#include <QClipboard>
#include <QDBusConnection>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QLocale>
#include <QSettings>
#include <QStandardPaths>
#include <QTimeZone>
#include <QUrl>

#include <algorithm>
#include <chrono>
#include <optional>
#include <tuple>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using After = PaletteAction::After;

constexpr int kYearRows = 5;
const QString kInputs = u"org.gnome.desktop.input-sources"_s;
const QString kOptions = u"xkb-options"_s;
const QString kOptionsBefore = u"keyboard/optionsBeforeHyper"_s;

// Texts of the palette, translated there.
QString text(const char* source) {
    return sources::tr(source);
}

std::optional<QStringList> keyboardOptions() {
    bool ok = false;
    const QString written = launch::output({u"gsettings"_s, u"get"_s, kInputs, kOptions}, ok);
    return ok ? std::optional(core::textList(written)) : std::nullopt;
}

core::YearStore yearStore() {
    return core::YearStore(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
                           u"/daylayer/year.json"_s);
}

// The volume of apps.

// Runs a command and shows the volumes anew.
QString change(const ToolHost& host, const QStringList& command) {
    bool done = false;
    const QString said = launch::output(command, done);
    host.model->refresh();
    return done ? QString() : said;
}

QStringList volumeCommand(const QString& stream, const QString& level) {
    return {u"wpctl"_s, u"set-volume"_s, u"-l"_s, u"1"_s, stream, level};
}

QString askVolume(const ToolHost& host, const QString& stream, const QString& app) {
    host.ask(text("Volume of %1").arg(app), text("A number from 0 to 100"),
             [&host, stream](const QString& typed) {
                 bool number = false;
                 const int percent = QString(typed).remove(u'%').trimmed().toInt(&number);
                 constexpr int kMost = 100;
                 return number && percent >= 0 && percent <= kMost
                            ? change(host, volumeCommand(stream, QString::number(percent) + u'%'))
                            : text("Type a number from 0 to 100.");
             },
             {});
    return {};
}

QList<PaletteItem> volumeRows(const ToolHost& host) {
    bool ok = false;
    const QString dump = launch::output({u"pw-dump"_s}, ok);
    QList<PaletteItem> result;
    for (const core::Stream& stream : core::streamsOf(ok ? dump.toUtf8() : QByteArray())) {
        if (!stream.playing) { // It records.
            continue;
        }
        const QString id = QString::number(stream.id);
        const auto action = [&host](const QString& title, const QString& icon,
                                    const QStringList& command, const QString& keys) {
            return PaletteAction{.title = title,
                                 .icon = icon,
                                 .run = [&host, command] { return change(host, command); },
                                 .after = After::Stay,
                                 .keys = keys};
        };
        const PaletteAction exact{
            .title = text("Set its volume..."),
            .icon = u"sliders"_s,
            .run = [&host, id, app = stream.app] { return askVolume(host, id, app); },
            .after = After::Stay};
        PaletteItem row = item(
            {}, stream.app, stream.muted ? u"icon:soundOff"_s : u"icon:sound"_s,
            {action(stream.muted ? text("Turn its sound on") : text("Mute it"), u"soundOff"_s,
                    {u"wpctl"_s, u"set-mute"_s, id, u"toggle"_s}, u"Ctrl+M"_s),
             action(text("Louder"), u"plus"_s, volumeCommand(id, u"10%+"_s), u"Right"_s),
             action(text("Quieter"), u"minus"_s, volumeCommand(id, u"10%-"_s), u"Left"_s), exact});
        for (const int level : {25, 50, 75, 100}) {
            row.actions << action(text("Set it to %1 %").arg(level), u"sound"_s,
                                  volumeCommand(id, QString::number(level) + u'%'), {});
        }
        row.subtitle = stream.title;
        constexpr int kSteps = 10;
        const auto full = std::clamp(stream.volume / kSteps, 0, kSteps);
        row.kind = stream.muted
                       ? text("Muted")
                       : u"%1%2  %3 %"_s.arg(QString(full, u'▰'), QString(kSteps - full, u'▱'))
                             .arg(stream.volume);
        row.section = stream.running ? text("Playing") : text("Idle");
        row.key = id;
        result << row;
    }
    std::ranges::stable_sort(result, [](const PaletteItem& a, const PaletteItem& b) {
        return a.section == text("Playing") && b.section != a.section;
    });
    if (result.isEmpty()) {
        result << item({}, ok ? text("No app plays sound now.") : dump, u"icon:info"_s, {});
    }
    return result;
}

// Games.

// Steam's own library folders. shortcut: only the library in the home folder; read
// libraryfolders.vdf when people keep games on other drives.
QList<PaletteItem> steamGames() {
    QList<PaletteItem> result;
    QStringList seen;
    for (const QString& root : {u"/.local/share/Steam/steamapps"_s, u"/.steam/steam/steamapps"_s,
                                u"/.var/app/com.valvesoftware.Steam/data/Steam/steamapps"_s,
                                u"/snap/steam/common/.local/share/Steam/steamapps"_s}) {
        const QDir folder(QDir::homePath() + root);
        for (const QString& name : folder.entryList({u"appmanifest_*.acf"_s}, QDir::Files)) {
            QFile file(folder.filePath(name));
            constexpr qint64 kMost = 200'000;
            const core::SteamGame game = file.open(QIODevice::ReadOnly)
                                             ? core::steamGame(QString::fromUtf8(file.read(kMost)))
                                             : core::SteamGame();
            if (game.id.isEmpty() || seen.contains(game.id)) {
                continue;
            }
            seen << game.id;
            const QUrl link(u"steam://rungameid/"_s + game.id);
            PaletteItem row = item({}, game.name, u"app:steam"_s,
                                   {{.title = text("Play"), .icon = u"play"_s, .run = [link] {
                                         return launch::open(link);
                                     }}});
            row.kind = u"Steam"_s;
            result << row;
        }
    }
    return result;
}

QByteArray readGames(const QString& path) {
    constexpr qint64 kMost = 20'000'000;
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.read(kMost) : QByteArray();
}

// The games of Lutris, Heroic and Bottles, installed as usual or as a Flatpak (SYS-072).
QList<PaletteItem> launcherGames() {
    QList<PaletteItem> result;
    const auto add = [&result](const QList<core::Game>& games, const QString& kind,
                               const QString& icon) {
        for (const core::Game& game : games) {
            PaletteItem row =
                item({}, game.name, u"app:"_s + icon,
                     {{.title = text("Play"), .icon = u"play"_s, .run = [link = QUrl(game.link)] {
                           return launch::open(link);
                       }}});
            row.kind = kind;
            result << row;
        }
    };
    const QString home = QDir::homePath();
    for (const QString& database : {home + u"/.local/share/lutris/pga.db"_s,
                                    home + u"/.var/app/net.lutris.Lutris/data/lutris/pga.db"_s}) {
        if (QFile::exists(database) && !QStandardPaths::findExecutable(u"sqlite3"_s).isEmpty()) {
            bool ok = false;
            const QString json =
                launch::output({u"sqlite3"_s, u"-readonly"_s, u"-json"_s, database,
                                u"select id, name from games where installed = 1"_s},
                               ok);
            add(core::lutrisGames(json.toUtf8()), u"Lutris"_s, u"lutris"_s);
        }
    }
    for (const QString& heroic :
         {home + u"/.config/heroic/"_s,
          home + u"/.var/app/com.heroicgameslauncher.hgl/config/heroic/"_s}) {
        for (const auto& [runner, installed, library] :
             {std::tuple{u"legendary"_s, u"legendaryConfig/legendary/installed.json"_s, QString()},
              std::tuple{u"gog"_s, u"gog_store/installed.json"_s,
                         u"store_cache/gog_library.json"_s},
              std::tuple{u"nile"_s, u"nile_config/nile/installed.json"_s,
                         u"store_cache/nile_library.json"_s},
              std::tuple{u"sideload"_s, QString(), u"sideload_apps/library.json"_s}}) {
            const auto read = [&heroic](const QString& name) {
                return name.isEmpty() ? QByteArray() : readGames(heroic + name);
            };
            add(core::heroicGames(runner, read(installed), read(library)), u"Heroic"_s,
                u"heroic"_s);
        }
    }
    for (const QString& library :
         {home + u"/.local/share/bottles/library.yml"_s,
          home + u"/.var/app/com.usebottles.bottles/data/bottles/library.yml"_s}) {
        add(core::bottlesGames(readGames(library)), u"Bottles"_s, u"com.usebottles.bottles"_s);
    }
    return result;
}

QList<PaletteItem> gameRows() {
    QList<PaletteItem> result = steamGames() + launcherGames();
    for (const sources::InstalledEntry& app : sources::desktopEntries()) {
        const bool listed = std::ranges::count(result, app.entry.name, &PaletteItem::title) > 0;
        if (!app.entry.noDisplay && !listed &&
            app.entry.categories.contains(u"Game"_s, Qt::CaseInsensitive)) {
            result << item({}, app.entry.name, u"app:"_s + app.entry.icon,
                           {{.title = text("Play"), .icon = u"play"_s, .run = [id = app.id] {
                                 return launch::start(sources::appCommand(u"app:"_s + id));
                             }}});
        }
    }
    std::ranges::sort(result, [](const PaletteItem& a, const PaletteItem& b) {
        return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
    });
    if (result.isEmpty()) {
        result << item({}, text("No games were found."), u"icon:info"_s, {});
    }
    return result;
}

// The year.

QList<PaletteItem> yearRows(const ToolHost& host) {
    const int number = QDate::currentDate().year();
    const core::YearStore::Year year = yearStore().year(number);
    if (!preferences::yearCounts() && year.opened == 0) {
        return {item({},
                     text("Counting is off. Turn it on in Settings, General, to see your year."),
                     u"icon:info"_s, {})};
    }
    QStringList lines;
    QList<PaletteItem> result;
    const auto add = [&](const QString& title, const QString& subtitle, const QString& icon) {
        PaletteItem row = item({}, title, u"icon:"_s + icon, {});
        row.subtitle = subtitle;
        lines << (subtitle.isEmpty() ? title : u"%1 (%2)"_s.arg(title, subtitle));
        result << row;
    };
    int commands = 0;
    for (const core::YearStore::Used& used : year.used) {
        commands += used.count;
    }
    add(text("Daylayer opened %1 times").arg(year.opened), text("on %1 days").arg(year.days),
        u"star"_s);
    add(text("%1 commands and apps started").arg(commands), {}, u"play"_s);
    if (year.focusSessions > 0) {
        add(text("%1 hours of focus time").arg(year.focusMinutes / 60.0, 0, 'f', 1),
            text("in %1 sessions").arg(year.focusSessions), u"timer"_s);
    }
    for (const bool apps : {true, false}) {
        int place = 0;
        for (const core::YearStore::Used& used : year.used) {
            if (used.id.startsWith(u"app:") == apps && place < kYearRows) {
                ++place;
                add(u"%1. %2"_s.arg(place).arg(used.title),
                    (apps ? text("app, %1 times") : text("command, %1 times")).arg(used.count),
                    apps ? u"grid"_s : u"keyboard"_s);
            }
        }
    }
    const QString title = text("My %1 with Daylayer").arg(number);
    const QString all = title + u'\n' + lines.join(u'\n');
    for (PaletteItem& row : result) {
        const QString line = row.title;
        const QString detail = row.subtitle;
        row.actions = {
            sources::copyAction(text("Copy the summary"), all),
            {.title = text("Copy this line as a picture"),
             .icon = u"image"_s,
             .run =
                 [title, line, detail] {
                     QGuiApplication::clipboard()->setImage(yearSlide(title, line, detail));
                     return QString();
                 }},
            {.title = text("Copy it as a picture"),
             .icon = u"image"_s,
             .run =
                 [title, lines] {
                     QGuiApplication::clipboard()->setImage(yearPicture(title, lines));
                     return QString();
                 }},
            {.title = text("Save it as a picture"), .icon = u"camera"_s, .run = [title, lines] {
                 const QString path = outputPath({}, QStandardPaths::PicturesLocation, {},
                                                 u" "_s + title + u".png"_s);
                 return yearPicture(title, lines).save(path)
                            ? text("Saved %1").arg(path)
                            : text("Could not write %1.").arg(path);
             }}};
    }
    result << item({}, text("Forget all counts"), u"icon:trash"_s,
                   {{.title = text("Forget them"),
                     .icon = u"trash"_s,
                     .run =
                         [&host] {
                             const QString said = DesktopExtras::clearYear();
                             host.model->refresh();
                             return said;
                         },
                     .after = After::Confirm}});
    return result;
}

PaletteItem hyperCommand(bool on) {
    PaletteItem result = item(
        on ? u"system.hyper-on"_s : u"system.hyper-off"_s,
        on ? text("Use Caps Lock as the Hyper key") : text("Give Caps Lock its job back"),
        u"icon:keyboard"_s, {{.title = text("Run"), .icon = u"play"_s, .run = [on] {
                                  DesktopExtras extras;
                                  extras.setHyper(on);
                                  if (DesktopExtras::hyper() != on) {
                                      return text("GNOME did not change its keyboard options.");
                                  }
                                  launch::tellState(on ? text("Caps Lock is the Hyper key")
                                                       : text("Caps Lock is Caps Lock again"));
                                  return QString();
                              }}});
    result.keywords = {u"modifier capslock remap keyboard"_s};
    return result;
}

} // namespace

QVariantList DesktopExtras::emoji(const QString& word, int most) {
    static const QStringList lines = [] {
        QFile file(u":/daylayer/emoji.tsv"_s);
        return file.open(QIODevice::ReadOnly)
                   ? QString::fromUtf8(file.readAll()).split(u'\n', Qt::SkipEmptyParts)
                   : QStringList();
    }();
    return emojiFor(lines, word, most);
}

DesktopExtras::DesktopExtras(QObject* parent) : QObject(parent) {
    using namespace std::chrono_literals;
    m_later.setSingleShot(true);
    m_later.setInterval(1s); // QML's Settings writes after half a second.
    connect(&m_later, &QTimer::timeout, this, &DesktopExtras::settingsChanged);
}

bool DesktopExtras::hasHyper() {
    return qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(u"GNOME") &&
           !QStandardPaths::findExecutable(u"gsettings"_s).isEmpty();
}

QStringList DesktopExtras::barIcons() {
    return BarIcons::features();
}

bool DesktopExtras::hasTray() {
    return TrayIcon::isPossible();
}

bool DesktopExtras::animations() {
    if (!m_animations) {
        m_animations = platform::animationsEnabled();
        QDBusConnection::sessionBus().connect(
            u"org.freedesktop.portal.Desktop"_s, u"/org/freedesktop/portal/desktop"_s,
            u"org.freedesktop.portal.Settings"_s, u"SettingChanged"_s, this,
            SLOT(onPortalSetting(QString, QString, QDBusVariant)));
    }
    return *m_animations;
}

void DesktopExtras::onPortalSetting(const QString& group, const QString& key,
                                    const QDBusVariant& value) {
    if (group == u"org.gnome.desktop.interface" && key == u"enable-animations") {
        m_animations = value.variant().toBool();
        emit animationsChanged();
    }
}

bool DesktopExtras::hyper() {
    return hasHyper() && core::hasHyper(keyboardOptions().value_or(QStringList()));
}

void DesktopExtras::setHyper(bool on) {
    const std::optional<QStringList> options = keyboardOptions();
    if (!options || core::hasHyper(*options) == on) {
        emit hyperChanged();
        return;
    }
    QSettings settings;
    if (on) {
        settings.setValue(kOptionsBefore, *options);
    }
    const QStringList changed =
        on ? core::withHyper(*options)
           : core::withoutHyper(*options, settings.value(kOptionsBefore).toStringList());
    bool ok = false;
    const QString said = launch::output(
        {u"gsettings"_s, u"set"_s, kInputs, kOptions, core::writtenList(changed)}, ok);
    if (!ok) {
        qWarning().noquote() << said;
    }
    emit hyperChanged();
}

QString DesktopExtras::clearYear() {
    return yearStore().clear() ? tr("All counts are gone.")
                               : tr("The counts could not be deleted.");
}

void extras::countOpened() {
    if (preferences::yearCounts()) {
        yearStore().opened(QDate::currentDate());
    }
}

void extras::countUsed(const QString& id, const QString& title) {
    if (preferences::yearCounts()) {
        yearStore().used(id, title, QDate::currentDate());
    }
}

void extras::countFocus(int minutes) {
    if (preferences::yearCounts() && minutes > 0) {
        yearStore().focused(minutes, QDate::currentDate());
    }
}

QList<PaletteItem> extras::commands(const ToolHost& host) {
    const auto has = [](const QString& program) {
        return !QStandardPaths::findExecutable(program).isEmpty();
    };
    QList<PaletteItem> result;
    if (has(u"wpctl"_s) && has(u"pw-dump"_s)) {
        result << host.pageCommand(u"app-volume"_s, u"sound"_s,
                                   {u"mixer per app louder quieter mute audio"_s},
                                   {.title = text("Volume of apps"),
                                    .placeholder = text("Search apps that play sound"),
                                    .items = [&host](const QString&) { return volumeRows(host); }});
    }
    result << host.pageCommand(
        u"games"_s, u"play"_s, {u"steam lutris heroic bottles epic gog play library launcher"_s},
        {.title = text("Games"), .placeholder = text("Search games"), .items = [](const QString&) {
             return gameRows();
         }});
    result << host.pageCommand(u"year"_s, u"star"_s,
                               {u"wrapped statistics summary most used review"_s},
                               {.title = text("My year with Daylayer"),
                                .placeholder = text("Search"),
                                .items = [&host](const QString&) { return yearRows(host); }});
    if (DesktopExtras::hasHyper()) {
        result << hyperCommand(true) << hyperCommand(false);
    }
    return result;
}

namespace {

struct Darkness {
    bool dark = false;
    QDateTime until;
};

std::optional<Darkness> byClock(const QDateTime& now) {
    const QTime from = QTime::fromString(preferences::darkFrom(), u"H:mm"_s);
    const QTime until = QTime::fromString(preferences::darkUntil(), u"H:mm"_s);
    if (!from.isValid() || !until.isValid() || from == until) {
        return std::nullopt;
    }
    return Darkness{.dark = core::isDark(now.time(), from, until),
                    .until = core::nextChange(now, from, until)};
}

std::optional<core::Place> placeOf(const QString& typed) {
    QFile file(u"/usr/share/zoneinfo/zone.tab"_s);
    const QByteArray zones = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    if (!typed.trimmed().isEmpty()) {
        return core::placeFrom(typed, zones);
    }
    const QString zone = QString::fromLatin1(QTimeZone::systemTimeZoneId());
    return core::placeFrom(zone.section(u'/', -1).replace(u'_', u' '), zones);
}

std::optional<Darkness> bySun(const QDateTime& now) {
    const std::optional<core::Place> place = placeOf(preferences::darkPlace());
    if (!place) {
        return std::nullopt;
    }
    return Darkness{.dark = core::isSunDown(now, *place),
                    .until = core::nextSunChange(now, *place)};
}

} // namespace

QVariantList DesktopExtras::apps() {
    QList<PaletteItem> apps = sources::installedApps().apps;
    std::ranges::sort(apps, [](const PaletteItem& a, const PaletteItem& b) {
        return a.title.localeAwareCompare(b.title) < 0;
    });
    QVariantList result;
    for (const PaletteItem& app : std::as_const(apps)) {
        // Two entries of one name would be one line of the list.
        if (result.isEmpty() || result.constLast().toMap().value(u"value"_s) != app.title) {
            result << QVariantMap{
                {u"value"_s, app.title}, {u"label"_s, app.title}, {u"icon"_s, app.icon}};
        }
    }
    return result;
}

QString DesktopExtras::sunText(const QString& place) {
    const std::optional<core::Place> found = placeOf(place);
    if (!found) {
        return place.trimmed().isEmpty()
                   ? tr("Type a city or a place such as 52.5, 13.4.")
                   : tr("This city is not in the list. Type a bigger one nearby, or a place such "
                        "as 52.5, 13.4.");
    }
    const QDateTime start = QDate::currentDate().startOfDay();
    const QDateTime first = core::nextSunChange(start, *found);
    const QDateTime second = core::nextSunChange(first, *found);
    if (first.date() != start.date() || second.date() != start.date()) {
        return tr("The sun does not both rise and set there today.");
    }
    const bool rises = core::isSunDown(start, *found);
    const QLocale locale;
    return tr("Today sunrise is at %1 and sunset at %2.")
        .arg(locale.toString((rises ? first : second).time(), QLocale::ShortFormat),
             locale.toString((rises ? second : first).time(), QLocale::ShortFormat));
}

DarkSchedule::DarkSchedule() {
    m_next.setSingleShot(true);
    connect(&m_next, &QTimer::timeout, this, &DarkSchedule::check);
    QTimer::singleShot(0, this, &DarkSchedule::check);
}

void DarkSchedule::update() {
    const QString now =
        u"%1 %2 %3 %4 %5"_s.arg(preferences::darkSchedule())
            .arg(preferences::darkBySun())
            .arg(preferences::darkFrom(), preferences::darkUntil(), preferences::darkPlace());
    if (now != std::exchange(m_settings, now)) {
        m_last = -1; // Otherwise what the user chose meanwhile stays.
    }
    check();
}

void DarkSchedule::check() {
    m_next.stop();
    if (!preferences::darkSchedule()) {
        return;
    }
    const QDateTime now = QDateTime::currentDateTime();
    const std::optional<Darkness> darkness = preferences::darkBySun() ? bySun(now) : byClock(now);
    if (!darkness) {
        return;
    }
    const int dark = darkness->dark ? 1 : 0;
    if (dark != m_last &&
        (preferences::extensionOn(u"systemCommands"_s) || preferences::extensionOn(u"look"_s))) {
        const QString problem =
            launch::start({u"gsettings"_s, u"set"_s, u"org.gnome.desktop.interface"_s,
                           u"color-scheme"_s, dark == 1 ? u"prefer-dark"_s : u"default"_s});
        if (!problem.isEmpty()) {
            qWarning().noquote() << problem;
        }
        m_last = dark;
    }
    // Timers stand still while the computer sleeps, so it looks now and then.
    constexpr qint64 kMostWait = qint64{15} * 60 * 1000;
    const qint64 wait = now.msecsTo(darkness->until);
    m_next.start(static_cast<int>(std::clamp<qint64>(wait + 500, 1000, kMostWait)));
}

} // namespace daylayer::app
