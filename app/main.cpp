// SPDX-License-Identifier: GPL-3.0-or-later
#include "benchmark.h"
#include "core/palette/palette_store.h"
#include "core/palette/trigger.h"

#ifdef Q_OS_LINUX
#include "capture_controller.h"
#include "launcher/launcher.h"
#include "launcher/sources.h"
#include "platform/linux/global_shortcuts.h"
#include "platform/linux/portal.h"
#include "preferences.h"
#include "recording_toolbar.h"
#include "settings_window.h"
#include "studio.h"
#endif
#include "instance_server.h"
#include "palette.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QElapsedTimer>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

namespace {

using daylayer::app::InstanceServer;
using daylayer::core::Action;

constexpr int kDefaultBenchRounds = 50;

// ADR 0006: software rendering keeps GPU drivers out of the resident process, and Qt's
// built-in GNOME theme reads the colour scheme from the portal without loading GTK.
// Both stay overridable through Qt's own environment variables. Call before QGuiApplication.
void configureRendering() {
    if (!qEnvironmentVariableIsSet("QT_QUICK_BACKEND") &&
        !qEnvironmentVariableIsSet("QSG_RHI_BACKEND")) {
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
    }
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORMTHEME") &&
        qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(u"GNOME")) {
        qputenv("QT_QPA_PLATFORMTHEME", "gnome");
    }
}

// Figtree, with the system's font for what it lacks.
void useInterfaceFont() {
    QFontDatabase::addApplicationFont(QStringLiteral(":/daylayer/Figtree.ttf"));
    QFont font = QGuiApplication::font();
    font.setFamilies(QStringList{QStringLiteral("Figtree")} + font.families());
    QGuiApplication::setFont(font);
}

int sendRequest(Action action, const QString& command = {}) {
    QString error;
    if (action == Action::Run && !daylayer::core::isValidCommand(command)) {
        QTextStream(stderr) << "That is not the name of a command.\n";
        return 2;
    }
    if (!InstanceServer::send({.action = action,
                               .activationToken = qEnvironmentVariable("XDG_ACTIVATION_TOKEN"),
                               .command = command},
                              error)) {
        QTextStream(stderr) << error << '\n';
        return 1;
    }
    return 0;
}

#ifdef Q_OS_LINUX
using daylayer::app::CaptureController;
using daylayer::app::Palette;
using daylayer::app::PaletteItem;
using daylayer::app::SettingsWindow;
using daylayer::app::Studio;

PaletteItem command(const QString& id, const QString& title, const QString& icon,
                    const QStringList& keywords, const std::function<void()>& run) {
    PaletteItem result = daylayer::app::sources::item(
        id, title, QStringLiteral("icon:") + icon,
        {{.title = QStringLiteral("Run"), .icon = QStringLiteral("play"), .run = [run] {
              run();
              return QString();
          }}});
    result.kind = QStringLiteral("Daylayer");
    result.keywords = keywords;
    return result;
}

// What the palette lists for Daylayer's modules. Those turned off in Settings are left out.
QList<PaletteItem> moduleCommands(Palette& palette, CaptureController& capture, Studio& studio,
                                  SettingsWindow& settings) {
    using Mode = CaptureController::Mode;
    namespace preferences = daylayer::app::preferences;
    QList<PaletteItem> result;
    if (preferences::screenshotEnabled()) {
        result << command(QStringLiteral("capture.screenshot"), QStringLiteral("Take a screenshot"),
                          QStringLiteral("camera"), {QStringLiteral("capture snip")},
                          [&capture] { capture.begin(Mode::Screenshot, {}); });
        result << command(QStringLiteral("capture.open-image"),
                          QStringLiteral("Open an image in the editor"), QStringLiteral("image"),
                          {QStringLiteral("beautify frame background annotate")},
                          [&palette, &studio] {
                              palette.hide();
                              studio.openFile();
                          });
        result << command(QStringLiteral("capture.code"), QStringLiteral("Code screenshot"),
                          QStringLiteral("text"), {QStringLiteral("source syntax highlight")},
                          [&palette, &studio] {
                              palette.hide();
                              studio.openCode({});
                          });
    }
    if (preferences::recordingEnabled()) {
        result << command(QStringLiteral("capture.record"), QStringLiteral("Record the screen"),
                          QStringLiteral("record"), {QStringLiteral("video stop recording")},
                          [&capture] { capture.begin(Mode::Record, {}); });
    }
    result << command(QStringLiteral("app.settings"), QStringLiteral("Daylayer settings"),
                      QStringLiteral("sliders"), {QStringLiteral("preferences shortcuts theme")},
                      [&palette, &settings] {
                          palette.hide();
                          settings.show({});
                      });
    result << command(QStringLiteral("app.extensions"), QStringLiteral("Turn on extensions"),
                      QStringLiteral("grid"),
                      {QStringLiteral("enable features docker screenshot clipboard store")},
                      [&palette, &settings] {
                          palette.hide();
                          settings.show({}, QStringLiteral("home"));
                      });
    result << command(QStringLiteral("app.quit"), QStringLiteral("Quit Daylayer"),
                      QStringLiteral("power"), {QStringLiteral("exit close")},
                      [] { QCoreApplication::quit(); });
    return result;
}

// Runs Daylayer's own shortcuts; returns false for the others, which are commands.
bool runBuiltIn(const QString& id, const QString& token, Palette& palette,
                CaptureController& capture, daylayer::app::Launcher& launcher) {
    namespace preferences = daylayer::app::preferences;
    if (id == u"toggle-palette") {
        palette.toggle(token);
    } else if (id == u"capture-screenshot") {
        if (preferences::screenshotEnabled()) {
            capture.begin(CaptureController::Mode::Screenshot, token);
        }
    } else if (id == u"capture-record") {
        if (preferences::recordingEnabled() || capture.isRecording()) {
            capture.begin(CaptureController::Mode::Record, token);
        }
    } else if (id == u"emoji" || id == u"clipboard") {
        // The picker's tabs, of extensions: the extension must be on.
        if (preferences::extensionOn(id == u"emoji" ? QStringLiteral("everyday") : id)) {
            launcher.openPicker(id, token);
        }
    } else {
        return false;
    }
    return true;
}
#endif

// Makes this process the running instance. If there is one already, asks it to show the app window
// unless `background`; the returned exit code then ends this process.
std::optional<int> becomeInstance(InstanceServer& server, bool background) {
    QString error;
    switch (server.listen(error)) {
    case InstanceServer::ListenResult::Listening:
        break;
    case InstanceServer::ListenResult::AlreadyRunning:
        return background ? 0 : sendRequest(Action::Open);
    case InstanceServer::ListenResult::Failed:
        QTextStream(stderr) << error << '\n';
        return 1;
    }
    return std::nullopt;
}

#ifdef Q_OS_LINUX
// The built-in shortcuts and those that the user gave to commands.
QList<daylayer::core::PaletteStore::Shortcut>
shortcutList(const daylayer::core::PaletteStore& store) {
    namespace preferences = daylayer::app::preferences;
    QList<daylayer::core::PaletteStore::Shortcut> all;
    for (const preferences::BuiltInShortcut& builtIn : preferences::builtInShortcuts()) {
        const QString keys = preferences::shortcutKeys(builtIn);
        if (!keys.isEmpty()) {
            all.append({.id = builtIn.id, .title = builtIn.description, .keys = keys});
        }
    }
    return all + store.shortcuts();
}

QList<daylayer::platform::GlobalShortcuts::Shortcut>
portalList(const QList<daylayer::core::PaletteStore::Shortcut>& shortcuts) {
    QList<daylayer::platform::GlobalShortcuts::Shortcut> all;
    for (const auto& shortcut : shortcuts) {
        all.append({.id = shortcut.id,
                    .description = shortcut.title,
                    .preferredTrigger = daylayer::core::portalTrigger(shortcut.keys)});
    }
    return all;
}

// What the global keys need. They go through the companion when it runs, otherwise through the
// portal (ADR 0014).
struct ShortcutParts {
    daylayer::platform::GlobalShortcuts* shortcuts;
    daylayer::app::Companion* companion;
    const QDBusServiceWatcher* companionWatcher;
    daylayer::core::PaletteStore* store;
    Palette* palette;
    CaptureController* capture;
    daylayer::app::Launcher* launcher;
    SettingsWindow* settings;
    std::function<void(const QString&, const QString&)> runCommand;
};

void setUpShortcuts(const ShortcutParts& keys) {
    using daylayer::app::Companion;
    using daylayer::platform::GlobalShortcuts;
    GlobalShortcuts& shortcuts = *keys.shortcuts;
    Companion& companion = *keys.companion;
    SettingsWindow& settings = *keys.settings;
    daylayer::core::PaletteStore& store = *keys.store;
    const auto activate = [keys](const QString& id, const QString& token) {
        if (!runBuiltIn(id, token, *keys.palette, *keys.capture, *keys.launcher) &&
            !keys.store->keysOf(id).isEmpty()) {
            keys.runCommand(id, token);
        }
    };
    const auto bindThroughPortal = [&shortcuts, &settings, &store] {
        settings.setShortcuts({});
        shortcuts.rebind(portalList(shortcutList(store)));
    };
    // While the extension is turned on but not running, the keys wait for it: GNOME starts it
    // after Daylayer at login, and stops it on the lock screen. Going through the portal
    // meanwhile makes GNOME ask for the keys again. Only an extension that has not come some time
    // after Daylayer started leaves them to the portal.
    constexpr auto kCompanionWait = std::chrono::seconds(15);
    auto* startWait = new QTimer(&companion);
    startWait->setSingleShot(true);
    startWait->start(kCompanionWait);
    auto ran = std::make_shared<bool>(false);
    const auto bindShortcuts = [&shortcuts, &companion, &settings, &store, bindThroughPortal,
                                startWait, ran] {
        if (Companion::isRunning()) {
            *ran = true;
            shortcuts.stop();
            companion.grabKeys(shortcutList(store));
        } else if (!Companion::isTurnedOn() || (!*ran && !startWait->isActive())) {
            bindThroughPortal();
        } else {
            settings.setShortcuts({}, true); // Changed in Daylayer; the extension takes them.
        }
    };
    QObject::connect(startWait, &QTimer::timeout, bindShortcuts);
    QObject::connect(&shortcuts, &GlobalShortcuts::activated, activate);
    QObject::connect(&companion, &Companion::keyPressed, activate);
    QObject::connect(&shortcuts, &GlobalShortcuts::ready, [&settings](const QVariantMap& triggers) {
        settings.setShortcuts(triggers);
        for (auto it = triggers.cbegin(); it != triggers.cend(); ++it) {
            QTextStream(stdout) << "Global shortcut " << it.key() << ": " << it->toString() << '\n';
        }
    });
    QObject::connect(&shortcuts, &GlobalShortcuts::unavailable, [](const QString& reason) {
        QTextStream(stdout) << "No global shortcut (" << reason
                            << "). Bind 'daylayer toggle' in the desktop "
                               "keyboard settings instead.\n";
    });
    QObject::connect(&companion, &Companion::keysGrabbed,
                     [&settings, &store](const QStringList& taken) {
                         QVariantMap accelerators;
                         for (const auto& shortcut : shortcutList(store)) {
                             if (!taken.contains(shortcut.id)) {
                                 accelerators.insert(
                                     shortcut.id, daylayer::core::gnomeAccelerator(shortcut.keys));
                             }
                         }
                         settings.setShortcuts(accelerators, true, taken);
                     });
    QObject::connect(&companion, &Companion::keysRefused, bindThroughPortal);
    QObject::connect(&keys.palette->model(), &daylayer::app::PaletteModel::shortcutsChanged,
                     bindShortcuts);
    QObject::connect(&settings, &SettingsWindow::builtInKeysChanged, bindShortcuts);
    QObject::connect(keys.companionWatcher, &QDBusServiceWatcher::serviceOwnerChanged,
                     bindShortcuts);
    bindShortcuts();
}
#endif

} // namespace

int main(int argc, char* argv[]) {
    QElapsedTimer startup;
    startup.start();

    // The hotkey fallback path: no GUI connection, just one socket request.
    const std::span args(argv, static_cast<std::size_t>(argc));
    if (args.size() == 2 && std::string_view(args[1]) == "toggle") {
        const QCoreApplication app(argc, argv);
        return sendRequest(Action::Toggle);
    }
    if (args.size() == 3 && std::string_view(args[1]) == "run") {
        const QCoreApplication app(argc, argv);
        return sendRequest(Action::Run, QString::fromLocal8Bit(args[2]));
    }

    configureRendering();
    // Before the application exists, so Qt registers the app ID with the portal before its
    // platform theme makes the first portal call.
    QGuiApplication::setDesktopFileName(QStringLiteral(DAYLAYER_APP_ID));
    const QGuiApplication app(argc, argv);
    useInterfaceFont();
    // Resident app: closing a capture overlay or the recording bar must not end the process.
    QGuiApplication::setQuitOnLastWindowClosed(false);
    // Settings go to ~/.config/daylayer/daylayer.conf.
    QCoreApplication::setOrganizationName(QStringLiteral("daylayer"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("daylayer.io"));
    QCoreApplication::setApplicationName(QStringLiteral("daylayer"));
    QCoreApplication::setApplicationVersion(QStringLiteral(DAYLAYER_VERSION));

#ifdef Q_OS_LINUX
    // Not for users: the resident process starts this one (see recording_toolbar.h).
    if (args.size() == 2 && std::string_view(args[1]) == "recording-toolbar") {
        QGuiApplication::setQuitOnLastWindowClosed(true);
        const daylayer::app::RecordingBackend toolbar;
        return QCoreApplication::exec();
    }
#endif

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Daylayer M0 prototype. Starts Daylayer and shows its window; "
                       "'daylayer toggle' shows or hides the palette and 'daylayer run <id>' "
                       "runs one of its commands."));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption benchOption(
        QStringLiteral("bench"),
        QStringLiteral("Measure palette show latency and idle memory, then exit."),
        QStringLiteral("rounds"), QString::number(kDefaultBenchRounds));
    parser.addOption(benchOption);
    const QCommandLineOption backgroundOption(
        QStringLiteral("background"),
        QStringLiteral("Start without showing a window, as when you log in."));
    parser.addOption(backgroundOption);
    parser.process(app);

    bool benchOk = true;
    const int benchRounds =
        parser.isSet(benchOption) ? parser.value(benchOption).toInt(&benchOk) : 0;
    if (parser.isSet(benchOption) && (!benchOk || benchRounds <= 0)) {
        QTextStream(stderr) << "--bench needs a positive number of rounds.\n";
        return 2;
    }

    InstanceServer server;
    if (benchRounds == 0) {
        if (const auto exitCode = becomeInstance(server, parser.isSet(backgroundOption))) {
            return *exitCode;
        }
    }

    daylayer::core::PaletteStore store(
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
        QStringLiteral("/daylayer/palette.json"));
    daylayer::app::Palette palette(store);
    if (!palette.load()) {
        QTextStream(stderr) << "Could not load the palette window.\n";
        return 1;
    }
#ifdef Q_OS_LINUX
    daylayer::app::Launcher launcher(palette, store);
#endif
    QObject::connect(&server, &InstanceServer::toggleRequested, &palette,
                     &daylayer::app::Palette::toggle);

    if (benchRounds > 0) {
        daylayer::app::startBenchmark(palette, benchRounds,
                                      static_cast<double>(startup.nsecsElapsed()) / 1.0e6);
        return QCoreApplication::exec();
    }

    QTextStream(stdout) << "Daylayer is running. Run 'daylayer toggle' to show the palette.\n";
#ifdef Q_OS_LINUX
    using daylayer::platform::GlobalShortcuts;
    QString portalError;
    if (!daylayer::platform::registerPortalApp(QStringLiteral(DAYLAYER_APP_ID), portalError)) {
        QTextStream(stdout) << "Could not register with the desktop portal: " << portalError
                            << '\n';
    }
    // The companion extension answers the program that has this name (ADR 0009).
    QDBusConnection::sessionBus().registerService(QStringLiteral(DAYLAYER_APP_ID));
    Studio studio(palette.engine());
    CaptureController capture(palette, studio, QStringLiteral(DAYLAYER_APP_ID));
    SettingsWindow settings(palette.engine(), QStringLiteral(DAYLAYER_APP_ID), palette.model(),
                            store);
    const auto listCommands = [&] {
        palette.model().setGroup(QStringLiteral("Daylayer"),
                                 moduleCommands(palette, capture, studio, settings),
                                 daylayer::app::PaletteModel::Home::Listed);
        palette.model().setGroup(QStringLiteral("Tools"), launcher.commands(),
                                 daylayer::app::PaletteModel::Home::Listed);
    };
    listCommands();
    QObject::connect(&palette, &Palette::aboutToShow, listCommands);
    const auto runCommand = [&palette, &launcher](const QString& id, const QString& token) {
        if (id == u"page.emoji" || id == u"page.clipboard" || id == u"page.snippets") {
            launcher.openPicker(id.sliced(5), token); // Its own window, from when it was a page.
            return;
        }
        // Pages open in the palette.
        const bool page = id.startsWith(u"page.");
        if (page) {
            palette.show(token);
        }
        if (!palette.model().runById(id) && !page) {
            palette.show(token);
        }
    };
    QObject::connect(&server, &InstanceServer::runRequested, runCommand);
    QObject::connect(&settings, &SettingsWindow::paletteWanted, &palette,
                     [&palette](const QString& text) {
                         palette.show({});
                         palette.search(text);
                     });
    QObject::connect(&server, &InstanceServer::openRequested, &settings,
                     [&settings](const QString& token) { settings.show(token); });

    GlobalShortcuts shortcuts({});
    const QDBusServiceWatcher companionWatcher(daylayer::app::Companion::busName(),
                                               QDBusConnection::sessionBus());
    setUpShortcuts({.shortcuts = &shortcuts,
                    .companion = &launcher.companion(),
                    .companionWatcher = &companionWatcher,
                    .store = &store,
                    .palette = &palette,
                    .capture = &capture,
                    .launcher = &launcher,
                    .settings = &settings,
                    .runCommand = runCommand});
    if (!parser.isSet(backgroundOption)) {
        settings.show({});
    }
#endif
    return QCoreApplication::exec();
}
