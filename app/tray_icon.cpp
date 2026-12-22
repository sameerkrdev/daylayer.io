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

TrayIcon::TrayIcon(About about, std::function<void(const QString&)> activated,
                   std::function<QList<Entry>()> menu)
    : m_about(std::move(about)), m_activated(std::move(activated)), m_menuNow(std::move(menu)),
      m_connection(u"daylayer-tray-"_s + m_about.id), m_item(new QObject(this)),
      m_menu(new QObject(this)) {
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
    static int number = 0;
    const QString name =
        u"org.kde.StatusNotifierItem-%1-%2"_s.arg(QCoreApplication::applicationPid()).arg(++number);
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
    if (m_activated) {
        m_activated(std::exchange(m_token, {}));
    }
}

void TrayIcon::choose(int id) {
    const Entry entry = m_entries.value(id - m_firstId); // A copy: running it may refresh().
    if (entry.run) {
        entry.run(std::exchange(m_token, {}));
    }
}

void TrayIcon::refresh() {
    m_firstId += static_cast<int>(m_entries.size());
    m_entries = m_menuNow();
    ++m_revision;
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

// 0 is the menu itself.
QVariantMap TrayMenuAdaptor::propertiesOf(int id) const {
    if (id == 0) {
        return {{u"children-display"_s, u"submenu"_s}};
    }
    const qsizetype at = id - m_icon.firstId();
    if (at < 0 || at >= m_icon.entries().size()) {
        return {};
    }
    const TrayIcon::Entry& entry = m_icon.entries().at(at);
    if (entry.title.isEmpty()) {
        return {{u"type"_s, u"separator"_s}, {u"visible"_s, true}};
    }
    // "_" would underline the letter after it.
    return {{u"label"_s, QString(entry.title).replace(u'_', u"__"_s)},
            {u"enabled"_s, static_cast<bool>(entry.run)},
            {u"visible"_s, true}};
}

uint TrayMenuAdaptor::GetLayout(int parentId, int /*recursionDepth*/,
                                const QStringList& /*propertyNames*/, TrayMenuItem& layout) {
    if (m_icon.revision() == 0) {
        m_icon.refresh();
    }
    layout = {.id = parentId, .properties = propertiesOf(parentId), .children = {}};
    if (parentId == 0) {
        for (int id = m_icon.firstId(); id < m_icon.firstId() + m_icon.entries().size(); ++id) {
            layout.children.append(QVariant::fromValue(
                TrayMenuItem{.id = id, .properties = propertiesOf(id), .children = {}}));
        }
    }
    return m_icon.revision();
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

bool TrayMenuAdaptor::AboutToShow(int id) {
    if (id == 0) {
        m_icon.refresh();
    }
    return id == 0; // The desktop reads it again.
}

} // namespace daylayer::app
