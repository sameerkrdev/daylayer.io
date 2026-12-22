// SPDX-License-Identifier: GPL-3.0-or-later
#include "dictation/media_pause.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>

#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr int kTimeoutMs = 1000;
const QString kPlayer = u"org.mpris.MediaPlayer2.Player"_s;
const QString kPath = u"/org/mpris/MediaPlayer2"_s;

} // namespace

void MediaPause::pause() {
    if (std::exchange(m_wanted, true)) {
        return;
    }
    const auto call = [this](const QDBusMessage& message, const auto& done) {
        auto* watcher = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(message, kTimeoutMs), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
            watcher->deleteLater();
            done(watcher->reply());
        });
    };
    const QDBusMessage names =
        QDBusMessage::createMethodCall(u"org.freedesktop.DBus"_s, u"/org/freedesktop/DBus"_s,
                                       u"org.freedesktop.DBus"_s, u"ListNames"_s);
    call(names, [this, call](const QDBusMessage& reply) {
        const QStringList services = reply.arguments().value(0).toStringList();
        for (const QString& service : services) {
            if (!service.startsWith(u"org.mpris.MediaPlayer2.")) {
                continue;
            }
            QDBusMessage question = QDBusMessage::createMethodCall(
                service, kPath, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
            question << kPlayer << u"PlaybackStatus"_s;
            call(question, [this, service](const QDBusMessage& answer) {
                const auto status = answer.arguments().value(0).value<QDBusVariant>();
                if (m_wanted && status.variant().toString() == u"Playing") {
                    m_paused << service;
                    QDBusConnection::sessionBus().asyncCall(
                        QDBusMessage::createMethodCall(service, kPath, kPlayer, u"Pause"_s));
                }
            });
        }
    });
}

void MediaPause::resume() {
    m_wanted = false;
    for (const QString& service : std::exchange(m_paused, {})) {
        QDBusConnection::sessionBus().asyncCall(
            QDBusMessage::createMethodCall(service, kPath, kPlayer, u"Play"_s));
    }
}

} // namespace daylayer::app
