// SPDX-License-Identifier: GPL-3.0-or-later
#include "companion.h"

#include "core/palette/trigger.h"
#include "launch.h"
#include "sources.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

using sources::item;
using sources::tr;

const QString kName = u"io.daylayer.Companion"_s;
const QString kPath = u"/io/daylayer/Companion"_s;
const QString kUuid = u"companion@daylayer.io"_s;

QDBusMessage companionCall(const QString& method) {
    QDBusMessage call = QDBusMessage::createMethodCall(kName, kPath, kName, method);
    call.setAutoStartService(false);
    return call;
}

// `window` 0 is the one used last.
QString perform(uint window, const QString& what) {
    if (!Companion::isRunning()) {
        return tr("This needs Daylayer's GNOME extension. Search for “Switch windows”.");
    }
    QDBusMessage call = companionCall(u"Do"_s);
    call << window << what;
    QDBusConnection::sessionBus().asyncCall(call);
    return {};
}

struct Operation {
    const char* what;
    const char* title;
    const char16_t* keywords;
};

const QList<Operation>& operations() {
    // NOLINTBEGIN(modernize-use-designated-initializers): a table.
    static const QList<Operation> list{
        {"left", "Left half", u"tile snap"},
        {"right", "Right half", u"tile snap"},
        {"top", "Top half", u"tile snap"},
        {"bottom", "Bottom half", u"tile snap"},
        {"top-left", "Top left quarter", u"tile corner"},
        {"top-right", "Top right quarter", u"tile corner"},
        {"bottom-left", "Bottom left quarter", u"tile corner"},
        {"bottom-right", "Bottom right quarter", u"tile corner"},
        {"left-third", "Left third", u"tile"},
        {"center-third", "Middle third", u"tile center"},
        {"right-third", "Right third", u"tile"},
        {"left-two-thirds", "Left two thirds", u"tile"},
        {"right-two-thirds", "Right two thirds", u"tile"},
        {"center", "Centre", u"center middle"},
        {"maximize", "Maximise or restore", u"maximize big"},
        {"fullscreen", "Full screen on or off", u"fullscreen"},
        {"minimize", "Minimise", u"minimize hide"},
        {"above", "Always on top, on or off", u"pin above float"},
        {"everywhere", "On all workspaces, on or off", u"sticky desktops"},
        {"next-workspace", "To the next workspace", u"move desktop right"},
        {"previous-workspace", "To the previous workspace", u"move desktop left"},
        {"next-screen", "To the next screen", u"move monitor display"},
        {"close", "Close", u"quit"},
    };
    // NOLINTEND(modernize-use-designated-initializers)
    return list;
}

PaletteItem windowItem(const QJsonObject& window) {
    const auto id = static_cast<uint>(window.value(u"id"_s).toInteger());
    QList<PaletteAction> actions{{.title = tr("Switch to it"), .icon = u"play"_s, .run = [id] {
                                      return perform(id, u"activate"_s);
                                  }}};
    actions.append({.title = tr("Close the window"), .icon = u"close"_s, .run = [id] {
                        return perform(id, u"close"_s);
                    }});
    for (const char* what : {"left", "right", "maximize", "minimize", "above", "next-workspace"}) {
        for (const Operation& operation : operations()) {
            if (qstrcmp(operation.what, what) == 0) {
                actions.append({.title = tr(operation.title), .icon = u"grid"_s, .run = [id, what] {
                                    return perform(id, QString::fromLatin1(what));
                                }});
            }
        }
    }
    const QString icon = window.value(u"icon"_s).toString();
    PaletteItem result = item({}, window.value(u"title"_s).toString(),
                              icon.isEmpty() ? u"icon:grid"_s : u"app:"_s + icon, actions);
    result.subtitle = window.value(u"app"_s).toString();
    result.kind = window.value(u"minimized"_s).toBool()
                      ? tr("Minimised")
                      : tr("Workspace %1").arg(window.value(u"workspace"_s).toInt() + 1);
    return result;
}

} // namespace

Companion::Companion() {
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"ClipboardText"_s, this,
                                          SLOT(onClipboardText(QString)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"ClipboardImage"_s, this,
                                          SLOT(onClipboardImage(QByteArray)));
    QDBusConnection::sessionBus().connect(kName, kPath, kName, u"KeyPressed"_s, this,
                                          SLOT(onKeyPressed(QString, QString)));
}

QString Companion::busName() {
    return kName;
}

bool Companion::isRunning() {
    const QDBusConnection bus = QDBusConnection::sessionBus();
    return bus.isConnected() && bus.interface()->isServiceRegistered(kName).value();
}

bool Companion::isTurnedOn() {
    bool ok = false;
    const QString enabled = launch::output(
        {u"gsettings"_s, u"get"_s, u"org.gnome.shell"_s, u"enabled-extensions"_s}, ok);
    return ok && enabled.contains(u'\'' + kUuid + u'\'');
}

void Companion::refresh() {
    if (!isRunning()) {
        if (!m_windows.isEmpty()) {
            m_windows.clear();
            emit windowsChanged();
        }
        return;
    }
    auto* watcher = new QDBusPendingCallWatcher(
        QDBusConnection::sessionBus().asyncCall(companionCall(u"ListWindows"_s)), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<QString> reply = *watcher;
        m_windows.clear();
        const QJsonArray list =
            QJsonDocument::fromJson((reply.isError() ? QString() : reply.value()).toUtf8()).array();
        for (const QJsonValue window : list) {
            m_windows.append(windowItem(window.toObject()));
        }
        watcher->deleteLater();
        emit windowsChanged();
    });
}

QList<PaletteItem> Companion::commands() {
    QList<PaletteItem> result;
    for (const Operation& operation : operations()) {
        const QString what = QString::fromLatin1(operation.what);
        PaletteItem command = item(
            u"window."_s + what, tr("Window: %1").arg(tr(operation.title)), u"icon:grid"_s,
            {{.title = tr("Run"), .icon = u"play"_s, .run = [what] { return perform(0, what); }}});
        command.kind = tr("Window");
        command.keywords = QString::fromUtf16(operation.keywords).split(u' ');
        result.append(command);
    }
    return result;
}

void Companion::grabKeys(const QList<core::PaletteStore::Shortcut>& shortcuts) {
    QJsonArray list;
    for (const core::PaletteStore::Shortcut& shortcut : shortcuts) {
        list.append(QJsonObject{{u"id"_s, shortcut.id},
                                {u"accelerator"_s, core::gnomeAccelerator(shortcut.keys)}});
    }
    QDBusMessage call = companionCall(u"GrabKeys"_s);
    call << QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact));
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<QString> reply = *watcher;
        watcher->deleteLater();
        if (reply.isError()) {
            qWarning().noquote() << "The extension took no shortcuts:" << reply.error().message();
            emit keysRefused();
            return;
        }
        QStringList taken;
        for (const QJsonValue id : QJsonDocument::fromJson(reply.value().toUtf8()).array()) {
            taken.append(id.toString());
        }
        emit keysGrabbed(taken);
    });
}

void Companion::watchClipboard(bool on) {
    if (isRunning()) {
        QDBusMessage call = companionCall(u"WatchClipboard"_s);
        call << on;
        QDBusConnection::sessionBus().asyncCall(call);
    }
}

bool Companion::placeAtCursor() {
    constexpr int kWaitMs = 300;
    if (!isRunning()) {
        return false;
    }
    const QDBusReply<bool> reply = QDBusConnection::sessionBus().call(
        companionCall(u"PlaceAtCursor"_s), QDBus::Block, kWaitMs);
    return reply.isValid() && reply.value();
}

void Companion::type(const QString& text) {
    QDBusMessage call = companionCall(u"Type"_s);
    call << text;
    auto* watcher =
        new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<bool> reply = *watcher;
        if (!reply.isValid() || !reply.value()) {
            emit typeFailed();
        }
    });
}

void Companion::skipFlash() {
    if (isRunning()) {
        QDBusConnection::sessionBus().asyncCall(companionCall(u"SkipFlash"_s));
    }
}

QList<PaletteItem> Companion::help() {
    const PaletteItem about =
        item({}, tr("GNOME shows windows only to its own extensions. Daylayer has one."),
             u"icon:info"_s, {});
    PaletteItem enable = item(
        {}, tr("Turn on the Daylayer extension"), u"icon:check"_s,
        {{.title = tr("Turn on"), .icon = u"check"_s, .run = [] {
              bool ok = false;
              const QString text = launch::output({u"gnome-extensions"_s, u"enable"_s, kUuid}, ok);
              return ok ? tr("It is on.")
                        : tr("GNOME does not know it yet. Log out and in, then choose this again. "
                             "(%1)")
                              .arg(text);
          }}});
    enable.subtitle = tr("After installing: log out and in once, then choose this.");
    return {about, enable};
}

} // namespace daylayer::app
