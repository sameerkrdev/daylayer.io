// SPDX-License-Identifier: GPL-3.0-or-later
#include "window_tools.h"

#include "core/window/tiling.h"
#include "launch.h"
#include "palette_model.h"
#include "preferences.h"
#include "shortcut_owner.h"
#include "sources.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeySequence>
#include <QProcess>
#include <QSaveFile>
#include <QScreen>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using sources::item;
using After = PaletteAction::After;

constexpr auto kLook = 500ms;
constexpr auto kSettle = 800ms;  // For a window to take its place.
constexpr auto kOwnWindow = 4s;  // For an app that is open to make a new window.
constexpr auto kMostWait = 25s;  // For all windows to come.
constexpr auto kPanelStays = 2s; // Once everything is in place.
constexpr int kChecks = 2;       // Looks at a finished workspace.
constexpr int kWorkspaceKeys = 9;
constexpr qsizetype kMostWindows = 32;

PaletteAction action(const QString& title, const QString& icon, const std::function<QString()>& run,
                     After after = After::Stay) {
    return {.title = title, .icon = icon, .run = run, .after = after};
}

std::optional<core::DesktopEntry> entryOf(const QString& appId) {
    const QList<sources::InstalledEntry> all = sources::desktopEntries();
    const auto found = std::ranges::find(all, appId, &sources::InstalledEntry::id);
    return found == all.end() ? std::nullopt : std::optional(found->entry);
}

QString appName(const QString& appId) {
    const auto entry = entryOf(appId);
    return entry ? entry->name : appId;
}

// Starts the app of a workspace's window with what it should open. `another` asks for one more
// window where the app has such an action.
QString startApp(const core::DesktopEntry& entry, const QString& argument, bool another) {
    QString exec = entry.exec;
    if (another && argument.isEmpty()) {
        for (const core::DesktopEntry::Action& one : entry.actions) {
            if (one.exec.contains(u"new-window")) {
                exec = one.exec;
                break;
            }
        }
    }
    QUrl target;
    if (argument.startsWith(u"~/")) {
        target = QUrl::fromLocalFile(QDir::homePath() + argument.sliced(1));
    } else if (argument.startsWith(u'/')) {
        target = QUrl::fromLocalFile(argument);
    } else if (argument.contains(u"://")) {
        target = QUrl(argument);
    }
    QStringList command = core::execArguments(entry, exec, target);
    if (target.isEmpty()) {
        command += QProcess::splitCommand(argument);
    }
    return entry.terminal ? launch::inTerminal(command, false)
                          : launch::start(command, entry.workingDirectory);
}

QRect areaOf(const QList<Companion::Screen>& screens, const QString& name, int otherwise) {
    for (qsizetype i = 0; i < screens.size(); ++i) {
        if (!name.isEmpty() && (screens.at(i).key == name ||
                                screens.at(i).name.compare(name, Qt::CaseInsensitive) == 0 ||
                                QString::number(i + 1) == name)) {
            return screens.at(i).area;
        }
    }
    return screens.value(otherwise, screens.value(0)).area;
}

QString describe(const core::WorkspaceWindow& window) {
    const auto percent = [](double part) { return qRound(part * 100); };
    QStringList parts{window.maximized ? sources::tr("Maximised")
                                       : sources::tr("%1 × %2 % at %3, %4 %")
                                             .arg(percent(window.place.width()))
                                             .arg(percent(window.place.height()))
                                             .arg(percent(window.place.x()))
                                             .arg(percent(window.place.y()))};
    if (!window.screen.isEmpty()) {
        parts << window.screen;
    }
    if (window.desktop > 0) {
        parts << sources::tr("Desktop %1").arg(window.desktop);
    }
    if (!window.argument.isEmpty()) {
        parts << window.argument;
    }
    return parts.join(u" · ");
}

// Default keys of other window managers, for the same commands of ours. macOS's Option is Alt
// and its Command is Super.
struct Preset {
    const char* name;
    QList<std::pair<const char*, const char*>> keys;
};

const QList<Preset>& presets() {
    // NOLINTBEGIN(modernize-use-designated-initializers): a table.
    static const QList<Preset> list{{"Daylayer",
                                     {{"left", "Ctrl+Meta+Left"},
                                      {"right", "Ctrl+Meta+Right"},
                                      {"top", "Ctrl+Meta+Up"},
                                      {"bottom", "Ctrl+Meta+Down"},
                                      {"top-left", "Ctrl+Meta+U"},
                                      {"top-right", "Ctrl+Meta+I"},
                                      {"bottom-left", "Ctrl+Meta+J"},
                                      {"bottom-right", "Ctrl+Meta+K"},
                                      {"left-third", "Ctrl+Meta+W"},
                                      {"center-third", "Ctrl+Meta+E"},
                                      {"right-third", "Ctrl+Meta+R"},
                                      {"left-two-thirds", "Ctrl+Meta+Shift+W"},
                                      {"center-two-thirds", "Ctrl+Meta+Shift+E"},
                                      {"right-two-thirds", "Ctrl+Meta+Shift+R"},
                                      {"maximize", "Ctrl+Meta+Return"},
                                      {"maximize-height", "Ctrl+Meta+H"},
                                      {"move-center", "Ctrl+Meta+C"},
                                      {"larger", "Ctrl+Meta+="},
                                      {"smaller", "Ctrl+Meta+-"},
                                      {"restore", "Ctrl+Meta+Backspace"},
                                      {"zone-left", "Ctrl+Meta+Shift+Left"},
                                      {"zone-right", "Ctrl+Meta+Shift+Right"},
                                      {"zone-up", "Ctrl+Meta+Shift+Up"},
                                      {"zone-down", "Ctrl+Meta+Shift+Down"},
                                      {"zone-previous", "Ctrl+Meta+PgUp"},
                                      {"zone-next", "Ctrl+Meta+PgDown"},
                                      {"keyboard-mode", "Ctrl+Meta+M"},
                                      {"automatic", "Ctrl+Meta+T"},
                                      {"layout-picker", "Meta+Z"},
                                      {"edit-layout", "Meta+Shift+Z"},
                                      {"workspaces", "Ctrl+Meta+O"},
                                      {"place-best", "Meta+W, B"},
                                      {"place-left", "Meta+W, ["},
                                      {"place-right", "Meta+W, ]"},
                                      {"focus-left", "Meta+W, Left"},
                                      {"focus-right", "Meta+W, Right"},
                                      {"focus-up", "Meta+W, Up"},
                                      {"focus-down", "Meta+W, Down"},
                                      {"swap-left", "Meta+W, Ctrl+Left"},
                                      {"swap-right", "Meta+W, Ctrl+Right"},
                                      {"swap-up", "Meta+W, Ctrl+Up"},
                                      {"swap-down", "Meta+W, Ctrl+Down"},
                                      {"join-left", "Meta+W, Shift+Left"},
                                      {"join-right", "Meta+W, Shift+Right"},
                                      {"join-up", "Meta+W, Shift+Up"},
                                      {"join-down", "Meta+W, Shift+Down"},
                                      {"layout-next", "Meta+W, L"},
                                      {"layout-previous", "Meta+W, Shift+L"},
                                      {"fullscreen", "Meta+W, F"},
                                      {"minimize", "Meta+W, N"},
                                      {"next-screen", "Meta+W, S"},
                                      {"overview", "Meta+W, O"},
                                      {"show-desktop", "Meta+W, D"},
                                      {"zone-1", "Meta+W, 1"},
                                      {"zone-2", "Meta+W, 2"},
                                      {"zone-3", "Meta+W, 3"},
                                      {"zone-4", "Meta+W, 4"},
                                      {"zone-5", "Meta+W, 5"},
                                      {"zone-6", "Meta+W, 6"},
                                      {"zone-7", "Meta+W, 7"},
                                      {"zone-8", "Meta+W, 8"},
                                      {"zone-9", "Meta+W, 9"},
                                      {"desktop-1", "Meta+W, Alt+1"},
                                      {"desktop-2", "Meta+W, Alt+2"},
                                      {"desktop-3", "Meta+W, Alt+3"},
                                      {"desktop-4", "Meta+W, Alt+4"},
                                      {"desktop-5", "Meta+W, Alt+5"},
                                      {"desktop-6", "Meta+W, Alt+6"},
                                      {"desktop-7", "Meta+W, Alt+7"},
                                      {"desktop-8", "Meta+W, Alt+8"},
                                      {"desktop-9", "Meta+W, Alt+9"},
                                      {"follow-to-desktop-1", "Meta+W, Ctrl+1"},
                                      {"follow-to-desktop-2", "Meta+W, Ctrl+2"},
                                      {"follow-to-desktop-3", "Meta+W, Ctrl+3"},
                                      {"follow-to-desktop-4", "Meta+W, Ctrl+4"},
                                      {"follow-to-desktop-5", "Meta+W, Ctrl+5"},
                                      {"follow-to-desktop-6", "Meta+W, Ctrl+6"},
                                      {"follow-to-desktop-7", "Meta+W, Ctrl+7"},
                                      {"follow-to-desktop-8", "Meta+W, Ctrl+8"},
                                      {"follow-to-desktop-9", "Meta+W, Ctrl+9"}}},
                                    {"Rectangle and Magnet",
                                     {{"left", "Ctrl+Alt+Left"},
                                      {"right", "Ctrl+Alt+Right"},
                                      {"top", "Ctrl+Alt+Up"},
                                      {"bottom", "Ctrl+Alt+Down"},
                                      {"top-left", "Ctrl+Alt+U"},
                                      {"top-right", "Ctrl+Alt+I"},
                                      {"bottom-left", "Ctrl+Alt+J"},
                                      {"bottom-right", "Ctrl+Alt+K"},
                                      {"left-third", "Ctrl+Alt+D"},
                                      {"center-third", "Ctrl+Alt+F"},
                                      {"right-third", "Ctrl+Alt+G"},
                                      {"left-two-thirds", "Ctrl+Alt+E"},
                                      {"right-two-thirds", "Ctrl+Alt+T"},
                                      {"maximize", "Ctrl+Alt+Return"},
                                      {"move-center", "Ctrl+Alt+C"},
                                      {"restore", "Ctrl+Alt+Backspace"},
                                      {"next-screen", "Ctrl+Alt+Meta+Right"},
                                      {"previous-screen", "Ctrl+Alt+Meta+Left"}}},
                                    {"Spectacle",
                                     {{"left", "Alt+Meta+Left"},
                                      {"right", "Alt+Meta+Right"},
                                      {"top", "Alt+Meta+Up"},
                                      {"bottom", "Alt+Meta+Down"},
                                      {"top-left", "Ctrl+Meta+Left"},
                                      {"top-right", "Ctrl+Meta+Right"},
                                      {"bottom-left", "Ctrl+Shift+Meta+Left"},
                                      {"bottom-right", "Ctrl+Shift+Meta+Right"},
                                      {"maximize", "Alt+Meta+F"},
                                      {"move-center", "Alt+Meta+C"},
                                      {"restore", "Alt+Meta+Z"},
                                      {"next-screen", "Ctrl+Alt+Meta+Right"},
                                      {"previous-screen", "Ctrl+Alt+Meta+Left"}}},
                                    {"Windows",
                                     {{"left", "Meta+Left"},
                                      {"right", "Meta+Right"},
                                      {"maximize", "Meta+Up"},
                                      {"minimize", "Meta+Down"},
                                      {"next-screen", "Meta+Shift+Right"},
                                      {"previous-screen", "Meta+Shift+Left"},
                                      {"show-desktop", "Meta+D"},
                                      {"minimize-others", "Meta+Home"}}}};
    // NOLINTEND(modernize-use-designated-initializers)
    return list;
}

QString commandId(const char* what) {
    if (qstrcmp(what, "workspaces") == 0) {
        return u"page.workspaces"_s; // It opens in the palette.
    }
    return u"window."_s + QString::fromLatin1(what);
}

QStringList keysOf(const QList<Companion::Screen>& screens) {
    QStringList keys;
    for (const Companion::Screen& screen : screens) {
        keys << screen.key;
    }
    keys.sort();
    return keys;
}

QString keysOf(const char* keys) {
    return QKeySequence(QString::fromLatin1(keys), QKeySequence::PortableText)
        .toString(QKeySequence::PortableText);
}

} // namespace

WindowTools::WindowTools(ToolHost host) : m_host(std::move(host)) {
    load();
    m_look.setSingleShot(true);
    connect(&m_look, &QTimer::timeout, this, &WindowTools::look);
}

// Private to the user, as links and paths in it may be.
QString WindowTools::path() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
           u"/daylayer/windows.json"_s;
}

void WindowTools::load() {
    QFile file(path());
    if (!file.exists()) {
        return;
    }
    const std::optional<core::WindowBook> book =
        file.open(QIODevice::ReadOnly) ? core::windowBook(file.readAll()) : std::nullopt;
    m_broken = !book;
    m_book = book.value_or(core::WindowBook());
}

QString WindowTools::save() {
    if (m_broken) {
        return tr("Not saved: %1 cannot be read. Move it away first.").arg(path());
    }
    QSaveFile file(path());
    bool ok = QDir().mkpath(QFileInfo(path()).path()) && file.open(QIODevice::WriteOnly);
    if (ok) {
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        file.write(core::toJson(m_book));
        ok = file.commit();
    }
    emit changed();
    return ok ? QString() : tr("Could not write %1.").arg(path());
}

QString WindowTools::changeBook(const std::function<void(core::WindowBook&)>& change) {
    change(m_book);
    return save();
}

QString WindowTools::nameProblem(const QString& name, const QString& old) const {
    if (name.isEmpty()) {
        return tr("Type a name.");
    }
    const bool taken =
        std::ranges::count(m_book.commands, name, &core::WindowBook::Command::name) > 0 ||
        std::ranges::count(m_book.workspaces, name, &core::Workspace::name) > 0;
    return taken && name != old ? tr("“%1” is there already.").arg(name) : QString();
}

QList<PaletteItem> WindowTools::commands(QList<PaletteItem> builtIn) {
    const QString prefix = u"window."_s;
    for (PaletteItem& command : builtIn) {
        const QString place = core::placeOf(command.id.sliced(prefix.size()));
        if (!place.isEmpty()) {
            command.actions << action(tr("Make my own from this..."), u"duplicate"_s,
                                      [this, place] {
                                          editCommand({}, {.name = {}, .place = place});
                                          return QString();
                                      });
        }
    }
    QList<PaletteItem> result = builtIn;
    for (const core::WindowBook::Command& command : std::as_const(m_book.commands)) {
        result << ownCommand(command);
    }
    result << workspaceRows();
    const auto add = [&result](const QString& id, const QString& title, const QString& icon,
                               const QString& keywords, const PaletteAction& run) {
        PaletteItem command = item(id, title, u"icon:"_s + icon, {run});
        command.kind = tr("Window");
        command.keywords = keywords.split(u' ');
        result << command;
    };
    add(u"window.next-of-app"_s, tr("Next window of the same app"), u"grid"_s,
        u"cycle switch focus"_s,
        action(tr("Run"), u"play"_s, [this] { return cycle(1); }, After::Hide));
    add(u"window.previous-of-app"_s, tr("Previous window of the same app"), u"grid"_s,
        u"cycle switch focus"_s,
        action(tr("Run"), u"play"_s, [this] { return cycle(-1); }, After::Hide));
    add(u"window.restart-app"_s, tr("Restart the app in front"), u"play"_s,
        u"relaunch reopen quit frontmost"_s,
        action(tr("Restart"), u"play"_s, [this] { return restartFront(); }, After::Confirm));
    add(u"page.new-window-command"_s, tr("New window command..."), u"plus"_s,
        u"custom own size position offset create"_s, action(tr("Start"), u"plus"_s, [this] {
            editCommand({}, {});
            return QString();
        }));
    add(u"page.save-layout"_s, tr("Save what's open as a set of apps..."), u"layers"_s,
        u"layout arrangement current windows"_s,
        action(tr("Save"), u"check"_s, [this] { return saveArrangement(); }));
    add(u"page.new-layout"_s, tr("New set of apps..."), u"layers"_s,
        u"layout arrangement create apps"_s, action(tr("Start"), u"plus"_s, [this] {
            nameLayout(tr("New set of apps"), {});
            return QString();
        }));
    // Also "daylayer run window.set size=50%x100% place=right screen=2" (WRK-091).
    const auto set = [this](const QStringList& values) {
        const auto place = core::placeFromValues(values.value(0), values.value(1), values.value(2));
        return place ? runCommand(tr("Set size and place"), *place)
                     : tr("Not understood. Size 50%x100% or 800x600, place right or top left "
                          "+10 +10, screen 2.");
    };
    PaletteItem values =
        item(u"window.set"_s, tr("Set size and place"), u"icon:grid"_s,
             {action(tr("Run"), u"play"_s, [set] { return set({}); }, After::Hide)});
    values.kind = tr("Window");
    values.keywords = {u"move resize percent pixels screen exact"_s};
    values.fields = {{.name = u"size"_s, .optional = true},
                     {.name = u"place"_s, .optional = true},
                     {.name = u"screen"_s, .optional = true}};
    values.runFields = set;
    result << values;
    result << m_host.pageCommand(u"window-keys"_s, u"keyboard"_s,
                                 {u"preset rectangle magnet spectacle windows shortcuts"_s},
                                 {.title = tr("Window keys of another app"),
                                  .placeholder = tr("Whose keys?"),
                                  .items = [this](const QString&) { return presetRows(); }});
    return result;
}

// The user's own commands.

PaletteItem WindowTools::ownCommand(const core::WindowBook::Command& command) {
    const QString name = command.name;
    PaletteItem result =
        item(u"window.own:"_s + name, name, u"icon:grid"_s,
             {action(
                  tr("Run"), u"play"_s,
                  [this, command] {
                      const auto place = core::parsePlace(command.place);
                      return place ? runCommand(command.name, *place)
                                   : tr("It does not say where. Change it with Ctrl+K.");
                  },
                  After::Hide),
              action(tr("Change..."), u"pen"_s,
                     [this, command] {
                         editCommand(command.name, command);
                         return QString();
                     }),
              action(tr("Make a copy..."), u"duplicate"_s,
                     [this, command] {
                         editCommand(
                             {}, {.name = tr("%1 copy").arg(command.name), .place = command.place});
                         return QString();
                     }),
              action(
                  tr("Delete"), u"trash"_s,
                  [this, name] {
                      m_book.commands.removeIf([&name](const core::WindowBook::Command& one) {
                          return one.name == name;
                      });
                      return save();
                  },
                  After::Confirm)});
    result.subtitle = command.place;
    result.kind = tr("My window command");
    return result;
}

void WindowTools::editCommand(const QString& old, const core::WindowBook::Command& start) {
    const QString title = old.isEmpty() ? tr("New window command") : tr("Change %1").arg(old);
    const auto keep = [](const QString& value) {
        return value.isEmpty() ? ToolHost::Suggestions()
                               : ToolHost::Suggestions{{tr("Keep"), value}};
    };
    const auto askPlace = [this, title, old, start, keep](const QString& name) {
        ToolHost::Suggestions examples = keep(start.place);
        for (const QString& example : {u"50% x 100% right"_s, u"1280x720 center"_s, u"* x 100%"_s,
                                       u"60%x80% top +0 +5%"_s, u"50%x50% top left screen 2"_s}) {
            examples.append({tr("Example"), example});
        }
        m_host.ask(
            title,
            tr("Size, place, offset, screen: 50% x 100% right +10 -5% screen 2. * keeps a side."),
            [this, old, name](const QString& typed) {
                if (!core::parsePlace(typed)) {
                    return tr("Not understood. Such as 50% x 100% right, or 800x600 center.");
                }
                const core::WindowBook::Command command{.name = name, .place = typed.simplified()};
                const auto found =
                    std::ranges::find(m_book.commands, old, &core::WindowBook::Command::name);
                if (found == m_book.commands.end()) {
                    m_book.commands.append(command);
                } else {
                    *found = command;
                }
                const QString problem = save();
                return problem.isEmpty() ? tr("Saved. Search for “%1” to run it.").arg(name)
                                         : problem;
            },
            examples);
    };
    m_host.ask(
        title, tr("Type a name, then press Enter"),
        [this, old, askPlace](const QString& typed) {
            const QString name = typed.simplified();
            if (const QString problem = nameProblem(name, old); !problem.isEmpty()) {
                return problem;
            }
            askPlace(name);
            return QString();
        },
        keep(start.name));
}

QString WindowTools::runCommand(const QString& name, const core::OwnPlace& place) {
    if (!Companion::isRunning()) {
        return Companion::act(0, {}); // Says what is missing.
    }
    m_host.companion->survey([this, name, place](const Windows& windows, const Screens& screens) {
        if (screens.isEmpty()) {
            launch::notify(name, Companion::oldExtension());
        } else if (!windows.isEmpty()) {
            const Companion::Window& window = windows.constFirst();
            m_host.companion->moveTo(
                window.id, window.frame,
                core::placedFrame(place, window.frame,
                                  areaOf(screens, place.screen, window.screen)));
        }
    });
    return {};
}

// Workspaces.

QList<PaletteItem> WindowTools::workspaceRows() {
    QList<PaletteItem> result;
    for (const core::Workspace& saved : std::as_const(m_book.workspaces)) {
        result << layoutItem(saved);
    }
    return result;
}

QString WindowTools::openWorkspace(const QString& name) {
    const core::Workspace* found = layout(name);
    return found == nullptr ? tr("It is gone.") : runWorkspace(*found);
}

core::Workspace* WindowTools::layout(const QString& name) {
    const auto found = std::ranges::find(m_book.workspaces, name, &core::Workspace::name);
    return found == m_book.workspaces.end() ? nullptr : &*found;
}

PaletteItem WindowTools::layoutItem(const core::Workspace& saved) {
    const QString name = saved.name;
    PaletteItem result =
        item(u"window.layout:"_s + name, name, u"icon:layers"_s,
             {action(
                  tr("Open"), u"play"_s, [this, name] { return openWorkspace(name); }, After::Hide),
              action(tr("Change..."), u"pen"_s,
                     [this, name] {
                         editLayout(name);
                         return QString();
                     }),
              action(
                  tr("Save what's open into it"), u"check"_s,
                  [this, name] { return updateWorkspace(name); }, After::Confirm),
              action(tr("Make a copy..."), u"duplicate"_s,
                     [this, saved] {
                         core::Workspace copy = saved;
                         copy.name = tr("%1 copy").arg(saved.name);
                         nameLayout(tr("Copy of %1").arg(saved.name), copy);
                         return QString();
                     }),
              action(
                  tr("Delete"), u"trash"_s,
                  [this, name] {
                      m_book.workspaces.removeIf(
                          [&name](const core::Workspace& one) { return one.name == name; });
                      return save();
                  },
                  After::Confirm)});
    result.subtitle = tr("%1 windows").arg(saved.windows.size());
    result.kind = tr("Set of apps");
    result.keywords = {u"layout arrangement workspace open"_s};
    return result;
}

void WindowTools::nameLayout(const QString& title, const core::Workspace& start) {
    m_host.ask(
        title, tr("Type a name, such as Work, then press Enter"),
        [this, start](const QString& typed) {
            const QString name = typed.simplified();
            if (const QString problem = nameProblem(name, {}); !problem.isEmpty()) {
                return problem;
            }
            core::Workspace named = start;
            named.name = name;
            m_book.workspaces.append(named);
            // The first free one of Ctrl+Alt+1 to 9, for those who use Daylayer's keys.
            for (int i = 1; hasDefaultKeys() && i <= kWorkspaceKeys; ++i) {
                const QString keys = u"Ctrl+Alt+%1"_s.arg(i);
                if (ownerOf(keys, {}).isEmpty()) {
                    m_host.store->setShortcut(
                        {.id = u"window.layout:"_s + name, .title = name, .keys = keys});
                    emit m_host.model->shortcutsChanged();
                    break;
                }
            }
            if (const QString problem = save(); !problem.isEmpty()) {
                return problem;
            }
            editLayout(name);
            return tr("Saved. Search for “%1” to open it.").arg(name);
        },
        start.name.isEmpty() ? ToolHost::Suggestions()
                             : ToolHost::Suggestions{{tr("Use"), start.name}});
}

QString WindowTools::saveArrangement() {
    if (!Companion::isRunning()) {
        return Companion::act(0, {});
    }
    m_host.companion->survey([this](const Windows& windows, const Screens& screens) {
        if (screens.isEmpty()) {
            launch::notify(tr("Not saved"), Companion::oldExtension());
            return;
        }
        core::Workspace current;
        current.windows = openWindows(windows, screens, false);
        current.monitors = keysOf(screens);
        if (current.windows.isEmpty()) {
            launch::notify(tr("Not saved"), tr("There are no app windows on this desktop."));
            return;
        }
        nameLayout(tr("Save %1 windows as a set of apps").arg(current.windows.size()), current);
    });
    return {};
}

QList<core::WorkspaceWindow> WindowTools::openWindows(const Windows& windows,
                                                      const Screens& screens, bool allDesktops) {
    QList<core::WorkspaceWindow> result;
    for (const Companion::Window& window : windows) {
        // An app without a .desktop file could not be started again.
        if ((!allDesktops && (!window.here || window.minimized)) || window.belongs ||
            !entryOf(window.appId) || result.size() >= kMostWindows) {
            continue;
        }
        const Companion::Screen screen = screens.value(window.screen, screens.constFirst());
        // The last used one last: opening the workspace raises them in this order.
        result.prepend({.app = window.appId,
                        .argument = {},
                        .screen = screen.key,
                        .place = core::partOf(window.frame, screen.area),
                        .maximized = window.maximized,
                        .desktop = allDesktops ? window.desktop + 1 : 0});
    }
    return result;
}

QString WindowTools::updateWorkspace(const QString& name) {
    if (!Companion::isRunning()) {
        return Companion::act(0, {});
    }
    m_host.companion->survey([this, name](const Windows& windows, const Screens& screens) {
        core::Workspace* found = layout(name);
        if (found == nullptr || screens.isEmpty()) {
            launch::notify(tr("Not saved"), Companion::oldExtension());
            return;
        }
        QList<core::WorkspaceWindow> current = openWindows(windows, screens, false);
        if (current.isEmpty()) {
            launch::notify(tr("Not saved"), tr("There are no app windows on this desktop."));
            return;
        }
        const QStringList monitors = keysOf(screens);
        // What the windows open is typed by hand: it stays.
        QList<core::WorkspaceWindow> old = core::windowsFor(*found, monitors);
        for (core::WorkspaceWindow& window : current) {
            const auto same = std::ranges::find(old, window.app, &core::WorkspaceWindow::app);
            if (same != old.end()) {
                window.argument = same->argument;
                window.desktop = same->desktop;
                old.erase(same);
            }
        }
        if (found->monitors.isEmpty() || found->monitors == monitors) {
            found->monitors = monitors;
            found->windows = current;
        } else {
            found->variants.removeIf([&monitors](const core::Workspace::Variant& variant) {
                return variant.monitors == monitors;
            });
            found->variants.append({.monitors = monitors, .windows = current});
        }
        const QString problem = save();
        launch::notify(name, problem.isEmpty()
                                 ? tr("Saved %1 windows for these screens.").arg(current.size())
                                 : problem);
    });
    return {};
}

void WindowTools::editLayout(const QString& name) {
    m_host.model->pushPage({.title = tr("Set of apps: %1").arg(name),
                            .placeholder = tr("Ctrl+K on a window changes its place"),
                            .items = [this, name](const QString&) { return layoutRows(name); }});
}

QString WindowTools::changeWindow(const QString& name, int index,
                                  const std::function<void(core::WorkspaceWindow&)>& change) {
    core::Workspace* found = layout(name);
    if (found == nullptr || index >= found->windows.size()) {
        return tr("It is gone.");
    }
    change(found->windows[index]);
    const QString problem = save();
    m_host.model->refresh();
    return problem;
}

PaletteItem WindowTools::windowRow(const QString& name, int index) {
    const core::WorkspaceWindow window = layout(name)->windows.at(index);
    const auto entry = entryOf(window.app);
    const QString title = entry ? entry->name : window.app;
    const auto askPlace = [this, name, index, title] {
        m_host.ask(title, tr("Its place, such as 50% x 100% left, or maximise"),
                   [this, name, index](const QString& typed) {
                       const bool whole = typed.trimmed().startsWith(u"maxim", Qt::CaseInsensitive);
                       const auto place = core::parsePlace(whole ? u"100%x100% center"_s : typed);
                       if (!place || !place->width || !place->height) {
                           return tr("Type a size and a place, such as 50% x 100% left.");
                       }
                       // Pixels count on the screen that has the palette now.
                       const QScreen* screen = QGuiApplication::primaryScreen();
                       const QRect area({}, screen->availableGeometry().size());
                       const QRectF part =
                           core::partOf(core::placedFrame(*place, area, area), area);
                       return changeWindow(name, index, [&](core::WorkspaceWindow& changed) {
                           changed.place = part;
                           changed.maximized = whole;
                           changed.screen =
                               place->screen.isEmpty() ? changed.screen : place->screen;
                       });
                   },
                   {{tr("The left half"), u"50% x 100% left"_s},
                    {tr("The right half"), u"50% x 100% right"_s},
                    {tr("On another screen"), u"50% x 100% left screen 2"_s},
                    {tr("The whole screen"), u"maximise"_s}});
        return QString();
    };
    const auto askArgument = [this, name, index, title, current = window.argument] {
        ToolHost::Suggestions suggestions;
        if (!current.isEmpty()) {
            suggestions = {{tr("Keep"), current}, {tr("Nothing"), {}}};
        }
        m_host.ask(
            title, tr("What it opens: a link, a file or folder, or program arguments"),
            [this, name, index](const QString& typed) {
                return changeWindow(name, index, [&typed](core::WorkspaceWindow& changed) {
                    changed.argument = typed.trimmed();
                });
            },
            suggestions);
        return QString();
    };
    PaletteItem row = item({}, title, entry ? u"app:"_s + entry->icon : u"icon:grid"_s,
                           {action(tr("Change its place..."), u"grid"_s, askPlace),
                            action(tr("What it opens..."), u"link"_s, askArgument),
                            action(tr("Take it out"), u"trash"_s, [this, name, index] {
                                core::Workspace* found = layout(name);
                                if (found != nullptr && index < found->windows.size()) {
                                    found->windows.removeAt(index);
                                }
                                const QString problem = save();
                                m_host.model->refresh();
                                return problem;
                            })});
    row.subtitle = describe(window);
    row.kind = entry ? QString() : tr("Not installed");
    return row;
}

QList<PaletteItem> WindowTools::layoutRows(const QString& name) {
    const core::Workspace* found = layout(name);
    if (found == nullptr) {
        return {};
    }
    QList<PaletteItem> result;
    for (int i = 0; i < static_cast<int>(found->windows.size()); ++i) {
        result << windowRow(name, i);
    }
    result << item({}, tr("Add an app..."), u"icon:plus"_s,
                   {action(tr("Choose"), u"plus"_s, [this, name] {
                       m_host.model->pushPage(
                           {.title = tr("Add an app"),
                            .placeholder = tr("Search apps"),
                            .items = [this, name](const QString&) { return appRows(name); }});
                       return QString();
                   })});
    const QHash<QString, QString> ways{{QString(), tr("Other windows stay as they are")},
                                       {u"minimize"_s, tr("Other windows are minimised")},
                                       {u"close"_s, tr("Other windows are asked to close")}};
    PaletteItem others =
        item({}, ways.value(found->others), u"icon:layers"_s,
             {action(tr("Change"), u"redo"_s, [this, name] {
                 core::Workspace* changed = layout(name);
                 if (changed == nullptr) {
                     return tr("It is gone.");
                 }
                 static const QStringList kOrder{QString(), u"minimize"_s, u"close"_s};
                 changed->others = kOrder.at((kOrder.indexOf(changed->others) + 1) % kOrder.size());
                 const QString problem = save();
                 m_host.model->refresh();
                 return problem;
             })});
    others.subtitle = tr("On this desktop, when the set opens");
    result << others;
    result << item(
        {}, tr("Open them all"), u"icon:play"_s,
        {action(tr("Open"), u"play"_s, [this, name] { return openWorkspace(name); }, After::Hide)});
    return result;
}

QList<PaletteItem> WindowTools::appRows(const QString& name) {
    QList<PaletteItem> result;
    for (const sources::InstalledEntry& app : sources::desktopEntries()) {
        if (app.entry.noDisplay) {
            continue;
        }
        result << item(
            {}, app.entry.name, u"app:"_s + app.entry.icon,
            {action(tr("Add"), u"plus"_s, [this, name, id = app.id] {
                core::Workspace* found = layout(name);
                if (found == nullptr || found->windows.size() >= kMostWindows) {
                    return tr("There is no room for more.");
                }
                found->windows.append(
                    {.app = id, .argument = {}, .screen = {}, .place = QRectF(0, 0, 0.5, 1)});
                const QString problem = save();
                m_host.model->popPage();
                return problem.isEmpty()
                           ? tr("Added on the left half. Enter on it changes its place.")
                           : problem;
            })});
    }
    std::ranges::sort(result, [](const PaletteItem& a, const PaletteItem& b) {
        return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
    });
    return result;
}

// Opening a workspace.

QString WindowTools::runWorkspace(const core::Workspace& workspace) {
    if (!Companion::isRunning()) {
        return Companion::act(0, {});
    }
    if (workspace.windows.isEmpty()) {
        return tr("It has no apps yet. Add one with Ctrl+K, “Change”.");
    }
    if (m_run) {
        return tr("Another set of apps is still opening.");
    }
    m_run = std::make_unique<Run>();
    m_run->layout = workspace;
    m_run->since.start();
    m_host.companion->survey([this](const Windows& windows, const Screens& screens) {
        if (screens.isEmpty()) {
            m_run.reset();
            launch::notify(tr("Not moved"), Companion::oldExtension());
            return;
        }
        const QStringList monitors = keysOf(screens);
        const qsizetype saved = m_run->layout.monitors.size();
        const bool known = std::ranges::any_of(
            m_run->layout.variants, [&monitors](const core::Workspace::Variant& variant) {
                return variant.monitors == monitors;
            });
        if (saved > monitors.size() && !known) {
            launch::notify(tr("“%1” was saved with %2 screens.").arg(m_run->layout.name).arg(saved),
                           monitors.size() == 1 ? tr("Everything goes on this one for now.")
                                                : tr("The rest goes on the first one for now."));
        }
        m_run->layout.windows = core::windowsFor(m_run->layout, monitors);
        startApps(windows);
        m_host.companion->show(u"progress"_s, progress(false), [this](bool shown) {
            if (m_run) {
                m_run->panel = shown;
            }
        });
        look();
    });
    return {};
}

void WindowTools::startApps(const Windows& windows) {
    QStringList open;
    for (const Companion::Window& window : windows) {
        open << window.appId;
        m_run->before.insert(window.id);
    }
    QStringList wanted;
    for (const core::WorkspaceWindow& window : std::as_const(m_run->layout.windows)) {
        wanted << window.app;
    }
    const QList<int> matches = core::matchWindows(wanted, open, {});
    QStringList started = open;
    for (qsizetype i = 0; i < wanted.size(); ++i) {
        const core::WorkspaceWindow& window = m_run->layout.windows.at(i);
        if (matches.at(i) >= 0 && window.argument.isEmpty()) {
            continue; // Its window is open.
        }
        const auto entry = entryOf(window.app);
        if (!entry || !startApp(*entry, window.argument, started.contains(window.app)).isEmpty()) {
            m_run->missing << (entry ? entry->name : window.app);
            m_run->done.insert(static_cast<int>(i), 0);
        }
        started << window.app;
    }
}

void WindowTools::giveUp() {
    for (int i = 0; i < static_cast<int>(m_run->layout.windows.size()); ++i) {
        if (!m_run->done.contains(i)) {
            m_run->missing << appName(m_run->layout.windows.at(i).app);
            m_run->done.insert(i, 0);
        }
    }
}

void WindowTools::look() {
    m_host.companion->survey([this](const Windows& windows, const Screens& screens) {
        if (!m_run) {
            return;
        }
        if (screens.isEmpty()) { // The extension went away, as when the screen is locked.
            m_run.reset();
            return;
        }
        if (m_run->done.size() < m_run->layout.windows.size()) {
            assign(windows, screens);
            const bool waiting = m_run->done.size() < m_run->layout.windows.size() &&
                                 m_run->since.durationElapsed() < kMostWait;
            m_look.start(waiting ? kLook : kSettle);
            if (!waiting) {
                giveUp();
            }
            showProgress(false);
            return;
        }
        if (m_run->checks == 0) {
            sortDesktops();
        }
        check(windows, screens);
        if (++m_run->checks < kChecks && !m_run->elsewhere.isEmpty()) {
            m_look.start(kSettle);
            return;
        }
        finish(windows);
    });
}

// Gives open windows to the workspace's entries that have none yet, and places them.
void WindowTools::assign(const Windows& windows, const Screens& screens) {
    const QList<uint> taken = m_run->done.values();
    Windows free;
    QStringList open;
    QList<bool> fresh;
    for (const Companion::Window& window : windows) {
        if (!taken.contains(window.id)) {
            free << window;
            open << window.appId;
            fresh << !m_run->before.contains(window.id);
        }
    }
    QList<int> waiting;
    QStringList wanted;
    for (int i = 0; i < static_cast<int>(m_run->layout.windows.size()); ++i) {
        if (!m_run->done.contains(i)) {
            waiting << i;
            wanted << m_run->layout.windows.at(i).app;
        }
    }
    const QList<int> matches = core::matchWindows(wanted, open, fresh);
    for (qsizetype i = 0; i < waiting.size(); ++i) {
        const int match = matches.at(i);
        if (match < 0) {
            continue;
        }
        const core::WorkspaceWindow& entry = m_run->layout.windows.at(waiting.at(i));
        // What it opens may come in a new window, or as a tab in the one that is there.
        if (!entry.argument.isEmpty() && !fresh.at(match) &&
            m_run->since.durationElapsed() < kOwnWindow) {
            continue;
        }
        m_run->done.insert(waiting.at(i), free.at(match).id);
        place(entry, free.at(match), screens);
    }
}

void WindowTools::place(const core::WorkspaceWindow& wanted, const Companion::Window& window,
                        const Screens& screens) const {
    const QRect area = areaOf(screens, wanted.screen, 0);
    if (wanted.desktop == 0 && wanted.maximized && window.maximized && window.here &&
        !window.minimized && areaOf(screens, {}, window.screen) == area) {
        return;
    }
    if (wanted.desktop > 0) {
        Companion::toDesktop(window.id, wanted.desktop - 1);
    } else {
        Companion::act(window.id, u"here"_s);
    }
    m_host.companion->moveTo(window.id, window.frame, core::partIn(wanted.place, area));
    if (wanted.maximized) {
        Companion::act(window.id, u"maximize"_s); // moveTo() took it out of that state.
    }
}

// GNOME removes empty desktops, so one that opened before those in front of it had their windows
// is too far to the front. From the first on, each is where it should be.
// shortcut: a desktop that stays empty is left out; when that is a problem, use GNOME's fixed
// number.
void WindowTools::sortDesktops() {
    QList<std::pair<int, uint>> windows;
    for (auto it = m_run->done.cbegin(); it != m_run->done.cend(); ++it) {
        const int desktop = m_run->layout.windows.at(it.key()).desktop;
        if (desktop > 0 && it.value() != 0) {
            windows.append({desktop, it.value()});
        }
    }
    std::ranges::sort(windows);
    for (const auto& [desktop, window] : std::as_const(windows)) {
        Companion::toDesktop(window, desktop - 1);
    }
}

void WindowTools::check(const Windows& windows, const Screens& screens) {
    m_run->elsewhere.clear();
    m_run->large.clear();
    for (auto it = m_run->done.cbegin(); it != m_run->done.cend(); ++it) {
        const auto window = std::ranges::find(windows, it.value(), &Companion::Window::id);
        const core::WorkspaceWindow& wanted = m_run->layout.windows.at(it.key());
        if (window == windows.end() || wanted.maximized) {
            continue;
        }
        const QRect target = core::partIn(wanted.place, areaOf(screens, wanted.screen, 0));
        if (core::isPlaced(window->frame, target)) {
            continue;
        }
        // An app that does not get any smaller is as well placed as it can be.
        const QSize over = window->frame.size() - target.size();
        if (core::isPlaced({window->frame.topLeft(), target.size()}, target) && over.width() >= 0 &&
            over.height() >= 0) {
            m_run->large.insert(it.key());
            continue;
        }
        m_run->elsewhere.insert(it.key());
        m_host.companion->moveTo(window->id, window->frame, target);
    }
}

QJsonObject WindowTools::progress(bool finished) const {
    QJsonArray rows;
    for (int i = 0; i < static_cast<int>(m_run->layout.windows.size()); ++i) {
        const auto entry = entryOf(m_run->layout.windows.at(i).app);
        QString text = tr("In place");
        QString state = u"good"_s;
        if (!m_run->done.contains(i)) {
            text = tr("Opening");
            state = u"busy"_s;
        } else if (m_run->done.value(i) == 0) {
            text = tr("Didn't open");
            state = u"bad"_s;
        } else if (finished && m_run->elsewhere.contains(i)) {
            text = tr("Open, but not in place");
            state = u"bad"_s;
        } else if (m_run->large.contains(i)) {
            text = tr("In place, at its smallest size");
        }
        rows.append(QJsonObject{{u"icon"_s, entry ? entry->icon : QString()},
                                {u"name"_s, entry ? entry->name : m_run->layout.windows.at(i).app},
                                {u"text"_s, text},
                                {u"state"_s, state}});
    }
    const bool ready = finished && m_run->missing.isEmpty() && m_run->elsewhere.isEmpty();
    return {{u"title"_s, ready ? tr("“%1” is ready.").arg(m_run->layout.name) : m_run->layout.name},
            {u"close"_s, tr("Close")},
            {u"rows"_s, rows}};
}

void WindowTools::showProgress(bool finished) {
    if (m_run->panel) {
        m_host.companion->show(u"progress"_s, progress(finished));
    }
}

void WindowTools::finish(const Windows& windows) {
    showProgress(true);
    const Run run = *std::exchange(m_run, nullptr);
    const auto elsewhere = run.elsewhere.size();
    const QList<uint> used = run.done.values();
    for (const Companion::Window& window : windows) {
        if (!run.layout.others.isEmpty() && window.here && !window.minimized &&
            !used.contains(window.id)) {
            Companion::act(window.id, run.layout.others);
        }
    }
    QStringList problems;
    if (!run.missing.isEmpty()) {
        problems << tr("Did not open: %1.").arg(run.missing.join(u", "));
    }
    if (elsewhere > 0) {
        problems << tr("%1 windows kept a size or place of their own.").arg(elsewhere);
    }
    if (run.panel) {
        if (problems.isEmpty()) {
            QTimer::singleShot(kPanelStays, this, [this] {
                if (!m_run) {
                    m_host.companion->show(u"progress"_s, {});
                }
            });
        }
        return; // It stays while something is wrong, and says what.
    }
    if (!problems.isEmpty()) {
        launch::notify(tr("%1: not everything is in place").arg(run.layout.name),
                       problems.join(u' '));
    }
}

// The app in front.

QString WindowTools::cycle(int step) const {
    if (!Companion::isRunning()) {
        return Companion::act(0, {});
    }
    m_host.companion->survey([step](const Windows& windows, const Screens&) {
        if (windows.isEmpty()) {
            return;
        }
        const Companion::Window& front = windows.constFirst();
        QList<uint> own;
        for (const Companion::Window& window : windows) {
            if (window.app == front.app && window.appId == front.appId) {
                own << window.id;
            }
        }
        std::ranges::sort(own); // The order in which they were opened.
        const qsizetype next = (own.indexOf(front.id) + step + own.size()) % own.size();
        Companion::act(own.at(next), u"activate"_s);
    });
    return {};
}

QString WindowTools::restartFront() const {
    if (!Companion::isRunning()) {
        return Companion::act(0, {});
    }
    m_host.companion->survey([](const Windows& windows, const Screens& screens) {
        if (screens.isEmpty()) {
            launch::notify(tr("Not restarted"), Companion::oldExtension());
        } else if (!windows.isEmpty()) {
            if (const QString problem = Companion::app(windows.constFirst().appId, u"restart"_s);
                !problem.isEmpty()) {
                launch::notify(tr("Not restarted"), problem);
            }
        }
    });
    return {};
}

// Key presets.

QList<PaletteItem> WindowTools::presetRows() {
    QList<PaletteItem> result;
    for (int i = 0; i < static_cast<int>(presets().size()); ++i) {
        const QString name = QString::fromLatin1(presets().at(i).name);
        PaletteItem row = item({}, name, u"icon:keyboard"_s,
                               {action(tr("Look at its keys"), u"play"_s, [this, i, name] {
                                   m_host.model->pushPage({.title = tr("Keys of %1").arg(name),
                                                           .placeholder = tr("Search"),
                                                           .items = [this, i](const QString&) {
                                                               return presetKeys(i);
                                                           }});
                                   return QString();
                               })});
        row.subtitle = tr("%1 keys. Nothing is set yet.").arg(presets().at(i).keys.size());
        result << row;
    }
    return result;
}

QString WindowTools::ownerOf(const QString& keys, const QString& id) const {
    const auto owner = shortcutOwner(*m_host.store, keys, id);
    return owner ? owner->title : QString();
}

QHash<QString, QString> WindowTools::windowTitles() const {
    constexpr int kAll = 500;
    QHash<QString, QString> titles;
    for (const QVariant& command : m_host.model->commands(u"window"_s, kAll)) {
        const QVariantMap map = command.toMap();
        titles.insert(map.value(u"id"_s).toString(), map.value(u"title"_s).toString());
    }
    return titles;
}

bool WindowTools::hasDefaultKeys() const {
    return std::ranges::any_of(presets().constFirst().keys, [this](const auto& key) {
        return m_host.store->keysOf(commandId(key.first)) == keysOf(key.second);
    });
}

QString WindowTools::setDefaultKeys(bool on) {
    return on ? setPreset(0) : removePreset(0);
}

QString WindowTools::resetKeys() {
    const bool ours = hasDefaultKeys();
    const QList<core::PaletteStore::Shortcut> all = m_host.store->shortcuts();
    for (const core::PaletteStore::Shortcut& shortcut : all) {
        // Not those of the user's own commands and workspaces, "window.own:..." and the like.
        if (shortcut.id == u"page.workspaces" ||
            (shortcut.id.startsWith(u"window.") && !shortcut.id.contains(u':'))) {
            m_host.store->setShortcut({.id = shortcut.id, .title = {}, .keys = {}});
        }
    }
    if (ours) {
        return setPreset(0);
    }
    emit m_host.model->shortcutsChanged();
    m_host.model->refresh();
    return tr("Removed.");
}

QString WindowTools::setPreset(int preset) {
    const QHash<QString, QString> titles = windowTitles();
    int set = 0;
    for (const auto& [what, text] : presets().at(preset).keys) {
        const QString id = commandId(what);
        // Keys that another command of Daylayer has stay with it.
        if (ownerOf(keysOf(text), id).isEmpty()) {
            m_host.store->setShortcut(
                {.id = id, .title = titles.value(id, id), .keys = keysOf(text)});
            ++set;
        }
    }
    emit m_host.model->shortcutsChanged();
    m_host.model->refresh();
    return tr("Set %1 keys. Settings, Shortcuts marks those that GNOME uses itself.").arg(set);
}

QString WindowTools::removePreset(int preset) const {
    for (const auto& [what, text] : presets().at(preset).keys) {
        const QString id = commandId(what);
        if (m_host.store->keysOf(id) == keysOf(text)) {
            m_host.store->setShortcut({.id = id, .title = {}, .keys = {}});
        }
    }
    emit m_host.model->shortcutsChanged();
    m_host.model->refresh();
    return tr("Removed.");
}

QList<PaletteItem> WindowTools::presetKeys(int preset) {
    PaletteItem all = item({}, tr("Use these keys"), u"icon:check"_s,
                           {action(
                               tr("Set them all"), u"check"_s,
                               [this, preset] { return setPreset(preset); }, After::Confirm)});
    all.subtitle = tr("Asks once more. Keys these commands have now are replaced.");
    QList<PaletteItem> result{
        all, item({}, tr("Take these keys away again"), u"icon:undo"_s,
                  {action(
                      tr("Remove them"), u"undo"_s, [this, preset] { return removePreset(preset); },
                      After::Confirm)})};
    const QHash<QString, QString> titles = windowTitles();
    for (const auto& [what, text] : presets().at(preset).keys) {
        const QString id = commandId(what);
        const QString now = m_host.store->keysOf(id);
        const QString owner = ownerOf(keysOf(text), id);
        PaletteItem row = item({}, titles.value(id, id), u"icon:keyboard"_s, {});
        row.kind = keysOf(text);
        if (!owner.isEmpty()) {
            row.subtitle = tr("Left out: “%1” has these keys").arg(owner);
        } else if (now == row.kind) {
            row.subtitle = tr("Set");
        } else if (!now.isEmpty()) {
            row.subtitle = tr("%1 now").arg(now);
        }
        result << row;
    }
    return result;
}

} // namespace daylayer::app
