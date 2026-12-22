// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusArgument>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

#include <functional>

namespace daylayer::app {

// One entry of the tray icon's menu, as com.canonical.dbusmenu sends it: (ia{sv}av).
struct TrayMenuItem {
    int id = 0;
    QVariantMap properties;
    QVariantList children; // Of QDBusVariant with a TrayMenuItem.
};
QDBusArgument& operator<<(QDBusArgument& argument, const TrayMenuItem& item);
const QDBusArgument& operator>>(const QDBusArgument& argument, TrayMenuItem& item);

// One entry's properties: (ia{sv}).
struct TrayMenuProperties {
    int id = 0;
    QVariantMap properties;
};
QDBusArgument& operator<<(QDBusArgument& argument, const TrayMenuProperties& item);
const QDBusArgument& operator>>(const QDBusArgument& argument, TrayMenuProperties& item);

// Daylayer's icon in the panel (CMD-140), over D-Bus as a StatusNotifierItem with a small menu, so
// that no other Qt module is needed. It is only there when the user turned it on and the desktop
// has a place for it: KDE does, GNOME with an extension such as Ubuntu's AppIndicators.
class TrayIcon : public QObject {
    Q_OBJECT

public:
    struct Entry {
        QString title;
        std::function<void()> run;
    };
    // `activated` runs on a click, the entries are the menu.
    // It gets an xdg-activation token where the desktop gives one.
    TrayIcon(std::function<void(const QString& token)> activated, QList<Entry> entries);
    ~TrayIcon() override;
    Q_DISABLE_COPY_MOVE(TrayIcon)

    // Whether the desktop shows such icons now.
    [[nodiscard]] static bool isPossible();
    // Shows or hides it; it comes by itself when the desktop gets a place for it later.
    void setWanted(bool wanted);

    void setToken(const QString& token) { m_token = token; }
    void activate();
    void choose(int entry); // From 1.
    [[nodiscard]] const QList<Entry>& entries() const { return m_entries; }

private slots:
    void show();

private: // NOLINT(readability-redundant-access-specifiers)
    void hide();

    std::function<void(const QString&)> m_activated;
    QString m_token;
    QList<Entry> m_entries;
    QString m_connection; // Its own, as the desktop drops the icon when that ends.
    QObject* m_item;
    QObject* m_menu;
    bool m_wanted = false;
};

// org.kde.StatusNotifierItem.
class TrayItemAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierItem")
    Q_PROPERTY(QString Category READ category CONSTANT)
    Q_PROPERTY(QString Id READ id CONSTANT)
    Q_PROPERTY(QString Title READ title CONSTANT)
    Q_PROPERTY(QString Status READ status CONSTANT)
    Q_PROPERTY(QString IconName READ iconName CONSTANT)
    Q_PROPERTY(bool ItemIsMenu READ itemIsMenu CONSTANT)
    Q_PROPERTY(QDBusObjectPath Menu READ menu CONSTANT)

public:
    TrayItemAdaptor(QObject* parent, TrayIcon& icon);

    [[nodiscard]] static QString category() { return QStringLiteral("ApplicationStatus"); }
    [[nodiscard]] static QString id() { return QStringLiteral("daylayer"); }
    [[nodiscard]] static QString title() { return QStringLiteral("Daylayer"); }
    [[nodiscard]] static QString status() { return QStringLiteral("Active"); }
    [[nodiscard]] static QString iconName() { return QStringLiteral(DAYLAYER_APP_ID); }
    [[nodiscard]] static bool itemIsMenu() { return false; }
    [[nodiscard]] static QDBusObjectPath menu();

    // The names are the interface's.
public slots: // NOLINT(readability-redundant-access-specifiers)
    // NOLINTBEGIN(readability-identifier-naming)
    void Activate(int x, int y);
    void SecondaryActivate(int x, int y);
    void ContextMenu(int x, int y);
    void Scroll(int delta, const QString& orientation);
    void ProvideXdgActivationToken(const QString& token);
    // NOLINTEND(readability-identifier-naming)

private:
    TrayIcon& m_icon;
};

// com.canonical.dbusmenu, for a flat menu that never changes.
class TrayMenuAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.canonical.dbusmenu")
    Q_PROPERTY(uint Version READ version CONSTANT)
    Q_PROPERTY(QString Status READ status CONSTANT)
    Q_PROPERTY(QString TextDirection READ textDirection CONSTANT)
    Q_PROPERTY(QStringList IconThemePath READ iconThemePath CONSTANT)

public:
    TrayMenuAdaptor(QObject* parent, TrayIcon& icon);

    [[nodiscard]] static uint version() { return 3; }
    [[nodiscard]] static QString status() { return QStringLiteral("normal"); }
    [[nodiscard]] static QString textDirection() { return QStringLiteral("ltr"); }
    [[nodiscard]] static QStringList iconThemePath() { return {}; }

public slots: // NOLINT(readability-redundant-access-specifiers)
    // NOLINTBEGIN(readability-identifier-naming)
    uint GetLayout(int parentId, int recursionDepth, const QStringList& propertyNames,
                   daylayer::app::TrayMenuItem& layout);
    QList<daylayer::app::TrayMenuProperties> GetGroupProperties(const QList<int>& ids,
                                                                const QStringList& propertyNames);
    QDBusVariant GetProperty(int id, const QString& name);
    void Event(int id, const QString& eventId, const QDBusVariant& data, uint timestamp);
    bool AboutToShow(int id);
    // NOLINTEND(readability-identifier-naming)

private:
    [[nodiscard]] QVariantMap propertiesOf(int id) const;

    TrayIcon& m_icon;
};

} // namespace daylayer::app

Q_DECLARE_METATYPE(daylayer::app::TrayMenuItem)
Q_DECLARE_METATYPE(daylayer::app::TrayMenuProperties)
