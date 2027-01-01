// SPDX-License-Identifier: GPL-3.0-or-later
#include "companion.h"

#include "core/palette/trigger.h"
#include "core/window/tiling.h"
#include "launch.h"
#include "preferences.h"
#include "sources.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDebug>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>
#include <QSet>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <optional>
#include <tuple>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using sources::tr;
using After = PaletteAction::After;

const QString kName = u"io.daylayer.Companion"_s;
const QString kPath = u"/io/daylayer/Companion"_s;
const QString kUuid = u"companion@daylayer.io"_s;

QDBusMessage companionCall(const QString& method) {
    QDBusMessage call = QDBusMessage::createMethodCall(kName, kPath, kName, method);
    call.setAutoStartService(false);
    return call;
}

QRect rectOf(const QJsonValue& value) {
    const QJsonObject o = value.toObject();
    return {o.value(u"x"_s).toInt(), o.value(u"y"_s).toInt(), o.value(u"width"_s).toInt(),
            o.value(u"height"_s).toInt()};
}

QString perform(uint window, const QString& what) {
    return Companion::act(window, what);
}

Companion::Window readWindow(const QJsonObject& window) {
    return {.id = static_cast<uint>(window.value(u"id"_s).toInteger()),
            .title = window.value(u"title"_s).toString(),
            .app = window.value(u"app"_s).toString(),
            .appId = window.value(u"appId"_s).toString(),
            .process = window.value(u"pid"_s).toInteger(),
            .frame = rectOf(window.value(u"frame"_s)),
            .screen = window.value(u"screen"_s).toInt(),
            .here = window.value(u"here"_s).toBool(),
            .minimized = window.value(u"minimized"_s).toBool(),
            .maximized = window.value(u"maximized"_s).toBool(),
            .dialog = window.value(u"dialog"_s).toBool(),
            .belongs = window.value(u"belongs"_s).toBool(),
            .desktop = window.value(u"workspace"_s).toInt(),
            .above = window.value(u"above"_s).toBool(),
            .everywhere = window.value(u"everywhere"_s).toBool()};
}

// The connector of the screen at `place`, as Qt knows it; otherwise its number.
QString screenName(const QRect& place, qsizetype number) {
    for (const QScreen* screen : QGuiApplication::screens()) {
        if (screen->geometry().topLeft() == place.topLeft()) {
            return screen->name();
        }
    }
    return QString::number(number);
}

struct Operation {
    const char* what;
    const char* title;
    const char* icon; // Of Icon.qml; empty for a drawing of the place.
    const char16_t* keywords;
    After after = After::Hide;
    bool global = false; // Needs no window.
};

QString iconOf(const Operation& operation) {
    if (*operation.icon != '\0') {
        return QString::fromLatin1(operation.icon);
    }
    const QRectF part =
        core::windowPart(QString::fromLatin1(operation.what)).value_or(QRectF(0, 0, 1, 1));
    return u"place:%1,%2,%3,%4"_s.arg(part.x()).arg(part.y()).arg(part.width()).arg(part.height());
}

const QList<Operation>& operations() {
    // NOLINTBEGIN(modernize-use-designated-initializers): a table.
    static const QList<Operation> list{
        {"left", "Left half", "", u"tile snap cycle"},
        {"right", "Right half", "", u"tile snap cycle"},
        {"top", "Top half", "", u"tile snap cycle"},
        {"bottom", "Bottom half", "", u"tile snap cycle"},
        {"center-half", "Centre half", "", u"tile center middle column"},
        {"top-left", "Top left quarter", "", u"tile corner"},
        {"top-right", "Top right quarter", "", u"tile corner"},
        {"bottom-left", "Bottom left quarter", "", u"tile corner"},
        {"bottom-right", "Bottom right quarter", "", u"tile corner"},
        {"left-third", "Left third", "", u"tile"},
        {"center-third", "Middle third", "", u"tile center"},
        {"right-third", "Right third", "", u"tile"},
        {"left-two-thirds", "Left two thirds", "", u"tile"},
        {"center-two-thirds", "Middle two thirds", "", u"tile center"},
        {"right-two-thirds", "Right two thirds", "", u"tile"},
        {"top-third", "Top third", "", u"tile vertical row"},
        {"middle-third", "Middle third by height", "", u"tile vertical row center"},
        {"bottom-third", "Bottom third", "", u"tile vertical row"},
        {"top-two-thirds", "Top two thirds", "", u"tile vertical row"},
        {"bottom-two-thirds", "Bottom two thirds", "", u"tile vertical row"},
        {"first-fourth", "First fourth", "", u"tile quarter column"},
        {"second-fourth", "Second fourth", "", u"tile quarter column"},
        {"third-fourth", "Third fourth", "", u"tile quarter column"},
        {"last-fourth", "Last fourth", "", u"tile quarter column"},
        {"left-three-fourths", "Left three fourths", "", u"tile quarters"},
        {"right-three-fourths", "Right three fourths", "", u"tile quarters"},
        {"top-left-sixth", "Top left sixth", "", u"tile grid"},
        {"top-center-sixth", "Top middle sixth", "", u"tile grid center"},
        {"top-right-sixth", "Top right sixth", "", u"tile grid"},
        {"bottom-left-sixth", "Bottom left sixth", "", u"tile grid"},
        {"bottom-center-sixth", "Bottom middle sixth", "", u"tile grid center"},
        {"bottom-right-sixth", "Bottom right sixth", "", u"tile grid"},
        {"center", "Centre", "", u"center middle"},
        {"move-center", "Centre without resizing", "place:0.25,0.25,0.5,0.5",
         u"center middle move"},
        {"almost-maximize", "Almost maximise", "", u"maximize nearly big margin"},
        {"reasonable", "Reasonable size", "", u"resize medium smaller center"},
        {"larger", "Make larger", "plus", u"grow bigger resize"},
        {"smaller", "Make smaller", "minus", u"shrink resize"},
        {"maximize-height", "Maximise height", "place:0.3,0,0.4,1", u"maximize tall vertical"},
        {"maximize-width", "Maximise width", "place:0,0.3,1,0.4", u"maximize wide horizontal"},
        {"move-left", "Move to the left edge", "place:0,0.25,0.4,0.5", u"push side"},
        {"move-right", "Move to the right edge", "place:0.6,0.25,0.4,0.5", u"push side"},
        {"move-up", "Move to the top edge", "place:0.3,0,0.4,0.5", u"push up"},
        {"move-down", "Move to the bottom edge", "place:0.3,0.5,0.4,0.5", u"push down"},
        {"restore", "Restore the size before tiling", "undo", u"undo previous back"},
        {"maximize", "Maximise or restore", "place:0,0,1,1", u"maximize big"},
        {"fullscreen", "Full screen on or off", "fullscreen", u"fullscreen"},
        {"minimize", "Minimise", "backward", u"minimize hide"},
        {"above", "Always on top, on or off", "toFront", u"pin above float"},
        {"everywhere", "On all workspaces, on or off", "layers", u"sticky desktops"},
        {"next-workspace", "Move to the next workspace", "chevron", u"move desktop right"},
        {"previous-workspace", "Move to the previous workspace", "back", u"move desktop left"},
        {"next-screen", "Move to the next screen", "monitor", u"move monitor display"},
        {"previous-screen", "Move to the previous screen", "monitor", u"move monitor display"},
        {"minimize-screen", "Minimise all on this screen", "backward",
         u"minimize hide display monitor"},
        {"close", "Close the window", "close", u"quit"},
        {"minimize-others", "Hide all other windows", "backward", u"minimize others except front"},
        {"quit-others", "Quit all other apps", "power", u"close except front", After::Confirm,
         true},
        {"quit-all", "Quit all apps", "power", u"close everything", After::Confirm, true},
        {"show-desktop", "Show the desktop, or bring the windows back", "monitor",
         u"minimize all windows hide", After::Hide, true},
        {"overview", "Open or close the overview", "grid", u"gnome activities windows", After::Hide,
         true},
        {"apps", "Show all apps", "grid", u"gnome grid overview", After::Hide, true},
        {"last-window", "Go to the window used before", "swap", u"switch back alt tab", After::Hide,
         true},
        {"notifications", "Open or close the notification list", "bell", u"calendar bell",
         After::Hide, true},
        {"quick-settings", "Open or close quick settings", "sliders", u"gnome wifi volume panel",
         After::Hide, true},
        {"dismiss-notifications", "Dismiss all notifications", "trash",
         u"clear notification banners", After::Hide, true},
        {"workspace-next", "Switch to the next workspace", "chevron", u"desktop right go",
         After::Hide, true},
        {"workspace-previous", "Switch to the previous workspace", "back", u"desktop left go",
         After::Hide, true},
    };
    // NOLINTEND(modernize-use-designated-initializers)
    return list;
}

// What the extension before 2026-12-22 placed itself, through Do().
bool olderExtensionKnows(const QString& what) {
    static const QSet<QString> places{u"left"_s,
                                      u"right"_s,
                                      u"top"_s,
                                      u"bottom"_s,
                                      u"top-left"_s,
                                      u"top-right"_s,
                                      u"bottom-left"_s,
                                      u"bottom-right"_s,
                                      u"left-third"_s,
                                      u"center-third"_s,
                                      u"right-third"_s,
                                      u"left-two-thirds"_s,
                                      u"right-two-thirds"_s,
                                      u"center"_s};
    return places.contains(what);
}

// Whether `what` is worked out here and placed through Frame() and MoveResize().
bool placedHere(const QString& what) {
    return what == u"restore" || what.startsWith(u"size:") || what.startsWith(u"place:") ||
           core::windowFrame(what, {0, 0, 1, 1}, {0, 0, 2, 2}, 0, false).has_value();
}

PaletteItem windowItem(Companion* companion, const QJsonObject& window) {
    const auto id = static_cast<uint>(window.value(u"id"_s).toInteger());
    QList<PaletteAction> actions{{.title = tr("Switch to window"), .icon = u"play"_s, .run = [id] {
                                      return perform(id, u"activate"_s);
                                  }}};
    // The list stays open for the next one, and shows a moment later what is left.
    const auto stay = [companion, &actions](const QString& title, const QString& icon,
                                            const QString& keys,
                                            const std::function<QString()>& run) {
        actions.append({.title = title,
                        .icon = icon,
                        .run =
                            [companion, run] {
                                constexpr int kLaterMs = 300;
                                QTimer::singleShot(kLaterMs, companion, &Companion::refresh);
                                return run();
                            },
                        .after = After::Stay,
                        .keys = keys});
    };
    stay(tr("Minimise"), u"backward"_s, u"Ctrl+M"_s, [id] { return perform(id, u"minimize"_s); });
    stay(tr("Close the window"), u"close"_s, u"Ctrl+Shift+W"_s,
         [id] { return perform(id, u"close"_s); });
    actions.append({.title = tr("Full screen on or off"),
                    .icon = u"fullscreen"_s,
                    .run =
                        [id] {
                            (void)perform(id, u"activate"_s);
                            return perform(id, u"fullscreen"_s);
                        },
                    .keys = u"Ctrl+F"_s});
    if (const QString appId = window.value(u"appId"_s).toString(); !appId.isEmpty()) {
        stay(tr("Hide the app"), u"layers"_s, u"Ctrl+H"_s,
             [appId] { return Companion::app(appId, u"hide"_s); });
    }
    // Those for one window that is not the one in front.
    actions.append({.title = tr("Move or size it..."),
                    .icon = u"grid"_s,
                    .run = {},
                    .submenu = [companion, id] {
                        const QStringList others{u"minimize-screen"_s, u"close"_s,
                                                 u"minimize-others"_s, u"minimize"_s,
                                                 u"fullscreen"_s};
                        QList<PaletteAction> places;
                        for (const Operation& operation : operations()) {
                            const QString what = QString::fromLatin1(operation.what);
                            if (!operation.global && !others.contains(what)) {
                                places.append({.title = tr(operation.title),
                                               .icon = iconOf(operation),
                                               .run = [companion, id, what] {
                                                   return companion->arrange(id, what);
                                               }});
                            }
                        }
                        return places;
                    }});
    const QString icon = window.value(u"icon"_s).toString();
    PaletteItem result = item({}, window.value(u"title"_s).toString(),
                              icon.isEmpty() ? u"icon:grid"_s : u"app:"_s + icon, actions);
    result.subtitle = window.value(u"app"_s).toString();
    result.kind = window.value(u"minimized"_s).toBool()
                      ? tr("Minimised")
                      : tr("Desktop %1").arg(window.value(u"workspace"_s).toInt() + 1);
    return result;
}

} // namespace

Companion::Companion() {
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"ClipboardFrom"_s, this,
                                          SLOT(onClipboardFrom(QString, QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"ClipboardFiles"_s, this,
                                          SLOT(onClipboardFiles(QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"ClipboardText"_s, this,
                                          SLOT(onClipboardText(QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"ClipboardRich"_s, this,
                                          SLOT(onClipboardRich(QString, QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"SnippetTyped"_s, this,
                                          SLOT(onSnippetTyped(QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"ClipboardImage"_s, this,
                                          SLOT(onClipboardImage(QByteArray)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"KeyPressed"_s, this,
                                          SLOT(onKeyPressed(QString, QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"AppBlocked"_s, this,
                                          SLOT(onAppBlocked(QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"Front"_s, this,
                                          SLOT(onFront(QString, bool)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"WindowEvent"_s, this,
                                          SLOT(onWindowEvent(QString, uint, QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"ScreensChanged"_s, this,
                                          SLOT(onScreensChanged()));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"LayoutPicked"_s, this,
                                          SLOT(onLayoutPicked(QString, QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"LayoutPickedOn"_s, this,
                                          SLOT(onLayoutPickedOn(QString, int, QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"ModeKey"_s, this,
                                          SLOT(onModeKey(QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"WidgetEvent"_s, this,
                                          SLOT(onWidgetEvent(QString)));
    auto* watcher = new QDBusServiceWatcher(kName, QDBusConnection::sessionBus(),
                                            QDBusServiceWatcher::WatchForRegistration, this);
    connect(watcher, &QDBusServiceWatcher::serviceRegistered, this, &Companion::came);
}

QString Companion::oldExtension() {
    return tr("Log out and in once, so that GNOME loads the new Daylayer extension.");
}

QString Companion::act(uint id, const QString& what) {
    if (!isRunning()) {
        return tr("This needs Daylayer's GNOME extension. Search for “Switch windows”.");
    }
    QDBusMessage call = companionCall(u"Do"_s);
    call << id << what;
    QDBusConnection::sessionBus().asyncCall(call);
    return {};
}

void Companion::survey(const Survey& done) {
    if (!isRunning()) {
        done({}, {});
        return;
    }
    using Next = std::function<void(const QJsonArray&)>;
    const auto ask = [this](const QString& method, const Next& next) {
        auto* watcher = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(companionCall(method)), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, next] {
            watcher->deleteLater();
            const QDBusPendingReply<QString> reply = *watcher;
            next(QJsonDocument::fromJson((reply.isError() ? QString() : reply.value()).toUtf8())
                     .array());
        });
    };
    ask(u"ListWindows"_s, [ask, done](const QJsonArray& list) {
        QList<Window> windows;
        for (const QJsonValue window : list) {
            windows.append(readWindow(window.toObject()));
        }
        ask(u"Screens"_s, [windows, done](const QJsonArray& all) {
            QList<core::Monitor> monitors;
            for (const QJsonValue screen : all) {
                const QString connector = screen[u"connector"].toString();
                monitors.append(
                    {.connector = connector.isEmpty()
                                      ? screenName(rectOf(screen[u"place"]), monitors.size() + 1)
                                      : connector,
                     .maker = screen[u"maker"].toString(),
                     .model = screen[u"model"].toString(),
                     .serial = screen[u"serial"].toString()});
            }
            const QStringList keys = core::monitorKeys(monitors);
            QList<Screen> screens;
            for (qsizetype i = 0; i < keys.size(); ++i) {
                screens.append({.name = monitors.at(i).connector,
                                .area = rectOf(all.at(i)[u"area"]),
                                .key = keys.at(i),
                                .model = monitors.at(i).model,
                                .desktop = all.at(i)[u"desktop"].toInt()});
            }
            done(windows, screens);
        });
    });
}

void Companion::watchFront(bool on) {
    if (isRunning()) {
        QDBusMessage call = companionCall(u"WatchFront"_s);
        call << on;
        QDBusConnection::sessionBus().asyncCall(call);
    }
}

void Companion::onClipboardText(const QString& text) {
    emit copied(text, std::exchange(m_app, {}), std::exchange(m_appId, {}),
                std::exchange(m_html, {}), std::exchange(m_rtf, {}));
}

void Companion::onClipboardImage(const QByteArray& png) {
    emit copiedImage(png, std::exchange(m_app, {}), std::exchange(m_appId, {}));
}

void Companion::onClipboardFiles(const QString& uriList) {
    QStringList paths;
    for (const QString& line : uriList.split(u'\n', Qt::SkipEmptyParts)) {
        const QUrl url(line.trimmed());
        if (line.startsWith(u'#')) {
            continue; // A comment, which text/uri-list allows.
        }
        if (!url.isLocalFile()) {
            paths.clear(); // The extension sends only local files; anything else is left out.
            break;
        }
        paths.append(url.toLocalFile());
    }
    if (paths.isEmpty()) {
        m_app.clear();
        m_appId.clear();
        return;
    }
    emit copiedFiles(paths, std::exchange(m_app, {}), std::exchange(m_appId, {}));
}

QString Companion::busName() {
    return kName;
}

bool Companion::isRunning() {
    const QDBusConnection bus = QDBusConnection::sessionBus();
    return bus.isConnected() && bus.interface()->isServiceRegistered(kName).value();
}

bool Companion::isTurnedOn() {
    bool ok = false;
    const QString enabled = launch::output(
        {u"gsettings"_s, u"get"_s, u"org.gnome.shell"_s, u"enabled-extensions"_s}, ok);
    return ok && enabled.contains(u'\'' + kUuid + u'\'');
}

void Companion::refresh() {
    if (!isRunning()) {
        if (!m_windows.isEmpty()) {
            m_windows.clear();
            m_openApps.clear();
            emit windowsChanged();
        }
        return;
    }
    auto* watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(companionCall(u"ListWindows"_s)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<QString> reply = *watcher;
        m_windows.clear();
        m_openApps.clear();
        const QJsonArray list =
            QJsonDocument::fromJson((reply.isError() ? QString() : reply.value()).toUtf8()).array();
        for (const QJsonValue window : list) {
            m_windows.append(windowItem(this, window.toObject()));
            m_openApps.insert(window[u"appId"].toString());
        }
        watcher->deleteLater();
        emit windowsChanged();
    });
}

QList<PaletteItem> Companion::commands(const Ask& ask) {
    QList<PaletteItem> result;
    for (const Operation& operation : operations()) {
        const QString what = QString::fromLatin1(operation.what);
        PaletteItem command =
            item(u"window."_s + what, tr(operation.title), u"icon:"_s + iconOf(operation),
                 {{.title = tr("Run"),
                   .icon = u"play"_s,
                   .run =
                       [this, what] {
                           return what.startsWith(u"quit-") ? quitApps(what == u"quit-others")
                                                            : arrange(0, what);
                       },
                   .after = operation.after == After::Confirm && !preferences::quitAsks()
                                ? After::Hide
                                : operation.after}});
        command.kind = operation.global ? QString() : tr("Window");
        command.keywords = (QString::fromUtf16(operation.keywords) + u" window"_s).split(u' ');
        result.append(command);
    }
    // GNOME's desktops by number (INP-125).
    constexpr int kDesktops = 9;
    for (const auto& [what, title] :
         {std::pair{u"desktop"_s, tr("Go to desktop %1")},
          std::pair{u"to-desktop"_s, tr("Move to desktop %1")},
          std::pair{u"follow-to-desktop"_s, tr("Move to desktop %1, and go there")}}) {
        for (int i = 1; i <= kDesktops; ++i) {
            const QString id = what + u'-' + QString::number(i);
            PaletteItem command = item(u"window."_s + id, title.arg(i), u"icon:layers"_s,
                                       {{.title = tr("Run"),
                                         .icon = u"play"_s,
                                         .run = [this, id] { return doOrSay(id); },
                                         .after = After::Hide}});
            command.kind = tr("Window");
            command.keywords = {u"workspace switch move number"_s};
            result.append(command);
        }
    }
    // Exact sizes and places (WRK-040).
    for (const auto& [what, title, prompt] :
         {std::tuple{u"size"_s, tr("Resize window..."),
                     tr("Width and height in pixels, such as 1280x720")},
          std::tuple{u"place"_s, tr("Move window..."),
                     tr("Left and top in pixels from the screen's corner, such as 100, 50")}}) {
        PaletteItem command =
            item(u"window."_s + what, title, what == u"size" ? u"icon:sliders"_s : u"icon:move"_s,
                 {{.title = tr("Run"),
                   .icon = u"keyboard"_s,
                   .run =
                       [this, ask, what, title, prompt] {
                           ask(title, prompt, [this, what](const QString& text) {
                               if (!core::twoNumbers(text)) {
                                   return tr("Type two numbers, such as 1280x720.");
                               }
                               return arrange(0, what + u':' + text);
                           });
                           return QString();
                       },
                   .after = After::Stay}});
        command.kind = tr("Window");
        command.keywords = {u"exact pixels resize move position"_s};
        result.append(command);
    }
    return result;
}

// All apps with windows, or all but the one in front, without those the user keeps open.
QString Companion::quitApps(bool others) {
    if (!isRunning()) {
        return act(0, {}); // Says what is missing.
    }
    survey([others](const QList<Window>& windows, const QList<Screen>& screens) {
        if (screens.isEmpty()) {
            launch::notify(tr("Nothing happened"), oldExtension());
            return;
        }
        const QStringList leaves = preferences::quitLeaves().split(u'\n', Qt::SkipEmptyParts);
        const auto stays = [&](const Window& window) {
            return (others && window.appId == windows.constFirst().appId &&
                    window.app == windows.constFirst().app) ||
                   std::ranges::any_of(leaves, [&window](const QString& line) {
                       const QString app = line.trimmed();
                       return app.compare(window.app, Qt::CaseInsensitive) == 0 ||
                              app.compare(window.appId, Qt::CaseInsensitive) == 0 ||
                              (app + u".desktop"_s).compare(window.appId, Qt::CaseInsensitive) == 0;
                   });
        };
        QSet<QString> asked;
        for (const Window& window : windows) {
            if (stays(window) || asked.contains(window.appId)) {
                continue;
            }
            if (window.appId.isEmpty()) {
                (void)act(window.id, u"close"_s);
                continue;
            }
            asked.insert(window.appId);
            QDBusMessage call = companionCall(u"App"_s);
            call << window.appId << u"quit"_s;
            QDBusConnection::sessionBus().asyncCall(call);
        }
    });
    return {};
}

QString Companion::doOrSay(const QString& what) {
    if (!isRunning()) {
        return act(0, what); // Says what is missing.
    }
    QDBusMessage call = companionCall(u"Do"_s);
    call << 0U << what;
    askYesNo(call, [](bool done) {
        if (!done) {
            launch::notify(
                tr("Nothing happened"),
                tr("There is no window for it. If there is one: %1").arg(oldExtension()));
        }
    });
    return {};
}

QString Companion::arrange(uint id, const QString& what) {
    // Without the extension, perform() says what is missing.
    if (!placedHere(what) || !isRunning()) {
        return perform(id, what);
    }
    QDBusMessage call = companionCall(u"Frame"_s);
    call << id;
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, id, what] {
        watcher->deleteLater();
        const QDBusPendingReply<QString> reply = *watcher;
        if (reply.isError()) {
            // GNOME still runs the extension from before; it places the older names itself.
            if (olderExtensionKnows(what)) {
                (void)perform(id, what);
            } else {
                launch::notify(tr("Not moved"), oldExtension());
            }
            return;
        }
        place(what, reply.value());
    });
    return {};
}

// Moves the window that Frame() answered about, in `json`, where `what` says.
void Companion::place(const QString& what, const QString& json) {
    const QJsonObject window = QJsonDocument::fromJson(json.toUtf8()).object();
    const auto windowId = static_cast<uint>(window.value(u"id"_s).toInteger());
    const QRect frame = rectOf(window.value(u"frame"_s));
    const QRect area = rectOf(window.value(u"area"_s));
    if (windowId == 0 || !area.isValid()) {
        return;
    }
    if (what == u"restore") {
        restore(windowId, frame);
        return;
    }
    std::optional<QRect> target;
    if (const auto numbers = core::twoNumbers(what.section(u':', 1))) {
        target = what.startsWith(u"size:")
                     ? core::resizedFrame(frame, area, {numbers->x(), numbers->y()})
                     : core::movedFrame(frame, area, *numbers);
    } else {
        const QString cycling = preferences::windowsCycling();
        const auto on = [&](const QRect& screen) {
            return core::windowFrame(what, frame, screen, preferences::windowsGap(),
                                     cycling == u"sizes", preferences::windowsScreenGap());
        };
        target = on(area);
        // A half that is there already goes to the same half of the next screen.
        if (cycling == u"screens" && core::isHalf(what) && target &&
            core::isPlaced(frame, *target)) {
            survey([this, windowId, frame, on](const QList<Window>& windows,
                                               const QList<Screen>& screens) {
                const auto found = std::ranges::find(windows, windowId, &Window::id);
                if (found == windows.end() || screens.size() < 2) {
                    return;
                }
                const QRect next = screens.at((found->screen + 1) % screens.size()).area;
                if (const auto there = on(next)) {
                    moveTo(windowId, frame, *there);
                }
            });
            return;
        }
    }
    if (target) {
        moveTo(windowId, frame, *target);
    }
}

// The extension knows of the windows that were dragged into place too; an older one says no.
void Companion::restore(uint id, const QRect& frame) {
    QDBusMessage call = companionCall(u"Do"_s);
    call << id << u"restore"_s;
    askYesNo(call, [this, id, frame](bool restored) {
        const auto tiled = m_tiled.constFind(id);
        const bool known = tiled != m_tiled.cend();
        const QRect before = known ? tiled->before : QRect();
        m_tiled.remove(id);
        if (!restored && known) {
            moveResize(id, frame, before);
        } else if (!restored) {
            launch::notify(tr("Nothing to restore"), tr("Daylayer has not moved this window yet."));
        }
    });
}

void Companion::askYesNo(const QDBusMessage& call, const std::function<void(bool)>& done) {
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
        watcher->deleteLater();
        const QDBusPendingReply<bool> reply = *watcher;
        done(reply.isValid() && reply.value());
    });
}

void Companion::turnOff(const QString& uuid, const std::function<void(bool)>& done) {
    QDBusMessage call = companionCall(u"TurnOff"_s);
    call << uuid;
    askYesNo(call, done);
}

void Companion::setPart(const QString& method, const QJsonObject& config,
                        const std::function<void(bool)>& done) {
    if (!isRunning()) {
        return;
    }
    QDBusMessage call = companionCall(method);
    call << QString::fromUtf8(QJsonDocument(config).toJson(QJsonDocument::Compact));
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
        watcher->deleteLater();
        done(!watcher->isError());
    });
}

void Companion::setTiling(const QJsonObject& config, const std::function<void(bool)>& done) {
    setPart(u"SetTiling"_s, config, done);
}

void Companion::setLook(const QJsonObject& config, const std::function<void(bool)>& done) {
    setPart(u"SetLook"_s, config, done);
}

void Companion::mouse(const QString& what, const std::function<void(bool)>& done) {
    askYesNo(companionCall(u"Mouse"_s) << what, done);
}

void Companion::show(const QString& what, const QJsonObject& details,
                     const std::function<void(bool)>& done) {
    QDBusMessage call = companionCall(u"Show"_s);
    call << what
         << (details.isEmpty()
                 ? QString()
                 : QString::fromUtf8(QJsonDocument(details).toJson(QJsonDocument::Compact)));
    askYesNo(call, [done](bool shown) {
        if (done) {
            done(shown);
        }
    });
}

void Companion::setMeeting(const QString& words, const std::function<void(bool)>& done) {
    QDBusMessage call = companionCall(u"SetMeeting"_s);
    call << words;
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
        watcher->deleteLater();
        done(!watcher->isError());
    });
}

void Companion::setNumbers(const QString& words, const QJsonArray& readings,
                           const std::function<void(bool known, bool seen)>& done) {
    const bool plain = readings.isEmpty();
    QDBusMessage call = companionCall(plain ? u"SetNumbers"_s : u"SetReadings"_s);
    call << words;
    if (!plain) {
        call << QString::fromUtf8(QJsonDocument(readings).toJson(QJsonDocument::Compact));
    }
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, words, plain, done] {
        watcher->deleteLater();
        const QDBusPendingReply<bool> reply = *watcher;
        if (!plain && reply.error().type() == QDBusError::UnknownMethod) {
            setNumbers(words, {}, done);
            return;
        }
        done(!reply.isError(), !reply.isError() && reply.value());
    });
}

void Companion::barItems(const std::function<void(bool known, const QJsonArray& items)>& done) {
    auto* watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(companionCall(u"BarItems"_s)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
        watcher->deleteLater();
        const QDBusPendingReply<QString> reply = *watcher;
        done(!reply.isError(), reply.isError()
                                   ? QJsonArray()
                                   : QJsonDocument::fromJson(reply.value().toUtf8()).array());
    });
}

void Companion::setWidgets(const QJsonObject& config,
                           const std::function<void(const QString&)>& done) {
    QDBusMessage call = companionCall(u"SetWidgets"_s);
    call << QString::fromUtf8(QJsonDocument(config).toJson(QJsonDocument::Compact));
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
        watcher->deleteLater();
        const QDBusError error = watcher->error();
        if (error.type() == QDBusError::UnknownMethod) {
            done(oldExtension());
        } else {
            done(watcher->isError()
                     ? tr("GNOME could not show the widgets: %1").arg(error.message())
                     : QString());
        }
    });
}

void Companion::widgetData(const QJsonObject& contents) {
    QDBusMessage call = companionCall(u"WidgetData"_s);
    call << QString::fromUtf8(QJsonDocument(contents).toJson(QJsonDocument::Compact));
    QDBusConnection::sessionBus().asyncCall(call);
}

void Companion::showWidgets(const QString& what, const std::function<void(bool)>& done) {
    QDBusMessage call = companionCall(u"ShowWidgets"_s);
    call << what;
    askYesNo(call, done);
}

void Companion::onWidgetEvent(const QString& json) {
    emit widgetEvent(QJsonDocument::fromJson(json.toUtf8()).object());
}

void Companion::toDesktop(uint id, int index) {
    QDBusMessage call = companionCall(u"ToDesktop"_s);
    call << id << index;
    QDBusConnection::sessionBus().asyncCall(call);
}

void Companion::moveTo(uint id, const QRect& frame, const QRect& target) {
    // The size to restore is the one before Daylayer first moved it, or the user did since.
    Tiled& tiled = m_tiled[id];
    if (tiled.placed != frame) {
        tiled.before = frame;
    }
    tiled.placed = target;
    moveResize(id, frame, target);
}

void Companion::moveResize(uint id, const QRect& frame, const QRect& target) {
    if (frame == target) {
        return;
    }
    QDBusMessage call = companionCall(u"MoveResize"_s);
    call << id << target.x() << target.y() << target.width() << target.height();
    QDBusConnection::sessionBus().asyncCall(call);
}

QString Companion::app(const QString& desktopId, const QString& what) {
    if (!isRunning()) {
        return tr("This needs Daylayer's GNOME extension. Search for “Switch windows”.");
    }
    constexpr int kWaitMs = 1000;
    QDBusMessage call = companionCall(u"App"_s);
    call << desktopId << what;
    const QDBusReply<bool> reply = QDBusConnection::sessionBus().call(call, QDBus::Block, kWaitMs);
    if (!reply.isValid()) {
        return oldExtension();
    }
    return reply.value() ? QString() : tr("It is not running.");
}

void Companion::keepNotesAbove(const std::function<void()>& tooOld) {
    keepAbove(u"notes-above"_s, tooOld);
}

void Companion::keepChatAbove(bool above, const std::function<void()>& tooOld) {
    keepAbove(above ? u"chat-above"_s : u"chat-below"_s, tooOld);
}

void Companion::keepAbove(const QString& action, const std::function<void()>& tooOld) {
    if (!isRunning()) {
        return;
    }
    QDBusMessage call = companionCall(u"Do"_s);
    call << 0U << action;
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, tooOld] {
        watcher->deleteLater();
        const QDBusPendingReply<bool> reply = *watcher;
        if (!reply.isError() && !reply.value()) {
            tooOld();
        }
    });
}

void Companion::blockApps(const QStringList& desktopIds) {
    if (isRunning()) {
        QDBusMessage call = companionCall(u"BlockApps"_s);
        call << QString::fromUtf8(
            QJsonDocument(QJsonArray::fromStringList(desktopIds)).toJson(QJsonDocument::Compact));
        QDBusConnection::sessionBus().asyncCall(call);
    }
}

void Companion::grabKeys(const QList<core::PaletteStore::Shortcut>& shortcuts) {
    QJsonArray list;
    QJsonArray pairs;
    for (const core::PaletteStore::Shortcut& shortcut : shortcuts) {
        const core::KeySteps steps = core::keySteps(shortcut.keys);
        const QString first = core::gnomeAccelerator(steps.first);
        if (steps.second.isEmpty()) {
            list.append(QJsonObject{{u"id"_s, shortcut.id}, {u"accelerator"_s, first}});
        } else {
            pairs.append(QJsonObject{{u"id"_s, shortcut.id},
                                     {u"first"_s, first},
                                     {u"second"_s, core::gnomeAccelerator(steps.second)},
                                     {u"shown"_s, steps.second},
                                     {u"title"_s, shortcut.title}});
        }
    }
    const int turn = ++m_grabs;
    QDBusMessage call = companionCall(u"GrabKeys"_s);
    call << QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact));
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, pairs, turn] {
        const QDBusPendingReply<QString> reply = *watcher;
        watcher->deleteLater();
        if (turn != m_grabs) {
            return; // Other keys were sent meanwhile.
        }
        if (reply.isError()) {
            qWarning().noquote() << "The extension took no shortcuts:" << reply.error().message();
            emit keysRefused();
            return;
        }
        QStringList taken;
        for (const QJsonValue id : QJsonDocument::fromJson(reply.value().toUtf8()).array()) {
            taken.append(id.toString());
        }
        if (pairs.isEmpty()) {
            emit keysGrabbed(taken);
        } else {
            grabPairs(pairs, taken);
        }
    });
} // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): the watcher has a parent.

// Those of two steps (INP-120). GrabKeys, which came before, has let the earlier ones go.
void Companion::grabPairs(const QJsonArray& pairs, const QStringList& taken) {
    QDBusMessage call = companionCall(u"GrabPairs"_s);
    const QJsonObject asked{{u"pairs"_s, pairs}, {u"wait"_s, preferences::shortcutWait()}};
    call << QString::fromUtf8(QJsonDocument(asked).toJson(QJsonDocument::Compact));
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    const int turn = m_grabs;
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, pairs, taken, turn] {
        const QDBusPendingReply<QString> reply = *watcher;
        watcher->deleteLater();
        if (turn != m_grabs) {
            return;
        }
        QStringList refused = taken;
        // An older extension knows no pairs: none of them works until the next login.
        const QJsonArray ids = reply.isError()
                                   ? QJsonArray()
                                   : QJsonDocument::fromJson(reply.value().toUtf8()).array();
        for (const QJsonValue id : ids) {
            refused.append(id.toString());
        }
        for (const QJsonValue pair : reply.isError() ? pairs : QJsonArray()) {
            refused.append(pair[u"id"].toString());
        }
        emit keysGrabbed(refused);
    });
} // NOLINT(clang-analyzer-cplusplus.NewDeleteLeaks): the watcher has a parent.

void Companion::watchClipboard(bool on) {
    if (isRunning()) {
        QDBusMessage call = companionCall(u"WatchClipboard"_s);
        call << on;
        QDBusConnection::sessionBus().asyncCall(call);
    }
}

namespace {

bool askNow(const QString& method) {
    constexpr int kWaitMs = 300;
    if (!Companion::isRunning()) {
        return false;
    }
    const QDBusReply<bool> reply =
        QDBusConnection::sessionBus().call(companionCall(method), QDBus::Block, kWaitMs);
    return reply.isValid() && reply.value();
}

} // namespace

void Companion::listening(const QString& keys) {
    QDBusMessage call = companionCall(u"Listening"_s);
    call << keys;
    QDBusConnection::sessionBus().asyncCall(call);
}

void Companion::dictated(const QString& text, const std::function<void(bool)>& done) {
    QDBusMessage call = companionCall(u"Dictated"_s);
    call << text;
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
        watcher->deleteLater();
        const QDBusPendingReply<bool> reply = *watcher; // An older extension does not know it.
        if (done) {
            done(reply.isValid() && reply.value());
        }
    });
}

bool Companion::canTypeNow() {
    return askNow(u"CanType"_s);
}

bool Companion::canPaste() { // An older extension does not know it.
    return askNow(u"CanPaste"_s);
}

void Companion::paste() {
    QDBusConnection::sessionBus().asyncCall(companionCall(u"Paste"_s));
}

void Companion::pasteThis(const QString& type, const QByteArray& data,
                          const std::function<void()>& failed) {
    QDBusMessage call = companionCall(u"PasteThis"_s);
    call << type << data;
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, failed] {
        watcher->deleteLater();
        if (watcher->isError()) {
            failed();
        }
    });
}

void Companion::type(const QString& text, const std::function<void()>& failed) {
    typeThrough(u"Type"_s, text, failed);
}

void Companion::replaceKeyword(const QString& text) {
    typeThrough(u"Replace"_s, text, {});
}

void Companion::typeThrough(const QString& method, const QString& text,
                            const std::function<void()>& failed) {
    QDBusMessage call = companionCall(method);
    call << text;
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, failed] {
        watcher->deleteLater();
        const QDBusPendingReply<bool> reply = *watcher;
        if (reply.isValid() && reply.value()) {
            return;
        }
        if (failed) {
            failed();
        } else {
            emit typeFailed();
        }
    });
}

void Companion::canType(const std::function<void(bool)>& done) {
    if (!isRunning()) {
        done(false);
        return;
    }
    auto* watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(companionCall(u"CanType"_s)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
        watcher->deleteLater();
        const QDBusPendingReply<bool> reply = *watcher;
        done(reply.isValid() && reply.value());
    });
}

void Companion::watchKeywords(const Expansion& expansion, const std::function<void(bool)>& done) {
    if (!isRunning()) {
        done(false);
        return;
    }
    QDBusMessage call = companionCall(u"WatchSnippets"_s);
    call << QString::fromUtf8(
        QJsonDocument(QJsonObject{{u"keywords"_s, QJsonArray::fromStringList(expansion.keywords)},
                                  {u"apps"_s, QJsonArray::fromStringList(expansion.apps)},
                                  {u"afterSpace"_s, expansion.afterSpace},
                                  {u"dropEnd"_s, expansion.dropEnd},
                                  {u"insideWords"_s, expansion.insideWords}})
            .toJson(QJsonDocument::Compact));
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
        watcher->deleteLater();
        done(!watcher->isError());
    });
}

void Companion::knows(const QString& method, QObject* context,
                      const std::function<void(bool)>& done) {
    if (!isRunning()) {
        done(false);
        return;
    }
    QDBusMessage call = QDBusMessage::createMethodCall(
        kName, kPath, u"org.freedesktop.DBus.Introspectable"_s, u"Introspect"_s);
    call.setAutoStartService(false);
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, context, [watcher, method, done] {
        watcher->deleteLater();
        const QDBusPendingReply<QString> reply = *watcher;
        done(reply.isValid() && reply.value().contains(u"<method name=\""_s + method + u'"'));
    });
}

void Companion::keepCaptureAbove(bool above) {
    if (isRunning()) {
        QDBusMessage call = companionCall(u"Do"_s);
        call << 0U << (above ? u"capture-above"_s : u"capture-below"_s);
        QDBusConnection::sessionBus().asyncCall(call);
    }
}

void Companion::started(const QString& token) {
    if (isRunning() && !token.isEmpty()) {
        QDBusMessage call = companionCall(u"Do"_s);
        call << 0U << u"started:"_s + token;
        QDBusConnection::sessionBus().asyncCall(call);
    }
}

void Companion::skipFlash() {
    if (isRunning()) {
        QDBusConnection::sessionBus().asyncCall(companionCall(u"SkipFlash"_s));
    }
}

QString Companion::turnOn() {
    bool ok = false;
    const QString text = launch::output({u"gnome-extensions"_s, u"enable"_s, kUuid}, ok);
    return ok ? tr("It is on.")
              : tr("GNOME does not know it yet. Log out and in, then choose this again. (%1)")
                    .arg(text);
}

QList<PaletteItem> Companion::help() {
    const PaletteItem about =
        item({}, tr("GNOME shows windows only to its own extensions. Daylayer has one."),
             u"icon:info"_s, {});
    PaletteItem enable =
        item({}, tr("Turn on the Daylayer extension"), u"icon:check"_s,
             {{.title = tr("Turn on"), .icon = u"check"_s, .run = &Companion::turnOn}});
    enable.subtitle = tr("After installing: log out and in once, then choose this.");
    return {about, enable};
}

} // namespace daylayer::app
