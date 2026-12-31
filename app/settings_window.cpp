// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings_window.h"

#include "core/desktop/desktop_settings.h"
#include "core/palette/suggest_keys.h"
#include "core/ui/settings_index.h"
#include "launcher/companion.h"
#include "launcher/file_index.h"
#include "launcher/launch.h"
#include "launcher/launcher.h"
#include "launcher/web.h"
#include "platform/linux/portal.h"
#include "preferences.h"
#include "shortcut_owner.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QHash>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

namespace daylayer::app {

namespace {

// Quotes a path for a .desktop Exec key (Desktop Entry spec, "The Exec key").
QString quotedExec(const QString& path) {
    QString quoted = path;
    for (const QChar special : {u'\\', u'"', u'`', u'$'}) {
        quoted.replace(special, QString(u'\\') + special);
    }
    return u'"' + quoted + u'"';
}

// A command that another one took over, and to which the user gave no alias or hotkey.
bool isOld(const QVariant& command) {
    const QVariantMap map = command.toMap();
    return map.value(QStringLiteral("old")).toBool() &&
           map.value(QStringLiteral("keys")).toString().isEmpty() &&
           map.value(QStringLiteral("alias")).toString().isEmpty();
}

} // namespace

SettingsWindow::SettingsWindow(QQmlEngine& engine, QString appId, PaletteModel& palette,
                               Calendar& calendar, core::PaletteStore& store, Backup& backup,
                               QObject* parent)
    : QObject(parent), m_engine(engine), m_appId(std::move(appId)), m_palette(palette),
      m_calendar(calendar), m_store(store), m_backup(backup) {
    // QML must not take them for its own.
    QQmlEngine::setObjectOwnership(&m_palette, QQmlEngine::CppOwnership);
    QQmlEngine::setObjectOwnership(&m_calendar, QQmlEngine::CppOwnership);
    QQmlEngine::setObjectOwnership(&m_backup, QQmlEngine::CppOwnership);
    connect(&m_backup, &Backup::restored, this, &SettingsWindow::sitesChanged);
}

void SettingsWindow::showFeature(const QString& feature) {
    show({}, feature.isEmpty() ? QStringLiteral("shortcuts") : feature);
}

void SettingsWindow::show(const QString& activationToken, const QString& page) {
    if (!activationToken.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toLatin1());
    }
    if (m_window != nullptr) {
        if (!page.isEmpty()) {
            m_window->setProperty("page", page);
        }
        m_window->show();
        m_window->raise();
        m_window->requestActivate();
        return;
    }
    QQmlComponent component(&m_engine, "Daylayer", "SettingsWindow");
    QVariantMap properties{{QStringLiteral("backend"), QVariant::fromValue(this)}};
    if (!page.isEmpty()) {
        properties.insert(QStringLiteral("page"), page);
    }
    QObject* object = component.createWithInitialProperties(properties);
    m_window = qobject_cast<QQuickWindow*>(object);
    if (m_window == nullptr) {
        qWarning().noquote() << "Could not load the settings window:" << component.errorString();
        delete object;
        return;
    }
    // Built on demand and unloaded on close (doc/06-architecture.md).
    connect(m_window, &QQuickWindow::closing, m_window, &QObject::deleteLater);
    m_window->show();
    m_window->requestActivate();
}

void SettingsWindow::setShortcuts(const QVariantMap& shortcuts, bool owned, QStringList taken) {
    for (const preferences::BuiltInShortcut& shortcut : preferences::builtInShortcuts()) {
        if (taken.contains(shortcut.id) && !shortcut.command.isEmpty()) {
            taken << shortcut.command; // Its row in the lists of commands.
        }
    }
    if (shortcuts != m_shortcuts || owned != m_ownsShortcuts || taken != m_takenShortcuts ||
        !m_shortcutProblem.isEmpty()) {
        m_shortcutProblem.clear();
        m_shortcuts = shortcuts;
        m_ownsShortcuts = owned;
        m_takenShortcuts = taken;
        emit shortcutsChanged();
    }
}

void SettingsWindow::setShortcutProblem(const QString& problem) {
    m_shortcutProblem = problem;
    emit shortcutsChanged();
}

QString SettingsWindow::builtInKeys(const QString& id) const {
    return keysOf(m_store, id);
}

void SettingsWindow::setBuiltInKeys(const QString& id, const QString& keys) {
    m_palette.setKeys(id, keys);
}

QString SettingsWindow::autostartPath() const {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
           QStringLiteral("/autostart/") + m_appId + QStringLiteral(".desktop");
}

QVariantList SettingsWindow::commandsOf(const QString& feature) const {
    QVariantList list = m_palette.commands({}, std::numeric_limits<int>::max(), true);
    list.removeIf([&feature](const QVariant& command) {
        const QString id = command.toMap().value(QStringLiteral("id")).toString();
        // Not each app and script ("app:..."); the shortcuts page has those.
        return (id.contains(u':') && !id.startsWith(u"window.")) || isOld(command) ||
               !Launcher::belongsTo(id, feature);
    });
    return list;
}

QVariantList SettingsWindow::installedApps() const {
    QVariantList list = m_palette.commands({}, std::numeric_limits<int>::max(), true);
    list.removeIf([](const QVariant& command) {
        return !command.toMap().value(QStringLiteral("id")).toString().startsWith(u"app:");
    });
    std::ranges::stable_sort(list, [](const QVariant& one, const QVariant& other) {
        const QString title = QStringLiteral("title");
        return one.toMap().value(title).toString().localeAwareCompare(
                   other.toMap().value(title).toString()) < 0;
    });
    return list;
}

QStringList SettingsWindow::usuallyLeftOut() {
    return FileIndex::usuallyLeftOut();
}

QVariantList SettingsWindow::commandActions() const {
    QVariantList list;
    const QVariantList all = m_palette.commands({}, std::numeric_limits<int>::max(), true);
    for (const QVariant& command : all) {
        const QVariantMap map = command.toMap();
        const QString id = map.value(QStringLiteral("id")).toString();
        if (!id.startsWith(QStringLiteral("app:"))) {
            list.append(QVariantMap{{QStringLiteral("value"), QString(QStringLiteral("run:") + id)},
                                    {QStringLiteral("label"), map.value(QStringLiteral("title"))}});
        }
    }
    return list;
}

QVariantList SettingsWindow::shortcutCommands(const QString& query, const QString& feature,
                                              const QString& show) const {
    const bool filtered = !feature.isEmpty() || show != u"all";
    QVariantList list = filtered ? m_palette.commands(query, std::numeric_limits<int>::max(), true)
                                 : m_palette.commands(query);
    list.removeIf([&feature, &show](const QVariant& command) {
        const QVariantMap map = command.toMap();
        const bool hasKeys = !map.value(QStringLiteral("keys")).toString().isEmpty();
        const bool enabled = map.value(QStringLiteral("enabled")).toBool();
        return isOld(command) ||
               (!feature.isEmpty() &&
                !Launcher::belongsTo(map.value(QStringLiteral("id")).toString(), feature)) ||
               (show == u"keys" && !hasKeys) ||
               (show == u"alias" && map.value(QStringLiteral("alias")).toString().isEmpty()) ||
               (show == u"on" && !enabled) || (show == u"off" && enabled);
    });
    constexpr qsizetype kMost = 100;
    return filtered ? list.first(std::min(list.size(), kMost)) : list;
}

QVariantList SettingsWindow::suggestedKeys() const {
    constexpr int kOften = 5;
    constexpr qsizetype kMost = 5;
    QStringList taken = usedKeys(m_store);
    const QStringList dismissed = preferences::suggestionsDismissed().split(u'\n');
    std::vector<std::pair<int, QVariantMap>> often;
    const QVariantList all = m_palette.commands({}, std::numeric_limits<int>::max(), true);
    for (const QVariant& command : all) {
        const QVariantMap map = command.toMap();
        const QString id = map.value(QStringLiteral("id")).toString();
        const int count = m_store.useCount(id);
        if (count >= kOften && !isOld(command) &&
            map.value(QStringLiteral("keys")).toString().isEmpty() &&
            map.value(QStringLiteral("enabled")).toBool() && !dismissed.contains(id)) {
            often.emplace_back(count, map);
        }
    }
    std::ranges::stable_sort(often, std::ranges::greater(), &std::pair<int, QVariantMap>::first);
    QVariantList list;
    for (const auto& [count, map] : often) {
        const QString title = map.value(QStringLiteral("title")).toString();
        const QString keys = core::suggestKeys(title, taken);
        if (!keys.isEmpty() && list.size() < kMost) {
            taken << keys;
            list.append(QVariantMap{{QStringLiteral("id"), map.value(QStringLiteral("id"))},
                                    {QStringLiteral("title"), title},
                                    {QStringLiteral("keys"), keys}});
        }
    }
    return list;
}

QVariantMap SettingsWindow::keyClash(const QString& id, const QString& keys) const {
    if (const QVariantMap clash = m_palette.keyClash(id, keys); !clash.isEmpty()) {
        return clash;
    }
    const QString accelerator =
        core::comparable(core::gnomeAccelerator(core::keySteps(keys).first));
    const QString gnome = keys.isEmpty() ? QString() : m_gnomeKeys.value(accelerator);
    if (gnome.isEmpty()) {
        return {};
    }
    return {{QStringLiteral("text"),
             tr("GNOME uses %1 for “%2”. Free it in GNOME's keyboard settings first, or press "
                "other keys.")
                 .arg(core::keySteps(keys).first, gnome)},
            {QStringLiteral("take"), false}};
}

void SettingsWindow::readGnomeKeys() {
    if (!canEditShortcuts()) {
        return; // Not GNOME.
    }
    m_gnomeKeys.clear();
    for (const QString& schema : {QStringLiteral("org.gnome.desktop.wm.keybindings"),
                                  QStringLiteral("org.gnome.shell.keybindings"),
                                  QStringLiteral("org.gnome.mutter.keybindings"),
                                  QStringLiteral("org.gnome.mutter.wayland.keybindings"),
                                  QStringLiteral("org.gnome.settings-daemon.plugins.media-keys")}) {
        launch::run(
            {.command = {QStringLiteral("gsettings"), QStringLiteral("list-recursively"), schema},
             .input = {},
             .directory = {}},
            this, [this](const QString& text, bool ok) {
                if (ok) {
                    m_gnomeKeys.insert(core::gnomeKeys(text));
                }
            });
    }
    const QString own = QStringLiteral("org.gnome.settings-daemon.plugins.media-keys");
    launch::run(
        {.command = {QStringLiteral("gsettings"), QStringLiteral("get"), own,
                     QStringLiteral("custom-keybindings")},
         .input = {},
         .directory = {}},
        this, [this, own](const QString& paths, bool found) {
            for (const QString& path : found ? core::textList(paths) : QStringList()) {
                launch::run(
                    {.command = {QStringLiteral("gsettings"), QStringLiteral("list-recursively"),
                                 own + QStringLiteral(".custom-keybinding:") + path},
                     .input = {},
                     .directory = {}},
                    this, [this](const QString& text, bool ok) {
                        if (ok) {
                            m_gnomeKeys.insert(core::gnomeKeys(text));
                        }
                    });
            }
        });
}

int SettingsWindow::shortcutWait() {
    return preferences::shortcutWait();
}

void SettingsWindow::setShortcutWait(int milliseconds) {
    if (milliseconds != shortcutWait()) {
        QSettings().setValue(QStringLiteral("shortcutWait"), milliseconds);
        emit shortcutWaitChanged(); // The companion gets it with the keys.
    }
}

QString SettingsWindow::document(const QString& name) {
    QFile file(QStringLiteral(":/daylayer/about/") + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QVariantList SettingsWindow::settingsIndex() {
    QHash<QString, QString> sources;
    QDirIterator files(QStringLiteral(":/qt/qml/Daylayer/qml"), {QStringLiteral("*.qml")},
                       QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        QFile file(files.next());
        if (file.open(QIODevice::ReadOnly)) {
            sources.insert(files.fileInfo().completeBaseName(), QString::fromUtf8(file.readAll()));
        }
    }
    QVariantList result;
    for (const core::SettingPlace& found : core::settingsIndex(sources)) {
        const auto translated = [context = found.file.toUtf8()](const QString& text) {
            return QCoreApplication::translate(context.constData(), text.toUtf8().constData());
        };
        result.append(QVariantMap{{QStringLiteral("page"), found.page},
                                  {QStringLiteral("title"), translated(found.title)},
                                  {QStringLiteral("description"), translated(found.description)}});
    }
    return result;
}

void SettingsWindow::reportProblem() {
    const QString problem = launch::open(
        QUrl(QStringLiteral("https://github.com/sameerkrdev/daylayer.io/issues/new/choose")));
    if (!problem.isEmpty()) {
        emit failed(problem);
    }
}

bool SettingsWindow::runAtLogin() const {
    return QFile::exists(autostartPath());
}

void SettingsWindow::setRunAtLogin(bool enabled) {
    if (enabled == runAtLogin()) {
        return;
    }
    const QString path = autostartPath();
    if (enabled) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile file(path);
        const QString entry =
            QStringLiteral("[Desktop Entry]\nType=Application\nName=Daylayer\n"
                           "Exec=%1 --background\nTerminal=false\nNoDisplay=true\n"
                           "X-GNOME-Autostart-enabled=true\n")
                .arg(quotedExec(QCoreApplication::applicationFilePath()));
        if (!file.open(QIODevice::WriteOnly) || file.write(entry.toUtf8()) < 0 || !file.commit()) {
            emit failed(tr("Could not write %1.").arg(path));
        }
    } else if (!QFile::remove(path)) {
        emit failed(tr("Could not remove %1.").arg(path));
    }
    emit runAtLoginChanged();
}

bool SettingsWindow::companionRuns() {
    return Companion::isRunning();
}

QString SettingsWindow::turnOnCompanion() {
    return Companion::turnOn();
}

bool SettingsWindow::canEditShortcuts() {
    return qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(u"GNOME") &&
           !QStandardPaths::findExecutable(QStringLiteral("gnome-control-center")).isEmpty();
}

void SettingsWindow::openShortcutSettings() const {
    if (canEditShortcuts()) {
        // GNOME 50 lists an app's portal shortcuts under Apps → the app.
        QProcess::startDetached(QStringLiteral("gnome-control-center"),
                                {QStringLiteral("applications"), m_appId});
    }
}

void SettingsWindow::chooseFolder(const QString& key) {
    platform::chooseFile(
        this, tr("Choose a folder"), true,
        [this, key](const QUrl& url) { emit folderChosen(key, url.toLocalFile()); },
        [this] {
            if (m_window != nullptr) {
                m_window->requestActivate();
            }
        });
}

void SettingsWindow::addFile(const QString& key, const QString& others) {
    platform::chooseFile(
        this, tr("Choose a file"), false,
        [this, key, others](const QUrl& url) {
            const QString start = others.trimmed();
            emit folderChosen(key, start.isEmpty() ? url.toLocalFile()
                                                   : start + u'\n' + url.toLocalFile());
        },
        [this] {
            if (m_window != nullptr) {
                m_window->requestActivate();
            }
        });
}

QVariantList SettingsWindow::browsers() {
    QVariantList result;
    const QList<web::Browser> installed = web::browsers();
    for (const web::Browser& browser : installed) {
        result.append(QVariantMap{{QStringLiteral("value"), browser.id},
                                  {QStringLiteral("label"), browser.name}});
    }
    return result;
}

QVariantList SettingsWindow::sites() const {
    QVariantList result;
    for (const core::PaletteStore::Entry& site : m_store.sites()) {
        result.append(
            QVariantMap{{QStringLiteral("key"), site.name}, {QStringLiteral("link"), site.value}});
    }
    return result;
}

QString SettingsWindow::addSite(const QString& key, const QString& address, const QString& kind,
                                const QString& parameter) {
    using Kind = web::QueryKind;
    Kind how = Kind::Parameter;
    if (kind == u"path") {
        how = Kind::Path;
    } else if (kind == u"within") {
        how = Kind::Within;
    }
    QString problem = web::addSite(m_store, key, address, how, parameter);
    emit sitesChanged();
    return problem;
}

void SettingsWindow::removeSite(const QString& key) {
    m_store.removeSite(key);
    emit sitesChanged();
}

QString SettingsWindow::version() {
    return QCoreApplication::applicationVersion();
}

} // namespace daylayer::app
