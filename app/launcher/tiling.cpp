// SPDX-License-Identifier: GPL-3.0-or-later
#include "tiling.h"

#include "core/window/layout.h"
#include "core/window/tiling.h"
#include "launch.h"
#include "output_files.h"
#include "palette_model.h"
#include "platform/linux/portal.h"
#include "sources.h"
#include "window_tools.h"

#include <QColor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <chrono>
#include <iterator>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using After = PaletteAction::After;

const QString kNotifications = u"org.freedesktop.Notifications"_s;
constexpr auto kTile = 150ms;     // For a few windows that change together.
constexpr auto kRemember = 2s;    // After the last change of a window.
constexpr auto kAfterClose = 20s; // Windows close one after the other at logout.
constexpr auto kScreens = 1500ms; // For GNOME to move the windows after a screen changed.
constexpr auto kOffer = 5s;       // After login, for the desktop to be there.
constexpr int kMostPlaces = 9;    // With a digit.

// Extensions that also move windows.
QString nameOfOther(const QString& uuid) {
    static const QHash<QString, QString> known{
        {u"tiling-assistant@ubuntu.com"_s, u"Tiling Assistant"_s},
        {u"tiling-assistant@leleat-on-github"_s, u"Tiling Assistant"_s},
        {u"tilingshell@ferrarodomenico.com"_s, u"Tiling Shell"_s},
        {u"forge@jmmaranan.com"_s, u"Forge"_s},
        {u"paperwm@paperwm.github.com"_s, u"PaperWM"_s},
        {u"pop-shell@system76.com"_s, u"Pop Shell"_s}};
    return known.value(uuid);
}

QVariantMap mapOf(const QRectF& zone) {
    return {{u"x"_s, zone.x()},
            {u"y"_s, zone.y()},
            {u"width"_s, zone.width()},
            {u"height"_s, zone.height()}};
}

QRectF rectOf(const QVariantMap& map) {
    return {map.value(u"x"_s).toDouble(), map.value(u"y"_s).toDouble(),
            map.value(u"width"_s).toDouble(), map.value(u"height"_s).toDouble()};
}

QVariantList listOf(const std::optional<core::Zones>& zones) {
    QVariantList result;
    for (const QRectF& zone : zones.value_or(core::Zones())) {
        result.append(mapOf(zone));
    }
    return result;
}

core::Zones zonesOf(const QVariantList& list) {
    core::Zones result;
    for (const QVariant& zone : list) {
        result.append(rectOf(zone.toMap()));
    }
    return result;
}

// Windows of a workspace for the settings, and back.
QVariantList mapsOf(const QList<core::WorkspaceWindow>& windows) {
    const QList<sources::InstalledEntry> apps = sources::desktopEntries();
    QVariantList result;
    for (const core::WorkspaceWindow& window : windows) {
        const auto app = std::ranges::find(apps, window.app, &sources::InstalledEntry::id);
        QVariantMap map = mapOf(window.place);
        map.insert(u"app"_s, window.app);
        map.insert(u"name"_s, app == apps.end() ? window.app : app->entry.name);
        map.insert(u"icon"_s, app == apps.end() ? QString() : app->entry.icon);
        map.insert(u"argument"_s, window.argument);
        map.insert(u"screen"_s, window.screen);
        map.insert(u"maximized"_s, window.maximized);
        map.insert(u"desktop"_s, window.desktop);
        result.append(map);
    }
    return result;
}

QList<core::WorkspaceWindow> windowsOf(const QVariantList& maps) {
    QList<core::WorkspaceWindow> result;
    for (const QVariant& window : maps) {
        const QVariantMap map = window.toMap();
        result.append({.app = map.value(u"app"_s).toString(),
                       .argument = map.value(u"argument"_s).toString().trimmed(),
                       .screen = map.value(u"screen"_s).toString(),
                       .place = rectOf(map),
                       .maximized = map.value(u"maximized"_s).toBool(),
                       .desktop = map.value(u"desktop"_s).toInt()});
    }
    return result;
}

QVariantMap lengthOf(const core::Length& length) {
    return {{u"value"_s, length.value}, {u"percent"_s, length.percent}};
}

core::ZoneLine lineOf(const QVariantMap& map) {
    return {.vertical = map.value(u"vertical"_s).toBool(),
            .at = map.value(u"at"_s).toDouble(),
            .from = map.value(u"from"_s).toDouble(),
            .to = map.value(u"to"_s).toDouble()};
}

QJsonArray jsonOf(const core::Zones& zones) {
    QJsonArray result;
    for (const QRectF& zone : zones) {
        result.append(QJsonArray{zone.x(), zone.y(), zone.width(), zone.height()});
    }
    return result;
}

// Whether `line`, as the user typed it, is this app.
bool isApp(const QString& line, const sources::InstalledEntry& app) {
    const QString typed = line.trimmed();
    return typed.compare(app.entry.name, Qt::CaseInsensitive) == 0 ||
           typed.compare(app.id, Qt::CaseInsensitive) == 0 ||
           (typed + u".desktop"_s).compare(app.id, Qt::CaseInsensitive) == 0;
}

QStringList appIds(const QString& lines) {
    QStringList result;
    const QStringList all = lines.split(u'\n', Qt::SkipEmptyParts);
    if (all.isEmpty()) {
        return result;
    }
    for (const sources::InstalledEntry& app : sources::desktopEntries()) {
        if (std::ranges::any_of(all, [&app](const QString& line) { return isApp(line, app); })) {
            result.append(app.id);
        }
    }
    return result;
}

std::optional<core::Side> sideIn(const QString& what) {
    static const QHash<QString, core::Side> sides{{u"left"_s, core::Side::Left},
                                                  {u"right"_s, core::Side::Right},
                                                  {u"up"_s, core::Side::Up},
                                                  {u"down"_s, core::Side::Down}};
    const auto found = sides.constFind(what.section(u'-', 1));
    return found == sides.cend() ? std::nullopt : std::optional(*found);
}

// This login: the computer's start and the number of the session in it.
QString loginId() {
    QFile file(u"/proc/sys/kernel/random/boot_id"_s);
    const QString boot =
        file.open(QIODevice::ReadOnly) ? QString::fromLatin1(file.readAll()).trimmed() : QString();
    return boot + u'/' + qEnvironmentVariable("XDG_SESSION_ID");
}

QString dataFile(const QString& name) {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/daylayer/"_s +
           name;
}

// The extension put GNOME's own edge tiling aside and is not there to put it back, as when it
// was removed while GNOME Shell had crashed (ADR 0028).
void giveEdgesBack() {
    const QString marker = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) +
                           u"/daylayer/edge-tiling"_s;
    QFile file(marker);
    if (Companion::isRunning() || Companion::isTurnedOn() || !file.open(QIODevice::ReadOnly)) {
        return;
    }
    const bool set = file.readAll() == "set";
    const QStringList key{u"org.gnome.mutter"_s, u"edge-tiling"_s};
    bool ok = false;
    (void)launch::output(set ? QStringList{u"gsettings"_s, u"set"_s} + key + QStringList{u"true"_s}
                             : QStringList{u"gsettings"_s, u"reset"_s} + key,
                         ok);
    if (ok) {
        file.remove();
    }
}

bool canTile(const Companion::Window& window) {
    return window.here && !window.minimized && !window.maximized && !window.belongs &&
           !window.above && !window.everywhere;
}

struct Command {
    const char* what;
    const char* title;
    const char16_t* keywords;
};

const QList<Command>& table() {
    // NOLINTBEGIN(modernize-use-designated-initializers): a table.
    static const QList<Command> list{
        {"zone-left", "Move to the place on the left", u"zone layout move"},
        {"zone-right", "Move to the place on the right", u"zone layout move"},
        {"zone-up", "Move to the place above", u"zone layout move"},
        {"zone-down", "Move to the place below", u"zone layout move"},
        {"zone-next", "Next window in this place", u"zone layout cycle"},
        {"zone-previous", "Previous window in this place", u"zone layout cycle"},
        {"focus-left", "Go to the window on the left", u"focus switch direction"},
        {"focus-right", "Go to the window on the right", u"focus switch direction"},
        {"focus-up", "Go to the window above", u"focus switch direction"},
        {"focus-down", "Go to the window below", u"focus switch direction"},
        {"swap-left", "Swap with the window on the left", u"exchange direction"},
        {"swap-right", "Swap with the window on the right", u"exchange direction"},
        {"swap-up", "Swap with the window above", u"exchange direction"},
        {"swap-down", "Swap with the window below", u"exchange direction"},
        {"place-best", "Move to the best free place", u"zone empty largest"},
        {"place-left", "Move to the leftmost place", u"zone layout"},
        {"place-right", "Move to the rightmost place", u"zone layout"},
        {"join-left", "Stretch over the place on the left", u"zone join merge wider span"},
        {"join-right", "Stretch over the place on the right", u"zone join merge wider span"},
        {"join-up", "Stretch over the place above", u"zone join merge taller span"},
        {"join-down", "Stretch over the place below", u"zone join merge taller span"},
        {"layout-next", "Next layout on this screen", u"zone switch"},
        {"layout-previous", "Previous layout on this screen", u"zone switch"},
        {"new-layout", "New layout", u"zone editor create"},
        {"layout-picker", "Choose a layout and a place", u"zone snap picker grid"},
        {"draw-place", "Draw its place on a grid", u"free region cells drag size"},
        {"keyboard-mode", "Move windows with the keyboard", u"mode keys resize"},
        {"edit-layout", "Edit this screen's layout", u"zone editor places"},
        {"automatic", "Tile all windows, on or off", u"automatic tiling auto"},
    };
    // NOLINTEND(modernize-use-designated-initializers)
    return list;
}

// An Icon.qml name for one of those commands.
QString iconOf(const QString& what) {
    static const QHash<QString, QString> own{{u"place-best"_s, u"star"_s},
                                             {u"place-left"_s, u"place:0,0,0.33,1"_s},
                                             {u"place-right"_s, u"place:0.67,0,0.33,1"_s},
                                             {u"zone-next"_s, u"redo"_s},
                                             {u"zone-previous"_s, u"undo"_s},
                                             {u"layout-next"_s, u"redo"_s},
                                             {u"layout-previous"_s, u"undo"_s},
                                             {u"new-layout"_s, u"plus"_s},
                                             {u"edit-layout"_s, u"pen"_s},
                                             {u"draw-place"_s, u"select"_s},
                                             {u"keyboard-mode"_s, u"keyboard"_s},
                                             {u"last-session"_s, u"undo"_s},
                                             {u"focus-left"_s, u"back"_s},
                                             {u"focus-right"_s, u"chevron"_s},
                                             {u"focus-up"_s, u"forward"_s},
                                             {u"focus-down"_s, u"backward"_s},
                                             {u"zone-left"_s, u"place:0,0.25,0.45,0.5"_s},
                                             {u"zone-right"_s, u"place:0.55,0.25,0.45,0.5"_s},
                                             {u"zone-up"_s, u"place:0.25,0,0.5,0.45"_s},
                                             {u"zone-down"_s, u"place:0.25,0.55,0.5,0.45"_s},
                                             {u"join-left"_s, u"place:0,0.25,0.75,0.5"_s},
                                             {u"join-right"_s, u"place:0.25,0.25,0.75,0.5"_s},
                                             {u"join-up"_s, u"place:0.25,0,0.5,0.75"_s},
                                             {u"join-down"_s, u"place:0.25,0.25,0.5,0.75"_s}};
    return own.value(what, what.startsWith(u"swap-") ? u"swap"_s : u"grid"_s);
}

// The keys of the keyboard mode, and the one row that explains each group.
QJsonArray modeKeys() {
    struct Key {
        const char* key;
        const char* id;
        const char* shown;
        const char* text;
    };
    // NOLINTBEGIN(modernize-use-designated-initializers): a table.
    static const QList<Key> keys{
        {"Left", "zone-left", "Arrows", "To the next place"},
        {"Right", "zone-right", "Arrows", ""},
        {"Up", "zone-up", "Arrows", ""},
        {"Down", "zone-down", "Arrows", ""},
        {"h", "focus-left", "H J K L", "To another window"},
        {"j", "focus-down", "H J K L", ""},
        {"k", "focus-up", "H J K L", ""},
        {"l", "focus-right", "H J K L", ""},
        {"Shift+h", "swap-left", "Shift+H J K L", "Swap two windows"},
        {"Shift+j", "swap-down", "Shift+H J K L", ""},
        {"Shift+k", "swap-up", "Shift+H J K L", ""},
        {"Shift+l", "swap-right", "Shift+H J K L", ""},
        {"plus", "larger", "+  −", "Larger, smaller"},
        {"equal", "larger", "+  −", ""},
        {"minus", "smaller", "+  −", ""},
        {"m", "maximize", "M", "Maximise or restore"},
        {"c", "move-center", "C", "Centre"},
        {"BackSpace", "restore", "Backspace", "Back to the size before"},
    };
    // NOLINTEND(modernize-use-designated-initializers)
    QJsonArray result;
    for (int i = 1; i <= kMostPlaces; ++i) {
        result.append(QJsonObject{{u"key"_s, QString::number(i)},
                                  {u"id"_s, u"zone-%1"_s.arg(i)},
                                  {u"shown"_s, u"1 – 9"_s},
                                  {u"text"_s, sources::tr("To that place")}});
    }
    for (const Key& key : keys) {
        result.append(
            QJsonObject{{u"key"_s, QString::fromLatin1(key.key)},
                        {u"id"_s, QString::fromLatin1(key.id)},
                        {u"shown"_s, QString::fromUtf8(key.shown)},
                        {u"text"_s, *key.text == '\0' ? QString() : sources::tr(key.text)}});
    }
    result.append(QJsonObject{{u"key"_s, u"Escape"_s},
                              {u"id"_s, QString()},
                              {u"shown"_s, u"Esc"_s},
                              {u"text"_s, sources::tr("Done")}});
    return result;
}

} // namespace

Tiling::Tiling(QQmlEngine& engine, ToolHost host, WindowTools& tools)
    : m_engine(engine), m_host(std::move(host)), m_tools(tools),
      m_preferences(engine.singletonInstance<QObject*>("Daylayer", "Preferences")) {
    if (m_preferences != nullptr) {
        for (const char* signal :
             {SIGNAL(windowsSnapEdgesChanged()),    SIGNAL(windowsSnapCtrlChanged()),
              SIGNAL(windowsSnapBarChanged()),      SIGNAL(windowsFillChanged()),
              SIGNAL(windowsNeighboursChanged()),   SIGNAL(windowsBorderChanged()),
              SIGNAL(windowsAutomaticChanged()),    SIGNAL(windowsReturnChanged()),
              SIGNAL(windowsSessionChanged()),      SIGNAL(windowsLeftAloneChanged()),
              SIGNAL(windowsRulesChanged()),        SIGNAL(windowsGapChanged()),
              SIGNAL(windowsGapEdgesChanged()),     SIGNAL(windowsEnabledChanged()),
              SIGNAL(windowsSnapSidesChanged()),    SIGNAL(windowsNearChanged()),
              SIGNAL(windowsHoldKeyChanged()),      SIGNAL(windowsTitleMenuChanged()),
              SIGNAL(windowsTopBarChanged()),       SIGNAL(windowsArrowsChanged()),
              SIGNAL(windowsPerDesktopChanged()),   SIGNAL(windowsBorderWidthChanged()),
              SIGNAL(windowsBorderRadiusChanged()), SIGNAL(windowsBorderColorChanged()),
              SIGNAL(windowsScreenGapChanged())}) {
            connect(m_preferences, signal, this, SLOT(push()));
        }
    }
    if (const QObject* tokens = engine.singletonInstance<QObject*>("Daylayer", "Tokens")) {
        connect(tokens, SIGNAL(colorsChanged()), this, SLOT(push()), Qt::QueuedConnection);
    }
    connect(&m_tools, &WindowTools::changed, this, &Tiling::push);
    connect(&m_tools, &WindowTools::commandWanted, this,
            [this](const QString& old, const core::WindowBook::Command& start) {
                want({{u"kind"_s, u"command"_s},
                      {u"old"_s, old},
                      {u"name"_s, start.name},
                      {u"place"_s, start.place}});
            });
    connect(&m_tools, &WindowTools::workspaceWanted, this,
            [this](const QString& old, const core::Workspace& start) {
                want({{u"kind"_s, u"layout"_s},
                      {u"old"_s, old},
                      {u"name"_s, start.name},
                      {u"others"_s, start.others},
                      {u"windows"_s, mapsOf(core::windowsFor(start, screenKeys()))}});
            });
    connect(m_host.model, &PaletteModel::shortcutsChanged, this, &Tiling::changed);
    const Companion& companion = *m_host.companion;
    connect(&companion, &Companion::came, this, &Tiling::push);
    connect(&companion, &Companion::windowEvent, this, &Tiling::onWindowEvent);
    connect(&companion, &Companion::modeKey, this, [this](const QString& id) { (void)run(id); });
    connect(&companion, &Companion::layoutPicked, this,
            [this](const QString& connector, const QString& layout) {
                const auto screen = std::ranges::find(std::as_const(m_screens), connector,
                                                      &Companion::Screen::name);
                if (screen != m_screens.cend()) {
                    (void)useLayout(screen->key, layout);
                }
            });
    connect(&companion, &Companion::layoutPickedOn, this,
            [this](const QString& connector, int desktop, const QString& layout) {
                const auto screen = std::ranges::find(std::as_const(m_screens), connector,
                                                      &Companion::Screen::name);
                constexpr int kMostDesktops = 36; // As GNOME has them.
                if (screen != m_screens.cend() && desktop >= 0 && desktop < kMostDesktops) {
                    (void)m_tools.changeBook([&](core::WindowBook& book) {
                        book.deskLayouts[screen->key].insert(desktop, layout);
                    });
                }
            });
    connect(&companion, &Companion::screensChanged, this, [this] {
        QTimer::singleShot(kScreens, this, [this] {
            push();
            remember();
        });
    });
    m_tile.setSingleShot(true);
    m_tile.setInterval(kTile);
    connect(&m_tile, &QTimer::timeout, this, &Tiling::tileAll);
    m_remember.setSingleShot(true);
    connect(&m_remember, &QTimer::timeout, this, &Tiling::remember);
    // Read before this session writes its own.
    if (QSettings().value(u"windows/login"_s).toString() != loginId()) {
        QFile file(dataFile(u"session.json"_s));
        if (on("windowsSession") && file.open(QIODevice::ReadOnly)) {
            m_session = file.readAll();
        }
        QSettings().setValue(u"windows/login"_s, loginId());
        QTimer::singleShot(kOffer, this, &Tiling::offerSession);
    }
    QTimer::singleShot(0, this, [this] {
        giveEdgesBack();
        push();
    });
}

// The settings as they are now: QML writes them to the file a little later.
QVariant Tiling::setting(const char* name) const {
    return m_preferences == nullptr ? QVariant() : m_preferences->property(name);
}

// What the settings page and the editor show.

int Tiling::screenGap() const {
    const int own = setting("windowsScreenGap").toInt();
    if (own >= 0) {
        return own;
    }
    return on("windowsGapEdges") ? gap() : 0;
}

QString Tiling::missing() const {
    if (!Companion::isRunning()) {
        return tr("Daylayer needs its GNOME extension to move windows. It can still open your "
                  "apps.");
    }
    return m_old ? Companion::oldExtension() : QString();
}

QList<core::ZoneLayout> Tiling::allLayouts() const {
    return m_tools.book().layouts + core::zoneTemplates();
}

core::ZoneLayout Tiling::layoutOf(const Companion::Screen& screen) const {
    return layoutOf(screen, m_desktop);
}

core::ZoneLayout Tiling::layoutOf(const Companion::Screen& screen, int desktop) const {
    const QList<core::ZoneLayout> all = allLayouts();
    const auto chosen = std::ranges::find(
        all, core::layoutFor(m_tools.book(), screen.key, desktop, on("windowsPerDesktop")),
        &core::ZoneLayout::id);
    if (chosen != all.end()) {
        return *chosen;
    }
    core::ZoneLayout halves = core::zoneTemplates().constFirst();
    if (screen.area.height() > screen.area.width()) {
        halves.zones = core::turned(halves.zones);
    }
    return halves;
}

QList<QRect> Tiling::placesOf(const Companion::Screen& screen) const {
    QList<QRect> result;
    for (const QRectF& zone : layoutOf(screen).zones) {
        result.append(core::zoneFrame(zone, screen.area, gap(), screenGap()));
    }
    return result;
}

QVariantList Tiling::layouts() const {
    QVariantList result;
    const qsizetype own = m_tools.book().layouts.size();
    const QList<core::ZoneLayout> all = allLayouts();
    for (qsizetype i = 0; i < all.size(); ++i) {
        result.append(QVariantMap{{u"id"_s, all.at(i).id},
                                  {u"name"_s, all.at(i).name},
                                  {u"own"_s, i < own},
                                  {u"zones"_s, listOf(all.at(i).zones)}});
    }
    return result;
}

QVariantList Tiling::screens() const {
    QVariantList result;
    for (const Companion::Screen& screen : m_screens) {
        result.append(QVariantMap{{u"key"_s, screen.key},
                                  {u"name"_s, screen.model.isEmpty()
                                                  ? screen.name
                                                  : tr("%1 (%2)").arg(screen.model, screen.name)},
                                  {u"width"_s, screen.area.width()},
                                  {u"height"_s, screen.area.height()},
                                  {u"layout"_s, layoutOf(screen).id}});
    }
    return result;
}

QVariantList Tiling::workspaces() const {
    QStringList monitors;
    for (const Companion::Screen& screen : m_screens) {
        monitors.append(screen.key);
    }
    QVariantList result;
    for (const core::Workspace& workspace : m_tools.book().workspaces) {
        const QString id = u"window.layout:"_s + workspace.name;
        result.append(QVariantMap{{u"name"_s, workspace.name},
                                  {u"id"_s, id},
                                  {u"keys"_s, m_host.store->keysOf(id)},
                                  {u"others"_s, workspace.others},
                                  {u"windows"_s, mapsOf(core::windowsFor(workspace, monitors))}});
    }
    return result;
}

bool Tiling::defaultKeys() const {
    return m_tools.hasDefaultKeys();
}

void Tiling::look() {
    launch::run({.command = {u"gnome-extensions"_s, u"list"_s, u"--active"_s},
                 .input = {},
                 .directory = {}},
                this, [this](const QString& text, bool ok) {
                    QString found;
                    for (const QString& line : text.split(u'\n')) {
                        const QString uuid = line.trimmed();
                        if (ok && found.isEmpty() && !nameOfOther(uuid).isEmpty()) {
                            found = nameOfOther(uuid);
                            m_otherId = uuid;
                        }
                    }
                    if (std::exchange(m_other, found) != found) {
                        emit otherChanged();
                    }
                });
    push();
}

void Tiling::turnOffOther() {
    m_host.companion->turnOff(m_otherId, [this](bool done) {
        if (!done) {
            openExtensions();
        }
        QTimer::singleShot(1s, this, &Tiling::look); // GNOME takes a moment.
    });
}

void Tiling::openExtensions() {
    if (!launch::start({u"gnome-extensions-app"_s}).isEmpty()) {
        launch::notify(
            tr("Turn off “%1” yourself").arg(m_other),
            tr("Daylayer could not turn it off. On Ubuntu, Tiling Assistant is "
               "“Enhanced Tiling” in Settings, Ubuntu Desktop. GNOME's Extensions app has all "
               "others; it is not installed here."));
    }
}

QString Tiling::setDefaultKeys(bool on) {
    const QString message = m_tools.setDefaultKeys(on);
    emit changed();
    return message;
}

QStringList Tiling::presets() {
    return WindowTools::presetNames();
}

QString Tiling::setPreset(int preset) {
    const QString message = m_tools.setPreset(preset);
    emit changed();
    return message;
}

QString Tiling::resetKeys() {
    const QString message = m_tools.resetKeys();
    emit changed();
    return message;
}

QString Tiling::useLayout(const QString& screen, const QString& layout) {
    // Chosen in the settings it is for all desktops of the screen.
    if (m_tools.book().screenLayouts.value(screen) == layout &&
        !m_tools.book().deskLayouts.contains(screen)) {
        return {};
    }
    return m_tools.changeBook([&](core::WindowBook& book) {
        book.screenLayouts.insert(screen, layout);
        book.deskLayouts.remove(screen);
    });
}

QString Tiling::deleteLayout(const QString& id) {
    return m_tools.changeBook([&id](core::WindowBook& book) {
        book.layouts.removeIf([&id](const core::ZoneLayout& layout) { return layout.id == id; });
        book.screenLayouts.removeIf(
            [&id](const QHash<QString, QString>::iterator& entry) { return entry.value() == id; });
        for (QMap<int, QString>& desks : book.deskLayouts) {
            desks.removeIf(
                [&id](const QMap<int, QString>::iterator& entry) { return entry.value() == id; });
        }
    });
}

QString Tiling::openWorkspace(const QString& name) {
    return m_tools.openWorkspace(name);
}

QString Tiling::deleteWorkspace(const QString& name) {
    return m_tools.deleteWorkspace(name);
}

QString Tiling::changeWorkspace(const QString& name, const QVariantList& windows,
                                const QString& others) {
    const QList<core::WorkspaceWindow> list = windowsOf(windows);
    const QStringList monitors = screenKeys();
    return m_tools.changeBook([&](core::WindowBook& book) {
        const auto found = std::ranges::find(book.workspaces, name, &core::Workspace::name);
        if (found == book.workspaces.end()) {
            return;
        }
        found->others = others;
        // The ones that windowsFor() showed.
        const auto variant =
            std::ranges::find(found->variants, monitors, &core::Workspace::Variant::monitors);
        if (found->monitors != monitors && variant != found->variants.end()) {
            variant->windows = list;
        } else {
            found->windows = list;
        }
    });
}

QString Tiling::saveWorkspace(const QString& old, const QString& name, const QVariantList& windows,
                              const QString& others) {
    if (windows.isEmpty()) {
        return tr("Add an app first.");
    }
    if (old.isEmpty()) {
        return m_tools.addWorkspace({.name = name,
                                     .others = others,
                                     .windows = windowsOf(windows),
                                     .monitors = screenKeys(),
                                     .variants = {}});
    }
    const QString problem = m_tools.renameWorkspace(old, name);
    return problem.isEmpty() ? changeWorkspace(name.simplified(), windows, others) : problem;
}

QStringList Tiling::screenKeys() const {
    QStringList keys;
    for (const Companion::Screen& screen : m_screens) {
        keys.append(screen.key);
    }
    keys.sort();
    return keys;
}

// The user's own commands, and the dialogs that make them.

QVariantList Tiling::ownCommands() const {
    QVariantList result;
    for (const core::WindowBook::Command& command : m_tools.book().commands) {
        const QString id = u"window.own:"_s + command.name;
        result.append(QVariantMap{{u"name"_s, command.name},
                                  {u"place"_s, command.place},
                                  {u"id"_s, id},
                                  {u"keys"_s, m_host.store->keysOf(id)}});
    }
    return result;
}

QString Tiling::saveCommand(const QString& old, const QString& name, const QString& place) {
    return m_tools.saveCommand(old, {.name = name, .place = place});
}

QString Tiling::deleteCommand(const QString& name) {
    return m_tools.deleteCommand(name);
}

QVariantMap Tiling::placeValues(const QString& place) {
    const auto parsed = core::parsePlace(place);
    if (!parsed) {
        return {};
    }
    return {{u"width"_s, parsed->width ? lengthOf(*parsed->width) : QVariantMap()},
            {u"height"_s, parsed->height ? lengthOf(*parsed->height) : QVariantMap()},
            {u"anchor"_s, parsed->anchor},
            {u"x"_s, lengthOf(parsed->x)},
            {u"y"_s, lengthOf(parsed->y)},
            {u"screen"_s, parsed->screen}};
}

QVariantMap Tiling::placed(const QString& place, int width, int height) {
    const auto parsed = core::parsePlace(place);
    const QRect area(0, 0, std::max(width, 1), std::max(height, 1));
    // A window of the usual size in the middle.
    const QRect window(area.width() / 4, area.height() / 4, area.width() / 2, area.height() / 2);
    return parsed ? mapOf(core::partOf(core::placedFrame(*parsed, window, area), area))
                  : QVariantMap();
}

QVariantList Tiling::apps() {
    QVariantList result;
    for (const sources::InstalledEntry& app : sources::desktopEntries()) {
        if (!app.entry.noDisplay) {
            result.append(QVariantMap{{u"value"_s, app.id},
                                      {u"label"_s, app.entry.name},
                                      {u"icon"_s, QString(u"app:"_s + app.entry.icon)}});
        }
    }
    std::ranges::sort(result, [](const QVariant& a, const QVariant& b) {
        return a.toMap()
                   .value(u"label"_s)
                   .toString()
                   .localeAwareCompare(b.toMap().value(u"label"_s).toString()) < 0;
    });
    return result;
}

void Tiling::readOpenWindows() {
    const QString problem = withWindows([this](const Windows& windows, const Screens& screens) {
        emit openWindowsRead(mapsOf(WindowTools::openWindows(windows, screens, false)));
    });
    if (!problem.isEmpty()) {
        emit openWindowsRead({});
    }
}

void Tiling::want(const QVariantMap& dialog) {
    m_wanted.clear();
    emit wantedChanged(); // One that is open starts anew.
    if (!dialog.isEmpty()) {
        m_wanted = dialog;
        emit wantedChanged();
        emit settingsWanted(u"windows"_s);
    }
}

// The layout editor.

void Tiling::editLayout(const QString& id, bool asNew) {
    delete m_editor;
    QVariantMap start;
    for (const QVariant& layout : layouts()) {
        if (layout.toMap().value(u"id"_s) == id || start.isEmpty()) {
            start = layout.toMap();
        }
    }
    QQmlComponent component(&m_engine, "Daylayer", "LayoutEditor");
    QObject* object = component.createWithInitialProperties(
        {{u"backend"_s, QVariant::fromValue(this)},
         {u"start"_s, start},
         {u"asNew"_s, asNew || !start.value(u"own"_s).toBool()}});
    m_editor = qobject_cast<QQuickWindow*>(object);
    if (m_editor.isNull()) {
        qWarning().noquote() << "Could not load the layout editor:" << component.errorString();
        delete object;
        return;
    }
    // It may ask to keep the changes first, so not at closing().
    connect(m_editor, &QWindow::visibleChanged, m_editor, [editor = m_editor](bool visible) {
        if (!visible) {
            editor->deleteLater();
        }
    });
    m_editor->show();
    m_editor->requestActivate();
}

QVariantList Tiling::split(const QVariantList& zones, int index, bool sideBySide) {
    return listOf(core::split(zonesOf(zones), index, sideBySide));
}

QVariantList Tiling::merge(const QVariantList& zones, const QVariantList& indexes) {
    QList<int> list;
    for (const QVariant& index : indexes) {
        list.append(index.toInt());
    }
    return listOf(core::merged(zonesOf(zones), list));
}

QVariantList Tiling::lines(const QVariantList& zones) {
    QVariantList result;
    for (const core::ZoneLine& line : core::linesOf(zonesOf(zones))) {
        result.append(QVariantMap{{u"vertical"_s, line.vertical},
                                  {u"at"_s, line.at},
                                  {u"from"_s, line.from},
                                  {u"to"_s, line.to}});
    }
    return result;
}

QVariantList Tiling::moveLine(const QVariantList& zones, const QVariantMap& line, qreal to,
                              bool snap) {
    return listOf(core::withLineAt(zonesOf(zones), lineOf(line), to, snap));
}

QVariantList Tiling::deleteLine(const QVariantList& zones, const QVariantMap& line) {
    return listOf(core::withoutLine(zonesOf(zones), lineOf(line)));
}

QString Tiling::saveLayout(const QString& id, const QString& name, const QVariantList& zones,
                           const QString& screen) {
    const core::ZoneLayout layout{.id = id.isEmpty() ? QUuid::createUuid().toString(QUuid::Id128)
                                                     : id,
                                  .name = name.simplified(),
                                  .zones = zonesOf(zones)};
    if (layout.name.isEmpty()) {
        return tr("Type a name.");
    }
    if (!core::usable(layout.zones)) {
        return tr("A place is too small, or there are too many.");
    }
    return m_tools.changeBook([&](core::WindowBook& book) {
        const auto found = std::ranges::find(book.layouts, layout.id, &core::ZoneLayout::id);
        if (found == book.layouts.end()) {
            book.layouts.append(layout);
        } else {
            *found = layout;
        }
        if (!screen.isEmpty()) {
            book.screenLayouts.insert(screen, layout.id);
            book.deskLayouts.remove(screen);
        }
    });
}

QVariantMap Tiling::exportLayouts() const {
    const QString path = outputPath({}, QStandardPaths::DownloadLocation, {}, u" layouts.json"_s);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) ||
        file.write(core::layoutsToJson(m_tools.book().layouts)) < 0 || !file.commit()) {
        return {{u"error"_s, tr("Could not write %1.").arg(path)}};
    }
    return {{u"path"_s, path}};
}

void Tiling::importLayouts() {
    platform::chooseFile(this, tr("Choose a file with layouts"), false, [this](const QUrl& url) {
        constexpr qint64 kMostBytes = qint64{256} * 1024;
        QFile file(url.toLocalFile());
        if (!file.open(QIODevice::ReadOnly)) {
            emit imported(tr("Could not read the file."));
        } else {
            addLayouts(file.read(kMostBytes));
        }
    });
}

void Tiling::addLayouts(const QByteArray& json) {
    QList<core::ZoneLayout> added = core::layoutsFromJson(json);
    if (added.isEmpty()) {
        emit imported(tr("There are no layouts from Daylayer in this file."));
        return;
    }
    for (core::ZoneLayout& layout : added) {
        layout.id = QUuid::createUuid().toString(QUuid::Id128);
    }
    const QString problem =
        m_tools.changeBook([&added](core::WindowBook& book) { book.layouts += added; });
    emit imported(problem.isEmpty() ? tr("Layouts added: %1").arg(added.size()) : problem);
}

void Tiling::tryLayout(const QString& screen, const QString& name, const QVariantList& zones) {
    const auto found = std::ranges::find(std::as_const(m_screens), screen, &Companion::Screen::key);
    m_host.companion->show(u"layout"_s,
                           {{u"connector"_s, found == m_screens.cend() ? QString() : found->name},
                            {u"name"_s, name},
                            {u"zones"_s, jsonOf(zonesOf(zones))}},
                           [](bool shown) {
                               if (!shown) {
                                   launch::notify(tr("Not shown"), Companion::isRunning()
                                                                       ? Companion::oldExtension()
                                                                       : Companion::act(0, {}));
                               }
                           });
}

// What the companion gets.

QJsonObject companionColors(QQmlEngine& engine) {
    QJsonObject colors;
    const QObject* tokens = engine.singletonInstance<QObject*>("Daylayer", "Tokens");
    if (tokens == nullptr) {
        return colors;
    }
    for (const auto& [name, token] :
         {std::pair{u"accent"_s, "accentFill"}, std::pair{u"onAccent"_s, "onAccent"},
          std::pair{u"surface"_s, "surface"}, std::pair{u"canvas"_s, "canvas"},
          std::pair{u"selected"_s, "selected"}, std::pair{u"text"_s, "text"},
          std::pair{u"muted"_s, "muted"}, std::pair{u"border"_s, "border"}}) {
        colors.insert(name, tokens->property(token).value<QColor>().name());
    }
    return colors;
}

QJsonObject Tiling::config() const {
    if (!on("windowsEnabled")) {
        return {};
    }
    QJsonArray layouts;
    for (const core::ZoneLayout& layout : allLayouts()) {
        layouts.append(QJsonObject{
            {u"id"_s, layout.id}, {u"name"_s, layout.name}, {u"zones"_s, jsonOf(layout.zones)}});
    }
    QJsonObject screens;
    QJsonObject desks;
    for (const Companion::Screen& screen : m_screens) {
        const core::WindowBook& book = m_tools.book();
        screens.insert(screen.name, layoutOf(screen, -1).id); // Without the desktop's own.
        QJsonObject one;
        const QMap<int, QString> chosenHere = book.deskLayouts.value(screen.key);
        for (auto desk = chosenHere.cbegin(); desk != chosenHere.cend(); ++desk) {
            one.insert(QString::number(desk.key()), desk.value());
        }
        desks.insert(screen.name, one);
    }
    const bool snaps = on("windowsSnapEdges") || on("windowsSnapCtrl");
    return {{u"edges"_s, on("windowsSnapEdges")},
            {u"ctrl"_s, on("windowsSnapCtrl")},
            {u"bar"_s, snaps && on("windowsSnapBar")},
            {u"sides"_s, snaps && on("windowsSnapSides")},
            {u"near"_s, setting("windowsNear").toInt()},
            {u"holdKey"_s, text("windowsHoldKey")},
            {u"menu"_s, on("windowsTitleMenu")},
            {u"button"_s, on("windowsTopBar")},
            {u"arrows"_s, on("windowsArrows")},
            {u"automatic"_s, on("windowsAutomatic")},
            {u"perDesktop"_s, on("windowsPerDesktop")},
            {u"desks"_s, desks},
            {u"borderWidth"_s, setting("windowsBorderWidth").toInt()},
            {u"borderRadius"_s, setting("windowsBorderRadius").toInt()},
            {u"borderColor"_s, text("windowsBorderColor")},
            {u"fill"_s, snaps && on("windowsFill")},
            {u"neighbours"_s, on("windowsNeighbours")},
            {u"border"_s, on("windowsBorder")},
            {u"events"_s, on("windowsAutomatic") || on("windowsReturn") || on("windowsSession") ||
                              !core::appRules(text("windowsRules")).isEmpty()},
            {u"gap"_s, gap()},
            {u"gapAtEdges"_s, screenGap() > 0}, // For an extension from before 2026-12-28.
            {u"edgeGap"_s, screenGap()},
            {u"leftAlone"_s, QJsonArray::fromStringList(appIds(text("windowsLeftAlone")))},
            {u"layouts"_s, layouts},
            {u"screens"_s, screens},
            {u"colors"_s, companionColors(m_engine)},
            {u"texts"_s, QJsonObject{{u"fill"_s, tr("What goes here?")},
                                     {u"none"_s, tr("No other windows on this desktop.")},
                                     {u"keys"_s, tr("Move windows with the keyboard")},
                                     {u"best"_s, tr("Best free place")},
                                     {u"leftmost"_s, tr("Leftmost place")},
                                     {u"rightmost"_s, tr("Rightmost place")},
                                     {u"layouts"_s, tr("Window layouts")},
                                     {u"screen"_s, tr("Screen")},
                                     {u"automatic"_s, tr("Tile windows automatically")},
                                     {u"newLayout"_s, tr("New layout…")},
                                     {u"editLayouts"_s, tr("Edit this layout…")}}},
            {u"keys"_s, modeKeys()}};
}

void Tiling::push() {
    if (!Companion::isRunning()) {
        emit changed();
        return;
    }
    m_host.companion->survey([this](const Windows&, const Screens& screens) {
        noteScreens(screens);
        m_host.companion->setTiling(config(), [this](bool known) {
            m_old = !known;
            emit changed();
        });
        if (on("windowsAutomatic")) {
            m_tile.start();
        }
        if (on("windowsReturn") || on("windowsSession")) {
            m_remember.start(kRemember);
        }
    });
}

// Commands.

QList<PaletteItem> Tiling::commands() {
    QList<PaletteItem> result;
    const auto add = [&](const QString& what, const QString& title, const QString& keywords) {
        PaletteItem command = sources::item(u"window."_s + what, title, u"icon:"_s + iconOf(what),
                                            {{.title = tr("Run"),
                                              .icon = u"play"_s,
                                              .run = [this, what] { return run(what); },
                                              .after = After::Hide}});
        command.kind = tr("Window");
        command.keywords = (keywords + u" window"_s).split(u' ');
        result.append(command);
    };
    for (const Command& command : table()) {
        add(QString::fromLatin1(command.what), sources::tr(command.title),
            QString::fromUtf16(command.keywords));
    }
    for (int i = 1; i <= kMostPlaces; ++i) {
        add(u"zone-%1"_s.arg(i), tr("Move to place %1").arg(i), u"zone layout number"_s);
    }
    if (m_session) {
        add(u"last-session"_s, tr("Open the windows from before the last login"),
            u"restore session logout"_s);
    }
    result.append(
        m_host.pageCommand(u"workspaces"_s, u"layers"_s, {u"window workspace open list"_s},
                           {.title = tr("Sets of apps"),
                            .placeholder = tr("Open the apps you use together"),
                            .items = [this](const QString&) { return m_tools.workspaceRows(); }}));
    return result;
}

void Tiling::noteScreens(const Screens& screens) {
    m_screens = screens;
    m_desktop = screens.value(0).desktop;
}

QString Tiling::withWindows(const Seen& seen) {
    if (!Companion::isRunning()) {
        return Companion::act(0, {}); // Says what is missing.
    }
    m_host.companion->survey([this, seen](const Windows& windows, const Screens& screens) {
        if (screens.isEmpty()) {
            launch::notify(tr("Not moved"), Companion::oldExtension());
        } else if (!windows.isEmpty()) {
            noteScreens(screens);
            seen(windows, screens);
        }
    });
    return {};
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one command after the other.
QString Tiling::run(const QString& what) {
    if (what == u"layout-picker" || what == u"keyboard-mode") {
        showOrSay(what == u"keyboard-mode" ? u"keys"_s : u"picker"_s);
        return {};
    }
    if (what == u"draw-place") {
        constexpr int kColumns = 12;
        constexpr int kRows = 8;
        showOrSay(u"grid"_s,
                  {{u"columns"_s, kColumns},
                   {u"rows"_s, kRows},
                   {u"title"_s, tr("Draw the window's place")},
                   {u"hint"_s,
                    tr("Drag over the cells. Or arrows, Shift+arrows for the size, and Enter.")}});
        return {};
    }
    if (what == u"automatic") {
        if (m_preferences != nullptr) {
            m_preferences->setProperty("windowsAutomatic", !on("windowsAutomatic"));
            launch::tellState(on("windowsAutomatic") ? tr("Automatic tiling is on")
                                                     : tr("Automatic tiling is off"));
        }
        return {};
    }
    if (what == u"last-session") {
        return openSession();
    }
    if (what == u"edit-layout" || what == u"new-layout") {
        if (!Companion::isRunning()) {
            return Companion::act(0, {}); // Says what is missing.
        }
        // Also with no window open, as from the button in the top bar.
        m_host.companion->survey([this, what](const Windows& windows, const Screens& screens) {
            noteScreens(screens);
            const Companion::Screen screen = screens.value(windows.value(0).screen);
            editLayout(layoutOf(screen).id, what == u"new-layout");
        });
        return {};
    }
    if (what == u"zone-next" || what == u"zone-previous") {
        cycleInZone(what == u"zone-next" ? 1 : -1);
        return {};
    }
    if (what.startsWith(u"place-")) {
        return m_host.companion->doOrSay(what);
    }
    if (what == u"layout-next" || what == u"layout-previous") {
        return changeLayout(what == u"layout-next" ? 1 : -1);
    }
    if (const std::optional<core::Side> side = sideIn(what)) {
        if (what.startsWith(u"join-")) {
            joinPlace(*side);
            return {};
        }
        if (what.startsWith(u"zone-")) {
            toZone(*side);
            return {};
        }
        if (what.startsWith(u"focus-") || what.startsWith(u"swap-")) {
            focusOrSwap(*side, what.startsWith(u"swap-"));
            return {};
        }
    }
    if (what.startsWith(u"zone-")) {
        toPlace(what.section(u'-', 1).toInt());
        return {};
    }
    return m_host.companion->arrange(0, what); // A key of the keyboard mode.
}

void Tiling::showOrSay(const QString& what, const QJsonObject& details) const {
    m_host.companion->show(what, details, [](bool shown) {
        if (!Companion::isRunning()) {
            launch::notify(tr("Not shown"), Companion::act(0, {}));
        } else if (!shown) {
            launch::notify(tr("Not shown"),
                           tr("There is no window here that can be moved. If there is one, log out "
                              "and in once, so that GNOME loads the new Daylayer extension."));
        }
    });
}

void Tiling::toZone(core::Side side) {
    (void)withWindows([this, side](const Windows& windows, const Screens& screens) {
        QList<QRect> places; // Of all screens: the next place may be on another one.
        for (const Companion::Screen& screen : screens) {
            places += placesOf(screen);
        }
        const Companion::Window& window = windows.constFirst();
        if (const int next = core::nextTo(places, window.frame, side); next >= 0) {
            m_host.companion->moveTo(window.id, window.frame, places.at(next));
        }
    });
}

// The window keeps its place and gets the one beside it too.
void Tiling::joinPlace(core::Side side) {
    (void)withWindows([this, side](const Windows& windows, const Screens& screens) {
        const Companion::Window& window = windows.constFirst();
        const QList<QRect> places = placesOf(screens.value(window.screen, screens.constFirst()));
        if (const int next = core::nextTo(places, window.frame, side); next >= 0) {
            m_host.companion->moveTo(window.id, window.frame, window.frame.united(places.at(next)));
        }
    });
}

QString Tiling::changeLayout(int step) {
    if (!Companion::isRunning()) {
        return Companion::act(0, {}); // Says what is missing.
    }
    m_host.companion->survey([this, step](const Windows& windows, const Screens& screens) {
        if (screens.isEmpty()) {
            launch::notify(tr("Not changed"), Companion::oldExtension());
            return;
        }
        noteScreens(screens);
        const Companion::Screen screen =
            screens.value(windows.value(0).screen, screens.constFirst());
        const QList<core::ZoneLayout> all = allLayouts();
        const auto now = std::ranges::find(all, layoutOf(screen).id, &core::ZoneLayout::id);
        const qsizetype next = (now - all.cbegin() + step + all.size()) % all.size();
        const core::ZoneLayout& layout = all.at(next);
        if (on("windowsPerDesktop")) {
            (void)m_tools.changeBook([&](core::WindowBook& book) {
                book.deskLayouts[screen.key].insert(m_desktop, layout.id);
            });
        } else {
            (void)useLayout(screen.key, layout.id);
        }
        showOrSay(u"layout"_s, {{u"connector"_s, screen.name},
                                {u"name"_s, layout.name},
                                {u"zones"_s, jsonOf(layout.zones)}});
    });
    return {};
}

void Tiling::toPlace(int number) {
    (void)withWindows([this, number](const Windows& windows, const Screens& screens) {
        const Companion::Window& window = windows.constFirst();
        const QList<QRect> places = placesOf(screens.value(window.screen, screens.constFirst()));
        if (number >= 1 && number <= places.size()) {
            m_host.companion->moveTo(window.id, window.frame, places.at(number - 1));
        }
    });
}

void Tiling::focusOrSwap(core::Side side, bool swap) {
    (void)withWindows([this, side, swap](const Windows& windows, const Screens&) {
        const Companion::Window& front = windows.constFirst();
        Windows others;
        QList<QRect> frames;
        for (const Companion::Window& window : windows.sliced(1)) {
            if (window.here && !window.minimized && !window.belongs) {
                others.append(window);
                frames.append(window.frame);
            }
        }
        const int next = core::nextTo(frames, front.frame, side);
        if (next < 0) {
            return;
        }
        if (swap) {
            m_host.companion->moveTo(front.id, front.frame, frames.at(next));
            m_host.companion->moveTo(others.at(next).id, frames.at(next), front.frame);
        } else {
            Companion::act(others.at(next).id, u"activate"_s);
        }
    });
}

void Tiling::cycleInZone(int step) {
    (void)withWindows([step](const Windows& windows, const Screens&) {
        const Companion::Window& front = windows.constFirst();
        QList<uint> same;
        for (const Companion::Window& window : windows) {
            if (window.here && !window.minimized && core::isPlaced(window.frame, front.frame)) {
                same.append(window.id);
            }
        }
        std::ranges::sort(same); // The order in which they were opened.
        const qsizetype next = (same.indexOf(front.id) + step + same.size()) % same.size();
        if (same.value(next) != front.id) {
            Companion::act(same.value(next), u"activate"_s);
        }
    });
}

// Following the windows.

void Tiling::onWindowEvent(const QString& what, uint window, const QString& appId) {
    if (what == u"opened") {
        applyRules(window, appId);
    }
    if (what == u"moved" || what == u"placed") {
        m_memory.moved(window);
    }
    // What Daylayer placed would otherwise go round in circles.
    if (what != u"placed" && on("windowsAutomatic")) {
        m_tile.start();
    }
    if (on("windowsReturn") || on("windowsSession")) {
        m_remember.start(what == u"closed" ? kAfterClose : kRemember);
    }
}

void Tiling::applyRules(uint window, const QString& appId) {
    const QList<core::AppRule> rules = core::appRules(text("windowsRules"));
    if (rules.isEmpty()) {
        return;
    }
    const QList<sources::InstalledEntry> apps = sources::desktopEntries();
    const auto app = std::ranges::find(apps, appId, &sources::InstalledEntry::id);
    if (app == apps.end()) {
        return;
    }
    for (const core::AppRule& rule : rules) {
        if (!isApp(rule.app, *app)) {
            continue;
        }
        if (rule.desktop > 0) {
            Companion::toDesktop(window, rule.desktop - 1);
        }
        if (rule.place > 0) {
            (void)withWindows([this, window, rule](const Windows& windows, const Screens& screens) {
                const auto found = std::ranges::find(windows, window, &Companion::Window::id);
                if (found == windows.end()) {
                    return;
                }
                const QList<QRect> places =
                    placesOf(screens.value(found->screen, screens.constFirst()));
                if (rule.place <= places.size()) {
                    m_host.companion->moveTo(window, found->frame, places.at(rule.place - 1));
                }
            });
        }
        return; // The first one counts.
    }
}

// Automatic tiling (WRK-019) of the desktop shown now, on each screen.
void Tiling::tileAll() {
    if (!on("windowsAutomatic") || !on("windowsEnabled")) {
        return;
    }
    (void)withWindows([this](const Windows& windows, const Screens& screens) {
        QList<uint> open;
        for (const Companion::Window& window : windows) {
            open.prepend(window.id);
        }
        m_order.removeIf([&open](uint id) { return !open.contains(id); });
        for (const uint id : std::as_const(open)) {
            if (!m_order.contains(id)) {
                m_order.append(id);
            }
        }
        const QStringList leftAlone = appIds(text("windowsLeftAlone"));
        for (int screen = 0; screen < static_cast<int>(screens.size()); ++screen) {
            Windows tiled;
            std::ranges::copy_if(windows, std::back_inserter(tiled),
                                 [&](const Companion::Window& window) {
                                     return window.screen == screen && canTile(window) &&
                                            !leftAlone.contains(window.appId);
                                 });
            tile(tiled, screens.at(screen).area, windows.constFirst().id);
        }
    });
}

// Tiles these windows of one screen. The window in `front`, dragged onto another one's place,
// changes places with it.
void Tiling::tile(Windows& windows, const QRect& area, uint front) {
    std::ranges::sort(windows, {}, [this](const Companion::Window& window) {
        return m_order.indexOf(window.id);
    });
    QList<QRect> places;
    for (const QRectF& zone : core::tiles(static_cast<int>(windows.size()))) {
        places.append(core::zoneFrame(zone, area, gap(), screenGap()));
    }
    const auto dragged = std::ranges::find(windows, front, &Companion::Window::id);
    if (dragged != windows.end()) {
        const qsizetype from = dragged - windows.begin();
        const QPoint middle = dragged->frame.center();
        const auto over = std::ranges::find_if(
            places, [&middle](const QRect& place) { return place.contains(middle); });
        const qsizetype to = over - places.begin();
        // Not while the other window is still on its way.
        if (over != places.end() && to != from && core::isPlaced(windows.at(to).frame, *over)) {
            m_order.swapItemsAt(m_order.indexOf(front), m_order.indexOf(windows.at(to).id));
            windows.swapItemsAt(from, to);
        }
    }
    for (qsizetype i = 0; i < windows.size(); ++i) {
        if (!core::isPlaced(windows.at(i).frame, places.at(i))) {
            m_host.companion->moveTo(windows.at(i).id, windows.at(i).frame, places.at(i));
        }
    }
}

// Notes where every window is, for a screen that goes away (WRK-022) and for the next login.
// shortcut: a window that GNOME's own keys moved counts from the next event on; when that is a
// problem, let the companion follow position-changed.
void Tiling::remember() {
    if ((!on("windowsReturn") && !on("windowsSession")) || !Companion::isRunning()) {
        return;
    }
    m_host.companion->survey([this](const Windows& windows, const Screens& screens) {
        if (screens.isEmpty()) {
            return;
        }
        QList<core::MonitorMemory::Spot> spots;
        QStringList keys;
        for (const Companion::Screen& screen : screens) {
            keys.append(screen.key);
        }
        for (const Companion::Window& window : windows) {
            const Companion::Screen screen = screens.value(window.screen, screens.constFirst());
            spots.append({.window = window.id,
                          .screen = screen.key,
                          .place = core::partOf(window.frame, screen.area),
                          .maximized = window.maximized});
        }
        const QList<core::MonitorMemory::Spot> back = m_memory.update(keys, spots);
        if (!back.isEmpty() && on("windowsReturn")) {
            putBack(windows, screens, back);
        }
        if (on("windowsSession")) {
            saveSession(windows, screens);
        }
    });
}

void Tiling::putBack(const Windows& windows, const Screens& screens,
                     const QList<core::MonitorMemory::Spot>& back) {
    QList<std::pair<Companion::Window, QRect>> before; // With where it goes.
    for (const core::MonitorMemory::Spot& spot : back) {
        const auto window = std::ranges::find(windows, spot.window, &Companion::Window::id);
        const auto screen = std::ranges::find(screens, spot.screen, &Companion::Screen::key);
        const QRect target = core::partIn(spot.place, screen->area);
        if (window->frame == target) {
            continue; // GNOME did it itself.
        }
        before.append({*window, target});
        m_host.companion->moveTo(window->id, window->frame, target);
        if (spot.maximized) {
            Companion::act(window->id, u"maximize"_s);
        }
    }
    if (before.isEmpty()) {
        return;
    }
    notifyWith(tr("Your windows are back on the other screen."), {}, tr("Undo"), [this, before] {
        for (const auto& [window, now] : before) {
            m_host.companion->moveTo(window.id, now, window.frame);
        }
    });
}

// The last session (ADR 0016, step 1).

void Tiling::saveSession(const Windows& windows, const Screens& screens) {
    core::Workspace session;
    session.name = tr("Last session");
    session.windows = WindowTools::openWindows(windows, screens, true);
    if (session.windows.isEmpty()) {
        return;
    }
    const QString path = dataFile(u"session.json"_s);
    QSaveFile file(path);
    if (QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly)) {
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        file.write(core::toJson({.commands = {},
                                 .workspaces = {session},
                                 .layouts = {},
                                 .screenLayouts = {},
                                 .deskLayouts = {}}));
        file.commit();
    }
}

void Tiling::offerSession() {
    const auto book = m_session ? core::windowBook(*m_session) : std::nullopt;
    if (!book || book->workspaces.isEmpty()) {
        m_session.reset();
        return;
    }
    notifyWith(tr("Bring back your %1 windows?").arg(book->workspaces.constFirst().windows.size()),
               tr("Daylayer opens the apps from before you logged out. What was open in them is up "
                  "to each app."),
               tr("Bring back"), [this] {
                   if (const QString problem = openSession(); !problem.isEmpty()) {
                       launch::notify(tr("Not brought back"), problem);
                   }
               });
}

QString Tiling::openSession() {
    const auto book = m_session ? core::windowBook(*m_session) : std::nullopt;
    return book && !book->workspaces.isEmpty() ? m_tools.runWorkspace(book->workspaces.constFirst())
                                               : tr("There is no session from before.");
}

void Tiling::notifyWith(const QString& title, const QString& text, const QString& button,
                        const std::function<void()>& act) {
    const QString path = u"/org/freedesktop/Notifications"_s;
    // Connecting again changes nothing.
    QDBusConnection::sessionBus().connect(kNotifications, path, kNotifications, u"ActionInvoked"_s,
                                          this, SLOT(onNotificationAction(uint, QString)));
    QDBusMessage call =
        QDBusMessage::createMethodCall(kNotifications, path, kNotifications, u"Notify"_s);
    call << u"Daylayer"_s << 0U << QStringLiteral(DAYLAYER_APP_ID) << title << text.toHtmlEscaped()
         << QStringList{u"run"_s, button}
         << QVariantMap{{u"desktop-entry"_s, QStringLiteral(DAYLAYER_APP_ID)}} << -1;
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, act] {
        watcher->deleteLater();
        const QDBusPendingReply<uint> reply = *watcher;
        if (reply.isValid()) {
            m_buttons.insert(reply.value(), act);
        }
    });
} // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): the watcher has a parent.

// The signal comes for every app's notifications.
void Tiling::onNotificationAction(uint id, const QString& action) {
    if (const std::function<void()> act = m_buttons.take(id); act && action == u"run") {
        act();
    }
}

} // namespace daylayer::app
