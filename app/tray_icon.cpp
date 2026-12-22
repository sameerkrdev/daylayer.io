// SPDX-License-Identifier: GPL-3.0-or-later
#include "tray_icon.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDBusServiceWatcher>

#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

const QString kWatcher = u"org.kde.StatusNotifierWatcher"_s;
const QString kWatcherPath = u"/StatusNotifierWatcher"_s;
const QString kItemPath = u"/StatusNotifierItem"_s;
const QString kMenuPath = u"/MenuBar"_s;

} // namespace

QDBusArgument& operator<<(QDBusArgument& argument, const TrayMenuItem& item) {
    argument.beginStructure();
    argument << item.id << item.properties;
    argument.beginArray(QMetaType::fromType<QDBusVariant>());
    for (const QVariant& child : item.children) {
        argument << QDBusVariant(child);
    }
    argument.endArray();
    argument.endStructure();
    return argument;
}

const QDBusArgument& operator>>(const QDBusArgument& argument, TrayMenuItem& item) {
    argument.beginStructure();
    argument >> item.id >> item.properties;
    argument.beginArray();
    item.children.clear();
    while (!argument.atEnd()) {
        QDBusVariant child;
        argument >> child;
        item.children.append(child.variant());
    }
    argument.endArray();
    argument.endStructure();
    // NOLINTNEXTLINE(bugprone-return-const-ref-from-parameter): Qt's form.
    return argument;
}

QDBusArgument& operator<<(QDBusArgument& argument, const TrayMenuProperties& item) {
    argument.beginStructure();
    argument << item.id << item.properties;
    argument.endStructure();
    return argument;
}

const QDBusArgument& operator>>(const QDBusArgument& argument, TrayMenuProperties& item) {
    argument.beginStructure();
    argument >> item.id >> item.properties;
    argument.endStructure();
    // NOLINTNEXTLINE(bugprone-return-const-ref-from-parameter): Qt's form.
    return argument;
}

TrayIcon::TrayIcon(std::function<void(const QString&)> activated, QList<Entry> entries)
    : m_activated(std::move(activated)), m_entries(std::move(entries)),
      m_connection(u"daylayer-tray"_s), m_item(new QObject(this)), m_menu(new QObject(this)) {
    qDBusRegisterMetaType<TrayMenuItem>();
    qDBusRegisterMetaType<TrayMenuProperties>();
    qDBusRegisterMetaType<QList<TrayMenuProperties>>();
    new TrayItemAdaptor(m_item, *this);
    new TrayMenuAdaptor(m_menu, *this);
    auto* watcher = new QDBusServiceWatcher(kWatcher, QDBusConnection::sessionBus(),
                                            QDBusServiceWatcher::WatchForRegistration, this);
    connect(watcher, &QDBusServiceWatcher::serviceRegistered, this, [this] {
        if (m_wanted) {
            show();
        }
    });
    // The watcher may be there before anything shows its icons.
    QDBusConnection::sessionBus().connect(kWatcher, kWatcherPath, kWatcher,
                                          u"StatusNotifierHostRegistered"_s, this, SLOT(show()));
}

TrayIcon::~TrayIcon() {
    hide();
}

bool TrayIcon::isPossible() {
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface()->isServiceRegistered(kWatcher).value()) {
        return false;
    }
    QDBusMessage call = QDBusMessage::createMethodCall(
        kWatcher, kWatcherPath, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
    call << kWatcher << u"IsStatusNotifierHostRegistered"_s;
    constexpr int kTimeoutMs = 500;
    const QDBusReply<QVariant> reply = bus.call(call, QDBus::Block, kTimeoutMs);
    return reply.isValid() && reply.value().toBool();
}

void TrayIcon::setWanted(bool wanted) {
    m_wanted = wanted;
    if (wanted) {
        show();
    } else {
        hide();
    }
}

void TrayIcon::show() {
    if (!m_wanted || !isPossible()) {
        return;
    }
    hide(); // Registered anew: the desktop's side may have started again.
    QDBusConnection bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, m_connection);
    if (!bus.isConnected() || !bus.registerObject(kItemPath, m_item) ||
        !bus.registerObject(kMenuPath, m_menu)) {
        return;
    }
    const QString name =
        u"org.kde.StatusNotifierItem-%1-1"_s.arg(QCoreApplication::applicationPid());
    bus.registerService(name);
    QDBusMessage call = QDBusMessage::createMethodCall(kWatcher, kWatcherPath, kWatcher,
                                                       u"RegisterStatusNotifierItem"_s);
    call << name;
    bus.asyncCall(call);
}

void TrayIcon::hide() {
    QDBusConnection::disconnectFromBus(m_connection);
}

void TrayIcon::activate() {
    m_activated(std::exchange(m_token, {}));
}

void TrayIcon::choose(int entry) {
    if (entry >= 1 && entry <= m_entries.size()) {
        m_entries.at(entry - 1).run();
    }
}

TrayItemAdaptor::TrayItemAdaptor(QObject* parent, TrayIcon& icon)
    : QDBusAbstractAdaptor(parent), m_icon(icon) {}

QDBusObjectPath TrayItemAdaptor::menu() {
    return QDBusObjectPath(kMenuPath);
}

void TrayItemAdaptor::Activate(int /*x*/, int /*y*/) {
    m_icon.activate();
}

void TrayItemAdaptor::SecondaryActivate(int /*x*/, int /*y*/) {
    m_icon.activate();
}

void TrayItemAdaptor::ContextMenu(int /*x*/, int /*y*/) {} // The desktop shows Menu itself.

void TrayItemAdaptor::Scroll(int /*delta*/, const QString& /*orientation*/) {}

void TrayItemAdaptor::ProvideXdgActivationToken(const QString& token) {
    m_icon.setToken(token);
}

TrayMenuAdaptor::TrayMenuAdaptor(QObject* parent, TrayIcon& icon)
    : QDBusAbstractAdaptor(parent), m_icon(icon) {}

// 0 is the menu itself, 1 the first entry.
QVariantMap TrayMenuAdaptor::propertiesOf(int id) const {
    if (id == 0) {
        return {{u"children-display"_s, u"submenu"_s}};
    }
    if (id < 1 || id > m_icon.entries().size()) {
        return {};
    }
    return {{u"label"_s, m_icon.entries().at(id - 1).title},
            {u"enabled"_s, true},
            {u"visible"_s, true}};
}

uint TrayMenuAdaptor::GetLayout(int parentId, int /*recursionDepth*/,
                                const QStringList& /*propertyNames*/, TrayMenuItem& layout) {
    layout = {.id = parentId, .properties = propertiesOf(parentId), .children = {}};
    if (parentId == 0) {
        for (int id = 1; id <= m_icon.entries().size(); ++id) {
            layout.children.append(QVariant::fromValue(
                TrayMenuItem{.id = id, .properties = propertiesOf(id), .children = {}}));
        }
    }
    return 1; // The menu's revision: it never changes.
}

QList<TrayMenuProperties>
TrayMenuAdaptor::GetGroupProperties(const QList<int>& ids, const QStringList& /*propertyNames*/) {
    QList<TrayMenuProperties> result;
    for (const int id : ids) {
        result.append({.id = id, .properties = propertiesOf(id)});
    }
    return result;
}

QDBusVariant TrayMenuAdaptor::GetProperty(int id, const QString& name) {
    return QDBusVariant(propertiesOf(id).value(name));
}

void TrayMenuAdaptor::Event(int id, const QString& eventId, const QDBusVariant& /*data*/,
                            uint /*timestamp*/) {
    if (eventId == u"clicked") {
        m_icon.choose(id);
    }
}

// NOLINTNEXTLINE(readability-convert-member-functions-to-static): the bus calls it.
bool TrayMenuAdaptor::AboutToShow(int /*id*/) {
    return false;
}

} // namespace daylayer::app
