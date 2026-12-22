// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings_window.h"

#include "launcher/launcher.h"
#include "launcher/web.h"
#include "platform/linux/portal.h"
#include "preferences.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include <limits>
#include <utility>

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

} // namespace

SettingsWindow::SettingsWindow(QQmlEngine& engine, QString appId, PaletteModel& palette,
                               core::PaletteStore& store, QObject* parent)
    : QObject(parent), m_engine(engine), m_appId(std::move(appId)), m_palette(palette),
      m_store(store) {
    // QML must not take it for its own.
    QQmlEngine::setObjectOwnership(&m_palette, QQmlEngine::CppOwnership);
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

void SettingsWindow::setShortcuts(const QVariantMap& shortcuts, bool owned,
                                  const QStringList& taken) {
    if (shortcuts != m_shortcuts || owned != m_ownsShortcuts || taken != m_takenShortcuts) {
        m_shortcuts = shortcuts;
        m_ownsShortcuts = owned;
        m_takenShortcuts = taken;
        emit shortcutsChanged();
    }
}

QString SettingsWindow::builtInKeys(const QString& id) {
    for (const preferences::BuiltInShortcut& shortcut : preferences::builtInShortcuts()) {
        if (shortcut.id == id) {
            return preferences::shortcutKeys(shortcut);
        }
    }
    return {};
}

void SettingsWindow::setBuiltInKeys(const QString& id, const QString& keys) {
    QSettings().setValue(QStringLiteral("shortcuts/") + id, keys);
    emit builtInKeysChanged();
}

QString SettingsWindow::autostartPath() const {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
           QStringLiteral("/autostart/") + m_appId + QStringLiteral(".desktop");
}

QVariantList SettingsWindow::commandsOf(const QString& feature) const {
    QVariantList list = m_palette.commands({}, std::numeric_limits<int>::max());
    list.removeIf([&feature](const QVariant& command) {
        return Launcher::featureOf(command.toMap().value(QStringLiteral("id")).toString()) !=
               feature;
    });
    return list;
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
