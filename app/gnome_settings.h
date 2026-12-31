// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>

namespace daylayer::app {

// Tells when somebody changes GNOME's settings: GNOME's own Settings app, another program or
// Daylayer itself. dconf, where GNOME keeps them, says so to everybody; without it, as in
// other desktops, nothing ever comes.
class GnomeSettings : public QObject {
    Q_OBJECT

public:
    explicit GnomeSettings(QObject* parent = nullptr);

    // Whether one of `paths` is about keys of the desktop.
    [[nodiscard]] static bool hasKeys(const QStringList& paths);

signals:
    // Paths as "/org/gnome/desktop/interface/icon-theme", or of a folder with "/" at its end.
    // Those of a quarter of a second come together.
    void changed(const QStringList& paths);

private slots:
    void onNotify(const QString& prefix, const QStringList& changes, const QString& tag);

private: // NOLINT(readability-redundant-access-specifiers)
    QStringList m_paths;
    QTimer m_wait;
};

} // namespace daylayer::app
