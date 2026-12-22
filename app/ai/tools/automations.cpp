// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai/tools/automations.h"

#include "ai/tools/ai_tools.h"
#include "core/ai/tools/cron.h"
#include "launcher/launch.h"
#include "preferences.h"

#include <QLocale>
#include <QQmlEngine>
#include <QUuid>

#include <algorithm>
#include <chrono>
#include <utility>

namespace daylayer::app {

using namespace Qt::StringLiterals;
using core::Automation;

namespace {
constexpr std::chrono::seconds kTick{30};
constexpr int kMostHours = 24;
constexpr int kSunday = 7;
} // namespace

Automations::Automations(AiTools& tools, Host host, QObject* parent)
    : QObject(parent), m_tools(tools), m_host(std::move(host)) {
    QQmlEngine::setObjectOwnership(this, QQmlEngine::CppOwnership);
    m_tick.setInterval(kTick);
    connect(&m_tick, &QTimer::timeout, this, &Automations::look);
    connect(&m_tools, &AiTools::changed, this, [this] {
        if (!m_tools.on()) {
            m_wanted.clear();
        }
        watch();
        emit changed();
    });
    watch();
}

void Automations::watch() {
    const bool wanted =
        m_tools.on() && (!m_wanted.isEmpty() ||
                         std::ranges::any_of(m_tools.settings().automations(), &Automation::on));
    if (wanted != m_tick.isActive()) {
        if (wanted) {
            m_tick.start();
        } else {
            m_tick.stop();
        }
    }
}

void Automations::look() {
    if (!preferences::extensionOn(u"ai"_s)) {
        return;
    }
    const QDateTime now = QDateTime::currentDateTime();
    const QList<Automation>& all = m_tools.settings().automations();
    const auto found = std::ranges::find_if(all, [this, &now](const Automation& entry) {
        return (m_wanted.contains(entry.id) ||
                (entry.on && core::isDue(entry.schedule, entry.last, now))) &&
               !m_host.busy(entry);
    });
    if (found != all.end()) {
        run(*found); // One at a time; the next look finds the next.
    }
}

void Automations::run(Automation automation) {
    m_wanted.removeAll(automation.id);
    // Written first, so that one that goes wrong does not start again and again.
    automation.last = QDateTime::currentDateTime();
    if (automation.schedule.kind == u"once") {
        automation.on = false;
    }
    const QString where = m_host.where(automation);
    const bool same = where == automation.where;
    if (!same) {
        automation.on = false;
    }
    m_tools.settings().setAutomation(automation);
    watch();
    emit changed();
    if (same) {
        emit due(automation);
    } else {
        launch::notify(tr("“%1” did not run").arg(automation.name),
                       tr("Another model answers now, elsewhere. Open the automation in Daylayer's "
                          "settings, AI answers, and save it again if that is fine."));
    }
}

void Automations::runNow(const QString& id) {
    if (m_tools.on() && !m_wanted.contains(id)) {
        m_wanted.append(id);
        look();
        watch();
        emit changed();
    }
}

QStringList Automations::nextTimes(const QString& cron) {
    constexpr int kShown = 3;
    QStringList times;
    const auto read = core::cronIn(cron);
    QDateTime time = QDateTime::currentDateTime();
    while (read && times.size() < kShown) {
        time = core::nextCron(*read, time);
        if (!time.isValid()) {
            break;
        }
        times.append(tr("%1 at %2")
                         .arg(QLocale().toString(time.date(), QLocale::LongFormat),
                              QLocale().toString(time.time(), QLocale::ShortFormat)));
    }
    return times;
}

QString Automations::whereFor(const QString& model, const QString& chat) const {
    Automation automation;
    automation.model = model;
    automation.chat = chat;
    return m_host.where(automation);
}

QVariantList Automations::entries() const {
    QVariantList rows;
    for (const Automation& entry : m_tools.settings().automations()) {
        QVariantList days;
        for (const int day : entry.schedule.days) {
            days.append(day);
        }
        const QDateTime next = core::nextRun(entry.schedule, entry.last);
        QString when = tr("Off");
        if (m_wanted.contains(entry.id) || (entry.on && next <= QDateTime::currentDateTime() &&
                                            next.isValid() && m_host.busy(entry))) {
            when = tr("Waits until its chat has nothing else to do");
        } else if (entry.on && next.isValid()) {
            when = next <= QDateTime::currentDateTime()
                       ? tr("Runs in a moment")
                       : tr("Next: %1").arg(QLocale().toString(next, QLocale::ShortFormat));
        }
        rows.append(QVariantMap{{u"id"_s, entry.id},
                                {u"name"_s, entry.name},
                                {u"prompt"_s, entry.prompt},
                                {u"model"_s, entry.model},
                                {u"where"_s, entry.where},
                                {u"on"_s, entry.on},
                                {u"tools"_s, entry.tools},
                                {u"kind"_s, entry.schedule.kind},
                                {u"once"_s, entry.schedule.once.toString(u"yyyy-MM-dd HH:mm"_s)},
                                {u"hours"_s, entry.schedule.hours},
                                {u"at"_s, entry.schedule.at.toString(u"HH:mm"_s)},
                                {u"days"_s, days},
                                {u"cron"_s, entry.schedule.cron},
                                {u"chat"_s, entry.chat},
                                {u"next"_s, when}});
    }
    return rows;
}

QString Automations::save(const QVariantMap& entry) {
    const QDateTime now = QDateTime::currentDateTime();
    Automation automation;
    automation.id = entry.value(u"id"_s).toString();
    if (automation.id.isEmpty()) {
        automation.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    automation.name = entry.value(u"name"_s).toString().simplified();
    automation.prompt = entry.value(u"prompt"_s).toString().trimmed();
    automation.model = entry.value(u"model"_s).toString();
    automation.chat = entry.value(u"chat"_s).toString();
    automation.where = m_host.where(automation);
    automation.tools = entry.value(u"tools"_s).toStringList();
    automation.last = now;
    if (automation.name.isEmpty() || automation.prompt.isEmpty()) {
        return tr("It needs a name and a prompt.");
    }
    if (automation.where.isEmpty()) {
        return tr("Nothing can answer with this model.");
    }
    core::Schedule& schedule = automation.schedule;
    schedule.kind = entry.value(u"kind"_s).toString();
    if (schedule.kind == u"once") {
        schedule.once = QDateTime::fromString(entry.value(u"once"_s).toString().trimmed(),
                                              u"yyyy-MM-dd HH:mm"_s);
    } else if (schedule.kind == u"hourly") {
        schedule.hours = std::clamp(entry.value(u"hours"_s).toInt(), 1, kMostHours);
    } else if (schedule.kind == u"cron") {
        schedule.cron = entry.value(u"cron"_s).toString().simplified();
        if (!core::nextRun(schedule, now).isValid()) {
            return tr("That is not a time that comes. Write five fields: minute, hour, day, month "
                      "and weekday, such as 30 8 * * 1-5.");
        }
    } else {
        schedule.at = QTime::fromString(entry.value(u"at"_s).toString().trimmed(), u"H:mm"_s);
        const QVariantList days = entry.value(u"days"_s).toList();
        for (const QVariant& day : days) {
            if (day.toInt() >= 1 && day.toInt() <= kSunday) {
                schedule.days.append(day.toInt());
            }
        }
    }
    if (!core::nextRun(schedule, now).isValid()) {
        return schedule.kind == u"once" ? tr("Give a time to come, such as 2026-12-24 09:00.")
                                        : tr("Give a time, such as 09:00.");
    }
    m_tools.settings().setAutomation(automation);
    watch();
    emit changed();
    return {};
}

void Automations::remove(const QString& id) {
    m_wanted.removeAll(id);
    m_tools.settings().removeAutomation(id);
    watch();
    emit changed();
}

void Automations::setOn(const QString& id, bool on) {
    for (Automation entry : m_tools.settings().automations()) {
        if (entry.id == id) {
            entry.on = on;
            entry.last = QDateTime::currentDateTime(); // Not what it would have done while off.
            m_tools.settings().setAutomation(entry);
            watch();
            emit changed();
            return;
        }
    }
}

} // namespace daylayer::app
