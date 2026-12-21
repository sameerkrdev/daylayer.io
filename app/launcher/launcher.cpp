// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher.h"

#include "core/answers/answers.h"
#include "core/answers/calculator.h"
#include "core/palette/quick_link.h"
#include "launch.h"
#include "palette.h"
#include "palette_model.h"
#include "platform/linux/portal.h"
#include "preferences.h"
#include "preview.h"
#include "sources.h"
#include "web.h"

#include <QClipboard>
#include <QColor>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QMimeData>
#include <QRegularExpression>
#include <QSet>

#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using sources::item;
using After = PaletteAction::After;

constexpr auto kReloadDelay = 2s;
constexpr auto kMaxAge = 5min; // Of what no watcher covers: bookmarks, SSH hosts.
constexpr qsizetype kMaxFilesInResults = 6;
constexpr qsizetype kMaxCalculations = 20;

bool on(const QString& extension) {
    return preferences::extensionOn(extension);
}

// The items, or none when their extension is off.
QList<PaletteItem> ifOn(const QString& extension, const QList<PaletteItem>& items) {
    return on(extension) ? items : QList<PaletteItem>();
}

// Which extensions are on, to notice a change.
QString extensionState() {
    QString state;
    for (const QString& id : {u"apps"_s, u"systemSettings"_s, u"systemCommands"_s, u"terminal"_s,
                              u"web"_s, u"windows"_s, u"clipboard"_s}) {
        state += on(id) ? u'1' : u'0';
    }
    return state;
}

} // namespace

Launcher::Launcher(Palette& palette, core::PaletteStore& store)
    : m_palette(palette), m_model(palette.model()), m_store(store),
      m_content({u"localsearch"_s, u"search"_s, u"--files"_s, u"--limit=40"_s, u"--"_s}),
      m_packages({u"apt-cache"_s, u"search"_s, u"--names-only"_s, u"--"_s}), m_reminders(store),
      m_picker(palette.engine(), m_history, m_companion, store) {
    connect(&m_fileIndex, &FileIndex::found, &m_model, &PaletteModel::refresh);
    connect(&m_content, &ProgramSearch::found, &m_model, &PaletteModel::refresh);
    connect(&m_packages, &ProgramSearch::found, &m_model, &PaletteModel::refresh);
    connect(&m_lookup, &Lookup::changed, &m_model, &PaletteModel::refresh);
    connect(&m_companion, &Companion::copied, this, [this](const QString& text) {
        m_history.addText(text);
        m_picker.refresh();
    });
    connect(&m_companion, &Companion::typeFailed, this, [] {
        launch::notify(tr("Not typed"),
                       tr("The app did not take the text. Open the picker again and copy it."));
    });
    connect(&m_companion, &Companion::copiedImage, this, [this](const QByteArray& png) {
        m_history.addImage(png);
        m_picker.refresh();
    });
    connect(&m_picker, &Picker::commandWanted, this, [this](const QString& id) {
        if (id.startsWith(u"page.")) {
            m_palette.show({}); // Pages open in the palette.
        }
        m_model.runById(id);
    });
    connect(&m_companion, &Companion::windowsChanged, this, [this] {
        m_model.setGroup(tr("Windows"), ifOn(u"windows"_s, m_companion.windows()),
                         PaletteModel::Home::SearchOnly);
        m_model.setGroup(tr("Window"),
                         Companion::isRunning() ? ifOn(u"windows"_s, Companion::commands())
                                                : QList<PaletteItem>(),
                         PaletteModel::Home::SearchOnly);
        if (m_model.onPage()) {
            m_model.refresh();
        }
    });
    connect(&m_focusEnd, &QTimer::timeout, this, &Launcher::endFocus);
    m_focusEnd.setSingleShot(true);
    connect(&m_currency, &Currency::changed, &m_model, &PaletteModel::refresh);
    connect(&m_reminders, &Reminders::changed, &m_model, &PaletteModel::refresh);
    connect(&m_model, &PaletteModel::groupsChanged, this, &Launcher::loadTogether);
    connect(&m_awakeEnd, &QTimer::timeout, this, &Launcher::letSleep);
    m_awakeEnd.setSingleShot(true);
    m_reload.setSingleShot(true);
    m_reload.setInterval(kReloadDelay);
    connect(&m_reload, &QTimer::timeout, this, &Launcher::loadGroups);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_reload,
            qOverload<>(&QTimer::start));
    connect(&palette, &Palette::aboutToShow, this, [this] {
        m_companion.refresh();
        m_history.update();
        Companion::watchClipboard(preferences::paletteClipboard());
        if (preferences::paletteBookmarks() != m_withBookmarks ||
            extensionState() != m_extensions) {
            loadGroups();
        } else if (m_loaded.isValid() && m_loaded.durationElapsed() > kMaxAge) {
            m_reload.start();
        }
    });
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &Launcher::rememberClip);
    // The selection arrives only after the palette has the keyboard.
    connect(QGuiApplication::clipboard(), &QClipboard::changed, this, [this] {
        if (m_model.pageTitle() == textPageTitle()) {
            m_model.refresh();
        }
    });
    useDesktopIcons();
    addSources();
    QTimer::singleShot(0, this, &Launcher::loadGroups); // After the app has started.
}

void Launcher::addSources() {
    using Place = PaletteModel::Place;
    // shortcut: a prefix of an extension that is off still takes the query and shows nothing;
    // let it fall through to the normal search if users trip over it.
    m_model.addPrefix(u">"_s, tr("Run a command"), [](const QString& rest) {
        return ifOn(u"terminal"_s, sources::terminalCommand(rest));
    });
    m_model.addPrefix(u"??"_s, tr("Web"),
                      [](const QString& rest) { return ifOn(u"web"_s, web::searchItems(rest)); });
    m_model.addPrefix(u"!"_s, tr("Search a site"),
                      [this](const QString& rest) { return ifOn(u"web"_s, siteSearch(rest)); });
    m_model.addPrefix(u"/"_s, tr("Files"), [this](const QString& rest) {
        return on(u"files"_s) ? withApps(sources::filesAt(u'/' + rest)) : QList<PaletteItem>();
    });
    m_model.addPrefix(u"~/"_s, tr("Files"), [this](const QString& rest) {
        return on(u"files"_s) ? withApps(sources::filesAt(u"~/"_s + rest)) : QList<PaletteItem>();
    });
    m_model.addSource(tr("Answer"), Place::BeforeResults,
                      [this](const QString& query) { return answers(query); });
    m_model.addSource(tr("Files"), Place::AfterResults, [this](const QString& query) {
        return on(u"files"_s) && preferences::paletteFiles()
                   ? files(query).mid(0, kMaxFilesInResults)
                   : QList<PaletteItem>();
    });
    m_model.addSource(tr("Use what you typed"), Place::AfterResults,
                      [this](const QString& query) { return otherUses(query); });
}

// Qt does not ask the desktop which icons the user chose.
void Launcher::useDesktopIcons() {
    QDBusMessage call = QDBusMessage::createMethodCall(
        u"org.freedesktop.portal.Desktop"_s, u"/org/freedesktop/portal/desktop"_s,
        u"org.freedesktop.portal.Settings"_s, u"ReadOne"_s);
    call << u"org.gnome.desktop.interface"_s << u"icon-theme"_s;
    auto* reply = new QDBusPendingCallWatcher(platform::portalBus().asyncCall(call), this);
    connect(reply, &QDBusPendingCallWatcher::finished, this, [reply] {
        const QString name = QDBusPendingReply<QDBusVariant>(*reply).value().variant().toString();
        if (!name.isEmpty()) {
            QIcon::setThemeName(name);
        }
        reply->deleteLater();
    });
    QIcon::setFallbackSearchPaths(QIcon::fallbackSearchPaths() << u"/usr/share/pixmaps"_s);
}

void Launcher::loadGroups() {
    using Home = PaletteModel::Home;
    sources::Apps installed = sources::installedApps();
    addAppActions(installed.apps);
    m_companion.refresh();
    Companion::watchClipboard(preferences::paletteClipboard());
    m_extensions = extensionState();
    m_model.setGroup(tr("Apps"), ifOn(u"apps"_s, installed.apps), Home::Listed);
    m_model.setGroup(tr("Settings"), ifOn(u"systemSettings"_s, installed.settings),
                     Home::SearchOnly);
    m_model.setGroup(tr("System"), ifOn(u"systemCommands"_s, sources::systemCommands()),
                     Home::SearchOnly);
    const sources::ScriptHost host{
        .ask = [this](const QString& title, const QString& prompt,
                      const sources::ScriptHost::Next& next) { ask(title, prompt, next); },
        .show = [this](const QString& title, const QString& text) { showText(title, text); },
        .context = this};
    m_model.setGroup(tr("Scripts"), ifOn(u"terminal"_s, sources::scripts(host)), Home::SearchOnly);
    m_model.setGroup(tr("SSH"), ifOn(u"terminal"_s, sources::sshHosts()), Home::SearchOnly);
    m_withBookmarks = preferences::paletteBookmarks();
    m_model.setGroup(tr("Bookmarks"),
                     m_withBookmarks && on(u"web"_s) ? sources::bookmarks() : QList<PaletteItem>(),
                     Home::SearchOnly);
    loadLinks();
    loadTogether();
    m_loaded.start();
    QStringList folders = sources::appFolders();
    folders << sources::scriptFolder();
    for (const QString& folder : std::as_const(folders)) {
        if (QDir(folder).exists() && !m_watcher.directories().contains(folder)) {
            m_watcher.addPath(folder);
        }
    }
}

void Launcher::loadLinks() {
    QList<PaletteItem> links;
    for (const core::PaletteStore::Entry& link : m_store.links()) {
        if (!core::linkFields(link.value).isEmpty()) {
            continue; // These show up under what was typed.
        }
        PaletteItem entry =
            item(u"link:"_s + link.name, link.name, u"icon:link"_s,
                 {{.title = tr("Open"),
                   .icon = u"play"_s,
                   .run =
                       [value = link.value] {
                           const QString copied = QGuiApplication::clipboard()->text().trimmed();
                           return launch::open(
                               QUrl(QString(value).replace(
                                        u"{clipboard}"_s,
                                        QString::fromLatin1(QUrl::toPercentEncoding(copied))),
                                    QUrl::StrictMode));
                       }},
                  sources::copyAction(tr("Copy the link"), link.value),
                  {.title = tr("Delete the quick link"),
                   .icon = u"trash"_s,
                   .run =
                       [this, name = link.name] {
                           m_store.removeLink(name);
                           loadLinks();
                           return QString();
                       },
                   .after = After::Confirm}});
        entry.subtitle = link.value;
        entry.kind = tr("Quick link");
        links.append(entry);
    }
    m_model.setGroup(tr("Quick links"), ifOn(u"web"_s, links), PaletteModel::Home::SearchOnly);
}

void Launcher::loadTogether() {
    QList<PaletteItem> groups;
    const QMap<QString, QStringList>& all = m_store.groups();
    for (auto it = all.cbegin(); it != all.cend(); ++it) {
        const QString& name = it.key();
        PaletteItem group =
            item(u"group:"_s + name, name, u"icon:layers"_s,
                 {{.title = tr("Start all"),
                   .icon = u"play"_s,
                   .run =
                       [this, ids = it.value()] {
                           qsizetype failed = 0;
                           for (const QString& id : ids) {
                               failed += m_model.runById(id) ? 0 : 1;
                           }
                           return failed == 0
                                      ? QString()
                                      : tr("%1 of %2 did not start.").arg(failed).arg(ids.size());
                       }},
                  {.title = tr("Delete the group"),
                   .icon = u"trash"_s,
                   .run =
                       [this, name] {
                           m_store.setGroup(name, {});
                           loadTogether();
                           return QString();
                       },
                   .after = After::Confirm}});
        group.subtitle = tr("Starts %1 together").arg(it.value().size());
        group.kind = tr("Group");
        groups.append(group);
    }
    m_model.setGroup(tr("Groups"), groups, PaletteModel::Home::SearchOnly);
}

QList<PaletteItem> Launcher::answers(const QString& query) {
    QList<PaletteItem> result;
    QString text = query.trimmed();
    const bool webOn = on(u"web"_s);
    if (const QUrl url = web::address(text); webOn && url.isValid() && !url.isEmpty()) {
        const PaletteItem address = item(
            {}, tr("Open %1").arg(url.toString()), u"icon:link"_s,
            {{.title = tr("Open"), .icon = u"play"_s, .run = [url] { return launch::open(url); }},
             sources::copyAction(tr("Copy the link"), url.toString()),
             openWithAction(url)});
        result.append(address);
    }
    // "gh qt quick" searches with the quick link "gh".
    for (const core::PaletteStore::Entry& link : m_store.links()) {
        if (webOn && !core::linkFields(link.value).isEmpty() &&
            text.startsWith(link.name + u' ', Qt::CaseInsensitive)) {
            result.append(linkSearch(link, text.sliced(link.name.size() + 1).trimmed()));
        }
    }
    if (on(u"everyday"_s)) {
        result += m_reminders.answers(text) + jotRows(text);
    }
    if (webOn) {
        result += m_currency.answers(text) + m_lookup.answers(text);
    }
    if (on(u"ai"_s) && text.startsWith(u"ask ", Qt::CaseInsensitive)) {
        result += askRows(text.sliced(4));
    }
    if (!on(u"calculator"_s)) {
        return result;
    }
    QList<core::Answer> found = core::answersTo(text, QDateTime::currentDateTime());
    if (found.isEmpty() && text.startsWith(u'=')) {
        text = text.sliced(1).trimmed();
        if (const auto value = core::calculate(text)) {
            found.append({.text = core::formatGrouped(*value),
                          .detail = text,
                          .copy = core::formatNumber(*value)});
        }
    }
    for (const core::Answer& answer : std::as_const(found)) {
        PaletteItem entry = item({}, answer.text, u"icon:calculator"_s, {});
        entry.text = answer.copy;
        entry.actions = {{.title = tr("Copy the answer"),
                          .icon = u"clipboard"_s,
                          .run =
                              [this, answer] {
                                  launch::copy(answer.copy);
                                  if (answer.keep) {
                                      keepCalculation(answer.detail + u" = "_s + answer.text);
                                  }
                                  return QString();
                              }},
                         {.title = tr("Show in large letters"),
                          .icon = u"fullscreen"_s,
                          .run =
                              [this, answer] {
                                  emit m_model.presented(preview::largeText(answer.copy));
                                  return QString();
                              },
                          .after = After::Stay}};
        entry.subtitle = answer.detail;
        if (const QColor color(answer.copy); answer.copy.startsWith(u'#') && color.isValid()) {
            entry.icon = u"color:"_s + answer.copy;
        }
        result.append(entry);
    }
    return result;
}

void Launcher::keepCalculation(const QString& line) {
    m_calculations.removeAll(line);
    m_calculations.prepend(line);
    m_calculations = m_calculations.first(std::min(m_calculations.size(), kMaxCalculations));
}

QList<PaletteItem> Launcher::files(const QString& query) {
    QList<PaletteItem> result;
    const QList<FileHit> hits = m_fileIndex.search(query);
    for (const FileHit& hit : hits) {
        result.append(sources::file(hit.path, hit.folder));
    }
    return withApps(result);
}

PaletteAction Launcher::openWithAction(const QUrl& url) {
    return {.title = tr("Open with..."),
            .icon = u"grid"_s,
            .run =
                [this, url] {
                    m_model.pushPage(
                        {.title = tr("Open with"),
                         .placeholder = tr("Search apps"),
                         .items = [url](const QString&) { return sources::openWith(url); }});
                    return QString();
                },
            .after = After::Stay};
}

QList<PaletteItem> Launcher::withApps(QList<PaletteItem> items) {
    for (PaletteItem& file : items) {
        // After "Open" and "Show in the folder".
        constexpr qsizetype kAt = 2;
        if (!file.file.isEmpty() && file.actions.size() >= kAt) {
            file.actions.insert(kAt, openWithAction(QUrl::fromLocalFile(file.file)));
            file.actions.insert(kAt, {.title = tr("File tools..."),
                                      .icon = u"sliders"_s,
                                      .run =
                                          [this, path = file.file] {
                                              m_model.pushPage(fileToolsPage({path}));
                                              return QString();
                                          },
                                      .after = After::Stay});
        }
    }
    return items;
}

QList<PaletteItem> Launcher::siteSearch(const QString& typed) {
    const QString key = typed.section(u' ', 0, 0).toLower();
    const QString query = typed.section(u' ', 1).trimmed();
    QList<PaletteItem> result;
    QList<web::Site> all = web::ownSites(m_store); // First, to come before one of the same name.
    all += web::sites();
    for (const web::Site& site : std::as_const(all)) {
        const bool named = query.isEmpty() && site.name.contains(key, Qt::CaseInsensitive);
        const bool typedSoFar = query.isEmpty() && site.key.startsWith(key);
        if (site.key != key && !typedSoFar && !named) {
            continue;
        }
        PaletteAction action{.title = tr("Choose"),
                             .icon = u"check"_s,
                             .run =
                                 [this, site] {
                                     m_palette.search(u'!' + site.key + u' ');
                                     return QString();
                                 },
                             .after = After::Stay};
        if (!query.isEmpty()) {
            action = {.title = tr("Search"), .icon = u"search"_s, .run = [site, query] {
                          return web::searchSite(site, query);
                      }};
        }
        PaletteItem row =
            item({}, query.isEmpty() ? site.name : tr("%1: “%2”").arg(site.name, query),
                 u"icon:search"_s, {action});
        row.kind = u'!' + site.key;
        result.append(row);
    }
    return result;
}

PaletteItem Launcher::linkSearch(const core::PaletteStore::Entry& link, const QString& query) {
    const QUrl url = web::filledIn(link.value, query);
    PaletteItem result =
        item({}, tr("%1: “%2”").arg(link.name, query), u"icon:link"_s,
             {{.title = tr("Open"), .icon = u"play"_s, .run = [url] { return launch::open(url); }},
              {.title = tr("Delete the quick link"),
               .icon = u"trash"_s,
               .run =
                   [this, name = link.name] {
                       m_store.removeLink(name);
                       m_model.refresh();
                       return QString();
                   },
               .after = After::Confirm}});
    result.kind = tr("Quick link");
    return result;
}

QList<PaletteItem> Launcher::otherUses(const QString& query) {
    QList<PaletteItem> result;
    if (on(u"ai"_s) && !query.startsWith(u"ask ", Qt::CaseInsensitive)) {
        result += askRows(query);
    }
    if (!on(u"web"_s)) {
        return result;
    }
    result = web::searchItems(query) + result;
    for (const core::PaletteStore::Entry& link : m_store.links()) {
        if (!core::linkFields(link.value).isEmpty()) {
            result.append(linkSearch(link, query.trimmed()));
        }
    }
    return result;
}

} // namespace daylayer::app
