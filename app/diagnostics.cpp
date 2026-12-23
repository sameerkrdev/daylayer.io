// SPDX-License-Identifier: GPL-3.0-or-later
#include "diagnostics.h"

#include "launcher/companion.h"
#include "launcher/launch.h"
#include "platform/linux/portal.h"
#include "preferences.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QScreen>
#include <QStandardPaths>
#include <QSysInfo>

#include <algorithm>

namespace daylayer::app {

using namespace Qt::StringLiterals;

QVariantList Diagnostics::facts() const {
    QVariantList list;
    for (const core::Fact& fact : m_facts) {
        list.append(QVariantMap{
            {u"section"_s, fact.section}, {u"name"_s, fact.name}, {u"value"_s, fact.value}});
    }
    return list;
}

void Diagnostics::add(const QString& section, const QString& name, const QString& value) {
    m_facts.append({.section = section, .name = name, .value = value});
}

void Diagnostics::answer(const QString& name, const QString& value) {
    const auto found = std::ranges::find(m_facts, name, &core::Fact::name);
    if (found != m_facts.end()) {
        found->value = value;
        emit changed();
    }
}

void Diagnostics::refresh() {
    ++m_round;
    m_facts.clear();
    const QString versions = tr("Versions");
    add(versions, u"Daylayer"_s, QCoreApplication::applicationVersion());
    add(versions, u"Qt"_s, QString::fromLatin1(qVersion()));
    QFile file(u"/etc/os-release"_s);
    add(versions, tr("System"),
        file.open(QIODevice::ReadOnly) ? core::systemName(QString::fromUtf8(file.readAll()))
                                       : QSysInfo::prettyProductName());
    add(versions, tr("Kernel"),
        QSysInfo::kernelVersion() + u' ' + QSysInfo::currentCpuArchitecture());

    const QString session = tr("Session");
    add(session, tr("Desktop"), qEnvironmentVariable("XDG_CURRENT_DESKTOP", tr("not said")));
    add(session, tr("Session type"), qEnvironmentVariable("XDG_SESSION_TYPE", tr("not said")));
    add(session, tr("Windows are drawn through"), QGuiApplication::platformName());
    QStringList screens;
    for (const QScreen* screen : QGuiApplication::screens()) {
        screens << u"%1 × %2 at %3"_s.arg(screen->size().width())
                       .arg(screen->size().height())
                       .arg(screen->devicePixelRatio());
    }
    add(session, tr("Screens"), screens.join(u", "_s));

    QStringList on;
    for (const QString& id : {u"apps"_s,           u"files"_s,      u"systemSettings"_s,
                              u"systemCommands"_s, u"calculator"_s, u"docker"_s,
                              u"terminal"_s,       u"developer"_s,  u"clipboard"_s,
                              u"windows"_s,        u"web"_s,        u"ai"_s,
                              u"everyday"_s,       u"calendar"_s,   u"widgets"_s,
                              u"notes"_s,          u"dictation"_s,  u"reader"_s,
                              u"screenshot"_s,     u"recording"_s,  u"browser"_s,
                              u"extensions"_s,     u"desktops"_s,   u"gestures"_s,
                              u"look"_s,           u"monitor"_s,    u"desktopWidgets"_s,
                              u"ruler"_s,          u"mouse"_s,      u"awake"_s,
                              u"colorPicker"_s}) {
        if (preferences::extensionOn(id)) {
            on << id;
        }
    }
    add(session, tr("Features turned on"), on.join(u", "_s));

    askPortals();
    askCompanion();

    const QString programs = tr("Optional programs");
    for (const QString& program :
         {u"tesseract"_s, u"zbarimg"_s, u"whisper-cli"_s, u"ffmpeg"_s, u"pw-record"_s, u"sqlite3"_s,
          u"argos-translate"_s, u"gpg"_s, u"wpctl"_s, u"nmcli"_s, u"bluetoothctl"_s, u"docker"_s,
          u"kubectl"_s, u"mongosh"_s, u"ollama"_s}) {
        add(programs, program,
            QStandardPaths::findExecutable(program).isEmpty() ? tr("not installed") : tr("there"));
    }
    emit changed();
}

void Diagnostics::askPortals() {
    const QString section = tr("What the desktop offers");
    for (const QString& portal : {u"GlobalShortcuts"_s, u"Screenshot"_s, u"ScreenCast"_s,
                                  u"RemoteDesktop"_s, u"FileChooser"_s, u"Settings"_s}) {
        add(section, portal, tr("no answer"));
        QDBusMessage call = QDBusMessage::createMethodCall(
            u"org.freedesktop.portal.Desktop"_s, u"/org/freedesktop/portal/desktop"_s,
            u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
        call << QString(u"org.freedesktop.portal."_s + portal) << u"version"_s;
        auto* watcher = new QDBusPendingCallWatcher(platform::portalBus().asyncCall(call), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this,
                [this, watcher, portal, round = m_round] {
                    watcher->deleteLater();
                    const QDBusPendingReply<QDBusVariant> reply = *watcher;
                    if (round == m_round) {
                        answer(portal,
                               reply.isError()
                                   ? tr("not there")
                                   : tr("version %1").arg(reply.value().variant().toUInt()));
                    }
                });
    }
}

void Diagnostics::askCompanion() {
    const QString name = tr("Daylayer's GNOME extension");
    const QString section = tr("What the desktop offers");
    if (!Companion::isRunning()) {
        add(section, name, Companion::isTurnedOn() ? tr("on, but not running") : tr("off"));
        return;
    }
    add(section, name, tr("running"));
    Companion::knows(u"SetMeeting"_s, this, [this, name, round = m_round](bool newest) {
        if (round == m_round) {
            answer(name, newest ? tr("running, this version")
                                : tr("running, an older version until you log out"));
        }
    });
}

void Diagnostics::copy() const {
    launch::copy(core::diagnosticsText(m_facts, {QDir::homePath(), QDir::home().dirName(),
                                                 qEnvironmentVariable("USER"),
                                                 QSysInfo::machineHostName()}));
}

} // namespace daylayer::app
