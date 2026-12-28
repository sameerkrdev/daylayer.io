// SPDX-License-Identifier: GPL-3.0-or-later
#include "benchmark.h"
#include "core/palette/palette_store.h"
#include "core/palette/trigger.h"

#ifdef Q_OS_LINUX
#include "ai/tools/tool_server.h"
#include "backup.h"
#include "bar_icons.h"
#include "capture_controller.h"
#include "core/browser/browser_setup.h"
#include "dev/dev_tools.h"
#include "extensions/extension_cli.h"
#include "launcher/browser_link.h"
#include "launcher/desktop_extras.h"
#include "launcher/launch.h"
#include "launcher/launcher.h"
#include "launcher/sources.h"
#include "media/media.h"
#include "platform/linux/global_shortcuts.h"
#include "platform/linux/portal.h"
#include "preferences.h"
#include "recording_toolbar.h"
#include "settings_window.h"
#include "smooth_scroll.h"
#include "studio.h"
#include "tray_icon.h"
#endif
#include "instance_server.h"
#include "palette.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

namespace {

using daylayer::app::InstanceServer;
using daylayer::core::Action;

constexpr int kDefaultBenchRounds = 50;
constexpr QLatin1StringView kOpenFile{"notes.open"}; // `daylayer notes <file>`.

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

int sendRequest(Action action, const QString& command = {}, const QStringList& typed = {}) {
    QString error;
    const auto arguments = daylayer::core::parseArguments(typed);
    if (!arguments) {
        QTextStream(stderr) << "Give what the command needs as name=value, each name once.\n";
        return 2;
    }
    if (action == Action::Run && !daylayer::core::isValidCommand(command)) {
        QTextStream(stderr) << "That is not the name of a command.\n";
        return 2;
    }
    if (!InstanceServer::send({.action = action,
                               .activationToken = qEnvironmentVariable("XDG_ACTIVATION_TOKEN"),
                               .command = command,
                               .arguments = *arguments},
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
    result.keywords = keywords;
    return result;
}

// The tools, the video editor and the image editor pass files to each other.
void connectMedia(daylayer::app::Media& media, Studio& studio,
                  const daylayer::app::Launcher& launcher) {
    QObject::connect(&media, &daylayer::app::Media::imageWanted, &studio, &Studio::openPath);
    QObject::connect(media.editor(), &daylayer::app::VideoEditor::pictureTaken, &studio,
                     [&studio](const QImage& picture) { studio.open(picture, {}); });
    QObject::connect(
        &studio, &Studio::mediaWanted, &media, [&media](const QString& page, const QString& path) {
            media.open(page, {}, path.isEmpty() ? QStringList() : QStringList{path}, {});
        });
    QObject::connect(&launcher, &daylayer::app::Launcher::mediaWanted, &media,
                     [&media](const QString& page, const QStringList& paths) {
                         media.open(page, {}, paths, {});
                     });
}

// What the palette lists for Daylayer's modules. Those turned off in Settings are left out.
QList<PaletteItem> moduleCommands(Palette& palette, CaptureController& capture, Studio& studio,
                                  daylayer::app::Media& media, daylayer::app::DevTools& tools,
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
    if (preferences::extensionOn(QStringLiteral("reader"))) {
        result << command(QStringLiteral("capture.read-text"),
                          QStringLiteral("Copy text from the screen"), QStringLiteral("text"),
                          {QStringLiteral("ocr extract recognise read qr code barcode scan")},
                          [&capture] { capture.begin(Mode::Text, {}); });
    }
    if (preferences::extensionOn(QStringLiteral("ruler"))) {
        result << command(QStringLiteral("capture.measure"), QStringLiteral("Measure the screen"),
                          QStringLiteral("horizontal"),
                          {QStringLiteral("ruler pixels size distance width height")},
                          [&capture] { capture.begin(Mode::Measure, {}); });
    }
    if (preferences::recordingEnabled()) {
        result << command(QStringLiteral("capture.record"), QStringLiteral("Record the screen"),
                          QStringLiteral("record"), {QStringLiteral("video stop recording")},
                          [&capture] { capture.begin(Mode::Record, {}); });
    }
    if (preferences::extensionOn(QStringLiteral("media"))) {
        const auto open = [&palette, &media](const QString& page, const QString& tool) {
            return [&palette, &media, page, tool] {
                palette.hide();
                media.open(page, tool, {}, {});
            };
        };
        result << command(QStringLiteral("media.tools"), QStringLiteral("Media tools"),
                          QStringLiteral("film"),
                          {QStringLiteral("convert compress resize trim merge gif mp3 mp4 pdf "
                                          "image video audio file")},
                          open(QStringLiteral("tools"), {}));
        result << command(QStringLiteral("media.editor"), QStringLiteral("Video editor"),
                          QStringLiteral("film"),
                          {QStringLiteral("edit cut timeline subtitles transitions")},
                          open(QStringLiteral("editor"), {}));
        result << command(QStringLiteral("media.download"), QStringLiteral("Download a video"),
                          QStringLiteral("backward"),
                          {QStringLiteral("youtube link mp3 save yt-dlp")},
                          open(QStringLiteral("tools"), QStringLiteral("download")));
    }
    const auto add = [&](const QString& page, const QString& title, const QString& icon,
                         const QString& words) {
        result << command(QStringLiteral("dev.") + page, title, icon, {words},
                          [&palette, &tools, page] {
                              palette.hide();
                              tools.open(page, {});
                          });
    };
    if (preferences::extensionOn(QStringLiteral("docker"))) {
        add(QStringLiteral("containers"), QStringLiteral("Docker monitor"), QStringLiteral("box"),
            QStringLiteral("developer containers images volumes logs"));
    }
    if (preferences::extensionOn(QStringLiteral("developer"))) {
        add(QStringLiteral("data"), QStringLiteral("Databases"), QStringLiteral("layers"),
            QStringLiteral("developer sql postgres mysql mariadb sqlite clickhouse redis mongodb "
                           "kafka query table"));
        add(QStringLiteral("requests"), QStringLiteral("Web requests"), QStringLiteral("link"),
            QStringLiteral("developer http api rest postman curl json"));
        add(QStringLiteral("cluster"), QStringLiteral("Kubernetes monitor"), QStringLiteral("grid"),
            QStringLiteral("developer kubectl pods deployments logs k8s"));
        add(QStringLiteral("text"), QStringLiteral("Regular expressions and texts"),
            QStringLiteral("text"),
            QStringLiteral("developer regex compare diff json jwt base64 hash"));
    }
    result << command(QStringLiteral("app.settings"), QStringLiteral("Daylayer settings"),
                      QStringLiteral("sliders"), {QStringLiteral("preferences shortcuts theme")},
                      [&palette, &settings] {
                          palette.hide();
                          settings.show({});
                      });
    result << command(QStringLiteral("app.extensions"), QStringLiteral("Turn features on or off"),
                      QStringLiteral("grid"), {QStringLiteral("enable extensions disable")},
                      [&palette, &settings] {
                          palette.hide();
                          settings.show({}, QStringLiteral("shortcuts"));
                      });
    result << command(QStringLiteral("app.widgets"), QStringLiteral("Manage the palette's cards"),
                      QStringLiteral("grid"), {QStringLiteral("widgets manage cards row")},
                      [&palette, &settings] {
                          palette.hide();
                          settings.show({}, QStringLiteral("manage-cards"));
                      });
    result << command(QStringLiteral("app.store"), QStringLiteral("Extension store"),
                      QStringLiteral("grid"), {QStringLiteral("add-ons plugins install develop")},
                      [&palette, &settings] {
                          palette.hide();
                          settings.show({}, QStringLiteral("extensions"));
                      });
    // Settings pages of their own.
    for (const auto& [page, title, icon, keywords] :
         {std::tuple{QStringLiteral("themes"), QStringLiteral("Theme studio"),
                     QStringLiteral("theme"), QStringLiteral("colours colors editor appearance")},
          std::tuple{QStringLiteral("gallery"), QStringLiteral("Theme gallery"),
                     QStringLiteral("theme"), QStringLiteral("ready themes colours colors look")},
          std::tuple{QStringLiteral("diagnostics"), QStringLiteral("Diagnostics"),
                     QStringLiteral("info"),
                     QStringLiteral("version portal session bug report support")},
          std::tuple{QStringLiteral("shortcuts"), QStringLiteral("Keyboard shortcuts"),
                     QStringLiteral("keyboard"), QStringLiteral("keys hotkeys alias short names")},
          std::tuple{QStringLiteral("launcher"), QStringLiteral("Launcher settings"),
                     QStringLiteral("sliders"), QStringLiteral("palette search fallback commands")},
          std::tuple{QStringLiteral("guide"), QStringLiteral("Guide"), QStringLiteral("info"),
                     QStringLiteral("help examples what can daylayer do")},
          std::tuple{QStringLiteral("backup"), QStringLiteral("Back up or restore"),
                     QStringLiteral("layers"), QStringLiteral("export import settings sync")},
          std::tuple{QStringLiteral("about"), QStringLiteral("About Daylayer"),
                     QStringLiteral("info"), QStringLiteral("version changelog licence news")}}) {
        result << command(QStringLiteral("app.") + page, title, icon, {keywords},
                          [&palette, &settings, page] {
                              palette.hide();
                              settings.show({}, page);
                          });
    }
    PaletteItem report = command(
        QStringLiteral("app.report"), QStringLiteral("Report a problem"), QStringLiteral("bell"),
        {QStringLiteral("bug feedback issue feature request github")}, [&palette, &settings] {
            palette.hide();
            settings.reportProblem();
        });
    report.subtitle = QStringLiteral("Opens the project's issue page in your browser");
    result << report;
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
        if (preferences::extensionOn(id)) {
            launcher.openPicker(id, token);
        }
    } else if (id == u"read-text") {
        if (preferences::extensionOn(QStringLiteral("reader"))) {
            capture.begin(CaptureController::Mode::Text, token);
        }
    } else if (id == u"dictate") {
        launcher.dictate(token);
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
shortcutList(const daylayer::core::PaletteStore& store, bool all = true) {
    namespace preferences = daylayer::app::preferences;
    using daylayer::app::Launcher;
    // Of a feature that is off, unless `all`: such keys belong to the other apps.
    const auto wanted = [all](const QString& id) {
        const QString feature = Launcher::featureOf(id);
        return all || feature.isEmpty() || preferences::extensionOn(feature) ||
               std::ranges::any_of(std::array{"desktops", "gestures"}, [&id](const char* other) {
                   const QString name = QString::fromLatin1(other);
                   return preferences::extensionOn(name) && Launcher::belongsTo(id, name);
               });
    };
    QList<daylayer::core::PaletteStore::Shortcut> list;
    for (const preferences::BuiltInShortcut& builtIn : preferences::builtInShortcuts()) {
        const QString keys = preferences::shortcutKeys(builtIn);
        if (!keys.isEmpty() && wanted(builtIn.command)) {
            list.append({.id = builtIn.id, .title = builtIn.description, .keys = keys});
        }
    }
    for (const auto& shortcut : store.shortcuts()) {
        if (wanted(shortcut.id)) {
            list.append(shortcut);
        }
    }
    return list;
}

QList<daylayer::platform::GlobalShortcuts::Shortcut>
portalList(const QList<daylayer::core::PaletteStore::Shortcut>& shortcuts) {
    QList<daylayer::platform::GlobalShortcuts::Shortcut> all;
    for (const auto& shortcut : shortcuts) {
        if (!daylayer::core::keySteps(shortcut.keys).second.isEmpty()) {
            continue; // The portal knows no pairs; they need the companion.
        }
        all.append({.id = shortcut.id,
                    .description = shortcut.title,
                    // The portal has no name for Hyper: the desktop asks for other keys.
                    .preferredTrigger = shortcut.keys.contains(QStringLiteral("Hyper"))
                                            ? QString()
                                            : daylayer::core::portalTrigger(shortcut.keys)});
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

// NOLINTNEXTLINE(readability-function-cognitive-complexity): one connection after the other.
void setUpShortcuts(const ShortcutParts& keys) {
    using daylayer::app::Companion;
    using daylayer::platform::GlobalShortcuts;
    GlobalShortcuts& shortcuts = *keys.shortcuts;
    Companion& companion = *keys.companion;
    SettingsWindow& settings = *keys.settings;
    daylayer::core::PaletteStore& store = *keys.store;
    const auto activate = [keys](const QString& id, const QString& token) {
        if (id == QLatin1StringView("meeting")) { // A click on it in the top bar (NOT-081).
            keys.runCommand(QStringLiteral("page.schedule"), token);
            return;
        }
        if (id == QLatin1StringView("monitor")) { // A click on its numbers there (SYS-103).
            keys.runCommand(QStringLiteral("page.monitor"), token);
            return;
        }
        // Or the user gave it to a gesture or a corner of the screen, which need no keys.
        if (runBuiltIn(id, token, *keys.palette, *keys.capture, *keys.launcher) ||
            (keys.store->keysOf(id).isEmpty() && !keys.launcher->desktopParts().runs(id))) {
            return;
        }
        const auto run = [keys, id, token] { keys.runCommand(id, token); };
        if (!keys.launcher->toggleApp(id, run)) {
            run();
        }
    };
    // The desktop may ask the user each time, so only for a new list.
    auto bound = std::make_shared<std::optional<QList<GlobalShortcuts::Shortcut>>>();
    const auto bindThroughPortal = [&shortcuts, &settings, &store, bound] {
        const QList<GlobalShortcuts::Shortcut> list = portalList(shortcutList(store));
        if (*bound != list) {
            *bound = list;
            settings.setShortcuts({});
            shortcuts.rebind(list);
        }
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
    const daylayer::app::FrontWatch& front = keys.launcher->frontWatch();
    const daylayer::app::PaletteModel& model = keys.palette->model();
    const auto bindShortcuts = [&shortcuts, &companion, &settings, &store, &front, &model,
                                bindThroughPortal, startWait, ran, bound] {
        if (Companion::isRunning()) {
            *ran = true;
            shortcuts.stop();
            (*bound).reset();
            // None while an app fills the screen, if the user wants that (SYS-062).
            companion.grabKeys(front.keysRest() || model.recordingKeys()
                                   ? QList<daylayer::core::PaletteStore::Shortcut>()
                                   : shortcutList(store, false));
        } else if (!Companion::isTurnedOn() || (!*ran && !startWait->isActive())) {
            bindThroughPortal();
        } else {
            settings.setShortcuts({}, true); // Changed in Daylayer; the extension takes them.
        }
    };
    QObject::connect(startWait, &QTimer::timeout, bindShortcuts);
    QObject::connect(&front, &daylayer::app::FrontWatch::keysRestChanged, bindShortcuts);
    QObject::connect(&shortcuts, &GlobalShortcuts::activated, activate);
    QObject::connect(&companion, &Companion::keyPressed, activate);
    QObject::connect(&shortcuts, &GlobalShortcuts::ready, [&settings](const QVariantMap& triggers) {
        settings.setShortcuts(triggers);
        for (auto it = triggers.cbegin(); it != triggers.cend(); ++it) {
            QTextStream(stdout) << "Global shortcut " << it.key() << ": " << it->toString() << '\n';
        }
    });
    QObject::connect(&shortcuts, &GlobalShortcuts::unavailable, [&settings](const QString& reason) {
        settings.setShortcutProblem(reason);
        QTextStream(stdout) << "No global shortcut (" << reason
                            << "). Bind 'daylayer toggle' in the desktop "
                               "keyboard settings instead.\n";
    });
    QObject::connect(
        &companion, &Companion::keysGrabbed, [&settings, &store](const QStringList& taken) {
            QVariantMap accelerators;
            for (const auto& shortcut : shortcutList(store)) {
                if (!taken.contains(shortcut.id)) {
                    const bool pair = !daylayer::core::keySteps(shortcut.keys).second.isEmpty();
                    accelerators.insert(shortcut.id,
                                        pair ? shortcut.keys
                                             : daylayer::core::gnomeAccelerator(shortcut.keys));
                }
            }
            settings.setShortcuts(accelerators, true, taken);
        });
    QObject::connect(&companion, &Companion::keysRefused, bindThroughPortal);
    QObject::connect(&keys.palette->model(), &daylayer::app::PaletteModel::shortcutsChanged,
                     bindShortcuts);
    QObject::connect(&model, &daylayer::app::PaletteModel::recordingKeysChanged, [bindShortcuts] {
        if (Companion::isRunning()) { // The portal would ask the user again.
            bindShortcuts();
        }
    });
    QObject::connect(&settings, &SettingsWindow::shortcutWaitChanged, bindShortcuts);
    QObject::connect(&settings, &SettingsWindow::shortcutsWanted, [bindShortcuts, bound] {
        (*bound).reset();
        bindShortcuts();
    });
    QObject::connect(keys.companionWatcher, &QDBusServiceWatcher::serviceOwnerChanged,
                     bindShortcuts);
    QObject::connect(keys.companionWatcher, &QDBusServiceWatcher::serviceOwnerChanged, &settings,
                     &SettingsWindow::companionChanged);
    bindShortcuts();
}

// Runs a command from a shortcut or from `daylayer run`.
void runById(daylayer::app::Palette& palette, daylayer::app::Launcher& launcher, const QString& id,
             const QString& token) {
    if (launcher.openOwnWindow(id, token)) {
        return;
    }
    if (id.startsWith(u"notes.")) {
        launcher.notes().run(id, token); // A window of its own, which needs the token.
        return;
    }
    // Pages open in the palette.
    const bool page = id.startsWith(u"page.") || id.startsWith(u"ext:");
    if (page) {
        palette.show(token);
    }
    if (!palette.model().runById(id) && !page) {
        palette.show(token);
    }
}
#endif

// For the commands that only ask the Daylayer that runs already: what to exit with.
std::optional<int> onlyAsks(int& argc, char** argv) {
    // The hotkey fallback path: no GUI connection, just one socket request.
    const std::span args(argv, static_cast<std::size_t>(argc));
    if (args.size() == 2 && std::string_view(args[1]) == "toggle") {
        const QCoreApplication app(argc, argv);
        return sendRequest(Action::Toggle);
    }
#ifdef Q_OS_LINUX
    if (args.size() == 2 && std::string_view(args[1]) == "mcp") {
        const QCoreApplication app(argc, argv);
        return daylayer::app::runToolProxy();
    }
    // What a browser starts for Daylayer's extension (ADR 0035). It cannot name the command itself.
    const bool named = args.size() >= 2 && std::string_view(args[1]) == "browser-host";
    QStringList given;
    for (const char* arg : args.subspan(std::min<std::size_t>(named ? 2U : 1U, args.size()))) {
        given << QString::fromLocal8Bit(arg);
    }
    const auto call = daylayer::core::browserCall(given);
    if (named || call != daylayer::core::BrowserCall::None) {
        if (call != daylayer::core::BrowserCall::Ours) {
            QTextStream(stderr) << "Only Daylayer's browser extension may use this.\n";
            return 1;
        }
        const QCoreApplication app(argc, argv);
        return daylayer::app::runBrowserHost();
    }
#endif
#ifdef Q_OS_LINUX
    if (args.size() >= 2 && std::string_view(args[1]) == "extension") {
        const QCoreApplication app(argc, argv);
        QStringList typed;
        for (const char* arg : args.subspan(2)) {
            typed << QString::fromLocal8Bit(arg);
        }
        return daylayer::app::runExtensionTool(typed);
    }
#endif
    if (args.size() >= 3 && std::string_view(args[1]) == "run") {
        const QCoreApplication app(argc, argv);
        QStringList typed;
        for (const char* arg : args.subspan(3)) {
            typed << QString::fromLocal8Bit(arg);
        }
        return sendRequest(Action::Run, QString::fromLocal8Bit(args[2]), typed);
    }
    if (args.size() == 3 && std::string_view(args[1]) == "notes") {
        const QCoreApplication app(argc, argv);
        // Daylayer runs in another folder.
        const QString file = QFileInfo(QString::fromLocal8Bit(args[2])).absoluteFilePath();
        return sendRequest(Action::Run, kOpenFile, {QStringLiteral("file=") + file});
    }
    return std::nullopt;
}

} // namespace

int main(int argc, char* argv[]) {
    QElapsedTimer startup;
    startup.start();

    if (const auto exitCode = onlyAsks(argc, argv)) {
        return *exitCode;
    }
    const std::span args(argv, static_cast<std::size_t>(argc));

    configureRendering();
    daylayer::app::SmoothScroll::smoothWheel();
    // Before the application exists, so Qt registers the app ID with the portal before its
    // platform theme makes the first portal call.
    QGuiApplication::setDesktopFileName(QStringLiteral(DAYLAYER_APP_ID));
    const QGuiApplication app(argc, argv);
    useInterfaceFont();
    daylayer::app::SmoothScroll smoothScroll;
    QCoreApplication::instance()->installEventFilter(&smoothScroll);
    // Resident app: closing a capture overlay or the recording bar must not end the process.
    QGuiApplication::setQuitOnLastWindowClosed(false);
    // Settings go to ~/.config/daylayer/daylayer.conf.
    QCoreApplication::setOrganizationName(QStringLiteral("daylayer"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("daylayer.io"));
    QCoreApplication::setApplicationName(QStringLiteral("daylayer"));
    QCoreApplication::setApplicationVersion(QStringLiteral(DAYLAYER_VERSION));

#ifdef Q_OS_LINUX
    daylayer::app::preferences::joinClipboardSwitches(); // Before QML reads them.
    daylayer::app::preferences::splitEveryday();
    daylayer::app::preferences::splitTranslate();
    daylayer::app::preferences::splitSnippets();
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
                       "runs one of its commands. 'daylayer notes <file>' opens a text "
                       "file. 'daylayer mcp' is for other AI programs, and "
                       "'daylayer extension' for those who write extensions."));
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
    // Two letters that start few names, so that they get in the way of nothing.
    store.setReadyAliases({{QStringLiteral("page.clipboard"), QStringLiteral("cb")},
                           {QStringLiteral("capture.screenshot"), QStringLiteral("ss")},
                           {QStringLiteral("capture.record"), QStringLiteral("sr")},
                           {QStringLiteral("palette.pick-color"), QStringLiteral("cp")},
                           {QStringLiteral("page.files"), QStringLiteral("fs")},
                           {QStringLiteral("page.focus"), QStringLiteral("ft")},
                           {QStringLiteral("page.links"), QStringLiteral("ql")},
                           {QStringLiteral("page.processes"), QStringLiteral("ps")},
                           {QStringLiteral("notes.new"), QStringLiteral("nn")},
                           {QStringLiteral("app.shortcuts"), QStringLiteral("ks")}});
    daylayer::app::Palette palette(store);
    if (!palette.load()) {
        QTextStream(stderr) << "Could not load the palette window.\n";
        return 1;
    }
#ifdef Q_OS_LINUX
    if (benchRounds == 0) {
        // The companion extension answers only the program that has this name (ADR 0009), and the
        // parts of the launcher call it as soon as they are made.
        QDBusConnection::sessionBus().registerService(QStringLiteral(DAYLAYER_APP_ID));
    }
    daylayer::app::Launcher launcher(palette, store);
    palette.setAi(&launcher.ai());
    std::optional<daylayer::app::ToolServer> toolServer;
    if (benchRounds == 0) { // Otherwise another Daylayer may have its socket.
        toolServer.emplace(*launcher.ai().tools());
        launcher.browser().start();
    }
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
    Studio studio(palette.engine());
    daylayer::app::Media media(palette.engine());
    connectMedia(media, studio, launcher);
    daylayer::app::DevTools tools(palette.engine());
    CaptureController capture(palette, studio, QStringLiteral(DAYLAYER_APP_ID));
    daylayer::app::Backup backup(palette.engine(), store, palette.model(), launcher);
    SettingsWindow settings(palette.engine(), QStringLiteral(DAYLAYER_APP_ID), palette.model(),
                            launcher.calendar(), store, backup);
    settings.setAi(&launcher.ai());
    settings.setLauncher(&launcher);
    settings.setTiling(&launcher.tiling());
    settings.setLook(&launcher.look());
    settings.setDesktopParts(&launcher.desktopParts());
    settings.setMonitor(&launcher.monitor());
    settings.setDesktopWidgets(&launcher.desktopWidgets());
    QObject::connect(&launcher.desktopWidgets(), &daylayer::app::DesktopWidgets::settingsWanted,
                     &settings, [&settings](const QString& token) {
                         settings.show(token, QStringLiteral("desktopWidgets"));
                     });
    QObject::connect(&launcher, &daylayer::app::Launcher::sitesChanged, &settings,
                     &SettingsWindow::sitesChanged);
    settings.setBrowser(&launcher.browser());
    daylayer::app::ExtensionStore extensionStore(launcher.extensions());
    settings.setExtensions(&launcher.extensions(), &extensionStore);
    QObject::connect(&backup, &daylayer::app::Backup::restored, &launcher, [&palette, &launcher] {
        launcher.readAgain(); // Its settings follow with DesktopExtras::settingsChanged().
        emit palette.model().shortcutsChanged();
    });
    QObject::connect(&palette.model(), &daylayer::app::PaletteModel::settingsWanted, &settings,
                     [&settings](const QString& id) {
                         const QString feature = daylayer::app::Launcher::featureOf(id);
                         settings.showFeature(feature);
                     });
    palette.model().setOwners(&daylayer::app::Launcher::featureOf);
    const auto listCommands = [&] {
        palette.model().setGroup(QStringLiteral("Daylayer"),
                                 moduleCommands(palette, capture, studio, media, tools, settings),
                                 daylayer::app::PaletteModel::Home::Listed);
        palette.model().setGroup(QStringLiteral("Tools"), launcher.commands(),
                                 daylayer::app::PaletteModel::Home::Listed);
    };
    listCommands();
    QObject::connect(&palette, &Palette::aboutToShow, listCommands);
    const auto runCommand = [&palette, &launcher](const QString& id, const QString& token) {
        runById(palette, launcher, id, token);
    };
    QObject::connect(
        &server, &InstanceServer::runRequested, &palette,
        [&palette, &launcher, runCommand](
            const QString& id, const QMap<QString, QString>& arguments, const QString& token) {
            if (id == kOpenFile) {
                launcher.notes().showPath(arguments.value(QStringLiteral("file")), token);
                return;
            }
            if (arguments.isEmpty()) {
                runCommand(id, token);
                return;
            }
            const QString problem =
                palette.model().runWith(id, arguments, [&palette, &token] { palette.show(token); });
            if (!problem.isEmpty()) {
                daylayer::app::launch::notify(QStringLiteral("Daylayer: %1").arg(id), problem);
            }
        });
    QObject::connect(&settings, &SettingsWindow::paletteWanted, &palette,
                     [&palette](const QString& text) {
                         palette.show({});
                         palette.search(text);
                     });
    QObject::connect(&launcher, &daylayer::app::Launcher::settingsWanted, &settings,
                     [&settings](const QString& feature) { settings.show({}, feature); });
    const auto showReading = [&palette, &launcher](const daylayer::app::Reading& reading) {
        palette.show({});
        launcher.showReading(QStringLiteral("Text in the picture"), reading);
    };
    QObject::connect(&capture, &CaptureController::pictureRead, showReading);
    QObject::connect(&launcher, &daylayer::app::Launcher::pictureWanted, &capture,
                     &CaptureController::lookFor);
    QObject::connect(&capture, &CaptureController::pictureForAi, &launcher.ai(),
                     &daylayer::app::Ai::takeScreen);
    QObject::connect(&studio, &Studio::pictureRead, showReading);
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
    daylayer::app::TrayIcon tray(
        {.id = QStringLiteral("daylayer"),
         .title = QStringLiteral("Daylayer"),
         .icon = QStringLiteral(DAYLAYER_APP_ID)},
        [&palette](const QString& token) { palette.toggle(token); },
        [&palette, &settings] {
            return QList<daylayer::app::TrayIcon::Entry>{
                {.title = QStringLiteral("Open the palette"),
                 .run = [&palette](const QString& token) { palette.show(token); }},
                {.title = QStringLiteral("Settings"),
                 .run = [&settings](const QString& token) { settings.show(token); }},
                {.title = QStringLiteral("Quit Daylayer"),
                 .run = [](const QString&) { QCoreApplication::quit(); }}};
        });
    daylayer::app::BarIcons barIcons(launcher, [&palette, &capture, &launcher, runCommand](
                                                   const QString& id, const QString& token) {
        if (!runBuiltIn(id, token, palette, capture, launcher)) {
            runCommand(id, token);
        }
    });
    const auto showTray = [&tray, &barIcons] {
        tray.setWanted(daylayer::app::preferences::trayIcon());
        barIcons.update();
    };
    showTray();
    if (auto* extras = palette.engine().singletonInstance<daylayer::app::DesktopExtras*>(
            "Daylayer", "DesktopExtras")) {
        QObject::connect(extras, &daylayer::app::DesktopExtras::settingsChanged, showTray);
        // A feature that was turned on or off: its commands and keys, on open pages too.
        QObject::connect(extras, &daylayer::app::DesktopExtras::settingsChanged, &palette,
                         [&palette, listCommands] {
                             listCommands();
                             emit palette.model().shortcutsChanged();
                         });
    }
    if (!parser.isSet(backgroundOption)) {
        settings.show({});
    }
#endif
    return QCoreApplication::exec();
}
