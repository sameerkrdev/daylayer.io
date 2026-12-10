// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings_window.h"

#include "platform/linux/portal.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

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

SettingsWindow::SettingsWindow(QQmlEngine& engine, QString appId, QObject* parent)
    : QObject(parent), m_engine(engine), m_appId(std::move(appId)) {}

void SettingsWindow::show(const QString& activationToken) {
    if (!activationToken.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toLatin1());
    }
    if (m_window != nullptr) {
        m_window->show();
        m_window->raise();
        m_window->requestActivate();
        return;
    }
    QQmlComponent component(&m_engine, "Daylayer", "SettingsWindow");
    QObject* object = component.createWithInitialProperties(
        {{QStringLiteral("backend"), QVariant::fromValue(this)}});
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

void SettingsWindow::setShortcuts(const QVariantMap& shortcuts) {
    if (shortcuts != m_shortcuts) {
        m_shortcuts = shortcuts;
        emit shortcutsChanged();
    }
}

QString SettingsWindow::autostartPath() const {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
           QStringLiteral("/autostart/") + m_appId + QStringLiteral(".desktop");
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
        const QString entry = QStringLiteral("[Desktop Entry]\nType=Application\nName=Daylayer\n"
                                             "Exec=%1\nTerminal=false\nNoDisplay=true\n"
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
    auto* request = platform::PortalRequest::call(
        QStringLiteral("org.freedesktop.portal.FileChooser"), QStringLiteral("OpenFile"),
        {QString(), tr("Choose a folder"), QVariantMap{{QStringLiteral("directory"), true}}});
    connect(request, &platform::PortalRequest::finished, this,
            [this, key](uint code, const QVariantMap& results) {
                const QStringList uris = results.value(QStringLiteral("uris")).toStringList();
                if (code == 0 && !uris.isEmpty()) {
                    emit folderChosen(key, QUrl(uris.constFirst()).toLocalFile());
                }
                if (m_window != nullptr) {
                    m_window->requestActivate();
                }
            });
}

QString SettingsWindow::version() {
    return QCoreApplication::applicationVersion();
}

} // namespace daylayer::app
