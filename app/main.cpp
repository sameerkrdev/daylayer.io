// SPDX-License-Identifier: GPL-3.0-or-later
#include "benchmark.h"
#include "core/commands/command_registry.h"
#include "instance_server.h"
#include "palette.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTextStream>

#include <span>
#include <string_view>

namespace {

using daylayer::app::InstanceServer;

constexpr int kDefaultBenchRounds = 50;

// shortcut: placeholder commands so the M0 palette has something to filter. The ids use the
// "prototype." prefix because they are not stable; replace them as real modules land.
daylayer::core::CommandRegistry prototypeCommands() {
    daylayer::core::CommandRegistry registry;
    const QString keywords = QStringLiteral("prototype");
    registry.add({.id = QStringLiteral("prototype.screenshot"),
                  .module = QStringLiteral("CAP"),
                  .title = QStringLiteral("Take screenshot"),
                  .keywords = {QStringLiteral("capture"), keywords}});
    registry.add({.id = QStringLiteral("prototype.record"),
                  .module = QStringLiteral("REC"),
                  .title = QStringLiteral("Record screen"),
                  .keywords = {QStringLiteral("video"), keywords}});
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

int sendToggle() {
    QString error;
    if (!InstanceServer::sendToggle(qEnvironmentVariable("XDG_ACTIVATION_TOKEN"), error)) {
        QTextStream(stderr) << error << '\n';
        return 1;
    }
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    QElapsedTimer startup;
    startup.start();

    // The hotkey fallback path: no GUI connection, just one socket request.
    const std::span args(argv, static_cast<std::size_t>(argc));
    if (args.size() == 2 && std::string_view(args[1]) == "toggle") {
        const QCoreApplication app(argc, argv);
        return sendToggle();
    }

    configureRendering();
    const QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("daylayer"));
    QCoreApplication::setApplicationVersion(QStringLiteral(DAYLAYER_VERSION));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Daylayer M0 prototype. Run once to start; then 'daylayer toggle' shows "
                       "or hides the palette."));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption benchOption(
        QStringLiteral("bench"),
        QStringLiteral("Measure palette show latency and idle memory, then exit."),
        QStringLiteral("rounds"), QString::number(kDefaultBenchRounds));
    parser.addOption(benchOption);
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
        QString error;
        switch (server.listen(error)) {
        case InstanceServer::ListenResult::Listening:
            break;
        case InstanceServer::ListenResult::AlreadyRunning:
            return sendToggle();
        case InstanceServer::ListenResult::Failed:
            QTextStream(stderr) << error << '\n';
            return 1;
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
    } else {
        QTextStream(stdout) << "Daylayer is running. Run 'daylayer toggle' to show the palette.\n";
    }
    return QCoreApplication::exec();
}
