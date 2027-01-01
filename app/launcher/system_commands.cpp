// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/preferences.h"
#include "launch.h"
#include "sources.h"
#include "use_in.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QLocale>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <array>
#include <chrono>
#include <utility>

namespace daylayer::app::sources {

using namespace Qt::StringLiterals;

namespace {

using After = PaletteAction::After;

struct Command {
    const char* id;
    const char* title;
    const char16_t* icon;
    const char16_t* keywords;
    QStringList command;
    After after = After::Hide;
};

PaletteItem systemItem(const QString& id, const QString& title, const QString& icon,
                       const QString& keywords, const PaletteAction& action) {
    PaletteItem result = item(id, title, u"icon:"_s + icon, {action});
    result.keywords = keywords.split(u' ');
    return result;
}

// Tells the media player that is playing, or else the first one, what to do.
QString mediaPlayer(const QString& method) {
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return tr("No media player is open.");
    }
    const QStringList names = bus.interface()->registeredServiceNames();
    QString player;
    for (const QString& name : names) {
        if (!name.startsWith(u"org.mpris.MediaPlayer2.")) {
            continue;
        }
        QDBusMessage question = QDBusMessage::createMethodCall(
            name, u"/org/mpris/MediaPlayer2"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
        question << u"org.mpris.MediaPlayer2.Player"_s << u"PlaybackStatus"_s;
        constexpr int kTimeoutMs = 500;
        const QDBusMessage reply = bus.call(question, QDBus::Block, kTimeoutMs);
        const bool playing =
            reply.arguments().value(0).value<QDBusVariant>().variant().toString() == u"Playing";
        if (playing || player.isEmpty()) {
            player = name;
        }
        if (playing) {
            break;
        }
    }
    if (player.isEmpty()) {
        return tr("No media player is open.");
    }
    bus.asyncCall(QDBusMessage::createMethodCall(player, u"/org/mpris/MediaPlayer2"_s,
                                                 u"org.mpris.MediaPlayer2.Player"_s, method));
    return {};
}

QString lockScreen() {
    QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(
        u"org.freedesktop.ScreenSaver"_s, u"/org/freedesktop/ScreenSaver"_s,
        u"org.freedesktop.ScreenSaver"_s, u"Lock"_s));
    return {};
}

QStringList setting(const QString& schema, const QString& key, const QString& value) {
    return {u"gsettings"_s, u"set"_s, schema, key, value};
}

// GNOME's own airplane mode, as its quick settings turn it on (SYS-032).
QString setAirplaneMode(bool on) {
    const QString rfkill = u"org.gnome.SettingsDaemon.Rfkill"_s;
    QDBusMessage call =
        QDBusMessage::createMethodCall(rfkill, u"/org/gnome/SettingsDaemon/Rfkill"_s,
                                       u"org.freedesktop.DBus.Properties"_s, u"Set"_s);
    call << rfkill << u"AirplaneMode"_s << QVariant::fromValue(QDBusVariant(on));
    constexpr int kTimeoutMs = 2000;
    const QDBusMessage reply = QDBusConnection::sessionBus().call(call, QDBus::Block, kTimeoutMs);
    return reply.type() == QDBusMessage::ErrorMessage ? tr("GNOME did not change airplane mode.")
                                                      : QString();
}

// Removable drives, where the desktop mounts them.
QList<QStorageInfo> removableDrives() {
    QList<QStorageInfo> result;
    for (const QStorageInfo& volume : QStorageInfo::mountedVolumes()) {
        const QString path = volume.rootPath();
        if (path.startsWith(u"/media/") || path.startsWith(u"/run/media/")) {
            result.append(volume);
        }
    }
    return result;
}

QString eject(const QString& path) {
    bool ok = false;
    (void)launch::output({u"gio"_s, u"mount"_s, u"--eject"_s, path}, ok);
    return ok ? QString() : tr("Could not eject it. Close the files open on it first.");
}

} // namespace

PaletteItem player(const QString& service, const QVariantMap& properties) {
    const auto metadata = qdbus_cast<QVariantMap>(properties.value(u"Metadata"_s));
    const auto control = [&service](const QString& title, const QString& icon,
                                    const QString& method) {
        return PaletteAction{
            .title = title, .icon = icon, .run = [service, method] {
                QDBusConnection::sessionBus().asyncCall(
                    QDBusMessage::createMethodCall(service, u"/org/mpris/MediaPlayer2"_s,
                                                   u"org.mpris.MediaPlayer2.Player"_s, method));
                return QString();
            }};
    };
    const QString track = metadata.value(u"xesam:title"_s).toString();
    const QString program = service.section(u'.', 3, 3); // org.mpris.MediaPlayer2.<program>
    PaletteItem row =
        item({}, track.isEmpty() ? program : track, u"icon:sound"_s,
             {control(tr("Play or pause"), u"play"_s, u"PlayPause"_s),
              control(tr("Next"), u"play"_s, u"Next"_s),
              control(tr("Previous"), u"back"_s, u"Previous"_s),
              control(tr("Stop"), u"close"_s, u"Stop"_s), copyAction(tr("Copy the title"), track)});
    row.subtitle = metadata.value(u"xesam:artist"_s).toStringList().join(u", ");
    row.kind = u"%1, %2"_s.arg(program, properties.value(u"PlaybackStatus"_s).toString());
    return row;
}

QList<PaletteItem> players() {
    const QDBusConnection bus = QDBusConnection::sessionBus();
    QList<PaletteItem> result;
    const QStringList names =
        bus.isConnected() ? bus.interface()->registeredServiceNames().value() : QStringList();
    for (const QString& name : names) {
        if (!name.startsWith(u"org.mpris.MediaPlayer2.")) {
            continue;
        }
        QDBusMessage question = QDBusMessage::createMethodCall(
            name, u"/org/mpris/MediaPlayer2"_s, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
        question << u"org.mpris.MediaPlayer2.Player"_s;
        constexpr int kTimeoutMs = 500;
        const QDBusReply<QVariantMap> reply = bus.call(question, QDBus::Block, kTimeoutMs);
        result.append(player(name, reply.value()));
    }
    if (result.isEmpty()) {
        result.append(item({}, tr("Nothing is playing."), u"icon:info"_s, {}));
    }
    return result;
}

void addUseIn(QList<PaletteAction>& actions, const QString& kind, const QString& what) {
    const auto places = [kind, what] {
        QList<PaletteAction> result;
        for (const QVariant& entry : UseIn::instance().places(kind, {})) {
            const QVariantMap place = entry.toMap();
            result.append({.title = place.value(u"name"_s).toString(),
                           .icon = place.value(u"icon"_s).toString(),
                           .run =
                               [id = place.value(u"id"_s).toString(), what] {
                                   UseIn::instance().send(id, what);
                                   return QString();
                               },
                           .after = place.value(u"inPalette"_s).toBool()
                                        ? PaletteAction::After::Stay
                                        : PaletteAction::After::Hide});
        }
        return result;
    };
    if (!what.isEmpty() && !UseIn::instance().places(kind, {}).isEmpty()) {
        actions.append(
            {.title = tr("Use in..."), .icon = u"arrow"_s, .run = {}, .submenu = places});
    }
}

PaletteAction copyAction(const QString& title, const QString& text) {
    return {.title = title,
            .icon = u"clipboard"_s,
            .run =
                [text] {
                    launch::copy(text);
                    return QString();
                },
            .copies = true};
}

QList<PaletteItem> drives() {
    const QList<QStorageInfo> found = removableDrives();
    if (found.isEmpty()) {
        return {item({}, tr("No removable drive is mounted."), u"icon:info"_s, {})};
    }
    QStringList paths;
    for (const QStorageInfo& drive : found) {
        paths.append(drive.rootPath());
    }
    QList<PaletteItem> result{item({}, tr("Eject all"), u"icon:close"_s,
                                   {{.title = tr("Eject"), .icon = u"close"_s, .run = [paths] {
                                         QString problem;
                                         for (const QString& path : paths) {
                                             if (const QString one = eject(path); !one.isEmpty()) {
                                                 problem = one;
                                             }
                                         }
                                         return problem;
                                     }}})};
    for (const QStorageInfo& drive : found) {
        const QString path = drive.rootPath();
        PaletteItem row =
            item({}, drive.displayName(), u"icon:folder"_s,
                 {{.title = tr("Eject"), .icon = u"close"_s, .run = [path] { return eject(path); }},
                  {.title = tr("Open"), .icon = u"folder"_s, .run = [path] {
                       return launch::open(QUrl::fromLocalFile(path));
                   }}});
        row.subtitle = tr("%1 free of %2")
                           .arg(QLocale().formattedDataSize(drive.bytesAvailable()),
                                QLocale().formattedDataSize(drive.bytesTotal()));
        result.append(row);
    }
    return result;
}

namespace {

// A state that is on or off: how to read it, and the commands for both.
struct State {
    const char* id;
    const char* title;
    const char16_t* icon;
    const char16_t* keywords;
    QStringList read;   // Empty for airplane mode, which GNOME tells over D-Bus.
    QString on;         // What the answer has when it is on.
    const char* turnOn; // The ids of the commands from before 2026-12-28.
    const char* turnOff;
    // What to say once it is on or off; empty where one sees it anyway.
    const char* onSaid = nullptr;
    const char* offSaid = nullptr;
    const char* onText = "On";
    const char* offText = "Off";
};

const QList<State>& states() {
    const auto read = [](const QString& schema, const QString& key) {
        return QStringList{u"gsettings"_s, u"get"_s, schema, key};
    };
    // NOLINTBEGIN(modernize-use-designated-initializers): a table.
    static const QList<State> list{
        {"appearance", "Toggle appearance", u"theme", u"theme mode dark light night day",
         read(u"org.gnome.desktop.interface"_s, u"color-scheme"_s), u"prefer-dark"_s, "dark",
         "light", nullptr, nullptr, "Dark", "Light"},
        {"dnd", "Toggle Do not disturb", u"bell", u"notifications silence mute focus dnd",
         read(u"org.gnome.desktop.notifications"_s, u"show-banners"_s), u"false"_s, "dnd-on",
         "dnd-off", nullptr, "Do not disturb is off"}, // GNOME shows no notification while on.
        {"night-light", "Toggle Night light", u"weather", u"blue warm eyes",
         read(u"org.gnome.settings-daemon.plugins.color"_s, u"night-light-enabled"_s), u"true"_s,
         "night-light-on", "night-light-off", "Night light is on", "Night light is off"},
        // "Off" is what disable-camera calls true.
        {"camera", "Toggle camera", u"camera", u"webcam privacy block allow",
         read(u"org.gnome.desktop.privacy"_s, u"disable-camera"_s), u"false"_s, "camera-on",
         "camera-off", "The camera is on", "The camera is off"},
        {"hidden-files", "Toggle hidden files in Files", u"folder",
         u"dot show hide nautilus file manager",
         read(u"org.gtk.gtk4.Settings.FileChooser"_s, u"show-hidden"_s), u"true"_s,
         "hidden-files-on", "hidden-files-off", "Files shows hidden files now",
         "Files hides hidden files now", "Shown", "Hidden"},
        {"wifi",
         "Toggle Wi-Fi",
         u"link",
         u"wireless network internet turn on off",
         {u"nmcli"_s, u"radio"_s, u"wifi"_s},
         u"enabled"_s,
         "wifi-on",
         "wifi-off",
         "Wi-Fi is on",
         "Wi-Fi is off"},
        {"bluetooth",
         "Toggle Bluetooth",
         u"link",
         u"wireless headphones turn on off",
         {u"bluetoothctl"_s, u"show"_s},
         u"Powered: yes"_s,
         "bluetooth-on",
         "bluetooth-off",
         "Bluetooth is on",
         "Bluetooth is off"},
        {"airplane",
         "Toggle Airplane mode",
         u"power",
         u"flight wireless radio wi-fi bluetooth offline",
         {},
         {},
         "airplane-on",
         "airplane-off",
         "Airplane mode is on",
         "Airplane mode is off"},
    };
    // NOLINTEND(modernize-use-designated-initializers)
    return list;
}

QDBusMessage airplaneQuestion() {
    const QString rfkill = u"org.gnome.SettingsDaemon.Rfkill"_s;
    QDBusMessage call =
        QDBusMessage::createMethodCall(rfkill, u"/org/gnome/SettingsDaemon/Rfkill"_s,
                                       u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
    call << rfkill << u"AirplaneMode"_s;
    return call;
}

QString idOf(const char* name) {
    return u"system."_s + QString::fromLatin1(name);
}

// Reads the state and runs the command for the other one.
QString toggle(const State& state, const PaletteItem& turnOn, const PaletteItem& turnOff) {
    bool on = false;
    if (state.read.isEmpty()) {
        constexpr int kTimeoutMs = 2000;
        const QDBusReply<QVariant> reply =
            QDBusConnection::sessionBus().call(airplaneQuestion(), QDBus::Block, kTimeoutMs);
        if (!reply.isValid()) {
            return tr("GNOME did not say whether airplane mode is on.");
        }
        on = reply.value().toBool();
    } else {
        bool ok = false;
        const QString said = launch::output(state.read, ok);
        if (!ok) {
            return said;
        }
        on = said.contains(state.on);
    }
    return (on ? turnOff : turnOn).actions.constFirst().run();
}

} // namespace

void readState(const QString& id, QObject* context,
               const std::function<void(const QString& state)>& done) {
    const auto state =
        std::ranges::find_if(states(), [&id](const State& one) { return id == idOf(one.id); });
    if (state == states().end()) {
        return;
    }
    const auto tell = [done, one = *state](bool on) { done(tr(on ? one.onText : one.offText)); };
    if (state->read.isEmpty()) {
        auto* waiting = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(airplaneQuestion()), context);
        QObject::connect(waiting, &QDBusPendingCallWatcher::finished, context, [waiting, tell] {
            const QDBusPendingReply<QVariant> reply = *waiting;
            if (!reply.isError()) {
                tell(reply.value().toBool());
            }
            waiting->deleteLater();
        });
        return; // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): `context` owns the watcher.
    }
    using namespace std::chrono_literals;
    launch::run({.command = state->read, .input = {}, .directory = {}, .limit = 3s}, context,
                [tell, on = state->on](const QString& said, bool ok) {
                    if (ok) {
                        tell(said.contains(on));
                    }
                });
}

namespace {

// The program that changes it runs in the background, so this asks what it is now, a few times
// while it is not what was wanted.
void tellWhenDone(const State& state, bool on, int tries = 3) {
    using namespace std::chrono_literals;
    QTimer::singleShot(700ms, qApp, [state, on, tries] {
        readState(idOf(state.id), qApp, [state, on, tries](const QString& now) {
            const bool isOn = now == tr(state.onText);
            if (isOn != on && tries > 1) {
                tellWhenDone(state, on, tries - 1);
            } else if (const char* said = isOn ? state.onSaid : state.offSaid) {
                launch::tellState(tr(said), isOn == on ? QString() : tr("It did not change."));
            }
        });
    });
}

QString toggleMute(bool speaker) {
    const QString device = speaker ? u"@DEFAULT_AUDIO_SINK@"_s : u"@DEFAULT_AUDIO_SOURCE@"_s;
    const launch::Job job{
        .command = {u"wpctl"_s, u"set-mute"_s, device, u"toggle"_s}, .input = {}, .directory = {}};
    launch::run(job, qApp, [speaker, device](const QString& problem, bool done) {
        if (!done) {
            launch::notify(tr("The sound did not change"), problem.left(200));
            return;
        }
        const launch::Job read{
            .command = {u"wpctl"_s, u"get-volume"_s, device}, .input = {}, .directory = {}};
        launch::run(read, qApp, [speaker](const QString& said, bool ok) {
            if (!ok) {
                return;
            }
            const bool muted = said.contains(u"[MUTED]");
            if (speaker) {
                launch::tellState(muted ? tr("The sound is off") : tr("The sound is on"));
            } else {
                launch::tellState(muted ? tr("The microphone is off") : tr("The microphone is on"));
            }
        });
    });
    return {};
}

} // namespace

QString setVolume(int percent) {
    return launch::start({u"wpctl"_s, u"set-volume"_s, u"-l"_s, u"1"_s, u"@DEFAULT_AUDIO_SINK@"_s,
                          QString::number(percent) + u'%'});
}

QList<PaletteItem> systemCommands() {
    const QString interface = u"org.gnome.desktop.interface"_s;
    const QString notifications = u"org.gnome.desktop.notifications"_s;
    const QString color = u"org.gnome.settings-daemon.plugins.color"_s;
    const QString speaker = u"@DEFAULT_AUDIO_SINK@"_s;
    // The first three ask for confirmation themselves.
    // NOLINTBEGIN(modernize-use-designated-initializers): a table.
    const QList<Command> commands{
        {"logout",
         "Log out",
         u"power",
         u"sign out exit session",
         {u"gnome-session-quit"_s, u"--logout"_s}},
        {"restart", "Restart", u"power", u"reboot", {u"gnome-session-quit"_s, u"--reboot"_s}},
        {"power-off",
         "Power off",
         u"power",
         u"shut down shutdown turn off",
         {u"gnome-session-quit"_s, u"--power-off"_s}},
        {"sleep", "Sleep", u"power", u"suspend", {u"systemctl"_s, u"suspend"_s}},
        {"hibernate", "Hibernate", u"power", u"suspend to disk", {u"systemctl"_s, u"hibernate"_s}},
        {"dark", "Dark appearance", u"theme", u"theme mode night",
         setting(interface, u"color-scheme"_s, u"prefer-dark"_s)},
        {"light", "Light appearance", u"theme", u"theme mode day",
         setting(interface, u"color-scheme"_s, u"default"_s)},
        {"dnd-on", "Turn on Do not disturb", u"bell", u"notifications silence mute focus",
         setting(notifications, u"show-banners"_s, u"false"_s)},
        {"dnd-off", "Turn off Do not disturb", u"bell", u"notifications focus",
         setting(notifications, u"show-banners"_s, u"true"_s)},
        {"night-light-on", "Turn on Night light", u"theme", u"blue warm eyes",
         setting(color, u"night-light-enabled"_s, u"true"_s)},
        {"night-light-off", "Turn off Night light", u"theme", u"blue warm eyes",
         setting(color, u"night-light-enabled"_s, u"false"_s)},
        {"volume-up",
         "Volume up",
         u"sound",
         u"louder sound audio",
         {u"wpctl"_s, u"set-volume"_s, u"-l"_s, u"1"_s, speaker, u"5%+"_s},
         After::Stay},
        {"volume-down",
         "Volume down",
         u"sound",
         u"quieter sound audio",
         {u"wpctl"_s, u"set-volume"_s, speaker, u"5%-"_s},
         After::Stay},
        {"camera-off", "Turn off the camera", u"camera", u"webcam privacy block disable",
         setting(u"org.gnome.desktop.privacy"_s, u"disable-camera"_s, u"true"_s)},
        {"camera-on", "Turn on the camera", u"camera", u"webcam privacy allow enable",
         setting(u"org.gnome.desktop.privacy"_s, u"disable-camera"_s, u"false"_s)},
        {"hidden-files-on", "Show hidden files in Files", u"folder",
         u"dot files nautilus file manager",
         setting(u"org.gtk.gtk4.Settings.FileChooser"_s, u"show-hidden"_s, u"true"_s)},
        {"hidden-files-off", "Hide hidden files in Files", u"folder",
         u"dot files nautilus file manager",
         setting(u"org.gtk.gtk4.Settings.FileChooser"_s, u"show-hidden"_s, u"false"_s)},
        {"wifi-on",
         "Turn on Wi-Fi",
         u"link",
         u"wireless network internet",
         {u"nmcli"_s, u"radio"_s, u"wifi"_s, u"on"_s}},
        {"wifi-off",
         "Turn off Wi-Fi",
         u"link",
         u"wireless network internet airplane",
         {u"nmcli"_s, u"radio"_s, u"wifi"_s, u"off"_s}},
        {"bluetooth-on",
         "Turn on Bluetooth",
         u"link",
         u"wireless headphones",
         {u"bluetoothctl"_s, u"power"_s, u"on"_s}},
        {"bluetooth-off",
         "Turn off Bluetooth",
         u"link",
         u"wireless headphones",
         {u"bluetoothctl"_s, u"power"_s, u"off"_s}},
        {"power-fast",
         "Power mode: performance",
         u"power",
         u"battery speed fast",
         {u"powerprofilesctl"_s, u"set"_s, u"performance"_s}},
        {"power-balanced",
         "Power mode: balanced",
         u"power",
         u"battery",
         {u"powerprofilesctl"_s, u"set"_s, u"balanced"_s}},
        {"power-saver",
         "Power mode: power saver",
         u"power",
         u"battery save eco",
         {u"powerprofilesctl"_s, u"set"_s, u"power-saver"_s}},
        {"empty-trash",
         "Empty the trash",
         u"trash",
         u"bin delete recycle",
         {u"gio"_s, u"trash"_s, u"--empty"_s},
         After::Confirm},
        {"open-trash",
         "Open the trash",
         u"trash",
         u"bin deleted recycle",
         {u"gio"_s, u"open"_s, u"trash:///"_s}},
    };
    // NOLINTEND(modernize-use-designated-initializers)
    QList<PaletteItem> result;
    result.append(systemItem(u"system.lock"_s, tr("Lock the screen"), u"power"_s, u"secure away"_s,
                             {.title = tr("Lock"), .icon = u"power"_s, .run = lockScreen}));
    for (const bool on : {true, false}) {
        result.append(systemItem(
            on ? u"system.airplane-on"_s : u"system.airplane-off"_s,
            on ? tr("Turn on Airplane mode") : tr("Turn off Airplane mode"), u"link"_s,
            u"flight wireless radio wi-fi bluetooth offline"_s,
            {.title = tr("Run"), .icon = u"play"_s, .run = [on] { return setAirplaneMode(on); }}));
    }
    if (!QStandardPaths::findExecutable(u"wpctl"_s).isEmpty()) {
        constexpr std::array kLevels{0, 25, 50, 75, 100};
        for (const int level : kLevels) {
            result.append(systemItem(u"system.volume-%1"_s.arg(level),
                                     tr("Set the volume to %1 %").arg(level), u"sound"_s,
                                     u"sound audio level loud quiet"_s,
                                     {.title = tr("Run"),
                                      .icon = u"play"_s,
                                      .run = [level] { return setVolume(level); },
                                      .after = After::Stay}));
        }
    }
    if (!QStandardPaths::findExecutable(u"wpctl"_s).isEmpty()) {
        const auto mute = [](bool ofSpeaker) {
            return PaletteAction{.title = tr("Run"), .icon = u"play"_s, .run = [ofSpeaker] {
                                     return toggleMute(ofSpeaker);
                                 }};
        };
        result.append(systemItem(u"system.mute"_s, tr("Toggle mute"), u"soundOff"_s,
                                 u"volume sound audio speaker silence unmute"_s, mute(true)));
        result.append(systemItem(u"system.mute-microphone"_s, tr("Toggle microphone mute"),
                                 u"microphoneOff"_s, u"mic audio input unmute"_s, mute(false)));
    }
    for (const Command& entry : commands) {
        if (QStandardPaths::findExecutable(entry.command.constFirst()).isEmpty()) {
            continue;
        }
        const QStringList command = entry.command;
        result.append(
            systemItem(u"system."_s + QString::fromLatin1(entry.id), tr(entry.title),
                       QString::fromUtf16(entry.icon), QString::fromUtf16(entry.keywords),
                       {.title = tr("Run"),
                        .icon = u"play"_s,
                        .run = [command] { return launch::start(command); },
                        .after = qstrcmp(entry.id, "empty-trash") == 0 && !preferences::trashAsks()
                                     ? After::Hide
                                     : entry.after}));
    }
    const auto media = [&result](const char* id, const char* title, const QString& method) {
        result.append(systemItem(u"system."_s + QString::fromLatin1(id), tr(title), u"play"_s,
                                 u"music media song track video"_s,
                                 {.title = tr("Run"), .icon = u"play"_s, .run = [method] {
                                      return mediaPlayer(method);
                                  }}));
    };
    // The pairs from before are one command each now, but still run by their ids.
    for (const State& state : states()) {
        const auto on = std::ranges::find(result, idOf(state.turnOn), &PaletteItem::id);
        const auto off = std::ranges::find(result, idOf(state.turnOff), &PaletteItem::id);
        if (on == result.end() || off == result.end()) {
            continue;
        }
        on->old = true;
        off->old = true;
        for (const auto& [row, isOn] : {std::pair(on, true), std::pair(off, false)}) {
            PaletteAction& action = row->actions.first();
            action.run = [run = action.run, state, isOn] {
                const QString problem = run();
                if (problem.isEmpty()) {
                    tellWhenDone(state, isOn);
                }
                return problem;
            };
        }
        const PaletteAction run{
            .title = tr("Toggle"), .icon = u"redo"_s, .run = [state, turnOn = *on, turnOff = *off] {
                return toggle(state, turnOn, turnOff);
            }};
        result.append(systemItem(idOf(state.id), tr(state.title), QString::fromUtf16(state.icon),
                                 QString::fromUtf16(state.keywords), run));
    }
    media("play-pause", "Play or pause", u"PlayPause"_s);
    media("next", "Next track", u"Next"_s);
    media("previous", "Previous track", u"Previous"_s);
    return result;
}

} // namespace daylayer::app::sources
