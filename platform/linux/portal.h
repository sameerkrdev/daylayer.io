// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusConnection>
#include <QList>
#include <QObject>
#include <QUrl>
#include <QVariantMap>

#include <functional>

namespace daylayer::platform {

// Request object path the portal uses for a call made with handle_token `token`.
[[nodiscard]] QString portalRequestPath(const QString& uniqueName, const QString& token);

// The session bus connection used for all portal calls. The portal ties a registered app ID to
// one bus connection, so portal calls share this one.
[[nodiscard]] QDBusConnection portalBus();

// Registers the app ID for an unsandboxed app. GNOME only accepts IDs with an installed
// .desktop file. Must be the first portal call; returns false and sets `error` on failure.
bool registerPortalApp(const QString& appId, QString& error);

// One portal method call that answers through an org.freedesktop.portal.Request object.
// finished() is emitted exactly once, then the object deletes itself.
class PortalRequest : public QObject {
    Q_OBJECT

public:
    // `args` must end with the options map; handle_token is added to it.
    static PortalRequest* call(const QString& interface, const QString& method, QVariantList args);

signals:
    // code: 0 success, 1 cancelled by the user, 2 other failure (also D-Bus errors).
    void finished(uint code, const QVariantMap& results);

private slots:
    void onResponse(uint code, const QVariantMap& results);

private: // NOLINT(readability-redundant-access-specifiers)
    PortalRequest() = default;
    void finish(uint code, const QVariantMap& results);

    QString m_path;
};

// Opens the desktop's file chooser (FileChooser.OpenFile) for a file, or a folder when
// `directory`. `done` runs, in `context`, with the chosen file's URL; `closed` runs afterwards
// whatever the answer, for example to give focus back to a window. Neither runs if `context` is
// gone by then.
// shortcut: no file-type filter (the portal wants a(sa(us)) marshalling), so every file shows.
void chooseFile(QObject* context, const QString& title, bool directory,
                const std::function<void(const QUrl&)>& done,
                const std::function<void()>& closed = {});

// The same for one file or more.
void chooseFiles(QObject* context, const QString& title,
                 const std::function<void(const QList<QUrl>&)>& done,
                 const std::function<void()>& closed = {});

// Asks where to save a file (FileChooser.SaveFile), which the desktop also asks before a file there
// is replaced. `name` is offered, in the folder of `folder` when it is not empty.
void chooseSaveFile(QObject* context, const QString& title, const QString& name,
                    const QString& folder, const std::function<void(const QUrl&)>& done,
                    const std::function<void()>& closed = {});

// Whether the user wants animations. True when the desktop does not say.
[[nodiscard]] bool animationsEnabled();

// session_handle is an object path in the spec; xdg-desktop-portal-gnome 50 sends a string.
[[nodiscard]] QString objectPathOf(const QVariant& value);

} // namespace daylayer::platform
