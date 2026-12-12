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
#include <QElapsedTimer>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QStandardPaths>
#include <QTextStream>

#include <functional>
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
                          settings.show({}, QStringLiteral("extensions"));
                      });
    result << command(QStringLiteral("app.quit"), QStringLiteral("Quit Daylayer"),
                      QStringLiteral("power"), {QStringLiteral("exit close")},
                      [] { QCoreApplication::quit(); });
    return result;
}

void connectShortcuts(daylayer::platform::GlobalShortcuts& shortcuts, Palette& palette,
                      CaptureController& capture, SettingsWindow& settings) {
    using daylayer::platform::GlobalShortcuts;
    namespace preferences = daylayer::app::preferences;
    QObject::connect(&shortcuts, &GlobalShortcuts::activated,
                     [&palette, &capture](const QString& id, const QString& token) {
                         if (id == u"toggle-palette") {
                             palette.toggle(token);
                         } else if (id == u"capture-screenshot" &&
                                    preferences::screenshotEnabled()) {
                             capture.begin(CaptureController::Mode::Screenshot, token);
                         } else if (id == u"capture-record" &&
                                    (preferences::recordingEnabled() || capture.isRecording())) {
                             capture.begin(CaptureController::Mode::Record, token);
                         }
                     });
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
QList<daylayer::platform::GlobalShortcuts::Shortcut>
shortcutList(const daylayer::core::PaletteStore& store) {
    QList<daylayer::platform::GlobalShortcuts::Shortcut> all{
        {.id = QStringLiteral("toggle-palette"),
         .description = QStringLiteral("Show or hide the Daylayer palette"),
         .preferredTrigger = QStringLiteral("CTRL+ALT+space")},
        {.id = QStringLiteral("capture-screenshot"),
         .description = QStringLiteral("Take a screenshot"),
         .preferredTrigger = QStringLiteral("CTRL+ALT+s")},
        {.id = QStringLiteral("capture-record"),
         .description = QStringLiteral("Start or stop screen recording"),
         .preferredTrigger = QStringLiteral("CTRL+ALT+r")},
    };
    for (const auto& shortcut : store.shortcuts()) {
        all.append({.id = shortcut.id,
                    .description = shortcut.title,
                    .preferredTrigger = daylayer::core::portalTrigger(shortcut.keys)});
    }
    return all;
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
    const auto runCommand = [&palette](const QString& id, const QString& token) {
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
    QObject::connect(&server, &InstanceServer::openRequested, &settings,
                     [&settings](const QString& token) { settings.show(token); });

    const auto allShortcuts = [&store] { return shortcutList(store); };
    GlobalShortcuts shortcuts(allShortcuts());
    QObject::connect(&palette.model(), &daylayer::app::PaletteModel::shortcutsChanged,
                     [&] { shortcuts.rebind(allShortcuts()); });
    QObject::connect(&shortcuts, &GlobalShortcuts::activated,
                     [&store, runCommand](const QString& id, const QString& token) {
                         if (!store.keysOf(id).isEmpty()) {
                             runCommand(id, token);
                         }
                     });
    connectShortcuts(shortcuts, palette, capture, settings);
    shortcuts.start();
    if (!parser.isSet(backgroundOption)) {
        settings.show({});
    }
#endif
    return QCoreApplication::exec();
}
