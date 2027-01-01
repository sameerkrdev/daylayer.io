// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher.h"

#include "core/answers/answers.h"
#include "core/answers/calculator.h"
#include "core/files/file_search.h"
#include "core/palette/fuzzy.h"
#include "core/palette/quick_link.h"
#include "launch.h"
#include "network_proxy.h"
#include "palette.h"
#include "palette_model.h"
#include "platform/linux/portal.h"
#include "preferences.h"
#include "preview.h"
#include "saved_pictures.h"
#include "sources.h"
#include "text_page.h"
#include "web.h"

#include <QClipboard>
#include <QColor>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QMetaMethod>
#include <QMetaProperty>
#include <QMimeData>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>

#include <algorithm>
#include <array>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {

using sources::item;
using After = PaletteAction::After;

constexpr auto kReloadDelay = 2s;
constexpr auto kWidgetTick = 10s;
constexpr auto kMaxAge = 5min; // Of what no watcher covers: bookmarks, SSH hosts.
constexpr qsizetype kMaxFilesInResults = 6;

bool on(const QString& extension) {
    return preferences::extensionOn(extension);
}

// The items, or none when their extension is off.
QList<PaletteItem> ifOn(const QString& extension, const QList<PaletteItem>& items) {
    return on(extension) ? items : QList<PaletteItem>();
}

// An answer to calculate on with. "1,234" would be read as 1234, so a decimal comma becomes a
// point, which is read the same everywhere.
QString forTyping(const QString& answer) {
    static const QRegularExpression number(u"^-?[0-9]+,[0-9]+$"_s);
    return number.match(answer).hasMatch() ? QString(answer).replace(u',', u'.') : answer;
}

// Which extensions are on, to notice a change.
QString extensionState() {
    QString state;
    for (const QString& id :
         {u"apps"_s,        u"systemSettings"_s, u"systemCommands"_s, u"terminal"_s,
          u"web"_s,         u"windows"_s,        u"clipboard"_s,      u"everyday"_s,
          u"emoji"_s,       u"focus"_s,          u"docker"_s,         u"notes"_s,
          u"ai"_s,          u"extensions"_s,     u"look"_s,           u"desktops"_s,
          u"gestures"_s,    u"developer"_s,      u"mouse"_s,          u"awake"_s,
          u"colorPicker"_s, u"translate"_s,      u"snippets"_s,       u"links"_s}) {
        state += on(id) ? u'1' : u'0';
    }
    state += preferences::appsAlsoIn() + preferences::scriptsAlsoIn();
    // Whether these ask first is part of the commands.
    state += preferences::quitAsks() ? u'1' : u'0';
    state += preferences::trashAsks() ? u'1' : u'0';
    return state;
}

} // namespace

Launcher::Launcher(Palette& palette, core::PaletteStore& store)
    : m_palette(palette), m_model(palette.model()), m_store(store),
      m_content({u"localsearch"_s, u"search"_s, u"--files"_s, u"--limit=40"_s, u"--"_s}),
      m_packages({u"apt-cache"_s, u"search"_s, u"--names-only"_s, u"--"_s}), m_reminders(store),
      m_ai(palette.engine()), m_picker(m_history, m_companion, store, [this] { m_palette.hide(); }),
      m_notes(palette.engine(), m_companion),
      m_tools{.companion = &m_companion,
              .model = &m_model,
              .store = &store,
              .ask = [this](const QString& title, const QString& prompt, const auto& next,
                            const auto& suggestions) { ask(title, prompt, next, suggestions); },
              .pageCommand =
                  [this](const QString& id, const QString& icon, const QStringList& keywords,
                         const PalettePage& page) { return pageCommand(id, icon, keywords, page); },
              .setPreference = [this](const QString& name,
                                      const QVariant& value) { setPreference(name, value); },
              .hide = [this] { m_palette.hide(); }},
      m_windowTools(m_tools), m_tiling(palette.engine(), m_tools, m_windowTools),
      m_desktopParts(palette.engine(), m_companion), m_focus(m_tools), m_frontWatch(m_companion),
      m_form(palette.engine(), store), m_translate(palette.engine(), m_companion),
      m_look(palette.engine(), m_companion),
      m_preferences(palette.engine().singletonInstance<QObject*>("Daylayer", "Preferences")),
      m_installed(palette), m_monitor(palette.engine(), m_companion),
      m_desktop({.engine = &palette.engine(),
                 .companion = &m_companion,
                 .notes = &m_notes,
                 .calendar = &m_calendar,
                 .lookup = &m_lookup,
                 .focus = &m_focus,
                 .history = &m_history,
                 .extensions = &m_installed,
                 .monitor = &m_monitor,
                 .player = [this](const auto& found) { findPlayer(found); },
                 .openPage =
                     [this](const QString& id, const QString& token) {
                         m_palette.show(token);
                         m_model.runById(id);
                     }}) {

    connect(&m_fileIndex, &FileIndex::found, &m_model, &PaletteModel::refresh);
    connect(&m_fileIndex, &FileIndex::found, this, &Launcher::foundMore);
    connect(&m_calendar, &Calendar::changed, this, &Launcher::foundMore);
    connect(&m_content, &ProgramSearch::found, &m_model, &PaletteModel::refresh);
    connect(&m_packages, &ProgramSearch::found, &m_model, &PaletteModel::refresh);
    connect(&m_lookup, &Lookup::changed, &m_model, &PaletteModel::refresh);
    connect(&m_lookup, &Lookup::queryWanted, &m_palette, &Palette::search);
    connect(&m_lookup, &Lookup::windowWanted, &m_translate,
            [this](const QString& text, const QString& from, const QString& to) {
                m_translate.open(text, from, to, true);
            });
    connect(&m_currency, &Currency::queryWanted, &m_palette, &Palette::search);
    m_ai.tools()->setSources({.store = &store,
                              .history = &m_history,
                              .notes = &m_notes,
                              .calendar = &m_calendar,
                              .reminders = &m_reminders,
                              .companion = &m_companion,
                              .focus = &m_focus,
                              .dictations = &m_dictations,
                              .look = [this](const QString& what, const ToolSources::Seen& done) {
                                  m_ai.look(what, done);
                              }});
    connect(m_ai.tools(), &AiTools::changed, this, &Launcher::loadAi); // "Ask <server>".
    connect(&m_notes, &Notes::reminderWanted, this,
            [this](const QString& text, const QDateTime& when) {
                m_store.addReminder({.name = text, .value = when.toString(Qt::ISODate)});
                m_reminders.check();
            });
    connect(&m_ai, &Ai::typeWanted, this, &Launcher::typeAnswer);
    connect(&m_ai, &Ai::changed, this, &Launcher::loadAi);
    setUpAttachments();
    connectClipboard();
    connectSnippets();
    if (m_preferences != nullptr) {
        connect(m_preferences, SIGNAL(networkProxyChanged()), this, SLOT(changeProxy()));
    }
    connectCompanion();
    connectPicker();
    connectTools();
    connectBrowser();
    connectExtensions();
    connect(&m_currency, &Currency::changed, &m_model, &PaletteModel::refresh);
    connect(&m_reminders, &Reminders::changed, &m_model, &PaletteModel::refresh);
    connect(&m_lookup, &Lookup::changed, &m_model, &PaletteModel::refreshWidgets);
    connect(&m_reminders, &Reminders::changed, &m_model, &PaletteModel::refreshWidgets);
    connect(&m_calendar, &Calendar::changed, &m_model, &PaletteModel::refresh);
    connect(&m_calendar, &Calendar::changed, &m_model, &PaletteModel::refreshWidgets);
    m_model.setWidgets([this] { return widgets(); });
    m_widgetTick.setInterval(kWidgetTick);
    connect(&m_widgetTick, &QTimer::timeout, this, &Launcher::updateWidgets);
    connect(&m_model, &PaletteModel::groupsChanged, this, &Launcher::loadTogether);
    connect(&m_awakeEnd, &QTimer::timeout, this, &Launcher::letSleep);
    m_awakeEnd.setSingleShot(true);
    m_reload.setSingleShot(true);
    m_reload.setInterval(kReloadDelay);
    connect(&m_reload, &QTimer::timeout, this, &Launcher::loadGroups);
    connect(&m_translate, &TranslateWindow::pairsChanged, &m_reload, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_reload,
            qOverload<>(&QTimer::start));
    connect(&palette, &Palette::aboutToShow, this, [this] {
        m_companion.refresh();
        m_calendar.refreshIfOld();
        m_model.refreshWidgets();
        readPlayer();
        if (on(u"widgets"_s)) {
            m_widgetTick.start();
        }
        m_canPaste = false;
        m_companion.canType([this](bool can) { m_canPaste = can; });
        // It may open where it was closed a moment ago.
        for (const QString& page : {u"clipboard"_s, u"emoji"_s, u"snippets"_s}) {
            if (m_model.hasPage(page)) {
                m_picker.begin();
            }
        }
        m_browserHistory.clear();
        watchSnippets();
        m_vault.check();
        m_ai.readDefault();
        Companion::watchClipboard(preferences::paletteClipboard());
        extras::countOpened();
        if (preferences::paletteBookmarks() != m_withBookmarks ||
            extensionState() != m_extensions) {
            loadGroups();
            loadWindowCommands();
        } else if (m_loaded.isValid() && m_loaded.durationElapsed() > kMaxAge) {
            m_reload.start();
        }
    });
    connect(&palette, &Palette::aboutToShow, this, [this] {
        m_scriptLines.setActive(true);
        readRecentFiles();
    });
    connect(&palette, &Palette::hidden, this, [this] {
        m_scriptLines.setActive(false);
        m_picker.closed();
    });
    // The state of a "Toggle ..." is read when its row first shows, once each time it opens.
    connect(&palette, &Palette::aboutToShow, this, [this] { m_statesRead.clear(); });
    connect(&m_model, &PaletteModel::modelReset, this, [this] {
        for (const QString& id : m_model.shownIds()) {
            if (id.startsWith(u"system.") && !m_statesRead.contains(id)) {
                m_statesRead.insert(id);
                sources::readState(
                    id, this, [this, id](const QString& state) { m_model.setSubtitle(id, state); });
            }
        }
    });
    connect(&m_scriptLines, &ScriptLines::changed, this, &Launcher::loadScripts);
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &Launcher::rememberClip);
    // The selection arrives only after the palette has the keyboard.
    connect(QGuiApplication::clipboard(), &QClipboard::changed, this, [this] {
        if (m_model.onPage() &&
            (m_model.pageTitle() == textPageTitle() || m_model.pageTitle() == m_aiPage)) {
            m_model.refresh();
        }
    });
    useProxySetting();
    setUpLocalTools();
    useDesktopIcons();
    QIcon::setFallbackSearchPaths(QIcon::fallbackSearchPaths() << u"/usr/share/pixmaps"_s);
    addSources();
    QTimer::singleShot(0, this, &Launcher::loadGroups); // After the app has started.
    QTimer::singleShot(0, &m_calendar, &Calendar::refresh);
    auto* tidy = new QTimer(this);
    connect(tidy, &QTimer::timeout, this, [] { saved_pictures::tidy(); });
    tidy->start(6h);
    QTimer::singleShot(5min, this, [] { saved_pictures::tidy(); }); // After the login's rush.
}

void Launcher::connectClipboard() {
    connect(&m_vault, &ClipboardVault::opened, &m_picker, &Picker::refresh);
    QTimer::singleShot(0, &m_vault, &ClipboardVault::check);
    connect(&m_companion, &Companion::copied, this,
            [this](const QString& text, const QString& app, const QString& appId,
                   const QString& html, const QString& rtf) {
                if (!m_picker.isOwn(text.toUtf8()) &&
                    !appIgnored(app, appId, preferences::clipboardIgnoredApps())) {
                    m_history.addText(text, app, html, rtf);
                    m_picker.refresh();
                }
            });
    connect(&m_companion, &Companion::copiedFiles, this,
            [this](const QStringList& paths, const QString& app, const QString& appId) {
                if (!m_picker.isOwn(paths.join(u'\n').toUtf8()) &&
                    !appIgnored(app, appId, preferences::clipboardIgnoredApps())) {
                    m_history.addFiles(paths, app);
                    m_picker.refresh();
                }
            });
    connect(&m_companion, &Companion::copiedImage, this,
            [this](const QByteArray& png, const QString& app, const QString& appId) {
                if (!m_picker.isOwn(png) &&
                    !appIgnored(app, appId, preferences::clipboardIgnoredApps())) {
                    m_history.addImage(png, app);
                    m_picker.refresh();
                }
            });
}

void Launcher::connectCompanion() {
    connect(&m_companion, &Companion::windowsChanged, this, [this] {
        QSet<QString> ids;
        for (const QString& app : m_companion.openApps()) {
            ids.insert(u"app:"_s + app);
        }
        m_model.setRunning(ids);
    });
    connect(&m_companion, &Companion::typeFailed, this, [this] {
        launch::notify(
            tr("Not typed"),
            m_typingAnswer
                ? tr("The app did not take the text. It is copied: paste it with Ctrl+V.")
                : tr("The app did not take the text. Do it again, and copy it this time."));
    });
    connect(&m_companion, &Companion::windowsChanged, this, [this] {
        m_model.setGroup(tr("Windows"), ifOn(u"windows"_s, m_companion.windows()),
                         PaletteModel::Home::SearchOnly);
        loadWindowCommands();
        if (m_model.onPage()) {
            m_model.refresh();
        }
    });
}

void Launcher::connectPicker() {
    connect(&m_form, &EntryForm::saved, this, [this](bool link) {
        if (link) {
            loadLinks();
        } else {
            m_picker.refresh();
        }
    });
    connect(&m_browserHistory, &BrowserHistory::loaded, &m_model, &PaletteModel::refresh);
    connect(&m_picker, &Picker::clipsChanged, this, [this] {
        if (m_palette.isVisible() &&
            (m_model.hasPage(u"clipboard"_s) || m_model.hasPage(u"snippets"_s))) {
            m_model.refresh();
        }
    });
    connect(&m_picker, &Picker::argumentsWanted, this, [this](const QString& keyword) {
        m_palette.show({});
        openListPage(u"snippets"_s);
        m_palette.fillIn(keyword);
    });
}

void Launcher::connectSnippets() {
    connect(&m_companion, &Companion::keywordTyped, &m_picker, &Picker::expand);
    connect(&m_picker, &Picker::clipsChanged, this, &Launcher::watchSnippets);
    if (m_preferences != nullptr) {
        // A list of keywords, not a hook: see ADR 0023.
        connect(m_preferences, SIGNAL(snippetExpandChanged()), this, SLOT(watchSnippets()));
        connect(m_preferences, SIGNAL(snippetInWordsChanged()), this, SLOT(watchSnippets()));
        connect(m_preferences, SIGNAL(snippetIgnoredAppsChanged()), this, SLOT(watchSnippets()));
    }
    auto* companionWatcher =
        new QDBusServiceWatcher(Companion::busName(), QDBusConnection::sessionBus(),
                                QDBusServiceWatcher::WatchForRegistration, this);
    connect(companionWatcher, &QDBusServiceWatcher::serviceRegistered, this, [this] {
        m_watched.reset(); // It starts without any.
        watchSnippets();
        // After a login or the lock screen.
        Companion::watchClipboard(preferences::paletteClipboard());
        m_companion.refresh(); // Lists the window commands.
    });
}

// The switch of a feature is on several pages, and a backup brings all of them.
void Launcher::watchSwitches(DesktopExtras& settings) {
    if (m_preferences == nullptr) {
        return;
    }
    const QMetaObject* known = m_preferences->metaObject();
    const QMetaObject* target = settings.metaObject();
    const QMetaMethod changed = target->method(target->indexOfMethod("changed()"));
    for (int i = 0; i < known->propertyCount(); ++i) {
        const QMetaProperty property = known->property(i);
        const QByteArray name = property.name();
        if (property.hasNotifySignal() &&
            (name.endsWith("Enabled") || name == "clipboardKeep" || name == "notesFolder")) {
            connect(m_preferences, property.notifySignal(), &settings, changed);
        }
    }
}

void Launcher::connectTools() {
    connect(&m_windowTools, &WindowTools::changed, this, &Launcher::loadWindowCommands);
    connect(&m_look, &Customiser::settingsWanted, this, &Launcher::settingsWanted);
    connect(&m_tiling, &Tiling::settingsWanted, this, &Launcher::settingsWanted);
    connect(&m_model, &PaletteModel::used, this, &extras::countUsed);
    connect(&m_focus, &FocusTime::finished, this, &extras::countFocus);
    auto* settings =
        m_palette.engine().singletonInstance<DesktopExtras*>("Daylayer", "DesktopExtras");
    if (settings != nullptr) {
        watchSwitches(*settings);
        connect(settings, &DesktopExtras::settingsChanged, this, [this] {
            m_frontWatch.update();
            m_darkSchedule.update();
            Companion::watchClipboard(preferences::paletteClipboard());
            if (preferences::paletteClipboard()) {
                m_vault.check();
            }
            m_notes.useFolder();
            // What still runs could not be ended any more: its commands are gone.
            if (m_focus.isOn() && !on(u"focus"_s)) {
                m_focus.finish(true);
            }
            if (m_awake && !on(u"awake"_s) && !on(u"everyday"_s)) {
                letSleep();
            }
            // The page of a feature that was just turned on lists its commands.
            if (extensionState() != m_extensions) {
                loadGroups();
                loadWindowCommands();
            }
        });
    }
}

void Launcher::connectExtensions() {
    connect(&m_installed, &Extensions::changed, this, &Launcher::loadExtensions);
    connect(&m_installed, &Extensions::cardsChanged, &m_model, &PaletteModel::refreshWidgets);
    connect(&m_palette, &Palette::aboutToShow, this, [this] {
        if (on(u"extensions"_s) && on(u"widgets"_s)) {
            m_installed.refreshCards(preferences::widgets().split(u' ', Qt::SkipEmptyParts));
        }
    });
}

void Launcher::loadExtensions() {
    m_model.setGroup(tr("Extensions"), ifOn(u"extensions"_s, m_installed.commands()),
                     PaletteModel::Home::SearchOnly);
}

void Launcher::loadWindowCommands() {
    QList<PaletteItem> commands;
    if (Companion::isRunning()) {
        commands = m_windowTools.commands(m_companion.commands(
                       [this](const QString& title, const QString& prompt, const auto& next) {
                           ask(title, prompt, next);
                       })) +
                   m_tiling.commands();
        commands.removeIf([](const PaletteItem& command) {
            return !on(u"windows"_s) &&
                   std::ranges::none_of(std::array{u"desktops"_s, u"gestures"_s},
                                        [&command](const QString& id) {
                                            return on(id) && belongsTo(command.id, id);
                                        });
        });
    }
    m_model.setGroup(tr("Window"), commands, PaletteModel::Home::SearchOnly);
}

// Features that are off, by what their name says, or the one with this id.
QList<PaletteItem> Launcher::offRows(const QString& query, const QString& only) {
    if (m_features.isEmpty()) {
        if (const auto* catalog =
                m_palette.engine().singletonInstance<QObject*>("Daylayer", "ExtensionCatalog")) {
            m_features = catalog->property("all").value<QJSValue>().toVariant().toList();
        }
    }
    QList<PaletteItem> rows;
    for (const QVariant& one : std::as_const(m_features)) {
        const QVariantMap feature = one.toMap();
        const QString id = feature.value(u"id"_s).toString();
        const QString name = feature.value(u"name"_s).toString();
        const QByteArray setting = feature.value(u"setting"_s).toString().toLatin1();
        if (m_preferences == nullptr || m_preferences->property(setting.constData()).toBool() ||
            (only.isEmpty() ? !core::startsWords(query, name) : id != only)) {
            continue;
        }
        PaletteItem row =
            item({}, tr("%1 is off").arg(name), u"icon:"_s + feature.value(u"icon"_s).toString(),
                 {{.title = tr("Turn it on"),
                   .icon = u"check"_s,
                   .run =
                       [this, setting, name] {
                           m_preferences->setProperty(setting.constData(), true);
                           QTimer::singleShot(0, &m_model, &PaletteModel::refresh);
                           return tr("%1 is on").arg(name);
                       },
                   .after = After::Stay},
                  {.title = tr("Open its settings"), .icon = u"sliders"_s, .run = [this, id] {
                       emit settingsWanted(id);
                       return QString();
                   }}});
        row.subtitle = feature.value(u"description"_s).toString();
        rows << row;
    }
    return rows;
}

void Launcher::addSources() {
    using Place = PaletteModel::Place;
    // A sign at the start asks one feature alone, or offers to turn it on.
    const auto sign = [this](const QString& prefix, const QString& heading, const QString& feature,
                             const PaletteModel::Source& rows) {
        m_model.addPrefix(prefix, heading, [this, feature, rows](const QString& rest) {
            return on(feature) ? rows(rest) : offRows({}, feature);
        });
    };
    sign(u">"_s, tr("Run a command"), u"terminal"_s,
         [this](const QString& rest) { return terminalRows(rest); });
    sign(u":"_s, tr("Emoji"), u"emoji"_s, [this](const QString& rest) { return emojiRows(rest); });
    sign(u"@"_s, tr("Ask AI"), u"ai"_s, [this](const QString& rest) { return mentionRows(rest); });
    sign(u"??"_s, tr("Web"), u"web"_s, [](const QString& rest) { return web::searchItems(rest); });
    sign(u"!"_s, tr("Search a site"), u"web"_s,
         [this](const QString& rest) { return siteSearch(rest); });
    sign(u"/"_s, tr("Files"), u"files"_s,
         [this](const QString& rest) { return browseRows(u'/' + rest); });
    sign(u"~/"_s, tr("Files"), u"files"_s,
         [this](const QString& rest) { return browseRows(u"~/"_s + rest); });
    // After "??".
    m_model.addPrefix(u"?"_s, tr("What can I type?"), [this](const QString& rest) {
        QList<PaletteItem> rows = helpRows();
        rows.removeIf([&rest](const PaletteItem& row) {
            return !(row.title + u' ' + row.subtitle).contains(rest.trimmed(), Qt::CaseInsensitive);
        });
        return rows;
    });
    m_model.addSource(tr("Next event"), Place::Home, [this](const QString&) { return soonRows(); });
    m_model.addSource(tr("Recent files"), Place::Recent,
                      [this](const QString&) { return m_recentFiles; });
    m_model.addSource(tr("Answer"), Place::BeforeResults,
                      [this](const QString& query) { return answers(query); });
    m_model.addSource(tr("Turned off"), Place::AfterResults,
                      [this](const QString& query) { return offRows(query); });
    // Files that start with what was typed come before weak matches, the others at the end. The
    // first source is asked right before the second.
    m_model.addSource(tr("Files"), Place::BeforeWeak, [this](const QString& query) {
        m_filesFound = on(u"files"_s) && preferences::paletteFiles()
                           ? files(query, core::FileType::All).mid(0, kMaxFilesInResults)
                           : QList<PaletteItem>();
        const QString typed = query.trimmed();
        constexpr qsizetype kLeast = 3;
        const auto others = std::ranges::stable_partition(m_filesFound, [&](const auto& row) {
            return typed.size() >= kLeast && row.title.startsWith(typed, Qt::CaseInsensitive);
        });
        const qsizetype count = std::distance(m_filesFound.begin(), others.begin());
        const QList<PaletteItem> first = m_filesFound.first(count);
        m_filesFound.remove(0, count);
        return first;
    });
    m_model.addSource(tr("Files"), Place::AfterResults,
                      [this](const QString&) { return std::exchange(m_filesFound, {}); });
    m_model.addSource(tr("Use “%1” with…"), Place::AfterResults,
                      [this](const QString& query) { return otherUses(query); });
}

// The files opened last, for the empty palette (CMD-135). The desktop's list is read again only
// when it has changed: the palette must open at once.
void Launcher::readRecentFiles() {
    if (!on(u"files"_s) || !preferences::paletteRecentFiles()) {
        m_recentFiles.clear();
        m_recentRead = {};
        return;
    }
    const QDateTime changed = QFileInfo(sources::recentFilesList()).lastModified();
    if (changed.isValid() && changed == m_recentRead) {
        return;
    }
    m_recentRead = changed;
    constexpr qsizetype kShown = 3;
    QList<PaletteItem> files = sources::recentFiles();
    files.removeIf([](const PaletteItem& row) { return row.file.isEmpty(); });
    m_recentFiles = withApps(files.first(std::min(files.size(), kShown)));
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
}

void Launcher::loadGroups() {
    using Home = PaletteModel::Home;
    sources::Apps installed = sources::installedApps();
    addAppActions(installed.apps);
    m_frontWatch.update(); // It works with the installed apps.
    m_companion.refresh();
    Companion::watchClipboard(preferences::paletteClipboard());
    m_extensions = extensionState();
    m_model.setGroup(tr("Apps"), ifOn(u"apps"_s, installed.apps), Home::Listed);
    m_model.setGroup(tr("Settings"), ifOn(u"systemSettings"_s, installed.settings),
                     Home::SearchOnly);
    m_model.setGroup(
        tr("System"),
        ifOn(u"systemCommands"_s, sources::systemCommands() + extras::commands(m_tools)),
        Home::SearchOnly);
    m_model.setGroup(tr("Focus time"), ifOn(u"focus"_s, m_focus.commands()), Home::SearchOnly);
    loadScripts();
    m_model.setGroup(tr("SSH"), ifOn(u"terminal"_s, sources::sshHosts()), Home::SearchOnly);
    m_withBookmarks = preferences::paletteBookmarks();
    const QList<PaletteItem> bookmarks =
        m_withBookmarks && on(u"web"_s) ? sources::bookmarks() : QList<PaletteItem>();
    m_model.setGroup(tr("Bookmarks"), bookmarks, Home::SearchOnly);
    QHash<QString, QString> titles;
    for (const PaletteItem& bookmark : bookmarks) {
        titles.insert(bookmark.text, bookmark.title);
    }
    m_picker.setPageTitles(titles);
    loadLinks();
    loadTogether();
    loadAi();
    loadExtensions();
    m_loaded.start();
    QStringList folders = sources::appFolders();
    folders << sources::scriptFolders();
    for (const QString& folder : std::as_const(folders)) {
        if (QDir(folder).exists() && !m_watcher.directories().contains(folder)) {
            m_watcher.addPath(folder);
        }
    }
}

void Launcher::readAgain() {
    m_picker.readAgain();
    m_reminders.check();
    loadGroups();
}

void Launcher::loadScripts() {
    const sources::ScriptHost host{
        .ask = [this](const QString& title, const QString& prompt,
                      const sources::ScriptHost::Next& next,
                      const sources::ScriptHost::Choices& choices,
                      bool secret) { ask(title, prompt, next, choices, secret); },
        .show = [this](const QString& title, const QString& text) { showText(title, text); },
        .tell =
            [this](const QString& text) {
                if (m_palette.isVisible()) {
                    m_palette.setStatus(text);
                } else {
                    launch::notify(tr("The script is done"), text);
                }
            },
        .line = [this](const sources::InlineScript& script) { return m_scriptLines.line(script); },
        .runInline = [this](const sources::InlineScript& script) { m_scriptLines.run(script); },
        .context = this};
    QList<PaletteItem> scripts = ifOn(u"terminal"_s, sources::scripts(host));
    m_scripts.clear();
    for (PaletteItem& script : scripts) {
        if (!script.runWith) {
            continue;
        }
        const bool used = m_store.fallbacks().contains(script.id);
        script.actions.append(
            {.title = used ? tr("Stop using it for any typed text") : tr("Use for any typed text"),
             .icon = used ? u"close"_s : u"search"_s,
             .run =
                 [this, id = script.id, used] {
                     m_store.setFallback(id, !used);
                     // Not now: this runs from one of the rows that it replaces.
                     QMetaObject::invokeMethod(this, &Launcher::loadScripts, Qt::QueuedConnection);
                     return used ? QString() : tr("It comes after the results now.");
                 },
             .after = After::Stay});
        m_scripts.append(script);
    }
    m_model.setGroup(tr("Scripts"), scripts, PaletteModel::Home::SearchOnly);
}

void Launcher::loadLinks() {
    QList<PaletteItem> links;
    for (const core::PaletteStore::Entry& link : m_store.links()) {
        if (!link.hidden) {
            links.append(linkItem(link));
        }
    }
    m_model.setGroup(tr("Quick links"), ifOn(u"links"_s, links), PaletteModel::Home::SearchOnly);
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
                   .after = After::Delete}});
        group.subtitle = tr("Starts %1 together").arg(it.value().size());
        group.kind = tr("Group");
        groups.append(group);
    }
    m_model.setGroup(tr("Groups"), groups, PaletteModel::Home::SearchOnly);
}

// What can be done with an answer, here and in the history.
QList<PaletteAction> Launcher::calculationActions(const Calculation& entry) {
    const PaletteAction copy = sources::copyAction(tr("Copy the answer"), entry.copy);
    QList<PaletteAction> actions{copy};
    if (m_canPaste) {
        actions.append(pasteAction(entry.copy));
    }
    PaletteAction both = sources::copyAction(tr("Copy the question and answer"),
                                             entry.question + u" = "_s + entry.answer);
    both.copies = false;
    both.keys = u"Ctrl+Alt+Shift+C"_s;
    actions.append(both);
    actions.append({.title = tr("Put the answer in the search bar"),
                    .icon = u"search"_s,
                    .run =
                        [this, typed = forTyping(entry.copy)] {
                            m_palette.search(typed);
                            return QString();
                        },
                    .after = After::Stay,
                    .keys = u"Ctrl+Shift+Return"_s});
    return actions;
}

// An answer of the calculator to `question`, with what can be done with it.
PaletteItem Launcher::answerItem(const core::Answer& answer, const QString& question) {
    PaletteItem entry = item({}, answer.text, u"icon:calculator"_s, {});
    entry.text = answer.copy;
    const Calculation kept{.question = question,
                           .answer = answer.text,
                           .copy = answer.copy,
                           .when = QDateTime::currentDateTime()};
    entry.actions = calculationActions(kept);
    if (answer.keep) {
        for (PaletteAction& action : entry.actions) {
            if (action.after != After::Stay) { // Those that take it.
                action.run = [this, kept, run = action.run] {
                    m_calculations.keep(kept);
                    return run();
                };
            }
        }
        entry.actions.append({.title = tr("Pin in the calculator history"),
                              .icon = u"star"_s,
                              .run =
                                  [this, kept] {
                                      m_calculations.setPinned(kept, true);
                                      return tr("Pinned in the calculator history.");
                                  },
                              .after = After::Stay,
                              .keys = u"Ctrl+."_s});
    }
    entry.actions.append({.title = tr("Show the calculator history"),
                          .icon = u"calculator"_s,
                          .run =
                              [this] {
                                  m_model.runById(u"page.calculations"_s);
                                  return QString();
                              },
                          .after = After::Stay,
                          .keys = u"Ctrl+Shift+H"_s});
    if (answer.text != answer.copy) {
        entry.actions.append(sources::copyAction(tr("Copy as shown"), answer.text));
    }
    if (!answer.swap.isEmpty()) {
        entry.actions.append({.title = tr("Swap the units"),
                              .icon = u"redo"_s,
                              .run =
                                  [this, swap = answer.swap] {
                                      m_palette.search(swap);
                                      return QString();
                                  },
                              .after = After::Stay});
    }
    entry.actions.append({.title = tr("Show in large letters"),
                          .icon = u"fullscreen"_s,
                          .run =
                              [this, answer] {
                                  emit m_model.presented(preview::largeText(answer.copy));
                                  return QString();
                              },
                          .after = After::Stay});
    entry.subtitle = answer.detail;
    entry.asked = question;
    if (const QColor color(answer.copy); answer.copy.startsWith(u'#') && color.isValid()) {
        constexpr qsizetype kWithAlpha = 9; // CSS #RRGGBBAA; Qt reads #AARRGGBB.
        entry.icon = u"color:"_s + (answer.copy.size() == kWithAlpha
                                        ? u'#' + answer.copy.right(2) + answer.copy.mid(1, 6)
                                        : answer.copy);
    }
    return entry;
}

QList<PaletteItem> Launcher::moneyRows(const QString& text) {
    QList<PaletteItem> money = m_currency.answers(text);
    for (PaletteItem& row : money) {
        // Not the row that offers to get the rates.
        if (row.icon != u"icon:calculator") {
            continue;
        }
        row.asked = text;
        const Calculation kept{.question = text,
                               .answer = row.title,
                               .copy = core::ungrouped(row.title.section(u' ', 0, 0), false),
                               .when = QDateTime::currentDateTime()};
        QList<PaletteAction> actions = calculationActions(kept);
        for (PaletteAction& action : actions) {
            if (action.after != After::Stay) {
                action.run = [this, kept, run = action.run] {
                    m_calculations.keep(kept);
                    return run();
                };
            }
        }
        row.actions = actions + row.actions.sliced(1); // Its first one copies, too.
    }
    return money;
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
        result += m_reminders.answers(text);
    }
    if (on(u"everyday"_s) || on(u"notes"_s)) {
        result += jotRows(text);
    }
    if (webOn) {
        result += moneyRows(text) + m_lookup.answers(text);
    }
    if (on(u"translate"_s)) {
        result += m_lookup.translation(text);
    }
    if (on(u"ai"_s) && text.startsWith(u"ask ", Qt::CaseInsensitive)) {
        result += askRows(text.sliced(4));
    }
    if (!on(u"calculator"_s)) {
        return result;
    }
    const core::AnswerSettings settings = answerSettings();
    QList<core::Answer> found = core::answersTo(text, QDateTime::currentDateTime(), settings);
    if (found.isEmpty() && text.startsWith(u'=')) {
        text = text.sliced(1).trimmed();
        if (const auto value = core::calculate(text)) {
            found.append({.text = core::formatGrouped(*value),
                          .detail = text,
                          .copy = core::formatNumber(*value)});
        }
    }
    for (const core::Answer& answer : std::as_const(found)) {
        result.append(answerItem(answer, text));
    }
    return result;
}

void Launcher::clearCalculations() {
    m_calculations.clear();
    m_model.refresh();
}

QList<PaletteItem> Launcher::calculationRows(const QString& query) {
    static const QRegularExpression time(
        u"\\b(time|today|tomorrow|yesterday|now|until|since|days?|weeks?|monday|tuesday|wednesday|"
        "thursday|friday|saturday|sunday)\\b"_s,
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression converts(u"\\s(in|to|as)\\s+\\S+$"_s,
                                             QRegularExpression::CaseInsensitiveOption);
    QList<PaletteItem> result;
    if (!query.isEmpty()) {
        result = answers(query);
        result.removeIf([](const PaletteItem& row) { return row.asked.isEmpty(); });
    }
    const QDate today = QDate::currentDate();
    for (Calculation& entry : m_calculations.entries()) {
        if (!entry.question.contains(query, Qt::CaseInsensitive) &&
            !entry.answer.contains(query, Qt::CaseInsensitive)) {
            continue;
        }
        if (entry.copy.isEmpty()) { // From before the answers were kept in both forms.
            entry.copy = core::ungrouped(entry.answer, preferences::calculatorComma());
        }
        QString icon = u"icon:calculator"_s;
        if (entry.question.contains(time)) {
            icon = u"icon:timer"_s;
        } else if (entry.question.contains(converts)) {
            icon = u"icon:swap"_s;
        }
        QList<PaletteAction> actions = calculationActions(entry);
        actions.append({.title = tr("Put the question in the search bar"),
                        .icon = u"search"_s,
                        .run =
                            [this, typed = entry.question] {
                                m_palette.search(typed);
                                return QString();
                            },
                        .after = After::Stay});
        actions.append({.title = entry.pinned ? tr("Unpin") : tr("Pin"),
                        .icon = u"star"_s,
                        .run =
                            [this, entry] {
                                m_calculations.setPinned(entry, !entry.pinned);
                                m_model.refresh();
                                return QString();
                            },
                        .after = After::Stay,
                        .keys = u"Ctrl+."_s});
        actions.append({.title = tr("Remove from the history"),
                        .icon = u"trash"_s,
                        .run =
                            [this, entry] {
                                m_calculations.remove(entry);
                                m_model.refresh();
                                return QString();
                            },
                        .after = After::Stay,
                        .keys = u"Ctrl+X"_s});
        actions.append({.title = tr("Clear the history, with pinned answers"),
                        .icon = u"trash"_s,
                        .run =
                            [this] {
                                clearCalculations();
                                return QString();
                            },
                        .after = After::Delete,
                        .keys = u"Ctrl+Shift+X"_s});
        PaletteItem row = item({}, entry.question, icon, actions);
        row.kind = entry.answer;
        row.text = entry.question + u" = "_s + entry.answer;
        row.section = entry.section(today);
        row.key = entry.question + u'\n' + entry.answer;
        result.append(row);
    }
    if (result.isEmpty()) {
        result.append(item({},
                           query.isEmpty()
                               ? tr("Answers you copy or paste are kept here.")
                               : tr("Nothing works out to that, and no past answer has it."),
                           u"icon:info"_s, {}));
    }
    return result;
}

QList<PaletteItem> Launcher::files(const QString& query, core::FileType type) {
    QList<PaletteItem> result;
    const QList<FileHit> hits = m_fileIndex.search(query, type);
    for (const FileHit& hit : hits) {
        PaletteItem file = sources::file(hit.path, hit.folder);
        file.actions.append({.title = tr("Leave out of the search"),
                             .icon = u"close"_s,
                             .run = [this, path = hit.path] { return leaveOut(path); },
                             .after = After::Stay});
        result.append(file);
    }
    return withApps(result);
}

QString Launcher::leaveOut(const QString& path) {
    const QString name = FileIndex::ignoreFile();
    QFile file(name);
    if (!QDir().mkpath(QFileInfo(name).path()) ||
        !file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        return tr("Could not write the ignore file.");
    }
    file.write((core::ignoreLine(path, QDir::homePath()) + u'\n').toUtf8());
    file.close();
    m_fileIndex.readAgain();
    m_model.refresh();
    return tr("Left out. Remove the line from ~/.config/daylayer/ignore to find it again.");
}

QString Launcher::fileTypeName(core::FileType type) {
    switch (type) {
    case core::FileType::All:
        return tr("All");
    case core::FileType::Folders:
        return tr("Folders");
    case core::FileType::Files:
        return tr("Files");
    case core::FileType::Documents:
        return tr("Documents");
    case core::FileType::Images:
        return tr("Images");
    case core::FileType::Videos:
        return tr("Videos");
    case core::FileType::Audio:
        return tr("Audio");
    case core::FileType::Archives:
        return tr("Archives");
    case core::FileType::Code:
        return tr("Code");
    }
    return {};
}

QList<PaletteItem> Launcher::fileRows(const QString& query) {
    m_browsing = query.startsWith(u'/') || query == u"~" || query.startsWith(u"~/");
    QList<PaletteItem> result;
    QString heading;
    if (m_browsing) {
        const QString path = query == u"~" ? u"~/"_s : query;
        result = browseRows(path);
        heading = path.first(path.lastIndexOf(u'/') + 1);
    } else if (query.isEmpty()) {
        result = withApps(sources::recentFiles());
        result.removeIf([this](const PaletteItem& row) {
            return !row.file.isEmpty() &&
                   !core::hasType(m_fileType, row.title, QFileInfo(row.file).isDir());
        });
        heading = tr("Recently used");
    } else {
        result = files(query, m_fileType);
        heading = tr("Found by name");
    }
    QSet<QString> shown;
    for (PaletteItem& row : result) {
        row.section = heading;
        shown.insert(row.file);
    }
    if (!m_browsing && !query.isEmpty() && preferences::filesInside() && m_content.isAvailable()) {
        for (PaletteItem& row : contentRows(query)) {
            if (!shown.contains(row.file) && core::hasType(m_fileType, row.title, false)) {
                row.section = tr("With these words inside");
                result.append(row);
            }
        }
    }
    return result;
}

PalettePage Launcher::fileSearchPage() {
    QList<std::pair<QString, QString>> types;
    for (int type = 0; type < core::kFileTypes; ++type) {
        types.emplace_back(fileTypeName(static_cast<core::FileType>(type)), QString::number(type));
    }
    return {.title = tr("Search files"),
            .placeholder = tr("Search files by name, or type ~/ or / to browse"),
            .items = [this](const QString& query) { return fileRows(query); },
            .filtered = false,
            .preview = true,
            .filter =
                [this] {
                    return m_browsing ? preferences::filesSort()
                                      : QString::number(static_cast<int>(m_fileType));
                },
            .setFilter =
                [this](const QString& value) {
                    if (m_browsing) {
                        setPreference(u"filesSort"_s, value);
                    } else {
                        m_fileType = static_cast<core::FileType>(value.toInt());
                    }
                },
            .filtersNow =
                [this, types] {
                    return m_browsing
                               ? QList<std::pair<QString, QString>>{{tr("Sort by name"), u"name"_s},
                                                                    {tr("Sort by date changed"),
                                                                     u"modified"_s},
                                                                    {tr("Sort by date created"),
                                                                     u"created"_s}}
                               : types;
                },
            .paths = true};
}

PaletteAction Launcher::openWithAction(const QUrl& url) {
    return {.title = tr("Open with..."),
            .icon = u"grid"_s,
            .run = {},
            .keys = u"Ctrl+O"_s,
            .submenu = [url] {
                QList<PaletteAction> apps;
                for (const PaletteItem& app : sources::openWith(url)) {
                    PaletteAction open = app.actions.constFirst();
                    open.title = app.title;
                    apps.append(open);
                }
                return apps;
            }};
}

void Launcher::setPreference(const QString& name, const QVariant& value) {
    QSettings().setValue(u"preferences/"_s + name, value);
    if (m_preferences != nullptr) {
        m_preferences->setProperty(name.toLatin1().constData(), value);
    }
}

void Launcher::changeProxy() {
    // QML writes its settings a moment later.
    QSettings().setValue(u"preferences/networkProxy"_s, m_preferences->property("networkProxy"));
    useProxySetting();
}

void Launcher::watchSnippets() {
    if (m_preferences == nullptr) {
        return;
    }
    // From QML, which writes its settings a moment later.
    const QString when = m_preferences->property("snippetExpand").toString();
    Companion::Expansion wanted;
    if (when != u"off" && on(u"snippets"_s)) {
        for (const core::PaletteStore::Entry& snippet : m_store.snippets()) {
            if (!snippet.keyword.isEmpty()) {
                wanted.keywords.append(snippet.keyword);
            }
        }
        wanted.apps = m_preferences->property("snippetIgnoredApps")
                          .toString()
                          .split(u'\n', Qt::SkipEmptyParts);
        wanted.afterSpace = when != u"now";
        wanted.dropEnd = when == u"discard";
        wanted.insideWords = m_preferences->property("snippetInWords").toBool();
    }
    if (wanted == m_watched || (!m_watched && wanted.keywords.isEmpty())) {
        return;
    }
    if (!Companion::isRunning()) {
        m_watched.reset(); // Again once it runs.
        return;
    }
    m_watched = wanted;
    m_companion.watchKeywords(wanted, [this, asked = !wanted.keywords.isEmpty()](bool ok) {
        if (!ok && asked && !std::exchange(m_toldOld, true)) {
            launch::notify(tr("Snippets are not typed for you yet"),
                           tr("GNOME still runs the older Daylayer extension: log out and in "
                              "once."));
        }
    });
}

QList<PaletteItem> Launcher::browseRows(const QString& typed) {
    struct Order {
        QString name;
        QString next; // The one after it.
        QString toNext;
    };
    static const QList<Order> orders{
        {.name = u"name"_s, .next = u"modified"_s, .toNext = tr("Sort by date changed")},
        {.name = u"modified"_s, .next = u"created"_s, .toNext = tr("Sort by date created")},
        {.name = u"created"_s, .next = u"name"_s, .toNext = tr("Sort by name")}};
    const auto found = std::ranges::find(orders, preferences::filesSort(), &Order::name);
    const Order& order = found == orders.end() ? orders.constFirst() : *found;
    QList<PaletteItem> rows = withApps(sources::filesAt(typed, m_browseHidden));
    for (PaletteItem& row : rows) {
        row.actions.append({.title = order.toNext,
                            .icon = u"sliders"_s,
                            .run =
                                [this, next = order.next] {
                                    setPreference(u"filesSort"_s, next);
                                    m_model.refresh();
                                    return QString();
                                },
                            .after = After::Stay});
        row.actions.append(
            {.title = m_browseHidden ? tr("Leave out hidden files") : tr("Show hidden files"),
             .icon = u"search"_s,
             .run =
                 [this] {
                     m_browseHidden = !m_browseHidden;
                     m_model.refresh();
                     return QString();
                 },
             .after = After::Stay,
             .keys = u"Ctrl+Shift+."_s});
    }
    return rows;
}

// How many commands run with ">" are remembered.
constexpr qsizetype kMostCommands = 20;

QList<PaletteItem> Launcher::terminalRows(const QString& typed) {
    const QString now = typed.trimmed();
    QList<PaletteItem> rows;
    if (!now.isEmpty()) {
        rows = sources::terminalCommand(typed);
    }
    for (const QString& command : std::as_const(m_commands)) {
        if (command != now && command.contains(now, Qt::CaseInsensitive)) {
            rows += sources::terminalCommand(command);
        }
    }
    for (PaletteItem& row : rows) {
        for (PaletteAction& action : row.actions) {
            action.run = [this, run = action.run, command = row.title] {
                m_commands.removeAll(command);
                m_commands.prepend(command);
                m_commands = m_commands.first(std::min(m_commands.size(), kMostCommands));
                return run();
            };
        }
    }
    return rows.isEmpty() ? sources::terminalCommand({}) : rows;
}

PaletteAction Launcher::pasteAction(const QString& text) {
    return {.title = tr("Paste into the app"), .icon = u"text"_s, .run = [this, text] {
                m_palette.hide(); // The app gets the keyboard back first.
                m_companion.type(text);
                return QString();
            }};
}

QList<PaletteItem> Launcher::withApps(QList<PaletteItem> items) {
    for (PaletteItem& file : items) {
        // After "Open" and "Show in the folder".
        constexpr qsizetype kAt = 2;
        if (!file.file.isEmpty() && file.actions.size() >= kAt) {
            file.actions.insert(kAt, openWithAction(QUrl::fromLocalFile(file.file)));
            file.actions.append({.title = tr("Save as a quick link..."),
                                 .icon = u"link"_s,
                                 .run =
                                     [this, path = file.file] {
                                         editLink({},
                                                  {.name = QFileInfo(path).fileName(),
                                                   .value = QUrl::fromLocalFile(path).toString()});
                                         return QString();
                                     },
                                 .keys = u"Ctrl+S"_s});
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
    PaletteItem result = item({}, tr("%1: “%2”").arg(link.name, query), u"icon:link"_s,
                              {{.title = tr("Open"),
                                .icon = u"play"_s,
                                .run = [link, query] { return openLink(link, query); }},
                               {.title = tr("Delete the quick link"),
                                .icon = u"trash"_s,
                                .run =
                                    [this, name = link.name] {
                                        m_store.removeLink(name);
                                        m_model.refresh();
                                        return QString();
                                    },
                                .after = After::Delete}});
    result.kind = tr("Quick link");
    return result;
}

QList<PaletteItem> Launcher::otherUses(const QString& query) {
    QList<PaletteItem> rows;
    for (const Use& use : usesInOrder()) {
        if (use.key == u"ai" && query.startsWith(u"ask ", Qt::CaseInsensitive)) {
            continue; // It is asked already.
        }
        if (isOffered(use)) {
            QList<PaletteItem> found = use.rows(query);
            if (found.size() == 1 && use.key != u"ai") {
                found.first().title = use.title; // The heading has the words.
            }
            rows += found;
        }
    }
    for (PaletteItem& row : rows) {
        row.actions.append({.title = tr("Choose and order what is listed here..."),
                            .icon = u"sliders"_s,
                            .run =
                                [this] {
                                    m_model.pushPage(usesPage());
                                    return QString();
                                },
                            .after = After::Stay});
    }
    return rows;
}

// Everything that can take any typed text, in the user's order, new ones at the end (CMD-131).
QList<Launcher::Use> Launcher::usesInOrder() {
    QList<Use> uses;
    for (const PaletteItem& script : std::as_const(m_scripts)) {
        uses.append(
            {.key = script.id,
             .title = script.title,
             .icon = script.icon,
             .chosen = true,
             .rows = [script](const QString& query) {
                 PaletteAction run = script.actions.constFirst();
                 run.run = [script, typed = query.trimmed()] { return script.runWith(typed); };
                 PaletteItem row = item({}, tr("%1: “%2”").arg(script.title, query.trimmed()),
                                        script.icon, {run});
                 row.kind = script.kind;
                 return QList<PaletteItem>{row};
             }});
    }
    if (on(u"web"_s)) {
        uses.append({.key = u"web"_s,
                     .title = tr("Search the web"),
                     .icon = u"icon:search"_s,
                     .rows = [](const QString& query) { return web::searchItems(query); }});
    }
    if (on(u"ai"_s)) {
        uses.append({.key = u"ai"_s,
                     .title = tr("Ask the AI"),
                     .icon = u"icon:emoji"_s,
                     .rows = [this](const QString& query) { return askRows(query); }});
    }
    if (on(u"links"_s)) {
        for (const core::PaletteStore::Entry& link : m_store.links()) {
            if (!core::linkFields(link.value).isEmpty()) {
                uses.append({.key = u"link:"_s + link.name,
                             .title = link.name,
                             .icon = u"icon:link"_s,
                             .rows = [this, link](const QString& query) {
                                 return QList<PaletteItem>{linkSearch(link, query.trimmed())};
                             }});
            }
        }
    }
    // Words typed for one of the palette's own searches.
    const auto typedFor = [this](const QString& key, const QString& title, const QString& icon,
                                 const QString& before, bool chosen) {
        return Use{.key = key,
                   .title = title,
                   .icon = icon,
                   .chosen = chosen,
                   .rows = [this, title, icon, before](const QString& query) {
                       return QList<PaletteItem>{
                           item({}, title, icon,
                                {{.title = tr("Open"),
                                  .icon = u"search"_s,
                                  .run =
                                      [this, typed = before + query.trimmed()] {
                                          m_palette.search(typed);
                                          return QString();
                                      },
                                  .after = After::Stay}})};
                   }};
    };
    if (on(u"files"_s)) {
        uses.append({.key = u"files"_s,
                     .title = tr("Search files"),
                     .icon = u"icon:folder"_s,
                     .rows = [this](const QString& query) {
                         return QList<PaletteItem>{item({}, tr("Search files"), u"icon:folder"_s,
                                                        {{.title = tr("Open"),
                                                          .icon = u"search"_s,
                                                          .run =
                                                              [this, typed = query.trimmed()] {
                                                                  m_model.pushPage(
                                                                      fileSearchPage());
                                                                  m_palette.search(typed);
                                                                  return QString();
                                                              },
                                                          .after = After::Stay}})};
                     }});
    }
    if (on(u"translate"_s)) {
        uses.append(
            typedFor(u"translate"_s, tr("Translate"), u"icon:text"_s, u"translate "_s, false));
    }
    if (on(u"web"_s)) {
        uses.append(typedFor(u"define"_s, tr("Define a word"), u"icon:text"_s, u"define "_s, true));
    }
    if (on(u"emoji"_s)) {
        uses.append(typedFor(u"emoji"_s, tr("Search emoji"), u"icon:emoji"_s, u":"_s, true));
    }
    const QStringList& order = m_store.fallbackOrder();
    std::ranges::stable_sort(uses, {}, [&order](const Use& use) {
        const qsizetype at = order.indexOf(use.key);
        return at < 0 ? order.size() : at;
    });
    return uses;
}

bool Launcher::isOffered(const Use& use) const {
    return use.chosen ? m_store.fallbacks().contains(use.key)
                      : !m_store.fallbacksOff().contains(use.key);
}

QVariantList Launcher::fallbackUses() {
    QVariantList list;
    for (const Use& use : usesInOrder()) {
        list.append(QVariantMap{{u"key"_s, use.key},
                                {u"title"_s, use.title},
                                {u"icon"_s, use.icon},
                                {u"offered"_s, isOffered(use)}});
    }
    return list;
}

void Launcher::offerUse(const QString& key, bool offer) {
    const QList<Use> uses = usesInOrder();
    const auto use = std::ranges::find(uses, key, &Use::key);
    if (use == uses.end()) {
        return;
    }
    if (use->chosen) {
        m_store.setFallback(key, offer);
        // A script's own action says the opposite now.
        QMetaObject::invokeMethod(this, &Launcher::loadScripts, Qt::QueuedConnection);
    } else {
        m_store.setFallbackOff(key, !offer);
    }
}

void Launcher::moveUse(const QString& key, const QString& to) {
    QStringList order;
    for (const Use& use : usesInOrder()) {
        order.append(use.key);
    }
    const qsizetype from = order.indexOf(key);
    const qsizetype at = order.indexOf(to);
    if (from >= 0 && at >= 0) {
        order.move(from, at);
        m_store.setFallbackOrder(order);
    }
}

PaletteItem Launcher::useRow(const Use& use, const QStringList& keys, qsizetype i) {
    const bool offered = isOffered(use);
    const auto move = [this, keys, i](const QString& title, const QString& icon,
                                      const QString& shortcut, qsizetype step) {
        return PaletteAction{.title = title,
                             .icon = icon,
                             .run =
                                 [this, keys, i, step] {
                                     const qsizetype to = i + step;
                                     if (to < 0 || to >= keys.size()) {
                                         return tr("It is at the end already.");
                                     }
                                     QStringList order = keys;
                                     order.move(i, to);
                                     m_store.setFallbackOrder(order);
                                     m_model.refresh();
                                     emit m_model.rowWanted(static_cast<int>(to));
                                     return QString();
                                 },
                             .after = After::Stay,
                             .keys = shortcut};
    };
    PaletteItem row = item({}, use.title, offered ? u"icon:check"_s : use.icon,
                           {{.title = offered ? tr("Do not offer it") : tr("Offer it"),
                             .icon = offered ? u"close"_s : u"check"_s,
                             .run =
                                 [this, key = use.key, offered] {
                                     offerUse(key, !offered);
                                     m_model.refresh();
                                     return QString();
                                 },
                             .after = After::Stay},
                            move(tr("Move up"), u"forward"_s, u"Ctrl+Shift+Up"_s, -1),
                            move(tr("Move down"), u"backward"_s, u"Ctrl+Shift+Down"_s, 1)});
    row.kind = offered ? tr("Offered") : tr("Off");
    return row;
}

PalettePage Launcher::usesPage() {
    const auto rows = [this](const QString&) {
        QList<PaletteItem> result;
        QStringList keys;
        const QList<Use> uses = usesInOrder();
        for (const Use& use : uses) {
            keys.append(use.key);
        }
        for (qsizetype i = 0; i < uses.size(); ++i) {
            result.append(useRow(uses.at(i), keys, i));
        }
        return result;
    };
    return {.title = tr("Uses for what you typed"),
            .placeholder = tr("Enter turns one on or off, Ctrl+Shift+Up and Down move it"),
            .items = rows};
}

} // namespace daylayer::app
