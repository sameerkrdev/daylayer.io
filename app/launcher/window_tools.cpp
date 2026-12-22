// SPDX-License-Identifier: GPL-3.0-or-later
#include "window_tools.h"

#include "core/window/tiling.h"
#include "launch.h"
#include "palette_model.h"
#include "preferences.h"
#include "sources.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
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
constexpr auto kSettle = 800ms; // For a window to take its place.
constexpr auto kOwnWindow = 4s; // For an app that is open to make a new window.
constexpr auto kMostWait = 25s; // For all windows to come.
constexpr int kChecks = 2;      // Looks at a finished layout.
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

// Starts the app of a layout's window with what it should open. `another` asks for one more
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
        if (!name.isEmpty() && (screens.at(i).name.compare(name, Qt::CaseInsensitive) == 0 ||
                                QString::number(i + 1) == name)) {
            return screens.at(i).area;
        }
    }
    return screens.value(otherwise, screens.value(0)).area;
}

bool isAt(const QRect& frame, const QRect& target) {
    constexpr int kNear = 24; // Terminals round their size to whole letters.
    return std::abs(frame.x() - target.x()) <= kNear && std::abs(frame.y() - target.y()) <= kNear &&
           std::abs(frame.width() - target.width()) <= kNear &&
           std::abs(frame.height() - target.height()) <= kNear;
}

QString describe(const core::LayoutWindow& window) {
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
    static const QList<Preset> list{{"Rectangle and Magnet",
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
    return u"window."_s + QString::fromLatin1(what);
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

QString WindowTools::nameProblem(const QString& name, const QString& old) const {
    if (name.isEmpty()) {
        return tr("Type a name.");
    }
    const bool taken =
        std::ranges::count(m_book.commands, name, &core::WindowBook::Command::name) > 0 ||
        std::ranges::count(m_book.layouts, name, &core::Layout::name) > 0;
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
    for (const core::Layout& saved : std::as_const(m_book.layouts)) {
        result << layoutItem(saved);
    }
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
    add(u"page.save-layout"_s, tr("Save the windows on screen as a layout..."), u"layers"_s,
        u"workspace arrangement current save"_s,
        action(tr("Save"), u"check"_s, [this] { return saveArrangement(); }));
    add(u"page.new-layout"_s, tr("New window layout..."), u"layers"_s,
        u"workspace arrangement create apps"_s, action(tr("Start"), u"plus"_s, [this] {
            nameLayout(tr("New window layout"), {});
            return QString();
        }));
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

// Layouts.

core::Layout* WindowTools::layout(const QString& name) {
    const auto found = std::ranges::find(m_book.layouts, name, &core::Layout::name);
    return found == m_book.layouts.end() ? nullptr : &*found;
}

PaletteItem WindowTools::layoutItem(const core::Layout& saved) {
    const QString name = saved.name;
    PaletteItem result =
        item(u"window.layout:"_s + name, name, u"icon:layers"_s,
             {action(
                  tr("Put the windows in place"), u"play"_s,
                  [this, name] {
                      const core::Layout* found = layout(name);
                      return found == nullptr ? tr("It is gone.") : runLayout(*found);
                  },
                  After::Hide),
              action(tr("Change..."), u"pen"_s,
                     [this, name] {
                         editLayout(name);
                         return QString();
                     }),
              action(tr("Make a copy..."), u"duplicate"_s,
                     [this, saved] {
                         core::Layout copy = saved;
                         copy.name = tr("%1 copy").arg(saved.name);
                         nameLayout(tr("Copy of %1").arg(saved.name), copy);
                         return QString();
                     }),
              action(
                  tr("Delete"), u"trash"_s,
                  [this, name] {
                      m_book.layouts.removeIf(
                          [&name](const core::Layout& one) { return one.name == name; });
                      return save();
                  },
                  After::Confirm)});
    result.subtitle = tr("%1 windows").arg(saved.windows.size());
    result.kind = tr("Window layout");
    result.keywords = {u"layout arrangement workspace"_s};
    return result;
}

void WindowTools::nameLayout(const QString& title, const core::Layout& start) {
    m_host.ask(
        title, tr("Type a name, such as Work, then press Enter"),
        [this, start](const QString& typed) {
            const QString name = typed.simplified();
            if (const QString problem = nameProblem(name, {}); !problem.isEmpty()) {
                return problem;
            }
            core::Layout named = start;
            named.name = name;
            m_book.layouts.append(named);
            if (const QString problem = save(); !problem.isEmpty()) {
                return problem;
            }
            editLayout(name);
            return tr("Saved. Search for “%1” to put the windows in place.").arg(name);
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
        core::Layout current;
        for (const Companion::Window& window : windows) {
            // An app without a .desktop file could not be started again.
            if (!window.here || window.minimized || window.belongs || !entryOf(window.appId) ||
                current.windows.size() >= kMostWindows) {
                continue;
            }
            const Companion::Screen screen = screens.value(window.screen, screens.constFirst());
            // The last used one last: running the layout raises them in this order.
            current.windows.prepend({.app = window.appId,
                                     .argument = {},
                                     .screen = screen.name,
                                     .place = core::partOf(window.frame, screen.area),
                                     .maximized = window.maximized});
        }
        if (current.windows.isEmpty()) {
            launch::notify(tr("Not saved"), tr("There are no app windows on this workspace."));
            return;
        }
        nameLayout(tr("Save %1 windows as a layout").arg(current.windows.size()), current);
    });
    return {};
}

void WindowTools::editLayout(const QString& name) {
    m_host.model->pushPage({.title = tr("Layout: %1").arg(name),
                            .placeholder = tr("Ctrl+K on a window changes its place"),
                            .items = [this, name](const QString&) { return layoutRows(name); }});
}

QString WindowTools::changeWindow(const QString& name, int index,
                                  const std::function<void(core::LayoutWindow&)>& change) {
    core::Layout* found = layout(name);
    if (found == nullptr || index >= found->windows.size()) {
        return tr("It is gone.");
    }
    change(found->windows[index]);
    const QString problem = save();
    m_host.model->refresh();
    return problem;
}

PaletteItem WindowTools::windowRow(const QString& name, int index) {
    const core::LayoutWindow window = layout(name)->windows.at(index);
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
                       return changeWindow(name, index, [&](core::LayoutWindow& changed) {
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
                return changeWindow(name, index, [&typed](core::LayoutWindow& changed) {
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
                                core::Layout* found = layout(name);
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
    const core::Layout* found = layout(name);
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
                 core::Layout* changed = layout(name);
                 if (changed == nullptr) {
                     return tr("It is gone.");
                 }
                 static const QStringList kOrder{QString(), u"minimize"_s, u"close"_s};
                 changed->others = kOrder.at((kOrder.indexOf(changed->others) + 1) % kOrder.size());
                 const QString problem = save();
                 m_host.model->refresh();
                 return problem;
             })});
    others.subtitle = tr("On this workspace, when the layout is run");
    result << others;
    result << item({}, tr("Put the windows in place"), u"icon:play"_s,
                   {action(
                       tr("Run"), u"play"_s,
                       [this, name] {
                           const core::Layout* now = layout(name);
                           return now == nullptr ? tr("It is gone.") : runLayout(*now);
                       },
                       After::Hide)});
    return result;
}

QList<PaletteItem> WindowTools::appRows(const QString& name) {
    QList<PaletteItem> result;
    for (const sources::InstalledEntry& app : sources::desktopEntries()) {
        if (app.entry.noDisplay) {
            continue;
        }
        result << item({}, app.entry.name, u"app:"_s + app.entry.icon,
                       {action(tr("Add"), u"plus"_s, [this, name, id = app.id] {
                           core::Layout* found = layout(name);
                           if (found == nullptr || found->windows.size() >= kMostWindows) {
                               return tr("There is no room for more.");
                           }
                           found->windows.append({.app = id,
                                                  .argument = {},
                                                  .screen = {},
                                                  .place = QRectF(0, 0, 0.5, 1),
                                                  .maximized = false});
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

// Running a layout.

QString WindowTools::runLayout(const core::Layout& layout) {
    if (!Companion::isRunning()) {
        return Companion::act(0, {});
    }
    if (layout.windows.isEmpty()) {
        return tr("It has no windows yet. Add an app with Ctrl+K, “Change”.");
    }
    if (m_run) {
        return tr("A layout is still being put in place.");
    }
    m_run = std::make_unique<Run>();
    m_run->layout = layout;
    m_run->since.start();
    m_host.companion->survey([this](const Windows& windows, const Screens& screens) {
        if (screens.isEmpty()) {
            m_run.reset();
            launch::notify(tr("Not moved"), Companion::oldExtension());
            return;
        }
        startApps(windows);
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
    for (const core::LayoutWindow& window : std::as_const(m_run->layout.windows)) {
        wanted << window.app;
    }
    const QList<int> matches = core::matchWindows(wanted, open, {});
    QStringList started = open;
    for (qsizetype i = 0; i < wanted.size(); ++i) {
        const core::LayoutWindow& window = m_run->layout.windows.at(i);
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
                for (int i = 0; i < static_cast<int>(m_run->layout.windows.size()); ++i) {
                    if (!m_run->done.contains(i)) {
                        m_run->missing << appName(m_run->layout.windows.at(i).app);
                        m_run->done.insert(i, 0);
                    }
                }
            }
            return;
        }
        const int elsewhere = check(windows, screens);
        if (++m_run->checks < kChecks && elsewhere > 0) {
            m_look.start(kSettle);
            return;
        }
        finish(windows, elsewhere);
    });
}

// Gives open windows to the layout's entries that have none yet, and places them.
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
        const core::LayoutWindow& entry = m_run->layout.windows.at(waiting.at(i));
        // What it opens may come in a new window, or as a tab in the one that is there.
        if (!entry.argument.isEmpty() && !fresh.at(match) &&
            m_run->since.durationElapsed() < kOwnWindow) {
            continue;
        }
        m_run->done.insert(waiting.at(i), free.at(match).id);
        place(entry, free.at(match), screens);
    }
}

void WindowTools::place(const core::LayoutWindow& wanted, const Companion::Window& window,
                        const Screens& screens) const {
    const QRect area = areaOf(screens, wanted.screen, 0);
    if (wanted.maximized && window.maximized && window.here && !window.minimized &&
        areaOf(screens, {}, window.screen) == area) {
        return;
    }
    Companion::act(window.id, u"here"_s);
    m_host.companion->moveTo(window.id, window.frame, core::partIn(wanted.place, area));
    if (wanted.maximized) {
        Companion::act(window.id, u"maximize"_s); // moveTo() took it out of that state.
    }
}

int WindowTools::check(const Windows& windows, const Screens& screens) {
    int elsewhere = 0;
    for (auto it = m_run->done.cbegin(); it != m_run->done.cend(); ++it) {
        const auto window = std::ranges::find(windows, it.value(), &Companion::Window::id);
        const core::LayoutWindow& wanted = m_run->layout.windows.at(it.key());
        if (window == windows.end() || wanted.maximized) {
            continue;
        }
        const QRect target = core::partIn(wanted.place, areaOf(screens, wanted.screen, 0));
        if (!isAt(window->frame, target)) {
            ++elsewhere;
            m_host.companion->moveTo(window->id, window->frame, target);
        }
    }
    return elsewhere;
}

void WindowTools::finish(const Windows& windows, int elsewhere) {
    const Run run = *std::exchange(m_run, nullptr);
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
    for (const core::PaletteStore::Shortcut& shortcut : m_host.store->shortcuts()) {
        if (shortcut.keys == keys && shortcut.id != id) {
            return shortcut.title;
        }
    }
    for (const preferences::BuiltInShortcut& shortcut : preferences::builtInShortcuts()) {
        if (preferences::shortcutKeys(shortcut) == keys) {
            return shortcut.description;
        }
    }
    return {};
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
