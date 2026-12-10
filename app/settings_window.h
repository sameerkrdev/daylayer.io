// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QPointer>
#include <QVariantMap>
#include <QtQmlIntegration>

class QQmlEngine;
class QQuickWindow;

namespace daylayer::app {

// The settings window (doc/05-design-system.md, Settings and Dashboard). It is built when opened
// and destroyed when closed. Preferences themselves live in qml/Preferences.qml; this object
// gives the window what QML cannot do alone.
class SettingsWindow : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(SettingsBackend)
    QML_UNCREATABLE("Created in C++")
    // Trigger descriptions by shortcut id, as the desktop reports them ("Press <Control><Alt>s").
    Q_PROPERTY(QVariantMap shortcuts READ shortcuts NOTIFY shortcutsChanged)
    Q_PROPERTY(bool runAtLogin READ runAtLogin WRITE setRunAtLogin NOTIFY runAtLoginChanged)
    Q_PROPERTY(bool canEditShortcuts READ canEditShortcuts CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)

public:
    SettingsWindow(QQmlEngine& engine, QString appId, QObject* parent = nullptr);

    // activationToken is an xdg-activation token from the caller, or empty.
    void show(const QString& activationToken);

    [[nodiscard]] QVariantMap shortcuts() const { return m_shortcuts; }
    void setShortcuts(const QVariantMap& shortcuts);

    // An XDG autostart entry for this app in the user's config folder.
    [[nodiscard]] bool runAtLogin() const;
    void setRunAtLogin(bool enabled);

    // GNOME owns portal shortcuts; its Settings app can change them.
    [[nodiscard]] static bool canEditShortcuts();
    Q_INVOKABLE void openShortcutSettings() const;

    // Opens the desktop's folder chooser; folderChosen() follows if the user picks one.
    Q_INVOKABLE void chooseFolder(const QString& key);

    [[nodiscard]] static QString version();

signals:
    void shortcutsChanged();
    void runAtLoginChanged();
    void folderChosen(const QString& key, const QString& path);
    // A problem to show in the window, such as an autostart file that could not be written.
    void failed(const QString& message);

private:
    [[nodiscard]] QString autostartPath() const;

    QQmlEngine& m_engine;
    QString m_appId;
    QPointer<QQuickWindow> m_window;
    QVariantMap m_shortcuts;
};

} // namespace daylayer::app
