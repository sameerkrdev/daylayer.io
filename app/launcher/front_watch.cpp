// SPDX-License-Identifier: GPL-3.0-or-later
#include "front_watch.h"

#include "core/desktop/streams.h"
#include "launch.h"
#include "preferences.h"
#include "sources.h"

#include <QFile>
#include <QStandardPaths>

#include <algorithm>
#include <chrono>

namespace daylayer::app {

using namespace Qt::StringLiterals;

namespace {

constexpr auto kLook = std::chrono::seconds(30);
constexpr qint64 kSuffix = 8; // ".desktop"

// Never quit by itself: Daylayer, and the file manager, which draws or copies in the background.
bool isKept(const QString& desktopId) {
    return desktopId == QStringLiteral(DAYLAYER_APP_ID) + u".desktop"_s ||
           desktopId == u"org.gnome.Nautilus.desktop";
}

// A process and its parents, nearest first.
QList<qint64> parentsOf(qint64 process) {
    QList<qint64> result;
    constexpr qsizetype kDeepest = 20;
    while (process > 1 && result.size() < kDeepest) {
        result << process;
        QFile stat(u"/proc/%1/stat"_s.arg(process));
        if (!stat.open(QIODevice::ReadOnly)) {
            break;
        }
        // "12 (name) S 1 ...": the name may have spaces and brackets.
        const QByteArray line = stat.readAll();
        process =
            line.sliced(line.lastIndexOf(')') + 1).simplified().split(' ').value(1).toLongLong();
    }
    return result;
}

bool keysMayRest() {
    return preferences::gameMode() && preferences::extensionOn(u"systemCommands"_s);
}

bool namesApp(const QString& line, const QString& desktopId, const QString& name) {
    const QString first = line.section(u'=', 0, 0).trimmed();
    return first.compare(name, Qt::CaseInsensitive) == 0 ||
           first.compare(desktopId, Qt::CaseInsensitive) == 0 ||
           first.compare(desktopId.chopped(std::min(kSuffix, qint64{desktopId.size()})),
                         Qt::CaseInsensitive) == 0;
}

} // namespace

FrontWatch::FrontWatch(Companion& companion) : m_companion(companion) {
    m_time.start();
    m_look.setInterval(kLook);
    m_look.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_look, &QTimer::timeout, this, &FrontWatch::look);
    connect(&companion, &Companion::front, this, &FrontWatch::onFront);
    connect(&companion, &Companion::came, this, &FrontWatch::update);
}

void FrontWatch::update() {
    m_rules.clear();
    const QHash<QString, int> typed =
        core::quitRules(preferences::autoQuitApps(), preferences::autoQuitMinutes());
    if (!typed.isEmpty() && preferences::extensionOn(u"apps"_s)) {
        for (const sources::InstalledEntry& app : sources::desktopEntries()) {
            const QString id = app.id.toLower();
            for (const QString& name : {id, id.chopped(kSuffix), app.entry.name.toLower()}) {
                if (typed.contains(name) && !isKept(app.id)) {
                    m_rules.insert(app.id, typed.value(name));
                }
            }
        }
    }
    const bool rest = keysMayRest();
    Companion::watchFront(rest || !m_rules.isEmpty());
    if (m_rules.isEmpty()) {
        m_look.stop();
    } else if (!m_look.isActive()) {
        m_look.start();
    }
    if (const bool now = rest && m_fullscreen; now != m_keysRest) {
        m_keysRest = now;
        emit keysRestChanged();
    }
}

void FrontWatch::onFront(const QString& desktopId, bool fullscreen) {
    m_idle.front(desktopId, m_time.elapsed());
    m_fullscreen = fullscreen;
    if (const bool rest = fullscreen && keysMayRest(); rest != m_keysRest) {
        m_keysRest = rest;
        emit keysRestChanged();
    }
}

void FrontWatch::look() {
    m_companion.survey([this](const Windows& windows, const QList<Companion::Screen>& screens) {
        if (!screens.isEmpty()) { // Otherwise the extension is gone or old.
            quitIdle(windows);
        }
    });
}

void FrontWatch::quitIdle(const Windows& windows) {
    QStringList running;
    QHash<qint64, QString> owners;
    QStringList asking; // They have a dialog open, or something unsaved.
    for (const Companion::Window& window : windows) {
        running << window.appId;
        owners.insert(window.process, window.appId);
        if (window.dialog || core::looksUnsaved(window.title)) {
            asking << window.appId;
        }
    }
    QStringList due = m_idle.due(m_rules, running, m_time.elapsed());
    due.removeIf([&asking](const QString& app) { return asking.contains(app); });
    // Without pw-dump nobody can tell who plays or records, so nothing is quit.
    if (due.isEmpty() || QStandardPaths::findExecutable(u"pw-dump"_s).isEmpty()) {
        return;
    }
    launch::run({.command = {u"pw-dump"_s}, .input = {}, .directory = {}}, this,
                [this, due, owners, windows](const QString& text, bool ok) {
                    const core::BusyApps busy =
                        core::busyApps(core::streamsOf(text.toUtf8()), parentsOf, owners);
                    if (!ok || busy.unknown) {
                        return;
                    }
                    QStringList idle = due;
                    idle.removeIf([&busy](const QString& app) { return busy.apps.contains(app); });
                    askToClose(idle, windows);
                });
}

// As its close button does, so an app with unsaved work asks and stays.
void FrontWatch::askToClose(const QStringList& apps, const Windows& windows) {
    for (const QString& app : apps) {
        m_idle.asked(app);
        for (const Companion::Window& window : windows) {
            if (window.appId == app) {
                Companion::act(window.id, u"close"_s);
            }
        }
    }
}

bool FrontWatch::quitsByItself(const QString& desktopId, const QString& name) {
    const QStringList lines = preferences::autoQuitApps().split(u'\n');
    return std::ranges::any_of(
        lines, [&](const QString& line) { return namesApp(line, desktopId, name); });
}

QString FrontWatch::setQuitsByItself(const QString& desktopId, const QString& name, bool on) {
    if (isKept(desktopId)) {
        return tr("This one is never quit by itself.");
    }
    QStringList lines = preferences::autoQuitApps().split(u'\n', Qt::SkipEmptyParts);
    lines.removeIf([&](const QString& line) { return namesApp(line, desktopId, name); });
    if (on) {
        lines << name;
    }
    preferences::setAutoQuitApps(lines.join(u'\n'));
    update();
    if (!on) {
        return tr("%1 stays open now.").arg(name);
    }
    if (!Companion::isRunning()) {
        return tr("Saved. It needs Daylayer's GNOME extension: search for “Switch windows”.");
    }
    return tr("%1 is asked to close after %2 minutes behind other windows.")
        .arg(name)
        .arg(preferences::autoQuitMinutes());
}

} // namespace daylayer::app
