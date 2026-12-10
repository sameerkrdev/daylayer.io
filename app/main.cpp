// SPDX-License-Identifier: GPL-3.0-or-later
#include "benchmark.h"
#include "core/commands/command_registry.h"

#ifdef Q_OS_LINUX
#include "capture_controller.h"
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
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTextStream>

#include <optional>
#include <span>
#include <string_view>

namespace {

using daylayer::app::InstanceServer;
using daylayer::core::Action;

constexpr int kDefaultBenchRounds = 50;

// shortcut: placeholder commands so the M0 palette has something to filter. The ids use the
// "prototype." prefix because they are not stable; replace them as real modules land.
daylayer::core::CommandRegistry prototypeCommands() {
    daylayer::core::CommandRegistry registry;
    const QString keywords = QStringLiteral("prototype");
    registry.add({.id = QStringLiteral("capture.screenshot"),
                  .module = QStringLiteral("CAP"),
                  .title = QStringLiteral("Take screenshot"),
                  .keywords = {QStringLiteral("capture"), QStringLiteral("snip")}});
    registry.add({.id = QStringLiteral("capture.open-image"),
                  .module = QStringLiteral("CAP"),
                  .title = QStringLiteral("Open an image in the editor"),
                  .keywords = {QStringLiteral("beautify"), QStringLiteral("frame"),
                               QStringLiteral("background"), QStringLiteral("annotate")}});
    registry.add({.id = QStringLiteral("capture.code"),
                  .module = QStringLiteral("CAP"),
                  .title = QStringLiteral("Code screenshot"),
                  .keywords = {QStringLiteral("snippet"), QStringLiteral("source"),
                               QStringLiteral("syntax"), QStringLiteral("highlight")}});
    registry.add({.id = QStringLiteral("capture.record"),
                  .module = QStringLiteral("REC"),
                  .title = QStringLiteral("Record screen"),
                  .keywords = {QStringLiteral("video"), QStringLiteral("stop recording")}});
    registry.add({.id = QStringLiteral("prototype.clipboard"),
                  .module = QStringLiteral("CLP"),
                  .title = QStringLiteral("Clipboard history"),
                  .keywords = {QStringLiteral("paste"), keywords}});
    registry.add({.id = QStringLiteral("prototype.note"),
                  .module = QStringLiteral("NOT"),
                  .title = QStringLiteral("New sticky note"),
                  .keywords = {QStringLiteral("memo"), keywords}});
    registry.add({.id = QStringLiteral("prototype.color"),
                  .module = QStringLiteral("SYS"),
                  .title = QStringLiteral("Pick color"),
                  .keywords = {QStringLiteral("eyedropper"), keywords}});
    registry.add({.id = QStringLiteral("prototype.awake"),
                  .module = QStringLiteral("SYS"),
                  .title = QStringLiteral("Keep awake"),
                  .keywords = {QStringLiteral("caffeine"), keywords}});
    registry.add({.id = QStringLiteral("prototype.rename"),
                  .module = QStringLiteral("FIL"),
                  .title = QStringLiteral("Batch rename files"),
                  .keywords = {QStringLiteral("files"), keywords}});
    registry.add({.id = QStringLiteral("app.settings"),
                  .module = QStringLiteral("App"),
                  .title = QStringLiteral("Daylayer settings"),
                  .keywords = {QStringLiteral("preferences"), QStringLiteral("shortcuts"),
                               QStringLiteral("theme")}});
    registry.add({.id = QStringLiteral("app.quit"),
                  .module = QStringLiteral("App"),
                  .title = QStringLiteral("Quit Daylayer"),
                  .keywords = {QStringLiteral("exit")}});
    return registry;
}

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

int sendRequest(Action action) {
    QString error;
    if (!InstanceServer::send(
            {.action = action, .activationToken = qEnvironmentVariable("XDG_ACTIVATION_TOKEN")},
            error)) {
        QTextStream(stderr) << error << '\n';
        return 1;
    }
    return 0;
}

#ifdef Q_OS_LINUX
// Modules turned off in the settings window leave the palette and ignore their shortcut.
bool moduleEnabled(const QString& module) {
    if (module == u"CAP") {
        return daylayer::app::preferences::screenshotEnabled();
    }
    if (module == u"REC") {
        return daylayer::app::preferences::recordingEnabled();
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

    configureRendering();
    // Before the application exists, so Qt registers the app ID with the portal before its
    // platform theme makes the first portal call.
    QGuiApplication::setDesktopFileName(QStringLiteral(DAYLAYER_APP_ID));
    const QGuiApplication app(argc, argv);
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
                       "'daylayer toggle' shows or hides the palette."));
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

    const daylayer::core::CommandRegistry registry = prototypeCommands();
    daylayer::app::Palette palette(registry);
    if (!palette.load()) {
        QTextStream(stderr) << "Could not load the palette window.\n";
        return 1;
    }
    QObject::connect(&server, &InstanceServer::toggleRequested, &palette,
                     &daylayer::app::Palette::toggle);

    if (benchRounds > 0) {
        daylayer::app::startBenchmark(palette, benchRounds,
                                      static_cast<double>(startup.nsecsElapsed()) / 1.0e6);
        return QCoreApplication::exec();
    }

    QTextStream(stdout) << "Daylayer is running. Run 'daylayer toggle' to show the palette.\n";
#ifdef Q_OS_LINUX
    using daylayer::app::CaptureController;
    using daylayer::platform::GlobalShortcuts;
    QString portalError;
    if (!daylayer::platform::registerPortalApp(QStringLiteral(DAYLAYER_APP_ID), portalError)) {
        QTextStream(stdout) << "Could not register with the desktop portal: " << portalError
                            << '\n';
    }
    using daylayer::app::SettingsWindow;
    namespace preferences = daylayer::app::preferences;
    daylayer::app::Studio studio(palette.engine());
    CaptureController capture(palette, studio, QStringLiteral(DAYLAYER_APP_ID));
    SettingsWindow settings(palette.engine(), QStringLiteral(DAYLAYER_APP_ID));
    palette.model().addAction(QStringLiteral("capture.screenshot"), [&capture] {
        capture.begin(CaptureController::Mode::Screenshot, {});
    });
    palette.model().addAction(QStringLiteral("capture.open-image"), [&palette, &studio] {
        palette.hide();
        studio.openFile();
    });
    palette.model().addAction(QStringLiteral("capture.code"), [&palette, &studio] {
        palette.hide();
        studio.openCode({});
    });
    palette.model().addAction(QStringLiteral("capture.record"),
                              [&capture] { capture.begin(CaptureController::Mode::Record, {}); });
    palette.model().addAction(QStringLiteral("app.settings"), [&palette, &settings] {
        palette.hide();
        settings.show({});
    });
    QObject::connect(&server, &InstanceServer::openRequested, &settings, &SettingsWindow::show);
    palette.model().setModuleFilter(moduleEnabled);

    GlobalShortcuts shortcuts({
        {.id = QStringLiteral("toggle-palette"),
         .description = QStringLiteral("Show or hide the Daylayer palette"),
         .preferredTrigger = QStringLiteral("CTRL+ALT+space")},
        {.id = QStringLiteral("capture-screenshot"),
         .description = QStringLiteral("Take a screenshot"),
         .preferredTrigger = QStringLiteral("CTRL+ALT+s")},
        {.id = QStringLiteral("capture-record"),
         .description = QStringLiteral("Start or stop screen recording"),
         .preferredTrigger = QStringLiteral("CTRL+ALT+r")},
    });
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
    shortcuts.start();
    if (!parser.isSet(backgroundOption)) {
        settings.show({});
    }
#endif
    return QCoreApplication::exec();
}
